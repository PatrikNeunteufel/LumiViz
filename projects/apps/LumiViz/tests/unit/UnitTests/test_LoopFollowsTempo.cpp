/**
 ****************************************************************************************
 * @file   test_LoopFollowsTempo.cpp
 * @brief  Loop, stage 15j: *Follow tempo* — a wave pattern stretched to the tempo of the loop
 *         (docs/audio/Loop_Konzept.md §4p; decision Patrik WV1-1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound, without engine, without a Qt application. The "file": 2 s, the first second a tone with
 * overtones (220 Hz), the second silent.
 * - The factor: tempo of the loop divided by the reference tempo, only with *Follow tempo*; in the name `;tempo:`.
 * - Factor 2 and 0.5: the tone lies in the pattern half or twice as long, the pitch stays —
 *   with *General* and *Voice*.
 * - The placement stays in steps; a tempo change of the loop yields a different sound.
 * - Factor exactly 1 (reference tempo = tempo of the loop): bit for bit as without *Follow tempo*.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"  // patternIn
#include "loop/Loop.hpp"
#include "loop/PYin.hpp"
#include "loop/WaveSound.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// Two seconds: the first a tone with overtones (220 Hz, 1 / k up to 5 kHz), the second silent.
std::vector<float> file()
{
    std::vector<float> d(static_cast<std::size_t>(2 * 2 * kRate), 0.0f);
    for (std::int64_t i = 0; i < kRate; ++i)
    {
        double w = 0.0;
        for (int k = 1; k * 220.0 < 5000.0; ++k) w += std::sin(2.0 * std::numbers::pi * k * 220.0 * static_cast<double>(i) / kRate) / k;
        d[static_cast<std::size_t>(2 * i)] = d[static_cast<std::size_t>(2 * i + 1)] = static_cast<float>(0.2 * w);
    }
    return d;
}

/// A loop: `bpm`, 4/4, four steps per beat; a wave pattern of one bar with reference tempo
/// `reference`, *Follow tempo* `follows`, placement `offset` steps.
Loop waveLoop(double bpm, double reference, bool follows, double offset = 0.0, PitchKind kind = PitchKind::General)
{
    Loop loop;
    loop.bpm = bpm;
    Pattern m;
    m.name = QStringLiteral("Voc");
    m.kind = PatternKind::Wave;
    m.bars = 1;
    m.wave.file = QStringLiteral("C:/x/voc.wav");
    m.wave.referenceBpm = reference;
    m.wave.followsTempo = follows;
    m.wave.offset = offset;
    m.wave.pitchKind = kind;
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("Vocals"), true, {{QStringLiteral("Voc"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

double effective(const std::vector<float>& d, double from, double to)
{
    const auto a = static_cast<std::size_t>(from * kRate);
    const auto b = std::min(d.size() / 2, static_cast<std::size_t>(to * kRate));
    double sum = 0.0;
    for (std::size_t i = a; i < b; ++i) sum += static_cast<double>(d[2 * i]) * d[2 * i];
    return b > a ? std::sqrt(sum / static_cast<double>(b - a)) : 0.0;
}

double rootNote(const std::vector<float>& d, double from, double to)
{
    const std::vector<float> piece(d.begin() + static_cast<std::ptrdiff_t>(2 * std::llround(from * kRate)),
                                    d.begin() + static_cast<std::ptrdiff_t>(2 * std::llround(to * kRate)));
    std::vector<float> hz;
    for (const float f : measurePitchContour(piece, kRate).hz)
        if (f > 0.0f) hz.push_back(f);
    if (hz.empty()) return 0.0;
    std::nth_element(hz.begin(), hz.begin() + static_cast<std::ptrdiff_t>(hz.size() / 2), hz.end());
    return hz[hz.size() / 2];
}

Sound computed(const Loop& loop)
{
    WaveSound w;
    REQUIRE(parseWaveSound(loop.soundNames().front(), w));
    return computeWave(w, file(), kRate);
}

}  // namespace

TEST_SUITE("LoopFollowsTempo")
{
    TEST_CASE("Loop Follow tempo 15j: the factor and the name")
    {
        WaveSpec w;
        w.referenceBpm = 60.0;
        CHECK(waveTempoFactor(w, 120.0) == 1.0);  // off: in the original
        w.followsTempo = true;
        CHECK(waveTempoFactor(w, 120.0) == 2.0);
        CHECK(waveTempoFactor(w, 45.0) == 0.75);
        CHECK(waveTempoFactor(w, 0.0) == 1.0);

        const QString out = waveLoop(120.0, 60.0, false).soundNames().front();
        const QString on = waveLoop(120.0, 60.0, true).soundNames().front();
        CHECK_FALSE(out.contains(QStringLiteral(";tempo:")));
        CHECK(on.contains(QStringLiteral(";tempo:2|")));
        WaveSound k;
        REQUIRE(parseWaveSound(on, k));
        CHECK(k.tempo == 2.0);
        CHECK(waveSoundName(k) == on);
        // with Voice
        const QString voice = waveLoop(120.0, 60.0, true, 0.0, PitchKind::Voice).soundNames().front();
        CHECK(voice.contains(QStringLiteral(";tempo:2;voice|")));
        REQUIRE(parseWaveSound(voice, k));
        CHECK(k.voice);
        // a tempo change of the loop yields a different sound, so does the reference tempo
        CHECK(waveLoop(90.0, 60.0, true).soundNames().front().contains(QStringLiteral(";tempo:1.5|")));
        CHECK(waveLoop(120.0, 80.0, true).soundNames().front().contains(QStringLiteral(";tempo:1.5|")));
        // broken
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;tempo:0|C:/x"), k));
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;tempo:1|C:/x"), k));
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;tempo:2;100:3|C:/x"), k));
    }

    TEST_CASE("Loop Follow tempo 15j: a factor of exactly 1 sounds bit for bit like off")
    {
        const Loop out = waveLoop(120.0, 120.0, false);
        const Loop on = waveLoop(120.0, 120.0, true);
        CHECK(on.soundNames() == out.soundNames());
        CHECK(computed(on).data == computed(out).data);
    }

    TEST_CASE("Loop Follow tempo 15j: twice and half as fast and the pitch stays")
    {
        for (const PitchKind kind : {PitchKind::General, PitchKind::Voice})
        {
            CAPTURE(static_cast<int>(kind));
            // 120 BPM, reference 60: factor 2 — the tone (1 s of the file) lies in 0 … 0.5 s of the pattern
            const Sound fast = computed(waveLoop(120.0, 60.0, true, 0.0, kind));
            CHECK(fast.frames() == kRate);  // the 2 s of the file in 1 s, the pattern is 2 s long
            CHECK(effective(fast.data, 0.1, 0.4) > 0.1);
            CHECK(effective(fast.data, 0.6, 0.9) < 0.01);
            CHECK(std::abs(1200.0 * std::log2(rootNote(fast.data, 0.1, 0.4) / 220.0)) < 5.0);
            // 60 BPM, reference 120: factor 0.5 — the tone in 0 … 2 s of the pattern (4 s long)
            const Sound slow = computed(waveLoop(60.0, 120.0, true, 0.0, kind));
            CHECK(slow.frames() == 4 * kRate);
            CHECK(effective(slow.data, 0.2, 1.8) > 0.1);
            CHECK(effective(slow.data, 2.2, 3.8) < 0.01);
            CHECK(std::abs(1200.0 * std::log2(rootNote(slow.data, 0.5, 1.5) / 220.0)) < 5.0);
        }
    }

    TEST_CASE("Loop Follow tempo 15j: the placement stays in steps and more of the file is needed")
    {
        // four steps at 120 BPM = 0.5 s: the tone starts there, stretched to 0.5 s
        const Sound late = computed(waveLoop(120.0, 60.0, true, 4.0));
        CHECK(effective(late.data, 0.05, 0.45) == 0.0);
        CHECK(effective(late.data, 0.6, 0.9) > 0.1);
        CHECK(effective(late.data, 1.1, 1.4) < 0.01);
        // a pickup bar: two steps (0.25 s) earlier — at factor 2 the first half second of the
        // file falls before the start, of the tone 0.5 s of file = 0.25 s in the pattern remain
        const Sound early = computed(waveLoop(120.0, 60.0, true, -2.0));
        CHECK(effective(early.data, 0.05, 0.2) > 0.1);
        CHECK(effective(early.data, 0.3, 0.45) < 0.01);
        // this much of the file the sound needs: the pattern (2 s) times 2
        WaveSound w;
        REQUIRE(parseWaveSound(waveLoop(120.0, 60.0, true).soundNames().front(), w));
        CHECK(waveNeededSeconds(w) == doctest::Approx(4.01));
    }
}
