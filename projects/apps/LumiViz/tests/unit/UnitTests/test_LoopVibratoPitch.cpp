/**
 ****************************************************************************************
 * @file   test_LoopVibratoPitch.cpp
 * @brief  Loop, Stufe 28c-1b: die Spuren Vibrato und Pitch im Ton einer Synth-Schicht
 *         (docs/audio/Spielweisen_Konzept.md §3, Entscheide Patrik S139/S140: SF4 a,
 *         SK3 a, SK10 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Engine, ohne Dateien aus dem Repo: die Toene rechnet ein
 * Sinus-Instrument, das der Test baut; gemessen wird an den Nulldurchgaengen.
 *
 * - Der Name: `:q` und `:w` mit ms und Cent (auch negativ), hin und zurueck; ohne Spuren
 *   der Name wie bis Stufe 27.
 * - Die Planung: die Spuren ueber dem Ton in ms ab dem Anschlag, ueber die Naht, hinter
 *   dem Clip der Wert dort.
 * - Pitch: die Tonhoehe folgt der Spur bis *Pitch range* (SK3 a), gemessen.
 * - Vibrato: ohne eigene Rate 5,5 Hz (SK10 a) mit der Tiefe der Spur, gemessen; die Spur
 *   auf 0 schaltet das Vibrato der Schicht ab (SF4 a).
 * - Die Datei: `pitchRange` an jeder Schicht, immer, Fassung 14.
 * - Rechenzeit: Toene je Vorkommen gegen Toene je Tonhoehe (meldet nur Zahlen).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// Ein Takt (16 Schritte, 120 BPM: ein Schritt 125 ms) des Instruments „probe" mit
/// diesen Noten, als Clip mit `mal` Wiederholungen.
Loop laneLoop(std::vector<Note> notes, int times = 1, int bars = 1)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.bars = bars;
    m.instrument = QStringLiteral("probe");
    m.notes = std::move(notes);
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, times)}}};
    loop.sanitize();
    return loop;
}

/// Ein Sinus ohne Huellkurve, die stoert: sofort voll, gehalten.
Instrument sinus(double rangeHt = kPitchRangeDefault, double vibratoHz = 0.0, double vibratoCent = 0.0)
{
    Instrument instrument;
    instrument.name = QStringLiteral("probe");
    Layer& s = instrument.layers[0];
    s.attackMs = 1.0;
    s.decayMs = 0.0;
    s.hold = 1.0;
    s.releaseMs = 20.0;
    s.pitchRangeHt = rangeHt;
    s.vibratoHz = vibratoHz;
    s.vibratoCent = vibratoCent;
    return instrument;
}

/// Die Abstaende der steigenden Nulldurchgaenge links, als Frequenzen, zwischen zwei Stellen in ms.
std::vector<double> frequencies(const Sound& sound, double fromMs, double toMs)
{
    std::vector<double> hz;
    const auto from = static_cast<std::int64_t>(fromMs * kRate / 1000.0);
    const auto to = std::min(sound.frames(), static_cast<std::int64_t>(toMs * kRate / 1000.0));
    double previous = -1.0;
    for (std::int64_t f = std::max<std::int64_t>(1, from); f < to; ++f)
    {
        const float a = sound.data[static_cast<std::size_t>(2 * (f - 1))];
        const float b = sound.data[static_cast<std::size_t>(2 * f)];
        if (a < 0.0f && b >= 0.0f)
        {
            const double position = static_cast<double>(f - 1) + a / (a - b);  // linear zwischen den Werten
            if (previous >= 0.0) hz.push_back(kRate / (position - previous));
            previous = position;
        }
    }
    return hz;
}

double mean(const std::vector<double>& values)
{
    double s = 0.0;
    for (const double w : values) s += w;
    return values.empty() ? 0.0 : s / static_cast<double>(values.size());
}

}  // namespace

TEST_SUITE("LoopVibratoPitch")
{
    TEST_CASE("Loop Vibrato Pitch 28c-1b: the name — :q and :w there and back; without lanes as before")
    {
        ToneSpec tone;
        tone.instrument = QStringLiteral("probe");
        tone.height = 69;
        tone.durationMs = 1000;
        CHECK(toneSound(tone) == toneSound(QStringLiteral("probe"), 69, 1000));
        tone.pitch = {{0, 0}, {500, -150}, {500, 200}};
        tone.vibrato = {{0, 0}, {250, 40}};
        tone.part = TonePart::Own;
        tone.endMs = 900;
        const QString name = toneSound(tone);
        CHECK(name.contains(QStringLiteral(":q0=0,500=-150,500=200")));
        CHECK(name.contains(QStringLiteral(":w0=0,250=40")));
        ToneSpec back;
        REQUIRE(parseTone(name, back));
        CHECK(back == tone);
    }

    TEST_CASE("Loop Vibrato Pitch 28c-1b: the planning — the lanes above the tone; across the seam; past the clip")
    {
        // ohne Spuren: derselbe Ton wie bis Stufe 27
        Loop without = laneLoop({Note{0, 16, 69}});
        CHECK_FALSE(playsPerOccurrence(without.pattern.front()));
        CHECK(toneSound(toneInClip(without, without.pattern.front(), 1, 0, 0)) == toneSound(QStringLiteral("probe"), 69, 2000));

        // Pitch: 0 bei 0, −1 Halbton bei 8 — ueber eine Note von 16 Schritten (2000 ms)
        Loop loop = laneLoop({Note{0, 16, 69}});
        loop.pattern.front().timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, -1.0}};
        loop.sanitize();
        CHECK(playsPerOccurrence(loop.pattern.front()));
        const ToneSpec tone = toneInClip(loop, loop.pattern.front(), 1, 0, 0);
        CHECK(tone.durationMs == 2000);
        CHECK(tone.pitch == std::vector<TonePoint>{{0, 0}, {1000, -100}, {2000, -100}});
        CHECK(tone.vibrato.empty());

        // eine Note ueber die Naht (Pedal haelt sie) — dort gilt bis zum ersten Punkt die Vorgabe (SV1 a, SPT-1):
        // die Tiefe der Schicht (`kVibratoDerSchicht`, −1), am ersten Punkt ein Sprung
        Loop seam = laneLoop({Note{12, 4, 69}}, 2);
        seam.pattern.front().timeLanes.from(ControlLane::Vibrato) = {{4.0, 20.0}, {12.0, 60.0}};
        seam.pattern.front().timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        seam.sanitize();
        const ToneSpec oversampling = toneInClip(seam, seam.pattern.front(), 2, 0, 0);
        CHECK(oversampling.durationMs == 2000);  // gehalten bis zum neuen Anschlag bei 28
        // ab 12: 60; an der Naht (16, 500 ms) 60, dann die Schicht; bei 20 (1000 ms) Sprung auf 20, bei 28 (2000 ms) 60
        CHECK(oversampling.vibrato == std::vector<TonePoint>{{0, 60}, {500, 60}, {500, -1}, {1000, -1}, {1000, 20}, {2000, 60}});
        // die Schicht setzt dort ihre Tiefe ein
        CHECK(vibratoWithLayer(oversampling.vibrato, 35.0) ==
              std::vector<TonePoint>{{0, 60}, {500, 60}, {500, 35}, {1000, 35}, {1000, 20}, {2000, 60}});
        // die letzte Wiederholung: hinter dem Clip (32) der Wert dort
        const ToneSpec last = toneInClip(seam, seam.pattern.front(), 2, 1, 0);
        CHECK(last.vibrato.back().cent == 60);

        // eine Spur Pitch, die ueberall 0 ist, faellt weg
        Loop null = laneLoop({Note{0, 4, 69}});
        null.pattern.front().timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}};
        null.sanitize();
        CHECK(toneInClip(null, null.pattern.front(), 1, 0, 0).pitch.empty());

        // Namen und Planung passen zusammen
        const Procedure procedure = plane(loop, kRate);
        REQUIRE(procedure.soundNames.size() == 1);
        CHECK(procedure.soundNames.front() == toneSound(tone));
        for (const Voice& voice : procedure.voices) CHECK(voice.sound == 0);
    }

    TEST_CASE("Loop Vibrato Pitch 28c-1b: Pitch follows the lane up to Pitch range — measured")
    {
        ToneSpec tone;
        tone.instrument = QStringLiteral("probe");
        tone.height = 69;  // 440 Hz
        tone.durationMs = 1000;
        const double a4 = 440.0;
        // ohne Spur
        CHECK(mean(frequencies(renderTone(sinus(), tone, kRate), 100.0, 900.0)) == doctest::Approx(a4).epsilon(1e-3));
        // +1 Halbton, in der Spanne
        tone.pitch = {{0, 100}};
        CHECK(mean(frequencies(renderTone(sinus(), tone, kRate), 100.0, 900.0)) ==
              doctest::Approx(a4 * std::exp2(1.0 / 12.0)).epsilon(1e-3));
        // +7 Halbtoene: mit der Vorgabe ±2 gekappt, mit ±12 ganz
        tone.pitch = {{0, 700}};
        CHECK(mean(frequencies(renderTone(sinus(2.0), tone, kRate), 100.0, 900.0)) ==
              doctest::Approx(a4 * std::exp2(2.0 / 12.0)).epsilon(1e-3));
        CHECK(mean(frequencies(renderTone(sinus(12.0), tone, kRate), 100.0, 900.0)) ==
              doctest::Approx(a4 * std::exp2(7.0 / 12.0)).epsilon(1e-3));
        // ein Fall: von 0 auf −2 Halbtoene zwischen 500 und 900 ms
        tone.pitch = {{0, 0}, {500, 0}, {900, -200}};
        const Sound fall = renderTone(sinus(), tone, kRate);
        CHECK(mean(frequencies(fall, 100.0, 450.0)) == doctest::Approx(a4).epsilon(1e-3));
        CHECK(mean(frequencies(fall, 900.0, 990.0)) == doctest::Approx(a4 * std::exp2(-2.0 / 12.0)).epsilon(2e-3));
    }

    TEST_CASE("Loop Vibrato Pitch 28c-1b: Vibrato — without its own rate 5.5 Hz with the depth of the lane; 0 switches it off")
    {
        ToneSpec tone;
        tone.instrument = QStringLiteral("probe");
        tone.height = 69;
        tone.durationMs = 2000;
        tone.vibrato = {{0, 50}};  // 50 Cent
        const std::vector<double> hz = frequencies(renderTone(sinus(), tone, kRate), 200.0, 1900.0);
        REQUIRE(hz.size() > 100);
        const double high = *std::max_element(hz.begin(), hz.end());
        const double low = *std::min_element(hz.begin(), hz.end());
        MESSAGE("Vibrato 50 ct: " << low << " to " << high << " Hz");
        // die Messung je Periode mittelt ueber eine Schwingung: etwas weniger als die volle Tiefe
        CHECK(1200.0 * std::log2(high / 440.0) == doctest::Approx(50.0).epsilon(0.05));
        CHECK(1200.0 * std::log2(440.0 / low) == doctest::Approx(50.0).epsilon(0.05));
        // die Rate: so oft geht die Frequenz in 1,7 s durch 440 Hz nach oben
        int crossings = 0;
        for (std::size_t i = 1; i < hz.size(); ++i)
            if (hz[i - 1] < 440.0 && hz[i] >= 440.0) ++crossings;
        CHECK(crossings / 1.7 == doctest::Approx(kVibratoHzDefault).epsilon(0.1));

        // eine Schicht mit eigenem Vibrato (30 ct, 6 Hz): die Spur auf 0 schaltet es ab (SF4 a)
        ToneSpec still = tone;
        still.vibrato = {{0, 0}};
        const std::vector<double> quiet = frequencies(renderTone(sinus(2.0, 6.0, 30.0), still, kRate), 200.0, 1900.0);
        CHECK(*std::max_element(quiet.begin(), quiet.end()) == doctest::Approx(440.0).epsilon(1e-3));
        // ohne Spur klingt ihr eigenes
        ToneSpec own = tone;
        own.vibrato.clear();
        const std::vector<double> isOscillating = frequencies(renderTone(sinus(2.0, 6.0, 30.0), own, kRate), 200.0, 1900.0);
        CHECK(1200.0 * std::log2(*std::max_element(isOscillating.begin(), isOscillating.end()) / 440.0) ==
              doctest::Approx(30.0).epsilon(0.1));
    }

    TEST_CASE("Loop Vibrato Pitch 28c-1b: the file — pitchRange on every layer; always; version 14")
    {
        Instrument instrument = sinus(7.0);
        const QJsonObject json = alsJson(instrument);
        CHECK(json.value(QStringLiteral("version")).toInt() == kInstrumentFormatVersion);  // pitchRange seit 14; geschrieben wird die juengste
        const QJsonObject layer = json.value(QStringLiteral("layers")).toArray().at(0).toObject();
        REQUIRE(layer.contains(QStringLiteral("pitchRange")));
        CHECK(layer.value(QStringLiteral("pitchRange")).toDouble() == 7.0);
        Instrument loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded.layers.front().pitchRangeHt == 7.0);
        // auch die Vorgabe steht da (Memory „Datei-Felder immer schreiben"); fehlt es, gilt ±2
        CHECK(alsJson(Instrument{}).value(QStringLiteral("layers")).toArray().at(0).toObject().contains(QStringLiteral("pitchRange")));
        QJsonObject without = json;
        QJsonArray layers = without.value(QStringLiteral("layers")).toArray();
        QJsonObject s0 = layers.at(0).toObject();
        s0.remove(QStringLiteral("pitchRange"));
        layers[0] = s0;
        without[QStringLiteral("layers")] = layers;
        Instrument old;
        REQUIRE(fromJson(without, old));
        CHECK(old.layers.front().pitchRangeHt == kPitchRangeDefault);
    }

    TEST_CASE("Loop Vibrato Pitch 28c-1b: compute time — tones per occurrence against per pitch (reports numbers only)")
    {
        // 4 Takte, 16 Achtelnoten auf vier Tonhoehen, 4 Wiederholungen
        std::vector<Note> notes;
        for (int i = 0; i < 16; ++i) notes.push_back(Note{i * 4, 4, 60 + 2 * (i % 4)});
        Loop flat = laneLoop(notes, 4, 4);
        REQUIRE(flat.pattern.front().notes.size() == 16);
        Loop curved = flat;
        curved.pattern.front().timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {32.0, 1.0}, {63.0, -1.0}};
        curved.pattern.front().timeLanes.from(ControlLane::Vibrato) = {{0.0, 0.0}, {48.0, 40.0}};
        curved.sanitize();
        const auto measure = [](const Loop& loop) {
            const Procedure procedure = plane(loop, kRate);
            const Instrument instrument = sinus();
            const auto start = std::chrono::steady_clock::now();
            for (const QString& name : procedure.soundNames)
            {
                ToneSpec tone;
                REQUIRE(parseTone(name, tone));
                (void)renderTone(instrument, tone, kRate);
            }
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            return std::pair<qsizetype, double>{procedure.soundNames.size(), ms};
        };
        const auto [flatTones, flatMs] = measure(flat);
        const auto [curvedTones, curvedMs] = measure(curved);
        MESSAGE("without lanes: " << flatTones << " tones in " << flatMs << " ms; with Pitch and Vibrato: " << curvedTones
                                << " tones in " << curvedMs << " ms");
        CHECK(flatTones == 4);    // je Tonhoehe einer
        CHECK(curvedTones == 16);  // je Note einer — die Wiederholungen spielen dieselben
    }
}
