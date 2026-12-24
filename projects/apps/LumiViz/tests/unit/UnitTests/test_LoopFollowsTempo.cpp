/**
 ****************************************************************************************
 * @file   test_LoopFolgtTempo.cpp
 * @brief  Loop, Stufe 15j: *Follow tempo* — ein Wave-Muster auf das Tempo des Loops gedehnt
 *         (docs/audio/Loop_Konzept.md §4p; Entscheid Patrik WV1-1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Die „Datei“: 2 s, die erste Sekunde ein Ton mit
 * Obertoenen (220 Hz), die zweite still.
 * - Der Faktor: Tempo des Loops durch Bezugstempo, nur mit *Follow tempo*; im Namen `;tempo:`.
 * - Faktor 2 und 0,5: der Ton liegt halb bzw. doppelt so lang im Muster, die Tonhoehe bleibt —
 *   mit *General* und *Voice*.
 * - Die Lage bleibt in Schritten; ein Tempowechsel des Loops gibt einen anderen Klang.
 * - Faktor genau 1 (Bezugstempo = Tempo des Loops): Bit fuer Bit wie ohne *Follow tempo*.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"  // musterIn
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

/// Zwei Sekunden: die erste ein Ton mit Obertoenen (220 Hz, 1 / k bis 5 kHz), die zweite still.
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

/// Ein Loop: `bpm`, 4/4, vier Schritte je Schlag; ein Wave-Muster von einem Takt mit Bezugstempo
/// `bezug`, *Follow tempo* `folgt`, Lage `versatz` Schritte.
Loop waveLoop(double bpm, double reference, bool follows, double offset = 0.0, PitchKind art = PitchKind::General)
{
    Loop loop;
    loop.bpm = bpm;
    Pattern m;
    m.name = QStringLiteral("Voc");
    m.art = PatternKind::Wave;
    m.bars = 1;
    m.wave.file = QStringLiteral("C:/x/voc.wav");
    m.wave.referenceBpm = reference;
    m.wave.followsTempo = follows;
    m.wave.offset = offset;
    m.wave.pitchKind = art;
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
        CHECK(waveTempoFactor(w, 120.0) == 1.0);  // aus: im Original
        w.followsTempo = true;
        CHECK(waveTempoFactor(w, 120.0) == 2.0);
        CHECK(waveTempoFactor(w, 45.0) == 0.75);
        CHECK(waveTempoFactor(w, 0.0) == 1.0);

        const QString out = waveLoop(120.0, 60.0, false).soundNames().front();
        const QString an = waveLoop(120.0, 60.0, true).soundNames().front();
        CHECK_FALSE(out.contains(QStringLiteral(";tempo:")));
        CHECK(an.contains(QStringLiteral(";tempo:2|")));
        WaveSound k;
        REQUIRE(parseWaveSound(an, k));
        CHECK(k.tempo == 2.0);
        CHECK(waveSoundName(k) == an);
        // mit Voice
        const QString voice = waveLoop(120.0, 60.0, true, 0.0, PitchKind::Voice).soundNames().front();
        CHECK(voice.contains(QStringLiteral(";tempo:2;voice|")));
        REQUIRE(parseWaveSound(voice, k));
        CHECK(k.voice);
        // ein Tempowechsel des Loops gibt einen anderen Klang, das Bezugstempo auch
        CHECK(waveLoop(90.0, 60.0, true).soundNames().front().contains(QStringLiteral(";tempo:1.5|")));
        CHECK(waveLoop(120.0, 80.0, true).soundNames().front().contains(QStringLiteral(";tempo:1.5|")));
        // kaputt
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;tempo:0|C:/x"), k));
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;tempo:1|C:/x"), k));
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;tempo:2;100:3|C:/x"), k));
    }

    TEST_CASE("Loop Follow tempo 15j: a factor of exactly 1 sounds bit for bit like off")
    {
        const Loop out = waveLoop(120.0, 120.0, false);
        const Loop an = waveLoop(120.0, 120.0, true);
        CHECK(an.soundNames() == out.soundNames());
        CHECK(computed(an).data == computed(out).data);
    }

    TEST_CASE("Loop Follow tempo 15j: twice and half as fast and the pitch stays")
    {
        for (const PitchKind art : {PitchKind::General, PitchKind::Voice})
        {
            CAPTURE(static_cast<int>(art));
            // 120 BPM, Bezug 60: Faktor 2 — der Ton (1 s der Datei) liegt in 0 … 0,5 s des Musters
            const Sound fast = computed(waveLoop(120.0, 60.0, true, 0.0, art));
            CHECK(fast.frames() == kRate);  // die 2 s der Datei in 1 s, das Muster ist 2 s lang
            CHECK(effective(fast.data, 0.1, 0.4) > 0.1);
            CHECK(effective(fast.data, 0.6, 0.9) < 0.01);
            CHECK(std::abs(1200.0 * std::log2(rootNote(fast.data, 0.1, 0.4) / 220.0)) < 5.0);
            // 60 BPM, Bezug 120: Faktor 0,5 — der Ton in 0 … 2 s des Musters (4 s lang)
            const Sound slow = computed(waveLoop(60.0, 120.0, true, 0.0, art));
            CHECK(slow.frames() == 4 * kRate);
            CHECK(effective(slow.data, 0.2, 1.8) > 0.1);
            CHECK(effective(slow.data, 2.2, 3.8) < 0.01);
            CHECK(std::abs(1200.0 * std::log2(rootNote(slow.data, 0.5, 1.5) / 220.0)) < 5.0);
        }
    }

    TEST_CASE("Loop Follow tempo 15j: the placement stays in steps and more of the file is needed")
    {
        // vier Schritte bei 120 BPM = 0,5 s: der Ton beginnt dort, gedehnt auf 0,5 s
        const Sound late = computed(waveLoop(120.0, 60.0, true, 4.0));
        CHECK(effective(late.data, 0.05, 0.45) == 0.0);
        CHECK(effective(late.data, 0.6, 0.9) > 0.1);
        CHECK(effective(late.data, 1.1, 1.4) < 0.01);
        // ein Auftakt: zwei Schritte (0,25 s) frueher — bei Faktor 2 faellt die erste halbe Sekunde der
        // Datei vor den Anfang, vom Ton bleiben 0,5 s Datei = 0,25 s im Muster
        const Sound early = computed(waveLoop(120.0, 60.0, true, -2.0));
        CHECK(effective(early.data, 0.05, 0.2) > 0.1);
        CHECK(effective(early.data, 0.3, 0.45) < 0.01);
        // so viel der Datei braucht der Klang: das Muster (2 s) mal 2
        WaveSound w;
        REQUIRE(parseWaveSound(waveLoop(120.0, 60.0, true).soundNames().front(), w));
        CHECK(waveNeededSeconds(w) == doctest::Approx(4.01));
    }
}
