/**
 ****************************************************************************************
 * @file   test_ComposerLoudness.cpp
 * @brief  Composer, volume matching G3: the measurement according to EBU R128 and the
 *         evidence before the dialog (docs/ui/Composer_Konzept.md §9g)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a window, without the audio engine.
 *
 * - The measurement on computed tones: cases 1 to 5 from EBU Tech 3341
 *   (version 2023, table 1 "Minimum requirements test signals", printed
 *   page 8) — stereo sine 1000 Hz, the stated peak per channel, in phase;
 *   expected is the stated integrated loudness ±0.1 LU. In addition the peak, silence,
 *   piecewise feeding and why it is R128 (the bass counts less).
 * - Since S139 (stage 27a, the measurement now lies under `audio/`): the maxima
 *   of the momentary and short-term loudness on cases 1, 2, 9, 10, 12, 13
 *   of the same table.
 * - Evidence for L3b a: per bundled loop, does one pass equal the next?
 *   Three passes are computed in one go, the second is compared with the
 *   third; the first starts without a tail and is only reported.
 * - Compute time: measuring ten minutes of audio (reports only numbers; meaningful only under
 *   Release-clang).
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "AudioCore/Loudness.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QCoreApplication>
#include <QDir>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using lumi::audio::kLufsSilence;
using lumi::audio::Loudness;
using lumi::audio::LoudnessMeasurement;
using lumi::audio::measureLoudness;

namespace
{

/// A piece of stereo sine: `seconds` long, the peak `dbfs` per channel
/// (below −150 dBFS: silence), both channels in phase.
struct Tone
{
    double seconds;
    double dbfs;
};

std::vector<float> sinus(const std::vector<Tone>& pieces, int rate, double hz = 1000.0)
{
    std::vector<float> out;
    std::size_t n = 0;
    for (const Tone& t : pieces)
    {
        const double amplitude = t.dbfs < -150.0 ? 0.0 : std::pow(10.0, t.dbfs / 20.0);
        const auto frames = static_cast<std::size_t>(std::llround(t.seconds * rate));
        for (std::size_t i = 0; i < frames; ++i, ++n)
        {
            const auto x = static_cast<float>(amplitude * std::sin(2.0 * std::numbers::pi * hz *
                                                                   static_cast<double>(n) / rate));
            out.push_back(x);
            out.push_back(x);
        }
    }
    return out;
}

}  // namespace

TEST_SUITE("ComposerLoudness")
{
    TEST_CASE("Loudness: the cases 1 to 5 from EBU Tech 3341 at 48 and 44.1 kHz")
    {
        for (const int rate : {48000, 44100})
        {
            CAPTURE(rate);
            // 1: −23 dBFS, 20 s → −23,0 LUFS
            CHECK(std::abs(measureLoudness(sinus({{20.0, -23.0}}, rate), rate).lufs + 23.0) <= 0.1);
            // 2: −33 dBFS, 20 s → −33,0 LUFS
            CHECK(std::abs(measureLoudness(sinus({{20.0, -33.0}}, rate), rate).lufs + 33.0) <= 0.1);
            // 3: 10 s −36, 60 s −23, 10 s −36 → −23.0 (the relative gate removes the quiet parts)
            CHECK(std::abs(measureLoudness(sinus({{10.0, -36.0}, {60.0, -23.0}, {10.0, -36.0}}, rate), rate).lufs +
                           23.0) <= 0.1);
            // 4: in addition 10 s −72 each at front and back → −23.0 (the absolute gate)
            CHECK(std::abs(measureLoudness(sinus({{10.0, -72.0}, {10.0, -36.0}, {60.0, -23.0}, {10.0, -36.0},
                                                {10.0, -72.0}},
                                               rate),
                                         rate)
                               .lufs +
                           23.0) <= 0.1);
            // 5: 20 s −26, 20,1 s −20, 20 s −26 → −23,0
            CHECK(std::abs(measureLoudness(sinus({{20.0, -26.0}, {20.1, -20.0}, {20.0, -26.0}}, rate), rate).lufs +
                           23.0) <= 0.1);
        }
    }

    // S139, stage 27a: momentary and short-term (EBU Tech 3341, 2023, table 1, printed page 8).
    // The cases for measurements on files ("file-based meters"): 10 and 13 are a separate
    // measurement per section — the tone lies offset by i * 0.15 s or i * 20 ms and is exactly as long as the
    // window; only a window that slides per sample hits it completely. 11 and 14 are for
    // running displays ("live meters") and are not reproduced here.
    TEST_CASE("Loudness: Momentary and Short-term — the cases 1; 2; 9; 10; 12; 13 from EBU Tech 3341")
    {
        for (const int rate : {48000, 44100})
        {
            CAPTURE(rate);
            // 1 and 2: M, S = −23.0 and −33.0 LUFS
            const Loudness one = measureLoudness(sinus({{20.0, -23.0}}, rate), rate);
            CHECK(std::abs(one.momentaryMaxLufs + 23.0) <= 0.1);
            CHECK(std::abs(one.shortTermMaxLufs + 23.0) <= 0.1);
            const Loudness two = measureLoudness(sinus({{20.0, -33.0}}, rate), rate);
            CHECK(std::abs(two.momentaryMaxLufs + 33.0) <= 0.1);
            CHECK(std::abs(two.shortTermMaxLufs + 33.0) <= 0.1);

            // 9: (1.34 s at −20, 1.66 s at −30) five times — S = −23.0, right after 3 s, hence also the maximum
            std::vector<Tone> nine;
            for (int i = 0; i < 5; ++i)
            {
                nine.push_back({1.34, -20.0});
                nine.push_back({1.66, -30.0});
            }
            CHECK(std::abs(measureLoudness(sinus(nine, rate), rate).shortTermMaxLufs + 23.0) <= 0.1);

            // 12: (0.18 s at −20, 0.22 s at −30) 25 times — M = −23.0 after 1 s, hence also the maximum
            std::vector<Tone> twelve;
            for (int i = 0; i < 25; ++i)
            {
                twelve.push_back({0.18, -20.0});
                twelve.push_back({0.22, -30.0});
            }
            CHECK(std::abs(measureLoudness(sinus(twelve, rate), rate).momentaryMaxLufs + 23.0) <= 0.1);

            // 10: per section i * 0.15 s silence, 3 s at −23, 1 s silence → Max S = −23.0
            // 13: per section i * 20 ms silence, 400 ms at −23, 1 s silence → Max M = −23.0
            for (int i = 0; i < 20; ++i)
            {
                CAPTURE(i);
                const Loudness ten = measureLoudness(sinus({{i * 0.15, -200.0}, {3.0, -23.0}, {1.0, -200.0}}, rate), rate);
                CHECK(std::abs(ten.shortTermMaxLufs + 23.0) <= 0.1);
                const Loudness thirteen =
                    measureLoudness(sinus({{i * 0.02, -200.0}, {0.4, -23.0}, {1.0, -200.0}}, rate), rate);
                CHECK(std::abs(thirteen.momentaryMaxLufs + 23.0) <= 0.1);
            }
        }
    }

    TEST_CASE("Loudness: Momentary and Short-term — shorter than the window; silence; piecewise")
    {
        constexpr int rate = 48000;
        // shorter than 3 s: no short-term, but momentary
        const Loudness brief = measureLoudness(sinus({{1.0, -23.0}}, rate), rate);
        CHECK(brief.shortTermMaxLufs == kLufsSilence);
        CHECK(std::abs(brief.momentaryMaxLufs + 23.0) <= 0.1);
        // shorter than 0.4 s: neither
        CHECK(measureLoudness(sinus({{0.3, -10.0}}, rate), rate).momentaryMaxLufs == kLufsSilence);
        // silence: neither
        const Loudness still = measureLoudness(std::vector<float>(2 * rate * 4, 0.0f), rate);
        CHECK(still.momentaryMaxLufs == kLufsSilence);
        CHECK(still.shortTermMaxLufs == kLufsSilence);
        // a loud beat in a long silence: the maximum does not depend on the length of the silence
        const Loudness strike = measureLoudness(sinus({{30.0, -200.0}, {0.4, -14.0}, {30.0, -200.0}}, rate), rate);
        CHECK(std::abs(strike.momentaryMaxLufs + 14.0) <= 0.1);
        // piecewise in odd chunks the same as in one go
        const std::vector<float> tone = sinus({{3.0, -30.0}, {7.0, -18.0}, {2.0, -40.0}}, rate);
        LoudnessMeasurement m(rate);
        std::size_t frame = 0;
        for (std::size_t happen = 1; frame < tone.size() / 2; happen = happen * 3 % 4097 + 1)
        {
            const std::size_t n = std::min(happen, tone.size() / 2 - frame);
            m.feed(tone.data() + 2 * frame, n);
            frame += n;
        }
        const Loudness whole = measureLoudness(tone, rate);
        CHECK(m.result().momentaryMaxLufs == doctest::Approx(whole.momentaryMaxLufs).epsilon(1e-9));
        CHECK(m.result().shortTermMaxLufs == doctest::Approx(whole.shortTermMaxLufs).epsilon(1e-9));
        CHECK(std::abs(whole.shortTermMaxLufs + 18.0) <= 0.1);
    }

    TEST_CASE("Loudness: peak; silence; short tone; fed piecewise")
    {
        constexpr int rate = 48000;
        const Loudness half = measureLoudness(sinus({{2.0, 20.0 * std::log10(0.5)}}, rate), rate);
        CHECK(half.peakDb == doctest::Approx(20.0 * std::log10(0.5)).epsilon(0.001));
        CHECK_FALSE(half.silence);

        const Loudness still = measureLoudness(std::vector<float>(2 * rate * 3, 0.0f), rate);
        CHECK(still.silence);
        CHECK(still.lufs == kLufsSilence);
        CHECK(still.peakDb == kLufsSilence);
        // everything below −70 LUFS counts as silence
        CHECK(measureLoudness(sinus({{5.0, -80.0}}, rate), rate).silence);
        // shorter than one block of 400 ms: no loudness, but a peak
        const Loudness brief = measureLoudness(sinus({{0.3, -10.0}}, rate), rate);
        CHECK(brief.silence);
        CHECK(brief.peakDb == doctest::Approx(-10.0).epsilon(0.01));

        // piecewise in odd chunks the same as in one go
        const std::vector<float> tone = sinus({{3.0, -30.0}, {7.0, -18.0}, {2.0, -40.0}}, rate);
        LoudnessMeasurement m(rate);
        std::size_t frame = 0;
        for (std::size_t happen = 1; frame < tone.size() / 2; happen = happen * 3 % 4097 + 1)
        {
            const std::size_t n = std::min(happen, tone.size() / 2 - frame);
            m.feed(tone.data() + 2 * frame, n);
            frame += n;
        }
        CHECK(m.result().lufs == doctest::Approx(measureLoudness(tone, rate).lufs).epsilon(1e-9));
    }

    TEST_CASE("Loudness: bass counts less — a sine at 50 Hz measures softer than one at 1 kHz")
    {
        constexpr int rate = 48000;
        const double low = measureLoudness(sinus({{5.0, -20.0}}, rate, 50.0), rate).lufs;
        const double center = measureLoudness(sinus({{5.0, -20.0}}, rate, 1000.0), rate).lufs;
        MESSAGE("50 Hz: " << low << " LUFS, 1 kHz: " << center << " LUFS");
        CHECK(center - low > 3.0);
    }

    TEST_CASE("Measurement: compute time for ten minutes of stereo at 44.1 kHz (reports numbers only)")
    {
        constexpr int rate = 44100;
        const std::vector<float> tone = sinus({{600.0, -14.0}}, rate);
        const auto previous = std::chrono::steady_clock::now();
        const Loudness l = measureLoudness(tone, rate);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - previous).count();
        MESSAGE("ten minutes measured in " << ms << " ms, " << l.lufs << " LUFS");
        CHECK_FALSE(l.silence);
    }
}
