/**
 ****************************************************************************************
 * @file   test_ComposerBegrenzer.cpp
 * @brief  Composer, Lautstaerke-Abgleich G4: der Limiter als Baustein
 *         (audio/Begrenzer, docs/ui/Composer_Konzept.md §9g, L4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Geprueft wird: unter der Decke
 * Bit fuer Bit gleich, um die Vorschau verzoegert; darueber nie ueber der
 * Decke; beide Kanaele gleich begrenzt; nach einer Spitze zurueck auf genau 1;
 * die Verstaerkung springt nicht (S130, L2-1 b); stueckweise wie am Stueck.
 * Der Limiter an der echten Engine steht in test_ComposerNahtMixer.cpp.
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

/// Stereo-Sinus, links mit `amplitudeL`, rechts mit `amplitudeR`.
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

float peak(const std::vector<float>& values, std::size_t ab = 0)
{
    float s = 0.0f;
    for (std::size_t i = ab; i < values.size(); ++i) s = std::max(s, std::abs(values[i]));
    return s;
}

}  // namespace

TEST_SUITE("ComposerLimiter")
{
    TEST_CASE("Limiter: below the ceiling the same bit for bit and only about 5 ms later")
    {
        std::vector<float> tone = sinus(2.0, 0.9, 0.7);
        tone[1000] = MasterLimiter::kCeiling;  // genau auf der Decke greift er nicht
        const std::vector<float> previous = tone;
        MasterLimiter b(kRate);
        const std::size_t v = b.delayFrames();
        CHECK(v >= static_cast<std::size_t>(0.004 * kRate));
        CHECK(v <= static_cast<std::size_t>(0.006 * kRate));
        b.process(tone.data(), tone.size() / 2);
        // vorn Stille, danach der Ton um v Frames versetzt, Bit fuer Bit
        CHECK(peak(std::vector<float>(tone.begin(), tone.begin() + static_cast<std::ptrdiff_t>(2 * v))) == 0.0f);
        CHECK(std::memcmp(tone.data() + 2 * v, previous.data(), (tone.size() - 2 * v) * sizeof(float)) == 0);
        CHECK(b.gain() == 1.0);
        CHECK(b.limitedFrames() == 0);
    }

    TEST_CASE("Limiter: above it never over the ceiling; both channels equal; then back to exactly 1")
    {
        // eine Sekunde +6 dB (Amplitude 2), dann drei Sekunden −6 dB (0,5) — der
        // Rueckweg auf genau 1 dauert bei 80 ms rund 1,1 s (ln 10⁶ · 80 ms)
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
        // beide Kanaele mit demselben Faktor: das Verhaeltnis links zu rechts bleibt
        for (std::size_t i = 0; i < loudness.size() / 2; i += 997)
            if (std::abs(previous[2 * i]) > 0.1f)
                CHECK(tone[2 * (i + v) + 1] / tone[2 * (i + v)] == doctest::Approx(0.5).epsilon(1e-5));
        // die letzte Sekunde (je Frame zwei Werte): wieder Bit fuer Bit gleich, die Verstaerkung genau 1
        const std::size_t ab = previous.size() - static_cast<std::size_t>(kRate) * 2;
        CHECK(std::memcmp(tone.data() + ab, previous.data() + ab - 2 * v, (previous.size() - ab) * sizeof(float)) == 0);
        CHECK(b.gain() == 1.0);
        MESSAGE("limited frames: " << b.limitedFrames() << " of " << tone.size() / 2);
    }

    TEST_CASE("Limiter: the gain does not jump (sichttest 11; L2)")
    {
        // Stille, dann schlagartig +12 dB (Amplitude 4) bei 100 Hz, dann wieder Stille:
        // ohne Vorschau sprang die Verstaerkung in einem Frame von 1 auf rund 0,25 —
        // das knackte. Jetzt sinkt sie ueber die Vorschau.
        std::vector<float> tone(static_cast<std::size_t>(kRate) / 10 * 2, 0.0f);
        const std::vector<float> strike = sinus(0.5, 4.0, 4.0, 100.0);
        tone.insert(tone.end(), strike.begin(), strike.end());
        tone.resize(tone.size() + static_cast<std::size_t>(kRate) * 2 * 2, 0.0f);  // zwei Sekunden Stille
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
