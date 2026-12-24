/**
 ****************************************************************************************
 * @file   test_InstrumentModelsReed.cpp
 * @brief  InstrumentModels, stage 34j: class 10 (free reed) — the core `freeReed`
 *         (docs/audio/Instrumente_IC_Konzept.md 34j-2, 34j-6, ZV1 a, ZV4 a–ZV7 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without an engine.
 *
 * - Table, factory, presets, values there and back; the curves per key read their law at every key (34j-6).
 * - The fingerprints from `werte/zunge_ic.txt` bit for bit, with the tuning and the reference from the same file,
 *   through the direct call and through the core. **Since algorithm version 2 (S191) the core itself computes the
 *   file** — rewrite with `LUMIVIZ_REED_REFERENCE_WRITE=1` (tunes all four, a few seconds); until S190 it carried the
 *   evidence of the IC template (34j-1, journal J66, J70).
 * - The reference: `core::normalizeByTable` equals the lines `referenceLv`.
 * - The cases from IC `test_zunge` (`4409088`), adapted to algorithm version 2 (journal J70).
 * - The guard "every key covers the wind range" (34j-6): all four instruments, every key at `windMin`, in the
 *   middle and at `windMax`, the measurement chain of the test bench S190.
 * - The tuner: the melodica bit for bit equal to the file, guard for stale values; all four only with
 *   `LUMIVIZ_34J_TUNE=1`.
 * - Measurement case `LUMIVIZ_34J_MEASUREMENT=<datei.md>`: per instrument and key the target quantities of 34j-5 like the
 *   test bench (`docs/modellierung/zunge/proben/2026-11-11_S190_pruefstand_ergebnisse.txt`), plus the loudness of the
 *   whole tone over the key range (finding S188) and the bend over the valve; without the variable only a message.
 * - Measurement case `LUMIVIZ_ZV12_MEASUREMENT=<datei.md>` (ZV12 a, ZV14 a, S192): the timbre over the pressure at the
 *   target frequency and at the measured pitch, per reed and whole tone, plus variants at the lower treble of the
 * accordion. ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentMeasure/ReedTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"

#include "AudioCore/Loudness.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::reed;

namespace
{

constexpr double kPi = std::numbers::pi;
constexpr Frames kFrames = 28800;  // like the evidence: 0.6 s at 48 kHz

double hzOf(int n) { return 440.0 * std::exp2((n - 69) / 12.0); }

std::string hexOf(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

double fromHex(const std::string& h)
{
    const std::uint64_t b = std::stoull(h, nullptr, 16);
    double x = 0.0;
    std::memcpy(&x, &b, sizeof x);
    return x;
}

bool variable(const char* name)
{
    const char* e = std::getenv(name);
    return e != nullptr && std::string(e) == "1";
}

std::filesystem::path referenceFile()
{
    return testpaths::folder() / "werte" / "zunge_ic.txt";
}

/// The reference file (`werte/zunge_ic.txt`).
struct Evidence
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, std::string> referenceLv;
    /// per name of the instrument and tuned value the points
    std::map<std::string, std::map<std::string, std::vector<NoteValue>>> curves;
};

Evidence readEvidence()
{
    Evidence r;
    std::ifstream f(referenceFile());
    std::string row;
    while (std::getline(f, row))
    {
        std::istringstream z(row);
        std::string kind, name;
        z >> kind >> name;
        if (kind == "abdruck" || kind == "bezugLv")
        {
            std::string value;
            z >> value;
            (kind == "abdruck" ? r.fingerprint : r.referenceLv)[name] = value;
        }
        else if (kind == "kurve")
        {
            std::string which, hex;
            int note = 0;
            z >> which >> note >> hex;
            r.curves[name][which].push_back(NoteValue{note, fromHex(hex)});
        }
    }
    return r;
}

const Evidence& evidence()
{
    static const Evidence b = readEvidence();
    return b;
}

const Preset& templateValue(std::string_view name)
{
    for (const Preset& v : templates())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return templates().front();
}

Curve curveFrom(const std::vector<NoteValue>& points)
{
    Curve c;
    c.points = points;
    c.evidenceLevel = EvidenceLevel::Calculation;
    c.origin = "werte/zunge_ic.txt";
    return c;
}

/// The values of a preset with the tuning from the file; with `withReference` the reference from the file, otherwise 1.
Values tunedValues(const Preset& v, bool withReference)
{
    Values w = valuesFrom(v.performance);
    for (const std::string& n : tunedNames()) w.set(n, curveFrom(evidence().curves.at(v.performance.name).at(n)));
    w.set(std::string(kReference), withReference ? fromHex(evidence().referenceLv.at(v.performance.name)) : 1.0);
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
    return w;
}

/// The performance tuned, with a reference — through the table, as the app builds it.
ReedPerformance performanceTuned(std::string_view name)
{
    ReedPerformance s = performanceFrom(tunedValues(templateValue(name), true));
    s.name = templateValue(name).performance.name;
    return s;
}

const ReedPerformance& accordion()
{
    static const ReedPerformance a = performanceTuned("accordion");
    return a;
}

ReedStroke tone(int note, double e, double holdS = 0.8)
{
    ReedStroke a;
    a.note = note;
    a.expression = e;
    a.holdS = holdS;
    return a;
}

std::string fingerprintOf(const ReedPerformance& s, const ReedStroke& a, std::int64_t frames = kFrames)
{
    std::vector<float> t;
    computeReedTone(s, a, t, frames);
    return fingerprint(t);
}

/// The cases of the fingerprints: name and stroke, per performance (names as in the IC evidence; `_bend` with −20 cents).
std::vector<std::pair<std::string, ReedStroke>> fingerprintCases(const ReedPerformance& s)
{
    std::vector<std::pair<std::string, ReedStroke>> f;
    const std::string basis = "zunge_" + s.name + "_m";
    const int low = std::max(s.noteMin, s.bassFrom);
    const int center = (low + s.noteMax) / 2;
    const struct
    {
        const char* name;
        double e;
    } steps[] = {{"e0", 0.0}, {"e05", 0.5}, {"e1", 1.0}};
    for (const int n : {low, center, s.noteMax})
        for (const auto& st : steps) f.emplace_back(basis + std::to_string(n) + "_" + st.name, tone(n, st.e, 0.4));
    ReedStroke vib = tone(center, 0.5, 0.4);
    vib.vibratoCent = 20.0;
    vib.vibratoHz = 5.5;
    f.emplace_back(basis + std::to_string(center) + "_vibrato", vib);
    ReedStroke bend = tone(center, 0.5, 0.4);
    bend.pitchCent = -20.0;
    f.emplace_back(basis + std::to_string(center) + "_bend", bend);
    // ZV10 a (S192): level −10 dB without a lane — the strength from the tuned curve of the key
    f.emplace_back(basis + std::to_string(center) + "_stufe10", tone(center, strengthAt(s, center, -10.0), 0.4));
    if (s.bassFrom > 0)
    {
        for (const int n : {29, 40, 52}) f.emplace_back("zunge_" + s.name + "_bass_m" + std::to_string(n) + "_e05", tone(n, 0.5, 0.4));
        ReedStroke w = tone(69, 0.5, 0.4);
        w.bellowsChangeS = 0.2;
        f.emplace_back("zunge_" + s.name + "_m69_balgwechsel", w);
        f.emplace_back("zunge_" + s.name + "_m69_mf", tone(69, 0.5, 0.8));
    }
    return f;
}

/// A tone through the core (computing path note, start 0) with the values from the file.
std::string coreFingerprint(std::string_view name, int note, Frames hold, std::vector<Lane> lanes, int velocityLevel = 0)
{
    std::vector<std::string> errorText;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, tunedValues(templateValue(name), true), &errorText);
    REQUIRE_MESSAGE(k != nullptr, (errorText.empty() ? std::string() : errorText.front()));
    ToneJob a = singleNote(note, hzOf(note), velocityLevel, hold, kFrames, 48000.0);
    a.lanes = std::move(lanes);
    std::vector<float> t;
    k->compute(a, t);
    return fingerprint(t);
}

Lane laneAt(std::string_view name, double value) { return Lane{std::string(name), {LanePoint{0, value}}}; }

double rms(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s += double(x) * double(x);
    return t.empty() ? 0.0 : std::sqrt(s / static_cast<double>(t.size()));
}

double band(const std::vector<float>& t, std::size_t from, std::size_t n, double f)
{
    std::complex<double> s(0.0, 0.0);
    for (std::size_t i = 0; i < n && from + i < t.size(); ++i)
        s += (0.5 - 0.5 * std::cos(2.0 * kPi * i / n)) * double(t[from + i]) * std::exp(std::complex<double>(0.0, -2.0 * kPi * f * (from + i) / 48000.0));
    return std::abs(s);
}

double centOf(double hz, int note) { return hz > 0.0 ? 1200.0 * std::log2(hz / hzOf(note)) : 0.0; }

/// The tuned curves of a tuning with their names, in the order of the table.
std::vector<std::pair<std::string, Curve>> tunedCurves(const lumi::measure::ReedTuning& st)
{
    std::vector<std::pair<std::string, Curve>> v = {{std::string(kNaturalFrequency), st.naturalFrequency}};
    for (int k = 0; k < kBendSteps; ++k) v.emplace_back(bendStepName(k), st.bendCentPerStep[static_cast<std::size_t>(k)]);
    v.emplace_back(std::string(kBendLimitOpening), st.bendLimitOpening);
    v.emplace_back(std::string(kBendLimitCent), st.bendLimitCent);
    for (int k = 0; k < kStrengthLevels; ++k) v.emplace_back(strengthLevelName(k), st.strengthPerLevel[static_cast<std::size_t>(k)]);
    v.emplace_back(std::string(dynamics::kDynamics), st.dynamics);  // BD3 a (S272)
    v.emplace_back(std::string(kTail), st.tail);
    return v;
}

}  // namespace

TEST_CASE("InstrumentModels 34j-6 core freeReed: write the reference file anew (LUMIVIZ_REED_REFERENCE_WRITE=1)")
{
    if (!variable("LUMIVIZ_REED_REFERENCE_WRITE"))
    {
        MESSAGE("LUMIVIZ_REED_REFERENCE_WRITE=1 tunes all four instruments and writes werte/zunge_ic.txt anew");
        return;
    }
    std::ostringstream o;
    o << "# Bezug des Kerns freeReed, Rechenfassung 2 (34j-6, S191) — gerechnet vom Kern in LumiViz (test_InstrumentModelsZunge,\n"
         "# LUMIVIZ_REED_REFERENCE_WRITE=1, Release-clang; Testing-MSVC gibt dieselben Zeilen) — nicht von Hand aendern\n"
         "# Vermerk: bis S190 trug diese Datei den Beleg der IC-Vorlage (34j-1, Journal J66; Stand in Git bis 4d6ada93); mit\n"
         "#   Rechenfassung 2 (Groessen je Taste, ein Wind, f0 am mittleren Druck) sind alle Zeilen bewusst neu (Journal J70)\n"
         "# abdruck <name> <sha256>: 28800 Frames bei 48 kHz; _e0/_e05/_e1 = Expression; 0,4 s gehalten, ausser _m69_mf (0,8 s);\n"
         "#   _bend = pitch -20 Cent (ueber die gestimmte Kurve der Taste); der Bezug aus der Zeile bezugLv\n"
         "# bezugLv <name> <hex der 64 Bit> <Zahl>: ausgangBezug nach kern::normiereNachTafel (Mitte noteMin…noteMax, 1 s)\n"
         "# kurve <name> <gestimmter Wert> <note> <hex> <Zahl>: die Stimmung (zungenStimmung, am mittleren Druck) — reedFrequency,\n"
         "#   bendStep1 … bendStep7, bendLimitOpening, bendLimitCent, strengthAtLevel2 … strengthAtLevel20 (ZV10 a), dynamicRange\n"
         "#   (BD3 a, seit S272), releaseTime (ZV11 a, ZV13 a; mit den Stufen seit 34j-7, S192)\n";
    std::vector<std::string> curves, references, fingerprints;
    for (const Preset& v : templates())
    {
        const auto start = std::chrono::steady_clock::now();
        const lumi::measure::ReedTuning st = lumi::measure::reedTuning(v.performance);
        CHECK_MESSAGE(st.muted.empty(), v.name << ": does not speak at the middle pressure " << st.muted.size() << " keys");
        Values w = valuesFrom(v.performance);
        for (const auto& [n, k] : tunedCurves(st)) w.set(n, k);
        REQUIRE(sanitizeValues(coreType().table, w).empty());
        std::vector<std::string> errorText;
        const double reference = normalizeByTable(cores(), kCoreName, w, &errorText);
        REQUIRE_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
        w.set(std::string(kReference), reference);
        ReedPerformance s = performanceFrom(w);
        s.name = v.performance.name;
        for (const auto& [n, k] : tunedCurves(st))
            for (const NoteValue& p : k.points)
            {
                char z[200];
                std::snprintf(z, sizeof z, "kurve %s %s %d %s %.17g", s.name.c_str(), n.c_str(), p.note, hexOf(p.value).c_str(), p.value);
                curves.emplace_back(z);
            }
        char b[160];
        std::snprintf(b, sizeof b, "bezugLv %s %s %.17g", s.name.c_str(), hexOf(reference).c_str(), reference);
        references.emplace_back(b);
        for (const auto& [name, a] : fingerprintCases(s)) fingerprints.push_back("abdruck " + name + " " + fingerprintOf(s, a));
        MESSAGE(v.name << ": tuned in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count()
                       << " s, reference " << reference);
    }
    for (const auto* list : {&fingerprints, &references, &curves})
        for (const std::string& z : *list) o << z << "\n";
    std::ofstream f(referenceFile(), std::ios::binary);
    f << o.str();
    REQUIRE(f.good());
    MESSAGE("written: " << referenceFile().string() << " (" << fingerprints.size() << " fingerprints, " << curves.size() << " curve points)");
}

TEST_CASE("InstrumentModels 34j-2 core freeReed: table; factory; presets; values there and back")
{
    const CoreType& t = coreType();
    const std::vector<std::string> errorText = checkTable(t.table);
    CHECK_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
    REQUIRE(cores().type(kCoreName) != nullptr);
    CHECK(t.table.algorithmVersion == 2);
    CHECK(t.table.referenceValue == kReference);
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.table.keyRangeTo == "noteMax");
    CHECK(t.table.groups == std::vector<std::string>{"Keys", "Reed", "Chamber", "Wind", "Ranks", "Bass ranks", "Case", "Tunable", "Output"});
    CHECK(t.info.computePath == ComputePath::Note);
    CHECK_FALSE(t.info.bodyOnLayer);
    CHECK(t.info.lanes == std::vector<std::string>{"expression", "pitch", "vibrato", "bellows"});
    CHECK(t.info.continuousExcitation);
    CHECK(t.info.innerQuantities == std::vector<std::string>{std::string(kInnerTip)});
    std::vector<std::string> tuned, curves;
    for (const ParameterSpec& a : t.table.values)
    {
        CAPTURE(a.name);
        CHECK_FALSE(a.sources.empty());
        CHECK_FALSE(a.origin.empty());
        if (a.tuned) tuned.push_back(a.name);
        else if (a.kind == ValueKind::Curve) curves.push_back(a.name);
    }
    CHECK(tuned == tunedNames());
    CHECK(tuned == std::vector<std::string>{"reedFrequency", "bendStep1", "bendStep2", "bendStep3", "bendStep4", "bendStep5", "bendStep6",
                                               "bendStep7", "bendLimitOpening", "bendLimitCent", "strengthAtLevel2", "strengthAtLevel4",
                                               "strengthAtLevel6", "strengthAtLevel8", "strengthAtLevel10", "strengthAtLevel12",
                                               "strengthAtLevel14", "strengthAtLevel16", "strengthAtLevel18", "strengthAtLevel20",
                                               "dynamicRange", "releaseTime"});
    CHECK(curves == std::vector<std::string>{"reedLength", "reedWidth", "reedMassPerArea", "reedDamping", "reedRest", "sideGap", "chamberVolume",
                                             "channelLength", "channelArea", "valveArea"});

    std::vector<std::string> names;
    for (const Preset& v : templates()) names.push_back(v.name);
    CHECK(names == std::vector<std::string>{"accordion", "harmonium", "melodica", "harmonica"});
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        // untuned, the tuned values are missing (IK2-11 a: an error, not a silent fallback)
        Values raw = valuesFrom(v.performance);
        CHECK(sanitizeValues(t.table, raw).size() == tunedNames().size());
        // every curve per key carries support points within the key range, origin and sources
        for (const ParameterSpec& a : t.table.values)
            if (a.kind == ValueKind::Curve && !a.tuned)
            {
                CAPTURE(a.name);
                const Curve& k = raw.curve(a.name);
                REQUIRE_FALSE(k.points.empty());
                CHECK(k.points.front().note == v.performance.noteMin);
                CHECK(k.points.back().note == v.performance.noteMax);
                CHECK_FALSE(k.origin.empty());
                CHECK_FALSE(k.sources.empty());
            }
        // tuned: the defaults lie within the limits, sanitizing changes nothing, back into the performance and into
        // values again is the same
        Values w = valuesFrom(v.performance);
        const Values g = tunedValues(v, true);
        for (const std::string& n : tunedNames()) w.set(n, *g.find(n));
        w.set(std::string(kReference), *g.find(kReference));
        const Values previous = w;
        const std::vector<std::string> f = sanitizeValues(t.table, w);
        CHECK_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
        CHECK(w == previous);
        CHECK(valuesFrom(performanceFrom(w)) == w);
    }
    // the ranks as lists: the accordion Musette and the bass side 8′ + 4′ (ZV6 a)
    const ReedPerformance& a = accordion();
    REQUIRE(a.courses.size() == 2);
    CHECK(a.courses[1].beatingA4Hz == 2.0);
    REQUIRE(a.bassCourses.size() == 2);
    CHECK(a.bassCourses[0].semitones == 0);
    CHECK(a.bassCourses[1].semitones == 12);
    CHECK(a.bassCourses[1].level == 0.7);
    CHECK(a.bassFrom == 53);
    CHECK(a.windMinPa == 200.0);
    CHECK(a.windMaxPa == 1600.0);
}

TEST_CASE("InstrumentModels 34j-6 core freeReed: the curves per key read their law at every key")
{
    // S190 34j-5 §3, §4: value at C4 times (f/f_C4)^exponent; the curve hits the law at every key, also at the kink F3
    const ReedPerformance s = templateValue("accordion").performance;
    const auto law = [](double c4, double high, int n) { return c4 * std::pow(hzOf(n) / hzOf(60), high); };
    double largestDeviation = 0.0;
    for (int n = s.noteMin; n <= s.noteMax; ++n)
    {
        CAPTURE(n);
        const ReedAtKey z = reedAt(s, n);
        const bool bass = n < 53;
        const double expected[] = {law(32.8e-3, -0.42, n), law(3.45e-3, -0.2, n), bass ? law(0.288e-3, -0.8, n) : law(0.3e-3, -0.7, n),
                               bass ? law(0.14e-3, -0.4, n) : law(0.14e-3, -0.7, n), law(60e-3, -0.42, n), law(6e-6, -0.9, n),
                               law(1e-6, -0.9, n)};
        const double actual[] = {z.length, z.width, z.rest, z.gap, z.channelLength, z.valve, z.reedChamber};
        for (std::size_t i = 0; i < std::size(expected); ++i) largestDeviation = std::max(largestDeviation, std::abs(actual[i] / expected[i] - 1.0));
        const double mu = (bass ? law(2.388, -1.2, n) : law(2.92, -0.7, n));
        largestDeviation = std::max(largestDeviation, std::abs(z.mass / (mu * 0.5 * z.length * z.width) - 1.0));
        CHECK(z.zeta == doctest::Approx(0.003).epsilon(1e-12));
    }
    MESSAGE("Accordion: largest deviation of the curves from the law " << largestDeviation);
    CHECK(largestDeviation < 1e-12);
    // the mass at C4 is that of the reed of Adachi et al. 2026 Tab. 1: (2/3) · 0.248 g
    CHECK(reedAt(s, 60).mass == doctest::Approx(2.0 / 3.0 * 0.248e-3).epsilon(1e-3));
    // the wind: geometric over the Expression, the middle at the medium pressure
    CHECK(windAt(s, 0.0) == 200.0);
    CHECK(windAt(s, 1.0) == doctest::Approx(1600.0).epsilon(1e-12));
    CHECK(windCenter(s) == doctest::Approx(std::sqrt(200.0 * 1600.0)).epsilon(1e-12));
}

TEST_CASE("InstrumentModels 34j-6 core freeReed: the fingerprints from werte/zunge_ic.txt bit for bit")
{
    const Evidence& b = evidence();
    REQUIRE(b.fingerprint.size() == 53);
    int checked = 0;
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        for (const auto& [name, a] : fingerprintCases(s))
        {
            CAPTURE(name);
            REQUIRE(b.fingerprint.count(name) == 1);
            CHECK(fingerprintOf(s, a) == b.fingerprint.at(name));
            ++checked;
        }
    }
    CHECK(checked == 53);

    // through the core: Expression and bass side as lanes at the start (level 0). Since XB1 a (S296) the Expression
    // acts on the level in dB — strength and rest from `atLevelWithFactor`, here the same tone computed directly
    const auto direct = [&](const Preset& v, int n, double velocityLevel, double e, double holdS, double pitchCent = 0.0) {
        const ReedPerformance s = performanceTuned(v.name);
        const dynamics::AtLevel on = dynamics::atLevelWithFactor(s.strengthPerLevel, s.dynamicsDb, n, velocityLevel, e);
        ReedStroke a = tone(n, on.strength, holdS);
        a.level = on.level;
        a.pitchCent = pitchCent;
        return fingerprintOf(s, a);
    };
    const auto viaCore = [&](const Preset& v, int n, double e, Frames hold, std::vector<Lane> more = {}) {
        std::vector<Lane> lanes = {laneAt(lane::kExpression, e)};
        for (Lane& x : more) lanes.push_back(std::move(x));
        return coreFingerprint(v.name, n, hold, std::move(lanes));
    };
    CHECK(viaCore(templateValue("accordion"), 69, 0.5, 38400) == direct(templateValue("accordion"), 69, 0.0, 0.5, 0.8));
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const int low = std::max(v.performance.noteMin, v.performance.bassFrom);
        const int center = (low + v.performance.noteMax) / 2;
        const std::string basis = "zunge_" + v.performance.name + "_m";
        for (const int n : {low, center, v.performance.noteMax})
        {
            CHECK(viaCore(v, n, 1.0, 19200) == b.fingerprint.at(basis + std::to_string(n) + "_e1"));
            CHECK(viaCore(v, n, 0.5, 19200) == direct(v, n, 0.0, 0.5, 0.4));
        }
        // ZV9 a: `pitch` at the start through the tuned curve; without a bend (harmonium, harmonica) it sounds as
        // without a lane
        const std::string bend = basis + std::to_string(center) + "_bend", without = basis + std::to_string(center) + "_e05";
        CHECK(viaCore(v, center, 0.5, 19200, {laneAt(lane::kPitch, -20.0)}) == direct(v, center, 0.0, 0.5, 0.4, -20.0));
        CHECK((b.fingerprint.at(bend) == b.fingerprint.at(without)) == !v.performance.bendByValve);
        // ZV10 a: the level through the core like the strength of the curve; with a lane both on the level (XB1 a)
        CHECK(coreFingerprint(v.name, center, 19200, {}, -10) == b.fingerprint.at(basis + std::to_string(center) + "_stufe10"));
        CHECK(coreFingerprint(v.name, center, 19200, {laneAt(lane::kExpression, 0.5)}, -10) == direct(v, center, -10.0, 0.5, 0.4));
    }
    CHECK(viaCore(templateValue("accordion"), 40, 0.5, 19200) == direct(templateValue("accordion"), 40, 0.0, 0.5, 0.4));
    // without the lane `expression` the full strength (SK4 a)
    CHECK(coreFingerprint("melodica", 68, 19200, {}) == b.fingerprint.at("zunge_Melodica_m68_e1"));
    // the vibrato of the core: 5 Hz (IC default), otherwise like the direct call
    {
        ReedStroke vib = tone(68, 1.0, 0.4);
        vib.vibratoCent = 20.0;
        CHECK(viaCore(templateValue("melodica"), 68, 1.0, 19200, {laneAt(lane::kVibrato, 20.0)}) == fingerprintOf(performanceTuned("melodica"), vib));
    }
}

TEST_CASE("InstrumentModels 34j-2 core freeReed: the reference after the table")
{
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        std::vector<std::string> errorText;
        const double lv = normalizeByTable(cores(), kCoreName, tunedValues(v, false), &errorText);
        REQUIRE_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
        CHECK(hexOf(lv) == evidence().referenceLv.at(v.performance.name));
        MESSAGE(v.name << ": reference " << lv);
    }
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: speaks by itself and oscillates a little below f0; dies away after the wind")
{
    const ReedPerformance& s = accordion();
    const double f0 = valueAtNote(s.naturalFrequencyPerNote, 60, Scale::Logarithmic);
    std::vector<double> t;
    const lumi::measure::ReedTone m = lumi::measure::measureOneReed(s, f0, 60, tone(60, 0.5), 48000, &t);
    REQUIRE(m.isOscillating);
    MESSAGE("Reed C4: f0 " << f0 << " Hz, plays " << m.playingHz << " Hz, Amplitude " << 100.0 * m.amplitudeRel << " % (Cottingham: 15 %)");
    CHECK(m.playingHz < f0);
    CHECK(m.playingHz > 0.97 * f0);
    CHECK(m.amplitudeRel > 0.02);
    double support = 0.0, to = 0.0;
    for (std::size_t i = 28800; i < 33600; ++i) support += t[i] * t[i];
    for (std::size_t i = 43200; i < 48000; ++i) to += t[i] * t[i];
    CHECK(to < 0.01 * support);
}

TEST_CASE("InstrumentModels 34j-6 IC test_zunge: accordion every third treble note in the middle to ±10 cents; ff speaks faster")
{
    // ZV5 a: ±10 cents at the medium pressure; the pitch follows the pressure (higher at pp, lower at ff — quantity for
    // the report)
    const ReedPerformance& s = accordion();
    int hit = 0, total = 0;
    double ppHigh = -1e9, ffLow = 1e9;
    for (int note = s.bassFrom; note <= s.noteMax; note += 3)
    {
        CAPTURE(note);
        const lumi::measure::ReedTone pp = lumi::measure::measureFirstReed(s, tone(note, 0.0), 38400);
        const lumi::measure::ReedTone mf = lumi::measure::measureFirstReed(s, tone(note, 0.5), 38400);
        const lumi::measure::ReedTone ff = lumi::measure::measureFirstReed(s, tone(note, 1.0), 38400);
        REQUIRE(pp.isOscillating);
        REQUIRE(mf.isOscillating);
        REQUIRE(ff.isOscillating);
        ++total;
        if (std::abs(centOf(mf.playingHz, note)) < 10.0) ++hit;
        ppHigh = std::max(ppHigh, centOf(pp.playingHz, note));
        ffLow = std::min(ffLow, centOf(ff.playingHz, note));
        CHECK(ff.attackTransientS <= pp.attackTransientS + 0.02);
    }
    MESSAGE("Accordion (YIN, M rank): " << hit << " of " << total << " in the middle to ±10 cents; pp up to " << ppHigh << ", ff up to " << ffLow
                                        << " Cent");
    CHECK(hit == total);
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: accordion musette beats with 2 Hz at A4 (Hergert)")
{
    std::vector<float> t;
    computeReedTone(accordion(), tone(69, 0.5, 3.0), t, 144000);
    std::vector<double> h;
    for (std::size_t i = 24000; i + 2400 <= 120000; i += 2400) h.push_back(band(t, i, 2400, 440.0));
    double best = 0.0, bestHz = 0.0;
    for (double fm = 0.5; fm <= 6.0; fm += 0.05)
    {
        std::complex<double> s(0.0, 0.0);
        double mean = 0.0;
        for (const double x : h) mean += x / h.size();
        for (std::size_t i = 0; i < h.size(); ++i) s += (h[i] - mean) * std::exp(std::complex<double>(0.0, -2.0 * kPi * fm * i * 0.05));
        if (std::abs(s) > best)
        {
            best = std::abs(s);
            bestHz = fm;
        }
    }
    MESSAGE("Accordion A4 musette: beating " << bestHz << " Hz");
    CHECK(bestHz == doctest::Approx(2.0).epsilon(0.15));
}

TEST_CASE("InstrumentModels 34j-6 IC test_zunge: the valve lowers the pitch; bass side 8′ and 4′; bellows change")
{
    const ReedPerformance& s = accordion();
    std::vector<float> t0;
    const lumi::measure::ReedTone m0 = lumi::measure::measureFirstReed(s, tone(64, 0.6), 38400);
    computeReedTone(s, tone(64, 0.6), t0, 38400);
    ReedStroke b = tone(64, 0.6);
    b.valveFactor = 0.5;
    const lumi::measure::ReedTone mb = lumi::measure::measureFirstReed(s, b, 38400);
    MESSAGE("Accordion E4: valve half open gives " << 1200.0 * std::log2(mb.playingHz / m0.playingHz) << " Cent");
    REQUIRE(mb.isOscillating);
    CHECK(mb.playingHz < m0.playingHz * std::exp2(-2.0 / 1200.0));
    // the bass side: both footages sound (ZV6 a: 8′ on the note, 4′ an octave above it)
    for (const int n : {29, 40, 52})
    {
        CAPTURE(n);
        std::vector<float> bass;
        computeReedTone(s, tone(n, 0.5), bass, 38400);
        CHECK(rms(bass) > 0.0);
        CHECK(band(bass, 14400, 16384, hzOf(n)) > 0.0);
        CHECK(band(bass, 14400, 16384, hzOf(n + 12)) > 0.0);
    }
    ReedStroke w = tone(64, 0.6);
    w.bellowsChangeS = 0.4;
    std::vector<float> tw;
    computeReedTone(s, w, tw, 38400);
    CHECK(tw != t0);
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: harmonium; melodica; harmonica play their middle to ±10 cents")
{
    for (const char* name : {"harmonium", "melodica", "harmonica"})
    {
        CAPTURE(name);
        const ReedPerformance s = performanceTuned(name);
        const int n = (s.noteMin + s.noteMax) / 2;
        const lumi::measure::ReedTone m = lumi::measure::measureFirstReed(s, tone(n, 0.5), 38400);
        REQUIRE(m.isOscillating);
        CHECK(std::abs(centOf(m.playingHz, n)) < 10.0);
    }
}

TEST_CASE("InstrumentModels 34j-2 IC test_zunge: determinism across threads; inner quantity reedTip")
{
    const ReedPerformance& s = accordion();
    std::vector<float> a;
    computeReedTone(s, tone(69, 0.5), a, 28800);
    std::vector<std::vector<float>> q(2);
    parallelPer(2, [&](std::size_t i) { computeReedTone(s, tone(69, 0.5), q[i], 28800); }, 2);
    CHECK(a == q[0]);
    CHECK(a == q[1]);
    CHECK(fingerprint(a) == evidence().fingerprint.at("zunge_Akkordeon_m69_mf"));
    // the inner quantity through the core: equal to the measurement of the first reed
    std::vector<std::string> errorText;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, tunedValues(templateValue("accordion"), true), &errorText);
    REQUIRE(k != nullptr);
    ToneJob job = singleNote(69, hzOf(69), 0, 38400, 28800, 48000.0);
    InnerQuantities innerQuantities;  // without a lane: the full strength
    innerQuantities.requested = {std::string(kInnerTip)};
    std::vector<float> t;
    k->compute(job, t, &innerQuantities);
    REQUIRE(innerQuantities.result.size() == 1);
    REQUIRE(innerQuantities.result.front().values.size() == 1);
    CHECK(innerQuantities.result.front().values.front() == lumi::measure::measureFirstReed(s, tone(69, 1.0), 28800).amplitudeRel);
    CHECK(innerQuantities.result.front().values.front() > 0.02);
    // the tail is the tuned release tail of the key (ZV11 a), at most `maximum`; silent without a note
    const auto releaseTail = static_cast<Frames>(std::ceil(tailAt(s, 69) * 48000.0));
    CHECK(releaseTail > 100);
    CHECK(k->tail(job, 1'000'000) == releaseTail);
    CHECK(k->tail(job, 100) == 100);
    ToneJob empty;
    empty.frames = 10;
    k->compute(empty, t);
    CHECK(t == std::vector<float>(10, 0.0f));
}

TEST_CASE("InstrumentModels 34j-7 core freeReed: running wind — constant lane bit for bit; bellows change as a lane")
{
    // a lane with equal points computes like a fixed value (34j-7: "constant lane bit for bit like 34j-6")
    const Evidence& b = evidence();
    const auto two = [](std::string_view name, double w) { return Lane{std::string(name), {LanePoint{0, w}, LanePoint{12000, w}}}; };
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const int low = std::max(v.performance.noteMin, v.performance.bassFrom), center = (low + v.performance.noteMax) / 2;
        const std::string basis = "zunge_" + v.performance.name + "_m" + std::to_string(center);
        CHECK(coreFingerprint(v.name, center, 19200, {two(lane::kExpression, 1.0)}) == b.fingerprint.at(basis + "_e1"));
        // since XB1 a (S296) Expression 0.5 is no longer the strength 0.5 of the evidence: against the fixed value
        const Lane fixed = laneAt(lane::kExpression, 0.5);
        const std::string e05 = coreFingerprint(v.name, center, 19200, {fixed});
        CHECK(coreFingerprint(v.name, center, 19200, {two(lane::kExpression, 0.5)}) == e05);
        CHECK(coreFingerprint(v.name, center, 19200, {two(lane::kExpression, 0.5), two(lane::kPitch, -20.0)}) ==
              coreFingerprint(v.name, center, 19200, {fixed, laneAt(lane::kPitch, -20.0)}));
        CHECK(coreFingerprint(v.name, center, 19200, {two(lane::kExpression, 0.5), two(kLaneBellows, 0.0)}) == e05);
    }
    // the vibrato as a constant lane equals the fixed value
    CHECK(coreFingerprint("melodica", 68, 19200, {two(lane::kExpression, 0.5), two(lane::kVibrato, 20.0)}) ==
          coreFingerprint("melodica", 68, 19200, {laneAt(lane::kExpression, 0.5), laneAt(lane::kVibrato, 20.0)}));
    // the bellows change as a lane (0 → 1 at 0.2 s): the pressure drops as with the fixed change `bellowsChangeS`, only at
    // this frame; before it equal to the tone without a change
    ReedStroke w = tone(69, 0.5, 0.4);
    w.bellowsContour = Lane{std::string(kLaneBellows), {LanePoint{0, 0.0}, LanePoint{9600, 0.0}, LanePoint{9600, 1.0}}};
    std::vector<float> with, without, fixed;
    computeReedTone(accordion(), w, with, kFrames);
    computeReedTone(accordion(), tone(69, 0.5, 0.4), without, kFrames);
    ReedStroke f = tone(69, 0.5, 0.4);
    f.bellowsChangeS = 0.2;
    computeReedTone(accordion(), f, fixed, kFrames);
    CHECK(std::equal(with.begin(), with.begin() + 9600, without.begin()));
    CHECK(with != without);
    const auto energy = [](const std::vector<float>& t, std::size_t from, std::size_t to) {
        double e = 0.0;
        for (std::size_t i = from; i < to; ++i) e += double(t[i]) * double(t[i]);
        return e;
    };
    // softer in the drop, and as deep as the fixed change (to 1 %)
    CHECK(energy(with, 10080, 12480) < 0.8 * energy(without, 10080, 12480));
    CHECK(energy(with, 9600, 19200) == doctest::Approx(energy(fixed, 9600, 19200)).epsilon(0.01));
}

TEST_CASE("InstrumentModels 34j-7 core freeReed: the velocity level sets the strength per key and the tail is the release tail (ZV10 a; ZV11 a)")
{
    // ZV10 a: at every key the strength falls with the level, 1 at 0 dB, 0 below the dynamics; verified on the tone, a
    // note at −x dB sounds x LU softer, at most down to the dynamics of the key (TM1 a) — measured S191 with the grid
    // 1.8 LU. ZV11 a: after the tail the tone is at every strength 60 dB below the held one (nothing cut off).
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const ReedPerformance s = performanceTuned(v.name);
        REQUIRE(static_cast<int>(s.strengthPerLevel.size()) == kStrengthLevels);
        int notMonotonic = 0;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
        {
            CAPTURE(n);
            CHECK(strengthAt(s, n, 0.0) == 1.0);
            double previous = 1.0;
            for (int k = 0; k < kStrengthLevels; ++k)
            {
                const double st = valueAtNote(s.strengthPerLevel[static_cast<std::size_t>(k)], n, Scale::Linear);
                CHECK(st >= 0.0);
                CHECK(st <= 1.0);
                if (st > previous + 1e-9) ++notMonotonic;
                previous = st;
                CHECK(strengthAt(s, n, strengthLevelDb(k)) == doctest::Approx(st).epsilon(1e-12));
            }
            // linear between the levels; BD3 a (S272): below the dynamics of the key strength 0 and the rest as level
            const double s2 = strengthAt(s, n, -2.0);
            CHECK(strengthAt(s, n, -1.0) == doctest::Approx(0.5 * (1.0 + s2)).epsilon(1e-12));
            const double dyn = valueAtNote(s.dynamicsDb, n, Scale::Linear);
            CHECK(dyn > 0.0);
            const dynamics::AtLevel bottom = levelAt(s, n, -dyn - 6.0);
            CHECK(bottom.strength == 0.0);
            CHECK(bottom.level == doctest::Approx(std::pow(10.0, -6.0 / 20.0)).epsilon(1e-12));
            CHECK(levelAt(s, n, -0.5 * dyn).level == 1.0);
            CHECK(tailAt(s, n) > 0.01);
        }
        CHECK(notMonotonic == 0);
        // verified on the tone, every fourth key
        std::vector<int> notes;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) notes.push_back(n);
        const std::vector<double> steps = {-1.0, -3.0, -6.0, -10.0, -15.0, -20.0};
        const std::size_t per = steps.size() + 2;
        std::vector<double> l(notes.size() * per);
        parallelPer(l.size(), [&](std::size_t k) {
            const int n = notes[k / per];
            const std::size_t j = k % per;
            const double e = j == 0 ? 1.0 : j == 1 ? 0.0 : strengthAt(s, n, steps[j - 2]);
            l[k] = lumi::measure::toneLoudness(s, n, e);
        });
        double errorText = 0.0;
        for (std::size_t i = 0; i < notes.size(); ++i)
        {
            const double full = l[i * per], noiseFloor = l[i * per + 1] - full;
            for (std::size_t j = 0; j < steps.size(); ++j)
                errorText = std::max(errorText, std::abs(l[i * per + 2 + j] - full - std::max(steps[j], noiseFloor)));
        }
        MESSAGE(v.name << ": velocity level → strength at the tone up to " << errorText << " LU beside the target");
        CHECK(errorText < 2.0);
        // the tail (ZV13 a): the tuner measures (without a reference, as it tunes) bit for bit what the curve carries; at
        // every hold duration and strength the tone afterwards is 60 dB below the loudest position of the same note
        ReedPerformance withoutReference = s;
        withoutReference.outputReference = 1.0;
        const std::vector<int> three = {notes.front(), notes[notes.size() / 2], notes.back()};
        const double hold[] = {0.25, 1.0, 4.0}, strength[] = {0.0, 0.5, 1.0};
        std::vector<double> measured(three.size()), rest(three.size() * 9), peak(three.size() * 9);
        parallelPer(three.size() * 10, [&](std::size_t k) {
            const std::size_t i = k / 10, j = k % 10;
            const int n = three[i];
            if (j == 0)
            {
                measured[i] = lumi::measure::measureTail(withoutReference, n);
                return;
            }
            const double h = hold[(j - 1) / 3], e = strength[(j - 1) % 3];
            const auto end = static_cast<std::size_t>(std::llround(h * 48000.0));
            const auto to = static_cast<std::size_t>(std::ceil(tailAt(s, n) * 48000.0));
            std::vector<float> t;
            computeReedTone(s, tone(n, e, h), t, static_cast<std::int64_t>(end + to + 12000));
            double high = 0.0, after = 0.0;
            for (std::size_t b = 0; b + 240 <= t.size(); b += 240)
            {
                double x = 0.0;
                for (std::size_t q = 0; q < 240; ++q) x += double(t[b + q]) * double(t[b + q]);
                high = std::max(high, x / 240.0);
                if (b >= end + to) after = std::max(after, x / 240.0);
            }
            peak[i * 9 + j - 1] = high;
            rest[i * 9 + j - 1] = after;
        });
        double longest = 0.0;
        for (std::size_t i = 0; i < three.size(); ++i)
        {
            CAPTURE(three[i]);
            CHECK(measured[i] == doctest::Approx(tailAt(s, three[i])).epsilon(1e-12));
            longest = std::max(longest, tailAt(s, three[i]));
            for (std::size_t j = 0; j < 9; ++j)
            {
                CAPTURE(j);
                CHECK(rest[i * 9 + j] <= peak[i * 9 + j] * 1e-6);
            }
        }
        MESSAGE(v.name << ": tail at three keys up to " << longest << " s");
    }
}

TEST_CASE("InstrumentModels 34j-6 guard freeReed: every key covers the wind range")
{
    // 34j-6: every reed speaks at windMin, in the middle and at windMax; in the middle to ±10 cents (ZV5 a); the
    // loudness of the reeds over the key range at most 15 LU (LP3 a) — the measurement chain of the test bench S190.
    // Named exception (S190 §4, §8 "F1 at 200 Pa"): the lowest bass reed F1 is still growing after 1 s at windMin — it
    // speaks, only more slowly than the measurement waits; what is checked is that it grows and is the only one.
    const auto exception = [](std::string_view name, int note, int velocityLevel) { return name == "accordion" && note == 29 && velocityLevel == 0; };
    const auto start = std::chrono::steady_clock::now();
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const ReedPerformance s = performanceTuned(v.name);
        const lumi::measure::ReedWindRange w = lumi::measure::measureWindRange(s);
        int speaks[3] = {0, 0, 0};
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9}, centCenter = 0.0;
        for (std::size_t i = 0; i < w.notes.size(); ++i)
        {
            const lumi::measure::ReedKey* m[3] = {&w.min[i], &w.center[i], &w.max[i]};
            for (int j = 0; j < 3; ++j)
            {
                CAPTURE(w.notes[i]);
                CAPTURE(j);
                if (exception(v.name, w.notes[i], j))
                {
                    CHECK(m[j]->isGrowing);
                    CHECK(m[j]->ampPerRest > 0.25);
                    continue;
                }
                CHECK(m[j]->speaks);
                if (!m[j]->speaks) continue;
                ++speaks[j];
                lo[j] = std::min(lo[j], m[j]->lufs);
                hi[j] = std::max(hi[j], m[j]->lufs);
            }
            centCenter = std::max(centCenter, std::abs(centOf(w.center[i].hz, w.notes[i])));
        }
        MESSAGE(v.name << ": speaks " << speaks[0] << " / " << speaks[1] << " / " << speaks[2] << " of " << w.notes.size()
                       << ", loudness over the key range " << hi[0] - lo[0] << " / " << hi[1] - lo[1] << " / " << hi[2] - lo[2]
                       << " LU, in the middle up to " << centCenter << " Cent");
        CHECK(centCenter < 10.0);
        for (int j = 0; j < 3; ++j) CHECK(hi[j] - lo[j] <= 15.0);
    }
    MESSAGE("Wind range of all four in " << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << " s");
}

TEST_CASE("InstrumentModels 34j-6 guard freeReed: the bend per key — monotonic; limit; inversion (ZV7 a–ZV9 a)")
{
    for (const char* name : {"accordion", "melodica"})
    {
        CAPTURE(name);
        const ReedPerformance s = performanceTuned(name);
        REQUIRE(s.bendByValve);
        int notMonotonic = 0;
        double largestError = 0.0;
        for (int n = s.noteMin; n <= s.noteMax; ++n)
        {
            CAPTURE(n);
            const double limitF = valueAtNote(s.bendLimitOpening, n, Scale::Logarithmic);
            const double limitC = valueAtNote(s.bendLimitCent, n, Scale::Linear);
            CHECK(limitC <= 0.0);
            CHECK(limitF <= 1.0);
            // the curve falls with the opening (uniquely invertible — tipping point of ZV7 a), up to the limit
            double previous = 0.0;
            for (int k = 0; k < kBendSteps && bendStep(k) > limitF; ++k)
            {
                const double c = valueAtNote(s.bendCentPerStep[static_cast<std::size_t>(k)], n, Scale::Linear);
                if (c > previous + 0.5) ++notMonotonic;
                previous = c;
            }
            if (limitC > previous + 0.5) ++notMonotonic;
            // the inversion: −5 / −10 / −20 cents at the medium pressure, measured against open, to 2.5 cents (ZV8 a:
            // tabulation up to 2 cents)
            if (n % 4 != 1) continue;
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic);
            const double open = lumi::measure::measureReedKey(s, f0, n, windCenter(s)).hz;
            for (const double target : {-5.0, -10.0, -20.0})
            {
                const double f = valveForCent(s, n, target);
                CHECK(f <= 1.0);
                CHECK(f >= limitF * (1.0 - 1e-12));
                const lumi::measure::ReedKey m = lumi::measure::measureReedKey(s, f0, n, windCenter(s), f);
                REQUIRE(m.speaks);
                const double actual = 1200.0 * std::log2(m.hz / open);
                largestError = std::max(largestError, std::abs(actual - std::max(target, limitC)));
            }
            CHECK(valveForCent(s, n, 20.0) == 1.0);  // only downwards
            CHECK(valveForCent(s, n, 0.0) == 1.0);
        }
        // ZV7 a: deep at F3 (S190 §7: down to −33 cents at 0.35; bracketed about −60), no bend from C♯6 on
        CHECK(valueAtNote(s.bendLimitCent, 53, Scale::Linear) < -40.0);
        if (s.noteMax >= 85) CHECK(valueAtNote(s.bendLimitCent, 85, Scale::Linear) > -2.0);
        MESSAGE(std::string(name) << ": limit at F3 " << valueAtNote(s.bendLimitCent, 53, Scale::Linear) << " cents at opening "
                     << valueAtNote(s.bendLimitOpening, 53, Scale::Logarithmic) << ", inversion up to " << largestError << " cents off");
        CHECK(notMonotonic == 0);
        CHECK(largestError < 2.5);
    }
    // without a bend: the curves flat, `pitch` leaves the valve open
    for (const char* name : {"harmonium", "harmonica"})
    {
        const ReedPerformance s = performanceTuned(name);
        CHECK_FALSE(s.bendByValve);
        CHECK(valveForCent(s, (s.noteMin + s.noteMax) / 2, -50.0) == 1.0);
    }
}

TEST_CASE("InstrumentModels 34j-6 tuner freeReed: melodica bit for bit like the file; reference; guard for stale values")
{
    const std::vector<std::string> one = tunedNames();  // all tuned values are created together
    REQUIRE(lumi::measure::tunerFor(lumi::measure::tuners(), kCoreName) != nullptr);
    Values w = valuesFrom(templateValue("melodica").performance);
    const auto start = std::chrono::steady_clock::now();
    const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(cores(), lumi::measure::tuners(), kCoreName, w, true, true);
    const double duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    MESSAGE("Melodica tuned and normalized in " << duration << " s on " << poolThreads() << " threads (32 keys)");
    CHECK_MESSAGE(b.errorText.empty(), (b.errorText.empty() ? std::string() : b.errorText.front()));
    CHECK(b.tuned == one);
    REQUIRE(b.withReference);
    CHECK(hexOf(b.reference) == evidence().referenceLv.at("Melodica"));
    for (const std::string& n : one)
    {
        CAPTURE(n);
        CHECK(w.curve(n).points == evidence().curves.at("Melodica").at(n));
    }
    CHECK(sanitizeValues(coreType().table, w).empty());
    // the guard (IK2-11 a): freshly tuned nothing is stale, the reference fits
    CHECK(lumi::measure::staleValues(cores(), kCoreName, w).empty());
    CHECK_FALSE(lumi::measure::referenceStale(cores(), kCoreName, w));
    // deliberately stale: one curve of the reed changed — the tuned curve reports itself
    Values old = w;
    Curve d = old.curve("reedDamping");
    for (NoteValue& p : d.points) p.value *= 1.5;
    old.set("reedDamping", d);
    CHECK(lumi::measure::staleValues(cores(), kCoreName, old) == one);
    // a foreign fingerprint on one tuned value is enough
    Values foreign = w;
    foreign.rememberFingerprint(std::string(kNaturalFrequency), "0000");
    CHECK(lumi::measure::staleValues(cores(), kCoreName, foreign) == std::vector<std::string>{std::string(kNaturalFrequency)});
    // a wrong reference is noticed
    Values reference = w;
    reference.set(std::string(kReference), b.reference * 1.01);
    CHECK(lumi::measure::referenceStale(cores(), kCoreName, reference));
}

TEST_CASE("InstrumentModels 34j-6 tuner freeReed: all four bit for bit like the file (LUMIVIZ_34J_TUNE=1)")
{
    if (!variable("LUMIVIZ_34J_TUNE"))
    {
        MESSAGE("LUMIVIZ_34J_TUNE=1 tunes all four instruments on the model (melodica always runs, in the case before)");
        return;
    }
    double total = 0.0;
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const auto start = std::chrono::steady_clock::now();
        const lumi::measure::ReedTuning st = lumi::measure::reedTuning(v.performance);
        const double duration = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        total += duration;
        MESSAGE(v.name << ": " << (v.performance.noteMax - v.performance.noteMin + 1) << " keys in " << duration << " s");
        CHECK(st.muted.empty());
        for (const auto& [n, k] : tunedCurves(st))
        {
            CAPTURE(n);
            CHECK(k.points == evidence().curves.at(v.performance.name).at(n));
        }
    }
    MESSAGE("all four in " << total << " s on " << poolThreads() << " Threads");
}

namespace
{

/// The loudness of the whole tone (all ranks, housing, reference) at one Expression: held for 1 s, momentary over
/// the last 0.4 s of the hold — the quantity of the finding S188 (loudness over the key range of the instrument).
double toneLufs(const ReedPerformance& s, int note, double e)
{
    return lumi::measure::toneLoudness(s, note, e);
}

/// ZV12 a: the timbre of a reed or of the whole tone at one Expression — partials 1 … 20 (Hann, 9600 values
/// from 0.6 s, held for 1 s) once at the target frequency of the key (like the measurement S191) and once at the measured
/// pitch of the first reed (zero crossings of the displacement in the last half of the hold).
struct Timbre
{
    double fTarget = 0.0, fActual = 0.0;
    double centroidTarget = 0.0, centroidActual = 0.0;  ///< centroid of the partials (Hz), weighted with the magnitude
    std::vector<double> dbActual;                 ///< levels of the partials against the first (dB), at the measured pitch
    double ampPerRest = 0.0;                      ///< half the span of the displacement / rest opening
};

const Course& firstRank(const ReedPerformance& s, int note)
{
    const bool bass = s.bassFrom > 0 && note < s.bassFrom;
    return (bass ? s.bassCourses : s.courses).front();
}

Timbre timbre(const ReedPerformance& s, int note, double e, bool wholeTone)
{
    Timbre k;
    const ReedOfCourse z = reedOfCourse(s, firstRank(s, note), note);
    std::vector<double> out, y;
    ReedMeasurement m;
    m.displacement = &y;
    computeOneReed(s, z.f0, z.note, tone(note, e, 1.0), out, 57600, &m);
    // the pitch from the rising zero crossings around the center, 0.5 … 1 s
    double lo = 1e30, hi = -1e30;
    for (std::size_t i = 24000; i < 48000; ++i)
    {
        lo = std::min(lo, y[i]);
        hi = std::max(hi, y[i]);
    }
    const double center = 0.5 * (lo + hi);
    k.ampPerRest = 0.5 * (hi - lo) / reedAt(s, z.note).rest;
    double first = -1.0, last = -1.0;
    int number = 0;
    for (std::size_t i = 24001; i < 48000; ++i)
    {
        const double u = y[i - 1] - center, v = y[i] - center;
        if (u < 0.0 && v >= 0.0)
        {
            const double t = (static_cast<double>(i - 1) + u / (u - v)) / 48000.0;
            if (number == 0) first = t;
            last = t;
            ++number;
        }
    }
    k.fActual = number >= 3 ? (number - 1) / (last - first) : 0.0;
    k.fTarget = z.hz;
    std::vector<float> t;
    if (wholeTone)
        computeReedTone(s, tone(note, e, 1.0), t, 57600);
    else
        t.assign(out.begin(), out.end());
    const auto centroid = [&](double f, std::vector<double>* db) {
        double sum = 0.0, weight = 0.0, one = 0.0;
        for (int h = 1; h <= 20 && h * f < 20000.0; ++h)
        {
            const double b = band(t, 28800, 9600, h * f);
            if (h == 1) one = b;
            sum += h * f * b;
            weight += b;
            if (db != nullptr) db->push_back(20.0 * std::log10(std::max(b, 1e-30) / std::max(one, 1e-30)));
        }
        return weight > 0.0 ? sum / weight : 0.0;
    };
    k.centroidTarget = centroid(k.fTarget, nullptr);
    k.centroidActual = k.fActual > 0.0 ? centroid(k.fActual, &k.dbActual) : 0.0;
    return k;
}

}  // namespace

TEST_CASE("InstrumentModels ZV12 measurement case freeReed: timbre over the pressure (LUMIVIZ_ZV12_MEASUREMENT=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_ZV12_MEASUREMENT");
    if (target == nullptr || *target == '\0')
    {
        MESSAGE("LUMIVIZ_ZV12_MEASUREMENT=<datei.md> measures the timbre over the pressure at target frequency and measured pitch");
        return;
    }
    std::ostringstream o;
    o << "# ZV12 a: Klangfarbe ueber dem Druck am Kern freeReed (S192)\n\n"
         "> test_InstrumentModelsZunge, `LUMIVIZ_ZV12_MEASUREMENT`. Schwerpunkt der Teiltoene 1–20 (Hann, 9600 Werte ab 0,6 s, 1 s "
         "gehalten), Staerke 1 gegen 0. **Soll:** an h · Sollfrequenz der Taste (wie S191); **Ist:** an h · gemessener Tonhoehe der "
         "ersten Zunge (Nulldurchgaenge der Auslenkung). Je Zunge = die erste Zunge allein; ganzer Ton = alle Choere und Gehaeuse.\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        std::vector<int> notes;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) notes.push_back(n);
        const double steps[] = {0.0, 0.5, 1.0};
        std::vector<Timbre> reed(notes.size() * 3), whole(notes.size() * 3);
        parallelPer(2 * reed.size(), [&](std::size_t k) {
            const std::size_t i = k / 6, j = (k / 2) % 3;
            (k % 2 == 0 ? reed : whole)[i * 3 + j] = timbre(s, notes[i], steps[j], k % 2 == 1);
        });
        int brighterTarget[2] = {0, 0}, brighterActual[2] = {0, 0};
        o << "\n## " << s.name << "\n\n| Note | Cent pp / mf / ff gegen Soll | Zunge: ff/pp Soll | Ist | ganzer Ton: Soll | Ist | Amplitude/Ruhe pp / ff | "
             "Teiltoene 2/3/5/10 gegen 1 bei pp (dB) | bei ff |\n|---|---|---|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < notes.size(); ++i)
        {
            const Timbre& pp = reed[i * 3];
            const Timbre& mf = reed[i * 3 + 1];
            const Timbre& ff = reed[i * 3 + 2];
            const double rz[2] = {ff.centroidTarget / pp.centroidTarget, ff.centroidActual / pp.centroidActual};
            const double rg[2] = {whole[i * 3 + 2].centroidTarget / whole[i * 3].centroidTarget, whole[i * 3 + 2].centroidActual / whole[i * 3].centroidActual};
            brighterTarget[0] += rz[0] > 1.0;
            brighterActual[0] += rz[1] > 1.0;
            brighterTarget[1] += rg[0] > 1.0;
            brighterActual[1] += rg[1] > 1.0;
            const auto db = [](const Timbre& k, std::size_t h) { return h < k.dbActual.size() ? k.dbActual[h] : -999.0; };
            const auto cent = [](const Timbre& k) { return k.fActual > 0.0 ? 1200.0 * std::log2(k.fActual / k.fTarget) : 0.0; };
            char z[400];
            std::snprintf(z, sizeof z, "| %d | %+.1f / %+.1f / %+.1f | %.2f | %.2f | %.2f | %.2f | %.2f / %.2f | %.0f / %.0f / %.0f / %.0f | %.0f / %.0f / %.0f / %.0f |\n",
                          notes[i], cent(pp), cent(mf), cent(ff), rz[0], rz[1], rg[0], rg[1], pp.ampPerRest, ff.ampPerRest, db(pp, 1), db(pp, 2), db(pp, 4),
                          db(pp, 9), db(ff, 1), db(ff, 2), db(ff, 4), db(ff, 9));
            o << z;
        }
        char zs[300];
        std::snprintf(zs, sizeof zs, "%s: heller bei ff — je Zunge Soll %d / Ist %d, ganzer Ton Soll %d / Ist %d von %zu", s.name.c_str(), brighterTarget[0],
                      brighterActual[0], brighterTarget[1], brighterActual[1], notes.size());
        o << "\n" << zs << "\n";
        MESSAGE(std::string(zs));
    }
    // the cause of the remainder (accordion E3–A3, melodica F3–A3: with more wind a smaller amplitude, darker): each
    // quantity of the chamber, the channel and the valve times 4 and times 1/4, the first reed alone, strength 0 against 1
    o << "\n## Ursache am Rest: Varianten an Akkordeon 45 / 49 / 53 / 57 (erste Zunge, Ist)\n\n| Variante | Note | ff/pp Schwerpunkt | "
         "Amplitude/Ruhe pp / ff | mittlere Lage/Ruhe pp / ff | Cent ff gegen mf |\n|---|---|---|---|---|---|\n";
    {
        const ReedPerformance basis = performanceTuned("accordion");
        struct Variant
        {
            const char* name;
            Curve ReedPerformance::* field;
            double factor;
        };
        const Variant variants[] = {{"wie gestimmt", nullptr, 1.0},
                                      {"Ventil x4", &ReedPerformance::valveAreaM2, 4.0},
                                      {"Ventil x1/4", &ReedPerformance::valveAreaM2, 0.25},
                                      {"Kanzelle x4", &ReedPerformance::reedChamberM3, 4.0},
                                      {"Kanzelle x1/4", &ReedPerformance::reedChamberM3, 0.25},
                                      {"Kanal-Laenge x4", &ReedPerformance::channelLengthM, 4.0},
                                      {"Kanal-Laenge x1/4", &ReedPerformance::channelLengthM, 0.25},
                                      {"Daempfung x4", &ReedPerformance::zeta, 4.0},
                                      {"Ruheoeffnung x2", &ReedPerformance::restM, 2.0}};
        const int notes[] = {45, 49, 53, 57};
        constexpr std::size_t kV = std::size(variants), kN = std::size(notes);
        std::vector<Timbre> r(kV * kN * 3);
        std::vector<double> placement(kV * kN * 3);
        parallelPer(r.size(), [&](std::size_t k) {
            const std::size_t vi = k / (kN * 3), ni = (k / 3) % kN, ei = k % 3;
            ReedPerformance s = basis;
            if (variants[vi].field != nullptr)
                for (NoteValue& p : (s.*variants[vi].field).points) p.value *= variants[vi].factor;
            r[k] = timbre(s, notes[ni], ei * 0.5, false);
            // the mean position of the reed (against the rest opening; negative = towards the slot)
            const ReedOfCourse z = reedOfCourse(s, firstRank(s, notes[ni]), notes[ni]);
            std::vector<double> out, y;
            ReedMeasurement m;
            m.displacement = &y;
            computeOneReed(s, z.f0, z.note, tone(notes[ni], ei * 0.5, 1.0), out, 57600, &m);
            double sum = 0.0;
            for (std::size_t i = 24000; i < 48000; ++i) sum += y[i];
            placement[k] = sum / 24000.0 / reedAt(s, z.note).rest;
        });
        for (std::size_t vi = 0; vi < kV; ++vi)
            for (std::size_t ni = 0; ni < kN; ++ni)
            {
                const std::size_t k = (vi * kN + ni) * 3;
                char z[300];
                std::snprintf(z, sizeof z, "| %s | %d | %.2f | %.2f / %.2f | %+.2f / %+.2f | %+.1f |\n", variants[vi].name, notes[ni],
                              r[k + 2].centroidActual / r[k].centroidActual, r[k].ampPerRest, r[k + 2].ampPerRest, placement[k], placement[k + 2],
                              r[k + 2].fActual > 0.0 && r[k + 1].fActual > 0.0 ? 1200.0 * std::log2(r[k + 2].fActual / r[k + 1].fActual) : 0.0);
                o << z;
            }
    }
    std::ofstream f(target, std::ios::binary);
    f << o.str();
    CHECK(f.good());
    MESSAGE("written: " << std::string(target));
}

TEST_CASE("InstrumentModels 34j-6 measurement case freeReed: the target quantities of 34j-5 at the core (LUMIVIZ_34J_MEASUREMENT=<datei.md>)")
{
    const char* target = std::getenv("LUMIVIZ_34J_MEASUREMENT");
    if (target == nullptr || std::string(target).empty())
    {
        MESSAGE("LUMIVIZ_34J_MEASUREMENT=<datei.md> measures per instrument and key the target quantities of 34j-5 at the tuned core");
        return;
    }
    std::ostringstream o;
    o << "# 34j-6 Messung am Kern freeReed (Rechenfassung 2)\n\n"
         "> test_InstrumentModelsZunge, `LUMIVIZ_34J_MEASUREMENT`. Je Zunge die Messkette des Pruefstands S190 (1 s gehalten, Tonhoehe aus den "
         "Nulldurchgaengen der Auslenkung, Lautheit mit AudioCore ueber die letzten 0,4 s, Einschwingen bis −5 dB der Endhuelle); gestimmt "
         "aus `werte/zunge_ic.txt`. Dazu die Lautheit des ganzen Tons (alle Choere, Gehaeuse) ueber den Umfang und der Bend ueber das "
         "Ventil.\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        const lumi::measure::ReedWindRange w = lumi::measure::measureWindRange(s);
        const double pressure[3] = {s.windMinPa, windCenter(s), s.windMaxPa};
        char header[256];
        std::snprintf(header, sizeof header, "\n## %s — Wind %.0f / %.0f / %.0f Pa, Noten %d–%d\n\n", s.name.c_str(), pressure[0], pressure[1], pressure[2], s.noteMin,
                      s.noteMax);
        o << header << "| Note | f0/f ct | min: ct | LUFS | ein ms | A/L % | Mitte: ct | LUFS | ein ms | A/L % | max: ct | LUFS | ein ms | A/L % |\n"
                     "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
        int ok[3] = {0, 0, 0};
        double lo[3] = {1e9, 1e9, 1e9}, hi[3] = {-1e9, -1e9, -1e9}, cent[3] = {0, 0, 0}, onsetLo = 1e9, onsetHi = 0, dynLo = 1e9, dynHi = -1e9;
        double slopeLo = 1e9, slopeHi = -1e9;
        for (std::size_t i = 0; i < w.notes.size(); ++i)
        {
            const int n = w.notes[i];
            const lumi::measure::ReedKey* m[3] = {&w.min[i], &w.center[i], &w.max[i]};
            char z[512];
            std::snprintf(z, sizeof z, "| %d | %+.1f |", n, 1200.0 * std::log2(valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic) / hzOf(n)));
            o << z;
            bool all = true;
            for (int j = 0; j < 3; ++j)
            {
                const double c = centOf(m[j]->hz, n);
                std::snprintf(z, sizeof z, " %s%+.1f | %.1f | %.0f | %.1f |", m[j]->speaks ? "" : (m[j]->isGrowing ? "~" : "x"), c, m[j]->lufs,
                              1e3 * m[j]->speakS, 100.0 * m[j]->ampPerLength);
                o << z;
                if (m[j]->speaks)
                {
                    ++ok[j];
                    lo[j] = std::min(lo[j], m[j]->lufs);
                    hi[j] = std::max(hi[j], m[j]->lufs);
                    cent[j] = std::max(cent[j], std::abs(c));
                }
                else
                    all = false;
            }
            o << "\n";
            if (all)
            {
                dynLo = std::min(dynLo, m[2]->lufs - m[0]->lufs);
                dynHi = std::max(dynHi, m[2]->lufs - m[0]->lufs);
                onsetLo = std::min(onsetLo, m[1]->speakS);
                onsetHi = std::max(onsetHi, m[1]->speakS);
                const double slope = 1200.0 * std::log2(m[2]->hz / m[0]->hz) / (1e-3 * (pressure[2] - pressure[0]));
                slopeLo = std::min(slopeLo, slope);
                slopeHi = std::max(slopeHi, slope);
            }
        }
        char zz[640];
        std::snprintf(zz, sizeof zz,
                      "\n**ZIEL %s:** spricht min/mitte/max %d/%d/%d von %zu | Lautheit ueber den Umfang %.1f / %.1f / %.1f LU | groesste "
                      "Abweichung %.1f / %.1f / %.1f ct | Dynamik %.1f … %.1f LU | Einschwingen Mitte %.0f … %.0f ms | Tonhoehe ueber Druck "
                      "%.1f … %.1f ct/kPa\n",
                      s.name.c_str(), ok[0], ok[1], ok[2], w.notes.size(), hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2], cent[0], cent[1], cent[2],
                      dynLo, dynHi, 1e3 * onsetLo, 1e3 * onsetHi, slopeLo, slopeHi);
        o << zz;
        MESSAGE(zz);
        // the loudness of the whole tone over the key range (finding S188), every key
        const int count = s.noteMax - s.noteMin + 1;
        std::vector<double> l(static_cast<std::size_t>(3 * count));
        parallelPer(l.size(), [&](std::size_t k) { l[k] = toneLufs(s, s.noteMin + static_cast<int>(k / 3), 0.5 * static_cast<double>(k % 3)); });
        double tlo[3] = {1e9, 1e9, 1e9}, thi[3] = {-1e9, -1e9, -1e9};
        int silent = 0;
        for (std::size_t k = 0; k < l.size(); ++k)
        {
            if (l[k] <= lumi::audio::kLufsSilence + 1.0)
            {
                ++silent;
                continue;
            }
            tlo[k % 3] = std::min(tlo[k % 3], l[k]);
            thi[k % 3] = std::max(thi[k % 3], l[k]);
        }
        std::snprintf(zz, sizeof zz, "**Ton %s** (alle Choere, Gehaeuse, Bezug): Lautheit ueber den Umfang bei Expression 0 / 0,5 / 1: %.1f / %.1f / %.1f LU, "
                      "%d still\n",
                      s.name.c_str(), thi[0] - tlo[0], thi[1] - tlo[1], thi[2] - tlo[2], silent);
        o << zz;
        MESSAGE(zz);
    }
    // the bend over the valve (S190 §7): at the medium pressure, tuned with the valve open; cents against open, dB
    // against open
    const std::vector<double> factor = {1.0, 0.7, 0.5, 0.35, 0.25, 0.18, 0.12};
    for (const char* name : {"accordion", "melodica"})
    {
        const ReedPerformance s = performanceTuned(name);
        o << "\n## Bend " << s.name << " — Ventilflaeche mal Faktor am mittleren Druck; je Feld Cent / dB gegen offen (x = spricht nicht)\n\n| Note |";
        for (const double f : factor) o << " " << f << " |";
        o << "\n|---|";
        for (std::size_t i = 0; i < factor.size(); ++i) o << "---|";
        o << "\n";
        const int from = std::max(s.noteMin, s.bassFrom > 0 ? s.bassFrom : s.noteMin);
        std::vector<int> notes;
        for (int n = from; n <= s.noteMax; ++n) notes.push_back(n);
        std::vector<lumi::measure::ReedKey> m(notes.size() * factor.size());
        parallelPer(m.size(), [&](std::size_t k) {
            const int n = notes[k / factor.size()];
            m[k] = lumi::measure::measureReedKey(s, valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic), n, windCenter(s), factor[k % factor.size()]);
        });
        int notMonotonic = 0;
        for (std::size_t i = 0; i < notes.size(); ++i)
        {
            const lumi::measure::ReedKey& open = m[i * factor.size()];
            o << "| " << notes[i] << " |";
            double previous = 1e9;
            for (std::size_t j = 0; j < factor.size(); ++j)
            {
                const lumi::measure::ReedKey& x = m[i * factor.size() + j];
                const double c = x.hz > 0.0 && open.hz > 0.0 ? 1200.0 * std::log2(x.hz / open.hz) : 0.0;
                char z[64];
                std::snprintf(z, sizeof z, " %s%+.0f / %+.1f |", x.speaks ? "" : "x", c, x.lufs - open.lufs);
                o << z;
                if (x.speaks)
                {
                    if (c > previous + 0.5) ++notMonotonic;
                    previous = c;
                }
            }
            o << "\n";
        }
        o << "\nnicht monoton (ein kleineres Ventil hoeher als das groessere, ueber 0,5 Cent): " << notMonotonic << "\n";
        MESSAGE(s.name << ": bend not monotonic at " << notMonotonic << " positions");

        // How exactly does a tabulation of the curve opening → cents hit the bend? Truth: grid 2^(−1/8) up to the limit,
        // the limit (last opening that speaks) bracketed to 1 %. Tabulated: (1; 0), the grid points
        // above the limit and the limit itself; in between linear in ln(opening).
        struct Store
        {
            const char* name;
            std::vector<double> grid;
        };
        std::vector<Store> stores = {{"0,7 / 0,5 / 0,35 und Grenze", {0.7, 0.5, 0.35}}, {"2^(-1/4) und Grenze", {}}, {"nur Grenze", {}}};
        for (int k = 1; k <= 12; ++k) stores[1].grid.push_back(std::exp2(-k / 4.0));
        std::vector<double> largest(stores.size(), 0.0), limitCent(notes.size(), 0.0), limitOpening(notes.size(), 1.0);
        std::vector<std::vector<double>> errorText(notes.size(), std::vector<double>(stores.size(), 0.0));
        parallelPer(notes.size(), [&](std::size_t i) {
            const int n = notes[i];
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic);
            const auto measureTone = [&](double f) { return lumi::measure::measureReedKey(s, f0, n, windCenter(s), f); };
            const double openHz = measureTone(1.0).hz;
            std::vector<std::pair<double, double>> trueValues = {{1.0, 0.0}};
            double last = 1.0, first = 0.0;
            for (int k = 1; k <= 32; ++k)
            {
                const double f = std::exp2(-k / 8.0);
                const lumi::measure::ReedKey x = measureTone(f);
                if (!x.speaks)
                {
                    first = f;
                    break;
                }
                trueValues.emplace_back(f, 1200.0 * std::log2(x.hz / openHz));
                last = f;
            }
            double goodF = last, goodC = trueValues.back().second;
            for (int r = 0; r < 12 && first > 0.0 && goodF / first > 1.01; ++r)
            {
                const double center = std::sqrt(goodF * first);
                const lumi::measure::ReedKey x = measureTone(center);
                if (x.speaks)
                {
                    goodF = center;
                    goodC = 1200.0 * std::log2(x.hz / openHz);
                }
                else
                    first = center;
            }
            limitOpening[i] = goodF;
            limitCent[i] = goodC;
            for (std::size_t a = 0; a < stores.size(); ++a)
            {
                std::vector<std::pair<double, double>> p = {{1.0, 0.0}};
                for (const double f : stores[a].grid)
                    if (f > goodF)
                    {
                        const auto it = std::find_if(trueValues.begin(), trueValues.end(), [&](const auto& w) { return std::abs(w.first / f - 1.0) < 1e-9; });
                        p.emplace_back(f, it != trueValues.end() ? it->second : 1200.0 * std::log2(measureTone(f).hz / openHz));
                    }
                p.emplace_back(goodF, goodC);
                for (const auto& [f, c] : trueValues)
                {
                    std::size_t j = 1;
                    while (j + 1 < p.size() && p[j].first > f) ++j;
                    const double u = (std::log(f) - std::log(p[j - 1].first)) / (std::log(p[j].first) - std::log(p[j - 1].first));
                    errorText[i][a] = std::max(errorText[i][a], std::abs(p[j - 1].second + u * (p[j].second - p[j - 1].second) - c));
                }
            }
        });
        o << "\n### Ablage der Kurve Oeffnung → Cent: groesster Fehler gegen das Raster 2^(-1/8) (Cent)\n\n| Note | Grenze Oeffnung | Grenze Cent |";
        for (const Store& a : stores) o << " " << a.name << " |";
        o << "\n|---|---|---|---|---|---|\n";
        for (std::size_t i = 0; i < notes.size(); ++i)
        {
            char z[200];
            std::snprintf(z, sizeof z, "| %d | %.3f | %+.1f | %.2f | %.2f | %.2f |\n", notes[i], limitOpening[i], limitCent[i], errorText[i][0], errorText[i][1],
                          errorText[i][2]);
            o << z;
            for (std::size_t a = 0; a < stores.size(); ++a) largest[a] = std::max(largest[a], errorText[i][a]);
        }
        o << "\ngroesster Fehler:";
        for (std::size_t a = 0; a < stores.size(); ++a) o << " " << stores[a].name << " " << largest[a] << " ct;";
        o << "\n";
        MESSAGE(s.name << ": error of the offset " << largest[0] << " / " << largest[1] << " / " << largest[2] << " Cent");
    }
    // 34j-7: the level over the strength (level → strength, SK4 a, TM1 a) and the release tail after the wind (tail)
    o << "\n## 34j-7 Pegel ueber der Staerke — ganzer Ton, Lautheit gegen Staerke 1 (LU), jede vierte Taste\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        std::vector<int> notes;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) notes.push_back(n);
        constexpr int kSteps = 11;
        std::vector<double> l(notes.size() * kSteps);
        parallelPer(l.size(), [&](std::size_t k) { l[k] = toneLufs(s, notes[k / kSteps], static_cast<double>(k % kSteps) / 10.0); });
        std::vector<double> mean(kSteps, 0.0), lo(kSteps, 1e9), hi(kSteps, -1e9);
        for (std::size_t i = 0; i < notes.size(); ++i)
            for (int j = 0; j < kSteps; ++j)
            {
                const double d = l[i * kSteps + j] - l[i * kSteps + kSteps - 1];
                mean[j] += d / static_cast<double>(notes.size());
                lo[j] = std::min(lo[j], d);
                hi[j] = std::max(hi[j], d);
            }
        const double dyn = -mean[0];
        double deviation = 0.0;
        for (int j = 0; j < kSteps; ++j) deviation = std::max(deviation, std::abs(mean[j] + dyn * (1.0 - j / 10.0)));
        o << "\n### " << s.name << "\n\n| Staerke | Mittel | von | bis |\n|---|---|---|---|\n";
        for (int j = 0; j < kSteps; ++j)
        {
            char z[120];
            std::snprintf(z, sizeof z, "| %.1f | %+.1f | %+.1f | %+.1f |\n", j / 10.0, mean[j], lo[j], hi[j]);
            o << z;
        }
        // the velocity level at which the measured curve hits the level, against the straight line s = 1 + level/dynamics
        o << "\nDynamik (Staerke 0 → 1) " << dyn << " LU; groesste Abweichung der Kurve von der Geraden " << deviation << " LU\n\n| Stufe | Staerke aus der Kurve | aus der Geraden |\n|---|---|---|\n";
        for (const double velocityLevel : {-3.0, -6.0, -12.0, -20.0, -30.0})
        {
            double sk = 0.0;
            for (int j = kSteps - 1; j > 0; --j)
                if (mean[j - 1] <= velocityLevel && velocityLevel <= mean[j])
                {
                    sk = (j - 1 + (velocityLevel - mean[j - 1]) / (mean[j] - mean[j - 1])) / 10.0;
                    break;
                }
            char z[120];
            std::snprintf(z, sizeof z, "| %.0f | %.3f | %.3f |\n", velocityLevel, sk, std::max(0.0, 1.0 + velocityLevel / dyn));
            o << z;
        }
        MESSAGE(s.name << ": dynamics " << dyn << " LU, deviation from the straight line " << deviation << " LU");
    }
    // Three mappings level → strength against the target "a note at −x dB sounds x LU softer, at most down to the
    // dynamics of the key", verified on the tone: a per key on its curve (since S192 the tuned curves `strengthAt`,
    // ZV10 a; S191 read from the grid 0.05), b on the mean curve of the instrument, c the straight line
    // s = 1 + level/dynamics
    o << "\n## 34j-7 Stufe → Staerke: Fehler gegen das Ziel (LU), am Ton nachgemessen, jede zweite Taste\n\n"
         "| Instrument | a gestimmt je Taste (ZV10 a) | b mittlere Kurve | c Gerade |\n|---|---|---|---|\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        std::vector<int> notes;
        for (int n = s.noteMin; n <= s.noteMax; n += 2) notes.push_back(n);
        constexpr int kGrid = 21;  // strength 0, 0.05 … 1
        std::vector<double> curve(notes.size() * kGrid);
        parallelPer(curve.size(), [&](std::size_t k) { curve[k] = toneLufs(s, notes[k / kGrid], static_cast<double>(k % kGrid) / 20.0); });
        // relative to strength 1; the strength for a level: from the top the first position at which the curve reaches it
        const auto strengthFor = [](const std::vector<double>& l, double target) {
            if (target >= 0.0) return 1.0;
            for (int j = kGrid - 1; j > 0; --j)
                if (l[static_cast<std::size_t>(j - 1)] <= target && target <= l[static_cast<std::size_t>(j)])
                {
                    const double u = (target - l[static_cast<std::size_t>(j - 1)]) / (l[static_cast<std::size_t>(j)] - l[static_cast<std::size_t>(j - 1)]);
                    return (j - 1 + u) / 20.0;
                }
            return 0.0;
        };
        std::vector<std::vector<double>> rel(notes.size(), std::vector<double>(kGrid));
        std::vector<double> mean(kGrid, 0.0);
        for (std::size_t i = 0; i < notes.size(); ++i)
            for (int j = 0; j < kGrid; ++j)
            {
                rel[i][static_cast<std::size_t>(j)] = curve[i * kGrid + j] - curve[i * kGrid + kGrid - 1];
                mean[static_cast<std::size_t>(j)] += rel[i][static_cast<std::size_t>(j)] / static_cast<double>(notes.size());
            }
        const double dyn = -mean[0];
        const std::vector<double> steps = {-1.0, -3.0, -5.0, -7.0, -11.0, -15.0, -19.0};
        std::vector<double> expected(notes.size() * steps.size()), sk[3];
        for (auto& x : sk) x.resize(expected.size());
        for (std::size_t i = 0; i < notes.size(); ++i)
            for (std::size_t j = 0; j < steps.size(); ++j)
            {
                const double st = steps[j];
                const std::size_t k = i * steps.size() + j;
                expected[k] = std::max(st, rel[i].front());
                // a: the tuned curves per key (levels −2 … −20 dB, linear in between)
                sk[0][k] = strengthAt(s, notes[i], st);
                sk[1][k] = strengthFor(mean, st);
                sk[2][k] = std::max(0.0, 1.0 + st / dyn);
            }
        std::vector<double> actual(3 * expected.size());
        parallelPer(actual.size(), [&](std::size_t k) {
            const std::size_t a = k / expected.size(), m = k % expected.size();
            const std::size_t i = m / steps.size();
            actual[k] = toneLufs(s, notes[i], sk[a][m]) - curve[i * kGrid + kGrid - 1];
        });
        double errorText[3] = {0, 0, 0};
        for (std::size_t k = 0; k < actual.size(); ++k) errorText[k / expected.size()] = std::max(errorText[k / expected.size()], std::abs(actual[k] - expected[k % expected.size()]));
        char z[200];
        std::snprintf(z, sizeof z, "| %s | %.2f | %.2f | %.2f |\n", s.name.c_str(), errorText[0], errorText[1], errorText[2]);
        o << z;
        MESSAGE(s.name << ": velocity level → strength, largest error a " << errorText[0] << " / b " << errorText[1] << " / c " << errorText[2] << " LU");
    }
    // the brightness over the strength: centroid of the first twenty partials at strength 0 and 1 (whole tone) — since
    // ZV14 a (S192) at the measured pitch (`timbre`), S191 at the target frequency (measurement error, ZV12 a)
    o << "\n## 34j-7 Helligkeit ueber der Staerke — Schwerpunkt der Teiltoene 1–20 an der gemessenen Tonhoehe, Staerke 1 gegen 0\n\n"
         "| Instrument | Verhaeltnis min … max | Tasten heller |\n|---|---|---|\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        std::vector<int> notes;
        for (int n = s.noteMin; n <= s.noteMax; n += 4) notes.push_back(n);
        std::vector<double> sp(2 * notes.size());
        parallelPer(sp.size(), [&](std::size_t k) { sp[k] = timbre(s, notes[k / 2], k % 2 == 0 ? 0.0 : 1.0, true).centroidActual; });
        double lo = 1e9, hi = 0.0;
        int brighter = 0;
        for (std::size_t i = 0; i < notes.size(); ++i)
        {
            const double r = sp[2 * i + 1] / sp[2 * i];
            lo = std::min(lo, r);
            hi = std::max(hi, r);
            brighter += r > 1.0 ? 1 : 0;
        }
        char z[200];
        std::snprintf(z, sizeof z, "| %s | %.2f … %.2f | %d von %zu |\n", s.name.c_str(), lo, hi, brighter, notes.size());
        o << z;
        MESSAGE(s.name << ": centroid ff/pp " << lo << " … " << hi << ", brighter at " << brighter << " of " << notes.size());
    }
    o << "\n## 34j-7 Ausklang nach dem Wind — bis −60 dB des gehaltenen Tons (Expression 0,5, ganzer Ton), gegen 6,9 / (ζ·ω₀)\n\n"
         "| Instrument | gemessen min … max (ms) | Formel min … max (ms) | ueber 1 s |\n|---|---|---|---|\n";
    for (const Preset& v : templates())
    {
        const ReedPerformance s = performanceTuned(v.name);
        const int count = s.noteMax - s.noteMin + 1;
        std::vector<double> measured(static_cast<std::size_t>(count)), formula(static_cast<std::size_t>(count));
        std::vector<double> atPp(static_cast<std::size_t>(count)), atFf(static_cast<std::size_t>(count));
        const auto releaseTail = [&](int n, double e) {
            std::vector<float> t;
            computeReedTone(s, tone(n, e, 0.5), t, 48000 * 21 / 2);
            const std::size_t block = 240;
            double ref = 0.0;
            for (std::size_t k = 19200; k < 24000; ++k) ref += double(t[k]) * double(t[k]);
            ref /= 4800.0;
            std::size_t last = 24000;
            for (std::size_t k = 24000; k + block <= t.size(); k += block)
            {
                double x = 0.0;
                for (std::size_t j = 0; j < block; ++j) x += double(t[k + j]) * double(t[k + j]);
                if (x / block > ref * 1e-6) last = k + block;
            }
            return 1e3 * static_cast<double>(last - 24000) / 48000.0;
        };
        parallelPer(measured.size(), [&](std::size_t i) {
            const int n = s.noteMin + static_cast<int>(i);
            atPp[i] = releaseTail(n, 0.0);
            atFf[i] = releaseTail(n, 1.0);
            std::vector<float> t;
            computeReedTone(s, tone(n, 0.5, 0.5), t, 48000 * 21 / 2);
            const std::size_t block = 240;
            double ref = 0.0;
            for (std::size_t k = 19200; k < 24000; ++k) ref += double(t[k]) * double(t[k]);
            ref /= 4800.0;
            std::size_t last = 24000;
            for (std::size_t k = 24000; k + block <= t.size(); k += block)
            {
                double e = 0.0;
                for (std::size_t j = 0; j < block; ++j) e += double(t[k + j]) * double(t[k + j]);
                if (e / block > ref * 1e-6) last = k + block;
            }
            measured[i] = 1e3 * static_cast<double>(last - 24000) / 48000.0;
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, n, Scale::Logarithmic);
            formula[i] = 1e3 * 6.9078 / (reedAt(s, n).zeta * 2.0 * kPi * f0);
        });
        int above = 0;
        for (const double g : measured) above += g > 1000.0 ? 1 : 0;
        char z[200];
        std::snprintf(z, sizeof z, "| %s | %.0f … %.0f | %.0f … %.0f | %d von %d |\n", s.name.c_str(), *std::min_element(measured.begin(), measured.end()),
                      *std::max_element(measured.begin(), measured.end()), *std::min_element(formula.begin(), formula.end()),
                      *std::max_element(formula.begin(), formula.end()), above, count);
        o << z;
        MESSAGE(z);
        double fromPp = 1e9, toPp = 0.0, fromFf = 1e9, toFf = 0.0, shareLo = 1e9, shareHi = 0.0;
        for (std::size_t i = 0; i < measured.size(); ++i)
        {
            fromPp = std::min(fromPp, atPp[i] / measured[i]);
            toPp = std::max(toPp, atPp[i] / measured[i]);
            fromFf = std::min(fromFf, atFf[i] / measured[i]);
            toFf = std::max(toFf, atFf[i] / measured[i]);
            shareLo = std::min(shareLo, measured[i] / formula[i]);
            shareHi = std::max(shareHi, measured[i] / formula[i]);
        }
        char zz0[240];
        std::snprintf(zz0, sizeof zz0, "%s: Ausklang bei Expression 0 / 1 gegen 0,5: %.2f … %.2f / %.2f … %.2f; gemessen gegen die Formel %.2f … %.2f",
                      s.name.c_str(), fromPp, toPp, fromFf, toFf, shareLo, shareHi);
        o << "\n" << zz0 << "\n";
        MESSAGE(zz0);
        // ZV11 a (S192): the tuned release tail (at Expression 0, held for 1 s) against the measured one in the middle
        double gLo = 1e9, gHi = 0.0, rLo = 1e9, rHi = 0.0;
        for (std::size_t i = 0; i < measured.size(); ++i)
        {
            const double g = 1e3 * tailAt(s, s.noteMin + static_cast<int>(i));
            gLo = std::min(gLo, g);
            gHi = std::max(gHi, g);
            rLo = std::min(rLo, g / measured[i]);
            rHi = std::max(rHi, g / measured[i]);
        }
        char zz1[240];
        std::snprintf(zz1, sizeof zz1, "%s: releaseTime %.0f … %.0f ms, gegen die Mitte %.2f … %.2f", s.name.c_str(), gLo, gHi, rLo, rHi);
        o << "\n" << zz1 << "\n";
        MESSAGE(zz1);
        o << "\n<details><summary>je Taste (" << s.name << ")</summary>\n\n| Note | gemessen ms | Expression 0 | Expression 1 | Formel ms |\n|---|---|---|---|---|\n";
        for (int i = 0; i < count; i += 3)
        {
            const auto k = static_cast<std::size_t>(i);
            char zz[120];
            std::snprintf(zz, sizeof zz, "| %d | %.0f | %.0f | %.0f | %.0f |\n", s.noteMin + i, measured[k], atPp[k], atFf[k], formula[k]);
            o << zz;
        }
        o << "\n</details>\n";
    }
    // ZV13 a (S192): the release tail depends on the hold duration too — per hold duration and strength in three
    // readings against the tuned `releaseTime` (since ZV13 a the envelope of the reading peak over these hold durations
    // and strengths), every second key; the reading peak is `measureTail`, the other two are computed by the
    // measurement case itself
    o << "\n## 34j-7 Ausklang ueber Haltedauer und Staerke gegen releaseTime (S192, ZV13 a), jede zweite Taste\n\n"
         "Je Lesart: Tasten laenger als releaseTime / groesstes Verhaeltnis / groesster Ueberschuss in ms. Eigener Bezug: −60 dB unter\n"
         "dem gehaltenen Ton dieser Note (letzte 0,1 s des Haltens). Fester Bezug: −60 dB unter dem eingeschwungenen Ton derselben\n"
         "Staerke (1 s gehalten). Spitze: −60 dB unter dem lautesten 5-ms-Block der Note selbst (auch nach dem Wind).\n\n"
         "| Instrument | gehalten s | Staerke | eigener Bezug | fester Bezug | Spitze |\n|---|---|---|---|---|---|\n";
    for (const Preset& v : templates())
    {
        ReedPerformance s = performanceTuned(v.name);
        s.outputReference = 1.0;  // like the tuner
        std::vector<int> notes;
        for (int n = s.noteMin; n <= s.noteMax; n += 2) notes.push_back(n);
        const double hold[] = {0.1, 0.25, 0.5, 1.0, 2.0, 4.0};
        const double strength[] = {0.0, 0.5, 1.0};
        constexpr std::size_t kH = std::size(hold), kS = std::size(strength);
        // two readings per tone: −60 dB below its own held tone (measureTail) and below the settled
        // tone of the same strength (held for 1 s, fixed reference) — the same 5 ms blocks
        std::vector<double> r(notes.size() * kH * kS), fixed(notes.size() * kH * kS), peak(notes.size() * kH * kS);
        std::vector<double> referencePer(notes.size() * kS);
        const auto energyAtEnd = [](const std::vector<float>& t, std::size_t end) {
            const std::size_t from = end - std::min<std::size_t>(4800, end);
            double x = 0.0;
            for (std::size_t i = from; i < end; ++i) x += double(t[i]) * double(t[i]);
            return x / static_cast<double>(end - from);
        };
        parallelPer(referencePer.size(), [&](std::size_t k) {
            std::vector<float> t;
            computeReedTone(s, tone(notes[k / kS], strength[k % kS], 1.0), t, 57600);
            referencePer[k] = energyAtEnd(t, 48000);
        });
        parallelPer(r.size(), [&](std::size_t k) {
            const std::size_t i = k / (kH * kS), h = (k / kS) % kH, e = k % kS;
            peak[k] = lumi::measure::measureTail(s, notes[i], hold[h], strength[e]);  // ZV13 a
            std::vector<float> t;
            const auto end = static_cast<std::size_t>(std::llround(hold[h] * 48000.0));
            computeReedTone(s, tone(notes[i], strength[e], hold[h]), t, static_cast<std::int64_t>(end + 48000 * 16));
            std::vector<double> blocks;
            for (std::size_t b = 0; b + 240 <= t.size(); b += 240)
            {
                double x = 0.0;
                for (std::size_t j = 0; j < 240; ++j) x += double(t[b + j]) * double(t[b + j]);
                blocks.push_back(x / 240.0);
            }
            const double own = energyAtEnd(t, end);
            std::size_t last = end, lastOwn = end;
            for (std::size_t b = end / 240; b < blocks.size(); ++b)
            {
                if (blocks[b] > referencePer[i * kS + e] * 1e-6) last = (b + 1) * 240;
                if (blocks[b] > own * 1e-6) lastOwn = (b + 1) * 240;
            }
            fixed[k] = static_cast<double>(last - end) / 48000.0;
            r[k] = static_cast<double>(lastOwn - end) / 48000.0;
        });
        double maxPer[3] = {0.0, 0.0, 0.0};
        for (std::size_t h = 0; h < kH; ++h)
            for (std::size_t e = 0; e < kS; ++e)
            {
                int longer[3] = {0, 0, 0};
                double ratio[3] = {0.0, 0.0, 0.0}, above[3] = {0.0, 0.0, 0.0};
                for (std::size_t i = 0; i < notes.size(); ++i)
                {
                    const std::size_t k = (i * kH + h) * kS + e;
                    const double g = tailAt(s, notes[i]);
                    const double x[3] = {r[k], fixed[k], peak[k]};
                    for (int a = 0; a < 3; ++a)
                    {
                        longer[a] += x[a] > g + 1e-9 ? 1 : 0;
                        ratio[a] = std::max(ratio[a], x[a] / g);
                        above[a] = std::max(above[a], 1e3 * (x[a] - g));
                    }
                }
                for (int a = 0; a < 3; ++a) maxPer[a] = std::max(maxPer[a], ratio[a]);
                char z[320];
                std::snprintf(z, sizeof z, "| %s | %.2f | %.1f | %d / %.2f / %+.0f | %d / %.2f / %+.0f | %d / %.2f / %+.0f |\n", s.name.c_str(), hold[h],
                              strength[e], longer[0], ratio[0], above[0], longer[1], ratio[1], above[1], longer[2], ratio[2], above[2]);
                o << z;
            }
        // per key the longest release tail over all hold durations and strengths (reading peak) against releaseTime
        double extraCalculation = 0.0, tunedSum = 0.0, formulaSum = 0.0;
        int formulaTooShort = 0;
        for (std::size_t i = 0; i < notes.size(); ++i)
        {
            double m = 0.0;
            for (std::size_t k = i * kH * kS; k < (i + 1) * kH * kS; ++k) m = std::max(m, peak[k]);
            extraCalculation += m;
            tunedSum += tailAt(s, notes[i]);
            const double f0 = valueAtNote(s.naturalFrequencyPerNote, notes[i], Scale::Logarithmic);
            const double formula = 6.9078 / (reedAt(s, notes[i]).zeta * 2.0 * kPi * f0);
            formulaSum += formula;
            formulaTooShort += formula < m ? 1 : 0;
        }
        char zs[320];
        std::snprintf(zs, sizeof zs,
                      "\n%s: Huelle der Lesart Spitze ueber alle Haltedauern und Staerken im Mittel %.2f mal releaseTime (Summe %.1f gegen %.1f s); "
                      "die Formel 6,9/(zeta w0) Summe %.1f s, an %d von %zu Tasten kuerzer als die Huelle\n\n",
                      s.name.c_str(), extraCalculation / tunedSum, extraCalculation, tunedSum, formulaSum, formulaTooShort, notes.size());
        o << zs;
        MESSAGE(s.name << ": release tail over hold duration and strength up to " << maxPer[0] << " / " << maxPer[1] << " / " << maxPer[2]
                       << " times releaseTime (own reference / fixed reference / peak); " << std::string(zs));
    }
    std::ofstream f(target, std::ios::binary);
    f << o.str();
    CHECK(f.good());
    MESSAGE("written: " << std::string(target));
}
