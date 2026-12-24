/**
 ****************************************************************************************
 * @file   test_ComposerLautheit.cpp
 * @brief  Composer, Lautstaerke-Abgleich G3: die Messung nach EBU R128 und die
 *         Belege vor dem Dialog (docs/ui/Composer_Konzept.md §9g)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine.
 *
 * - Die Messung an gerechneten Toenen: die Faelle 1 bis 5 aus EBU Tech 3341
 *   (Fassung 2023, Tabelle 1 „Minimum requirements test signals", gedruckte
 *   Seite 8) — Stereo-Sinus 1000 Hz, je Kanal die genannte Spitze, gleichphasig;
 *   erwartet die genannte integrierte Lautheit ±0,1 LU. Dazu die Spitze, Stille,
 *   stueckweises Fuettern und warum es R128 ist (der Bass zaehlt weniger).
 * - Seit S139 (Stufe 27a, die Messung liegt jetzt unter `audio/`): die Maxima
 *   der Momentary- und Short-term-Lautheit an den Faellen 1, 2, 9, 10, 12, 13
 *   derselben Tabelle.
 * - Beleg zu L3b a: je mitgeliefertem Loop gleicht ein Durchlauf dem naechsten?
 *   Gerechnet werden drei Durchlaeufe am Stueck, verglichen der zweite mit dem
 *   dritten; der erste faengt ohne Nachklang an und wird nur gemeldet.
 * - Rechenzeit: zehn Minuten Ton messen (meldet nur Zahlen; nur unter
 *   Release-clang aussagekraeftig).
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

/// Ein Stueck Stereo-Sinus: `sekunden` lang, je Kanal die Spitze `dbfs`
/// (unter −150 dBFS: Stille), beide Kanaele gleichphasig.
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
            // 3: 10 s −36, 60 s −23, 10 s −36 → −23,0 (das relative Gate nimmt die leisen Teile heraus)
            CHECK(std::abs(measureLoudness(sinus({{10.0, -36.0}, {60.0, -23.0}, {10.0, -36.0}}, rate), rate).lufs +
                           23.0) <= 0.1);
            // 4: dazu je 10 s −72 vorn und hinten → −23,0 (das absolute Gate)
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

    // S139, Stufe 27a: Momentary und Short-term (EBU Tech 3341, 2023, Tabelle 1, gedruckte Seite 8).
    // Die Faelle fuer Messungen an Dateien („file-based meters"): 10 und 13 je Abschnitt eine eigene
    // Messung — der Ton liegt um i * 0,15 s bzw. i * 20 ms versetzt und ist genau so lang wie das
    // Fenster; nur ein Fenster, das je Abtastwert gleitet, trifft ihn ganz. 11 und 14 sind fuer
    // laufende Anzeigen („live meters") und hier nicht nachgestellt.
    TEST_CASE("Loudness: Momentary and Short-term — the cases 1; 2; 9; 10; 12; 13 from EBU Tech 3341")
    {
        for (const int rate : {48000, 44100})
        {
            CAPTURE(rate);
            // 1 und 2: M, S = −23,0 bzw. −33,0 LUFS
            const Loudness one = measureLoudness(sinus({{20.0, -23.0}}, rate), rate);
            CHECK(std::abs(one.momentaryMaxLufs + 23.0) <= 0.1);
            CHECK(std::abs(one.shortTermMaxLufs + 23.0) <= 0.1);
            const Loudness two = measureLoudness(sinus({{20.0, -33.0}}, rate), rate);
            CHECK(std::abs(two.momentaryMaxLufs + 33.0) <= 0.1);
            CHECK(std::abs(two.shortTermMaxLufs + 33.0) <= 0.1);

            // 9: (1,34 s bei −20, 1,66 s bei −30) fuenfmal — S = −23,0, gleich nach 3 s, also auch das Maximum
            std::vector<Tone> nine;
            for (int i = 0; i < 5; ++i)
            {
                nine.push_back({1.34, -20.0});
                nine.push_back({1.66, -30.0});
            }
            CHECK(std::abs(measureLoudness(sinus(nine, rate), rate).shortTermMaxLufs + 23.0) <= 0.1);

            // 12: (0,18 s bei −20, 0,22 s bei −30) 25-mal — M = −23,0 nach 1 s, also auch das Maximum
            std::vector<Tone> twelve;
            for (int i = 0; i < 25; ++i)
            {
                twelve.push_back({0.18, -20.0});
                twelve.push_back({0.22, -30.0});
            }
            CHECK(std::abs(measureLoudness(sinus(twelve, rate), rate).momentaryMaxLufs + 23.0) <= 0.1);

            // 10: je Abschnitt i * 0,15 s Stille, 3 s bei −23, 1 s Stille → Max S = −23,0
            // 13: je Abschnitt i * 20 ms Stille, 400 ms bei −23, 1 s Stille → Max M = −23,0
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
        // kuerzer als 3 s: kein Short-term, aber Momentary
        const Loudness brief = measureLoudness(sinus({{1.0, -23.0}}, rate), rate);
        CHECK(brief.shortTermMaxLufs == kLufsSilence);
        CHECK(std::abs(brief.momentaryMaxLufs + 23.0) <= 0.1);
        // kuerzer als 0,4 s: keines
        CHECK(measureLoudness(sinus({{0.3, -10.0}}, rate), rate).momentaryMaxLufs == kLufsSilence);
        // Stille: keines
        const Loudness still = measureLoudness(std::vector<float>(2 * rate * 4, 0.0f), rate);
        CHECK(still.momentaryMaxLufs == kLufsSilence);
        CHECK(still.shortTermMaxLufs == kLufsSilence);
        // ein lauter Schlag in langer Stille: das Maximum haengt nicht an der Laenge der Stille
        const Loudness strike = measureLoudness(sinus({{30.0, -200.0}, {0.4, -14.0}, {30.0, -200.0}}, rate), rate);
        CHECK(std::abs(strike.momentaryMaxLufs + 14.0) <= 0.1);
        // stueckweise in ungeraden Happen wie am Stueck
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
        // alles unter −70 LUFS zaehlt als Stille
        CHECK(measureLoudness(sinus({{5.0, -80.0}}, rate), rate).silence);
        // kuerzer als ein Block von 400 ms: keine Lautheit, aber eine Spitze
        const Loudness brief = measureLoudness(sinus({{0.3, -10.0}}, rate), rate);
        CHECK(brief.silence);
        CHECK(brief.peakDb == doctest::Approx(-10.0).epsilon(0.01));

        // stueckweise in ungeraden Happen wie am Stueck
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
