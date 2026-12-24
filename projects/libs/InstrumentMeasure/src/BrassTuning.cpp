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

namespace lumi::messung
{

using core_models::Complex;
using core_models::blech::BlechAnschlag;
using core_models::blech::BlechInnen;
using core_models::blech::BlechSpiel;
using core_models::blech::BlechSteuerung;

BlechTon messeBlechTon(const BlechInnen& innen, const BlechAnschlag& a, std::int64_t frames)
{
    // IC Blech.cpp:204–225 (die Zeitpunkte wie dort: `halten` in Frames, gerundet)
    BlechTon m;
    if (frames <= 0 || a.rate <= 0 || a.kette.empty() || innen.summe.size() < static_cast<std::size_t>(frames)) return m;
    const double fs = a.rate;
    const auto halten = static_cast<std::int64_t>(std::llround(a.haltenS * fs));
    m.kesselSchwankung = innen.kesselMax > innen.kesselMin ? (innen.kesselMax - innen.kesselMin) / std::max(1.0, innen.druckMax) : 0.0;
    // die Tonhoehe im gehaltenen Teil der letzten Note
    const double ab = std::max(a.kette.back().abS + 0.1, 0.5 * a.haltenS);
    const auto von = static_cast<std::size_t>(std::clamp(ab, 0.0, a.haltenS) * fs);
    const auto bis = static_cast<std::size_t>(std::min<std::int64_t>(frames, halten));
    if (bis > von + 4800)
    {
        const std::vector<double> stueck(innen.summe.begin() + static_cast<std::ptrdiff_t>(von), innen.summe.begin() + static_cast<std::ptrdiff_t>(bis));
        const Tonhoehe th = tonhoehe(stueck, a.rate, 25.0, 2000.0);
        std::vector<double> hz;
        for (const double f : th.hz)
            if (f > 0.0) hz.push_back(f);
        if (hz.size() > th.hz.size() / 2)
        {
            std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
            m.spielHz = hz[hz.size() / 2];
            m.schwingt = true;
        }
    }
    return m;
}

BlechTon messeBlech(const BlechSpiel& spiel, const BlechAnschlag& a, std::int64_t frames, std::vector<float>* ton)
{
    std::vector<float> t;
    BlechInnen innen;
    core_models::blech::rechneBlechTon(spiel, a, t, frames, &innen);
    const BlechTon m = messeBlechTon(innen, a, frames);
    if (ton != nullptr) *ton = std::move(t);
    return m;
}

BlechTon messeBlechGesteuert(const BlechSpiel& spiel, const BlechAnschlag& a, const BlechSteuerung& st, std::int64_t frames,
                             std::vector<float>* ton)
{
    std::vector<float> t;
    BlechInnen innen;
    core_models::blech::rechneBlechTonGesteuert(spiel, a, st, t, frames, &innen);
    const BlechTon m = messeBlechTon(innen, a, frames);
    if (ton != nullptr) *ton = std::move(t);
    return m;
}

namespace
{

constexpr int kRate = 48000;
/// BW4 a: so lange nach dem Ende des Haltens wird der Ausklang hoechstens gerechnet (am Kern gemessen bis 1,65 s, S271).
constexpr double kAusklangBisS = 6.0;
/// Der hoechste Blasdruck, den das Ende der Kennlinie prueft (wie die Proben S252).
constexpr double kHoechstPa = 32000.0;

bool enthaelt(const std::vector<std::string>& namen, std::string_view name)
{
    return std::find(namen.begin(), namen.end(), name) != namen.end();
}

double cent(double a, double b) { return 1200.0 * std::log2(a / b); }

// --- Analyse an der Impedanz, die die Lippe im Kern sieht -----------------------------------------------------------

/// Ein Ort der Analyse: bei Lippenfrequenz `fl` spricht die Spitze `n` (Index in den Spitzen, ab 0) zuerst an — mit einer
/// Schwingung oder mit Zug die unter dem Ton, mit zwei an fester Bohrung die naechste.
struct Ort
{
    double fl = 0.0, pm = 0.0, hz = 0.0;
    std::size_t n = 0;
};

struct Analyse
{
    AdmittanzRaster raster;
    std::vector<ImpedanzSpitze> spitzen;
    std::vector<Ort> orte;  ///< nach steigender Lippenfrequenz
};

Analyse analyse(const BlechSpiel& s, double zusatz, double flVon, double flBis, double bisHz)
{
    Analyse a;
    a.raster = rasterAus(
        [&](double f) {
            pruefeAbbruch();  // je Frequenz: das Raster einer Zuglage rechnet Sekunden
            return core_models::blech::impedanzImKern(s, zusatz, f);
        },
        15.0, bisHz, 0.1, core_models::blech::impedanzImKern(s, zusatz, 0.0).real());
    a.spitzen = spitzenAus(a.raster);
    const LippeLinear l = lippeAus(s);
    for (double fl = flVon; fl < flBis; fl *= 1.002)
    {
        const Schwelle w = schwelleBei(a.raster, l, fl);
        if (w.druckPa <= 0.0 || a.spitzen.empty()) continue;
        std::size_t n = 0;
        while (n + 1 < a.spitzen.size() && a.spitzen[n + 1].hz < w.hz) ++n;
        if (s.lippeQuerStaerke > 0.0 && s.zugMaxM <= 0.0)
        {
            // 34m-10g-2d (S292): mit zwei Schwingungen liegt der Ton an der festen Bohrung auch unter seiner Spitze — das Register
            // ist die naechste. Mit Zug nicht: dort waehlt der Stimmer die Lage, und das Tal unter der Spitze ist leise
            if (n + 1 < a.spitzen.size() && cent(a.spitzen[n + 1].hz, w.hz) < cent(w.hz, a.spitzen[n].hz)) ++n;
        }
        else if (a.spitzen[n].hz > w.hz)
            continue;
        a.orte.push_back({fl, w.druckPa, w.hz, n});
    }
    return a;
}

/// Das Tal der Spitze n: die kleinste Schwelle, an der sie zuerst anspricht.
Ort talVon(const Analyse& a, std::size_t n)
{
    Ort t;
    for (const Ort& o : a.orte)
        if (o.n == n && (t.pm == 0.0 || o.pm < t.pm)) t = o;
    return t;
}

/// Der Ort mit der kleinsten Schwelle, an dem der Ton der Spitze n an der Schwelle auf `hz` liegt (zwischen Nachbarn).
Ort aufTon(const Analyse& a, std::size_t n, double hz)
{
    Ort best;
    for (std::size_t i = 0; i + 1 < a.orte.size(); ++i)
    {
        const Ort &u = a.orte[i], &v = a.orte[i + 1];
        if (u.n != n || v.n != n || v.fl > u.fl * 1.003 || std::abs(cent(v.hz, u.hz)) > 5.0 || (u.hz - hz) * (v.hz - hz) > 0.0) continue;
        const double t = (hz - u.hz) / (v.hz - u.hz);
        const double pm = u.pm + t * (v.pm - u.pm);
        if (best.pm == 0.0 || pm < best.pm) best = {u.fl + t * (v.fl - u.fl), pm, hz, n};
    }
    return best;
}

/// Die Spitze, deren Tal der Taste am naechsten liegt.
std::size_t naechstesTal(const Analyse& a, double ziel)
{
    std::size_t wahl = 0;
    double nah = 1e300;
    for (std::size_t n = 0; n < a.spitzen.size(); ++n)
    {
        const Ort t = talVon(a, n);
        if (t.pm <= 0.0) continue;
        const double c = std::abs(cent(t.hz, ziel));
        if (c < nah)
        {
            nah = c;
            wahl = n;
        }
    }
    return wahl;
}

// --- Messen am Lauf: `BlechMessung::messeLauf` --------------------------------------------------------------------------

/// Ein Punkt im Kennfeld: ein Lauf des Kerns mit fester Lippe und festem Blasdruck, gemessen.
struct Mess
{
    bool endlich = false, steht = false, richtig = false;
    double fl = 0.0, druck = 0.0, hz = 0.0, cent = 0.0, hubRel = 0.0, la = -200.0, halb = -1.0;
    double lippeMax = 0.0;  ///< groesste Auslenkung der Lippe im letzten Fuenftel, m (LR16 a)
};

/// Was je Taste fest steht, waehrend die Lippe gesucht wird.
struct Taste
{
    const BlechSpiel* spiel = nullptr;
    int note = 0;
    double ziel = 0.0, zusatz = 0.0, dauerS = 4.0;
};

Mess miss(const Taste& t, double fl, double druck, double lippeAnfang = 0.0)
{
    pruefeAbbruch();
    Mess m;
    m.fl = fl;
    m.druck = druck;
    BlechAnschlag a;
    a.kette = {{0.0, t.note, t.ziel}};
    a.expression = 0.5;
    a.haltenS = t.dauerS + 1.0;
    a.rate = kRate;
    const BlechSteuerung st{{fl / t.ziel}, {t.zusatz}, druck, lippeAnfang};
    BlechInnen innen;
    innen.kesselMerken = true;
    std::vector<float> ton;
    core_models::blech::rechneBlechTonGesteuert(*t.spiel, a, st, ton, static_cast<std::int64_t>(std::llround(t.dauerS * kRate)), &innen);
    const BlechLauf l = messeLauf(innen, t.dauerS, druck);
    m.lippeMax = innen.lippeMax;
    m.endlich = l.endlich;
    m.hubRel = l.hubRel;
    m.hz = l.hz;
    if (m.hz <= 0.0) return m;
    m.cent = cent(m.hz, t.ziel);
    m.richtig = std::abs(m.cent) <= 60.0;
    m.steht = l.steht;
    m.la = l.schall.la;
    m.halb = l.einschwingS;
    return m;
}

/// Das Kennfeld der Lippenfrequenz in Schritten von 0,5 % mit dem Blasdruck `druckBei(fl)` (fest oder je Lippe; 0 = die
/// Stelle faellt aus); die beste Stelle (stehender Ton des richtigen Registers, der Taste am naechsten), dann innerhalb
/// des Paars um sie nachgeschaerft (zwei Schritte linear in Cent, nur zwischen Nachbarn mit stehendem Ton und
/// Vorzeichenwechsel).
BlechStaerkeBericht feld(const Taste& t, double flVon, double flBis, const std::function<double(double)>& druckBei, double* flBest)
{
    BlechStaerkeBericht b;
    std::vector<Mess> punkte;
    for (double fl = flVon; fl <= flBis * 1.0001; fl *= std::exp(0.005))
    {
        const double p = druckBei(fl);
        if (p > 0.0)
            punkte.push_back(miss(t, fl, p));
        else
            punkte.emplace_back();
    }
    b.laeufe = static_cast<int>(punkte.size());
    const auto gut = [](const Mess& m) { return m.endlich && m.steht && m.richtig; };
    std::ptrdiff_t ib = -1;
    for (std::size_t i = 0; i < punkte.size(); ++i)
    {
        if (!gut(punkte[i])) continue;
        ++b.stellen;
        if (std::abs(punkte[i].cent) <= 10.0) ++b.innerhalb;
        if (ib < 0 || std::abs(punkte[i].cent) < std::abs(punkte[static_cast<std::size_t>(ib)].cent)) ib = static_cast<std::ptrdiff_t>(i);
    }
    if (ib < 0) return b;
    Mess best = punkte[static_cast<std::size_t>(ib)];
    // das Paar um die beste Stelle mit Vorzeichenwechsel
    Mess u, v;
    bool paar = false;
    for (const std::ptrdiff_t j : {ib - 1, ib + 1})
    {
        if (j < 0 || j >= static_cast<std::ptrdiff_t>(punkte.size())) continue;
        const Mess& n = punkte[static_cast<std::size_t>(j)];
        if (gut(n) && (n.cent > 0.0) != (best.cent > 0.0) && std::abs(n.cent - best.cent) < 40.0)
        {
            u = j < ib ? n : best;
            v = j < ib ? best : n;
            paar = true;
            break;
        }
    }
    for (int schritt = 0; paar && schritt < 2 && std::abs(best.cent) > 0.5; ++schritt)
    {
        const double x = std::log(u.fl) + (0.0 - u.cent) * (std::log(v.fl) - std::log(u.fl)) / (v.cent - u.cent);
        const double p = druckBei(std::exp(x));
        if (p <= 0.0) break;
        const Mess m = miss(t, std::exp(x), p);
        ++b.laeufe;
        if (!gut(m)) break;
        if (std::abs(m.cent) < std::abs(best.cent)) best = m;
        if ((m.cent > 0.0) == (u.cent > 0.0))
            u = m;
        else
            v = m;
    }
    // LR16 a (neu): die groesste Oeffnung im Dauerzustand ueber dem Ruhespalt dieser Lippe — dort beginnt sie im Ton
    const auto oeffnungVon = [&](const Mess& m) {
        const double h0 = core_models::blech::ruhespalt(*t.spiel, m.fl);
        return h0 > 0.0 ? std::max(0.0, m.lippeMax) / h0 : 0.0;
    };
    // BS3 a (Patrik S274): die gewaehlte Stelle so pruefen, wie die App sie spielt — mit dem Tonbeginn nach LR16 a (die Lippe
    // beginnt auf ihrer Oeffnung), dieselbe Dauer; haelt sie dort nicht auf ±10 Cent, die naechste stehende Stelle nach Naehe
    // zur Taste. Findet sich keine, bleibt die beste Stelle (der Waechter meldet die Taste; der Fehler liegt dann im Modell).
    const auto haeltWieDieApp = [&](const Mess& m) {
        const Mess x = miss(t, m.fl, m.druck, oeffnungVon(m));
        ++b.laeufe;
        return gut(x) && std::abs(x.cent) <= 10.0;
    };
    if (!haeltWieDieApp(best))
    {
        std::vector<std::size_t> reihe;
        for (std::size_t i = 0; i < punkte.size(); ++i)
            if (gut(punkte[i]) && punkte[i].fl != best.fl) reihe.push_back(i);
        std::stable_sort(reihe.begin(), reihe.end(), [&](std::size_t x, std::size_t y) { return std::abs(punkte[x].cent) < std::abs(punkte[y].cent); });
        for (const std::size_t i : reihe)
            if (haeltWieDieApp(punkte[i]))
            {
                best = punkte[i];
                break;
            }
    }
    b.steht = true;
    b.druckPa = best.druck;
    b.lippe = best.fl / t.ziel;
    b.cent = best.cent;
    b.pegelDbA = best.la;
    b.halbS = best.halb;
    b.oeffnung = oeffnungVon(best);
    if (flBest) *flBest = best.fl;
    return b;
}

}  // namespace

BlechStimmung blechStimmung(const BlechSpiel& spiel, const std::vector<int>& nurTasten, std::vector<BlechTastenBericht>* bericht)
{
    // aus dem ungestimmten Spiel (die gestimmten Kurven wirken beim Stimmen nicht)
    BlechSpiel s = spiel;
    s.lippeJeNote = s.lippeJeNoteLeise = s.lippeJeNoteLaut = s.zugJeNote = s.schwelleJeNote = s.endeJeNote = core_models::Curve{};
    s.oeffnungJeNote = s.oeffnungJeNoteLeise = s.oeffnungJeNoteLaut = s.nachklangJeNote = s.dynamikDb = core_models::Curve{};
    s.lippenAnteilJeNote = core_models::Curve{};
    s.staerkeJeStufe.assign(core_models::dynamik::kStufen, core_models::Curve{});
    if (!s.vorbereitet) core_models::blech::bereite(s);
    const bool modal = s.resonator == core_models::blech::Resonator::Modal;
    std::vector<int> noten;
    for (int note = s.noteMin; note <= s.noteMax; ++note)
        if (core_models::blech::spielbar(s, note) && (nurTasten.empty() || std::find(nurTasten.begin(), nurTasten.end(), note) != nurTasten.end()))
            noten.push_back(note);
    const double obenHz = core_models::blech::zieltonHz(s, s.noteMax);
    const double bisHz = std::min(2500.0, 1.4 * obenHz + 60.0);
    const double lauterMal = s.ffFaktor / s.ppFaktor;
    const std::array<double, 3> mal = {s.ppFaktor, s.ppFaktor * std::sqrt(lauterMal), s.ffFaktor};  // pp, mf, ff (LR14 a)

    // Posaune: der Ton im Tal je Spitze ueber ein Gitter von Zuglagen (der Zug stimmt; Herleitung §9.2)
    constexpr int kGitter = 22;
    std::vector<std::vector<double>> talHz;
    if (s.zugMaxM > 0.0)
    {
        talHz.assign(kGitter, {});
        parallelAbbrechbar(kGitter, [&](std::size_t i) {
            const Analyse a = analyse(s, s.zugMaxM * static_cast<double>(i) / (kGitter - 1), 25.0, 1.2 * obenHz, bisHz);
            for (std::size_t n = 0; n < a.spitzen.size(); ++n) talHz[i].push_back(talVon(a, n).hz);
        });
    }

    std::vector<BlechTastenBericht> je(noten.size());
    parallelAbbrechbar(noten.size(), [&](std::size_t ni) {
        const auto start = std::chrono::steady_clock::now();
        BlechTastenBericht& r = je[ni];
        r.note = noten[ni];
        r.zielHz = core_models::blech::zieltonHz(s, r.note);
        const double ziel = r.zielHz;
        const double flVon = ziel / 3.0, flBis = 1.2 * ziel;
        // 1. Zug bzw. Griff und Register
        double zusatz = 0.0;
        bool imTal = true;
        std::size_t spitze = 0;
        bool spitzeFest = false;
        if (s.zugMaxM > 0.0)
        {
            // je Spitze die Zuglage, bei der ihr Tal auf der Taste liegt; die kuerzeste gewinnt
            double zWahl = 1e300;
            for (std::size_t n = 0; n < talHz[0].size(); ++n)
                for (int i = 0; i + 1 < kGitter; ++i)
                {
                    const auto& ga = talHz[static_cast<std::size_t>(i)];
                    const auto& gb = talHz[static_cast<std::size_t>(i + 1)];
                    if (n >= ga.size() || n >= gb.size()) break;
                    const double a = ga[n], b = gb[n];
                    if (a <= 0.0 || b <= 0.0 || (a - ziel) * (b - ziel) > 0.0) continue;
                    const double z = s.zugMaxM * (i + std::log(a / ziel) / std::log(a / b)) / (kGitter - 1);
                    if (z < zWahl)
                    {
                        zWahl = z;
                        spitze = n;
                    }
                    break;
                }
            if (zWahl > 1e299)
            {
                // kein Tal traegt die Taste: der Zug am Anschlag, die Spitze, deren Tal dort am naechsten liegt
                imTal = false;
                double nah = 1e300;
                for (const int i : {0, kGitter - 1})
                    for (std::size_t n = 0; n < talHz[static_cast<std::size_t>(i)].size(); ++n)
                    {
                        const double a = talHz[static_cast<std::size_t>(i)][n];
                        if (a <= 0.0) continue;
                        if (std::abs(cent(a, ziel)) < nah)
                        {
                            nah = std::abs(cent(a, ziel));
                            spitze = n;
                            zWahl = i == 0 ? 0.0 : s.zugMaxM;
                        }
                    }
            }
            zusatz = std::clamp(zWahl, 0.0, s.zugMaxM);
            spitzeFest = true;
        }
        else if (!s.ventilM.empty())
        {
            int griff = -1;
            for (const core_models::blech::Taste& k : s.tasten)
                if (k.note == r.note) griff = k.griff;
            if (griff >= 0)
                for (std::size_t k = 0; k < s.ventilM.size(); ++k)
                    if (griff & (1 << k)) zusatz += s.ventilM[k];
        }
        Analyse a = analyse(s, zusatz, flVon, flBis, bisHz);
        if (!spitzeFest) spitze = naechstesTal(a, ziel);
        if (s.zugMaxM > 0.0 && imTal)
        {
            // einmal nachgestellt: der Ton ~ 1 / (wirksame Laenge), die Laenge aus dem Tal (Probe S252)
            const Ort t = talVon(a, spitze);
            if (t.pm > 0.0)
            {
                const double ganz = static_cast<double>(spitze + 1) * s.luft().schall / (2.0 * t.hz);
                zusatz = std::clamp(zusatz + ganz * (t.hz / ziel - 1.0), 0.0, s.zugMaxM);
                a = analyse(s, zusatz, flVon, flBis, bisHz);
            }
            // 34m-10g-2d (S292): um das Tal ist die Schwelle mit zwei Schwingungen fast flach, der Pegel nicht — der Zug laenger,
            // solange die Schwelle auf der Taste hoechstens um `zugZugabe` steigt, hoechstens bis `zugLageCent` ueber die Spitze
            // (die Analyse dabei nur bis zum 3-fachen Ton: `schwelleBei` sucht bis 2,5 · f_L, f_L bis 1,2 · Ton)
            // Liegt der Ton im Tal knapp neben der Taste (kein Ort), zaehlt die Schwelle des Tals
            const bool mitRegel = s.zugZugabe > 0.0 && s.lippeQuerStaerke > 0.0;
            const Ort anfang = mitRegel ? aufTon(a, spitze, ziel) : Ort{};
            const double s0 = !mitRegel ? 0.0 : (anfang.pm > 0.0 ? anfang.pm : talVon(a, spitze).pm);
            while (s0 > 0.0 && spitze < a.spitzen.size() && cent(ziel, a.spitzen[spitze].hz) < s.zugLageCent - 1.0)
            {
                const double schritt = std::min(4.0, s.zugLageCent - cent(ziel, a.spitzen[spitze].hz));
                const double ganz = static_cast<double>(spitze + 1) * s.luft().schall / (2.0 * a.spitzen[spitze].hz);
                const double z = zusatz + ganz * (std::exp2(schritt / 1200.0) - 1.0);
                if (z > s.zugMaxM) break;
                Analyse b = analyse(s, z, flVon, flBis, std::min(bisHz, 3.0 * ziel));
                const double s1 = aufTon(b, spitze, ziel).pm;
                if (spitze >= b.spitzen.size() || s1 <= 0.0 || s1 > (1.0 + s.zugZugabe) * s0) break;
                zusatz = z;
                a = std::move(b);
            }
        }
        r.zusatzM = zusatz;
        r.spitze = static_cast<int>(spitze) + 1;
        const Ort tal = talVon(a, spitze);
        Ort ort = aufTon(a, spitze, ziel);
        r.ortAufTon = ort.pm > 0.0;
        if (!r.ortAufTon)
        {
            ort = tal;
            // 34m-10g-2d: mit zwei Schwingungen springt der Ton an der Schwelle ueber die Taste hinweg (vom Ast unter der Spitze auf
            // den darueber) — dann die Stelle des Registers, deren Ton der Taste am naechsten liegt; das Feld reicht von ihr bis zum Tal
            if (s.lippeQuerStaerke > 0.0)
                for (const Ort& o : a.orte)
                    if (o.n == spitze && std::abs(cent(o.hz, ziel)) < std::abs(cent(ort.hz, ziel))) ort = o;
        }
        r.talCent = tal.pm > 0.0 ? cent(tal.hz, ziel) : 0.0;
        r.schwellePa = ort.pm;
        if (ort.pm <= 0.0)
        {
            r.endeGrund = "das Register spricht bei keiner Lippenfrequenz zuerst an";
            r.sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            return;
        }
        // 2. das Kennfeld vom Ort bis zum Tal, je 4 % darueber hinaus (ohne Ort auf der Taste 12 % unter das Tal)
        const double talFl = tal.pm > 0.0 ? tal.fl : ort.fl;
        const double feldVon = std::min(ort.fl, talFl) * std::exp(r.ortAufTon ? -0.04 : -0.12);
        const double feldBis = std::max(ort.fl, talFl) * std::exp(0.04);
        Taste t{&s, r.note, ziel, zusatz, modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0)};
        std::array<double, 3> fl = {ort.fl, ort.fl, ort.fl};
        const double deckel = s.druckHoechstPa > 0.0 ? s.druckHoechstPa : 1e300;  // BF2 a
        const auto fest = [deckel](double p) { return [p = std::min(p, deckel)](double) { return p; }; };
        // BS2 a: das mf mit der Schwelle an jeder Lippe (wie die Probe trompete_sw2); S der Taste ist die Schwelle an der
        // gestimmten mf-Lippe, pp und ff mit diesem S fest (der Kern kennt eine Schwelle je Taste)
        double sTaste = ort.pm;
        const LippeLinear lippe = lippeAus(s);
        r.staerke[1] = feld(t, feldVon, feldBis, [&](double x) { return std::min(deckel, mal[1] * schwelleBei(a.raster, lippe, x).druckPa); }, &fl[1]);
        if (r.staerke[1].steht) sTaste = r.staerke[1].druckPa < deckel ? r.staerke[1].druckPa / mal[1] : schwelleBei(a.raster, lippe, fl[1]).druckPa;
        r.schwellePa = sTaste;
        for (const std::size_t k : {std::size_t{0}, std::size_t{2}}) r.staerke[k] = feld(t, feldVon, feldBis, fest(mal[k] * sTaste), &fl[k]);
        // 3. das Ende der Kennlinie: der erste Abfall ueber dem mf (Ton haelt nicht oder der Pegel faellt um mehr als 3 dB),
        //    die Lippe wie im Ton zwischen den gestimmten Staerken
        const auto lippeBei = [&](double m) {
            const double e = std::clamp(std::log(m / mal[0]) / std::log(mal[2] / mal[0]), 0.0, 1.0);
            const auto x = [&](std::size_t k) { return r.staerke[k].steht ? fl[k] : fl[1]; };
            return e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5;
        };
        // LR16 a (neu, S271): das Ende mit dem Beginn des Tons — die Lippe beim Loesen auf ihrer groessten Oeffnung, wie im Kern
        // zwischen den gestimmten Staerken (Herleitung Tonbeginn §10)
        const auto oeffnungBei = [&](double m) {
            const double e = std::clamp(std::log(m / mal[0]) / std::log(mal[2] / mal[0]), 0.0, 1.0);
            const auto x = [&](std::size_t k) { return r.staerke[k].steht ? r.staerke[k].oeffnung : r.staerke[1].oeffnung; };
            return std::max(0.0, e < 0.5 ? x(0) + (x(1) - x(0)) * e / 0.5 : x(1) + (x(2) - x(1)) * (e - 0.5) / 0.5);
        };
        double laVor = r.staerke[1].steht ? r.staerke[1].pegelDbA : -200.0;
        double letzteGut = mal[1] * sTaste;
        r.endeGrund = "kein Ende";
        bool gefallen = false;
        const double hoechst = s.druckHoechstPa > 0.0 ? s.druckHoechstPa : kHoechstPa;
        bool amDeckel = s.druckHoechstPa > 0.0 && mal[1] * sTaste >= hoechst;
        if (amDeckel) letzteGut = hoechst;
        for (const double gitter : {2.25, 2.5, 2.75, 3.0, 3.2, 3.4, 3.6, 3.8, 4.0, 4.5, 5.0, 6.0, 8.0, 10.0})
        {
            if (gitter <= mal[1]) continue;
            if (amDeckel || (gitter * sTaste > hoechst && s.druckHoechstPa <= 0.0)) break;
            // BF2 a: der letzte Punkt liegt am Deckel
            amDeckel = gitter * sTaste >= hoechst;
            const double m = amDeckel ? hoechst / sTaste : gitter;
            const Mess x = miss(t, lippeBei(m), m * sTaste, oeffnungBei(m));
            const bool haelt = x.endlich && x.hz > 0.0 && x.richtig && x.hubRel > 0.5;
            if (!haelt || (laVor > -199.0 && x.la < laVor - 3.0))
            {
                r.endeGrund = haelt ? "Pegel faellt" : "Ton haelt nicht";
                r.endeMal = m;
                gefallen = true;
                break;
            }
            laVor = x.la;
            letzteGut = m * sTaste;
        }
        r.endePa = letzteGut;
        if (!gefallen) r.endeMal = letzteGut / sTaste;
        // liegt das Ende unter ff, wird ff dort gestimmt (LR14 a, LR17 a: ff endet am ersten Abfall)
        if (gefallen && r.endePa < std::min(deckel, mal[2] * sTaste)) r.staerke[2] = feld(t, feldVon, feldBis, fest(r.endePa), &fl[2]);
        // 4. BW4 a: der Ausklang im pp (dort klingt die Taste am laengsten; ohne pp im mf) — gehalten wie im Kennfeld, nach
        //    dem Ende bis 6 s gerechnet; Bezug die Spitze des Drucks in 1 m in den letzten 0,2 s des Haltens, das Ende dort, wo
        //    der Betrag dauerhaft 60 dB darunter bleibt (das Absetzen eingeschlossen)
        pruefeAbbruch();
        const std::size_t k = r.staerke[0].steht ? 0 : 1;
        if (r.staerke[k].steht)
        {
            BlechAnschlag anschlag;
            anschlag.kette = {{0.0, t.note, t.ziel}};
            anschlag.expression = 0.5 * static_cast<double>(k);
            anschlag.haltenS = t.dauerS;
            anschlag.rate = kRate;
            const BlechSteuerung st{{fl[k] / t.ziel}, {t.zusatz}, r.staerke[k].druckPa, r.staerke[k].oeffnung};
            BlechInnen innen;
            std::vector<float> ton;
            core_models::blech::rechneBlechTonGesteuert(s, anschlag, st, ton, static_cast<std::int64_t>(std::llround((t.dauerS + kAusklangBisS) * kRate)),
                                                 &innen);
            const auto ende = static_cast<std::size_t>(std::llround(t.dauerS * kRate));
            double bezug = 0.0;
            for (std::size_t i = ende - static_cast<std::size_t>(0.2 * kRate); i < ende && i < innen.summe.size(); ++i)
                bezug = std::max(bezug, std::abs(innen.summe[i]));
            std::size_t letzte = ende;
            for (std::size_t i = ende; i < innen.summe.size(); ++i)
                if (std::abs(innen.summe[i]) > 1e-3 * bezug) letzte = i;
            r.nachklangS = bezug > 0.0 ? static_cast<double>(letzte + 1 - ende) / kRate : 0.0;
        }
        r.sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    });

    BlechStimmung st;
    for (core_models::Curve* k : {&st.lippe, &st.lippeLeise, &st.lippeLaut, &st.zug, &st.schwelle, &st.ende, &st.oeffnung, &st.oeffnungLeise,
                           &st.oeffnungLaut, &st.nachklang})
    {
        k->evidenceLevel = core_models::EvidenceLevel::Calculation;
        k->sources = {"lumiviz"};  // 34m-9 (WZ1 a, wie die Zunge): gestimmt von LumiViz
        k->origin = "tuned through the model (34m-7d, 34m-8): register and slide or fingering from the threshold analysis at the impedance "
                      "the lip sees in the core, the threshold where the note at threshold lies on the key (LR14 a), the lip per strength in a "
                      "map of the lip resonance at the steady state, its largest opening there (LR16 a), the end of the characteristic as its "
                      "first drop with the lip starting open, the release time at pp down to -60 dB (BW4 a); one point per key";
    }
    for (const BlechTastenBericht& r : je)
    {
        if (r.schwellePa <= 0.0) continue;
        const double mitte = r.staerke[1].steht ? r.staerke[1].lippe : (r.staerke[0].steht ? r.staerke[0].lippe : r.staerke[2].lippe);
        const auto lippe = [&](std::size_t k) { return r.staerke[k].steht ? r.staerke[k].lippe : (mitte > 0.0 ? mitte : 1.0); };
        st.lippe.points.push_back({r.note, lippe(1)});
        st.lippeLeise.points.push_back({r.note, lippe(0)});
        st.lippeLaut.points.push_back({r.note, lippe(2)});
        st.zug.points.push_back({r.note, r.zusatzM});
        st.schwelle.points.push_back({r.note, r.schwellePa});
        st.ende.points.push_back({r.note, r.endePa});
        const double oMitte = r.staerke[1].steht ? r.staerke[1].oeffnung : (r.staerke[0].steht ? r.staerke[0].oeffnung : r.staerke[2].oeffnung);
        const auto oeffnung = [&](std::size_t k) { return r.staerke[k].steht ? r.staerke[k].oeffnung : oMitte; };
        st.oeffnung.points.push_back({r.note, oeffnung(1)});
        st.oeffnungLeise.points.push_back({r.note, oeffnung(0)});
        st.oeffnungLaut.points.push_back({r.note, oeffnung(2)});
        st.nachklang.points.push_back({r.note, r.nachklangS > 0.0 ? r.nachklangS : 1.0});
    }
    // BD1 a, BD2 a, BD3 a (S272): die zweite Runde mit allen gestimmten Kurven — je Taste Stufe → Staerke und Dynamik am
    // Dauerton (wie ZV10 a an der Zunge)
    core_models::blech::BlechSpiel mit = s;
    mit.lippeJeNote = st.lippe;
    mit.lippeJeNoteLeise = st.lippeLeise;
    mit.lippeJeNoteLaut = st.lippeLaut;
    mit.zugJeNote = st.zug;
    mit.schwelleJeNote = st.schwelle;
    mit.endeJeNote = st.ende;
    mit.oeffnungJeNote = st.oeffnung;
    mit.oeffnungJeNoteLeise = st.oeffnungLeise;
    mit.oeffnungJeNoteLaut = st.oeffnungLaut;
    mit.nachklangJeNote = st.nachklang;
    std::vector<int> gestimmt;
    for (const BlechTastenBericht& r : je)
        if (r.schwellePa > 0.0) gestimmt.push_back(r.note);
    std::vector<Dynamik> dyn(gestimmt.size());
    parallelAbbrechbar(gestimmt.size(), [&](std::size_t i) {
        dyn[i] = messeDynamik([&](double e) { return dauertonPegel(mit, gestimmt[i], e); });
    });
    st.staerkeJeStufe.assign(core_models::dynamik::kStufen, core_models::Curve{});
    for (core_models::Curve* k : {&st.dynamik})
    {
        k->evidenceLevel = core_models::EvidenceLevel::Calculation;
        k->sources = {"lumiviz"};
        k->origin = "tuned through the model (BD3 a, S272): the steady tone of the key at expression 0 against 1, K-weighted "
                      "level in 1 m of the last 0.6 s; one point per key";
    }
    for (core_models::Curve& k : st.staerkeJeStufe)
    {
        k.evidenceLevel = core_models::EvidenceLevel::Calculation;
        k.sources = {"lumiviz"};
        k.origin = "tuned through the model (BD1 a, BD2 a, S272): the expression at which the steady tone of the key sounds this "
                     "many dB quieter than at 1 (messeDynamik, within 0.05 dB); 0 below the dynamics; one point per key";
    }
    for (std::size_t i = 0; i < gestimmt.size(); ++i)
    {
        st.dynamik.points.push_back({gestimmt[i], dyn[i].dynamikDb});
        for (std::size_t k = 0; k < st.staerkeJeStufe.size(); ++k)
            st.staerkeJeStufe[k].points.push_back({gestimmt[i], dyn[i].staerkeJeStufe[k]});
    }
    // ST1-2 a (S282): die dritte Runde — der Anteil der Lippe am gespielten Ton, mit allen gestimmten Kurven
    mit.dynamikDb = st.dynamik;
    mit.staerkeJeStufe = st.staerkeJeStufe;
    st.lippenAnteil = lippenAnteilKurve(mit, noten);
    if (bericht) *bericht = std::move(je);
    return st;
}

core_models::Curve lippenAnteilKurve(const core_models::blech::BlechSpiel& s, const std::vector<int>& nurTasten)
{
    std::vector<int> noten = nurTasten;
    if (noten.empty())
        for (int note = s.noteMin; note <= s.noteMax; ++note)
            if (core_models::blech::spielbar(s, note)) noten.push_back(note);
    std::vector<double> anteil(noten.size(), 1.0);
    parallelAbbrechbar(noten.size(), [&](std::size_t i) { anteil[i] = lippenAnteil(s, noten[i]); });
    core_models::Curve k;
    k.evidenceLevel = core_models::EvidenceLevel::Calculation;
    k.sources = {"lumiviz"};
    k.origin = "tuned through the model (ST1-2 a, S282): the steady tone of the key at mf with the lane lip at +10 and -10 cent, "
                 "the change of the played pitch over 20 cent (tonhoeheNahe); one point per key";
    for (std::size_t i = 0; i < noten.size(); ++i) k.points.push_back({noten[i], anteil[i]});
    return k;
}

double lippenAnteil(const core_models::blech::BlechSpiel& s, int note)
{
    const double ziel = core_models::blech::zieltonHz(s, note);
    const double dauer = s.resonator == core_models::blech::Resonator::Modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0);
    const auto ton = [&](double lippe) {
        pruefeAbbruch();
        BlechAnschlag a;
        a.kette = {{0.0, note, ziel}};
        a.expression = 0.5;
        a.haltenS = dauer + 1.0;
        a.rate = kRate;
        a.lippeCent = lippe;
        BlechInnen innen;
        std::vector<float> t;
        core_models::blech::rechneBlechTon(s, a, t, static_cast<std::int64_t>(dauer * kRate), &innen);
        return tonhoeheNahe(innen.summe, ziel, 1.0);
    };
    const double hoch = ton(kLippenAnteilMessCent), tief = ton(-kLippenAnteilMessCent);
    if (hoch <= 0.0 || tief <= 0.0) return 1.0;  // kein Ton: wie ohne Stimmung
    return cent(hoch, tief) / (2.0 * kLippenAnteilMessCent);
}

double dauertonPegel(const core_models::blech::BlechSpiel& s, int note, double expression)
{
    pruefeAbbruch();
    const double ziel = core_models::blech::zieltonHz(s, note);
    const double dauer = s.resonator == core_models::blech::Resonator::Modal ? 12.0 : (ziel < 300.0 ? 6.0 : 4.0);
    BlechAnschlag a;
    a.kette = {{0.0, note, ziel}};
    a.expression = expression;
    a.haltenS = dauer + 1.0;
    a.rate = kRate;
    BlechInnen innen;
    innen.kesselMerken = true;
    std::vector<float> t;
    core_models::blech::rechneBlechTon(s, a, t, static_cast<std::int64_t>(dauer * kRate), &innen);
    return messeLauf(innen, dauer, core_models::blech::blasdruck(s, note, expression)).schall.lk;
}

Stimmer blechStimmer()
{
    using namespace core_models::blech;
    return Stimmer{std::string(kKernName), [](const core_models::Factory&, const core_models::Values& werte, const std::vector<std::string>& namen) {
                       GestimmteWerte aus;
                       const std::string_view alle[] = {kLippe,     kLippeLeise,    kLippeLaut,    kZug,      kSchwelle,
                                                        kEnde,      kOeffnung,      kOeffnungLeise, kOeffnungLaut, kNachklang,
                                                        core_models::dynamik::kDynamik};
                       bool stufe = false;
                       for (int k = 0; k < core_models::dynamik::kStufen; ++k) stufe = stufe || enthaelt(namen, core_models::dynamik::stufenName(k));
                       if (!stufe && std::none_of(std::begin(alle), std::end(alle), [&](std::string_view n) { return enthaelt(namen, n); }))
                       {
                           // ST1-2 a: allein der Anteil der Lippe — er steht zuletzt und misst mit den gestimmten Kurven der Werte
                           if (enthaelt(namen, kLippenAnteil)) aus.emplace_back(std::string(kLippenAnteil), lippenAnteilKurve(spielAus(werte)));
                           return aus;
                       }
                       // alle sechs entstehen zusammen (die Lippe an Zuglage bzw. Griff, Schwelle und Ende der Taste)
                       const BlechStimmung st = blechStimmung(spielAus(werte));
                       const auto gib = [&](std::string_view name, const core_models::Curve& k) {
                           if (enthaelt(namen, name)) aus.emplace_back(std::string(name), k);
                       };
                       gib(kLippe, st.lippe);
                       gib(kLippeLeise, st.lippeLeise);
                       gib(kLippeLaut, st.lippeLaut);
                       gib(kZug, st.zug);
                       gib(kSchwelle, st.schwelle);
                       gib(kEnde, st.ende);
                       gib(kOeffnung, st.oeffnung);
                       gib(kOeffnungLeise, st.oeffnungLeise);
                       gib(kOeffnungLaut, st.oeffnungLaut);
                       gib(kNachklang, st.nachklang);
                       for (int k = 0; k < core_models::dynamik::kStufen; ++k)
                           gib(core_models::dynamik::stufenName(k), st.staerkeJeStufe[static_cast<std::size_t>(k)]);
                       gib(core_models::dynamik::kDynamik, st.dynamik);
                       gib(kLippenAnteil, st.lippenAnteil);
                       return aus;
                   }};
}

}  // namespace lumi::messung
