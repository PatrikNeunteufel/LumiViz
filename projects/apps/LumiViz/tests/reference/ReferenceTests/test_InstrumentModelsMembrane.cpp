/**
 ****************************************************************************************
 * @file   test_InstrumentModelsMembrane.cpp
 * @brief  InstrumentModels, stage 34h: class 5 (membrane) — the shared building block membrane and the core `membrane`
 *         (docs/audio/Instrumente_IC_Konzept.md 34h, TM1 a, TM2 a, TM4 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without an engine.
 *
 * - Membrane (34h-1): the case "without air the Bessel ratios" from IC `rechnung/klassen/05_membran/test_trommel.cpp`
 *   (`bb7e6d6`) with the IC limits, plus the zeros of J_m and the shape at the position.
 * - Core `membrane` (34h-3): table, factory, values there and back; the reference by the table equal to IC bit for bit; the
 *   fingerprints from `werte/trommel_ic.txt` (IC sources, `docs/modellierung/anbindung-ic/abdruck_trommel.cpp`) through
 *   the core at level 0 and through the direct call with `strength` 0.5; the IC cases from `test_trommel.cpp` with the
 *   IC limits; the adapter (level, lanes, tail).
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/common/Membrane.hpp"
#include "InstrumentModels/drum/DrumCore.hpp"

#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <numbers>
#include <span>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::drum;

namespace
{

constexpr double kPi = std::numbers::pi;

double modeHz(const std::vector<FellMode>& m, int mm, int n, int which = 0)
{
    int k = 0;
    for (const FellMode& x : m)
        if (x.m == mm && x.n == n && k++ == which) return x.hz;
    return 0.0;
}

const FellMode* mode(const std::vector<FellMode>& m, int mm, int n)
{
    for (const FellMode& x : m)
        if (x.m == mm && x.n == n) return &x;
    return nullptr;
}

double rms(std::span<const float> t)
{
    double s = 0.0;
    for (const float x : t) s += static_cast<double>(x) * x;
    return t.empty() ? 0.0 : std::sqrt(s / static_cast<double>(t.size()));
}

double dB(double x) { return 20.0 * std::log10(std::max(x, 1e-30)); }

double peak(std::span<const float> t)
{
    double s = 0.0;
    for (const float x : t) s = std::max(s, std::abs(static_cast<double>(x)));
    return s;
}

double band(const std::vector<float>& t, std::size_t from, std::size_t n, double f)
{
    std::complex<double> s(0.0, 0.0);
    for (std::size_t i = 0; i < n && from + i < t.size(); ++i)
        s += (0.5 - 0.5 * std::cos(2.0 * kPi * i / n)) * double(t[from + i]) * std::exp(std::complex<double>(0.0, -2.0 * kPi * f * (from + i) / 48000.0));
    return std::abs(s);
}

std::string hexOf(double x)
{
    std::uint64_t b = 0;
    std::memcpy(&b, &x, sizeof b);
    char t[32];
    std::snprintf(t, sizeof t, "%016llx", static_cast<unsigned long long>(b));
    return t;
}

/// The references from IC (`werte/trommel_ic.txt`): fingerprints of the tones and the references as bits.
struct IcReference
{
    std::map<std::string, std::string> fingerprint;
    std::map<std::string, std::string> reference;
};

const IcReference& icReference()
{
    static const IcReference b = [] {
        IcReference r;
        const std::filesystem::path filePath = testpaths::folder() / "werte" / "trommel_ic.txt";
        std::ifstream f(filePath);
        std::string row;
        while (std::getline(f, row))
        {
            std::istringstream z(row);
            std::string kind, name, value;
            z >> kind >> name >> value;
            if (kind == "abdruck") r.fingerprint[name] = value;
            if (kind == "bezug") r.reference[name] = value;
        }
        return r;
    }();
    return b;
}

/// The IC name of a preset (TM4 a: the file names are English, the IC names German).
std::string icName(const Preset& v) { return v.performance.name; }

const Preset& templateValue(std::string_view name)
{
    for (const Preset& v : templates())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return templates().front();
}

/// The values of a preset with its reference — like `InstrumentTuneTool --reference` (once per run).
const Values& normalizedValues(std::string_view name)
{
    static std::mutex lock;
    static std::map<std::string, Values, std::less<>> done;
    const std::lock_guard<std::mutex> g(lock);
    if (const auto it = done.find(name); it != done.end()) return it->second;
    Values w = valuesFrom(templateValue(name).performance);
    std::vector<std::string> errorText;
    const double reference = normalizeByTable(cores(), kCoreName, w, &errorText);
    REQUIRE_MESSAGE(errorText.empty(), name << ": " << (errorText.empty() ? std::string() : errorText.front()));
    w.set(std::string(kReference), reference);
    const std::vector<std::string> f = sanitizeValues(coreType().table, w);
    REQUIRE_MESSAGE(f.empty(), name << ": " << (f.empty() ? std::string() : f.front()));
    return done.emplace(std::string(name), std::move(w)).first->second;
}

/// The performance of a preset, normalized and prepared; `tempoPp` from the default (TM1 a: not in the table — the path
/// through `strength` of the IC cases needs it).
DrumPerformance preparedDrum(std::string_view name)
{
    DrumPerformance s = performanceFrom(normalizedValues(name));
    s.tempoPp = templateValue(name).performance.tempoPp;
    s.name = templateValue(name).performance.name;
    prepare(s);
    return s;
}

const DrumPerformance& timpani()
{
    static const DrumPerformance p = preparedDrum("timpani");
    return p;
}

/// A tone through the core (computing path note, start 0).
std::vector<float> coreTone(std::string_view name, int note, int velocityLevel, Frames hold, Frames frames, std::vector<Lane> lanes = {})
{
    std::vector<std::string> errorText;
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, normalizedValues(name), &errorText);
    REQUIRE_MESSAGE(k != nullptr, (errorText.empty() ? std::string() : errorText.front()));
    ToneJob a = singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), velocityLevel, hold, frames, 48000.0);
    a.lanes = std::move(lanes);
    std::vector<float> tone;
    k->compute(a, tone);
    return tone;
}

Lane laneAt(std::string_view name, double value) { return Lane{std::string(name), {LanePoint{0, value}}}; }

}  // namespace

TEST_CASE("InstrumentModels 34h-1 membrane: without air the Bessel ratios of the ideal membrane (IC test_trommel)")
{
    Fell f;
    f.radiation = false;
    f.innerAir = 0.0;
    const std::vector<FellMode> m = membraneModes({f}, Kettle{}, 700.0);
    const double f01 = modeHz(m, 0, 1);
    REQUIRE(f01 > 0.0);
    CHECK(f01 == doctest::Approx(2.404826 / (2.0 * kPi * f.radiusM) * std::sqrt(f.tensionNm / f.densityKgM2)).epsilon(1e-4));
    CHECK(modeHz(m, 1, 1) / f01 == doctest::Approx(1.5933).epsilon(1e-3));
    CHECK(modeHz(m, 2, 1) / f01 == doctest::Approx(2.1355).epsilon(1e-3));
    CHECK(modeHz(m, 0, 2) / f01 == doctest::Approx(2.2954).epsilon(1e-3));
}

TEST_CASE("InstrumentModels 34h-1 membrane: zeros of J_m and the shape of the mode")
{
    // Table values (Abramowitz & Stegun Tab. 9.5): j_01, j_02, j_11, j_21
    CHECK(besselNull(0, 1) == doctest::Approx(2.404825557695773).epsilon(1e-12));
    CHECK(besselNull(0, 2) == doctest::Approx(5.520078110286311).epsilon(1e-12));
    CHECK(besselNull(1, 1) == doctest::Approx(3.831705970207512).epsilon(1e-12));
    CHECK(besselNull(2, 1) == doctest::Approx(5.135622301840683).epsilon(1e-12));
    Fell f;
    f.radiation = false;
    const std::vector<FellMode> m = membraneModes({f}, Kettle{}, 700.0);
    for (const FellMode& x : m)
    {
        CAPTURE(x.m);
        CAPTURE(x.n);
        // silent at the rim; m > 0 silent in the center; the shape is normalized to the largest magnitude 1
        CHECK(std::abs(shapeAt(x, 1.0)) < 1e-9);
        if (x.m > 0) CHECK(std::abs(shapeAt(x, 0.0)) < 1e-12);
        double largest = 0.0;
        for (int r = 0; r <= 200; ++r) largest = std::max(largest, std::abs(shapeAt(x, r / 200.0)));
        CHECK(largest == doctest::Approx(1.0).epsilon(1e-9));
        CHECK(x.t60S > 0.0);
        CHECK(x.massKg > 0.0);
    }
}

TEST_CASE("InstrumentModels 34h-3 core membrane: table; factory; presets; values there and back")
{
    const CoreType& t = coreType();
    const std::vector<std::string> errorText = checkTable(t.table);
    CHECK_MESSAGE(errorText.empty(), (errorText.empty() ? std::string() : errorText.front()));
    REQUIRE(cores().type(kCoreName) != nullptr);
    CHECK(t.table.referenceValue == kReference);
    CHECK(t.table.referenceRounds == 2);
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.info.computePath == ComputePath::Note);
    CHECK_FALSE(t.info.bodyOnLayer);
    // no tuned values, no curves (one tone for the whole instrument)
    for (const ParameterSpec& a : t.table.values)
    {
        CAPTURE(a.name);
        CHECK_FALSE(a.tuned);
        CHECK(a.kind != ValueKind::Curve);
        CHECK_FALSE(a.sources.empty());
    }
    // TM4 a: the seven presets in the order of the IC defaults
    std::vector<std::string> names;
    for (const Preset& v : templates()) names.push_back(v.name);
    CHECK(names == std::vector<std::string>{"low_tom", "timpani", "bass_drum", "snare_drum", "tabla", "conga", "bongo"});
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        Values w = valuesFrom(v.performance);
        const Values previous = w;
        const std::vector<std::string> f = sanitizeValues(t.table, w);
        CHECK_MESSAGE(f.empty(), (f.empty() ? std::string() : f.front()));
        // the defaults lie within the limits: sanitizing changes nothing, and back into the performance and into values
        // again is the same
        CHECK(w == previous);
        CHECK(valuesFrom(performanceFrom(w)) == w);
        CHECK(isUnmeasured(t.table, w));
        const DrumPerformance s = performanceFrom(w);
        CHECK(s.membranes.size() == v.performance.membranes.size());
        CHECK(s.tunable == v.performance.tunable);
        CHECK(static_cast<bool>(s.membranes.front().padding) == static_cast<bool>(v.performance.membranes.front().padding));
    }
}

TEST_CASE("InstrumentModels 34h-3 core membrane: the reference after the table equal to IC normiere bit for bit")
{
    REQUIRE(icReference().reference.size() == 7);
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const double b = std::get<double>(*normalizedValues(v.name).find(kReference));
        CHECK(hexOf(b) == icReference().reference.at(icName(v)));
    }
}

TEST_CASE("InstrumentModels 34h-3 core membrane: fingerprints like IC — through the core at velocity level 0 and directly at mf")
{
    // ff at the middle of the key range through the core (TM1 a: level 0 = tempoFf)
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const int note = (v.performance.note + v.performance.noteMax) / 2;
        CHECK(fingerprint(coreTone(v.name, note, 0, 12000, 24000)) == icReference().fingerprint.at("trommel_" + icName(v) + "_ff"));
    }
    // the articulations of the snare through the lanes (TM2 a)
    const struct
    {
        const char* ic;
        double stroke;
    } beats[] = {{"mitte", 1.0}, {"rand", 2.0}, {"randschlag", 3.0}, {"reifen", 4.0}, {"gedaempft", 5.0}};
    for (const auto& x : beats)
    {
        CAPTURE(x.ic);
        CHECK(fingerprint(coreTone("snare_drum", 38, 0, 12000, 24000, {laneAt(kLaneStrike, x.stroke)})) ==
              icReference().fingerprint.at(std::string("trommel_Snare_") + x.ic + "_ff"));
    }
    CHECK(fingerprint(coreTone("snare_drum", 38, 0, 12000, 24000, {laneAt(kLaneWithoutSnares, 1.0)})) == icReference().fingerprint.at("trommel_Snare_ohneTeppich_ff"));
    // the roll over the length of the note (0.8 s)
    CHECK(fingerprint(coreTone("snare_drum", 38, 0, 38400, 48000, {laneAt(kLaneRoll, 1.0)})) == icReference().fingerprint.at("trommel_Snare_wirbel_ff"));
    // the two IC fingerprints (mf, strength 0.5) through the direct call
    std::vector<float> t;
    computeDrumTone(preparedDrum("low_tom"), DrumStrike{}, t, 24000);
    CHECK(fingerprint(t) == icReference().fingerprint.at("trommel_Tom_mf"));
    DrumStrike p;
    p.note = 52;
    computeDrumTone(timpani(), p, t, 24000);
    CHECK(fingerprint(t) == icReference().fingerprint.at("trommel_Pauke_m52_mf"));
}

TEST_CASE("InstrumentModels 34h-3 timpani against Packer 1993 Tab. 7.1 (IC test_trommel): (2;1) : (3;1) : (4;1) to (1;1) = 1.50 : 1.97 : 2.44")
{
    const std::vector<FellMode>& m = *timpani().modes;
    const double f11 = modeHz(m, 1, 1);
    REQUIRE(f11 > 0.0);
    CHECK(modeHz(m, 2, 1) / f11 == doctest::Approx(1.50).epsilon(0.04));
    CHECK(modeHz(m, 3, 1) / f11 == doctest::Approx(1.97).epsilon(0.04));
    CHECK(modeHz(m, 4, 1) / f11 == doctest::Approx(2.44).epsilon(0.04));
    CHECK(modeHz(m, 0, 1) / f11 == doctest::Approx(0.81).epsilon(0.08));
    const FellMode* a = mode(m, 0, 1);
    const FellMode* b = mode(m, 1, 1);
    const FellMode* c = mode(m, 2, 1);
    REQUIRE((a && b && c));
    CHECK(a->t60S < 0.3);
    CHECK(b->t60S > 0.3);
    CHECK(b->t60S < 1.5);
    CHECK(c->t60S > b->t60S);
}

TEST_CASE("InstrumentModels 34h-3 two membranes and padding (IC test_trommel): the (0;1) pair of the tom; the tabla harmonic")
{
    const DrumPerformance tom = preparedDrum("low_tom");
    const double a = modeHz(*tom.modes, 0, 1, 0), b = modeHz(*tom.modes, 0, 1, 1);
    REQUIRE(b > 0.0);
    CHECK(b / a > 1.3);
    const DrumPerformance t = preparedDrum("tabla");
    const std::vector<FellMode>& m = *t.modes;
    const double f11 = modeHz(m, 1, 1);
    CHECK(modeHz(m, 2, 1) / f11 == doctest::Approx(1.5).epsilon(0.03));
    CHECK(modeHz(m, 0, 2) / f11 == doctest::Approx(1.5).epsilon(0.03));
    CHECK(modeHz(m, 3, 1) / f11 == doctest::Approx(2.0).epsilon(0.03));
    CHECK(modeHz(m, 1, 2) / f11 == doctest::Approx(2.0).epsilon(0.03));
}

TEST_CASE("InstrumentModels 34h-3 drum (IC test_trommel): contact and force; louder with strength; gliding")
{
    const DrumPerformance tom = preparedDrum("low_tom");
    double previous = -1e9;
    for (const double e : {0.0, 0.5, 1.0})
    {
        DrumStrike a;
        a.strength = e;
        DrumMeasurement m;
        std::vector<float> t;
        computeDrumTone(tom, a, t, 48000, &m);
        CAPTURE(e);
        CHECK(m.contactS < 0.015);
        CHECK(m.forcePeakN > 3.0);
        CHECK(m.forcePeakN < 300.0);
        CHECK(dB(rms(t)) > previous);
        previous = dB(rms(t));
    }
    DrumStrike ff;
    ff.strength = 1.0;
    DrumMeasurement ms, mp;
    std::vector<float> t;
    computeDrumTone(preparedDrum("snare_drum"), ff, t, 48000, &ms);
    ff.note = 52;
    computeDrumTone(timpani(), ff, t, 48000, &mp);
    CHECK(ms.glideCent > 2.0);
    CHECK(ms.glideCent < 100.0);
    CHECK(mp.glideCent < ms.glideCent);
}

TEST_CASE("InstrumentModels 34h-3 timpani (IC test_trommel): the note selects the tension; glissando through the pedal and the lane pitch")
{
    for (const int note : {48, 52, 55})
    {
        DrumStrike a;
        a.note = note;
        std::vector<float> t;
        computeDrumTone(timpani(), a, t, 48000);
        const double f = 440.0 * std::exp2((note - 69) / 12.0);
        CAPTURE(note);
        CHECK(band(t, 2400, 16384, f) > 3.0 * band(t, 2400, 16384, f * std::exp2(1.0 / 12.0)));
    }
    DrumStrike g;
    g.note = 48;
    g.glissandoCent = 400.0;
    std::vector<float> a, b;
    computeDrumTone(timpani(), g, a, 48000);
    g.glissandoCent = 0.0;
    computeDrumTone(timpani(), g, b, 48000);
    CHECK(a != b);
    // 34h-3: the lane pitch with two points is the IC ramp (the same tones except for the rounding of the ramp), a lane
    // at 0 cents leaves the tone as it is
    const std::vector<float> without = coreTone("timpani", 48, -6, 12000, 48000);
    const std::vector<float> null = coreTone("timpani", 48, -6, 12000, 48000, {laneAt(lane::kPitch, 0.0)});
    CHECK(without == null);
    Lane ramp{std::string(lane::kPitch), {LanePoint{0, 0.0}, LanePoint{48000, 400.0}}};
    const std::vector<float> with = coreTone("timpani", 48, -6, 12000, 48000, {ramp});
    CHECK(with != without);
    // 400 cents higher at the end: the (1,1) lies a major third higher (E3 instead of C3) — stronger than at C3
    const double c3 = 440.0 * std::exp2((48 - 69) / 12.0), e3 = c3 * std::exp2(4.0 / 12.0);
    CHECK(band(with, 36000, 8192, e3) > band(with, 36000, 8192, c3));
}

TEST_CASE("InstrumentModels 34h-3 drum (IC test_trommel): articulations; roll; noise floor; all instruments sound")
{
    const DrumPerformance snare = preparedDrum("snare_drum");
    std::vector<float> normal;
    computeDrumTone(snare, DrumStrike{}, normal, 24000);
    for (const Strike s : {Strike::Center, Strike::Rim, Strike::Rimshot, Strike::Hoop, Strike::Damped})
    {
        DrumStrike a;
        a.strike = s;
        std::vector<float> t;
        computeDrumTone(snare, a, t, 24000);
        CHECK(t != normal);
        CHECK(rms(t) > 0.0);
    }
    DrumStrike w;
    w.rollS = 0.8;
    std::vector<float> roll;
    computeDrumTone(snare, w, roll, 48000);
    double late = 0.0;
    for (std::size_t i = 28800; i < 33600; ++i) late += double(roll[i]) * roll[i];
    CHECK(late > 0.0);
    DrumStrike o;
    o.withoutSnares = true;
    std::vector<float> without;
    computeDrumTone(snare, o, without, 24000);
    double em = 0.0, eo = 0.0;
    for (double f = 3000.0; f <= 8000.0; f += 100.0)
    {
        em += std::pow(band(normal, 0, 8192, f), 2);
        eo += std::pow(band(without, 0, 8192, f), 2);
    }
    CHECK(em > eo);
    for (const char* name : {"bass_drum", "conga", "bongo"})
    {
        CAPTURE(name);
        std::vector<float> t;
        computeDrumTone(preparedDrum(name), DrumStrike{}, t, 24000);
        CHECK(rms(t) > 0.0);
    }
}

TEST_CASE("InstrumentModels 34h-3 drum: determinism on threads")
{
    const DrumPerformance tom = preparedDrum("low_tom");
    std::vector<float> a;
    computeDrumTone(tom, DrumStrike{}, a, 24000);
    std::vector<std::vector<float>> q(2);
    parallelPer(2, [&](std::size_t i) { computeDrumTone(tom, DrumStrike{}, q[i], 24000); }, 2);
    CHECK(a == q[0]);
    CHECK(a == q[1]);
}

TEST_CASE("InstrumentModels 34h-3 core membrane: the adapter — velocity level in dB (TM1 a); lanes; tail")
{
    // TM1 a: the velocity follows the level in dB; the tone gets softer by about as much (S179 measured: tom −20.3 dB)
    const std::vector<float> ff = coreTone("low_tom", 45, 0, 12000, 48000);
    const std::vector<float> soft = coreTone("low_tom", 45, -20, 12000, 48000);
    const double distance = dB(rms(soft) / rms(ff));
    MESSAGE("Tom velocity level -20 against 0: " << distance << " dB");
    CHECK(distance < -17.0);
    CHECK(distance > -24.0);
    CHECK(peak(ff) == doctest::Approx(kNormPeak).epsilon(0.05));
    // the lane stroke rounds and clamps
    CHECK(strikeFrom(-1.0) == Strike::Normal);
    CHECK(strikeFrom(3.4) == Strike::Rimshot);
    CHECK(strikeFrom(9.0) == Strike::Damped);
    // without a roll the length of the note does not matter (no damper): the same tone for a short and a long note
    CHECK(coreTone("low_tom", 45, -6, 1200, 24000) == coreTone("low_tom", 45, -6, 24000, 24000));
    // the fixed drum plays the same tone on every note (the role in the kit, note 36)
    CHECK(coreTone("low_tom", 36, -6, 1200, 24000) == coreTone("low_tom", 45, -6, 1200, 24000));
    // the tail: after it the tone is at least 50 dB below its peak
    for (const Preset& v : templates())
    {
        CAPTURE(v.name);
        const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, normalizedValues(v.name));
        REQUIRE(k != nullptr);
        const int note = (v.performance.note + v.performance.noteMax) / 2;
        ToneJob a = singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 12000, 0, 48000.0);
        const Frames rest = k->tail(a, 48000 * 20);
        CHECK(rest > 4800);
        CHECK(rest < 48000 * 20);
        a.frames = 12000 + rest;
        std::vector<float> tone;
        k->compute(a, tone);
        const std::span<const float> ending = std::span<const float>(tone).subspan(tone.size() - 4800, 4800);
        CHECK(dB(rms(ending) / peak(tone)) < -50.0);
    }
    // inner quantities
    const std::shared_ptr<const ToneCore> k = cores().create(kCoreName, normalizedValues("snare_drum"));
    InnerQuantities innerQuantities;
    innerQuantities.requested = {"contact", "glide"};
    std::vector<float> tone;
    k->compute(singleNote(38, 73.4, 0, 12000, 48000, 48000.0), tone, &innerQuantities);
    REQUIRE(innerQuantities.result.size() == 2);
    CHECK(innerQuantities.result[0].values[0] > 0.0);
    CHECK(innerQuantities.result[1].values[0] > 0.0);
}
