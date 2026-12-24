/**
 ****************************************************************************************
 * @file   test_LoopSalamanderProbe.cpp
 * @brief  Loop, stage 31d-7 B, 7.5.4: the probe before fitting to the curves
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S154/S155: SM4 a, K1 a–K6 a,
 *         K6-1 a, SQ1 a, SQ2 a, SW1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_75_PROBE=<Ordner>` runs the probe after SW1 a at the keys 33, 48, 60, 66, 81, 84 and stores
 * `probe75.txt` in the folder; without the variable the case reports that and checks nothing. With
 * `LUMIVIZ_75_PROBE_TEIL=1` only part (1), the compute time (SW1 a: the duration is announced beforehand).
 * Parts (5)–(7) measure *Salamander* itself and need `LUMIVIZ_SALAMANDER=<Ordner>`; without it they are
 * in the report as "nicht gemessen".
 *
 * The quantities per key and their limits after SQ2 a: `decay`, `lateDecay` factor 3 around the measured value (without a
 * source), `highDecay` within the spread band after Bensa et al. 2003 (L from the default), detune 0–6 cents (from
 * MIDI 90 up to 7.5), δ 0–8 cents, γ 0–25°, u soft and loud 0–1 (without a source). One evaluation computes the
 * key at the velocity levels of the layers v6–v16 as in the program (K4 a), as long as the curves of *Salamander*
 * reach and 1.5 s more (K5 a), measures the curves (7.5.2) and takes the distance per key (7.5.3).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/CurveDistance.hpp"
#include "ModelMeasurement.hpp"
#include "ModelTone.hpp"
#include "InstrumentMeasure/NelderMead.hpp"
#include "SearchCurves.hpp"

#include "audio/WavFile.hpp"
#include "loop/Soundboard.hpp"
#include "InstrumentCore/Fft.hpp"
#include "GrandPianoLayer.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneCache.hpp"

#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iterator>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kValuesFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_c5.txt";
const std::filesystem::path kCurvesFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_kurven.txt";
constexpr int kProbeKeys[] = {33, 48, 60, 66, 81, 84};
constexpr int kCutPoints = 15;
constexpr int kSearchMax = 150;

using modeltest::bensaBand;
using modeltest::grandPianoWith;
using modeltest::CurveField;
using lumi::core_models::parallelPer;

/// A free quantity of a key with its limits (SQ2 a).
struct Quantity
{
    std::string name;
    CurveField field = nullptr;
    bool log = true;
    double bottom = 0.0;
    double top = 0.0;
    double start = 0.0;
    std::string origin;
};

std::vector<Quantity> quantitiesAt(int midi, const KeyValues& z, const lumi::core_models::hammer::HammerString& v)
{
    using lumi::core_models::hammer::HammerString;
    std::vector<Quantity> g;
    const int course = lumi::core_models::hammer::courseAt(v, midi);
    const double d0 = z.t60Early.count > 0 && z.t60Early.value > 0.0 ? z.t60Early.value : z.t60LeastSquares.value;
    g.push_back({"decay", &HammerString::decayS, true, d0 / 3.0, 3.0 * d0, d0, "ohne Quelle, Faktor 3"});
    const auto [low, high] = bensaBand(midi, lumi::core_models::valueAtNote(v.stringLengthM, midi, lumi::core_models::Scale::Logarithmic));
    const double h0 = std::clamp(z.highDecay.count > 0 && z.highDecay.value > 0.0 ? z.highDecay.value : std::sqrt(low * high), low, high);
    g.push_back({"highDecay", &HammerString::decayHigh, true, low, high, h0, "Bensa 2003"});
    const double s0 = z.twoStageShare.value >= 0.5 && z.t60Late.value > 0.0 ? std::max(z.t60Late.value, d0) : 3.0 * d0;
    g.push_back({"lateDecay", &HammerString::decayLateS, true, s0 / 3.0, 3.0 * s0, s0, "ohne Quelle, Faktor 3"});
    const double cent0 = z.beatingCent.count > 0 ? z.beatingCent.value : 1.0;
    if (course >= 2)
    {
        const double centTop = midi < 90 ? 6.0 : 7.5;
        g.push_back({"Verstimmung", &HammerString::detuneCent, false, 0.0, centTop, std::clamp(cent0, 0.0, centTop), "Kirk, Cuenca, Plath"});
        g.push_back({"u leise", &HammerString::impulseSoft, false, 0.0, 1.0, 0.25, "ohne Quelle, 0-1"});
        g.push_back({"u laut", &HammerString::impulseLoud, false, 0.0, 1.0, 0.25, "ohne Quelle, 0-1"});
    }
    else
    {
        g.push_back({"delta", &HammerString::polarizationCent, false, 0.0, 8.0, std::clamp(cent0, 0.0, 8.0), "Tan 2017, Mori 2004"});
        g.push_back({"gamma", &HammerString::polarizationAngleDegrees, false, 0.0, 25.0, 10.0, "Tan 2017, Stegstifte"});
    }
    return g;
}

/// The value of a quantity from the search coordinate (log: ln), into its limits.
double valueFrom(const Quantity& g, double x)
{
    return std::clamp(g.log ? std::exp(x) : x, g.bottom, g.top);
}

double coordinate(const Quantity& g, double value)
{
    return g.log ? std::log(value) : value;
}

lumi::core_models::hammer::HammerString stringWith(const lumi::core_models::hammer::HammerString& basis, int midi, const std::vector<Quantity>& quantities,
                                 const std::vector<double>& x)
{
    lumi::core_models::hammer::HammerString stringIndex = basis;
    double decay = 0.0;
    for (std::size_t j = 0; j < quantities.size(); ++j)
    {
        const double v = valueFrom(quantities[j], x[j]);
        (stringIndex.*quantities[j].field).deviations = {{midi, v}};
        if (quantities[j].field == &lumi::core_models::hammer::HammerString::decayS) decay = v;
    }
    // the late stage is never shorter than the early one (HammerString: shorter counts as Decay)
    for (std::size_t j = 0; j < quantities.size(); ++j)
        if (quantities[j].field == &lumi::core_models::hammer::HammerString::decayLateS && stringIndex.decayLateS.deviations[0].value < decay)
            stringIndex.decayLateS.deviations[0].value = decay;
    return stringIndex;
}

/// The distance of a key from its curves per layer v6–v16 (7.5.3).
struct Rating
{
    double total = 1e9;     ///< keyDistance (decay and beating)
    double decay = 1e9;  ///< only share (1), weighted
    double beating = 1e9;  ///< only share (2), weighted
    double endShare = 0.0; ///< mean share of the last 20 % in share (1)
    int curves = 0;
};

Rating rate(int midi, const std::vector<ToneCurves>& perLayer, const CurveReference& reference)
{
    std::vector<CurveDistance> distances;
    for (std::size_t j = 0; j < perLayer.size(); ++j)
        for (int k = 1; k <= kCurvePartials; ++k)
            if (const auto it = reference.find({midi, kCurvesFromLayer + static_cast<int>(j), k}); it != reference.end())
                distances.push_back(curveDistance(perLayer[j][static_cast<std::size_t>(k - 1)], it->second));
    Rating b;
    double w = 0.0, a1 = 0.0, a2 = 0.0, end = 0.0;
    for (const CurveDistance& a : distances)
        if (a.valid)
        {
            w += a.weight;
            a1 += a.weight * a.decayDb * a.decayDb;
            a2 += a.weight * a.beatingDb * a.beatingDb;
            end += a.endShare;
            ++b.curves;
        }
    if (const std::optional<double> d = keyDistance(distances); d && w > 0.0)
    {
        b.total = *d;
        b.decay = std::sqrt(a1 / w);
        b.beating = std::sqrt(a2 / w);
        b.endShare = end / b.curves;
    }
    return b;
}

/// This many layers v6–v16 one evaluation has.
constexpr int kEvaluationLayers = kLayers - kCurvesFromLayer + 1;

/// This many threads compute the tones (S156, `LUMIVIZ_75_ZEIT`: fastest, more become slower — the
/// processor is at the thermal limit); one evaluation thus in one pass.
const unsigned kPoolThreads = std::max(1u, std::min(static_cast<unsigned>(kEvaluationLayers), std::thread::hardware_concurrency()));

/// Per layer v6–v16 in parallel: `single(e)` gives the curves of the layer.
std::vector<ToneCurves> perLayer(const std::function<ToneCurves(int)>& single)
{
    std::vector<ToneCurves> curves(static_cast<std::size_t>(kEvaluationLayers));
    parallelPer(static_cast<std::size_t>(kEvaluationLayers),
               [&](std::size_t i) { curves[i] = single(kCurvesFromLayer + static_cast<int>(i)); }, kPoolThreads);
    return curves;
}

/// The curves of one layer of the computed tone as in the program (K4 a), held `durationMs`.
ToneCurves curvesLayer(const lumi::loop::Instrument& instrument, int midi, int e, int durationMs)
{
    lumi::loop::ToneSpec a;
    a.height = midi;
    a.durationMs = durationMs;
    a.velocityLevel = modeltest::velocityLevelOfLayer(e);
    const lumi::loop::Sound sound = lumi::loop::renderTone(instrument, a, modeltest::kRate);
    ToneCurves k;
    (void)measureTone(sound.data, modeltest::kRate, keyFrequency(midi), lumi::core_models::fft(), false, &k);
    return k;
}

/// How long the curves of *Salamander* reach at the key, and 1.5 s more (K5 a).
int durationAt(int midi, const CurveReference& reference)
{
    std::size_t to = 0;
    for (const auto& [s, z] : reference)
        if (s.midi == midi) to = std::max(to, z.rangeTo);
    return static_cast<int>(static_cast<double>(to) * Settings{}.stepS * 1000.0) + 1500;
}

/// The curves of the computed tone as in the program (K4 a), held `durationMs`, per layer v6–v16.
std::vector<ToneCurves> curvesTone(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int durationMs)
{
    const lumi::loop::Instrument instrument = grandPianoWith(stringIndex);
    return perLayer([&](int e) { return curvesLayer(instrument, midi, e, durationMs); });
}

Rating rateTone(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int durationMs, const CurveReference& reference)
{
    return rate(midi, curvesTone(stringIndex, midi, durationMs), reference);
}

/// Many evaluations on the tone at once (S156): the layers of all strings on one pool — every tone computes on its own,
/// the ratings are the same as with `rateTone` one after the other.
std::vector<Rating> rateTones(const std::vector<lumi::core_models::hammer::HammerString>& strings, int midi, int durationMs, const CurveReference& reference)
{
    std::vector<lumi::loop::Instrument> instruments;
    for (const lumi::core_models::hammer::HammerString& s : strings) instruments.push_back(grandPianoWith(s));
    const auto layers = static_cast<std::size_t>(kEvaluationLayers);
    std::vector<ToneCurves> curves(strings.size() * layers);
    parallelPer(curves.size(), [&](std::size_t j) {
        curves[j] = curvesLayer(instruments[j / layers], midi, kCurvesFromLayer + static_cast<int>(j % layers), durationMs);
    }, kPoolThreads);
    std::vector<Rating> ratings;
    for (std::size_t q = 0; q < strings.size(); ++q)
    {
        const auto from = curves.begin() + static_cast<std::ptrdiff_t>(q * layers);
        ratings.push_back(rate(midi, std::vector<ToneCurves>(from, from + static_cast<std::ptrdiff_t>(layers)), reference));
    }
    return ratings;
}

/// The sum of the modes (starting point after K4 a): without hammer contact, longitudinal force and soundboard.
Rating rateModes(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int durationMs, const CurveReference& reference)
{
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    return rate(midi,
                   perLayer([&](int e) {
                       const std::vector<double> tone = modeltest::modeTone(stringIndex, midi, modeltest::velocityLevelOfLayer(e), durationMs / 1000.0, 30);
                       std::vector<Partial> h;
                       (void)measureChannel(tone, modeltest::kRate, keyFrequency(midi), fft, false, &h);
                       return curvesFrom(h, h, Settings{}.stepS);
                   }),
                   reference);
}

/// A cut (SW1 a (2)): at most one minimum, no jump above three times the mean change between neighbors.
struct Cut
{
    int minima = 0;
    double largestStep = 0.0;
    double meanStep = 0.0;
    [[nodiscard]] bool smooth() const { return minima <= 1 && largestStep <= 3.0 * meanStep; }
};

Cut judge(const std::vector<double>& d)
{
    Cut s;
    const std::size_t n = d.size();
    for (std::size_t i = 0; i < n; ++i)
        if ((i == 0 || d[i] < d[i - 1]) && (i + 1 == n || d[i] < d[i + 1])) ++s.minima;
    for (std::size_t i = 1; i < n; ++i)
    {
        const double step = std::abs(d[i] - d[i - 1]);
        s.meanStep += step / static_cast<double>(n - 1);
        s.largestStep = std::max(s.largestStep, step);
    }
    return s;
}

std::string number(double v, int positions = 3)
{
    std::ostringstream s;
    s << std::fixed << std::setprecision(positions) << v;
    return s.str();
}

/// One line per curve: layer/partial, decay, beating, weight, whether it applies, compared points, beginning and end
/// (points of 50 ms) — model and Salamander with their own first and last point.
std::string curveLines(const lumi::core_models::hammer::HammerString& stringIndex, int midi, int durationMs, const CurveReference& reference)
{
    std::ostringstream z;
    const std::vector<ToneCurves> k = curvesTone(stringIndex, midi, durationMs);
    for (std::size_t j = 0; j < k.size(); ++j)
        for (int tk = 1; tk <= kCurvePartials; ++tk)
        {
            const auto it = reference.find({midi, kCurvesFromLayer + static_cast<int>(j), tk});
            if (it == reference.end()) continue;
            const PartialCurves& m = k[j][static_cast<std::size_t>(tk - 1)];
            const CurveDistance a = curveDistance(m, it->second);
            z << "    v" << kCurvesFromLayer + static_cast<int>(j) << " T" << tk << ": " << number(a.decayDb, 2) << " / " << number(a.beatingDb, 2)
              << " dB, Gewicht " << number(a.weight, 2) << (a.valid ? "" : " (gilt nicht)") << ", Punkte " << a.points << " (" << a.fromPoint << "-"
              << a.endPoint << "); Modell " << m.curve.firstPoint << "-" << m.curve.firstPoint + m.curve.db.size()
              << (m.detected ? "" : " (nicht erkannt)") << ", Salamander " << it->second.curve.firstPoint << "-"
              << it->second.curve.firstPoint + it->second.curve.db.size() << '\n';
        }
    std::string s = z.str();
    if (!s.empty()) s.pop_back();
    return s;
}

}  // namespace

/// S156, cross-check to (2): at the largest jumps of the cuts, per curve, what changes between two neighboring points
/// — 48 `decay` 0.61 / 0.71 s and detune 4.71 / 5.14 cents, 60 detune 0 / 0.43 cents (the other quantities at the
/// start). Only a report, no check.
TEST_CASE("Loop Salamander 31d-7 B probe jumps (LUMIVIZ_75_SPRUNG)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_SPRUNG");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_SPRUNG=<folder> writes out the distance per curve at the jumps of the probe");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE_MESSAGE(loaded.has_value(), "werte/salamander_c5.txt not found — start from the project root");
    const std::optional<CurveReference> reference = readCurves(kCurvesFile);
    REQUIRE(reference.has_value());
    REQUIRE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")));
    lumi::loop::toneCache().clear();
    const std::vector<KeyValues> all = keyValuesFrom(*loaded);
    const lumi::core_models::hammer::HammerString basis = lumi::core_models::hammer::defaultHammerString();
    std::ofstream file(target / "spruenge75.txt", std::ios::binary);

    struct Jump
    {
        int midi;
        std::string size;
        int point;  ///< the first of the two neighboring points in the cut
    };
    for (const Jump& s : {Jump{48, "decay", 4}, Jump{48, "Verstimmung", 11}, Jump{60, "Verstimmung", 0}})
    {
        KeyValues z;
        for (const KeyValues& w : all)
            if (w.midi == s.midi) z = w;
        const std::vector<Quantity> quantities = quantitiesAt(s.midi, z, basis);
        const int durationMs = durationAt(s.midi, *reference);
        std::vector<double> x0;
        for (const Quantity& g : quantities) x0.push_back(coordinate(g, g.start));
        std::size_t j = 0;
        while (j < quantities.size() && quantities[j].name != s.size) ++j;
        REQUIRE(j < quantities.size());
        const Quantity& g = quantities[j];
        for (int p = s.point; p <= s.point + 1; ++p)
        {
            std::vector<double> x = x0;
            const double a = coordinate(g, g.bottom), b = coordinate(g, g.top);
            x[j] = a + (b - a) * p / (kCutPoints - 1);
            const lumi::core_models::hammer::HammerString stringIndex = stringWith(basis, s.midi, quantities, x);
            const Rating bw = rateTone(stringIndex, s.midi, durationMs, *reference);
            file << "MIDI " << s.midi << ' ' << g.name << ' ' << number(valueFrom(g, x[j])) << ": Abklingen " << number(bw.decay, 2) << ", Schwebung "
                  << number(bw.beating, 2) << ", " << bw.curves << " Kurven gelten\n"
                  << curveLines(stringIndex, s.midi, durationMs, *reference) << "\n\n";
            file.flush();
        }
    }
    lumi::loop::toneCache().clear();
}

TEST_CASE("Loop Salamander 31d-7 B probe 7.5.4 (LUMIVIZ_75_PROBE)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_PROBE");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_PROBE=<folder> runs the probe 7.5.4 after SW1 a (LUMIVIZ_75_PROBE_TEIL=1 only the compute time)");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const bool timeOnly = qEnvironmentVariable("LUMIVIZ_75_PROBE_TEIL") == QStringLiteral("1");
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE_MESSAGE(loaded.has_value(), "werte/salamander_c5.txt not found — start from the project root");
    const std::optional<CurveReference> reference = readCurves(kCurvesFile);
    REQUIRE_MESSAGE(reference.has_value(), "werte/salamander_kurven.txt not found");
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();
    const std::vector<KeyValues> all = keyValuesFrom(*loaded);
    const lumi::core_models::hammer::HammerString basis = lumi::core_models::hammer::defaultHammerString();

    std::ostringstream report;
    std::ofstream file(target / (timeOnly ? "probe75_zeit.txt" : "probe75.txt"), std::ios::binary);
    const auto write = [&](const std::string& row) {
        report << row << '\n';
        file << row << '\n';
        file.flush();
    };
    write("Probe 7.5.4 (SW1 a) an den Tasten 33, 48, 60, 66, 81, 84 — Werte, dann je Zeile das Urteil");

    struct Key
    {
        int midi = 0;
        KeyValues z;
        std::vector<Quantity> quantities;
        int durationMs = 0;
        double secondsPerEvaluation = 0.0;
    };
    std::vector<Key> keys;
    for (const int midi : kProbeKeys)
    {
        Key t;
        t.midi = midi;
        for (const KeyValues& w : all)
            if (w.midi == midi) t.z = w;
        t.quantities = quantitiesAt(midi, t.z, basis);
        t.durationMs = durationAt(midi, *reference);
        std::ostringstream g;
        g << "MIDI " << midi << " (Chor " << lumi::core_models::hammer::courseAt(basis, midi) << ", gehalten " << t.durationMs << " ms):";
        for (const Quantity& gr : t.quantities)
            g << ' ' << gr.name << ' ' << number(gr.start) << " [" << number(gr.bottom) << ", " << number(gr.top) << "] (" << gr.origin << ");";
        write(g.str());
        keys.push_back(std::move(t));
    }

    // (1) compute time: one evaluation per key at the start, on eight threads over the layers
    write("\n(1) Rechenzeit einer Auswertung am Ton (Startwerte), Abstand dort:");
    double sumTime = 0.0;
    for (Key& t : keys)
    {
        std::vector<double> x0;
        for (const Quantity& g : t.quantities) x0.push_back(coordinate(g, g.start));
        const auto start = std::chrono::steady_clock::now();
        const Rating b = rateTone(stringWith(basis, t.midi, t.quantities, x0), t.midi, t.durationMs, *reference);
        t.secondsPerEvaluation = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        sumTime += t.secondsPerEvaluation;
        write("  MIDI " + std::to_string(t.midi) + ": " + number(t.secondsPerEvaluation, 2) + " s, Abstand " + number(b.total) + " dB (Abklingen " +
                 number(b.decay) + ", Schwebung " + number(b.beating) + ", " + std::to_string(b.curves) + " Kurven)");
        if (timeOnly) write(curveLines(stringWith(basis, t.midi, t.quantities, x0), t.midi, t.durationMs, *reference));
    }
    const double mean = sumTime / static_cast<double>(keys.size());
    const double fittingHours = mean * kSearchMax * 30.0 * 2.0 / 3600.0;
    const double probeHours = mean * (static_cast<double>(keys.size()) * 6.0 * kCutPoints + static_cast<double>(keys.size()) * 2.0 * kSearchMax) / 3600.0;
    write("  Mittel " + number(mean, 2) + " s je Auswertung. Hochgerechnet (hoechstens " + std::to_string(kSearchMax) +
             " Auswertungen je Suche): Setzen 30 Tasten x 2 Startpunkte " + number(fittingHours, 1) + " h (Schwelle 12 h); diese Probe ohne Teil 1 hoechstens " +
             number(probeHours, 1) + " h");
    if (timeOnly)
    {
        MESSAGE(report.str());
        return;
    }

    struct Tally
    {
        std::vector<int> cutSmoothDecay, cutSmoothBeating;  // per key 1/0
        int unique = 0, withoutLimit = 0, modesDeviating = 0, keys = 0;
        double shareEndMean = 0.0;
        double evaluationsMean = 0.0;
    } result;

    for (Key& t : keys)
    {
        ++result.keys;
        const std::size_t d = t.quantities.size();
        std::vector<double> x0;
        for (const Quantity& g : t.quantities) x0.push_back(coordinate(g, g.start));
        const auto atTone = [&](const std::vector<double>& x) { return rateTone(stringWith(basis, t.midi, t.quantities, x), t.midi, t.durationMs, *reference); };

        // (2) cuts per quantity, the others at the start
        write("\nMIDI " + std::to_string(t.midi) + " — (2) Schnitte (" + std::to_string(kCutPoints) + " Punkte ueber den Bereich):");
        bool smoothA = true, smoothS = true;
        // all points of all cuts on one pool (S156)
        const auto point = [&](std::size_t j, int p) {
            std::vector<double> x = x0;
            const double a = coordinate(t.quantities[j], t.quantities[j].bottom), b = coordinate(t.quantities[j], t.quantities[j].top);
            x[j] = a + (b - a) * p / (kCutPoints - 1);
            return x;
        };
        std::vector<lumi::core_models::hammer::HammerString> cutStrings;
        for (std::size_t j = 0; j < d; ++j)
            for (int p = 0; p < kCutPoints; ++p) cutStrings.push_back(stringWith(basis, t.midi, t.quantities, point(j, p)));
        const std::vector<Rating> cutValues = rateTones(cutStrings, t.midi, t.durationMs, *reference);
        for (std::size_t j = 0; j < d; ++j)
        {
            const Quantity& g = t.quantities[j];
            std::vector<double> dA, dS, dG;
            std::ostringstream row;
            row << "  " << g.name << ':';
            for (int p = 0; p < kCutPoints; ++p)
            {
                const std::vector<double> x = point(j, p);
                const Rating& bw = cutValues[j * kCutPoints + static_cast<std::size_t>(p)];
                dA.push_back(bw.decay);
                dS.push_back(bw.beating);
                dG.push_back(bw.total);
                row << ' ' << number(valueFrom(g, x[j]), 3) << '=' << number(bw.decay, 2) << '/' << number(bw.beating, 2);
            }
            const Cut sa = judge(dA), ss = judge(dS);
            smoothA = smoothA && sa.smooth();
            smoothS = smoothS && ss.smooth();
            row << "  | Abklingen: Minima " << sa.minima << ", groesster/mittlerer Schritt " << number(sa.largestStep, 2) << '/'
                  << number(sa.meanStep, 2) << (sa.smooth() ? " glatt" : " NICHT glatt") << " | Schwebung: Minima " << ss.minima << ", "
                  << number(ss.largestStep, 2) << '/' << number(ss.meanStep, 2) << (ss.smooth() ? " glatt" : " NICHT glatt");
            write(row.str());
        }
        result.cutSmoothDecay.push_back(smoothA ? 1 : 0);
        result.cutSmoothBeating.push_back(smoothS ? 1 : 0);

        // (3) starting point from the modes (K4 a, only the share decay), then two searches on the tone
        std::vector<double> steps;
        for (const Quantity& g : t.quantities) steps.push_back(g.log ? 0.3 : 0.1 * (g.top - g.bottom));
        const NelderMead modes = nelderMead(
            [&](const std::vector<double>& x) { return rateModes(stringWith(basis, t.midi, t.quantities, x), t.midi, t.durationMs, *reference).decay; },
            x0, steps, kSearchMax);
        std::vector<double> startA = modes.x;
        for (std::size_t j = 0; j < d; ++j) startA[j] = coordinate(t.quantities[j], valueFrom(t.quantities[j], startA[j]));
        std::vector<double> startB = startA;
        for (std::size_t j = 0; j < d; ++j)
        {
            const Quantity& g = t.quantities[j];
            startB[j] = g.log ? startA[j] + std::log(1.6) : std::min(g.top, std::max(1.6 * startA[j], g.bottom + 0.1 * (g.top - g.bottom)));
        }
        const auto distance = [&](const std::vector<double>& x) { return atTone(x).total; };
        // the two searches side by side (S156): each on its own, as one after the other
        NelderMead b;
        std::thread searchB([&] { b = nelderMead(distance, startB, steps, kSearchMax); });
        const NelderMead a = nelderMead(distance, startA, steps, kSearchMax);
        searchB.join();
        result.evaluationsMean += 0.5 * (a.evaluations + b.evaluations) / static_cast<double>(std::size(kProbeKeys));
        bool same = std::abs(a.rest / b.rest - 1.0) <= 0.05;
        bool limit = false;
        std::ostringstream z3;
        z3 << "  (3) Moden-Start (" << modes.evaluations << " Auswertungen, Abklingen " << number(modes.rest) << " dB); Ton A: Rest " << number(a.rest)
           << " dB (" << a.evaluations << "), Ton B: Rest " << number(b.rest) << " dB (" << b.evaluations << ")\n     ";
        for (std::size_t j = 0; j < d; ++j)
        {
            const Quantity& g = t.quantities[j];
            const double va = valueFrom(g, a.x[j]), vb = valueFrom(g, b.x[j]);
            const bool ok = g.log ? std::abs(va / vb - 1.0) <= 0.10 : std::abs(va - vb) <= 0.10 * (g.top - g.bottom);
            same = same && ok;
            const double span = g.log ? std::log(g.top / g.bottom) : g.top - g.bottom;
            const double placement = g.log ? std::log(va / g.bottom) : va - g.bottom;
            const bool atRim = placement <= 1e-3 * span || placement >= (1.0 - 1e-3) * span;
            limit = limit || atRim;
            z3 << g.name << ' ' << number(va) << " / " << number(vb) << (ok ? "" : " (!)") << (atRim ? " [an der Grenze]" : "") << "; ";
        }
        result.unique += same ? 1 : 0;
        result.withoutLimit += limit ? 0 : 1;
        write(z3.str() + (same ? "\n     eindeutig" : "\n     NICHT eindeutig"));

        // (8) modes against tone at the modes start, full distance; (K6-1 a) share of the last 20 %
        const lumi::core_models::hammer::HammerString stringA = stringWith(basis, t.midi, t.quantities, startA);
        const Rating mo = rateModes(stringA, t.midi, t.durationMs, *reference);
        const Rating to = rateTone(stringWith(basis, t.midi, t.quantities, a.x), t.midi, t.durationMs, *reference);
        const Rating toStart = rateTone(stringA, t.midi, t.durationMs, *reference);
        const double deviation = std::abs(mo.total / toStart.total - 1.0);
        result.modesDeviating += deviation > 0.05 ? 1 : 0;
        result.shareEndMean += to.endShare / static_cast<double>(std::size(kProbeKeys));
        write("  (8) am Moden-Start: Moden " + number(mo.total) + " dB, Ton " + number(toStart.total) + " dB (" + number(100.0 * deviation, 1) +
                 " %); (K6-1 a) am Ende von Suche A: letzte 20 % tragen " + number(100.0 * to.endShare, 1) + " % des Anteils Abklingen");
    }

    // (5)–(7) on Salamander itself
    const QString salamander = qEnvironmentVariable("LUMIVIZ_SALAMANDER");
    int space = 0, twoStageCount = 0, subtractionEffective = 0, subtractionNegative = 0, curvesTotal = 0, layersMore = 0;
    std::ostringstream z567;
    if (!salamander.isEmpty())
    {
        const std::filesystem::path folder = salamander.toStdU16String();
        const lumi::core_models::Fft& fft = lumi::core_models::fft();
        const double step = Settings{}.stepS;
        for (const int midi : kProbeKeys)
        {
            SalamanderKey key{midi, {}};
            for (const SalamanderKey& st : salamanderKeys())
                if (st.midi == midi) key = st;
            std::vector<ToneCurves> averaged, onlyL, onlyR;
            for (int e = kCurvesFromLayer; e <= kLayers; ++e)
            {
                const std::optional<lumi::audio::WavContent> wav = lumi::audio::readWavFile(salamanderFile(folder, key, e));
                REQUIRE(wav.has_value());
                auto [left, right] = separate(wav->stereo);
                std::vector<double> sum(left.size());
                for (std::size_t i = 0; i < sum.size(); ++i) sum[i] = left[i] + right[i];
                const std::size_t end = endBeforeFade(sum, wav->rate);
                left.resize(end);
                right.resize(end);
                const lumi::measure::Result el = measureTone(left, wav->rate, keyFrequency(midi), fft);
                const lumi::measure::Result er = measureTone(right, wav->rate, keyFrequency(midi), fft);
                std::vector<Partial> hl, hr;
                for (const Partial& t : el.partials)
                    if (t.k <= kCurvePartials) hl.push_back(t);
                for (const Partial& t : er.partials)
                    if (t.k <= kCurvePartials) hr.push_back(t);
                // (5) room: the late stage as fast as the floor?
                for (const std::vector<Partial>* channel : {&hl, &hr})
                    for (const Partial& t : *channel)
                    {
                        if (!t.decay.twoStage || t.rangeTo <= t.rangeFrom) continue;
                        const auto kink = static_cast<std::size_t>(std::lround(t.decay.kinkS / step));
                        if (kink + 20 >= t.rangeTo) continue;
                        ++twoStageCount;
                        std::vector<double> time(t.floorDb.size());
                        for (std::size_t i = 0; i < time.size(); ++i) time[i] = static_cast<double>(i) * step;
                        const double noiseFloor = detail::StraightLines(time, t.floorDb).fitOver(kink, t.rangeTo).slope;
                        const double late = -60.0 / t.decay.t60Late;
                        if (noiseFloor < 0.0 && std::abs(noiseFloor / late - 1.0) <= 0.2) ++space;
                    }
                // (6) subtraction of the floor from the averaged curves
                for (int k = 1; k <= kCurvePartials; ++k)
                {
                    const auto find = [k](const std::vector<Partial>& v) {
                        for (const Partial& t : v)
                            if (t.k == k) return t;
                        return Partial{};
                    };
                    const Partial m = channelMean(find(hl), find(hr));
                    if (m.rangeTo <= m.rangeFrom) continue;
                    const DecayCurve with = schroederCurve(m, step, m.rangeFrom, m.rangeTo);
                    const DecayCurve without = schroederCurve(m, step, m.rangeFrom, m.rangeTo, 0.05, false);
                    double largest = 0.0;
                    for (std::size_t j = 0; j < std::min(with.validCount, without.validCount); ++j) largest = std::max(largest, std::abs(with.db[j] - without.db[j]));
                    std::size_t negative = 0;
                    for (std::size_t i = m.rangeFrom; i < m.rangeTo; ++i)
                        if (std::pow(10.0, m.levelDb[i] / 10.0) < std::pow(10.0, m.floorDb[i] / 10.0)) ++negative;
                    ++curvesTotal;
                    subtractionEffective += largest > 0.5 ? 1 : 0;
                    subtractionNegative += static_cast<double>(negative) > 0.05 * static_cast<double>(m.rangeTo - m.rangeFrom) ? 1 : 0;
                }
                averaged.push_back(curvesFrom(hl, hr, step));
                onlyL.push_back(curvesFrom(hl, hl, step));
                onlyR.push_back(curvesFrom(hr, hr, step));
            }
            // (7) layers against channels: mean distance d = √(decay² + beating²)
            const auto d = [](const PartialCurves& a, const PartialCurves& b) {
                const CurveDistance x = curveDistance(a, b);
                return x.valid ? std::optional<double>(std::sqrt(x.decayDb * x.decayDb + x.beatingDb * x.beatingDb)) : std::nullopt;
            };
            double channelSum = 0.0, layerSum = 0.0;
            int channelCount = 0, layerCount = 0;
            for (std::size_t e = 0; e < averaged.size(); ++e)
                for (std::size_t k = 0; k < static_cast<std::size_t>(kCurvePartials); ++k)
                {
                    if (const auto v = d(onlyL[e][k], onlyR[e][k]))
                    {
                        channelSum += *v;
                        ++channelCount;
                    }
                    for (std::size_t e2 = e + 1; e2 < averaged.size(); ++e2)
                        if (const auto v = d(averaged[e2][k], averaged[e][k]))
                        {
                            layerSum += *v;
                            ++layerCount;
                        }
                }
            const double channel = channelCount > 0 ? channelSum / channelCount : 0.0;
            const double layers = layerCount > 0 ? layerSum / layerCount : 0.0;
            layersMore += layers > channel ? 1 : 0;
            z567 << "  MIDI " << midi << ": Ebenen untereinander " << number(layers, 2) << " dB, Kanaele untereinander " << number(channel, 2) << " dB\n";
        }
    }

    // Verdicts after SW1 a
    const auto count = [](const std::vector<int>& v) {
        int s = 0;
        for (const int x : v) s += x;
        return s;
    };
    const int n = result.keys;
    const double fittingNew = mean * result.evaluationsMean * 30.0 * 2.0 / 3600.0;
    write("\nUrteile nach SW1 a:");
    write(std::string("(1) Rechenzeit: ") + number(mean, 2) + " s je Auswertung, im Mittel " + number(result.evaluationsMean, 0) +
             " Auswertungen je Suche → Setzen " + number(fittingNew, 1) + " h — " + (fittingNew <= 12.0 ? "haelt (<= 12 h)" : "VERFEHLT → K4 b bzw. K5 b"));
    write(std::string("(2) Glaette: Anteil Abklingen glatt an ") + std::to_string(count(result.cutSmoothDecay)) + " von " + std::to_string(n) +
             ", Anteil Schwebung an " + std::to_string(count(result.cutSmoothBeating)) + " von " + std::to_string(n) + " — " +
             (count(result.cutSmoothBeating) >= 5 ? "Schwebung haelt" : "Schwebung VERFEHLT → K3 b") + ", " +
             (count(result.cutSmoothDecay) >= 5 ? "Abklingen haelt" : "Abklingen VERFEHLT → SM4 b"));
    write(std::string("(3) Eindeutig an ") + std::to_string(result.unique) + " von " + std::to_string(n) + " — " +
             (result.unique >= 5 ? "haelt" : "VERFEHLT → SM4 b"));
    write(std::string("(4) Ohne Parameter an der Grenze an ") + std::to_string(result.withoutLimit) + " von " + std::to_string(n) + " — " +
             (result.withoutLimit >= 5 ? "haelt" : "VERFEHLT → Befund je Taste, Entscheid"));
    if (salamander.isEmpty())
        write("(5)–(7) nicht gemessen (LUMIVIZ_SALAMANDER fehlt)");
    else
    {
        write(std::string("(5) Raum: spaete Stufe so schnell wie der Boden (±20 %) an ") + std::to_string(space) + " von " + std::to_string(twoStageCount) +
                 " zweistufigen Kurven — " + (3 * space < twoStageCount ? "haelt (< 1/3)" : "VERFEHLT → SM4 b"));
        write(std::string("(6) Abzug aendert > 0,5 dB an ") + std::to_string(subtractionEffective) + " von " + std::to_string(curvesTotal) +
                 " Kurven — " + (10 * subtractionEffective >= curvesTotal ? "haelt" : "VERFEHLT → K6 b") + "; mehr als 5 % Rahmen unter 0 an " +
                 std::to_string(subtractionNegative) + " — " + (10 * subtractionNegative < curvesTotal ? "haelt" : "VERFEHLT → K6 c"));
        write("(7) Ebenen gegen Kanaele (je Taste):\n" + z567.str() + "    Ebenen unterscheiden sich mehr an " + std::to_string(layersMore) + " von " +
                 std::to_string(n) + " Tasten (SW1 a nennt keine Zahl; berichtet)");
    }
    write(std::string("(8) Moden gegen Ton weicht > 5 % ab an ") + std::to_string(result.modesDeviating) + " von " + std::to_string(n) + " — " +
             (result.modesDeviating >= 2 ? "haelt (Ton noetig)" : "VERFEHLT → K4 b"));
    write(std::string("(K6-1 a) letzte 20 % tragen im Mittel ") + number(100.0 * result.shareEndMean, 1) + " % des Anteils Abklingen — " +
             (result.shareEndMean <= 0.5 ? "haelt" : "VERFEHLT → laengere Spanne"));
    MESSAGE(report.str());
}

/// S156: evaluations on the pool (`rateTones`) give bit for bit the same ratings as one after the other
/// (`rateTone`) — at one key with two strings and one with three, each at the start and with another detune.
TEST_CASE("Loop Salamander probe S156 pool as one after the other")
{
    const std::optional<CurveReference> reference = readCurves(kCurvesFile);
    REQUIRE_MESSAGE(reference.has_value(), "werte/salamander_kurven.txt not found — start from the project root");
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();
    const lumi::core_models::hammer::HammerString basis = lumi::core_models::hammer::defaultHammerString();
    for (const int midi : {48, 84})
    {
        CAPTURE(midi);
        constexpr int kDurationMs = 2500;
        lumi::core_models::hammer::HammerString different = basis;
        different.detuneCent.deviations = {{midi, 3.0}};
        const std::vector<lumi::core_models::hammer::HammerString> strings{basis, different};
        const std::vector<Rating> pool = rateTones(strings, midi, kDurationMs, *reference);
        REQUIRE(pool.size() == strings.size());
        for (std::size_t q = 0; q < strings.size(); ++q)
        {
            const Rating single = rateTone(strings[q], midi, kDurationMs, *reference);
            CHECK(single.curves > 0);
            CHECK(pool[q].curves == single.curves);
            CHECK(pool[q].total == single.total);
            CHECK(pool[q].decay == single.decay);
            CHECK(pool[q].beating == single.beating);
            CHECK(pool[q].endShare == single.endShare);
        }
        CHECK(pool[0].total != pool[1].total);  // the detune has an effect: two different evaluations
    }
    lumi::loop::toneCache().clear();
}

/// Before the pool (S156): where the time of an evaluation goes. Per key 33, 60, 84 at layer v11 on one
/// thread: the tone as in the program, in it the hammer string with and without the longitudinal force (bridge angle
/// 0), the rest (soundboard and frame), the measurement; then the throughput of three evaluations at key 60 per number
/// of threads. Only times, no check.
TEST_CASE("Loop Salamander 31d-7 B probe time (LUMIVIZ_75_ZEIT)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_75_ZEIT");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_75_ZEIT=<folder> measures the time per phase of an evaluation and the throughput per number of threads");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::optional<CurveReference> reference = readCurves(kCurvesFile);
    REQUIRE_MESSAGE(reference.has_value(), "werte/salamander_kurven.txt not found — start from the project root");
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();
    const lumi::core_models::hammer::HammerString basis = lumi::core_models::hammer::defaultHammerString();
    lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &basis);
    grandpianotest::setUndampedFrom(instrument.layers[0], 89);  // D1 a
    const lumi::core_models::hammer::HammerString stringIndex = grandpianotest::stringOf(instrument.layers[0]);

    std::ofstream file(target / "zeit75.txt", std::ios::binary);
    std::ostringstream report;
    const auto write = [&](const std::string& row) {
        report << row << '\n';
        file << row << '\n';
        file.flush();
    };
    using Clock = std::chrono::steady_clock;
    const auto seconds = [](Clock::time_point from) { return std::chrono::duration<double>(Clock::now() - from).count(); };
    constexpr int kLayer = 11;
    constexpr int kPasses = 3;
    write("Zeit einer Auswertung je Phase (Ebene v11, ein Thread, je " + std::to_string(kPasses) + " Durchgaenge), hardware_concurrency " +
             std::to_string(std::thread::hardware_concurrency()));

    for (const int midi : {33, 60, 84})
    {
        const int durationMs = durationAt(midi, *reference);
        lumi::loop::ToneSpec spec;
        spec.height = midi;
        spec.durationMs = durationMs;
        spec.velocityLevel = modeltest::velocityLevelOfLayer(kLayer);
        (void)lumi::loop::renderTone(instrument, spec, modeltest::kRate);  // the response of the soundboard is ready
                                                                           // after this

        lumi::core_models::hammer::HammerStrike hammer;
        hammer.key = midi;
        hammer.hz = keyFrequency(midi);
        hammer.velocityLevel = spec.velocityLevel;
        hammer.rate = modeltest::kRate;
        hammer.damped = midi < 89;
        const auto frames = static_cast<std::int64_t>(std::llround(durationMs / 1000.0 * modeltest::kRate));
        hammer.hold = frames;
        lumi::core_models::hammer::HammerString withoutLongitudinal = stringIndex;
        withoutLongitudinal.bridgeAngleDegrees.deviations = {{midi, 0.0}};
        std::size_t modes = 0;
        for (const lumi::core_models::hammer::PartialModes& t : lumi::core_models::hammer::hammerPartialModes(stringIndex, hammer)) modes += t.modes.size();

        for (int d = 1; d <= kPasses; ++d)
        {
            auto t0 = Clock::now();
            const lumi::loop::Sound sound = lumi::loop::renderTone(instrument, spec, modeltest::kRate);
            const double tone = seconds(t0);
            t0 = Clock::now();
            ToneCurves k;
            (void)measureTone(sound.data, modeltest::kRate, keyFrequency(midi), lumi::core_models::fft(), false, &k);
            const double measurement = seconds(t0);
            std::vector<float> mono;
            t0 = Clock::now();
            lumi::core_models::hammer::computeHammerTone(stringIndex, hammer, mono, frames);
            const double withLongitudinal = seconds(t0);
            t0 = Clock::now();
            lumi::core_models::hammer::computeHammerTone(withoutLongitudinal, hammer, mono, frames);
            const double without = seconds(t0);
            write("  MIDI " + std::to_string(midi) + " (" + std::to_string(durationMs) + " ms, " + std::to_string(modes) + " Moden) Durchgang " +
                     std::to_string(d) + ": Ton " + number(tone, 3) + " s = Hammer-Saite " + number(withLongitudinal, 3) + " (davon Laengskraft " +
                     number(withLongitudinal - without, 3) + ", ohne sie " + number(without, 3) + ") + Boden und Rest " + number(tone - withLongitudinal, 3) +
                     "; Messung " + number(measurement, 3) + " s; zusammen " + number(tone + measurement, 3) + " s");
        }
    }

    // the throughput: three evaluations (3 × 11 layers) at key 60 on a shared pool
    const int midi = 60;
    const int durationMs = durationAt(midi, *reference);
    constexpr int kEvaluations = 3;
    const int layers = kLayers - kCurvesFromLayer + 1;
    write("\nDurchsatz an MIDI 60: " + std::to_string(kEvaluations) + " Auswertungen zu je " + std::to_string(layers) +
             " Ebenen auf einem Pool (heute: 8 Threads je Auswertung, nacheinander)");
    for (const unsigned threads : {1u, 8u, 11u, 16u, 22u, 32u})
    {
        if (threads > std::thread::hardware_concurrency()) continue;
        const auto t0 = Clock::now();
        parallelPer(static_cast<std::size_t>(kEvaluations * layers),
                   [&](std::size_t i) { (void)curvesLayer(instrument, midi, kCurvesFromLayer + static_cast<int>(i) % layers, durationMs); },
                   threads);
        const double s = seconds(t0);
        write("  " + std::to_string(threads) + " Threads: " + number(s, 2) + " s, " + number(s / kEvaluations, 2) + " s je Auswertung");
    }
    MESSAGE(report.str());
}
