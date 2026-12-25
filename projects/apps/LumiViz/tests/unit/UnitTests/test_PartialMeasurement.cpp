/**
 ****************************************************************************************
 * @file   test_PartialMeasurement.cpp
 * @brief  Loop, stage 31d-2: the partial measurement on synthetic signals
 *         (docs/audio/Spielweisen_Konzept.md §4.1, decisions by Patrik S151: UF3 a, IK1)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without a Qt application. Every signal is built from known partials
 * (frequency, amplitude, decay per stage), with silence before the onset and soft noise;
 * the measurement must find the quantities again:
 *
 * - Onset, f0 and B in the bass and in the treble, every partial at its position.
 * - Two stages (two straight lines with a kink in dB) and one stage (no kink invented).
 * - Beating of two detuned strings; one string alone does not beat.
 * - Brightness at the start (level per partial) and `highDecay` as in the model.
 * - The noise limits the measured range.
 * - 31d-3: level at the start, third-octave bands, direct sound (a knock before the tone), phantom partials
 *   at 2·f(n/2) with a known distance; a fade at the end is cut off; a short early
 *   stage is detected; a partial in the noise gets no decay time (findings S152 on
 *   Salamander).
 * - 31d-7: the depth of the dips per period of the beating (TB1 a) against two modes with a known
 *   ratio.
 * - 31d-7 B (7.5.1, S155): the Schroeder curve on the grid against the computed curve (one stage,
 *   two stages, floor with and without subtraction, common end) and the autocovariance of the residual of a beating.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"  // HU2 a: `envelopeTimes`, `measureChannel` (includes
                                                        // PartialMeasurement.hpp)
#include "InstrumentMeasure/PartialMeasurement.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <numbers>
#include <utility>
#include <vector>

using namespace lumi::measure;

namespace
{

constexpr int kRate = 48000;

struct Component
{
    double frequency = 0.0;
    double amplitude = 1.0;
    double t60Early = 10.0;
    double t60Late = 10.0;
    double kinkS = 1e9;  ///< from here on (after the onset) the component falls with `t60Late`
};

/// The sum of the components from `onsetS`, silence before that; plus noise uniformly distributed in
/// ±`whiteNoise` (SplitMix64, the same on every computer).
std::vector<double> create(const std::vector<Component>& components, double durationS, double onsetS, double whiteNoise)
{
    const auto n = static_cast<std::size_t>(durationS * kRate);
    const auto onset = static_cast<std::size_t>(onsetS * kRate);
    std::vector<double> x(n, 0.0);
    double phase = 0.0;
    for (const Component& k : components)
    {
        phase += 0.7;  // the partials do not all start with the same phase
        const auto kink = onset + static_cast<std::size_t>(std::min(k.kinkS, durationS) * kRate);
        const double w = 2.0 * std::numbers::pi * k.frequency / kRate;
        const std::complex<double> early = std::exp(std::complex<double>(-std::log(1000.0) / (k.t60Early * kRate), w));
        const std::complex<double> late = std::exp(std::complex<double>(-std::log(1000.0) / (k.t60Late * kRate), w));
        std::complex<double> z = std::polar(k.amplitude, phase);
        for (std::size_t i = onset; i < n; ++i)
        {
            x[i] += z.imag();
            z *= i < kink ? early : late;
        }
    }
    std::uint64_t seed = 31;
    for (double& v : x)
    {
        seed += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = seed;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        z ^= z >> 31;
        v += whiteNoise * (static_cast<double>(z >> 11) / 9007199254740992.0 * 2.0 - 1.0);
    }
    return x;
}

double partialFrequency(double f0, double b, int k)
{
    return k * f0 * std::sqrt(1.0 + b * k * k);
}

/// Two modes per partial (N1 a): the fast one with `t60Early`, the slow one `distanceDb` softer with `t60Late` and
/// `distanceHz` higher — the sum falls in two stages and almost cancels itself at the transition.
std::vector<Component> twoModes(double f0, double b, int partials, double t60Early, double t60Late, double distanceDb,
                                  double distanceHz)
{
    std::vector<Component> k;
    for (int i = 1; i <= partials && partialFrequency(f0, b, i) < 0.45 * kRate; ++i)
    {
        const double f = partialFrequency(f0, b, i);
        k.push_back({f, 0.3 / i, t60Early, t60Early});
        k.push_back({f + distanceHz, 0.3 / i * std::pow(10.0, distanceDb / 20.0), t60Late, t60Late});
    }
    return k;
}

/// Partials 1/k loud with the same decay time.
std::vector<Component> stringIndex(double f0, double b, int partials, double t60)
{
    std::vector<Component> k;
    for (int i = 1; i <= partials && partialFrequency(f0, b, i) < 0.45 * kRate; ++i)
        k.push_back({partialFrequency(f0, b, i), 0.3 / i, t60, t60});
    return k;
}

}  // namespace

TEST_CASE("Loop partial measurement HU2 Envelope forward: first stage; kink; whole tone")
{
    // HU2 a (S159): the Schroeder two-line search was unsteady on Salamander per channel (C4, partial 1: 1.2–3.7 s
    // instead of 2.5 s); the straight line over the first 0.5 s after the peak is the first stage as it is heard, plus the
    // level at the kink below the peak and the whole tone from its peak to −20/−30/−40 dB
    SUBCASE("two stages as at C4: early 2.5 s; late 36 s; the late one 20 dB softer")
    {
        // the slow mode keeps the line of the first 0.5 s flatter (at −12 dB of the fast one it is at −20):
        // 2.5 s become about 2.6 s — hence 15 %
        const std::vector<Component> k = twoModes(261.6, 3e-4, 6, 2.5, 36.0, -20.0, 1.5);
        const Result e = measureTone(create(k, 12.0, 0.1, 1e-6), kRate, 261.6, lumi::core_models::fft());
        REQUIRE(e.detected);
        int kinks = 0;
        for (int n = 1; n <= 3; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->forward.detected);
            CHECK(t->forward.toS == doctest::Approx(0.51).epsilon(0.05));
            CHECK(t->forward.t60 == doctest::Approx(2.5).epsilon(0.15).scale(0.0));
            if (t->decay.twoStage)
            {
                // the depth of the kink: the energy from the kink on against the whole — here the slow mode lies 20 dB
                // below the fast one, its energy (T60 36 against 2.5 s) about 8 dB below it at the start of the range
                CHECK(t->forward.kinkDetected);
                CHECK(t->forward.kinkDepthDb < -4.0);
                CHECK(t->forward.kinkDepthDb > -16.0);
                ++kinks;
            }
        }
        CHECK(kinks >= 2);
    }
    SUBCASE("one stage 4 s: forward 4 s; no kink; the whole tone from the peak to -20/-30/-40 dB")
    {
        const std::vector<double> tone = create(stringIndex(110.0, 1e-4, 12, 4.0), 6.0, 0.1, 1e-6);
        const Result e = measureTone(tone, kRate, 110.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 6; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->forward.detected);
            CHECK(t->forward.t60 == doctest::Approx(4.0).epsilon(0.05).scale(0.0));
            CHECK_FALSE(t->forward.kinkDetected);
        }
        const std::array<double, 3> z = envelopeTimes(tone, kRate);
        CHECK(z[0] == doctest::Approx(4.0 * 20.0 / 60.0).epsilon(0.1));
        CHECK(z[1] == doctest::Approx(4.0 * 30.0 / 60.0).epsilon(0.1));
        CHECK(z[2] == doctest::Approx(4.0 * 40.0 / 60.0).epsilon(0.1));
        const ChannelMeasurement m = measureChannel(tone, kRate, 110.0, lumi::core_models::fft(), false);
        REQUIRE(m.detected);
        CHECK(m.envelopeS == z);
        REQUIRE(m.partial(1) != nullptr);
        CHECK(m.partial(1)->forward.t60 == doctest::Approx(4.0).epsilon(0.05).scale(0.0));
    }
    SUBCASE("a short tone: where it does not fall to -40 dB there is 0")
    {
        const std::vector<double> tone = create(stringIndex(440.0, 1e-4, 6, 4.0), 1.5, 0.1, 1e-6);
        const std::array<double, 3> z = envelopeTimes(tone, kRate);
        CHECK(z[0] == doctest::Approx(4.0 * 20.0 / 60.0).epsilon(0.1));
        CHECK(z[1] == 0.0);
        CHECK(z[2] == 0.0);
    }
}

TEST_CASE("Loop partial measurement 31d-2 Onset; f0 and B")
{
    const struct
    {
        double f0;
        double b;
        int partials;
    } cases[] = {{55.0, 2e-4, 40}, {261.6, 4e-4, 30}, {1046.5, 1.5e-3, 18}};
    for (const auto& testCase : cases)
    {
        CAPTURE(testCase.f0);
        const std::vector<Component> parts = stringIndex(testCase.f0, testCase.b, testCase.partials, 10.0);
        const std::vector<double> tone = create(parts, 4.0, 0.2, 1e-6);
        const Result e = measureTone(tone, kRate, testCase.f0 * std::sqrt(1.0 + testCase.b), lumi::core_models::fft());
        REQUIRE(e.detected);
        MESSAGE("f0 " << testCase.f0 << ": measured f0 " << e.f0 << ", B " << e.b << " ± " << e.bError << ", "
                      << e.partials.size() << " partials, onset " << e.onsetS << " s");
        CHECK(std::abs(e.onsetS - 0.2) < 0.001);
        CHECK(e.f0 == doctest::Approx(testCase.f0).epsilon(1e-4).scale(0.0));
        CHECK(e.b == doctest::Approx(testCase.b).epsilon(0.01).scale(0.0));
        CHECK(e.bError < 0.01 * testCase.b);
        CHECK(e.partials.size() == parts.size());  // each one below 0.45·fs
        for (const Partial& t : e.partials)
        {
            CAPTURE(t.k);
            CHECK(t.frequency == doctest::Approx(partialFrequency(testCase.f0, testCase.b, t.k)).epsilon(1e-4).scale(0.0));
        }
    }
}

TEST_CASE("Loop partial measurement 31d-3 A foreign peak beside a weak partial")
{
    // as on the computed C2 (finding S152): partial 2 softer by 30 dB, 9 % below it a resonance as loud
    // as it would otherwise be — it must not tip B
    const double f0 = 65.406;
    const double b = 1.5e-4;
    std::vector<Component> k = stringIndex(f0, b, 20, 10.0);
    k[1].amplitude *= 0.03;
    k.push_back({0.908 * partialFrequency(f0, b, 2), 0.15, 10.0, 10.0});
    const Result e = measureTone(create(k, 4.0, 0.1, 1e-6), kRate, f0 * std::sqrt(1.0 + b), lumi::core_models::fft());
    REQUIRE(e.detected);
    MESSAGE("B measured " << e.b << ", " << e.partials.size() << " partials");
    CHECK(e.b == doctest::Approx(b).epsilon(0.01).scale(0.0));
    CHECK(e.f0 == doctest::Approx(f0).epsilon(1e-4).scale(0.0));
    if (const Partial* t = e.partial(2)) CHECK(t->frequency == doctest::Approx(partialFrequency(f0, b, 2)).epsilon(1e-3).scale(0.0));
    CHECK(e.partials.size() >= 18);

    // as in the right channel on the computed C2: a mode at 0.927·f1, stronger than the weak partial 1 —
    // together with partial 2 it would give B = 0.067 and a wrong series
    std::vector<Component> r = stringIndex(f0, b, 20, 10.0);
    r[0].amplitude *= 0.03;
    r.push_back({0.927 * partialFrequency(f0, b, 1), 0.3, 10.0, 10.0});
    const Result right = measureTone(create(r, 4.0, 0.1, 1e-6), kRate, f0 * std::sqrt(1.0 + b), lumi::core_models::fft());
    REQUIRE(right.detected);
    MESSAGE("with a mode below partial 1: B " << right.b << ", " << right.partials.size() << " partials");
    CHECK(right.b == doctest::Approx(b).epsilon(0.01).scale(0.0));
    if (const Partial* t = right.partial(1)) CHECK(t->frequency == doctest::Approx(partialFrequency(f0, b, 1)).epsilon(1e-3).scale(0.0));
    CHECK(right.partials.size() >= 18);
}

TEST_CASE("Loop partial measurement 31d-2 Two stages and one")
{
    // two stages as on the grand piano (Weinreich) and in the model: two modes per partial with different frequencies, the
    // fast one loud, the slow one soft — where they are equally loud, they almost cancel in the rhythm of the beating
    // (finding S152, N1 a). The modes are so far apart that they beat several times per decay time: otherwise
    // their mixed term does not average out, and there are no two separate decay times to measure
    SUBCASE("two stages: early 3 s; late 12 s; the late one 30 dB softer; cancellations at the transition")
    {
        const Result e = measureTone(create(twoModes(110.0, 1e-4, 12, 3.0, 12.0, -30.0, 2.0), 8.0, 0.1, 1e-6), kRate, 110.0,
                                lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 8; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CHECK(t->decay.twoStage);
            CHECK(t->decay.t60Early == doctest::Approx(3.0).epsilon(0.05).scale(0.0));
            CHECK(t->decay.t60Late == doctest::Approx(12.0).epsilon(0.05).scale(0.0));
        }
    }
    SUBCASE("short early stage as in Salamander: early 2 s; late 30 s; the late one 35 dB softer")
    {
        const std::vector<Component> k = twoModes(261.6, 3e-4, 6, 2.0, 30.0, -35.0, 1.5);
        const Result e = measureTone(create(k, 12.0, 0.1, 1e-6), kRate, 261.6, lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 4; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CHECK(t->decay.twoStage);
            CHECK(t->decay.t60Early == doctest::Approx(2.0).epsilon(0.05).scale(0.0));
            CHECK(t->decay.t60Late == doctest::Approx(30.0).epsilon(0.05).scale(0.0));
        }
    }
    // S203 (report 16 of the research workbench, case D): with a flat kink two independent lines estimate the early
    // stage too flat (there 40 → 26 dB/s). The late stage lies only 20 dB below the early one here, so the kink is at
    // −20 dB. With two lines this code measured T60 early 1.795 instead of 1.5 s (+20 %) and 0.438 instead of 0.4 s
    // (+10 %); since KQ32 a the decay times come from two components with a floor
    SUBCASE("flat kink: early 40 dB/s; late 4 dB/s; the late one 20 dB softer (kink after 0.56 s)")
    {
        // 10 Hz apart: up to the kink (0.56 s) the modes beat 5.6 times — with 2 Hz only once, then two
        // decay times fundamentally cannot be separated (the fit to an exact envelope then gives 1.57 instead of
        // 1.5 s, with 10 Hz 1.502 s; S203, probe in Python)
        const Result e = measureTone(create(twoModes(220.0, 0.0, 8, 1.5, 15.0, -20.0, 10.0), 8.0, 0.1, 1e-6), kRate, 220.0,
                                lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 6; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CAPTURE(t->decay.t60Early);
            CAPTURE(t->decay.t60Late);
            CHECK(t->decay.twoStage);
            CHECK(t->decay.t60Early == doctest::Approx(1.5).epsilon(0.05).scale(0.0));
            CHECK(t->decay.t60Late == doctest::Approx(15.0).epsilon(0.05).scale(0.0));
        }
    }
    SUBCASE("flat kink as the harp in the treble: early 150 dB/s; late 20 dB/s; the late one 20 dB softer")
    {
        const Result e = measureTone(create(twoModes(988.0, 0.0, 6, 0.4, 3.0, -20.0, 25.0), 4.0, 0.1, 1e-6), kRate, 988.0,
                                lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 4; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CAPTURE(t->decay.t60Early);
            CAPTURE(t->decay.t60Late);
            CHECK(t->decay.twoStage);
            CHECK(t->decay.t60Early == doctest::Approx(0.4).epsilon(0.05).scale(0.0));
            CHECK(t->decay.t60Late == doctest::Approx(3.0).epsilon(0.05).scale(0.0));
        }
    }
    SUBCASE("a partial that does not fall by 10 dB has no decay time")
    {
        // like partial 1 of A0 on Salamander, which fluctuates in the noise: soft and almost without falloff
        std::vector<Component> k = stringIndex(110.0, 0.0, 6, 10.0);
        k[0].amplitude = 4e-5;
        k[0].t60Early = k[0].t60Late = 100.0;
        const Result e = measureTone(create(k, 4.0, 0.1, 2e-5), kRate, 110.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        if (const Partial* t = e.partial(1)) CHECK_FALSE(t->decay.detected);
        REQUIRE(e.partial(2) != nullptr);
        CHECK(e.partial(2)->decay.detected);
    }
    SUBCASE("deep beating without a second stage: two equally loud modes with 4 s that are 0.5 Hz apart")
    {
        // the dips go down to complete cancellation — the decay time stays 4 s, no second stage
        std::vector<Component> k = stringIndex(220.0, 0.0, 8, 4.0);
        for (const Component& c : stringIndex(220.0, 0.0, 8, 4.0)) k.push_back({c.frequency + 0.5, c.amplitude, 4.0, 4.0});
        const Result e = measureTone(create(k, 6.0, 0.1, 1e-6), kRate, 220.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 6; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CHECK_FALSE(t->decay.twoStage);
            CHECK(t->decay.t60Early == doctest::Approx(4.0).epsilon(0.05).scale(0.0));
        }
    }
    SUBCASE("one stage: 4 s; no kink")
    {
        const Result e = measureTone(create(stringIndex(110.0, 1e-4, 12, 4.0), 6.0, 0.1, 1e-6), kRate, 110.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 8; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CHECK_FALSE(t->decay.twoStage);
            CHECK(t->decay.t60Early == doctest::Approx(4.0).epsilon(0.03).scale(0.0));
            CHECK(t->decay.t60Late == t->decay.t60Early);
        }
        for (const Partial& t : e.partials)
        {
            CAPTURE(t.k);
            CHECK_FALSE(t.decay.twoStage);
        }
    }
}

TEST_CASE("Loop partial measurement 31d-2 Beating")
{
    // two strings, 4 cents apart, the second half as loud: beating k·Δf
    const double f0 = 220.0;
    const double fa = f0 * std::exp2(-2.0 / 1200.0);
    const double fb = f0 * std::exp2(2.0 / 1200.0);
    std::vector<Component> two = stringIndex(fa, 0.0, 10, 20.0);
    for (const Component& c : stringIndex(fb, 0.0, 10, 20.0)) two.push_back({c.frequency, 0.5 * c.amplitude, 20.0, 20.0});
    const Result e = measureTone(create(two, 6.0, 0.1, 1e-6), kRate, f0, lumi::core_models::fft());
    REQUIRE(e.detected);
    for (int n = 1; n <= 8; ++n)
    {
        CAPTURE(n);
        const Partial* t = e.partial(n);
        REQUIRE(t != nullptr);
        REQUIRE(t->beating.detected);
        MESSAGE("partial " << n << ": beating " << t->beating.frequency << " Hz, depth " << t->beating.depthDb << " dB");
        CHECK(t->beating.frequency == doctest::Approx(n * (fb - fa)).epsilon(0.02).scale(0.0));
    }

    const Result alone = measureTone(create(stringIndex(f0, 0.0, 10, 20.0), 6.0, 0.1, 1e-6), kRate, f0, lumi::core_models::fft());
    REQUIRE(alone.detected);
    for (int n = 1; n <= 8; ++n)
    {
        CAPTURE(n);
        REQUIRE(alone.partial(n) != nullptr);
        CHECK_FALSE(alone.partial(n)->beating.detected);
    }
}

TEST_CASE("Loop partial measurement 31d-7 Depth of the dips")
{
    // TB1 a: two modes per partial 0.5 Hz apart, the second r times as loud — the dips are
    // 20·log10((1 + r)/(1 − r)) deep; the fundamental oscillation (`depthDb`) saturates there at about 17 dB
    for (const double r : {0.5, 0.8, 0.95, 0.99})
    {
        CAPTURE(r);
        std::vector<Component> k = stringIndex(220.0, 0.0, 8, 20.0);
        for (const Component& c : stringIndex(220.0, 0.0, 8, 20.0)) k.push_back({c.frequency + 0.5, r * c.amplitude, 20.0, 20.0});
        const Result e = measureTone(create(k, 8.0, 0.1, 1e-6), kRate, 220.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        const double trueCurve = 20.0 * std::log10((1.0 + r) / (1.0 - r));
        for (int n = 1; n <= 3; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->beating.detected);
            MESSAGE("r = " << r << ", partial " << n << ": true " << trueCurve << " dB, dipDb " << t->beating.dipDb
                           << " dB, depthDb " << t->beating.depthDb << " dB");
            if (r < 0.99)
                CHECK(std::abs(t->beating.dipDb - trueCurve) < 1.5);
            else
                CHECK(t->beating.dipDb > 35.0);  // the step of the envelope (10 ms) does not hit the bottom exactly
        }
    }
}

TEST_CASE("Loop partial measurement 31d-7 The range ends 90 dB below the peak")
{
    // US6-1 a: a tone without noise (like the model) falls far below any recording; on the model, remainders of the
    // calculation lie there (finding S154 on MIDI 81: a floor around −150 dB, a jump after 5 s) and the measurement counted
    // dips that are none. Reproduced: T60 1.5 s, below it two equally loud modes per partial 100 dB softer,
    // 0.7 Hz apart, decaying slowly (T60 15 s, so that the range does not cut them off as a floor) — they
    // beat down to cancellation as soon as the tone falls below them.
    std::vector<Component> k = stringIndex(440.0, 0.0, 6, 1.5);
    for (const Component& c : stringIndex(440.0, 0.0, 6, 1.5))
    {
        k.push_back({c.frequency, 1e-5 * c.amplitude, 15.0, 15.0});
        k.push_back({c.frequency + 0.7, 1e-5 * c.amplitude, 15.0, 15.0});
    }
    const std::vector<double> tone = create(k, 10.0, 0.1, 0.0);
    Settings withoutLimit;
    withoutLimit.lowerLimitDb = 1000.0;
    const Result previous = measureTone(tone, kRate, 440.0, lumi::core_models::fft(), withoutLimit);
    const Result e = measureTone(tone, kRate, 440.0, lumi::core_models::fft());
    REQUIRE(e.detected);
    for (int n = 1; n <= 3; ++n)
    {
        CAPTURE(n);
        const Partial* t = e.partial(n);
        REQUIRE(t != nullptr);
        REQUIRE(t->decay.detected);
        const Partial* v = previous.partial(n);
        REQUIRE(v != nullptr);
        MESSAGE("partial " << n << " without limit: up to " << v->decay.toS << " s, beating " << v->beating.detected << ", dip "
                           << v->beating.dipDb << " dB; with limit: up to " << t->decay.toS << " s");
        CHECK(v->beating.detected);  // without a limit the spurious value (measured S154: 46.5 dB) — the case sees it
        CHECK(v->beating.dipDb > 30.0);
        CHECK(t->decay.toS <= 2.5);  // −90 dB after 2.25 s, plus the smoothing over ±5 frames
        CHECK(t->decay.t60Early == doctest::Approx(1.5).epsilon(0.05).scale(0.0));
        CHECK((!t->beating.detected || t->beating.dipDb < 3.0));
    }
}

TEST_CASE("Loop partial measurement 31d-2 Brightness and highDecay")
{
    SUBCASE("level per partial at the start: 1/k")
    {
        const Result e = measureTone(create(stringIndex(110.0, 1e-4, 20, 10.0), 3.0, 0.1, 1e-6), kRate, 110.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        const Partial* first = e.partial(1);
        REQUIRE(first != nullptr);
        CHECK(std::abs(first->startDb - 20.0 * std::log10(0.3)) < 0.5);
        for (int n = 2; n <= 16; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            CHECK(std::abs(t->startDb - first->startDb + 20.0 * std::log10(n)) < 0.5);
        }
    }
    SUBCASE("highDecay 0.2 as in the model: σ_k = σ_1·(1 + h·((f_k/f_1)² − 1))")
    {
        const double t60 = 8.0;
        const double high = 0.2;
        const double h = (1.0 / high - 1.0) / 99.0;
        std::vector<Component> k = stringIndex(110.0, 0.0, 30, t60);
        for (std::size_t i = 0; i < k.size(); ++i)
        {
            const double r = static_cast<double>(i + 1);
            k[i].t60Early = k[i].t60Late = t60 / (1.0 + h * (r * r - 1.0));
        }
        const Result e = measureTone(create(k, 8.0, 0.1, 1e-7), kRate, 110.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        REQUIRE(e.highDetected);
        MESSAGE("highDecay measured " << e.highDecay << " (σ = " << e.sigmaB1 << " + " << e.sigmaB3 << "·ω²)");
        // one stage per partial: even where the partial reaches the floor early (slow low
        // partials put their leakage below it), no second one is invented
        for (const Partial& t : e.partials)
        {
            CAPTURE(t.k);
            CHECK_FALSE(t.decay.twoStage);
        }
        CHECK(e.highDecay == doctest::Approx(high).epsilon(0.05).scale(0.0));
        for (int n = 1; n <= 10; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CHECK(t->decay.t60Early == doctest::Approx(k[static_cast<std::size_t>(n - 1)].t60Early).epsilon(0.03).scale(0.0));
        }
    }
}

TEST_CASE("Loop partial measurement 31d-2 The noise limits the range")
{
    // Partial 1 at −10.5 dB falls by 60 dB in 2 s; noise ±1e-4: the range ends before the
    // envelope lies in the noise, and after at least 40 dB
    const Result e = measureTone(create(stringIndex(110.0, 0.0, 6, 2.0), 5.0, 0.1, 1e-4), kRate, 110.0, lumi::core_models::fft());
    REQUIRE(e.detected);
    const Partial* t = e.partial(1);
    REQUIRE(t != nullptr);
    REQUIRE(t->decay.detected);
    MESSAGE("noise " << t->whiteNoiseDb << " dB, range " << t->decay.fromS << " to " << t->decay.toS << " s");
    CHECK(t->whiteNoiseDb < t->startDb - 50.0);
    CHECK(t->decay.toS < 4.9);
    CHECK(t->decay.toS > 40.0 / 30.0);  // 30 dB per second
    const auto end = static_cast<std::size_t>(std::lround(t->decay.toS / e.stepS));
    CHECK(t->levelDb[end] > t->whiteNoiseDb + 10.0);
    CHECK(t->decay.t60Early == doctest::Approx(2.0).epsilon(0.03).scale(0.0));
}

TEST_CASE("Loop partial measurement 31d-3 Fade at the end")
{
    // 12 s, T60 10 s; from 9 s faded out linearly to zero like the files of Salamander
    std::vector<double> tone = create(stringIndex(220.0, 0.0, 8, 10.0), 12.0, 0.1, 1e-6);
    const std::size_t without = endBeforeFade(tone, kRate);
    CHECK(without == tone.size());
    for (std::size_t i = static_cast<std::size_t>(9.0 * kRate); i < tone.size(); ++i)
        tone[i] *= 1.0 - (static_cast<double>(i) / kRate - 9.0) / 3.0;
    const std::size_t end = endBeforeFade(tone, kRate);
    MESSAGE("fade from 9 s on: measured up to " << static_cast<double>(end) / kRate << " s");
    CHECK(static_cast<double>(end) / kRate > 7.5);
    CHECK(static_cast<double>(end) / kRate < 9.0);
    const Result e = measureTone(std::span<const double>(tone).first(end), kRate, 220.0, lumi::core_models::fft());
    REQUIRE(e.detected);
    for (int n = 1; n <= 6; ++n)
    {
        CAPTURE(n);
        const Partial* t = e.partial(n);
        REQUIRE(t != nullptr);
        REQUIRE(t->decay.detected);
        CHECK_FALSE(t->decay.twoStage);
        CHECK(t->decay.t60Early == doctest::Approx(10.0).epsilon(0.03).scale(0.0));
    }
}

TEST_CASE("Loop partial measurement 31d-3 Level; direct sound; third-octave bands; phantoms")
{
    const lumi::core_models::Fft& fft = lumi::core_models::fft();
    SUBCASE("level at the start and third-octave band of a sine")
    {
        const std::vector<double> tone = create({{1000.0, 0.5, 100.0, 100.0}}, 2.0, 0.1, 0.0);
        const Result e = measureTone(tone, kRate, 1000.0, fft);
        REQUIRE(e.detected);
        CHECK(std::abs(levelAtStart(tone, kRate, e.onsetS) - 20.0 * std::log10(0.5)) < 0.1);
        const std::vector<double> third = thirdOctaveLevels(tone, kRate, e.onsetS, fft);
        const std::vector<double> centers = thirdOctaveCenters();
        REQUIRE(third.size() == centers.size());
        CHECK(centers.front() == doctest::Approx(31.25).epsilon(0.01));
        CHECK(centers.back() == doctest::Approx(10079.4).epsilon(0.01));
        const auto largest = static_cast<std::size_t>(std::max_element(third.begin(), third.end()) - third.begin());
        CHECK(centers[largest] == doctest::Approx(1000.0));
        CHECK(third[largest - 1] < third[largest] - 30.0);
        CHECK(third[largest + 1] < third[largest] - 30.0);
    }
    SUBCASE("direct sound: a strike before the tone raises it but the tone alone does not")
    {
        std::vector<double> tone = create(stringIndex(220.0, 0.0, 10, 10.0), 1.0, 0.1, 0.0);
        const Result e = measureTone(tone, kRate, 220.0, fft);
        REQUIRE(e.detected);
        const double without = directSoundDb(tone, kRate, e.onsetS);
        // 3 ms of noise with ten times the peak from the onset on
        std::uint64_t z = 7;
        for (std::size_t i = 0; i < static_cast<std::size_t>(0.003 * kRate); ++i)
        {
            z = z * 6364136223846793005ull + 1442695040888963407ull;
            tone[static_cast<std::size_t>(0.1 * kRate) + i] += 3.0 * (static_cast<double>(z >> 11) / 9007199254740992.0 * 2.0 - 1.0);
        }
        const Result withStrike = measureTone(tone, kRate, 220.0, fft);
        const double with = directSoundDb(tone, kRate, withStrike.onsetS);
        MESSAGE("direct sound without " << without << " dB, with strike " << with << " dB");
        CHECK(std::abs(without) < 3.0);
        CHECK(with > without + 10.0);
    }
    SUBCASE("phantoms at 2·f(n/2); 20 dB below the transverse partial n")
    {
        const double f0 = 55.0;
        const double b = 4e-4;
        std::vector<Component> k = stringIndex(f0, b, 20, 20.0);
        for (int n = 4; n <= 20; n += 2)
            k.push_back({2.0 * partialFrequency(f0, b, n / 2), 0.1 * 0.3 / n, 20.0, 20.0});
        const std::vector<double> tone = create(k, 5.0, 0.1, 1e-6);
        const Result e = measureTone(tone, kRate, f0 * std::sqrt(1.0 + b), fft);
        REQUIRE(e.detected);
        const std::vector<Phantom> p = phantoms(tone, kRate, e, fft);
        // n = 4 lies 0.5 Hz beside the transverse partial — closer than the resolution of 1 Hz: not counted
        REQUIRE(p.size() == 8);
        CHECK(p.front().n == 6);
        for (const Phantom& ph : p)
        {
            CAPTURE(ph.n);
            CHECK(ph.frequency == doctest::Approx(2.0 * partialFrequency(f0, b, ph.n / 2)).epsilon(1e-4).scale(0.0));
            CHECK(std::abs(ph.distanceDb + 20.0) < 1.0);
        }
    }
}

namespace
{

/// The Schroeder curve of a sum of exponentials in the energy (without mixed terms): L(t) = 10·lg(I(t)/I(t0)),
/// I(t) = Σ a²/(2σ)·(e^(−2σt) − e^(−2σ·T)) with σ = ln 1000 / T60.
double schroederTrue(const std::vector<std::pair<double, double>>& amplitudeT60, double t, double t0, double end)
{
    const auto integral = [&](double from) {
        double s = 0.0;
        for (const auto& [a, t60] : amplitudeT60)
        {
            const double sigma = std::log(1000.0) / t60;
            s += a * a / (2.0 * sigma) * (std::exp(-2.0 * sigma * from) - std::exp(-2.0 * sigma * end));
        }
        return s;
    };
    return 10.0 * std::log10(integral(t) / integral(t0));
}

/// The largest deviation of the curve from `trueCurve` over its valid points.
double largestDeviation(const DecayCurve& k, const std::function<double(double, double)>& trueCurve, double endS)
{
    double largest = 0.0;
    for (std::size_t j = 0; j < k.validCount; ++j)
    {
        const double t = static_cast<double>(k.firstPoint + j) * k.gridS;
        largest = std::max(largest, std::abs(k.db[j] - trueCurve(t, endS)));
    }
    return largest;
}

}  // namespace

TEST_CASE("Loop partial measurement 31d-7 B Curve by Schroeder (7.5.1)")
{
    // SM4 a, K5 a, K6 a (S155): the curve on the 0.05 s grid, up to a selectable end, without the energy of the floor
    const double step = Settings{}.stepS;
    SUBCASE("one stage: 4 s — a straight line with −15 dB/s; range like the decay time")
    {
        const Result e = measureTone(create(stringIndex(110.0, 1e-4, 8, 4.0), 6.0, 0.1, 1e-6), kRate, 110.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 3; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            REQUIRE(t->decay.detected);
            CHECK(t->floorDb.size() == t->levelDb.size());
            CHECK(static_cast<double>(t->rangeFrom) * step == doctest::Approx(t->decay.fromS).epsilon(1e-12));
            CHECK(static_cast<double>(t->rangeTo - 1) * step == doctest::Approx(t->decay.toS).epsilon(1e-12));
            const DecayCurve k = schroederCurve(*t, step, t->rangeFrom, t->rangeTo);
            REQUIRE(k.validCount >= 20);
            CHECK(k.db.front() == 0.0);
            CHECK(static_cast<double>(k.firstPoint) * k.gridS >= static_cast<double>(t->rangeFrom) * step - 1e-12);
            const double endS = static_cast<double>(t->rangeTo) * step;
            const double deviation = largestDeviation(
                k, [&](double tt, double end) { return schroederTrue({{1.0, 4.0}}, tt, static_cast<double>(k.firstPoint) * k.gridS, end); },
                endS);
            MESSAGE("partial " << n << ": " << k.db.size() << " points, valid " << k.validCount << ", largest deviation " << deviation << " dB");
            CHECK(deviation < 0.5);
        }
    }
    SUBCASE("two stages: early 3 s; late 12 s; the late one 30 dB softer")
    {
        const Result e = measureTone(create(twoModes(110.0, 1e-4, 12, 3.0, 12.0, -30.0, 2.0), 8.0, 0.1, 1e-6), kRate, 110.0,
                                lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 3; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            const DecayCurve k = schroederCurve(*t, step, t->rangeFrom, t->rangeTo);
            REQUIRE(k.validCount >= 20);
            const double endS = static_cast<double>(t->rangeTo) * step;
            const double a2 = std::pow(10.0, -30.0 / 20.0);
            const double deviation = largestDeviation(
                k,
                [&](double tt, double end) {
                    return schroederTrue({{1.0, 3.0}, {a2, 12.0}}, tt, static_cast<double>(k.firstPoint) * k.gridS, end);
                },
                endS);
            MESSAGE("partial " << n << ": valid " << k.validCount << " of " << k.db.size() << ", largest deviation " << deviation << " dB");
            CHECK(deviation < 1.0);
        }
    }
    SUBCASE("the floor: integrated into the noise it bends the curve flat without subtraction and less with subtraction")
    {
        // a common end (K6 a) can lie past the own range in the noise — there the subtraction carries it
        const std::vector<double> tone = create(stringIndex(220.0, 0.0, 6, 3.0), 6.0, 0.1, 3e-4);
        const Result e = measureTone(tone, kRate, 220.0, lumi::core_models::fft());
        REQUIRE(e.detected);
        for (int n = 1; n <= 2; ++n)
        {
            CAPTURE(n);
            const Partial* t = e.partial(n);
            REQUIRE(t != nullptr);
            const std::size_t end = t->levelDb.size();
            const DecayCurve with = schroederCurve(*t, step, t->rangeFrom, end);
            const DecayCurve without = schroederCurve(*t, step, t->rangeFrom, end, 0.05, false);
            REQUIRE(with.validCount >= 20);
            const double endS = static_cast<double>(end) * step;
            const auto trueCurve = [&](double tt, double end) {
                return schroederTrue({{1.0, 3.0}}, tt, static_cast<double>(with.firstPoint) * with.gridS, end);
            };
            const double deviationWith = largestDeviation(with, trueCurve, endS);
            const double deviationWithout = largestDeviation(without, trueCurve, endS);
            MESSAGE("partial " << n << ": up to " << endS << " s, with subtraction " << deviationWith << " dB, without " << deviationWithout << " dB");
            // measured S155 with K6-1 a (up to 1 s before the end, deep in the noise): 11.2 against 17.6 dB, 17.3
            // against 23.6 dB
            CHECK(deviationWith < deviationWithout);

            // up to the own range (10 dB above the floor), as with Salamander
            const DecayCurve withB = schroederCurve(*t, step, t->rangeFrom, t->rangeTo);
            const DecayCurve withoutB = schroederCurve(*t, step, t->rangeFrom, t->rangeTo, 0.05, false);
            const double toB = static_cast<double>(t->rangeTo) * step;
            const auto trueB = [&](double tt, double end) {
                return schroederTrue({{1.0, 3.0}}, tt, static_cast<double>(withB.firstPoint) * withB.gridS, end);
            };
            MESSAGE("partial " << n << ": in its own range up to " << toB << " s, with subtraction " << largestDeviation(withB, trueB, toB)
                               << " dB, without " << largestDeviation(withoutB, trueB, toB) << " dB");
        }
    }
    SUBCASE("a common end past the own range lengthens the curve")
    {
        const Result e = measureTone(create(stringIndex(110.0, 1e-4, 8, 4.0), 6.0, 0.1, 1e-6), kRate, 110.0, lumi::core_models::fft());
        const Partial* t = e.partial(1);
        REQUIRE(t != nullptr);
        const DecayCurve own = schroederCurve(*t, step, t->rangeFrom, t->rangeTo);
        const DecayCurve advance = schroederCurve(*t, step, t->rangeFrom, t->levelDb.size());
        CHECK(advance.db.size() >= own.db.size());
        CHECK(advance.firstPoint == own.firstPoint);
    }
}

TEST_CASE("Loop partial measurement 31d-7 B Autocovariance of the residual (7.5.1)")
{
    // K3 a (S155): two modes 1 Hz apart, the second half as loud — dips 20·lg 3 = 9.5 dB deep every 1 s;
    // without a second mode no residual
    const double step = Settings{}.stepS;
    std::vector<Component> k = stringIndex(220.0, 0.0, 6, 20.0);
    for (const Component& c : stringIndex(220.0, 0.0, 6, 20.0)) k.push_back({c.frequency + 1.0, 0.5 * c.amplitude, 20.0, 20.0});
    const Result e = measureTone(create(k, 8.0, 0.1, 1e-6), kRate, 220.0, lumi::core_models::fft());
    const Result alone = measureTone(create(stringIndex(220.0, 0.0, 6, 20.0), 8.0, 0.1, 1e-6), kRate, 220.0, lumi::core_models::fft());
    REQUIRE(e.detected);
    REQUIRE(alone.detected);
    for (int n = 1; n <= 2; ++n)
    {
        CAPTURE(n);
        const Partial* t = e.partial(n);
        const Partial* a = alone.partial(n);
        REQUIRE(t != nullptr);
        REQUIRE(a != nullptr);
        const Autocovariance c = autocovariance(*t, step, t->rangeFrom, t->rangeTo);
        const Autocovariance c0 = autocovariance(*a, step, a->rangeFrom, a->rangeTo);
        REQUIRE(c.db2.size() == 101);  // 0 … 2 s on the 0.02 s grid
        const double period = 1.0;  // every partial has its second mode 1 Hz beside it
        const auto at = [&](double tau) { return c.db2[static_cast<std::size_t>(std::lround(tau / c.gridS))]; };
        MESSAGE("partial " << n << ": C(0) " << c.db2[0] << " dB², C(T/2) " << at(0.5 * period) << ", C(T) " << at(period)
                           << "; alone C(0) " << c0.db2[0]);
        CHECK(at(0.5 * period) < -0.5 * c.db2[0]);
        CHECK(at(period) > 0.5 * c.db2[0]);
        CHECK(c0.db2[0] < 0.01 * c.db2[0]);
    }
}
