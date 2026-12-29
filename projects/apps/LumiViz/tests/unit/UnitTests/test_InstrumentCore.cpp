/**
 ****************************************************************************************
 * @file   test_InstrumentCore.cpp
 * @brief  InstrumentCore, stage 34c: the library of the compute cores against its interfaces
 *         (docs/audio/Instrumente_IC_Konzept.md KN1 a, KN2 a, IK2-3 a, IK2-4 a, IK2-9, IK2-10 a, IK2-11 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without a Qt application, without sound, without engine.
 *
 * - Fft: pocketfft against the direct DFT (check implementation from IC), name of the version.
 * - Eigendecomposition: the IC version reports degeneracy and computes up to 32 × 32.
 * - Velocity level, SHA-256 (check values from FIPS 180-2 appendix B), pool (every task once, exception).
 * - Curve: limits, fallback, deviation (up to 34d also bit for bit against the key curve of the app).
 * - Modal: one mode against the closed-form impulse response, tail.
 * - Tone job: lane values, check.
 * - Parameter table: check of the table, defaults, sanitizing with errors, fingerprint of the tuned values, unmeasured.
 * - Factory and `normalize` on a check core (damped sine).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/EigenDecomposition.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/HandPath.hpp"
#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentCore/Resampler.hpp"


#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <mutex>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::core_models;

namespace
{

/// Numbers in [−1, 1), the same on every computer (SplitMix64).
struct Random
{
    std::uint64_t seed;
    double operator()()
    {
        seed += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = seed;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        return static_cast<double>(z >> 11) / 9007199254740992.0 * 2.0 - 1.0;
    }
};

// --- the check core: a damped sine per note -------------------------------------------------------------

/// Raw (before the reference) the tone has amplitude 2 at velocity level 0 — `normalize` must find the reference 4.
constexpr double kRawAmplitude = 2.0;

class SineCore final : public ToneCore
{
public:
    explicit SineCore(const Values& w) : m_t60(w.number("t60")), m_reference(w.number("outputReference")) {}

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override
    {
        return std::min<Frames>(maximum, std::llround(m_t60 * job.rate));
    }

    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const override
    {
        tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
        const Lane* expression = findLane(job, lane::kExpression);
        std::vector<double> envelope(tone.size(), 0.0);
        for (const ChainNote& n : job.notes)
            for (Frames f = n.start; f < job.frames; ++f)
            {
                const double t = static_cast<double>(f - n.start) / job.rate;
                const double e = expression != nullptr ? laneValue(*expression, f, 1.0) : 1.0;
                const double a = kRawAmplitude * velocityFactor(job.velocityLevel) * e * std::exp(-kLn1000 * t / m_t60);
                envelope[static_cast<std::size_t>(f)] += a;
                tone[static_cast<std::size_t>(f)] += static_cast<float>(a * std::sin(2.0 * std::numbers::pi * n.hz * t) / m_reference);
            }
        if (innerQuantities != nullptr)
            for (const std::string& g : innerQuantities->requested)
                if (g == "envelope") innerQuantities->result.push_back(InnerQuantity{"envelope", "", envelope});
    }

private:
    double m_t60;
    double m_reference;
};

ParameterSpec numberSpec(std::string name, std::string group, double from, double to, double defaultValue, EvidenceLevel b = EvidenceLevel::Source)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = a.name;
    a.group = std::move(group);
    a.kind = ValueKind::Number;
    a.rendering = Rendering::Control;
    a.from = from;
    a.to = to;
    a.defaultValue = defaultValue;
    a.evidenceLevel = b;
    a.origin = "test";
    return a;
}

ParameterTable checkTable()
{
    ParameterTable t;
    t.core = "testSine";
    t.title = "Test sine";
    t.noteMin = 36;
    t.noteMax = 96;
    t.groups = {"Tone", "Voices", "Output"};

    t.values.push_back(numberSpec("t60", "Tone", 0.05, 10.0, 1.0));
    t.values.back().unit = "s";

    ParameterSpec shape;
    shape.name = "waveform";
    shape.group = "Tone";
    shape.kind = ValueKind::Choice;
    shape.rendering = Rendering::Selection;
    shape.choices = {"sine", "square"};
    shape.defaultValue = std::string("sine");
    shape.definesSound = false;
    t.values.push_back(shape);

    ParameterSpec bright;
    bright.name = "bright";
    bright.group = "Tone";
    bright.kind = ValueKind::Switch;
    bright.rendering = Rendering::CheckBox;
    bright.defaultValue = false;
    bright.definesSound = false;
    t.values.push_back(bright);

    ParameterSpec weight;
    weight.name = "weight";
    weight.group = "Tone";
    weight.kind = ValueKind::Curve;
    weight.rendering = Rendering::Curve;
    weight.scale = Scale::Logarithmic;
    weight.from = 0.1;
    weight.to = 10.0;
    weight.defaultValue = curveFromPoints({{36, 1.0}, {96, 2.0}}, EvidenceLevel::Source, "test p. 1");
    t.values.push_back(weight);

    ParameterSpec course;
    course.name = "chorus";
    course.group = "Voices";
    course.kind = ValueKind::List;
    course.rendering = Rendering::Dialog;
    course.fields.push_back(numberSpec("detune", "", -50.0, 50.0, 0.0));
    course.entriesMin = 1;
    course.entriesMax = 3;
    Values voice;
    voice.set("detune", 0.0);
    course.defaultValue = List{{voice}};
    course.definesSound = false;
    t.values.push_back(course);

    ParameterSpec length;
    length.name = "lengthTuned";
    length.group = "Tone";
    length.kind = ValueKind::Curve;
    length.rendering = Rendering::Curve;
    length.from = 0.5;
    length.to = 2.0;
    length.defaultValue = constantCurve(1.0, EvidenceLevel::Calculation, "tuned", 36, 96);
    length.tuned = true;
    length.dependsOn = {"t60"};
    t.values.push_back(length);

    ParameterSpec reference = numberSpec("outputReference", "Output", 1e-6, 1e6, 1.0, EvidenceLevel::Calculation);
    reference.definesSound = false;
    t.values.push_back(reference);
    return t;
}

CoreType checkType()
{
    CoreType type;
    type.table = checkTable();
    type.info.lanes = {std::string(lane::kExpression)};
    type.info.innerQuantities = {"envelope"};
    type.create = [](const Values& w) { return std::make_shared<const SineCore>(w); };
    return type;
}

}  // namespace

TEST_CASE("InstrumentCore 34c Fft against the direct DFT")
{
    const std::unique_ptr<Fft> direct = directDft();
    CHECK(direct->name() == "direct");
    CHECK(fft().name() == "pocketfft 4d865cb");
    REQUIRE(fftImplementations().size() == 1);
    for (const std::size_t n : {1u, 2u, 7u, 8u, 15u, 16u, 64u, 100u})
    {
        CAPTURE(n);
        Random z{n};
        std::vector<double> x(n);
        for (double& v : x) v = z();
        std::vector<std::complex<double>> a(n / 2 + 1), b(n / 2 + 1);
        fft().forward(x, a);
        direct->forward(x, b);
        for (std::size_t k = 0; k < a.size(); ++k) CHECK(std::abs(a[k] - b[k]) < 1e-12 * static_cast<double>(n));
        std::vector<double> back(n);
        direct->backward(b, back);
        for (std::size_t t = 0; t < n; ++t) CHECK(std::abs(back[t] - x[t]) < 1e-12);
    }
    // a spectrum that is too short is an error, not a silent write access
    std::vector<double> x(8, 1.0);
    std::vector<std::complex<double>> brief(3);
    CHECK_THROWS_AS(fft().forward(x, brief), std::invalid_argument);
    CHECK_THROWS_AS(direct->forward(x, brief), std::invalid_argument);
}

TEST_CASE("InstrumentCore 34c Eigendecomposition reports degeneracy; up to 32")
{
    CHECK(kSmallMatrixMax == 32);
    // diagonal with two equal values: degenerate, distance 0
    SmallMatrix d(3);
    d(0, 0) = 1.0;
    d(1, 1) = 1.0;
    d(2, 2) = 2.0;
    const EigenDecomposition zd = decomposeSmall(d);
    CHECK(zd.degenerate);
    CHECK(zd.smallestDistance == 0.0);
    // a general 20 × 20 (above the old limit 16): A·v = λ·v
    const int n = 20;
    SmallMatrix a(n);
    Random z{2026};
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j) a(i, j) = std::complex<double>(z(), z());
    const EigenDecomposition e = decomposeSmall(a);
    REQUIRE(e.values.size() == static_cast<std::size_t>(n));
    CHECK(e.complete);
    CHECK_FALSE(e.degenerate);
    double size = 0.0;
    for (const auto& w : a.values) size += std::norm(w);
    size = std::sqrt(size);
    double rest = 0.0;
    for (int m = 0; m < n; ++m)
        for (int i = 0; i < n; ++i)
        {
            std::complex<double> av = 0.0;
            for (int j = 0; j < n; ++j) av += a(i, j) * e.right(j, m);
            rest = std::max(rest, std::abs(av - e.values[static_cast<std::size_t>(m)] * e.right(i, m)));
        }
    CHECK(rest < 1e-10 * size);
}

TEST_CASE("InstrumentCore 34e decomposeSymmetric: tridiagonal against the closed solution; A·v = λv; orthonormal")
{
    // ME2 a: the Jacobi solver from IC `gemeinsam/Balken`. The matrix with 2 on the diagonal and 1 next to it has the
    // eigenvalues 2 + 2·cos(kπ/(n + 1)), k = 1 … n, and the vectors sin(i·kπ/(n + 1)).
    for (const int n : {1, 2, 8, 40})
    {
        CAPTURE(n);
        std::vector<double> a(static_cast<std::size_t>(n * n), 0.0);
        const auto at = [&](std::vector<double>& m, int z, int s) -> double& { return m[static_cast<std::size_t>(z * n + s)]; };
        for (int i = 0; i < n; ++i)
        {
            at(a, i, i) = 2.0;
            if (i + 1 < n) at(a, i, i + 1) = at(a, i + 1, i) = 1.0;
        }
        const lumi::core_models::SymmetricDecomposition z = lumi::core_models::decomposeSymmetric(n, a);
        REQUIRE(z.complete);
        REQUIRE(z.values.size() == static_cast<std::size_t>(n));
        std::vector<double> target;
        for (int k = 1; k <= n; ++k) target.push_back(2.0 + 2.0 * std::cos(k * std::numbers::pi / (n + 1)));
        std::sort(target.begin(), target.end());
        double rest = 0.0, ortho = 0.0;
        for (int j = 0; j < n; ++j)
        {
            CHECK(z.values[static_cast<std::size_t>(j)] == doctest::Approx(target[static_cast<std::size_t>(j)]).epsilon(1e-12));
            if (j > 0) CHECK(z.values[static_cast<std::size_t>(j)] >= z.values[static_cast<std::size_t>(j - 1)]);
            for (int i = 0; i < n; ++i)
            {
                double av = 0.0;
                for (int k = 0; k < n; ++k) av += at(a, i, k) * z.vectors[static_cast<std::size_t>(k * n + j)];
                rest = std::max(rest, std::abs(av - z.values[static_cast<std::size_t>(j)] * z.vectors[static_cast<std::size_t>(i * n + j)]));
            }
            for (int m = 0; m < n; ++m)
            {
                double s = 0.0;
                for (int i = 0; i < n; ++i) s += z.vectors[static_cast<std::size_t>(i * n + j)] * z.vectors[static_cast<std::size_t>(i * n + m)];
                ortho = std::max(ortho, std::abs(s - (j == m ? 1.0 : 0.0)));
            }
        }
        CHECK(rest < 1e-12);
        CHECK(ortho < 1e-12);
    }
    // a matrix that is already diagonal stays as it is (only sorted)
    const lumi::core_models::SymmetricDecomposition d = lumi::core_models::decomposeSymmetric(3, {3.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 2.0});
    REQUIRE(d.complete);
    CHECK(d.values == std::vector<double>{1.0, 2.0, 3.0});
    CHECK(d.vectors == std::vector<double>{0.0, 0.0, 1.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0});
}

TEST_CASE("InstrumentCore 34c Velocity level")
{
    CHECK(velocityLevelOf(1.0) == 0);
    CHECK(velocityLevelOf(0.5) == -6);
    CHECK(velocityLevelOf(0.0) == kVelocityLevelMin);
    CHECK(velocityLevelOf(1e-4) == kVelocityLevelMin);
    CHECK(velocityLevelOf(2.0) == 0);
    CHECK(velocityFactor(0) == 1.0);
    CHECK(velocityFactor(-20) == doctest::Approx(0.1).epsilon(1e-15));
    CHECK(velocityFactor(-100) == velocityFactor(kVelocityLevelMin));
    for (const double loudness : {0.9, 0.31, 0.07})
        CHECK(velocityRemainder(loudness, velocityLevelOf(loudness)) * velocityFactor(velocityLevelOf(loudness)) == doctest::Approx(loudness).epsilon(1e-14));
}

TEST_CASE("InstrumentCore 34c SHA-256")
{
    // FIPS 180-2 appendix B.1 and B.2, plus the empty input
    CHECK(sha256(std::string_view("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256(std::string_view("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    const std::string_view b2 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(sha256(b2) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // piecewise the same as in one go, across block boundaries
    std::string longLength(1000, 'x');
    for (std::size_t i = 0; i < longLength.size(); ++i) longLength[i] = static_cast<char>('a' + i % 26);
    Sha256 piece;
    for (std::size_t from = 0; from < longLength.size(); from += 37) piece.add(std::string_view(longLength).substr(from, 37));
    CHECK(piece.finish() == sha256(std::string_view(longLength)));
    // the fingerprint of a tone: the bytes of the floats in little-endian
    const std::vector<float> tone{1.0f, -0.5f};
    const std::uint8_t bytes[] = {0x00, 0x00, 0x80, 0x3f, 0x00, 0x00, 0x00, 0xbf};
    CHECK(fingerprint(tone) == sha256(std::span<const std::uint8_t>(bytes, 8)));
}

TEST_CASE("InstrumentCore 34c Pool")
{
    CHECK(poolThreads() >= 1);
    CHECK(poolThreads() <= kPoolMax);
    for (const unsigned threads : {0u, 1u, 3u, 16u})
    {
        CAPTURE(threads);
        std::vector<std::atomic<int>> times(97);
        parallelPer(times.size(), [&](std::size_t i) { ++times[i]; }, threads);
        CHECK(std::all_of(times.begin(), times.end(), [](const std::atomic<int>& m) { return m.load() == 1; }));
    }
    parallelPer(0, [](std::size_t) { FAIL("no task"); });
    // an exception reaches the caller, the other tasks run to their end
    std::atomic<int> done{0};
    CHECK_THROWS_AS(parallelPer(
                        40,
                        [&](std::size_t i) {
                            if (i == 7) throw std::runtime_error("seven");
                            ++done;
                        },
                        4),
                    std::runtime_error);
    CHECK(done.load() == 39);

    // 0.9.0 (S222): a limit for the process applies with and without a specified count; 0 lifts it
    CHECK(poolMax() == kPoolMax);
    setPoolMax(2);
    CHECK(poolMax() == 2);
    CHECK(poolThreads() <= 2);
    std::mutex guard;
    std::set<std::thread::id> threads;
    parallelPer(64, [&](std::size_t) {
        const std::lock_guard<std::mutex> lock(guard);
        threads.insert(std::this_thread::get_id());
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    }, 8);
    CHECK(threads.size() <= 2);
    setPoolMax(99);  // at most kPoolMax
    CHECK(poolMax() == kPoolMax);
    setPoolMax(0);
    CHECK(poolMax() == kPoolMax);
}

TEST_CASE("InstrumentCore 34c Curve: limits and fallback")
{
    // up to 34d a comparison bit for bit against the key curve of the app ran here; since 34d the grand piano computes with
    // `Curve` itself, the equality is evidenced by the reference of the hammer tones (test_LoopHammerTone, all tones bit
    // for bit) limits and fallback
    Curve empty;
    sanitizeCurve(empty, 0.0, 1.0, constantCurve(0.5, EvidenceLevel::Source, "Ersatz"), 36, 96);
    CHECK(valueAtNote(empty, 60, Scale::Linear) == 0.5);
    CHECK(empty.origin == "Ersatz");
    Curve farEnd = curveFromPoints({{0, -5.0}, {127, 5.0}});
    sanitizeCurve(farEnd, 0.0, 1.0, Curve{}, 36, 96);
    CHECK(farEnd.points.front().note == 36);
    CHECK(farEnd.points.back().note == 96);
    CHECK(farEnd.points.front().value == 0.0);
    CHECK(farEnd.points.back().value == 1.0);
    CHECK(curveAsText(curveFromPoints({{36, 1.0}, {96, 2.5}})) == "36:1 96:2.5");
}

TEST_CASE("InstrumentCore 34c Modal: one mode")
{
    const double rate = 48000.0;
    const double hz = 440.0;
    const double t60 = 0.5;
    const double mass = 0.01;
    const Mode m = modeFrom(hz, t60, mass, 1.0, 1.0, 1.0);
    const std::vector<double> h = impulseResponse({m}, rate, 4800);
    REQUIRE(h.size() == 4800);
    // h(t) = 1/(m·ω_d) · e^(−σt) · sin(ω_d t), the mode sees the impulse one step later (Bank 2010 eq. 10)
    const double sigma = sigmaFromT60(t60);
    const double omega = 2.0 * std::numbers::pi * hz;
    double largest = 0.0, errorText = 0.0;
    for (std::size_t i = 1; i < h.size(); ++i)
    {
        const double t = static_cast<double>(i) / rate;
        const double target = std::exp(-sigma * t) * std::sin(omega * t) / (mass * omega);
        largest = std::max(largest, std::abs(target));
        errorText = std::max(errorText, std::abs(h[i] - target));
    }
    CHECK(errorText < 1e-9 * largest);
    // tail down to −60 dB: T60 in frames
    CHECK(tailFrames({m}, rate, 60.0, 1'000'000) == doctest::Approx(t60 * rate).epsilon(1e-3));
    CHECK(tailFrames({m}, rate, 60.0, 1000) == 1000);
}

TEST_CASE("InstrumentCore 34c Tone job")
{
    Lane s{std::string(lane::kExpression), {{100, 0.0}, {200, 1.0}}};
    CHECK(laneValue(s, 0, 0.7) == 0.0);
    CHECK(laneValue(s, 150, 0.7) == 0.5);
    CHECK(laneValue(s, 1000, 0.7) == 1.0);
    CHECK(laneValue(Lane{}, 5, 0.7) == 0.7);

    ToneJob a = singleNote(60, 261.6, -6, 4800, 9600, 48000.0);
    CHECK(checkJob(a).empty());
    a.lanes.push_back(s);
    CHECK(findLane(a, lane::kExpression) != nullptr);
    CHECK(findLane(a, lane::kPitch) == nullptr);
    a.lanes.push_back(s);  // duplicate
    a.velocityLevel = 3;
    a.notes.push_back(ChainNote{-10, -20, 200, 0.0, Slur::New});
    const std::vector<std::string> f = checkJob(a);
    CHECK(f.size() == 6);  // velocity level; note 1: end, note, hz, order; lane duplicate
}

TEST_CASE("InstrumentCore 36-9a Tone job: the vibrato of the player")
{
    ToneJob a = singleNote(69, 440.0, 0, 4800, 9600, 48000.0);
    const ToneJob plain = a;
    CHECK_FALSE(a.vibratoRate.has_value());
    CHECK(a.vibratoPhase == 0.0);
    a.vibratoRate = 5.9;
    a.vibratoPhase = -2.0;
    CHECK(checkJob(a).empty());
    CHECK(a != plain);
    for (const double rate : {0.0, -5.0, std::nan(""), std::numeric_limits<double>::infinity()})
    {
        a.vibratoRate = rate;
        CHECK(checkJob(a).size() == 1);
    }
    a.vibratoRate.reset();
    a.vibratoPhase = std::nan("");
    CHECK(checkJob(a).size() == 1);
}

TEST_CASE("InstrumentCore 34c Parameter table: check and defaults")
{
    const ParameterTable t = checkTable();
    CHECK(checkTable(t).empty());
    const Values v = defaults(t);
    REQUIRE(v.fields.size() == t.values.size());
    CHECK(v.number("t60") == 1.0);
    CHECK(v.choice("waveform") == "sine");
    CHECK_FALSE(v.switchValue("bright"));
    CHECK(v.list("chorus").entries.size() == 1);
    CHECK_THROWS_AS((void)v.number("waveform"), std::out_of_range);
    CHECK_THROWS_AS((void)v.number("fehlt"), std::out_of_range);
    CHECK(renderingFor(ValueKind::List) == Rendering::Dialog);

    ParameterTable wrong = t;
    wrong.values[0].group = "Nirgends";             // group not listed
    wrong.values[1].defaultValue = std::string("saw");    // choice not among the choices
    wrong.values[2].rendering = Rendering::Control;  // switch as a slider
    wrong.values[3].defaultValue = 1.0;                   // curve with a number as default
    wrong.values[5].dependsOn = {"gibtsNicht"};   // dependency missing
    wrong.values.push_back(wrong.values[0]);         // name duplicate (and group)
    wrong.noteMin = 100;                            // key range reversed
    const std::vector<std::string> f = checkTable(wrong);
    for (const char* part : {"group not listed", "default not among the choices", "display does not fit", "default is not a curve",
                             "dependency unknown", "name twice", "key range invalid"})
    {
        CAPTURE(part);
        CHECK(std::any_of(f.begin(), f.end(), [&](const std::string& s) { return s.find(part) != std::string::npos; }));
    }
}

TEST_CASE("InstrumentCore 34c Parameter table: sanitize values")
{
    const ParameterTable t = checkTable();
    Values w = defaults(t);
    w.set("t60", 99.0);                                                     // clamped
    w.set("weight", curveFromPoints({{0, 50.0}, {127, 0.2}}, EvidenceLevel::Measured));  // notes and values clamped
    std::vector<std::string> f = sanitizeValues(t, w);
    CHECK(f.empty());
    CHECK(w.number("t60") == 10.0);
    CHECK(w.curve("weight").points.front().note == 36);
    CHECK(w.curve("weight").points.front().value == 10.0);
    CHECK(w.curve("weight").evidenceLevel == EvidenceLevel::Measured);

    // missing, unknown, wrong kind, unknown choice, list too long, tuned curve empty
    Values bad = defaults(t);
    bad.fields.erase(bad.fields.begin());  // t60 missing
    bad.set("extra", 1.0);
    bad.set("bright", 1.0);
    bad.set("waveform", std::string("saw"));
    Values voice;
    voice.set("detune", 0.0);
    bad.set("chorus", List{{voice, voice, voice, voice}});
    bad.set("lengthTuned", Curve{});
    f = sanitizeValues(t, bad);
    for (const char* part : {"t60: missing", "extra: unknown", "bright: is not a switch", "unknown choice saw", "4 entries",
                             "lengthTuned: tuned value empty"})
    {
        CAPTURE(part);
        CHECK(std::any_of(f.begin(), f.end(), [&](const std::string& s) { return s.find(part) != std::string::npos; }));
    }
    CHECK(f.size() == 6);
    // a value with an error stays as it is; an unknown one is dropped; a missing one is not replaced
    CHECK(bad.choice("waveform") == "saw");
    CHECK(bad.find("extra") == nullptr);
    CHECK(bad.find("t60") == nullptr);
    // the order of the parameter table
    const Values defaultValue = defaults(t);
    Values reversed;
    for (auto it = defaultValue.fields.rbegin(); it != defaultValue.fields.rend(); ++it) reversed.set(it->first, it->second);
    CHECK(sanitizeValues(t, reversed).empty());
    CHECK(reversed == defaultValue);
}

TEST_CASE("InstrumentCore 34c Parameter table: tuned values and unmeasured")
{
    const ParameterTable t = checkTable();
    Values w = defaults(t);
    // without a remembered fingerprint: outdated
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned"});
    const std::string fingerprint = inputsFingerprint(t, w, "lengthTuned");
    CHECK(fingerprint.size() == 64);
    CHECK(inputsFingerprint(t, w, "t60").empty());  // not a tuned value
    w.rememberFingerprint("lengthTuned", fingerprint);
    CHECK(staleTunedValues(t, w).empty());
    // a change outside the dependencies changes nothing ...
    w.set("weight", constantCurve(3.0, EvidenceLevel::Source, "", 36, 96));
    CHECK(staleTunedValues(t, w).empty());
    // ... one to `t60` makes it outdated, even in the last bit
    w.set("t60", std::nextafter(1.0, 2.0));
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned"});
    // a new version of the calculation likewise
    ParameterTable fresh = t;
    fresh.algorithmVersion = 2;
    w.set("t60", 1.0);
    CHECK(inputsFingerprint(fresh, w, "lengthTuned") != fingerprint);
    CHECK(inputsFingerprint(t, w, "lengthTuned") == fingerprint);

    // unmeasured until every value that determines the sound is measured
    CHECK(isUnmeasured(t, w));
    ParameterTable measured = t;
    for (ParameterSpec& a : measured.values) a.evidenceLevel = EvidenceLevel::Measured;
    w.set("weight", constantCurve(3.0, EvidenceLevel::Measured, "Messung", 36, 96));
    CHECK(isUnmeasured(measured, w));  // the tuned curve carries a calculation
    Curve tuned = w.curve("lengthTuned");
    tuned.evidenceLevel = EvidenceLevel::Measured;
    w.set("lengthTuned", tuned);
    CHECK_FALSE(isUnmeasured(measured, w));

    for (const EvidenceLevel b : {EvidenceLevel::Source, EvidenceLevel::Calculation, EvidenceLevel::Measured, EvidenceLevel::Open})
    {
        EvidenceLevel back = EvidenceLevel::Open;
        REQUIRE(evidenceLevelFromName(evidenceLevelName(b), back));
        CHECK(back == b);
    }
    EvidenceLevel x = EvidenceLevel::Source;
    CHECK_FALSE(evidenceLevelFromName("guessed", x));
    CHECK(valueAsText(1.0) == "d3ff0000000000000");
}

namespace
{

ParameterSpec keySpec(std::string name, std::int64_t defaultValue)
{
    ParameterSpec a;
    a.name = std::move(name);
    a.title = a.name;
    a.group = "Keys";
    a.kind = ValueKind::Integer;
    a.rendering = Rendering::Control;
    a.unit = "MIDI";
    a.from = kNoteMin;
    a.to = kNoteMax;
    a.defaultValue = defaultValue;
    a.definesSound = false;
    return a;
}

/// One parameter table for many instruments (KS1 a): possible 21–108, the instrument carries its key range.
ParameterTable manyTable()
{
    ParameterTable t;
    t.core = "testMany";
    t.title = "Test many";
    t.noteMin = kNoteMin;
    t.noteMax = kNoteMax;
    t.groups = {"Keys", "Tone"};
    t.values.push_back(keySpec("noteMin", 48));
    t.values.push_back(keySpec("noteMax", 72));
    ParameterSpec k;
    k.name = "weight";
    k.title = k.name;
    k.group = "Tone";
    k.kind = ValueKind::Curve;
    k.rendering = Rendering::Curve;
    k.from = 0.1;
    k.to = 10.0;
    k.defaultValue = curveFromPoints({{48, 1.0}, {72, 2.0}}, EvidenceLevel::Source, "test");
    t.values.push_back(k);
    t.keyRangeFrom = "noteMin";
    t.keyRangeTo = "noteMax";
    return t;
}

}  // namespace

TEST_CASE("InstrumentCore 34g Key range per instrument (KS1 a)")
{
    const ParameterTable t = manyTable();
    CHECK(checkTable(t).empty());
    // without names the key range of the table applies (the grand piano stays as it is)
    CHECK(keyRangeOf(checkTable(), defaults(checkTable())) == std::pair<int, int>{36, 96});
    CHECK(keyRangeOf(t, Values{}) == std::pair<int, int>{kNoteMin, kNoteMax});

    Values w = defaults(t);
    CHECK(keyRangeOf(t, w) == std::pair<int, int>{48, 72});
    // KL4-1 a (S181): the curves are sanitized only against the key range of the table — the key range of the instrument
    // shifts no support points, a value within it stays bit for bit that of the unsanitized curve
    w.set("noteMin", std::int64_t{60});
    const Curve wide = curveFromPoints({{40, 1.0}, {50, 1.5}, {100, 3.0}}, EvidenceLevel::Source, "test");
    w.set("weight", wide);
    CHECK(sanitizeValues(t, w).empty());
    const Curve& k = w.curve("weight");
    CHECK(k.points == wide.points);
    for (int n = 60; n <= 72; ++n) CHECK(valueAtNote(k, n, Scale::Linear) == valueAtNote(wide, n, Scale::Linear));
    // clamped only outside the table
    w.set("weight", curveFromPoints({{-5, 1.0}, {200, 3.0}}, EvidenceLevel::Source, "test"));
    CHECK(sanitizeValues(t, w).empty());
    CHECK(w.curve("weight").points == std::vector<NoteValue>{{kNoteMin, 1.0}, {kNoteMax, 3.0}});
    // an empty curve gets the default of the table, with origin and sources (34g); sanitizing a second time changes nothing
    Values empty = w;
    Curve without;
    empty.set("weight", without);
    REQUIRE(sanitizeValues(t, empty).empty());
    CHECK(empty.curve("weight").points == std::vector<NoteValue>{{48, 1.0}, {72, 2.0}});
    CHECK(empty.curve("weight").origin == "test");
    const Values once = empty;
    CHECK(sanitizeValues(t, empty).empty());
    CHECK(empty == once);
    // the probe of the reference at the middle of the instrument
    const ToneJob p = referenceProbe(t, w);
    REQUIRE(p.notes.size() == 1);
    CHECK(p.notes.front().note == 66);
    CHECK(referenceProbe(t).notes.front().note == (kNoteMin + kNoteMax) / 2);
    // clamped outside the table; reversed: an error, sanitized to that of the table
    w.set("noteMax", std::int64_t{200});
    CHECK(keyRangeOf(t, w) == std::pair<int, int>{60, kNoteMax});
    w.set("noteMin", std::int64_t{80});
    w.set("noteMax", std::int64_t{70});
    CHECK(keyRangeOf(t, w) == std::pair<int, int>{kNoteMin, kNoteMax});
    const std::vector<std::string> f = sanitizeValues(t, w);
    REQUIRE(f.size() == 1);
    CHECK(f.front().find("reversed") != std::string::npos);

    // the table checks the names
    ParameterTable single = t;
    single.keyRangeTo.clear();
    CHECK_FALSE(checkTable(single).empty());
    ParameterTable noInteger = t;
    noInteger.keyRangeFrom = "weight";
    CHECK_FALSE(checkTable(noInteger).empty());
    ParameterTable inverted = t;
    inverted.values[0].defaultValue = std::int64_t{80};
    CHECK_FALSE(checkTable(inverted).empty());
    ParameterTable outer = t;
    outer.noteMin = 50;
    CHECK_FALSE(checkTable(outer).empty());
}

TEST_CASE("InstrumentCore 34g Tuned values in order (KS2 a)")
{
    ParameterTable t = checkTable();
    t.referenceValue = "outputReference";
    // a second tuned value after `lengthTuned`, without named dependencies: it depends on everything before it
    ParameterSpec second = t.values[5];
    REQUIRE(second.name == "lengthTuned");
    second.name = "windowTuned";
    second.dependsOn.clear();
    t.values.insert(t.values.begin() + 6, second);
    CHECK(checkTable(t).empty());

    Values w = defaults(t);
    const std::string a1 = inputsFingerprint(t, w, "lengthTuned");
    const std::string b1 = inputsFingerprint(t, w, "windowTuned");
    // if the earlier tuned value changes, the later one becomes outdated with it — the earlier one not through the
    // later one
    w.set("lengthTuned", constantCurve(1.5, EvidenceLevel::Calculation, "tuned", 36, 96));
    CHECK(inputsFingerprint(t, w, "lengthTuned") == a1);
    CHECK(inputsFingerprint(t, w, "windowTuned") != b1);
    const std::string b2 = inputsFingerprint(t, w, "windowTuned");
    w.set("windowTuned", constantCurve(0.7, EvidenceLevel::Calculation, "tuned", 36, 96));
    CHECK(inputsFingerprint(t, w, "lengthTuned") == a1);
    CHECK(inputsFingerprint(t, w, "windowTuned") == b2);
    // the reference still does not count
    w.set("outputReference", 3.0);
    CHECK(inputsFingerprint(t, w, "windowTuned") == b2);

    // a dependency on a tuned value only if it stands before it
    ParameterTable named = t;
    named.values[6].dependsOn = {"lengthTuned", "t60"};
    CHECK(checkTable(named).empty());
    ParameterTable later = t;
    later.values[5].dependsOn = {"windowTuned"};
    CHECK_FALSE(checkTable(later).empty());
    ParameterTable self = t;
    self.values[5].dependsOn = {"lengthTuned"};
    CHECK_FALSE(checkTable(self).empty());
}

TEST_CASE("InstrumentCore 34c Factory and normalize")
{
    // the built-in cores are in InstrumentModels (BK1 a, test_InstrumentModels.cpp)
    Factory factory;
    CHECK(factory.registerType(checkType()).empty());
    CHECK_FALSE(factory.registerType(checkType()).empty());  // duplicate
    CoreType without = checkType();
    without.table.core = "other";
    without.create = nullptr;
    CHECK_FALSE(factory.registerType(without).empty());
    CHECK(factory.names() == std::vector<std::string>{"testSine"});
    REQUIRE(factory.type("testSine") != nullptr);
    CHECK(factory.type("testSine")->info.computePath == ComputePath::Note);

    std::vector<std::string> errorText;
    CHECK(factory.create("nope", Values{}, &errorText) == nullptr);
    CHECK(errorText.size() == 1);
    errorText.clear();
    CHECK(factory.create("testSine", Values{}, &errorText) == nullptr);  // every value missing
    CHECK(errorText.size() == checkTable().values.size());

    const Values v = defaults(checkTable());
    const std::shared_ptr<const ToneCore> k = factory.create("testSine", v);
    REQUIRE(k);
    const ToneJob probe = singleNote(66, 440.0, 0, 24000, 24000, 48000.0);
    CHECK(k->tail(probe, 1'000'000) == 48000);
    std::vector<float> tone;
    InnerQuantities innerQuantities;
    innerQuantities.requested = {"envelope", "unknown"};
    k->compute(probe, tone, &innerQuantities);
    CHECK(tone.size() == 24000);
    REQUIRE(innerQuantities.result.size() == 1);
    CHECK(innerQuantities.result[0].values.front() == doctest::Approx(kRawAmplitude));

    // normalize finds the reference at which the peak is 0.5 (raw just below 2: the first peak lies after the decay
    // of a quarter of an oscillation)
    const double reference = normalize(factory, "testSine", v, "outputReference", probe, 2);
    CHECK(reference == doctest::Approx(kRawAmplitude / kNormPeak).epsilon(0.01));
    Values with = v;
    with.set("outputReference", reference);
    factory.create("testSine", with)->compute(probe, tone);
    double peak = 0.0;
    for (const float x : tone) peak = std::max(peak, static_cast<double>(std::abs(x)));
    CHECK(peak == doctest::Approx(kNormPeak).epsilon(1e-6));
    errorText.clear();
    CHECK(normalize(factory, "testSine", v, "waveform", probe, 1, &errorText) == 0.0);
    CHECK(errorText.size() == 1);
}

// --- 34k-7b: string and fret, the body at the bridge, the force per bridge point -----------------------------------------

namespace
{
/// A small bridge: three modes, two bridge points, a statistical part.
Bridge checkBridge()
{
    Bridge s;
    s.modes = {{100.0, 0.02, 0.0}, {250.0, 0.015, 30.0}, {400.0, 0.01, -90.0}};
    s.points = {{40, {0.5, -0.2, 0.1}, 0.3}, {45, {0.4, 0.3, -0.05}, 0.25}};
    s.density = {5000.0, 20000.0, 0.02, 1e-6};
    return s;
}

/// A core that reads the bridge: per note a force at the bridge point of its key, as large as the shape value of the
/// first mode.
class BridgeCore final : public ToneCore
{
public:
    [[nodiscard]] Frames tail(const ToneJob&, Frames) const override { return 0; }
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities*) const override
    {
        tone.assign(static_cast<std::size_t>(job.frames), 0.0f);
    }
    void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities*) const override
    {
        forces.clear();
        for (const ChainNote& n : job.notes)
        {
            const Bridge::Point* p = job.bridge ? job.bridge->pointFor(n.note) : nullptr;
            if (p == nullptr) continue;
            forces.push_back(BridgeForce{p->key, std::vector<float>(static_cast<std::size_t>(job.frames),
                                                                    static_cast<float>(p->shape.front()))});
        }
    }
};
}  // namespace

TEST_CASE("InstrumentCore 34k-7b String and fret in the note (ZK2 a)")
{
    ToneJob a = singleNote(52, 164.8, 0, 4800, 9600, 48000.0);
    REQUIRE(a.notes.size() == 1);
    CHECK(a.notes[0].stringIndex == -1);  // not specified
    CHECK(a.notes[0].fret == -1);
    CHECK(a.bridge == nullptr);
    CHECK(checkJob(a).empty());

    a.notes[0].stringIndex = 4;
    a.notes[0].fret = 0;  // empty
    CHECK(checkJob(a).empty());
    a.notes[0].fret = 7;
    CHECK(checkJob(a).empty());
    ChainNote b = a.notes[0];
    CHECK(b == a.notes[0]);
    b.fret = 8;
    CHECK_FALSE(b == a.notes[0]);  // the fret is part of the comparison

    a.notes[0].stringIndex = -1;  // fret without a string
    CHECK(checkJob(a).size() == 1);
    a.notes[0].stringIndex = -2;
    a.notes[0].fret = -3;
    CHECK(checkJob(a).size() == 2);
}

TEST_CASE("InstrumentCore 34k-8c Slur of the note and path of the hand (ZG3 b)")
{
    // the slur: new if not specified; slurred only from the second note on
    ToneJob a = singleNote(64, 329.6, 0, 4800, 9600, 48000.0);
    CHECK(a.notes[0].slur == Slur::New);
    a.notes.push_back(ChainNote{4800, 9600, 66, 370.0, Slur::Slide});
    CHECK(checkJob(a).empty());
    a.notes[1].slur = Slur::Legato;
    CHECK(checkJob(a).empty());
    a.notes[0].slur = Slur::Legato;  // the first cannot be slurred
    CHECK(checkJob(a).size() == 1);
    a.notes[0].slur = Slur::New;
    a.notes[1].slur = Slur::Soft;  // since 0.23.0 (34m-10h-2, BH1 a)
    CHECK(checkJob(a).empty());
    a.notes[0].slur = static_cast<Slur>(4);  // unknown
    CHECK(checkJob(a).size() == 1);
    CHECK(std::string(lane::kBend) == "bend");
    // since 0.22.0 (34m-10h-1) the note's own velocity level: that of the job if not specified, otherwise within the
    // range of the velocity level
    a = singleNote(64, 329.6, -6, 4800, 9600, 48000.0);
    CHECK_FALSE(a.notes[0].velocityLevel.has_value());
    ChainNote louder = a.notes[0];
    louder.velocityLevel = 0;
    CHECK_FALSE(louder == a.notes[0]);
    a.notes[0].velocityLevel = -40;
    CHECK(checkJob(a).empty());
    a.notes[0].velocityLevel = 1;
    CHECK(checkJob(a).size() == 1);
    a.notes[0].velocityLevel = -41;
    CHECK(checkJob(a).size() == 1);

    // the path of the hand (from the app, stage 25c): Legato jumps at the frame, Slide glides 20 ms per semitone, in
    // steps with frets
    const double rate = 48000.0;
    const HandPath legato(rate, 60, {HandChange{4800, 62, false}}, {}, false, 20.0);
    CHECK(legato.toneAt(4799) == 60.0);
    CHECK(legato.toneAt(4800) == 62.0);
    CHECK_FALSE(legato.isFixed());
    const HandPath slide(rate, 60, {HandChange{4800, 62, true}}, {}, false, 20.0);
    REQUIRE(slide.sections().size() == 1);
    CHECK(slide.sections()[0].start == 4800 - 1920);  // 2 semitones · 20 ms
    CHECK(slide.toneAt(4800 - 1920 + 100) == 60.0);     // held on the fret (43 %)
    CHECK(slide.toneAt(4800) == 62.0);
    const HandPath smooth(rate, 60, {HandChange{4800, 62, true}}, {}, true, 20.0);
    CHECK(smooth.toneAt(4800 - 960) == doctest::Approx(61.0));  // linear without frets
    CHECK(HandPath(rate, 60, {HandChange{9600, 62, true}}, {}, false, 1000.0).sections()[0].start == 9600 - 2 * 2880);  // to 60 ms
    // bend and vibrato
    HandPath bend(rate, 60, {}, {{0, 0.0}, {4800, 2.0}}, false, 20.0);
    CHECK(bend.bendAt(2400) == doctest::Approx(1.0));
    CHECK(bend.semitonesAt(4800) == doctest::Approx(2.0));
    CHECK(bend.ratio(4800) == doctest::Approx(std::exp2(2.0 / 12.0)));
    bend.setLanes(rate, {}, {{0, 50.0}}, 5.0, 0.0);
    CHECK(bend.drivesVibrato());
    CHECK(bend.laneAt(2400) == doctest::Approx(0.5 * std::sin(2.0 * std::numbers::pi * 5.0 * 2400.0 / rate)));
    CHECK(HandPath(rate, 60, {}, {}, false, 20.0).isFixed());
}

TEST_CASE("InstrumentCore 34k-8b Articulation of the note and string set of the core (ZG2 a)")
{
    // not specified: Down, not damped, plucked, partial 1 — as up to 0.11.0
    ToneJob a = singleNote(52, 164.8, 0, 4800, 9600, 48000.0);
    REQUIRE(a.notes.size() == 1);
    CHECK(a.notes[0].direction == StrokeDirection::Down);
    CHECK_FALSE(a.notes[0].damped);
    CHECK_FALSE(a.notes[0].tapped);
    CHECK(a.notes[0].partial == 1);
    CHECK(checkJob(a).empty());

    // every field is part of the comparison
    ChainNote b = a.notes[0];
    b.direction = StrokeDirection::Up;
    CHECK_FALSE(b == a.notes[0]);
    b = a.notes[0];
    b.damped = true;
    CHECK_FALSE(b == a.notes[0]);
    b = a.notes[0];
    b.tapped = true;
    CHECK_FALSE(b == a.notes[0]);
    b = a.notes[0];
    b.partial = 2;
    CHECK_FALSE(b == a.notes[0]);

    // valid: Up, damped, tapped, partial up to the limit
    a.notes[0].direction = StrokeDirection::Up;
    a.notes[0].damped = true;
    a.notes[0].tapped = true;
    a.notes[0].partial = kFlageoletPartialMax;
    CHECK(checkJob(a).empty());
    // invalid: partial below 1 and above the limit, an unknown direction
    a.notes[0].partial = 0;
    CHECK(checkJob(a).size() == 1);
    a.notes[0].partial = kFlageoletPartialMax + 1;
    a.notes[0].bowStyle = static_cast<BowStyle>(5);
    CHECK_FALSE(checkJob(a).empty());
    a.notes[0].bowStyle = BowStyle::Arco;
    {
        // 36-8b: only arco notes are bound
        ToneJob bound = singleNote(60, 261.6, 0, 100, 200, 48000.0);
        CHECK(bound.notes[0].bowStyle == BowStyle::Arco);
        ChainNote second = bound.notes[0];
        second.start = 100, second.end = 200, second.slur = Slur::Legato;
        bound.notes.push_back(second);
        CHECK(checkJob(bound).empty());
        bound.notes[0].bowStyle = BowStyle::Spiccato;
        CHECK_FALSE(checkJob(bound).empty());
        bound.notes[1].slur = Slur::New;
        CHECK(checkJob(bound).empty());
    }
    a.notes[0].direction = static_cast<StrokeDirection>(2);
    CHECK(checkJob(a).size() == 2);

    // the string set: info and `stringSetFrom` belong together
    CHECK_FALSE(CoreStringSet{}.isStringSet());
    CoreType without = checkType();
    CHECK_FALSE(without.info.stringSet);
    CHECK_FALSE(without.stringSetFrom);
    CoreType announced = checkType();
    announced.info.stringSet = true;  // without a function
    CHECK(Factory{}.registerType(announced).size() == 1);
    CoreType muted = checkType();
    muted.stringSetFrom = [](const Values&) { return CoreStringSet{}; };  // function without info
    CHECK(Factory{}.registerType(muted).size() == 1);
    CoreType with = checkType();
    with.info.stringSet = true;
    with.stringSetFrom = [](const Values&) { return CoreStringSet{{40, 45, 50}, 0.65, 19, false}; };
    Factory factory;
    REQUIRE(factory.registerType(with).empty());
    const CoreStringSet s = factory.type("testSine")->stringSetFrom(defaults(checkTable()));
    CHECK(s.isStringSet());
    CHECK(s.openStrings == std::vector<int>{40, 45, 50});
    CHECK(s.scaleLength == 0.65);
    CHECK(s.frets == 19);
    CHECK_FALSE(s.fretless);
}

TEST_CASE("InstrumentCore 34k-7b The body at the bridge")
{
    const Bridge s = checkBridge();
    CHECK(checkBridge(s).empty());
    REQUIRE(s.pointFor(45) != nullptr);
    CHECK(s.pointFor(45)->shape[1] == 0.3);
    CHECK(s.pointFor(44) == nullptr);  // looked up exactly, no nearest point (KQ22 a)

    // the density only within the band
    CHECK(s.density.at(4999.0) == 0.0);
    CHECK(s.density.at(5000.0) == 0.02);
    CHECK(s.density.at(15000.0) == doctest::Approx(0.02 + 1e-6 * 10000.0));
    CHECK(s.density.at(20000.0) == 0.0);
    CHECK(Bridge::Density{}.at(1000.0) == 0.0);  // none

    Bridge wrong = s;
    wrong.modes[0].hz = 0.0;              // frequency
    wrong.modes[1].loss = -0.1;        // loss
    wrong.modes[2].angleDegrees = 91.0;     // angle
    wrong.modes[2].hz = 90.0;             // not ascending
    wrong.points[1].key = 40;           // duplicate
    wrong.points[0].shape.pop_back();      // too few shape values
    wrong.points[1].spread = -1.0;      // scattering
    wrong.density.toHz = 1000.0;          // band empty
    CHECK(checkBridge(wrong).size() == 8);

    // S304 (RG1 a): the same key on a second bridge is a point of its own; on the same bridge it stays a duplicate
    Bridge two = s;
    two.points.push_back({45, {0.1, 0.2, 0.3}, 0.2, 1});
    CHECK(checkBridge(two).empty());
    REQUIRE(two.pointFor(45, 1) != nullptr);
    CHECK(two.pointFor(45, 1)->shape[1] == 0.2);
    CHECK(two.pointFor(45)->shape[1] == 0.3);
    CHECK(two.pointFor(40, 1) == nullptr);
    two.points.push_back({45, {0.1, 0.2, 0.3}, 0.2, 1});
    CHECK(checkBridge(two).size() == 1);

    // in the job with "bridge: " in front
    ToneJob a = singleNote(40, 82.4, 0, 4800, 9600, 48000.0);
    a.bridge = std::make_shared<const Bridge>(s);
    CHECK(checkJob(a).empty());
    a.bridge = std::make_shared<const Bridge>(wrong);
    const std::vector<std::string> f = checkJob(a);
    REQUIRE(f.size() == 8);
    for (const std::string& t : f) CHECK(t.rfind("bridge: ", 0) == 0);
}

TEST_CASE("InstrumentCore 34k-7b Force per bridge point")
{
    // the default: a core without a bridge returns the finished tone as one force without a bridge point, bit for bit
    // like `compute`
    Factory factory;
    REQUIRE(factory.registerType(checkType()).empty());
    CHECK_FALSE(factory.type("testSine")->info.bridgeInJob);
    const std::shared_ptr<const ToneCore> k = factory.create("testSine", defaults(checkTable()));
    REQUIRE(k);
    ToneJob probe = singleNote(66, 440.0, -6, 24000, 24000, 48000.0);
    std::vector<float> tone;
    k->compute(probe, tone);
    std::vector<BridgeForce> forces{BridgeForce{7, {1.0f}}, BridgeForce{}};  // is replaced
    InnerQuantities innerQuantities;
    innerQuantities.requested = {"envelope"};
    k->computeAtBridge(probe, forces, &innerQuantities);
    REQUIRE(forces.size() == 1);
    CHECK(forces[0].key == -1);
    CHECK(forces[0].force == tone);
    CHECK(innerQuantities.result.size() == 1);  // inner quantities pass through

    // a bridge in the job changes nothing in a core that does not read it
    probe.bridge = std::make_shared<const Bridge>(checkBridge());
    k->computeAtBridge(probe, forces);
    REQUIRE(forces.size() == 1);
    CHECK(forces[0].force == tone);

    // a core with a bridge: per note the force at its bridge point; a key without a point yields none
    const BridgeCore bridgeCore;
    const ToneCore& sk = bridgeCore;  // through the interface, the way the app calls it
    ToneJob two = singleNote(40, 82.4, 0, 480, 960, 48000.0);
    two.notes.push_back(ChainNote{0, 480, 45, 110.0, Slur::New});
    two.notes.push_back(ChainNote{0, 480, 50, 146.8, Slur::New});
    two.bridge = std::make_shared<const Bridge>(checkBridge());
    CHECK(checkJob(two).empty());
    sk.computeAtBridge(two, forces);
    REQUIRE(forces.size() == 2);
    CHECK(forces[0].key == 40);
    CHECK(forces[1].key == 45);
    CHECK(forces[1].force.size() == 960);
    CHECK(forces[1].force.front() == 0.4f);
}

TEST_CASE("InstrumentCore 34k-7e Resampler of the rate (RU1 a)")
{
    using lumi::core_models::resample;
    using lumi::core_models::resampledFrames;
    CHECK(resampledFrames(48000, 48000, 44100) == 44100u);
    CHECK(resampledFrames(1, 48000, 44100) == 1u);
    CHECK(resampledFrames(0, 48000, 44100) == 0u);
    CHECK(resample(std::vector<float>{}, 2, 48000, 44100).empty());
    const std::vector<float> same{0.5f, -0.25f, 0.125f, 1.0f};
    CHECK(resample(same, 2, 48000, 48000) == same);
    CHECK_THROWS_AS(resample(same, 0, 48000, 44100), std::invalid_argument);
    CHECK_THROWS_AS(resample(same, 3, 48000, 44100), std::invalid_argument);
    CHECK_THROWS_AS(resample(same, 2, 0, 44100), std::invalid_argument);

    // a sine arrives with magnitude and phase at the same time; two channels separately. Compared in the settled part
    constexpr double kPi2 = 2.0 * 3.14159265358979323846;
    const auto sine = [&](double hz, int rate, std::size_t n) {
        std::vector<float> x(2 * n);
        for (std::size_t i = 0; i < n; ++i)
        {
            x[2 * i] = static_cast<float>(0.5 * std::sin(kPi2 * hz * static_cast<double>(i) / rate));
            x[2 * i + 1] = static_cast<float>(0.25 * std::cos(kPi2 * hz * static_cast<double>(i) / rate));
        }
        return x;
    };
    const auto errorDb = [&](double hz, int from, int to) {
        const std::vector<float> y = resample(sine(hz, from, static_cast<std::size_t>(from)), 2, from, to);
        const std::vector<float> target = sine(hz, to, static_cast<std::size_t>(to));
        REQUIRE(y.size() == target.size());
        double f = 0.0;
        for (std::size_t i = static_cast<std::size_t>(to) / 4; i < y.size() - static_cast<std::size_t>(to) / 4; ++i)
            f = std::max(f, std::abs(static_cast<double>(y[i]) - static_cast<double>(target[i])));
        return 20.0 * std::log10(f / 0.5 + 1e-30);
    };
    double worst = -1e300;
    for (const double hz : {20.0, 997.0, 10000.0, 19900.0})
        for (const auto& [from, to] : {std::pair{48000, 44100}, std::pair{48000, 96000}, std::pair{48000, 192000}, std::pair{48000, 88200}})
        {
            CAPTURE(hz);
            CAPTURE(to);
            const double db = errorDb(hz, from, to);
            CHECK(db <= -120.0);
            worst = std::max(worst, db);
        }
    for (const double hz : {100.0, 9000.0}) CHECK(errorDb(hz, 48000, 22050) <= -120.0);
    // nothing arrives above the stop band: at 44.1 kHz, 23 kHz would be mirrored to 21.1 kHz
    double rest = 0.0;
    const std::vector<float> top = resample(sine(23000.0, 48000, 48000), 2, 48000, 44100);
    for (std::size_t i = top.size() / 4; i < 3 * top.size() / 4; ++i) rest = std::max(rest, std::abs(static_cast<double>(top[i])));
    CHECK(20.0 * std::log10(rest / 0.5) <= -120.0);
    MESSAGE("largest error in the passband " << worst << " dB, remainder of 23 kHz " << 20.0 * std::log10(rest / 0.5) << " dB");
}

TEST_CASE("InstrumentCore 34k-7d Tuned list (ZK1 a)")
{
    // the table of the round-trip filter is a list that a tool tunes: here one entry per key with one number
    ParameterTable t = checkTable();
    ParameterSpec table;
    table.name = "loopTable";
    table.title = table.name;
    table.group = "Tone";
    table.kind = ValueKind::List;
    table.rendering = Rendering::Dialog;
    table.fields.push_back(numberSpec("radius", "", 0.0, 1.0, 0.5));
    table.entriesMin = 1;
    table.entriesMax = 200;
    table.defaultValue = List{};  // empty by default like a tuned curve
    table.tuned = true;
    table.dependsOn = {"t60"};
    t.values.push_back(table);
    CHECK(checkTable(t).empty());

    // empty is an error when sanitizing (IK2-11 a), one entry is enough
    Values w = defaults(t);
    std::vector<std::string> errorText = sanitizeValues(t, w);
    REQUIRE(errorText.size() == 1);
    CHECK(errorText.front() == "loopTable: tuned value empty");
    Values entry;
    entry.set("radius", 0.9);
    w.set("loopTable", List{{entry}});
    CHECK(sanitizeValues(t, w).empty());

    // fingerprint and guard as for a curve: outdated until remembered, then again on an input
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned", "loopTable"});
    w.rememberFingerprint("lengthTuned", inputsFingerprint(t, w, "lengthTuned"));
    w.rememberFingerprint("loopTable", inputsFingerprint(t, w, "loopTable"));
    CHECK(inputsFingerprint(t, w, "loopTable").size() == 64);
    CHECK(staleTunedValues(t, w).empty());
    w.set("t60", 1.5);
    CHECK(staleTunedValues(t, w) == std::vector<std::string>{"lengthTuned", "loopTable"});
    // the list itself does not count toward its fingerprint (it is the result), but it does count toward the text
    const std::string previous = inputsFingerprint(t, w, "loopTable");
    entry.set("radius", 0.8);
    w.set("loopTable", List{{entry}});
    CHECK(inputsFingerprint(t, w, "loopTable") == previous);
    CHECK(valueAsText(*w.find("loopTable")) == "l1[{radius:d" + std::string("3fe999999999999a") + ";}]");

    // a tuned list may also carry a default
    ParameterTable withDefault = t;
    withDefault.values.back().defaultValue = List{{entry}};
    CHECK(checkTable(withDefault).empty());
    // nothing is tuned in the fields of a list
    ParameterTable inner = t;
    inner.values.back().fields.front().tuned = true;
    const std::vector<std::string> fi = checkTable(inner);
    CHECK(std::find(fi.begin(), fi.end(), "loopTable.radius: tuning inside a list") != fi.end());
    // a tuned number stays an error
    ParameterTable number = checkTable();
    for (ParameterSpec& a : number.values)
        if (a.name == "t60") a.tuned = true;
    const std::vector<std::string> fz = checkTable(number);
    CHECK(std::find(fz.begin(), fz.end(), "t60: a tuned value must be a curve or a list") != fz.end());
}
