/**
 ****************************************************************************************
 * @file   test_ComposerLimiter.cpp
 * @brief  Composer, volume matching G4: the limiter as a building block
 *         (audio/Begrenzer, docs/ui/Composer_Konzept.md §9g, L4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without engine, without a Qt application. What is checked: below the ceiling
 * bit for bit the same, delayed by the look-ahead; above it never over the
 * ceiling; both channels limited equally; after a peak back to exactly 1;
 * the gain does not jump (S130, L2-1 b); piecewise the same as in one go.
 * The limiter on the real engine is in test_ComposerSeamMixer.cpp.
 ****************************************************************************************
 */

#include <doctest.h>

#include "audio/Limiter.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <vector>

namespace
{

constexpr int kRate = 44100;

/// Stereo sine, left with `amplitudeL`, right with `amplitudeR`.
std::vector<float> sinus(double seconds, double amplitudeL, double amplitudeR, double hz = 440.0)
{
    const auto frames = static_cast<std::size_t>(seconds * kRate);
    std::vector<float> out(frames * 2);
    for (std::size_t i = 0; i < frames; ++i)
    {
        const double s = std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / kRate);
        out[2 * i] = static_cast<float>(amplitudeL * s);
        out[2 * i + 1] = static_cast<float>(amplitudeR * s);
    }
    return out;
}

float peak(const std::vector<float>& values, std::size_t from = 0)
{
    float s = 0.0f;
    for (std::size_t i = from; i < values.size(); ++i) s = std::max(s, std::abs(values[i]));
    return s;
}

}  // namespace

TEST_SUITE("ComposerLimiter")
{
    TEST_CASE("Limiter: below the ceiling the same bit for bit and only about 5 ms later")
    {
        std::vector<float> tone = sinus(2.0, 0.9, 0.7);
        tone[1000] = MasterLimiter::kCeiling;  // exactly at the ceiling it does not act
        const std::vector<float> previous = tone;
        MasterLimiter b(kRate);
        const std::size_t v = b.delayFrames();
        CHECK(v >= static_cast<std::size_t>(0.004 * kRate));
        CHECK(v <= static_cast<std::size_t>(0.006 * kRate));
        b.process(tone.data(), tone.size() / 2);
        // silence at the front, then the tone offset by v frames, bit for bit
        CHECK(peak(std::vector<float>(tone.begin(), tone.begin() + static_cast<std::ptrdiff_t>(2 * v))) == 0.0f);
        CHECK(std::memcmp(tone.data() + 2 * v, previous.data(), (tone.size() - 2 * v) * sizeof(float)) == 0);
        CHECK(b.gain() == 1.0);
        CHECK(b.limitedFrames() == 0);
    }

    TEST_CASE("Limiter: above it never over the ceiling; both channels equal; then back to exactly 1")
    {
        // one second +6 dB (amplitude 2), then three seconds −6 dB (0.5) — at 80 ms the
        // way back to exactly 1 takes about 1.1 s (ln 10⁶ · 80 ms)
        std::vector<float> loudness = sinus(1.0, 2.0, 1.0);
        const std::vector<float> soft = sinus(3.0, 0.5, 0.5);
        std::vector<float> tone = loudness;
        tone.insert(tone.end(), soft.begin(), soft.end());
        const std::vector<float> previous = tone;
        MasterLimiter b(kRate);
        const std::size_t v = b.delayFrames();
        b.process(tone.data(), tone.size() / 2);

        CHECK(peak(tone) <= MasterLimiter::kCeiling + 1e-6f);
        CHECK(b.limitedFrames() > 0);
        // both channels with the same factor: the ratio of left to right stays
        for (std::size_t i = 0; i < loudness.size() / 2; i += 997)
            if (std::abs(previous[2 * i]) > 0.1f)
                CHECK(tone[2 * (i + v) + 1] / tone[2 * (i + v)] == doctest::Approx(0.5).epsilon(1e-5));
        // the last second (two values per frame): bit for bit the same again, the gain exactly 1
        const std::size_t from = previous.size() - static_cast<std::size_t>(kRate) * 2;
        CHECK(std::memcmp(tone.data() + from, previous.data() + from - 2 * v, (previous.size() - from) * sizeof(float)) == 0);
        CHECK(b.gain() == 1.0);
        MESSAGE("limited frames: " << b.limitedFrames() << " of " << tone.size() / 2);
    }

    TEST_CASE("Limiter: the gain does not jump (sichttest 11; L2)")
    {
        // Silence, then abruptly +12 dB (amplitude 4) at 100 Hz, then silence again:
        // without look-ahead the gain jumped from 1 to about 0.25 within one frame —
        // that clicked. Now it falls over the look-ahead.
        std::vector<float> tone(static_cast<std::size_t>(kRate) / 10 * 2, 0.0f);
        const std::vector<float> strike = sinus(0.5, 4.0, 4.0, 100.0);
        tone.insert(tone.end(), strike.begin(), strike.end());
        tone.resize(tone.size() + static_cast<std::size_t>(kRate) * 2 * 2, 0.0f);  // two seconds of silence
        MasterLimiter b(kRate);
        double previous = 1.0;
        double largestJump = 0.0;
        for (std::size_t i = 0; i < tone.size() / 2; ++i)
        {
            b.process(tone.data() + 2 * i, 1);
            largestJump = std::max(largestJump, std::abs(b.gain() - previous));
            previous = b.gain();
        }
        MESSAGE("largest jump of the gain per frame: " << largestJump);
        CHECK(peak(tone) <= MasterLimiter::kCeiling + 1e-6f);
        CHECK(largestJump < 0.01);
        CHECK(b.gain() == 1.0);
    }

    TEST_CASE("Limiter: piecewise as in one go; reset")
    {
        std::vector<float> whole = sinus(1.5, 1.6, 1.2, 100.0);
        std::vector<float> piecewise = whole;
        MasterLimiter a(kRate);
        a.process(whole.data(), whole.size() / 2);
        MasterLimiter b(kRate);
        std::size_t frame = 0;
        for (std::size_t happen = 7; frame < piecewise.size() / 2; happen = happen * 5 % 3001 + 1)
        {
            const std::size_t n = std::min(happen, piecewise.size() / 2 - frame);
            b.process(piecewise.data() + 2 * frame, n);
            frame += n;
        }
        CHECK(std::memcmp(whole.data(), piecewise.data(), whole.size() * sizeof(float)) == 0);
        CHECK(a.limitedFrames() == b.limitedFrames());
        b.reset();
        CHECK(b.gain() == 1.0);
    }
}
