/**
 ****************************************************************************************
 * @file   test_LoopSalamanderFitting.cpp
 * @brief  Loop, stage 31d-4: fitting the quantities without a source through the model
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S151/S152: UF1 a, UF5 a,
 *         D1 a, S1 a, S2 a, S3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * `LUMIVIZ_31D4_SETTLE=<folder>`: the starting value per key is the measurement on Salamander
 * (`werte/salamander_c5.txt`); the model is computed and measured at the 30 keys
 * (`ModelMeasurement.hpp`), every parameter corrected per key (S1 a, with the half step after
 * S3 a: logarithmic ones by √(target / model), linear ones by half the difference), at most eight
 * rounds. The targets after S2 a; after S3 a the detune only with at least two strings and measurable
 * beating, the second stage not fitted (three times Decay, tipping point of the rework).
 * 31d-7 B (SZ3 a, SM1 a, SM2 a — replaces the procedure above): stage 1 fits per key decay, highDecay, lateDecay
 * and detune (at keys with one string δ) jointly on the model of the modes (`modeltest::modeValues`, Nelder–Mead,
 * factor 3 around the measured values, reported at the limit; `stufe1_<n>.txt`); stage 2 fits on the computed tone only
 * u soft and loud (depth v6–v10, v12–v16, US1 a), γ (depth of the keys with one string, US3 a), B and angle; both alternate
 * at most three times. Kink and depth over v6–v16 in the report.
 * Stores per round `runde_<n>.txt` and at the end `stuetzpunkte.txt` (for entering into
 * `buildGrandPiano()`) in the folder. Without the variable the case reports that and checks nothing.
 *
 * S307 (31i-2, FW1 a): `LUMIVIZ_31I_ANGLE=<ergebnis_*.txt>` fits on the curves of a search only the angle at the keys
 * 21–45 anew (phantoms ±3 dB, at most eight rounds, per round only the keys that are off) and writes beside the file
 * `winkel.txt` and `grand_piano_31i.lvinst` — the grand piano with these curves, for the listening list 31i-5. S310: a
 * `.lvinst` instead of the result takes the curves of its first layer (the set entered in 31i-6 is a mixture).
 *
 * In addition the permanent test (UF5 a): the default hits the measurement at every third key — it
 * computes for about 50 s and reads from the working directory (start the test exe from the project root).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "ModelMeasurement.hpp"
#include "InstrumentMeasure/NelderMead.hpp"
#include "InstrumentMeasure/Probe.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "Search.hpp"

#include "GrandPianoLayer.hpp"
#include "loop/Instrument.hpp"
#include "loop/ToneCache.hpp"

#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <functional>
#include <thread>
#include <fstream>
#include <iomanip>
#include <numbers>
#include <optional>
#include <sstream>
#include <vector>

using namespace lumi::measure;

namespace
{

const std::filesystem::path kValuesFile = "projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_c5.txt";

/// B in the bass up to here (S2 a: transition to the treble bridge after RT-0425), the angle up to here.
constexpr int kBTo = 40;
constexpr int kAngleTo = 45;
constexpr int kRounds = 8;  // S3 a
/// γ when fitting between these limits (P7 a allows 0–90°; from 45° both directions couple equally).
constexpr double kGammaMin = 0.5;
constexpr double kGammaMax = 40.0;

/// The highest detune whose beating at the fundamental of the key is still measurable (S3 a): the
/// beating below 8 Hz and below half the window rate of the measurement (`PartialMeasurement.hpp`).
double centLimit(int midi)
{
    const double f = keyFrequency(midi);
    const double windowS = std::clamp(Settings{}.windowPeriods / f, 0.02, 0.5);
    const double limitHz = std::min(Settings{}.beatingToHz, 0.5 / windowS);
    return 1200.0 * std::log2(1.0 + limitHz / f);
}

/// A parameter when fitting: per key the value, whether there is a target, whether it hits.
struct Parameter
{
    std::string name;   ///< as in `buildGrandPiano()`
    bool logarithmic = true;
    std::vector<double> value;
    std::vector<bool> target;
    std::vector<bool> hits;
};

/// The mean distance of the phantoms (Salamander − model) over the common n ≥ 10, in dB.
std::optional<double> phantomDistance(const KeyValues& s, const KeyValues& m)
{
    double sum = 0.0;
    int number = 0;
    for (const auto& [n, db] : s.phantoms)
    {
        if (n < 10) continue;
        for (const auto& [nm, dbm] : m.phantoms)
            if (nm == n)
            {
                sum += db - dbm;
                ++number;
            }
    }
    if (number == 0) return std::nullopt;
    return sum / number;
}

/// Support points from the keys with a target; `rest` appends points outside (sorted by key).
lumi::core_models::Curve curveFrom(const std::vector<int>& keys, const Parameter& p, const std::vector<lumi::core_models::NoteValue>& rest = {})
{
    lumi::core_models::Curve k;
    for (std::size_t i = 0; i < keys.size(); ++i)
        if (p.target[i]) k.points.push_back({keys[i], p.value[i]});
    for (const lumi::core_models::NoteValue& w : rest) k.points.push_back(w);
    std::sort(k.points.begin(), k.points.end(), [](const auto& a, const auto& b) { return a.note < b.note; });
    return k;
}

/// Does the depth of the dips hit? Provisionally ±20 % or ±1.5 dB (US5 a: the tolerance of the permanent test comes
/// only after the values, from the spread over the layers).
bool depthHits(const Value& model, const Value& target)
{
    return model.count > 0 && std::abs(model.value - target.value) <= std::max(1.5, 0.2 * target.value);
}

/// γ from the depth on one string (US3 a): two principal directions, the hammer pushes vertically — at the bridge they
/// arrive with cos²γ and sin²γ; the dips of two modes with the ratio r = tan²γ are 20·log10((1 + r)/(1 − r)) deep.
double gammaFromDepth(double depthDb)
{
    const double q = std::pow(10.0, depthDb / 20.0);
    const double r = (q - 1.0) / (q + 1.0);
    return std::clamp(std::atan(std::sqrt(r)) * 180.0 / std::numbers::pi, kGammaMin, kGammaMax);
}

/// γ when fitting: too shallow means γ too small; with the half step the root of the ratio. Without detected
/// beating in the model (no depth) γ larger by half.
double gammaCorrected(double gammaDegrees, const Value& model, double targetDb)
{
    const double fresh = model.count > 0 && model.value > 0.0 ? gammaDegrees * std::sqrt(targetDb / model.value) : gammaDegrees * 1.5;
    return std::clamp(fresh, kGammaMin, kGammaMax);
}

/// The impulse when fitting (US1 a): the depth falls with u (grid S154: at 60 49.8 → 21.5 → 15.5 → 13.2 dB for
/// u = 0 … 0.6, roughly like u^−0.44) — too deep means u too small; the step u·(model/target). Without detected beating
/// in the model (shallower than measurable) u halved.
double impulseCorrected(double u, const Value& model, double targetDb)
{
    const double fresh = model.count > 0 && model.value > 0.0 ? u * (model.value / targetDb) : 0.5 * u;
    return std::clamp(fresh, 0.01, 1.0);
}

std::string pointsText(const lumi::core_models::Curve& k)
{
    std::ostringstream s;
    s << std::setprecision(4) << '{';
    for (std::size_t i = 0; i < k.points.size(); ++i) s << (i ? ", " : "") << '{' << k.points[i].note << ", " << k.points[i].value << '}';
    s << '}';
    return s.str();
}

}  // namespace

TEST_CASE("Loop Salamander 31d-4 the model hits the fitted curves (UF5 a)")
{
    // The permanent test: the default of the hammer string, computed as in the program with the Steinway soundboard, at
    // every third key (the 30 of Salamander) — where a quantity carries a support point, the model hits
    // the measurement: B ±5 %, phantoms ±3 dB. About 50 s.
    // SUSPENDED until 31d-7 (N2 a, S152): decay times (`decay`, `highDecay`, ±10 %) and detune (±0.5 cents) —
    // with the measurement after Schroeder (N1 a) the default from 31d-4 no longer hits them, and the model separates the
    // two stages only with the second polarization; after that they are fitted anew and checked here again.
    // SUSPENDED until 31d-7 B item 7 (WK1 a, S153): the angle at the keys with a course (MIDI 33–45) — since the
    // longitudinal force per string (P5 a) the phantoms there lie 5–8 dB above the value fitted in 31d-4 with Y/N; B
    // fits the angle anew with γ and δ. At the keys with one string (21–30) the tone computes as before.
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE_MESSAGE(loaded.has_value(), "werte/salamander_c5.txt not found — start the test exe from the project root");
    const std::vector<KeyValues> s = keyValuesFrom(*loaded);
    REQUIRE(s.size() == 30);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();
    std::vector<int> keys;
    for (const KeyValues& w : s) keys.push_back(w.midi);
    const lumi::core_models::hammer::HammerString& v = lumi::core_models::hammer::defaultHammerString();
    const auto hasPoint = [](const lumi::core_models::Curve& k, int key) {
        return std::any_of(k.points.begin(), k.points.end(), [key](const lumi::core_models::NoteValue& p) { return p.note == key; });
    };
    const std::vector<KeyValues> m =
        modeltest::condenseAll(keys, modeltest::measureKeys(modeltest::grandPiano(QStringLiteral("lib:steinway_d")), keys));
    int checked = 0;
    // HU2 a (S159): the check quantity envelope forward on model and Salamander with the same calculation — until
    // fitting (SM4 b) only as a report, then as a check
    std::ostringstream checkLog;
    checkLog << std::fixed << std::setprecision(2)
          << "HU2 a: Huellkurve vorwaerts, Salamander | Modell — T60 vorwaerts T1 / T2 / T3 s; Knick T1 dB; ganzer Ton bis -20/-30/-40 dB s\n";
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const KeyValues& z = s[i];
        const KeyValues& mo = m[i];
        CAPTURE(z.midi);
        checkLog << z.midi << ": " << z.forwardT60.value << " / " << z.forwardT60K[0].value << " / " << z.forwardT60K[1].value << " | "
              << mo.forwardT60.value << " / " << mo.forwardT60K[0].value << " / " << mo.forwardT60K[1].value << "; Knick "
              << z.kinkDepth.value << " (" << z.kinkDepth.count << ") | " << mo.kinkDepth.value << " (" << mo.kinkDepth.count
              << "); Ton " << z.envelope[0].value << " / " << z.envelope[1].value << " / " << z.envelope[2].value << " | " << mo.envelope[0].value
              << " / " << mo.envelope[1].value << " / " << mo.envelope[2].value << '\n';
        if (z.midi <= kBTo && hasPoint(v.inharmonicity, z.midi))
        {
            CHECK(mo.b.value == doctest::Approx(z.b.value).epsilon(0.05).scale(0.0));
            ++checked;
        }
        if (z.midi <= kAngleTo && hasPoint(v.bridgeAngleDegrees, z.midi) && lumi::core_models::hammer::courseAt(v, z.midi) == 1)
        {
            const std::optional<double> distance = phantomDistance(z, mo);
            REQUIRE(distance.has_value());
            CHECK(std::abs(*distance) <= 3.0);
            ++checked;
        }
    }
    MESSAGE(checkLog.str());
    MESSAGE("31d-4: " << checked << " fitted values on the model checked against Salamander");
    // B, angle at the keys with one string (31d-4); decay, highDecay, detune suspended until 31d-7 (N2 a), the
    // angle in the course until 31d-7 B (WK1 a)
    CHECK(checked == 7 + 4);
}

TEST_CASE("Loop Salamander 31d-4 fitting (LUMIVIZ_31D4_SETTLE)")
{
    // SZ3 a, SM1 a, SM2 a: stage 1 on the model of the modes (per key Nelder–Mead over decay, highDecay, lateDecay and
    // detune or δ), stage 2 on the computed tone (u soft, u loud, γ by the depth; B and angle as before);
    // both alternate at most three times
    const QString variable = qEnvironmentVariable("LUMIVIZ_31D4_SETTLE");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31D4_SETTLE=<folder> fits the quantities without a source through the model (SZ3 a, SM1 a, SM2 a)");
        return;
    }
    const std::filesystem::path target = variable.toStdU16String();
    std::filesystem::create_directories(target);
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE_MESSAGE(loaded.has_value(), "werte/salamander_c5.txt not found — start the test exe from the project root");
    const std::vector<KeyValues> s = keyValuesFrom(*loaded);
    REQUIRE(s.size() == 30);
    std::vector<int> keys;
    for (const KeyValues& w : s) keys.push_back(w.midi);
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");
    lumi::loop::toneCache().clear();

    const std::size_t n = keys.size();
    const auto fresh = [n](std::string name, bool log) { return Parameter{std::move(name), log, std::vector<double>(n, 0.0), std::vector<bool>(n, false), std::vector<bool>(n, false)}; };
    Parameter decay = fresh("decayS", true);
    Parameter high = fresh("decayHigh", true);
    Parameter late = fresh("decayLateS", true);
    Parameter cent = fresh("detuneCent", false);
    Parameter b = fresh("inharmonicity", true);
    Parameter angle = fresh("bridgeAngleDegrees", false);
    Parameter gamma = fresh("polarizationAngleDegrees", false);  // US3 a
    Parameter delta = fresh("polarizationCent", false);         // P4 a
    Parameter impulseSoft = fresh("impulseSoft", false);          // US1 a, US2 a
    Parameter impulseLoud = fresh("impulseLoud", false);
    const lumi::core_models::hammer::HammerString defaultValue = lumi::core_models::hammer::defaultHammerString();
    // Targets and starting values (S2 a, US1 a, US3 a, RB1-1 a)
    for (std::size_t i = 0; i < n; ++i)
    {
        const KeyValues& w = s[i];
        const int course = lumi::core_models::hammer::courseAt(defaultValue, w.midi);
        // SM3 a: start at the early stage of partial 1, otherwise at the least-squares fit (the fit stays the check
        // quantity on the tone)
        if (w.t60Early.count > 0 && w.t60Early.value > 0.0)
        {
            decay.target[i] = true;
            decay.value[i] = w.t60Early.value;
        }
        else if (w.t60LeastSquares.count > 0 && w.t60LeastSquares.value > 0.0)
        {
            decay.target[i] = true;
            decay.value[i] = w.t60LeastSquares.value;
        }
        if (w.highDecay.count > 0 && w.highDecay.value > 0.0)
        {
            high.target[i] = true;
            high.value[i] = std::clamp(w.highDecay.value, 0.001, 1.0);
        }
        if (w.twoStageShare.value >= 0.5 && w.t60Late.count > 0 && w.t60Late.value > 0.0)
        {
            late.target[i] = true;
            late.value[i] = std::max(w.t60Late.value, decay.value[i]);
        }
        if (w.beatingCent.count > 0 && w.beatingCent.value <= centLimit(w.midi))
        {
            Parameter& p = course >= 2 ? cent : delta;
            p.target[i] = true;
            p.value[i] = std::clamp(w.beatingCent.value, 0.0, 20.0);
        }
        if (w.midi <= kBTo && w.b.count > 0 && w.b.value > 0.0)
        {
            b.target[i] = true;
            b.value[i] = w.b.value;
        }
        if (w.midi <= kAngleTo && !w.phantoms.empty())
        {
            angle.target[i] = true;
            angle.value[i] = 2.0;
        }
        if (course == 1 && w.depthDb.count > 0 && w.depthDb.value > 0.0)
        {
            gamma.target[i] = true;
            gamma.value[i] = gammaFromDepth(w.depthDb.value);
        }
        if (course >= 2 && w.depthSoft.count > 0 && w.depthSoft.value > 0.0)
        {
            impulseSoft.target[i] = true;
            impulseSoft.value[i] = 0.25;
        }
        if (course >= 2 && w.depthLoud.count > 0 && w.depthLoud.value > 0.0)
        {
            impulseLoud.target[i] = true;
            impulseLoud.value[i] = 0.25;
        }
    }
    const auto stringFrom = [&]() {
        lumi::core_models::hammer::HammerString stringIndex = defaultValue;
        stringIndex.decayS = curveFrom(keys, decay);
        stringIndex.decayHigh = curveFrom(keys, high);
        stringIndex.decayLateS = curveFrom(keys, late);
        stringIndex.detuneCent = curveFrom(keys, cent);
        std::vector<lumi::core_models::NoteValue> rigaud;
        for (const lumi::core_models::NoteValue& p : defaultValue.inharmonicity.points)
            if (p.note > kBTo) rigaud.push_back(p);
        stringIndex.inharmonicity = curveFrom(keys, b, rigaud);
        const auto lastValue = [&](const Parameter& p, double fallback) {
            double l = fallback;
            for (std::size_t i = 0; i < n; ++i)
                if (p.target[i]) l = p.value[i];
            return l;
        };
        stringIndex.bridgeAngleDegrees = curveFrom(keys, angle, {{lumi::core_models::hammer::kKeyMax, lastValue(angle, 2.0)}});
        stringIndex.polarizationAngleDegrees = curveFrom(keys, gamma, {{lumi::core_models::hammer::kKeyMax, lastValue(gamma, 0.0)}});
        stringIndex.polarizationCent = curveFrom(keys, delta, {{lumi::core_models::hammer::kKeyMax, lastValue(delta, 0.0)}});
        stringIndex.impulseSoft = curveFrom(keys, impulseSoft);
        stringIndex.impulseLoud = curveFrom(keys, impulseLoud);
        lumi::core_models::hammer::sanitizeHammerString(stringIndex);
        return stringIndex;
    };

    // --- Stage 1 (SM2 a): per key jointly on the model of the modes ---
    struct Result1
    {
        std::vector<double> x;
        double rest = 0.0;
        int evaluations = 0;
        std::string limits;  ///< Parameters that lie at their limit
    };
    // the free quantities of a key: decay, highDecay, lateDecay (log), detune or δ (linear)
    const auto step1 = [&](std::size_t i, const lumi::core_models::hammer::HammerString& basis, double startFactor) {
        const KeyValues& z = s[i];
        const int midi = keys[i];
        Parameter& detune = cent.target[i] ? cent : delta;
        std::vector<Parameter*> free;
        for (Parameter* p : {&decay, &high, &late, &detune})
            if (p->target[i]) free.push_back(p);
        std::vector<double> bottom, top, x0;
        for (Parameter* p : free)
        {
            const double v = p->value[i];
            if (p->logarithmic)
            {
                const double limitTop = p == &high ? std::min(1.0, 3.0 * v) : 3.0 * v;
                bottom.push_back(std::log(v / 3.0));
                top.push_back(std::log(limitTop));
                x0.push_back(std::log(v) + std::log(startFactor));
            }
            else
            {
                bottom.push_back(0.0);
                top.push_back(std::min(20.0, std::max(1.0, 3.0 * v)));
                x0.push_back(v * startFactor);
            }
        }
        const auto stringWith = [&](const std::vector<double>& x) {
            lumi::core_models::hammer::HammerString stringIndex = basis;
            for (std::size_t j = 0; j < free.size(); ++j)
            {
                const double v = free[j]->logarithmic ? std::exp(x[j]) : x[j];
                lumi::core_models::Curve* k = free[j] == &decay ? &stringIndex.decayS
                                             : free[j] == &high ? &stringIndex.decayHigh
                                             : free[j] == &late ? &stringIndex.decayLateS
                                             : free[j] == &cent ? &stringIndex.detuneCent
                                                                : &stringIndex.polarizationCent;
                k->deviations = {{midi, v}};
            }
            return stringIndex;
        };
        const auto rest = [&](const std::vector<double>& xRaw) {
            std::vector<double> x = xRaw;
            for (std::size_t j = 0; j < x.size(); ++j) x[j] = std::clamp(x[j], bottom[j], top[j]);
            const KeyValues mo = modeltest::modeValues(stringWith(x), midi, -10);
            double r = 0.0;
            const auto logDistance = [&r](const Value& m, const Value& zw) {
                if (zw.count == 0 || zw.value <= 0.0) return;  // no target
                if (m.count == 0 || m.value <= 0.0)
                    r += 4.0;  // not measurable on the model: like a factor e²
                else
                    r += std::pow(std::log(m.value / zw.value), 2.0);
            };
            // SM3 a: per partial 1–3 the early stage, the late one (where Salamander mostly shows two) and the beating
            logDistance(mo.t60Early, z.t60Early);
            if (z.twoStageShare.value >= 0.5) logDistance(mo.twoStageShare.value >= 0.5 ? mo.t60Late : Value{}, z.t60Late);
            for (std::size_t j = 0; j < 2; ++j)
            {
                logDistance(mo.t60EarlyK[j], z.t60EarlyK[j]);
                if (z.twoStageShareK[j].value >= 0.5)
                    logDistance(mo.twoStageShareK[j].value >= 0.5 ? mo.t60LateK[j] : Value{}, z.t60LateK[j]);
            }
            if (detune.target[i])
                r += std::pow(((mo.beatingCent.count > 0 ? mo.beatingCent.value : 0.0) - z.beatingCent.value) / 5.0, 2.0);  // 0.5 cents like 10 %
            return r;
        };
        Result1 e;
        if (free.empty()) return e;
        std::vector<double> steps;
        for (std::size_t j = 0; j < free.size(); ++j) steps.push_back(free[j]->logarithmic ? 0.3 : 0.5);
        const NelderMead nm = nelderMead(rest, x0, steps, 150);
        e.x = nm.x;
        for (std::size_t j = 0; j < e.x.size(); ++j)
        {
            e.x[j] = std::clamp(e.x[j], bottom[j], top[j]);
            if (e.x[j] <= bottom[j] + 1e-6 || e.x[j] >= top[j] - 1e-6) e.limits += ' ' + free[j]->name;
        }
        e.rest = nm.rest;
        e.evaluations = nm.evaluations;
        return e;
    };
    const auto applyResult = [&](std::size_t i, const Result1& e) {
        Parameter& detune = cent.target[i] ? cent : delta;
        std::size_t j = 0;
        for (Parameter* p : {&decay, &high, &late, &detune})
            if (p->target[i]) p->value[i] = p->logarithmic ? std::exp(e.x[j++]) : e.x[j++];
        if (late.target[i] && decay.target[i]) late.value[i] = std::max(late.value[i], decay.value[i]);
    };

    // SM3 a, the second probe: stage 1 at six keys with two starting points, then the tone with the values of the first —
    // per partial 1–3 Salamander | sum of the modes | tone
    if (qEnvironmentVariableIsSet("LUMIVIZ_31D7_PROBE2"))
    {
        const lumi::core_models::hammer::HammerString basis = stringFrom();
        std::ostringstream probe;
        probe << std::fixed << std::setprecision(2)
              << "Zweite Probe (SM3 a): je Taste x (ln decay, ln highDecay, ln lateDecay, Cent) und Rest fuer zwei Startpunkte; "
                 "je Teilton T60 frueh / spaet (Stufen) und Schwebung in Cent: Salamander | Moden | Ton\n";
        for (const int midi : {33, 48, 60, 66, 81, 84})
        {
            const auto i = static_cast<std::size_t>(std::find(keys.begin(), keys.end(), midi) - keys.begin());
            REQUIRE(i < n);
            const Result1 first = step1(i, basis, 1.0);
            const Result1 second = step1(i, basis, 1.6);
            probe << "MIDI " << midi << ": Rest " << first.rest << " / " << second.rest << " — x";
            for (const double v : first.x) probe << ' ' << v;
            probe << " /";
            for (const double v : second.x) probe << ' ' << v;
            probe << " — an der Grenze:" << first.limits << " /" << second.limits << '\n';
            applyResult(i, first);
            lumi::core_models::hammer::HammerString stringIndex = basis;
            const Parameter& detune = cent.target[i] ? cent : delta;
            if (decay.target[i]) stringIndex.decayS.deviations = {{midi, decay.value[i]}};
            if (high.target[i]) stringIndex.decayHigh.deviations = {{midi, high.value[i]}};
            if (late.target[i]) stringIndex.decayLateS.deviations = {{midi, late.value[i]}};
            if (detune.target[i])
                (cent.target[i] ? stringIndex.detuneCent : stringIndex.polarizationCent).deviations = {{midi, detune.value[i]}};
            probe << "  Werte: decay " << decay.value[i] << " s, highDecay " << high.value[i] << ", lateDecay " << late.value[i]
                  << " s, Verstimmung " << detune.value[i] << " Cent\n";
            const KeyValues fromModes = modeltest::modeValues(stringIndex, midi, -10);
            lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            grandpianotest::setUndampedFrom(instrument.layers[0], 89);
            const KeyValues fromTone = modeltest::condenseAll({midi}, modeltest::measureKeys(instrument, {midi})).front();
            const KeyValues& z = s[i];
            const auto velocityLevel = [](const Value& early, const Value& late, const Value& share) {
                std::ostringstream t;
                t << std::fixed << std::setprecision(2) << early.value << " / " << (share.value >= 0.5 ? late.value : 0.0) << " ("
                  << share.value << ')';
                return t.str();
            };
            for (const auto& [name, w] : {std::pair{"Salamander", &z}, std::pair{"Moden     ", &fromModes}, std::pair{"Ton       ", &fromTone}})
                probe << "  " << name << ": T1 " << velocityLevel(w->t60Early, w->t60Late, w->twoStageShare) << " | T2 "
                      << velocityLevel(w->t60EarlyK[0], w->t60LateK[0], w->twoStageShareK[0]) << " | T3 "
                      << velocityLevel(w->t60EarlyK[1], w->t60LateK[1], w->twoStageShareK[1]) << " | Cent " << w->beatingCent.value
                      << " | Ausgleich " << w->t60LeastSquares.value << " | highDecay " << w->highDecay.value << " | Tiefe " << w->depthDb.value
                      << '\n';
        }
        std::ofstream(target / "probe2.txt", std::ios::binary) << probe.str();
        MESSAGE(probe.str());
        return;
    }

    std::ostringstream contour;
    std::ostringstream remarks;
    std::vector<KeyValues> m;
    int round = 0;
    for (int changes = 1; changes <= 3; ++changes)
    {
        // Stage 1 on eight threads over the keys
        const lumi::core_models::hammer::HammerString basis = stringFrom();
        std::vector<Result1> results(n);
        std::atomic<std::size_t> next{0};
        std::vector<std::thread> workers;
        const unsigned number = std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
        for (unsigned a = 0; a < number; ++a)
            workers.emplace_back([&] {
                for (std::size_t i = next++; i < n; i = next++) results[i] = step1(i, basis, 1.0);
            });
        for (std::thread& t : workers) t.join();
        std::ostringstream report1;
        report1 << std::fixed << std::setprecision(3) << "Wechsel " << changes
                 << ", Stufe 1 (Modell der Moden): je Taste decay | highDecay | lateDecay | Verstimmung bzw. delta | Rest | Auswertungen | an der Grenze\n";
        for (std::size_t i = 0; i < n; ++i)
        {
            applyResult(i, results[i]);
            const Parameter& detune = cent.target[i] ? cent : delta;
            report1 << keys[i] << " | " << (decay.target[i] ? decay.value[i] : 0.0) << " | " << (high.target[i] ? high.value[i] : 0.0) << " | "
                     << (late.target[i] ? late.value[i] : 0.0) << " | " << (detune.target[i] ? detune.value[i] : 0.0) << " | "
                     << results[i].rest << " | " << results[i].evaluations << " |" << results[i].limits << '\n';
        }
        // SM2 a, tipping point: in the first alternation a second starting point at three keys — unique?
        if (changes == 1)
        {
            report1 << "Zweiter Startpunkt (Faktor 1,6 auf alle Startwerte), dieselbe Suche:\n";
            for (const int midi : {33, 60, 81})
            {
                const auto it = std::find(keys.begin(), keys.end(), midi);
                if (it == keys.end()) continue;
                const auto i = static_cast<std::size_t>(it - keys.begin());
                const Result1 second = step1(i, basis, 1.6);
                report1 << midi << ": Rest " << second.rest << " (erster " << results[i].rest << ") — x";
                for (const double v : second.x) report1 << ' ' << v;
                report1 << " gegen";
                for (const double v : results[i].x) report1 << ' ' << v;
                report1 << '\n';
            }
        }
        std::ofstream(target / ("stufe1_" + std::to_string(changes) + ".txt"), std::ios::binary) << report1.str();
        contour << report1.str() << '\n';

        // --- Stage 2 (SM1 a): on the computed tone only u soft, u loud, γ — plus B and angle ---
        const std::vector<double> uBefore = impulseSoft.value;
        const std::vector<double> loudBefore = impulseLoud.value;
        const std::vector<double> gammaBefore = gamma.value;
        for (int r = 1; r <= kRounds; ++r)
        {
            ++round;
            const lumi::core_models::hammer::HammerString stringIndex = stringFrom();
            lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &stringIndex);
            grandpianotest::setUndampedFrom(instrument.layers[0], 89);  // D1 a
            m = modeltest::condenseAll(keys, modeltest::measureKeys(instrument, keys));

            std::ostringstream table;
            table << std::fixed << std::setprecision(3) << "Wechsel " << changes << ", Stufe 2, Runde " << r << " (" << round << ")"
                    << " — je Taste Parameter | Salamander | Modell (* = trifft: T60 und highDecay ±10 %, B ±5 %, Cent ±0,5, "
                       "Phantome ±3 dB, Tiefe vorlaeufig ±20 % oder ±1,5 dB)\n";
            bool all = true;
            for (std::size_t i = 0; i < n; ++i)
            {
                const KeyValues& z = s[i];
                const KeyValues& mo = m[i];
                const auto relative = [](double actual, double target, double limit) { return target > 0.0 && std::abs(actual / target - 1.0) <= limit; };
                // the quantities from stage 1 only checked (on the tone)
                decay.hits[i] = decay.target[i] && mo.t60LeastSquares.count > 0 && relative(mo.t60LeastSquares.value, z.t60LeastSquares.value, 0.10);
                high.hits[i] = high.target[i] && mo.highDecay.count > 0 && relative(mo.highDecay.value, z.highDecay.value, 0.10);
                late.hits[i] = late.target[i] && mo.t60Late.count > 0 && relative(mo.t60Late.value, z.t60Late.value, 0.10);
                const double centModel = mo.beatingCent.count > 0 ? mo.beatingCent.value : 0.0;
                cent.hits[i] = cent.target[i] && std::abs(centModel - z.beatingCent.value) <= 0.5;
                delta.hits[i] = delta.target[i] && std::abs(centModel - z.beatingCent.value) <= 0.5;
                // the quantities of stage 2
                b.hits[i] = b.target[i] && mo.b.count > 0 && relative(mo.b.value, z.b.value, 0.05);
                const std::optional<double> distance = phantomDistance(z, mo);
                angle.hits[i] = angle.target[i] && distance && std::abs(*distance) <= 3.0;
                gamma.hits[i] = gamma.target[i] && depthHits(mo.depthDb, z.depthDb);
                impulseSoft.hits[i] = impulseSoft.target[i] && depthHits(mo.depthSoft, z.depthSoft);
                impulseLoud.hits[i] = impulseLoud.target[i] && depthHits(mo.depthLoud, z.depthLoud);
                for (const Parameter* p : {&b, &angle, &gamma, &impulseSoft, &impulseLoud})
                    if (p->target[i] && !p->hits[i]) all = false;

                table << z.midi << " | decay " << decay.value[i] << ' ' << z.t60LeastSquares.value << ' ' << mo.t60LeastSquares.value
                        << (decay.hits[i] ? '*' : ' ') << " | high " << high.value[i] << ' ' << z.highDecay.value << ' ' << mo.highDecay.value
                        << (high.hits[i] ? '*' : ' ') << " | late " << (late.target[i] ? late.value[i] : 0.0) << ' ' << z.t60Late.value << " ("
                        << z.twoStageShare.value << ") " << mo.t60Late.value << " (" << mo.twoStageShare.value << ")"
                        << (late.hits[i] ? '*' : ' ') << " | cent " << (cent.target[i] ? cent.value[i] : delta.value[i]) << ' '
                        << z.beatingCent.value << ' ' << centModel << (cent.hits[i] || delta.hits[i] ? '*' : ' ');
                if (b.target[i]) table << " | B " << 1e4 * b.value[i] << ' ' << 1e4 * z.b.value << ' ' << 1e4 * mo.b.value << (b.hits[i] ? '*' : ' ');
                if (angle.target[i]) table << " | Winkel " << angle.value[i] << " Abstand " << (distance ? *distance : 0.0) << (angle.hits[i] ? '*' : ' ');
                if (gamma.target[i]) table << " | gamma " << gamma.value[i] << (gamma.hits[i] ? '*' : ' ');
                if (impulseSoft.target[i])
                    table << " | u leise " << impulseSoft.value[i] << ' ' << z.depthSoft.value << ' ' << mo.depthSoft.value << (impulseSoft.hits[i] ? '*' : ' ');
                if (impulseLoud.target[i])
                    table << " | u laut " << impulseLoud.value[i] << ' ' << z.depthLoud.value << ' ' << mo.depthLoud.value << (impulseLoud.hits[i] ? '*' : ' ');
                table << " | Tiefe " << z.depthDb.value << ' ' << mo.depthDb.value << " | Knick " << z.kinkS.value << ' ' << mo.kinkS.value << '\n';
            }
            for (const Parameter* p : {&decay, &high, &late, &cent, &delta, &b, &angle, &gamma, &impulseSoft, &impulseLoud})
            {
                int targets = 0;
                int hitCount = 0;
                for (std::size_t i = 0; i < n; ++i)
                {
                    targets += p->target[i] ? 1 : 0;
                    hitCount += p->hits[i] ? 1 : 0;
                }
                table << p->name << ": " << hitCount << " von " << targets << " Tasten treffen\n";
            }
            std::ofstream(target / ("runde_" + std::to_string(round) + ".txt"), std::ios::binary) << table.str();
            contour << table.str() << '\n';
            if (all || r == kRounds) break;
            for (std::size_t i = 0; i < n; ++i)
            {
                const KeyValues& z = s[i];
                const KeyValues& mo = m[i];
                if (b.target[i] && !b.hits[i] && mo.b.count > 0 && mo.b.value > 0.0)
                    b.value[i] = std::clamp(b.value[i] * std::sqrt(z.b.value / mo.b.value), 1e-6, 0.1);
                if (const std::optional<double> distance = phantomDistance(z, mo); angle.target[i] && !angle.hits[i] && distance)
                {
                    const double rad = angle.value[i] * std::numbers::pi / 180.0;
                    angle.value[i] = std::clamp(std::atan(std::tan(rad) * std::pow(10.0, *distance / 40.0)) * 180.0 / std::numbers::pi, 0.0, 10.0);
                }
                if (gamma.target[i] && !gamma.hits[i]) gamma.value[i] = gammaCorrected(gamma.value[i], mo.depthDb, z.depthDb.value);
                if (impulseSoft.target[i] && !impulseSoft.hits[i])
                    impulseSoft.value[i] = impulseCorrected(impulseSoft.value[i], mo.depthSoft, z.depthSoft.value);
                if (impulseLoud.target[i] && !impulseLoud.hits[i])
                    impulseLoud.value[i] = impulseCorrected(impulseLoud.value[i], mo.depthLoud, z.depthLoud.value);
            }
        }
        // settled? — u and γ changed by at most 10 %
        bool quiet = true;
        for (std::size_t i = 0; i < n; ++i)
            for (const auto& [newValue, old] : {std::pair{impulseSoft.value[i], uBefore[i]}, std::pair{impulseLoud.value[i], loudBefore[i]},
                                                std::pair{gamma.value[i], gammaBefore[i]}})
                if (old > 0.0 && std::abs(newValue / old - 1.0) > 0.10) quiet = false;
        contour << "Wechsel " << changes << (quiet ? ": u und gamma ruhig — Ende\n" : ": u oder gamma noch bewegt\n");
        if (quiet) break;
    }

    // notes what does not hit on the tone at the end (UF5 a); entered is everything that is fitted — the check on the tone
    // is in the last round
    for (const Parameter* p : {&decay, &high, &late, &cent, &delta, &b, &angle, &gamma, &impulseSoft, &impulseLoud})
        for (std::size_t i = 0; i < n; ++i)
            if (p->target[i] && !p->hits[i]) remarks << ' ' << p->name << '@' << keys[i];

    const lumi::core_models::hammer::HammerString stringIndex = stringFrom();
    std::ostringstream points;
    points << "// gemessen an Salamander (Yamaha C5), gesetzt durch das Modell hindurch (31d-7 B: SZ3 a, SM1 a, SM2 a — Stufe 1 am "
              "Modell der Moden, Stufe 2 am Ton), "
           << round << " Runden am Ton; die letzte Runde ist mit diesen Werten gemessen\n"
           << "s.decayS = curveFromPoints(" << pointsText(stringIndex.decayS) << ");\n"
           << "s.decayLateS = curveFromPoints(" << pointsText(stringIndex.decayLateS) << ");\n"
           << "s.decayHigh = curveFromPoints(" << pointsText(stringIndex.decayHigh) << ");\n"
           << "s.detuneCent = curveFromPoints(" << pointsText(stringIndex.detuneCent) << ");\n"
           << "s.inharmonicity = curveFromPoints(" << pointsText(stringIndex.inharmonicity) << ");\n"
           << "s.bridgeAngleDegrees = curveFromPoints(" << pointsText(stringIndex.bridgeAngleDegrees) << ");\n"
           << "s.polarizationAngleDegrees = curveFromPoints(" << pointsText(stringIndex.polarizationAngleDegrees) << ");\n"
           << "s.polarizationCent = curveFromPoints(" << pointsText(stringIndex.polarizationCent) << ");\n"
           << "s.impulseSoft = curveFromPoints(" << pointsText(stringIndex.impulseSoft) << ");\n"
           << "s.impulseLoud = curveFromPoints(" << pointsText(stringIndex.impulseLoud) << ");\n"
           << "// am Ton ohne Treffer (UF5 a: vermerkt):" << remarks.str() << '\n';
    std::ofstream(target / "stuetzpunkte.txt", std::ios::binary) << points.str();
    MESSAGE(contour.str() << points.str());
}

TEST_CASE("Loop Salamander 31i angle after the curves of the search (LUMIVIZ_31I_ANGLE)")
{
    const QString variable = qEnvironmentVariable("LUMIVIZ_31I_ANGLE");
    if (variable.isEmpty())
    {
        MESSAGE("LUMIVIZ_31I_ANGLE=<ergebnis_*.txt or .lvinst> sets the angle at the keys 21-45 after the curves of the search and writes grand_piano_31i.lvinst");
        return;
    }
    const std::filesystem::path filePath = variable.toStdU16String();
    const std::optional<SalamanderValues> loaded = readValues(kValuesFile);
    REQUIRE(loaded.has_value());
    std::optional<lumi::core_models::hammer::HammerString> stringIndex;
    if (filePath.extension() == ".lvinst")
    {
        lumi::loop::Instrument start;
        REQUIRE(lumi::loop::loadInstrument(variable, start));
        stringIndex = grandpianotest::stringOf(start.layers[0]);
    }
    else
    {
        const std::optional<Structures> structures = readStructure("projects/apps/LumiViz/tests/common/TestSupport/werte/salamander_struktur.txt");
        REQUIRE(structures.has_value());
        std::vector<int> searchKeys;
        for (const KeySum& t : readReport(filePath)) searchKeys.push_back(t.midi);
        stringIndex = modeltest::stringFromResult(filePath, searchKeys, *structures);
    }
    REQUIRE_MESSAGE(stringIndex.has_value(), filePath.string());
    REQUIRE_MESSAGE(lumi::loop::soundboardOf(QStringLiteral("lib:steinway_d")), "steinway_d not found — start from the project root");

    struct Point
    {
        KeyValues target;
        double angle = 0.0;
        double bestAngle = 0.0;  ///< the measured angle with the smallest distance — the phantoms do not follow it
                                 ///< continuously everywhere
        double bestDistance = 1e9;
        bool hits = false;
    };
    std::vector<Point> points;
    for (const KeyValues& w : keyValuesFrom(*loaded))
        if (w.midi <= kAngleTo && !w.phantoms.empty())
            points.push_back({w, lumi::core_models::valueAtNote(stringIndex->bridgeAngleDegrees, w.midi, lumi::core_models::Scale::Linear)});
    // above the keys with phantoms the curve stays as it is
    const lumi::core_models::Curve previous = stringIndex->bridgeAngleDegrees;
    REQUIRE(!points.empty());
    const auto setCurve = [&] {
        stringIndex->bridgeAngleDegrees = {};
        for (const Point& p : points) stringIndex->bridgeAngleDegrees.points.push_back({p.target.midi, p.angle});
        for (const int midi : {kAngleTo + 3, lumi::core_models::hammer::kKeyMax})
            stringIndex->bridgeAngleDegrees.points.push_back({midi, lumi::core_models::valueAtNote(previous, midi, lumi::core_models::Scale::Linear)});
    };
    std::ostringstream s;
    s << std::fixed << std::setprecision(2) << "# 31i-2: Winkel nach " << filePath.filename().string()
      << "; Abstand = Salamander − Modell der Phantome n >= 10, Treffer bis 3 dB (WK1 a)\n";
    constexpr double kAngleMax = 10.0;
    for (int round = 1; round <= kRounds; ++round)
    {
        setCurve();
        std::vector<int> open;
        for (const Point& p : points)
            if (!p.hits) open.push_back(p.target.midi);
        lumi::loop::toneCache().clear();
        lumi::loop::Instrument instrument = modeltest::grandPiano(QStringLiteral("lib:steinway_d"), &*stringIndex);
        const std::vector<KeyValues> m = modeltest::condenseAll(open, modeltest::measureKeys(instrument, open));
        bool moved = false;
        std::size_t j = 0;
        s << "Runde " << round << ':';
        for (Point& p : points)
        {
            if (p.hits) continue;
            const std::optional<double> distance = phantomDistance(p.target, m[j++]);
            if (!distance)
            {
                s << ' ' << p.target.midi << " ohne gemeinsame Phantome;";
                continue;
            }
            if (std::abs(*distance) < std::abs(p.bestDistance))
            {
                p.bestDistance = *distance;
                p.bestAngle = p.angle;
            }
            p.hits = std::abs(*distance) <= 3.0;
            s << ' ' << p.target.midi << ' ' << p.angle << " Grad " << *distance << " dB" << (p.hits ? "*;" : ";");
            if (p.hits || round == kRounds) continue;
            const double tangent = std::tan(p.angle * std::numbers::pi / 180.0) * std::pow(10.0, *distance / 40.0);
            const double fresh = std::clamp(std::atan(tangent) * 180.0 / std::numbers::pi, 0.05, kAngleMax);
            moved = moved || std::abs(fresh - p.angle) > 0.01;
            p.angle = fresh;
        }
        s << '\n';
        if (!moved) break;
    }
    for (Point& p : points)
        if (p.bestDistance < 1e9) p.angle = p.bestAngle;
    setCurve();
    s << "s.bridgeAngleDegrees = curveFromPoints(" << pointsText(stringIndex->bridgeAngleDegrees) << ");\n"
      << "getroffen " << std::count_if(points.begin(), points.end(), [](const Point& p) { return p.hits; }) << " von " << points.size() << '\n';
    std::ofstream(filePath.parent_path() / "winkel.txt", std::ios::binary) << s.str();

    lumi::loop::Instrument grandPiano;
    REQUIRE(lumi::loop::loadInstrument(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"), grandPiano));
    lumi::core_models::hammer::sanitizeHammerString(*stringIndex);
    grandpianotest::setString(grandPiano.layers[0], *stringIndex);
    grandPiano.title = QStringLiteral("Grand Piano 31i");
    REQUIRE(lumi::loop::saveInstrument(grandPiano, QString::fromStdU16String((filePath.parent_path() / "grand_piano_31i.lvinst").u16string())));
    MESSAGE(s.str());
}
