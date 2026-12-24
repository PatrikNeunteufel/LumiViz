/**
 * @file test_LoopFundamental.cpp
 * @brief Loop, stage 11a, step 3: measuring the fundamental of a recording —
 *        for Detect in the instrument creator (docs/audio/Loop_Konzept.md §4h)
 *
 * Without sound, without a window, without a Qt application: the recordings are computed.
 */

#include <doctest.h>

#include "loop/Fundamental.hpp"
#include "loop/Instrument.hpp"

#include <cmath>
#include <cstdint>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// A tone made of partials: `shares[k]` is the share of the (k+1)-th; stereo, both sides equal.
std::vector<float> tone(double hz, double seconds, int rate, const std::vector<double>& shares = {1.0})
{
    const auto frames = static_cast<std::size_t>(seconds * rate);
    std::vector<float> data(2 * frames);
    double sum = 0.0;
    for (const double share : shares) sum += std::abs(share);
    for (std::size_t t = 0; t < frames; ++t)
    {
        double value = 0.0;
        for (std::size_t k = 0; k < shares.size(); ++k)
            value += shares[k] * std::sin(2.0 * kPi * hz * static_cast<double>(k + 1) * static_cast<double>(t) / rate);
        data[2 * t] = data[2 * t + 1] = static_cast<float>(0.8 * value / sum);
    }
    return data;
}

/// Noise from a fixed counter: every run yields the same values.
std::vector<float> whiteNoise(double seconds, int rate, double level = 0.8)
{
    const auto frames = static_cast<std::size_t>(seconds * rate);
    std::vector<float> data(2 * frames);
    std::uint32_t x = 4711u;
    for (std::size_t t = 0; t < frames; ++t)
    {
        x = x * 1664525u + 1013904223u;
        data[2 * t] = data[2 * t + 1] = static_cast<float>(level * (static_cast<double>(x >> 8) / 8388608.0 - 1.0));
    }
    return data;
}

}  // namespace

TEST_SUITE("Loop fundamental")
{
    TEST_CASE("Loop fundamental: a clear tone — pitch and deviation in cents")
    {
        // A3 exactly
        const Fundamental a3 = measureFundamental(tone(220.0, 1.0, 48000), 48000);
        REQUIRE(a3.found);
        CHECK(a3.height == 57);
        CHECK(std::abs(a3.cent) < 3.0);
        CHECK(a3.hz == doctest::Approx(220.0).epsilon(0.002));

        // 446 Hz: A4 and about 23 cents above
        const Fundamental high = measureFundamental(tone(446.0, 1.0, 48000), 48000);
        REQUIRE(high.found);
        CHECK(high.height == 69);
        CHECK(high.cent == doctest::Approx(23.4).epsilon(0.15));
        // 430 Hz: A4 and about 40 cents below
        const Fundamental low = measureFundamental(tone(430.0, 1.0, 48000), 48000);
        REQUIRE(low.found);
        CHECK(low.height == 69);
        CHECK(low.cent == doctest::Approx(-39.8).epsilon(0.1));

        // the edges of the range, and a different sample rate
        const Fundamental bass = measureFundamental(tone(55.0, 1.0, 48000), 48000);
        REQUIRE(bass.found);
        CHECK(bass.height == 33);  // A1
        CHECK(std::abs(bass.cent) < 5.0);
        const Fundamental pointed = measureFundamental(tone(1760.0, 1.0, 48000), 48000);
        REQUIRE(pointed.found);
        CHECK(pointed.height == 93);  // A6
        CHECK(std::abs(pointed.cent) < 8.0);
        const Fundamental otherRate = measureFundamental(tone(261.63, 1.0, 44100), 44100);
        REQUIRE(otherRate.found);
        CHECK(otherRate.height == 60);  // C4
        CHECK(std::abs(otherRate.cent) < 3.0);

        // the same call yields the same values
        CHECK(measureFundamental(tone(446.0, 1.0, 48000), 48000) == high);
    }

    TEST_CASE("Loop fundamental: overtones do not deceive — even when the second partial is louder than the fundamental")
    {
        // A2 with a second partial twice as loud: what is sought is the period, not the loudest partial
        const Fundamental a2 = measureFundamental(tone(110.0, 1.0, 48000, {0.4, 1.0, 0.3}), 48000);
        REQUIRE(a2.found);
        CHECK(a2.height == 45);
        CHECK(std::abs(a2.cent) < 5.0);

        // a plucked string from the sound generator (A3): it dies away and begins with noise
        Instrument plucked;
        plucked.layers[0].oscillation = Oscillation::String;
        const Sound stringIndex = renderTone(plucked, 57, 900.0, 44100);
        const Fundamental fromString = measureFundamental(stringIndex.data, 44100);
        REQUIRE(fromString.found);
        CHECK(fromString.height == 57);
        CHECK(std::abs(fromString.cent) < 20.0);

        // a sawtooth from the sound generator (E4)
        Instrument sawtooth;
        sawtooth.layers[0].oscillation = Oscillation::Sawtooth;
        sawtooth.layers[0].hold = 1.0;
        const Fundamental fromSawtooth = measureFundamental(renderTone(sawtooth, 64, 900.0, 44100).data, 44100);
        REQUIRE(fromSawtooth.found);
        CHECK(fromSawtooth.height == 64);
        CHECK(std::abs(fromSawtooth.cent) < 5.0);
    }

    TEST_CASE("Loop fundamental: measure from a position on — what lies before does not count")
    {
        // half a second of noise, then the tone
        std::vector<float> data = whiteNoise(0.5, 48000);
        const std::vector<float> after = tone(330.0, 1.0, 48000);
        data.insert(data.end(), after.begin(), after.end());
        const Fundamental fromOffset = measureFundamental(data, 48000, 24000);
        REQUIRE(fromOffset.found);
        CHECK(fromOffset.height == 64);  // E4
        CHECK(std::abs(fromOffset.cent) < 5.0);
        // behind the end, or before it: no crash
        CHECK_FALSE(measureFundamental(data, 48000, 10000000).found);
        CHECK(measureFundamental(after, 48000, -5).found);
    }

    TEST_CASE("Loop fundamental: no clear tone — white noise; silence; too short")
    {
        CHECK_FALSE(measureFundamental(whiteNoise(1.0, 48000), 48000).found);
        CHECK_FALSE(measureFundamental(std::vector<float>(96000, 0.0f), 48000).found);
        // a tone below the hearing threshold of the measurement counts as silence
        std::vector<float> whisper = tone(220.0, 1.0, 48000);
        for (float& value : whisper) value *= 1e-4f;
        CHECK_FALSE(measureFundamental(whisper, 48000).found);
        CHECK_FALSE(measureFundamental(tone(220.0, 0.01, 48000), 48000).found);  // 480 samples
        CHECK_FALSE(measureFundamental({}, 48000).found);
        CHECK_FALSE(measureFundamental(tone(220.0, 1.0, 48000), 0).found);
        // a tone, barely audible in the noise
        std::vector<float> mixed = whiteNoise(1.0, 48000);
        const std::vector<float> soft = tone(220.0, 1.0, 48000);
        for (std::size_t i = 0; i < mixed.size(); ++i) mixed[i] += 0.05f * soft[i];
        CHECK_FALSE(measureFundamental(mixed, 48000).found);
        // short, but long enough: about 60 ms of a high tone
        const Fundamental brief = measureFundamental(tone(880.0, 0.06, 48000), 48000);
        REQUIRE(brief.found);
        CHECK(brief.height == 81);  // A5
    }

    TEST_CASE("Loop fundamental: the text — \"A3 +12 ct\"")
    {
        Fundamental g;
        CHECK(fundamentalText(g).isEmpty());
        g.found = true;
        g.height = 57;
        g.cent = 12.4;
        CHECK(fundamentalText(g) == QStringLiteral("A3 +12 ct"));
        g.cent = -7.6;
        CHECK(fundamentalText(g) == QStringLiteral("A3 -8 ct"));
        g.cent = 0.3;
        CHECK(fundamentalText(g) == QStringLiteral("A3"));
        g.height = 61;
        CHECK(fundamentalText(g) == QStringLiteral("C#4"));
    }
}
