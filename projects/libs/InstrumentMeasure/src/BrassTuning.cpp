/**
 * @file BlechStimmen.cpp
 * @brief Messen und Stimmen am Kern `lipReed` (Herleitung im Kopf von `BlechStimmen.hpp`)
 */
#include "InstrumentMeasure/BrassTuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/BrassMeasurement.hpp"
#include "InstrumentMeasure/Dynamics.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <complex>
#include <functional>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <string>
#include <utility>

namespace lumi::measure
{

using core_models::Complex;
using core_models::brass::BrassStroke;
using core_models::brass::BrassInner;
using core_models::brass::BrassPerformance;
using core_models::brass::BrassController;

BrassTone measureBrassTone(const BrassInner& inner, const BrassStroke& a, std::int64_t frames)
{
    // IC Blech.cpp:204–225 (die Zeitpunkte wie dort: `halten` in Frames, gerundet)
    BrassTone m;
    if (frames <= 0 || a.rate <= 0 || a.chain.empty() || inner.sum.size() < static_cast<std::size_t>(frames)) return m;
    const double fs = a.rate;
    const auto hold = static_cast<std::int64_t>(std::llround(a.holdS * fs));
    m.cupFluctuation = inner.cupMax > inner.cupMin ? (inner.cupMax - inner.cupMin) / std::max(1.0, inner.pressureMax) : 0.0;
    // die Tonhoehe im gehaltenen Teil der letzten Note
    const double ab = std::max(a.chain.back().abS + 0.1, 0.5 * a.holdS);
    const auto from = static_cast<std::size_t>(std::clamp(ab, 0.0, a.holdS) * fs);
    const auto to = static_cast<std::size_t>(std::min<std::int64_t>(frames, hold));
    if (to > from + 4800)
    {
        const std::vector<double> piece(inner.sum.begin() + static_cast<std::ptrdiff_t>(from), inner.sum.begin() + static_cast<std::ptrdiff_t>(to));
        const Pitch th = pitch(piece, a.rate, 25.0, 2000.0);
        std::vector<double> hz;
        for (const double f : th.hz)
            if (f > 0.0) hz.push_back(f);
        if (hz.size() > th.hz.size() / 2)
        {
            std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
            m.playingHz = hz[hz.size() / 2];
            m.isOscillating = true;
        }
    }
    return m;
}

BrassTone measureBrass(const BrassPerformance& performance, const BrassStroke& a, std::int64_t frames, std::vector<float>* tone)
{
    std::vector<float> t;
    BrassInner inner;
    core_models::brass::computeBrassTone(performance, a, t, frames, &inner);
    const BrassTone m = measureBrassTone(inner, a, frames);
    if (tone != nullptr) *tone = std::move(t);
    return m;
}

BrassTone measureBrassControlled(const BrassPerformance& performance, const BrassStroke& a, const BrassController& st, std::int64_t frames,
                             std::vector<float>* tone)
{
    std::vector<float> t;
    BrassInner inner;
    core_models::brass::computeBrassToneControlled(performance, a, st, t, frames, &inner);
    const BrassTone m = measureBrassTone(inner, a, frames);
    if (tone != nullptr) *tone = std::move(t);
    return m;
}

namespace
{

constexpr int kRate = 48000;
/// BW4 a: so lange nach dem Ende des Haltens wird der Ausklang hoechstens gerechnet (am Kern gemessen bis 1,65 s, S271).
constexpr double kReleaseTailEndS = 6.0;
/// Der hoechste Blasdruck, den das Ende der Kennlinie prueft (wie die Proben S252).
constexpr double kMaxPa = 32000.0;

bool contains(const std::vector<std::string>& names, std::string_view name)
{
    return std::find(names.begin(), names.end(), name) != names.end();
}

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

// --- Analyse an der Impedanz, die die Lippe im Kern sieht -----------------------------------------------------------

/// Ein Ort der Analyse: bei Lippenfrequenz `fl` spricht die Spitze `n` (Index in den Spitzen, ab 0) zuerst an — mit einer
/// Schwingung oder mit Zug die unter dem Ton, mit zwei an fester Bohrung die naechste.
struct Place
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    std::size_t n = 0;
};

struct Analyse
{
    AdmittanceGrid grid;
    std::vector<ImpedancePeak> peaks;
    std::vector<Place> places;  ///< nach steigender Lippenfrequenz
};

Analyse analyse(const BrassPerformance& s, double extra, double flFrom, double flTo, double toHz)
{
    Analyse a;
    a.grid = gridFrom(
        [&](double f) {
            checkCancel();  // je Frequenz: das Raster einer Zuglage rechnet Sekunden
            return core_models::brass::impedanceInCore(s, extra, f);
        },
        15.0, toHz, 0.1, core_models::brass::impedanceInCore(s, extra, 0.0).real());
    a.peaks = peaksFrom(a.grid);
    const LipLinear l = lipFrom(s);
    for (double fl = flFrom; fl < flTo; fl *= 1.002)
    {
        const Threshold w = thresholdAt(a.grid, l, fl);
        if (w.pressurePa <= 0.0 || a.peaks.empty()) continue;
        std::size_t n = 0;
        while (n + 1 < a.peaks.size() && a.peaks[n + 1].hz < w.hz) ++n;
        if (s.lipTransverseStrength > 0.0 && s.slideMaxM <= 0.0)
        {
            // 34m-10g-2d (S292): mit zwei Schwingungen liegt der Ton an der festen Bohrung auch unter seiner Spitze — das Register
            // ist die naechste. Mit Zug nicht: dort waehlt der Stimmer die Lage, und das Tal unter der Spitze ist leise
            if (n + 1 < a.peaks.size() && cent(a.peaks[n + 1].hz, w.hz) < cent(w.hz, a.peaks[n].hz)) ++n;
        }
        else if (a.peaks[n].hz > w.hz)
            continue;
        a.places.push_back({fl, w.pressurePa, w.hz, n});
    }
    return a;
}

/// Das Tal der Spitze n: die kleinste Schwelle, an der sie zuerst anspricht.
Place valleyOf(const Analyse& a, std::size_t n)
{
    Place t;
    for (const Place& o : a.places)
        if (o.n == n && (t.pm == 0.0 || o.pm < t.pm)) t = o;
    return t;
}

/// Der Ort mit der kleinsten Schwelle, an dem der Ton der Spitze n an der Schwelle auf `hz` liegt (zwischen Nachbarn).
Place onTone(const Analyse& a, std::size_t n, double hz)
{
    Place best;
    for (std::size_t i = 0; i + 1 < a.places.size(); ++i)
    {
        const Place &u = a.places[i], &v = a.places[i + 1];
        if (u.n != n || v.n != n || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0) continue;
        const double t = (hz - u.hz) / (v.hz - u.hz);
        const double pm = u.pm + t * (v.pm - u.pm);
        if (best.pm == 0.0 || pm < best.pm) best = {u.fl + t * (v.fl - u.fl), pm, hz, n};
    }
    return best;
}

/// Die Spitze, deren Tal der Taste am naechsten liegt.
std::size_t nearestValley(const Analyse& a, double target)
{
    std::size_t choice = 0;
    double nearest = 1e300;
    for (std::size_t n = 0; n < a.peaks.size(); ++n)
    {
        const Place t = valleyOf(a, n);
        if (t.pm <= 0.0) continue;
        const double c = std::abs(cent(t.hz, target));
        if (c < nearest)
        {
            nearest = c;
            choice = n;
        }
    }
    return choice;
}

// --- Messen am Lauf: `BlechMessung::messeLauf` --------------------------------------------------------------------------

/// Ein Punkt im Kennfeld: ein Lauf des Kerns mit fester Lippe und festem Blasdruck, gemessen.
struct Measured
{
    bool isFinite = false, isSteady = false, correct = false;
    double fl = 0.0, pressure = 0.0, hz = 0.0, cent = 0.0, strokeRel = 0.0, la = -200.0, half = -1.0;
    double lipMax = 0.0;  ///< groesste Auslenkung der Lippe im letzten Fuenftel, m (LR16 a)
};

/// Was je Taste fest steht, waehrend die Lippe gesucht wird.
struct Key
{
    const BrassPerformance* performance = nullptr;
    int note = 0;
    double target = 0.0, extra = 0.0, durationS = 4.0;
};

Measured miss(const Key& t, double fl, double pressure, double lipStart = 0.0)
{
    checkCancel();
    Measured m;
    m.fl = fl;
    m.pressure = pressure;
    BrassStroke a;
    a.chain = {{0.0, t.note, t.target}};
    a.expression = 0.5;
    a.holdS = t.durationS + 1.0;
    a.rate = kRate;
    const BrassController st{{fl / t.target}, {t.extra}, pressure, lipStart};
    BrassInner inner;
    inner.rememberCup = true;
    std::vector<float> tone;
    core_models::brass::computeBrassToneControlled(*t.performance, a, st, tone, static_cast<std::int64_t>(std::llround(t.durationS * kRate)), &inner);
    const BrassRun l = measureRun(inner, t.durationS, pressure);
    m.lipMax = inner.lipMax;
    m.isFinite = l.isFinite;
    m.strokeRel = l.strokeRel;
    m.hz = l.hz;
    if (m.hz <= 0.0) return m;
    m.cent = cent(m.hz, t.target);
    m.correct = std::abs(m.cent) <= 60.0;
    m.isSteady = l.isSteady;
    m.la = l.sound.la;
    m.half = l.attackTransientS;
    return m;
}

/// Das Kennfeld der Lippenfrequenz in Schritten von 0,5 % mit dem Blasdruck `druckBei(fl)` (fest oder je Lippe; 0 = die
/// Stelle faellt aus); die beste Stelle (stehender Ton des richtigen Registers, der Taste am naechsten), dann innerhalb
/// des Paars um sie nachgeschaerft (zwei Schritte linear in Cent, nur zwischen Nachbarn mit stehendem Ton und
/// Vorzeichenwechsel).
BrassStrengthReport field(const Key& t, double flFrom, double flTo, const std::function<double(double)>& pressureAt, double* flBest)
{
    BrassStrengthReport b;
    std::vector<Measured> points;
    for (double fl = flFrom; fl <= flTo * 1.0001; fl *= std::exp(0.005))
    {
        const double p = pressureAt(fl);
        if (p > 0.0)
            points.push_back(miss(t, fl, p));
        else
            points.emplace_back();
    }
    b.runs = static_cast<int>(points.size());
    const auto good = [](const Measured& m) { return m.isFinite && m.isSteady && m.correct; };
    std::ptrdiff_t ib = -1;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        if (!good(points[i])) continue;
        ++b.positions;
        if (std::abs(points[i].cent) <= 10.0) ++b.within;
        if (ib < 0 || std::abs(points[i].cent) < std::abs(points[static_cast<std::size_t>(ib)].cent)) ib = static_cast<std::ptrdiff_t>(i);
    }
    if (ib < 0) return b;
    Measured best = points[static_cast<std::size_t>(ib)];
    // das Paar um die beste Stelle mit Vorzeichenwechsel
    Measured u, v;
    bool pair = false;
    for (const std::ptrdiff_t j : {ib - 1, ib + 1})
    {
        if (j < 0 || j >= static_cast<std::ptrdiff_t>(points.size())) continue;
        const Measured& n = points[static_cast<std::size_t>(j)];
        if (good(n) && (n.cent > 0.0) != (best.cent > 0.0) && std::abs(n.cent - best.cent) < 40.0)
        {
            u = j < ib ? n : best;
            v = j < ib ? best : n;
            pair = true;
            break;
        }
    }
    for (int step = 0; pair && step < 2 && std::abs(best.cent) > 0.5; ++step)
    {
        const double x = std::log(u.fl) + (0.0 - u.cent) * (std::log(v.fl) - std::log(u.fl)) / (v.cent - u.cent);
        const double p = pressureAt(std::exp(x));
        if (p <= 0.0) break;
        const Measured m = miss(t, std::exp(x), p);
        ++b.runs;
        if (!good(m)) break;
        if (std::abs(m.cent) < std::abs(best.cent)) best = m;
        if ((m.cent > 0.0) == (u.cent > 0.0))
            u = m;
        else
            v = m;
    }
    // LR16 a (neu): die groesste Oeffnung im Dauerzustand ueber dem Ruhespalt dieser Lippe — dort beginnt sie im Ton
    const auto openingOf = [&](const Measured& m) {
        const double h0 = core_models::brass::restGap(*t.performance, m.fl);
        return h0 > 0.0 ? std::max(0.0, m.lipMax) / h0 : 0.0;
    };
    // BS3 a (Patrik S274): die gewaehlte Stelle so pruefen, wie die App sie spielt — mit dem Tonbeginn nach LR16 a (die Lippe
    // beginnt auf ihrer Oeffnung), dieselbe Dauer; haelt sie dort nicht auf ±10 Cent, die naechste stehende Stelle nach Naehe
    // zur Taste. Findet sich keine, bleibt die beste Stelle (der Waechter meldet die Taste; der Fehler liegt dann im Modell).
    const auto holdsLikeApp = [&](const Measured& m) {
        const Measured x = miss(t, m.fl, m.pressure, openingOf(m));
        ++b.runs;
        return good(x) && std::abs(x.cent) <= 10.0;
    };
    if (!holdsLikeApp(best))
    {
        std::vector<std::size_t> series;
        for (std::size_t i = 0; i < points.size(); ++i)
            if (good(points[i]) && points[i].fl != best.fl) series.push_back(i);
        std::stable_sort(series.begin(), series.end(), [&](std::size_t x, std::size_t y) { return std::abs(points[x].cent) < std::abs(points[y].cent); });
        for (const std::size_t i : series)
            if (holdsLikeApp(points[i]))
            {
                best = points[i];
                break;
            }
    }
    b.isSteady = true;
    b.pressurePa = best.pressure;
    b.lip = best.fl / t.target;
    b.cent = best.cent;
    b.levelDbA = best.la;
    b.halfS = best.half;
    b.opening = openingOf(best);
    if (flBest) *flBest = best.fl;
    return b;
}

}  // namespace

BrassTuning brassTuning(const BrassPerformance& performance, const std::vector<int>& onlyKeys, std::vector<BrassKeyReport>* report)
{
    // aus dem ungestimmten Spiel (die gestimmten Kurven wirken beim Stimmen nicht)
    BrassPerformance s = performance;
    s.lipPerNote = s.lipPerNoteSoft = s.lipPerNoteLoud = s.slidePerNote = s.thresholdPerNote = s.endPerNote = core_models::Curve{};
    s.openingPerNote = s.openingPerNoteSoft = s.openingPerNoteLoud = s.tailPerNote = s.dynamicsDb = core_models::Curve{};
    s.lipSharePerNote = core_models::Curve{};
    s.strengthPerLevel.assign(core_models::dynamics::kLevels, core_models::Curve{});
    if (!s.prepared) core_models::brass::prepare(s);
    const bool modal = s.resonator == core_models::brass::Resonator::Modal;
    std::vector<int> notes;
    for (int note = s.noteMin; note <= s.noteMax; ++note)
        if (core_models::brass::playable(s, note) && (onlyKeys.empty() || std::find(onlyKeys.begin(), onlyKeys.end(), note) != onlyKeys.end()))
            notes.push_back(note);
    const double topHz = core_models::brass::targetToneHz(s, s.noteMax);
    const double toHz = std::min(2500.0, 1.4 * topHz + 60.0);
    const double louderFactor = s.ffFactor / s.ppFactor;
    const std::array<double, 3> times = {s.ppFactor, s.ppFactor * std::sqrt(louderFactor), s.ffFactor};  // pp, mf, ff (LR14 a)

    // Posaune: der Ton im Tal je Spitze ueber ein Gitter von Zuglagen (der Zug stimmt; Herleitung §9.2)
    constexpr int kGridSize = 22;
    std::vector<std::vector<double>> valleyHz;
    if (s.slideMaxM > 0.0)
    {
        valleyHz.assign(kGridSize, {});
        parallelCancellable(kGridSize, [&](std::size_t i) {
            const Analyse a = analyse(s, s.slideMaxM * static_cast<double>(i) / (kGridSize - 1), 25.0, 1.2 * topHz, toHz);
            for (std::size_t n = 0; n < a.peaks.size(); ++n) valleyHz[i].push_back(valleyOf(a, n).hz);
        });
    }

    std::vector<BrassKeyReport> je(notes.size());
    parallelCancellable(notes.size(), [&](std::size_t ni) {
        const auto start = std::chrono::steady_clock::now();
        BrassKeyReport& r = je[ni];
        r.note = notes[ni];
        r.targetHz = core_models::brass::targetToneHz(s, r.note);
        const double target = r.targetHz;
        const double flFrom = target / 3.0, flTo = 1.2 * target;
        // 1. Zug bzw. Griff und Register
        double extra = 0.0;
        bool inValley = true;
        std::size_t peak = 0;
        bool peakFixed = false;
        if (s.slideMaxM > 0.0)
        {
            // je Spitze die Zuglage, bei der ihr Tal auf der Taste liegt; die kuerzeste gewinnt
            double zChoice = 1e300;
            for (std::size_t n = 0; n < valleyHz[0].size(); ++n)
                for (int i = 0; i + 1 < kGridSize; ++i)
                {
                    const auto& ga = valleyHz[static_cast<std::size_t>(i)];
                    const auto& gb = valleyHz[static_cast<std::size_t>(i + 1)];
                    if (n >= ga.size() || n >= gb.size()) break;
                    const double a = ga[n], b = gb[n];
                    if (a <= 0.0 || b <= 0.0 || (a - target) * (b - target) > 0.0) continue;
                    const double z = s.slideMaxM * (i + std::log(a / target) / std::log(a / b)) / (kGridSize - 1);
                    if (z < zChoice)
                    {
                        zChoice = z;
                        peak = n;
                    }
                    break;
                }
            if (zChoice > 1e299)
            {
                // kein Tal traegt die Taste: der Zug am Anschlag, die Spitze, deren Tal dort am naechsten liegt
                inValley = false;
                double nearest = 1e300;
                for (const int i : {0, kGridSize - 1})
                    for (std::size_t n = 0; n < valleyHz[static_cast<std::size_t>(i)].size(); ++n)
                    {
                        const double a = valleyHz[static_cast<std::size_t>(i)][n];
                        if (a <= 0.0) continue;
                        if (std::abs(cent(a, target)) < nearest)
                        {
                            nearest = std::abs(cent(a, target));
                            peak = n;
                            zChoice = i == 0 ? 0.0 : s.slideMaxM;
                        }
                    }
            }
            extra = std::clamp(zChoice, 0.0, s.slideMaxM);
            peakFixed = true;
        }
        else if (!s.valveM.empty())
        {
            int grip = -1;
            for (const core_models::brass::Key& k : s.keys)
                if (k.note == r.note) grip = k.grip;
            if (grip >= 0)
                for (std::size_t k = 0; k < s.valveM.size(); ++k)
                    if (grip & (1 << k)) extra += s.valveM[k];
        }
        Analyse a = analyse(s, extra, flFrom, flTo, toHz);
        if (!peakFixed) peak = nearestValley(a, target);
        if (s.slideMaxM > 0.0 && inValley)
        {
            // einmal nachgestellt: der Ton ~ 1 / (wirksame Laenge), die Laenge aus dem Tal (Probe S252)
            const Place t = valleyOf(a, peak);
            if (t.pm > 0.0)
            {
                const double whole = static_cast<double>(peak + 1) * s.air().speedOfSound / (2.0 * t.hz);
                extra = std::clamp(extra + whole * (t.hz / target - 1.0), 0.0, s.slideMaxM);
                a = analyse(s, extra, flFrom, flTo, toHz);
            }
            // 34m-10g-2d (S292): um das Tal ist die Schwelle mit zwei Schwingungen fast flach, der Pegel nicht — der Zug laenger,
            // solange die Schwelle auf der Taste hoechstens um `zugZugabe` steigt, hoechstens bis `zugLageCent` ueber die Spitze
            // (die Analyse dabei nur bis zum 3-fachen Ton: `schwelleBei` sucht bis 2,5 · f_L, f_L bis 1,2 · Ton)
            // Liegt der Ton im Tal knapp neben der Taste (kein Ort), zaehlt die Schwelle des Tals
            const bool withRule = s.slideExtra > 0.0 && s.lipTransverseStrength > 0.0;
            const Place startPlace = withRule ? onTone(a, peak, target) : Place{};
            const double s0 = !withRule ? 0.0 : (startPlace.pm > 0.0 ? startPlace.pm : valleyOf(a, peak).pm);
            while (s0 > 0.0 && peak < a.peaks.size() && cent(target, a.peaks[peak].hz) < s.slidePositionCent - 1.0)
            {
                const double step = std::min(4.0, s.slidePositionCent - cent(target, a.peaks[peak].hz));
                const double whole = static_cast<double>(peak + 1) * s.air().speedOfSound / (2.0 * a.peaks[peak].hz);
                const double z = extra + whole * (std::exp2(step / 1200.0) - 1.0);
                if (z > s.slideMaxM) break;
                Analyse b = analyse(s, z, flFrom, flTo, std::min(toHz, 3.0 * target));
                const double s1 = onTone(b, peak, target).pm;
                if (peak >= b.peaks.size() || s1 <= 0.0 || s1 > (1.0 + s.slideExtra) * s0) break;
                extra = z;
                a = std::move(b);
            }
        }
        r.extraM = extra;
        r.peak = static_cast<int>(peak) + 1;
        const Place valley = valleyOf(a, peak);
        Place place = onTone(a, peak, target);
        r.placeOnTone = place.pm > 0.0;
        if (!r.placeOnTone)
        {
            place = valley;
            // 34m-10g-2d: mit zwei Schwingungen springt der Ton an der Schwelle ueber die Taste hinweg (vom Ast unter der Spitze auf
            // den darueber) — dann die Stelle des Registers, deren Ton der Taste am naechsten liegt; das Feld reicht von ihr bis zum Tal
            if (s.lipTransverseStrength > 0.0)
                for (const Place& o : a.places)
                    if (o.n == peak && std::abs(cent(o.hz, target)) < std::abs(cent(place.hz, target))) place = o;
        }
        r.valleyCent = valley.pm > 0.0 ? cent(valley.hz, target) : 0.0;
        r.thresholdPa = place.pm;
        if (place.pm <= 0.0)
        {
            r.endReason = "das Register spricht bei keiner Lippenfrequenz zuerst an";
            r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            return;
        }
        // 2. das Kennfeld vom Ort bis zum Tal, je 4 % darueber hinaus (ohne Ort auf der Taste 12 % unter das Tal)
        const double valleyFl = valley.pm > 0.0 ? valley.fl : place.fl;
        const double fieldFrom = std::min(place.fl, valleyFl) * std::exp(r.placeOnTone ? -0.04 : -0.12);
        const double fieldTo = std::max(place.fl, valleyFl) * std::exp(0.04);
        Key t{&s, r.note, target, extra, modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0)};
        std::array<double, 3> fl = {place.fl, place.fl, place.fl};
        const double cap = s.pressureMaxPa > 0.0 ? s.pressureMaxPa : 1e300;  // BF2 a
        const auto fixed = [cap](double p) { return [p = std::min(p, cap)](double) { return p; }; };
        // BS2 a: das mf mit der Schwelle an jeder Lippe (wie die Probe trompete_sw2); S der Taste ist die Schwelle an der
        // gestimmten mf-Lippe, pp und ff mit diesem S fest (der Kern kennt eine Schwelle je Taste)
        double sKey = place.pm;
        const LipLinear lip = lipFrom(s);
        r.strength[1] = field(t, fieldFrom, fieldTo, [&](double x) { return std::min(cap, times[1] * thresholdAt(a.grid, lip, x).pressurePa); }, &fl[1]);
        if (r.strength[1].isSteady) sKey = r.strength[1].pressurePa < cap ? r.strength[1].pressurePa / times[1] : thresholdAt(a.grid, lip, fl[1]).pressurePa;
        r.thresholdPa = sKey;
        for (const std::size_t k : {std::size_t{0}, std::size_t{2}}) r.strength[k] = field(t, fieldFrom, fieldTo, fixed(times[k] * sKey), &fl[k]);
        // 3. das Ende der Kennlinie: der erste Abfall ueber dem mf (Ton haelt nicht oder der Pegel faellt um mehr als 3 dB),
        //    die Lippe wie im Ton zwischen den gestimmten Staerken
        const auto lipAt = [&](double m) {
            const double e = std::clamp(std::log(m / times[0]) / std::log(times[2] / times[0]), 0.0, 1.0);
            const auto x = [&](std::size_t k) { return r.strength[k].isSteady ? fl[k] : fl[1]; };
            return e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5;
        };
        // LR16 a (neu, S271): das Ende mit dem Beginn des Tons — die Lippe beim Loesen auf ihrer groessten Oeffnung, wie im Kern
        // zwischen den gestimmten Staerken (Herleitung Tonbeginn §10)
        const auto openingAt = [&](double m) {
            const double e = std::clamp(std::log(m / times[0]) / std::log(times[2] / times[0]), 0.0, 1.0);
            const auto x = [&](std::size_t k) { return r.strength[k].isSteady ? r.strength[k].opening : r.strength[1].opening; };
            return std::max(0.0, e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5);
        };
        double laPrevious = r.strength[1].isSteady ? r.strength[1].levelDbA : -200.0;
        double lastGood = times[1] * sKey;
        r.endReason = "kein Ende";
        bool hasFallen = false;
        const double highest = s.pressureMaxPa > 0.0 ? s.pressureMaxPa : kMaxPa;
        bool atCap = s.pressureMaxPa > 0.0 && times[1] * sKey >= highest;
        if (atCap) lastGood = highest;
        for (const double gridValue : {2.25, 2.5, 2.75, 3.0, 3.2, 3.4, 3.6, 3.8, 4.0, 4.5, 5.0, 6.0, 8.0, 10.0})
        {
            if (gridValue <= times[1]) continue;
            if (atCap || (gridValue * sKey > highest && s.pressureMaxPa <= 0.0)) break;
            // BF2 a: der letzte Punkt liegt am Deckel
            atCap = gridValue * sKey >= highest;
            const double m = atCap ? highest / sKey : gridValue;
            const Measured x = miss(t, lipAt(m), m * sKey, openingAt(m));
            const bool holds = x.isFinite && x.hz > 0.0 && x.correct && x.strokeRel > 0.5;
            if (!holds || (laPrevious > -199.0 && x.la < laPrevious - 3.0))
            {
                r.endReason = holds ? "Pegel faellt" : "Ton haelt nicht";
                r.endFactor = m;
                hasFallen = true;
                break;
            }
            laPrevious = x.la;
            lastGood = m * sKey;
        }
        r.endPa = lastGood;
        if (!hasFallen) r.endFactor = lastGood / sKey;
        // liegt das Ende unter ff, wird ff dort gestimmt (LR14 a, LR17 a: ff endet am ersten Abfall)
        if (hasFallen && r.endPa < std::min(cap, times[2] * sKey)) r.strength[2] = field(t, fieldFrom, fieldTo, fixed(r.endPa), &fl[2]);
        // 4. BW4 a: der Ausklang im pp (dort klingt die Taste am laengsten; ohne pp im mf) — gehalten wie im Kennfeld, nach
        //    dem Ende bis 6 s gerechnet; Bezug die Spitze des Drucks in 1 m in den letzten 0,2 s des Haltens, das Ende dort, wo
        //    der Betrag dauerhaft 60 dB darunter bleibt (das Absetzen eingeschlossen)
        checkCancel();
        const std::size_t k = r.strength[0].isSteady ? 0 : 1;
        if (r.strength[k].isSteady)
        {
            BrassStroke stroke;
            stroke.chain = {{0.0, t.note, t.target}};
            stroke.expression = 0.5 * static_cast<double>(k);
            stroke.holdS = t.durationS;
            stroke.rate = kRate;
            const BrassController st{{fl[k] / t.target}, {t.extra}, r.strength[k].pressurePa, r.strength[k].opening};
            BrassInner inner;
            std::vector<float> tone;
            core_models::brass::computeBrassToneControlled(s, stroke, st, tone, static_cast<std::int64_t>(std::llround((t.durationS + kReleaseTailEndS) * kRate)),
                                                 &inner);
            const auto end = static_cast<std::size_t>(std::llround(t.durationS * kRate));
            double reference = 0.0;
            for (std::size_t i = end - static_cast<std::size_t>(0.2 * kRate); i < end && i < inner.sum.size(); ++i)
                reference = std::max(reference, std::abs(inner.sum[i]));
            std::size_t last = end;
            for (std::size_t i = end; i < inner.sum.size(); ++i)
                if (std::abs(inner.sum[i]) > 1e-3 * reference) last = i;
            r.tailS = reference > 0.0 ? static_cast<double>(last + 1 - end) / kRate : 0.0;
        }
        r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    });

    BrassTuning st;
    for (core_models::Curve* k : {&st.lip, &st.lipSoft, &st.lipLoud, &st.tension, &st.threshold, &st.end, &st.opening, &st.openingSoft,
                           &st.openingLoud, &st.tail})
    {
        k->evidenceLevel = core_models::EvidenceLevel::Calculation;
        k->sources = {"lumiviz"};  // 34m-9 (WZ1 a, wie die Zunge): gestimmt von LumiViz
        k->origin = "tuned through the model (34m-7d, 34m-8): register and slide or fingering from the threshold analysis at the impedance "
                      "the lip sees in the core, the threshold where the note at threshold lies on the key (LR14 a), the lip per strength in a "
                      "map of the lip resonance at the steady state, its largest opening there (LR16 a), the end of the characteristic as its "
                      "first drop with the lip starting open, the release time at pp down to -60 dB (BW4 a); one point per key";
    }
    for (const BrassKeyReport& r : je)
    {
        if (r.thresholdPa <= 0.0) continue;
        const double center = r.strength[1].isSteady ? r.strength[1].lip : (r.strength[0].isSteady ? r.strength[0].lip : r.strength[2].lip);
        const auto lip = [&](std::size_t k) { return r.strength[k].isSteady ? r.strength[k].lip : (center > 0.0 ? center : 1.0); };
        st.lip.points.push_back({r.note, lip(1)});
        st.lipSoft.points.push_back({r.note, lip(0)});
        st.lipLoud.points.push_back({r.note, lip(2)});
        st.tension.points.push_back({r.note, r.extraM});
        st.threshold.points.push_back({r.note, r.thresholdPa});
        st.end.points.push_back({r.note, r.endPa});
        const double oCenter = r.strength[1].isSteady ? r.strength[1].opening : (r.strength[0].isSteady ? r.strength[0].opening : r.strength[2].opening);
        const auto opening = [&](std::size_t k) { return r.strength[k].isSteady ? r.strength[k].opening : oCenter; };
        st.opening.points.push_back({r.note, opening(1)});
        st.openingSoft.points.push_back({r.note, opening(0)});
        st.openingLoud.points.push_back({r.note, opening(2)});
        st.tail.points.push_back({r.note, r.tailS > 0.0 ? r.tailS : 1.0});
    }
    // BD1 a, BD2 a, BD3 a (S272): die zweite Runde mit allen gestimmten Kurven — je Taste Stufe → Staerke und Dynamik am
    // Dauerton (wie ZV10 a an der Zunge)
    core_models::brass::BrassPerformance included = s;
    included.lipPerNote = st.lip;
    included.lipPerNoteSoft = st.lipSoft;
    included.lipPerNoteLoud = st.lipLoud;
    included.slidePerNote = st.tension;
    included.thresholdPerNote = st.threshold;
    included.endPerNote = st.end;
    included.openingPerNote = st.opening;
    included.openingPerNoteSoft = st.openingSoft;
    included.openingPerNoteLoud = st.openingLoud;
    included.tailPerNote = st.tail;
    std::vector<int> tuned;
    for (const BrassKeyReport& r : je)
        if (r.thresholdPa > 0.0) tuned.push_back(r.note);
    std::vector<Dynamics> dyn(tuned.size());
    parallelCancellable(tuned.size(), [&](std::size_t i) {
        dyn[i] = measureDynamics([&](double e) { return sustainedToneLevel(included, tuned[i], e); });
    });
    st.strengthPerLevel.assign(core_models::dynamics::kLevels, core_models::Curve{});
    for (core_models::Curve* k : {&st.dynamics})
    {
        k->evidenceLevel = core_models::EvidenceLevel::Calculation;
        k->sources = {"lumiviz"};
        k->origin = "tuned through the model (BD3 a, S272): the steady tone of the key at expression 0 against 1, K-weighted "
                      "level in 1 m of the last 0.6 s; one point per key";
    }
    for (core_models::Curve& k : st.strengthPerLevel)
    {
        k.evidenceLevel = core_models::EvidenceLevel::Calculation;
        k.sources = {"lumiviz"};
        k.origin = "tuned through the model (BD1 a, BD2 a, S272): the expression at which the steady tone of the key sounds this "
                     "many dB quieter than at 1 (messeDynamik, within 0.05 dB); 0 below the dynamics; one point per key";
    }
    for (std::size_t i = 0; i < tuned.size(); ++i)
    {
        st.dynamics.points.push_back({tuned[i], dyn[i].dynamicsDb});
        for (std::size_t k = 0; k < st.strengthPerLevel.size(); ++k)
            st.strengthPerLevel[k].points.push_back({tuned[i], dyn[i].strengthPerLevel[k]});
    }
    // ST1-2 a (S282): die dritte Runde — der Anteil der Lippe am gespielten Ton, mit allen gestimmten Kurven
    included.dynamicsDb = st.dynamics;
    included.strengthPerLevel = st.strengthPerLevel;
    st.lipShare = lipShareCurve(included, notes);
    if (report) *report = std::move(je);
    return st;
}

core_models::Curve lipShareCurve(const core_models::brass::BrassPerformance& s, const std::vector<int>& onlyKeys)
{
    std::vector<int> notes = onlyKeys;
    if (notes.empty())
        for (int note = s.noteMin; note <= s.noteMax; ++note)
            if (core_models::brass::playable(s, note)) notes.push_back(note);
    std::vector<double> share(notes.size(), 1.0);
    parallelCancellable(notes.size(), [&](std::size_t i) { share[i] = lipShare(s, notes[i]); });
    core_models::Curve k;
    k.evidenceLevel = core_models::EvidenceLevel::Calculation;
    k.sources = {"lumiviz"};
    k.origin = "tuned through the model (ST1-2 a, S282): the steady tone of the key at mf with the lane lip at +10 and -10 cent, "
                 "the change of the played pitch over 20 cent (tonhoeheNahe); one point per key";
    for (std::size_t i = 0; i < notes.size(); ++i) k.points.push_back({notes[i], share[i]});
    return k;
}

double lipShare(const core_models::brass::BrassPerformance& s, int note)
{
    const double target = core_models::brass::targetToneHz(s, note);
    const double duration = s.resonator == core_models::brass::Resonator::Modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0);
    const auto tone = [&](double lip) {
        checkCancel();
        BrassStroke a;
        a.chain = {{0.0, note, target}};
        a.expression = 0.5;
        a.holdS = duration + 1.0;
        a.rate = kRate;
        a.lipCent = lip;
        BrassInner inner;
        std::vector<float> t;
        core_models::brass::computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * kRate), &inner);
        return pitchNear(inner.sum, target, 1.0);
    };
    const double high = tone(kLipShareMeasurementCent), low = tone(-kLipShareMeasurementCent);
    if (high <= 0.0 || low <= 0.0) return 1.0;  // kein Ton: wie ohne Stimmung
    return cent(high, low) / (2.0 * kLipShareMeasurementCent);
}

double sustainedToneLevel(const core_models::brass::BrassPerformance& s, int note, double expression)
{
    checkCancel();
    const double target = core_models::brass::targetToneHz(s, note);
    const double duration = s.resonator == core_models::brass::Resonator::Modal ? 12.0 : (target < 300.0 ? 6.0 : 4.0);
    BrassStroke a;
    a.chain = {{0.0, note, target}};
    a.expression = expression;
    a.holdS = duration + 1.0;
    a.rate = kRate;
    BrassInner inner;
    inner.rememberCup = true;
    std::vector<float> t;
    core_models::brass::computeBrassTone(s, a, t, static_cast<std::int64_t>(duration * kRate), &inner);
    return measureRun(inner, duration, core_models::brass::blowingPressure(s, note, expression)).sound.lk;
}

Tuner brassTuner()
{
    using namespace core_models::brass;
    return Tuner{std::string(kCoreName), [](const core_models::Factory&, const core_models::Values& values, const std::vector<std::string>& names) {
                       TunedValues out;
                       const std::string_view all[] = {kLip,     kLipSoft,    kLipLoud,    kSlide,      kThreshold,
                                                        kEnd,      kOpening,      kOpeningSoft, kOpeningLoud, kTail,
                                                        core_models::dynamics::kDynamics};
                       bool velocityLevel = false;
                       for (int k = 0; k < core_models::dynamics::kLevels; ++k) velocityLevel = velocityLevel || contains(names, core_models::dynamics::levelName(k));
                       if (!velocityLevel && std::none_of(std::begin(all), std::end(all), [&](std::string_view n) { return contains(names, n); }))
                       {
                           // ST1-2 a: allein der Anteil der Lippe — er steht zuletzt und misst mit den gestimmten Kurven der Werte
                           if (contains(names, kLipShare)) out.emplace_back(std::string(kLipShare), lipShareCurve(performanceFrom(values)));
                           return out;
                       }
                       // alle sechs entstehen zusammen (die Lippe an Zuglage bzw. Griff, Schwelle und Ende der Taste)
                       const BrassTuning st = brassTuning(performanceFrom(values));
                       const auto give = [&](std::string_view name, const core_models::Curve& k) {
                           if (contains(names, name)) out.emplace_back(std::string(name), k);
                       };
                       give(kLip, st.lip);
                       give(kLipSoft, st.lipSoft);
                       give(kLipLoud, st.lipLoud);
                       give(kSlide, st.tension);
                       give(kThreshold, st.threshold);
                       give(kEnd, st.end);
                       give(kOpening, st.opening);
                       give(kOpeningSoft, st.openingSoft);
                       give(kOpeningLoud, st.openingLoud);
                       give(kTail, st.tail);
                       for (int k = 0; k < core_models::dynamics::kLevels; ++k)
                           give(core_models::dynamics::levelName(k), st.strengthPerLevel[static_cast<std::size_t>(k)]);
                       give(core_models::dynamics::kDynamics, st.dynamics);
                       give(kLipShare, st.lipShare);
                       return out;
                   }};
}

}  // namespace lumi::messung
