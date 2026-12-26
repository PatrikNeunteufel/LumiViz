/**
 ****************************************************************************************
 * @file   test_InstrumentModelsFamily1.cpp
 * @brief  InstrumentModels, stage 34i: class 1 without the grand piano — the presets on the core `hammerString` (Upright,
 *         Honky-tonk, CP-70) and the core `struckString` (Clavinet; dulcimer, cimbalom not shipped)
 *         (docs/audio/Instrumente_IC_Konzept.md 34i, KL1 a–KL4 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without an engine. Reference: `werte/klasse1_ic.txt` (IC
 * `rechnung/werte/abdruck_msvc.txt`, `bb7e6d6`).
 *
 * - 34i-1 evidence: the default of the grand piano computes the five fingerprints `hammer_vorgabe_m*_a-12_d500` like IC
 *   `test_hammer_ton.cpp` (level −12, held for 0.5 s, tail up to 4 s). Only if they match bit for bit can the
 *   IC defaults of Upright, Honky-tonk and CP-70 be transferred to this core.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <functional>
#include <memory>
#include <numbers>
#include <utility>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::hammer;
namespace struckstring = lumi::core_models::struckstring;

namespace
{

/// The first key without a damper in IC (`HammerString.hpp:239`, `kDefaultUndampedFrom`); in LumiViz `undampedFrom`.
constexpr int kIcUndampedFrom = 89;

/// The fingerprints from IC (`werte/klasse1_ic.txt`).
const std::map<std::string, std::string>& icFingerprints()
{
    static const std::map<std::string, std::string> m = [] {
        std::map<std::string, std::string> r;
        const std::filesystem::path filePath = testpaths::folder() / "werte" / "klasse1_ic.txt";
        std::ifstream f(filePath);
        std::string row;
        while (std::getline(f, row))
        {
            std::istringstream z(row);
            std::string kind, name;
            z >> kind >> name;
            if (kind == "abdruck") z >> r[name];
        }
        return r;
    }();
    return m;
}

/// The strike like IC `test_hammer_ton.cpp` (`stroke`) and `test_hammer_rest.cpp` (`hammerAnschlag`).
HammerStrike icStrike(int key, int velocityLevel, double holdS)
{
    HammerStrike a;
    a.key = key;
    a.hz = 440.0 * std::exp2((key - 69) / 12.0);
    a.velocityLevel = velocityLevel;
    a.rate = 48000;
    a.hold = std::llround(holdS * a.rate);
    a.damped = key < kIcUndampedFrom;
    return a;
}

double rms(const std::vector<float>& t)
{
    double s = 0.0;
    for (const float x : t) s += static_cast<double>(x) * x;
    return t.empty() ? 0.0 : std::sqrt(s / static_cast<double>(t.size()));
}

/// The spectral centroid of the first `n` values in Hz (like IC `test_hammer_rest.cpp`).
double centroid(const std::vector<float>& t, std::size_t n)
{
    std::vector<double> x(n, 0.0);
    for (std::size_t i = 0; i < n && i < t.size(); ++i) x[i] = t[i];
    std::vector<std::complex<double>> sp(n / 2 + 1);
    fft().forward(x, sp);
    double a = 0.0, b = 0.0;
    for (std::size_t k = 1; k < sp.size(); ++k)
    {
        a += static_cast<double>(k) * std::norm(sp[k]);
        b += std::norm(sp[k]);
    }
    return a / b * 48000.0 / static_cast<double>(n);
}

double rmsFrom(const std::vector<float>& t, std::size_t begin, std::size_t n)
{
    double s = 0.0;
    for (std::size_t i = begin; i < begin + n && i < t.size(); ++i) s += static_cast<double>(t[i]) * t[i];
    return std::sqrt(s / static_cast<double>(n));
}

/// The strongest frequency between `from` and `to` in an excerpt (Hann, zeros up to 2^18; like IC).
double strongestHz(const std::vector<float>& x, std::size_t begin, std::size_t n, double from, double to)
{
    const std::size_t longLength = 1u << 18;
    std::vector<double> z(longLength, 0.0);
    for (std::size_t i = 0; i < n && begin + i < x.size(); ++i)
        z[i] = x[begin + i] * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)));
    std::vector<std::complex<double>> s(longLength / 2 + 1);
    fft().forward(z, s);
    std::size_t best = 0;
    for (std::size_t k = 1; k < s.size(); ++k)
    {
        const double f = static_cast<double>(k) * 48000.0 / static_cast<double>(longLength);
        if (f < from || f > to) continue;
        if (best == 0 || std::abs(s[k]) > std::abs(s[best])) best = k;
    }
    return static_cast<double>(best) * 48000.0 / static_cast<double>(longLength);
}

/// The strike like IC `test_hammer_rest.cpp` (`saitenAnschlag`).
struckstring::StringStroke icStringStrike(int note, int velocityLevel, double holdS = 0.5)
{
    struckstring::StringStroke a;
    a.note = note;
    a.hz = 440.0 * std::exp2((note - 69) / 12.0);
    a.velocityLevel = velocityLevel;
    a.hold = std::llround(holdS * a.rate);
    return a;
}

/// The reference like IC `SaitenVorgaben.cpp` `normalize`: peak 0.5 at the middle key, level 0, held for 0.5 s and
/// computed.
double icReference(struckstring::StringPerformance s)
{
    s.outputReference = 1.0;
    struckstring::StringStroke a;
    a.note = (s.noteMin + s.noteMax) / 2;
    a.hz = 440.0 * std::exp2((a.note - 69) / 12.0);
    a.velocityLevel = 0;
    a.hold = a.rate / 2;
    std::vector<float> tone;
    struckstring::computeStringTone(s, a, tone, a.rate / 2);
    double sp = 0.0;
    for (const float x : tone) sp = std::max(sp, static_cast<double>(std::abs(x)));
    return sp > 0.0 ? sp / 0.5 : 1.0;
}

/// The performance of a preset with the reference as in IC (for the fingerprints).
struckstring::StringPerformance withIcReference(const struckstring::Preset& v)
{
    struckstring::StringPerformance s = v.performance;
    s.outputReference = icReference(s);
    return s;
}

const struckstring::Preset& stringPreset(std::string_view name)
{
    for (const struckstring::Preset& v : struckstring::templates())
        if (v.name == name) return v;
    FAIL("no preset " << name);
    return struckstring::templates().front();
}

}  // namespace

TEST_CASE("InstrumentModels 34i-3 core struckString: table; factory; presets; values there and back")
{
    const std::vector<std::string> names = cores().names();
    CHECK(std::find(names.begin(), names.end(), std::string(struckstring::kCoreName)) != names.end());
    const CoreType& t = struckstring::coreType();
    CHECK(checkTable(t.table).empty());
    CHECK(t.table.keyRangeFrom == "noteMin");
    CHECK(t.table.referenceValue == std::string(struckstring::kReference));
    std::vector<std::string> with;
    for (const struckstring::Preset& v : struckstring::templates())
        if (v.shipped) with.push_back(v.name);
    CHECK(struckstring::templates().size() == 3);
    CHECK(with == std::vector<std::string>{"clavinet_modal"});  // KL1 a: dulcimer and cimbalom without a file
    for (const struckstring::Preset& v : struckstring::templates())
    {
        CAPTURE(v.name);
        Values w = struckstring::valuesOf(v);
        CHECK(sanitizeValues(t.table, w).empty());
        CHECK(keyRangeOf(t.table, w) == std::pair<int, int>{v.performance.noteMin, v.performance.noteMax});
        // there and back: values → performance → values
        Values back = struckstring::valuesFrom(struckstring::performanceFrom(w));
        CHECK(sanitizeValues(t.table, back).empty());
        for (const auto& [n, value] : w.fields)
            if (const Value* z = back.find(n); z == nullptr || !(*z == value)) CHECK_MESSAGE(false, "different: " << n);
        // every curve carries a source (WZ1 a)
        for (const auto& [n, value] : w.fields)
            if (const Curve* k = std::get_if<Curve>(&value); k != nullptr && !k->points.empty()) CHECK_MESSAGE(!k->sources.empty(), n);
        CHECK(isUnmeasured(t.table, w));
    }
}

TEST_CASE("InstrumentModels 34i-3: clavinet; hammered dulcimer; cimbalom bit for bit like IC; the reference through the table like IC normiere")
{
    const auto& ic = icFingerprints();
    const std::pair<const char*, const char*> names[] = {
        {"clavinet_modal", "klasse1_Clavinet_m60_a-12"}, {"hammered_dulcimer", "klasse1_Hackbrett_m60_a-12"}, {"cimbalom", "klasse1_Cimbalom_m60_a-12"}};
    for (const auto& [name, fingerprintName] : names)
    {
        CAPTURE(name);
        const struckstring::Preset& v = stringPreset(name);
        const struckstring::StringPerformance s = withIcReference(v);
        // like IC: key 60, level −12, held for 0.5 s, computed for 1 s
        const struckstring::StringStroke a = icStringStrike(60, -12);
        std::vector<float> direct;
        struckstring::computeStringTone(s, a, direct, 48000);
        CHECK(fingerprint(direct) == ic.at(fingerprintName));
        // the reference through the table (IK2-10 a) equals the one from IC
        Values w = struckstring::valuesOf(v);
        REQUIRE(sanitizeValues(struckstring::coreType().table, w).empty());
        std::vector<std::string> errorText;
        const double reference = normalizeByTable(cores(), struckstring::kCoreName, w, &errorText);
        CHECK(errorText.empty());
        CHECK(reference == s.outputReference);
        // through the core from the values with this reference
        w.set(std::string(struckstring::kReference), reference);
        const std::shared_ptr<const ToneCore> core = cores().create(struckstring::kCoreName, w);
        REQUIRE(core);
        std::vector<float> viaCore;
        core->compute(singleNote(60, a.hz, -12, a.hold, 48000, 48000.0), viaCore);
        CHECK(viaCore == direct);
    }
}

TEST_CASE("InstrumentModels 34i-3: hammered dulcimer per clip — the other courses resonate and the clip is the sum (IC fingerprint)")
{
    const struckstring::StringPerformance h = withIcReference(stringPreset("hammered_dulcimer"));
    REQUIRE(h.sympatheticResonance);
    const struckstring::StringStroke a = icStringStrike(60, -6, 4.0);
    std::vector<float> per, clip;
    struckstring::computeStringTone(h, a, per, 4 * 48000);
    struckstring::computeStringClip(h, {{0.0, a}}, clip, 4 * 48000);
    CHECK(per != clip);
    std::vector<float> two, c1, c2;
    const struckstring::StringStroke b = icStringStrike(67, -6, 4.0);
    struckstring::computeStringClip(h, {{0.0, a}, {0.5, b}}, two, 2 * 48000);
    struckstring::computeStringClip(h, {{0.0, a}}, c1, 2 * 48000);
    struckstring::computeStringClip(h, {{0.5, b}}, c2, 2 * 48000);
    double deviation = 0.0;
    for (std::size_t i = 0; i < two.size(); ++i) deviation = std::max(deviation, std::abs(double(two[i]) - (double(c1[i]) + c2[i])));
    CHECK(deviation < 1e-6);
    CHECK(fingerprint(two) == icFingerprints().at("saite_Hackbrett_clip_C4_G4"));
    // cimbalom without the pedal: the damper bar rests on all courses — the clip is the tone
    const struckstring::StringPerformance c = withIcReference(stringPreset("cimbalom"));
    std::vector<float> cj, cc;
    struckstring::computeStringTone(c, a, cj, 48000);
    struckstring::computeStringClip(c, {{0.0, a}}, cc, 48000);
    CHECK(cj == cc);
}

TEST_CASE("InstrumentModels 34i-3: clavinet — three semitones after the release; key pressure with limit 0; sliders; pickup (IC)")
{
    const struckstring::StringPerformance c = withIcReference(stringPreset("clavinet_modal"));
    struckstring::StringStroke a = icStringStrike(57, -6, 0.3);
    std::vector<float> tone;
    struckstring::StringMeasurement m;
    struckstring::computeStringTone(c, a, tone, a.rate, &m);
    const double f = a.hz;
    CHECK(m.hzAfterRelease == doctest::Approx(f * std::exp2(-3.0 / 12.0)).epsilon(2e-3));
    CHECK(strongestHz(tone, 2400, 9600, 0.8 * f, 1.2 * f) == doctest::Approx(f).epsilon(0.005));
    CHECK(strongestHz(tone, static_cast<std::size_t>(a.hold) + 480, 4800, 0.7 * f, 0.95 * f) == doctest::Approx(f * std::exp2(-0.25)).epsilon(0.01));
    struckstring::StringStroke d = a;
    d.keyPressureCent = 30.0;
    std::vector<float> pressed;
    struckstring::computeStringTone(c, d, pressed, a.rate);
    CHECK(pressed == tone);
    struckstring::StringStroke s = a;
    s.slider = 1.0;
    s.hold = a.rate;
    a.hold = a.rate;
    std::vector<float> with, without;
    struckstring::computeStringTone(c, s, with, a.rate);
    struckstring::computeStringTone(c, a, without, a.rate);
    CHECK(rmsFrom(with, 24000, 12000) < 0.1 * rmsFrom(without, 24000, 12000));
    std::vector<float> soft, loudness;
    struckstring::computeStringTone(c, icStringStrike(45, -20), soft, 16384);
    struckstring::computeStringTone(c, icStringStrike(45, 0), loudness, 16384);
    CHECK(centroid(loudness, 16384) > centroid(soft, 16384));
    // the choice of pickups: both = bridge + middle, antiphase = bridge − middle
    struckstring::StringStroke p = icStringStrike(29, -6, 1.0);
    std::array<std::vector<float>, 4> t;
    for (int i = 0; i < 4; ++i)
    {
        p.pickupSelection = struckstring::pickupSelectionFrom(i);
        struckstring::computeStringTone(c, p, t[static_cast<std::size_t>(i)], 48000);
    }
    double deviationSum = 0.0, deviationDiff = 0.0, sp = 0.0;
    for (std::size_t i = 0; i < t[0].size(); ++i)
    {
        deviationSum = std::max(deviationSum, std::abs(double(t[0][i]) - (double(t[1][i]) + t[2][i])));
        deviationDiff = std::max(deviationDiff, std::abs(double(t[3][i]) - (double(t[1][i]) - t[2][i])));
        sp = std::max(sp, std::abs(double(t[0][i])));
    }
    CHECK(deviationSum < 1e-5 * sp);
    CHECK(deviationDiff < 1e-5 * sp);
    CHECK(t[1] != t[2]);
    // the lanes on the core: sliders, aftertouch, pickups at the start of the note
    Values w = struckstring::valuesOf(stringPreset("clavinet_modal"));
    REQUIRE(sanitizeValues(struckstring::coreType().table, w).empty());
    w.set(std::string(struckstring::kReference), c.outputReference);
    const std::shared_ptr<const ToneCore> core = cores().create(struckstring::kCoreName, w);
    REQUIRE(core);
    ToneJob job = singleNote(29, p.hz, -6, p.hold, 48000, 48000.0);
    job.lanes.push_back(Lane{std::string(struckstring::kLanePickup), {{0, 3.0}}});
    std::vector<float> viaCore;
    core->compute(job, viaCore);
    CHECK(viaCore == t[3]);
}

TEST_CASE("InstrumentModels 34i-1: the string of the family bit for bit like IC (hammer_vorgabe; five keys)")
{
    const auto& ic = icFingerprints();
    REQUIRE_MESSAGE(ic.size() == 12, "werte/klasse1_ic.txt is missing or incomplete");
    // S310 (31i-6): the grand piano itself has moved on; what came from IC is the string the family starts from
    const HammerString& s = familyHammerString();
    for (const int key : {21, 40, 60, 84, 100})
    {
        const HammerStrike a = icStrike(key, -12, 0.5);
        std::vector<float> tone;
        computeHammerTone(s, a, tone, a.hold + hammerTail(s, a, 48000 * 4));
        const std::string name = "hammer_vorgabe_m" + std::to_string(key) + "_a-12_d500";
        CAPTURE(name);
        CHECK(fingerprint(tone) == ic.at(name));
    }
}

TEST_CASE("InstrumentModels 34i-1: upright; honky-tonk; CP-70 bit for bit like IC — directly and through the core")
{
    const auto& ic = icFingerprints();
    // the names in IC (`test_hammer_rest.cpp`, "Klasse 1 Rest: Determinismus, Abdruck, Rechenzeit") for the presets
    const std::pair<const char*, const char*> names[] = {
        {"upright_piano", "klasse1_Upright_m60_a-12"},
        {"honky_tonk_piano", "klasse1_Honkytonk_m60_a-12"},
        {"electric_grand_piano", "klasse1_CP70_m60_a-12"},
    };
    REQUIRE(templates().size() == 3);
    for (std::size_t i = 0; i < 3; ++i)
    {
        const Preset& v = templates()[i];
        CAPTURE(v.name);
        CHECK(v.name == names[i].first);
        // like IC: key 60, level −12, held for 0.5 s, computed for 1 s
        const HammerStrike a = icStrike(60, -12, 0.5);
        std::vector<float> direct;
        computeHammerTone(v.stringIndex, a, direct, 48000);
        CHECK(fingerprint(direct) == ic.at(names[i].second));
        // through the core from the values of the preset (sanitized as from the file)
        Values w = valuesOf(v);
        CHECK(sanitizeValues(coreType().table, w).empty());
        // KL4 a: the key range in the table (that of the CP-70 28–100); KL4-1 a: when sanitized the curves stay as they are
        CHECK(keyRangeOf(coreType().table, w) == v.keyRange);
        for (const CurveSpec& k : curveSpecs()) CHECK(w.curve(k.name).points == (v.stringIndex.*k.field).points);
        const std::shared_ptr<const ToneCore> core = cores().create(kCoreName, w);
        REQUIRE(core);
        std::vector<float> viaCore;
        core->compute(singleNote(60, a.hz, -12, a.hold, 48000, 48000.0), viaCore);
        CHECK(viaCore == direct);
        // unmeasured: every curve is a calculation at most (IK2-9)
        CHECK(isUnmeasured(coreType().table, w));
    }
}

TEST_CASE("InstrumentModels 34i-1: upright — bass truncated to 1.189 m at the same tension (IC test_hammer_rest)")
{
    const HammerString& f = familyHammerString();
    const HammerString u = buildDefaultUpright();
    for (const int t : {24, 30, 36})
    {
        CAPTURE(t);
        const double lf = valueAtNote(f.stringLengthM, t, Scale::Logarithmic);
        const double lu = valueAtNote(u.stringLengthM, t, Scale::Logarithmic);
        CHECK(lu == doctest::Approx(std::min(lf, 46.8 * 0.0254)).epsilon(1e-9));
        const double factor = (lf / lu) * (lf / lu);
        CHECK(valueAtNote(u.inharmonicity, t, Scale::Logarithmic) ==
              doctest::Approx(valueAtNote(f.inharmonicity, t, Scale::Logarithmic) * factor).epsilon(1e-9));
        // T0 = 4L²f0²µ stays the same
        const double tf = lf * lf * valueAtNote(f.stringMassGm, t, Scale::Logarithmic);
        const double tu = lu * lu * valueAtNote(u.stringMassGm, t, Scale::Logarithmic);
        CHECK(tu == doctest::Approx(tf).epsilon(1e-9));
    }
    // the sources: what comes from the grand piano keeps its own; what is computed additionally names the U1
    CHECK(u.decayS.sources == f.decayS.sources);
    CHECK(std::find(u.stringLengthM.sources.begin(), u.stringLengthM.sources.end(), "yamaha-u1") != u.stringLengthM.sources.end());
    CHECK(u.strikePosition.sources == std::vector<std::string>{"lumiviz"});
}

TEST_CASE("InstrumentModels 34i-1: upright — Practice softer and darker; Soft with factor 1 bit for bit as without")
{
    const HammerString u = buildDefaultUpright();
    const PedalValues k = templates()[0].pedals;
    const HammerStrike a = icStrike(60, -6, 0.5);
    std::vector<float> without, with, soft;
    const auto frames = a.hold + hammerTail(u, a, 96000);
    computeHammerTone(u, a, without, frames);
    HammerStrike m = a;
    m.moderatorStiffness = k.moderatorStiffness;
    m.moderatorExponent = k.moderatorExponent;
    computeHammerTone(u, m, with, frames);
    CHECK(rms(with) < rms(without));
    CHECK(centroid(with, 16384) < centroid(without, 16384));
    HammerStrike s = a;
    s.tempoFactor = k.softFactor;
    computeHammerTone(u, s, soft, frames);
    CHECK(soft == without);
}

TEST_CASE("InstrumentModels 34i-2 MEASUREMENT curves of the CP-70 clamped to 28-100 (LUMIVIZ_34I_CLAMP; reports numbers only)")
{
    // the finding before KL4-1 a: what clamping the support points to the key range of the instrument changed on the
    // CP-70 (journal J55)
    if (std::getenv("LUMIVIZ_34I_CLAMP") == nullptr)
    {
        MESSAGE("LUMIVIZ_34I_CLAMP not set — no measurement");
        return;
    }
    const HammerString c = buildDefaultCp70();
    for (const CurveSpec& k : curveSpecs())
    {
        Curve g = c.*k.field;
        sanitizeCurve(g, k.from, k.to, g, 28, 100);
        double largest = 0.0;
        int atKey = 0;
        int different = 0;
        for (int t = 28; t <= 100; ++t)
        {
            const double a = valueAtNote(c.*k.field, t, k.scale);
            const double b = valueAtNote(g, t, k.scale);
            if (a != b) ++different;
            const double rel = a != 0.0 ? std::abs(b - a) / std::abs(a) : std::abs(b - a);
            if (rel > largest)
            {
                largest = rel;
                atKey = t;
            }
        }
        MESSAGE(k.name << ": keys different " << different << " of 73, largest deviation " << 100.0 * largest << " % at key " << atKey);
    }
    // the tone: unclamped (like IC) against clamped, per key equal or the difference in dB (RMS of the difference
    // against the tone)
    HammerString g = c;
    for (const CurveSpec& k : curveSpecs()) sanitizeCurve(g.*k.field, k.from, k.to, g.*k.field, 28, 100);
    for (const int t : {28, 30, 33, 36, 40, 45, 50, 60, 70, 85, 93, 96, 100})
    {
        const HammerStrike a = icStrike(t, -12, 0.5);
        std::vector<float> x, y;
        computeHammerTone(c, a, x, 48000);
        computeHammerTone(g, a, y, 48000);
        std::vector<float> d(x.size());
        for (std::size_t i = 0; i < x.size(); ++i) d[i] = x[i] - y[i];
        MESSAGE("Key " << t << ": " << (x == y ? std::string("bit for bit the same") : "difference " + std::to_string(20.0 * std::log10(rms(d) / rms(x))) + " dB"));
    }
}

TEST_CASE("InstrumentModels 34i-1: honky-tonk ±1 Hz at A4; CP-70 one string up to MIDI 42 (IC test_hammer_rest)")
{
    const HammerString h = buildDefaultHonkytonk();
    const double cent = valueAtNote(h.detuneCent, 69, Scale::Linear);
    CHECK(440.0 * (std::exp2(cent / 2400.0) - std::exp2(-cent / 2400.0)) == doctest::Approx(2.0).epsilon(1e-3));
    // the modes of the course at A4: two frequencies 2 Hz apart (the eigenvalues of the course, Bank 2010)
    const auto t = hammerPartialModes(h, icStrike(69, -12, 0.5));
    REQUIRE_FALSE(t.empty());
    double lo = 1e9, hi = 0.0;
    for (const PlaneMode& m : t[0].modes)
        if (std::abs(m.share) > 0.05)
        {
            lo = std::min(lo, m.lambda.imag());
            hi = std::max(hi, m.lambda.imag());
        }
    CHECK((hi - lo) / (2.0 * std::numbers::pi) == doctest::Approx(2.0).epsilon(0.1));
    const HammerString c = buildDefaultCp70();
    CHECK(courseAt(c, 42) == 1);
    CHECK(courseAt(c, 43) == 2);
}

TEST_CASE("InstrumentModels 34i compute time: the lowest tone per instrument and the ratio to the grand piano (reports numbers only)")
{
    // IK2-6 a, pattern `InstrumentModels 34g ComputeTime`: two numbers without a verdict — the share of real time and the
    // ratio to the grand piano core on the same machine; the limit 4.6 % is checked by Claude by hand (RZ1-1 a: three
    // times alone after the clock probe, release clang) — **suspended until the cooling is replaced** (Patrik S181).
    // Like IC `test_hammer_rest.cpp`: the lowest tone, level 0, 2 s (in IC held for 0.5 s), without sympathetic
    // resonance. Per tone the best of three runs.
    const auto time = [](const std::function<void()>& f) {
        double best = 1e300;
        for (int i = 0; i < 3; ++i)
        {
            const auto a = std::chrono::steady_clock::now();
            f();
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count());
        }
        return best;
    };
    constexpr double kDurationS = 2.0;
    const auto frames = static_cast<std::int64_t>(kDurationS * 48000);
    // the grand piano core like the reference of the limit (`*31b-3 ComputeTime*`): key 21, level 0, held for 4 s, 4.8
    // s of tone
    const std::shared_ptr<const ToneCore> grandPiano = cores().create("hammerString", defaults(cores().type("hammerString")->table));
    REQUIRE(grandPiano);
    std::vector<float> f;
    constexpr double kGrandPianoS = 4.8;
    const double tGrandPianoWhole = time([&] { grandPiano->compute(singleNote(21, 27.5, 0, 4 * 48000, static_cast<Frames>(kGrandPianoS * 48000), 48000.0), f); });
    const double tGrandPiano = tGrandPianoWhole / kGrandPianoS * kDurationS;
    MESSAGE("Grand piano core A0, 4 s held, 4.8 s tone: " << 100.0 * tGrandPianoWhole / kGrandPianoS << " % of real time");
    for (const Preset& v : templates())
    {
        const HammerStrike a = icStrike(v.keyRange.first, 0, 0.5);
        std::vector<float> out;
        const double t = time([&] { computeHammerTone(v.stringIndex, a, out, frames); });
        MESSAGE(v.name << " lowest tone " << v.keyRange.first << ": " << 100.0 * t / kDurationS << " % of real time, " << t / tGrandPiano << " × grand piano");
    }
    for (const struckstring::Preset& v : struckstring::templates())
    {
        const struckstring::StringPerformance s = withIcReference(v);
        const struckstring::StringStroke a = icStringStrike(s.noteMin, 0);
        std::vector<float> out;
        const double t = time([&] { struckstring::computeStringTone(s, a, out, frames); });
        MESSAGE(v.name << (v.shipped ? "" : " (not shipped)") << " lowest tone " << s.noteMin << ": " << 100.0 * t / kDurationS
                       << " % of real time, " << t / tGrandPiano << " × grand piano");
    }
    CHECK(tGrandPiano > 0.0);
}
