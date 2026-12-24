/**
 ****************************************************************************************
 * @file   test_LoopAutotune.cpp
 * @brief  Loop, stage 15i: computing the lane Autotune (docs/audio/Loop_Konzept.md §4p;
 *         decisions Patrik WV4 a, WV9 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound, without engine, without a Qt application.
 * - The correction per frame on a constructed contour: Strength, Speed (95 % after Speed), an
 *   unvoiced frame holds, outside it dies away.
 * - *Detect notes*: key, hysteresis against vibrato, a short gap belongs to the note, short notes
 *   are dropped, one voice detected.
 * - Replacing in the range, splitting, joining.
 * - The name of the sound: sections in it, read back exactly; without sections as before.
 * - Computed: a sung tone 30 cents too high lands on the target tone — with *General* and
 *   *Voice*, with the lane Pitch added; and through the tone job as in the program.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Autotune.hpp"
#include "loop/Editing.hpp"  // patternIn
#include "loop/Loop.hpp"
#include "loop/PYin.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"
#include "loop/WaveSound.hpp"
#include "PitchFolder.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// A constructed contour: per frame (256 at 44.1 kHz) the frequency from `hz(t)`, 0 = unvoiced.
template <typename F>
PitchContour contourFrom(double seconds, F hz)
{
    PitchContour v;
    v.rate = kRate;
    v.step = 256;
    const auto frame = static_cast<std::size_t>(seconds * kRate / 256.0);
    for (std::size_t k = 0; k < frame; ++k)
    {
        const double f = hz(v.timeS(k));
        v.hz.push_back(static_cast<float>(f));
        v.voiced.push_back(f > 0.0 ? 0.9f : 0.0f);
    }
    return v;
}

double hzOf(double midi)
{
    return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
}

/// A sung tone with overtones (1 / k up to 5 kHz), `hz(t)`, stereo.
template <typename F>
std::vector<float> tone(double seconds, F hz)
{
    const auto n = static_cast<std::int64_t>(seconds * kRate);
    std::vector<float> d(static_cast<std::size_t>(2 * n));
    double phase = 0.0;
    for (std::int64_t i = 0; i < n; ++i)
    {
        const double f = hz(static_cast<double>(i) / kRate);
        phase += 2.0 * std::numbers::pi * f / kRate;
        double w = 0.0;
        for (int k = 1; k * f < 5000.0; ++k) w += std::sin(k * phase) / k;
        d[static_cast<std::size_t>(2 * i)] = d[static_cast<std::size_t>(2 * i + 1)] = static_cast<float>(0.2 * w);
    }
    return d;
}

/// The fundamental in the middle of a sound (pYIN, median of the sung frames).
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

double cent(double actual, double target)
{
    return 1200.0 * std::log2(actual / target);
}

/// A loop with a wave pattern over the whole file (2 s = one bar at 120 BPM, 4/4).
Loop waveLoop(const QString& file, const std::vector<AutotuneSection>& sections)
{
    Loop loop;
    loop.bpm = 120.0;
    Pattern m;
    m.name = QStringLiteral("Voc");
    m.kind = PatternKind::Wave;
    m.bars = 1;
    m.wave.file = file;
    m.wave.autotune.sections = sections;
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("Vocals"), true, {{QStringLiteral("Voc"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("LoopAutotune")
{
    TEST_CASE("Loop Autotune 15i Correction: Strength; Speed; silent frames; release")
    {
        // A4 30 cents too high, 2 s; unvoiced from 0.5 s to 0.6 s
        const PitchContour v = contourFrom(2.0, [](double t) { return t >= 0.5 && t < 0.6 ? 0.0 : hzOf(69.3); });
        const auto frameAt = [&v](double t) { return static_cast<std::size_t>(t * v.rate / v.step); };
        SUBCASE("Speed 0 and Strength 1: exactly to the target tone and 0 outside")
        {
            const std::vector<double> k = autotuneCorrection({{0.2, 1.5, 69, 0, 1.0, 0.0}}, v);
            REQUIRE(k.size() == v.hz.size());
            CHECK(k[frameAt(0.1)] == 0.0);
            CHECK(k[frameAt(0.3)] == doctest::Approx(-0.3));
            CHECK(k[frameAt(0.55)] == doctest::Approx(-0.3));  // unvoiced: held
            CHECK(k[frameAt(1.6)] == 0.0);
            CHECK(autotuneAt(k, v, 0.3) == doctest::Approx(-0.3));
            CHECK(autotuneAt(k, v, 5.0) == 0.0);
        }
        SUBCASE("Strength 0.5 and a target tone with cents")
        {
            const std::vector<double> k = autotuneCorrection({{0.2, 1.5, 69, 10, 0.5, 0.0}}, v);
            CHECK(k[frameAt(0.3)] == doctest::Approx(0.5 * (69.1 - 69.3)));
        }
        SUBCASE("Speed 120 ms: after 120 ms 95 % of the way and then decayed")
        {
            const std::vector<double> k = autotuneCorrection({{0.2, 1.0, 69, 0, 1.0, 120.0}}, v);
            const std::size_t start = frameAt(0.2) + 1;  // the first frame in the section
            const std::size_t to = start + static_cast<std::size_t>(std::lround(0.12 * v.rate / v.step));
            CHECK(std::abs(k[to]) == doctest::Approx(0.3 * 0.95).epsilon(0.03));
            CHECK(std::abs(k[start]) < 0.3 * 0.2);
            CHECK(std::abs(k[frameAt(1.0) + 1]) > 0.2);  // dies away (τ 40 ms), does not jump
            CHECK(std::abs(k[frameAt(1.5)]) < 0.001);
        }
    }

    TEST_CASE("Loop Autotune 15i Detect notes: key; hysteresis; gaps; short notes; one voice")
    {
        Autotune defaults;
        defaults.strength = 0.8;
        defaults.speedMs = 30.0;
        // 0–0.5 C4 +20 cents; 30 ms unvoiced; 0.53–1.0 C4 −10; 0.2 s unvoiced; 1.2–1.8 E4 with vibrato ±60 cents
        // (past the middle to E♭ and F — the hysteresis holds E);
        // in between 1.5–1.55 an F4 (too short); 1.9–2.4 C#4 +10
        const PitchContour v = contourFrom(2.5, [](double t) {
            if (t < 0.5) return hzOf(60.2);
            if (t < 0.53) return 0.0;
            if (t < 1.0) return hzOf(59.9);
            if (t < 1.2) return 0.0;
            if (t >= 1.5 && t < 1.55) return hzOf(65.0);
            if (t < 1.8) return hzOf(64.0 + 0.6 * std::sin(2.0 * std::numbers::pi * 5.5 * t));
            if (t < 1.9) return 0.0;
            return hzOf(61.1);
        });
        SUBCASE("chromatic")
        {
            const NoteDetection n = detectNotes(v, defaults, 0.0, 2.5);
            REQUIRE(n.sections.size() == 4);
            CHECK(n.sections[0].targetPitch == 60);  // the short gap belongs to the note
            CHECK(n.sections[0].start == doctest::Approx(0.0).epsilon(0.01));
            CHECK(n.sections[0].end == doctest::Approx(1.0).epsilon(0.01));
            CHECK(n.sections[0].strength == 0.8);
            CHECK(n.sections[0].speedMs == 30.0);
            CHECK(n.sections[1].targetPitch == 64);  // vibrato stays E4
            CHECK(n.sections[1].start == doctest::Approx(1.2).epsilon(0.01));
            CHECK(n.sections[2].targetPitch == 64);  // the short F4 was dropped, E4 continues
            CHECK(n.sections[3].targetPitch == 61);
            CHECK(n.singleVoice);
        }
        SUBCASE("C major: C#4 +10 goes to D4")
        {
            defaults.scale = Scale::Dur;
            const NoteDetection n = detectNotes(v, defaults, 1.85, 2.5);
            REQUIRE(n.sections.size() == 1);
            CHECK(n.sections[0].targetPitch == 62);
        }
        SUBCASE("only within the range")
        {
            const NoteDetection n = detectNotes(v, defaults, 0.2, 0.4);
            REQUIRE(n.sections.size() == 1);
            CHECK(n.sections[0].start == doctest::Approx(0.2).epsilon(0.02));
            CHECK(n.sections[0].end == doctest::Approx(0.4).epsilon(0.02));
        }
        SUBCASE("silence is not a voice")
        {
            const NoteDetection n = detectNotes(contourFrom(1.0, [](double) { return 0.0; }), defaults, 0.0, 1.0);
            CHECK(n.sections.empty());
            CHECK_FALSE(n.singleVoice);
        }
        CHECK(nearestTone(61.1, 0, Scale::Minor) == 62);  // C minor: C, D, E♭ … — D is 0.9 away, C 1.1
        CHECK(inKey(70, 0, Scale::Minor));               // B
        CHECK_FALSE(inKey(71, 0, Scale::Minor));         // H
        CHECK(inKey(66, 7, Scale::Dur));                // G-Dur: Fis
    }

    TEST_CASE("Loop Autotune 15i Editing: replace in the range; split; connect")
    {
        Autotune at;
        at.sections = {{0.0, 1.0, 60, 0, 1.0, 0.0}, {1.0, 2.0, 62, 0, 0.5, 10.0}, {2.0, 3.0, 64, 0, 1.0, 0.0}};
        Autotune a = at;
        replaceSections(a, {{1.2, 1.8, 67, 0, 1.0, 0.0}}, 0.5, 2.5);
        REQUIRE(a.sections.size() == 3);
        CHECK(a.sections[0] == AutotuneSection{0.0, 0.5, 60, 0, 1.0, 0.0});
        CHECK(a.sections[1] == AutotuneSection{1.2, 1.8, 67, 0, 1.0, 0.0});
        CHECK(a.sections[2] == AutotuneSection{2.5, 3.0, 64, 0, 1.0, 0.0});

        Autotune t = at;
        CHECK(splitSection(t, 1.5));
        REQUIRE(t.sections.size() == 4);
        CHECK(t.sections[1].end == 1.5);
        CHECK(t.sections[2] == AutotuneSection{1.5, 2.0, 62, 0, 0.5, 10.0});
        CHECK_FALSE(splitSection(t, 1.51));  // too close to the edge
        CHECK_FALSE(splitSection(t, 5.0));   // none there
        CHECK(joinSections(t, 1));
        CHECK(t.sections == at.sections);
        CHECK_FALSE(joinSections(t, 2));
    }

    TEST_CASE("Loop Autotune 15i Name: the sections come back exactly; without them as before")
    {
        const Loop without = waveLoop(QStringLiteral("C:/x/voc.wav"), {});
        const Loop with = waveLoop(QStringLiteral("C:/x/voc.wav"), {{0.25, 1.125, 57, -12, 0.75, 33.5}, {1.5, 1.75, 60, 0, 0.0, 0.0}});
        const QString nameWithout = without.soundNames().front();
        const QString nameWith = with.soundNames().front();
        CHECK_FALSE(nameWithout.contains(QStringLiteral(";at:")));
        CHECK(nameWith.contains(QStringLiteral(";at:0.25:1.125:57:-12:0.75:33.5")));
        CHECK_FALSE(nameWith.contains(QStringLiteral(":60:0:0:0")));  // Strength 0 does nothing, is not written
        WaveSound w;
        REQUIRE(parseWaveSound(nameWith, w));
        REQUIRE(w.autotune.size() == 1);
        CHECK(w.autotune[0] == AutotuneSection{0.25, 1.125, 57, -12, 0.75, 33.5});
        CHECK(waveSoundName(w) == nameWith);
        // with Voice
        Loop voice = with;
        patternIn(voice, QStringLiteral("Voc"))->wave.pitchKind = PitchKind::Voice;
        CHECK(voice.soundNames().front().endsWith(QStringLiteral(";voice|C:/x/voc.wav")));
        WaveSound s;
        REQUIRE(parseWaveSound(voice.soundNames().front(), s));
        CHECK(s.voice);
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:0,0,0,1000,0,0,0;at:1:2:3|C:/x"), w));
    }

    TEST_CASE("Loop Autotune 15i Computed: the sung tone lands on the target tone")
    {
        // A3 30 cents too high, 2 s
        const std::vector<float> file = tone(2.0, [](double) { return hzOf(57.3); });
        const PitchContour contour = measurePitchContour(file, kRate);
        for (const bool voice : {false, true})
        {
            CAPTURE(voice);
            WaveSound w;
            w.lengthMs = 2000.0;
            w.autotune = {{0.0, 2.0, 57, 0, 1.0, 0.0}};
            w.voice = voice;
            const Sound sound = computeWave(w, file, kRate, &contour);
            REQUIRE(sound.frames() == 2 * kRate);
            CHECK(std::abs(cent(rootNote(sound.data, 0.5, 1.5), hzOf(57.0))) < 3.0);
            // without a contour Autotune has no effect
            CHECK(computeWave(w, file, kRate).data == file);
            // with the lane Pitch added: +2 semitones on the target tone
            w.pitch = {{0.0, 2.0}};
            const Sound higher = computeWave(w, file, kRate, &contour);
            CHECK(std::abs(cent(rootNote(higher.data, 0.5, 1.5), hzOf(59.0))) < 3.0);
            // Strength 0.5: halfway there
            w.pitch.clear();
            w.autotune[0].strength = 0.5;
            const Sound half = computeWave(w, file, kRate, &contour);
            CHECK(cent(rootNote(half.data, 0.5, 1.5), hzOf(57.0)) == doctest::Approx(15.0).epsilon(0.2));
        }
    }

    TEST_CASE("Loop Autotune 15i Tone job: measures the file; remembers the contour; computes like computeWave")
    {
        PitchFolder pitch;
        toneCache().clear();
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = QDir(folder.path()).filePath(QStringLiteral("voc.wav"));
        {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));  // reading goes through the decoder
            f.write("autotune");
        }
        const std::vector<float> file = tone(2.0, [](double) { return hzOf(57.3); });
        int times = 0;
        const Decoder decoder = [&](const QString&, int rate, double) {
            ++times;
            REQUIRE(rate == kRate);
            return file;
        };
        const Loop loop = waveLoop(filePath, {{0.0, 2.0, 57, 0, 1.0, 0.0}});
        ToneJob job(loop.soundNames(), kRate, decoder);
        job.computeHere();
        CHECK(job.report().isEmpty());
        REQUIRE(job.sounds().size() == 1);
        REQUIRE(job.sounds()[0] != nullptr);
        WaveSound w;
        REQUIRE(parseWaveSound(loop.soundNames().front(), w));
        const PitchContour contour = measurePitchContour(file, kRate);
        CHECK(job.sounds()[0]->data == computeWave(w, file, kRate, &contour).data);
        CHECK(times == 2);  // once the excerpt, once the whole file for pYIN
        // the contour lies in the folder `pitch`
        CHECK(QDir(pitch.folder.path()).entryList({QStringLiteral("*.lvpitch")}, QDir::Files).size() == 1);
        toneCache().clear();
    }
}
