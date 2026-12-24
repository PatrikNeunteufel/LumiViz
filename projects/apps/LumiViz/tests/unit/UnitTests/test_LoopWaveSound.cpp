/**
 * @file test_LoopWaveKlang.cpp
 * @brief Loop, Stufe 15c: ein Wave-Muster klingt — Ausschnitt, Lage, Gain und Blenden, ohne
 *        Dehnen und Tonhoehe (docs/audio/Loop_Konzept.md §4p; Entscheide Patrik WV3 a, WV8 a)
 *
 * - Der Name `wave:<werte>|<datei>` beschreibt den Klang genau und wird genau zurueckgelesen.
 * - `rechneWave` gegen von Hand gerechnete Abtastwerte: Lage vor und hinter dem Anfang,
 *   Ende des Ausschnitts, Ende des Musters, Gain, beide Blenden.
 * - Der Rechenkern spielt den Klang je Wiederholung ab dem Anfang des Musters, mit Fader,
 *   Lautstaerke und Expression; `rechneClip` (Freeze, Export) ebenso.
 * - Der Tonauftrag dekodiert so viel der Datei, wie der Klang braucht, und legt ihn in den
 *   Tonspeicher; fehlt die Datei, steht das im Bericht.
 * - Der Abdruck des Clips (Freeze) folgt dem Inhalt der Datei, nicht ihrem Ort; die
 *   Herkunft geht nicht ein.
 *
 * Bei 1000 Hz, damit die Zahlen von Hand nachzurechnen sind: bei 120 BPM und vier Schritten
 * je Schlag ist ein Schritt 125 Abtastwerte lang. Die „Datei“ ist eine Rampe — links i/1000,
 * rechts −i/1000 an Abtastwert i. Ohne Ton, ohne Engine, ohne Qt-Anwendung.
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/Freeze.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"
#include "loop/WaveSound.hpp"
#include "loop/Waveform.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 1000;

/// Die „Datei“: `frames` Abtastwerte einer Rampe.
std::vector<float> ramp(int frames)
{
    std::vector<float> d(static_cast<std::size_t>(2 * frames));
    for (int i = 0; i < frames; ++i)
    {
        d[static_cast<std::size_t>(2 * i)] = static_cast<float>(i / 1000.0);
        d[static_cast<std::size_t>(2 * i + 1)] = static_cast<float>(-i / 1000.0);
    }
    return d;
}

/// Links an Abtastwert `k` eines Klangs; 0 dahinter.
double left(const Sound& k, std::int64_t frame)
{
    return frame < k.frames() ? k.data[static_cast<std::size_t>(2 * frame)] : 0.0;
}

/// Ein Loop mit 120 BPM, einem Schlag je Takt und vier Schritten je Schlag (ein Takt = 500
/// Abtastwerte bei 1000 Hz); ein Wave-Muster von einem Takt, zwei Wiederholungen ab Takt 1.
Loop waveLoop(const QString& file)
{
    Loop loop;
    loop.bpm = 120.0;
    loop.beatsPerBar = 1;
    loop.stepsPerBeat = 4;
    loop.loudness = 0.5;
    Pattern m;
    m.name = QStringLiteral("Voc");
    m.art = PatternKind::Wave;
    m.bars = 1;
    m.wave.file = file;
    loop.pattern = {m};
    Channel k{QStringLiteral("Vocals"), true, {{QStringLiteral("Voc"), 1, 2}}};
    k.gainDb = -6.0;
    loop.channels = {k};
    loop.sanitize();
    return loop;
}

/// Ein Dekodierer, der die Rampe liefert und mitschreibt, wie oft und wie weit er gerufen wurde.
struct Counter
{
    int times = 0;
    double maxSeconds = 0.0;
    Decoder decoder()
    {
        return [this](const QString&, int, double seconds) {
            ++times;
            maxSeconds = seconds;
            return ramp(200);
        };
    }
};

}  // namespace

TEST_SUITE("LoopWaveSound")
{
    TEST_CASE("Loop Wave 15c: the name describes the sound exactly")
    {
        WaveSound k;
        k.file = QStringLiteral("C:/Meine Aufnahmen/take 1.wav");  // Doppelpunkt und Leerzeichen
        k.startS = 0.1;
        k.endS = 2.0 / 3.0;
        k.offsetMs = -312.5;
        k.lengthMs = 16000.0;
        k.gainDb = -3.0;
        k.fadeInMs = 15.0;
        k.fadeOutMs = 120.0;
        const QString name = waveSoundName(k);
        CHECK(isWaveSound(name));
        CHECK_FALSE(isTone(name));
        WaveSound back;
        REQUIRE(parseWaveSound(name, back));
        CHECK(back == k);  // Bit fuer Bit, auch 2/3
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:1,2,3|x.wav"), back));
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:1,2,3,4,5,6,7"), back));  // ohne Datei
        CHECK_FALSE(parseWaveSound(QStringLiteral("inst:piano:60:500"), back));

        SUBCASE("from the pattern: placement and length at the tempo and grid of the loop")
        {
            Loop loop;  // 120 BPM, 4/4, vier Schritte je Schlag: ein Schritt 125 ms
            Pattern m;
            m.name = QStringLiteral("Voc");
            m.art = PatternKind::Wave;
            m.bars = 8;
            m.wave.file = QStringLiteral("user:take_1");
            m.wave.offset = -2.5;
            m.wave.start = 1.25;
            loop.pattern = {m};
            loop.sanitize();
            const WaveSound w = waveSoundOf(loop, loop.pattern[0]);
            CHECK(w.offsetMs == doctest::Approx(-312.5));
            CHECK(w.lengthMs == doctest::Approx(16000.0));
            CHECK(w.file == QStringLiteral("user:take_1"));
            CHECK(loop.soundNames() == QStringList{waveSoundName(w)});
            // was nicht klingt, aendert den Namen nicht; ein anderes Tempo schon
            Loop other = loop;
            other.pattern[0].wave.referenceBpm = 90.0;
            other.pattern[0].wave.pitchKind = PitchKind::Voice;
            CHECK(other.soundNames() == loop.soundNames());
            other.bpm = 100.0;
            CHECK(other.soundNames() != loop.soundNames());
        }
    }

    TEST_CASE("Loop Wave 15f: the lane Pitch — in the name only when it takes effect and the tone rises")
    {
        Loop loop;  // 120 BPM, 4/4, vier Schritte je Schlag: ein Schritt 125 ms
        Pattern m;
        m.name = QStringLiteral("Voc");
        m.art = PatternKind::Wave;
        m.bars = 1;
        m.wave.file = QStringLiteral("user:take_1");
        loop.pattern = {m};
        loop.sanitize();
        const QString without = waveSoundName(waveSoundOf(loop, loop.pattern[0]));
        CHECK_FALSE(without.contains(QLatin1Char(';')));
        // Punkte, die nichts aendern: derselbe Name wie ohne Spur (Freeze-Abdruck und Tonspeicher bleiben)
        loop.pattern[0].timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, 0.0}};
        loop.sanitize();
        CHECK(waveSoundName(waveSoundOf(loop, loop.pattern[0])) == without);
        // ein Punkt, der wirkt: alle Punkte in ms im Namen, genau zurueckzulesen
        loop.pattern[0].timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, 2.5}};
        loop.sanitize();
        const WaveSound with = waveSoundOf(loop, loop.pattern[0]);
        CHECK(with.pitch == std::vector<LanePoint>{{0.0, 0.0}, {1000.0, 2.5}});
        const QString name = waveSoundName(with);
        CHECK(name.contains(QStringLiteral(";0:0;1000:2.5|user:take_1")));
        WaveSound back;
        REQUIRE(parseWaveSound(name, back));
        CHECK(back == with);
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:1,2,3,4,5,6,7;1000|x.wav"), back));

        SUBCASE("computeWave: unchanged without a lane; with +12 one octave higher and equally long")
        {
            constexpr int rate = 48000;
            std::vector<float> file(static_cast<std::size_t>(2 * rate));
            for (int i = 0; i < rate; ++i)
                file[static_cast<std::size_t>(2 * i)] = file[static_cast<std::size_t>(2 * i + 1)] =
                    static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * i / rate));
            WaveSound k;
            k.lengthMs = 1000.0;
            const Sound raw = computeWave(k, file, rate);
            CHECK(raw.data == file);  // Gain 0 dB, keine Blenden: die Datei selbst
            k.pitch = {{0.0, 12.0}};
            const Sound higher = computeWave(k, file, rate);
            REQUIRE(higher.frames() == raw.frames());
            // aufsteigende Nulldurchgaenge in der Mitte: doppelt so viele
            const auto crossings = [](const Sound& sound) {
                int z = 0;
                for (std::int64_t i = 12000; i < 36000; ++i)
                    if (sound.data[static_cast<std::size_t>(2 * (i - 1))] < 0.0f && sound.data[static_cast<std::size_t>(2 * i)] >= 0.0f) ++z;
                return z;
            };
            CHECK(crossings(raw) == doctest::Approx(220).epsilon(0.01));
            CHECK(crossings(higher) == doctest::Approx(440).epsilon(0.01));
        }
    }

    TEST_CASE("Loop Wave 15c: computeWave against samples computed by hand")
    {
        const std::vector<float> file = ramp(100);
        WaveSound k;
        k.startS = 0.010;   // ab Abtastwert 10 der Datei
        k.lengthMs = 50.0;  // das Muster: 50 Abtastwerte

        SUBCASE("placement after the start: silence before and then the file from the excerpt on")
        {
            k.offsetMs = 5.0;  // d = 10 − 5 = 5, hoerbar ab 5
            const Sound w = computeWave(k, file, kRate);
            CHECK(w.frames() == 50);  // bis zum Ende des Musters
            CHECK(left(w, 4) == 0.0);
            CHECK(left(w, 5) == doctest::Approx(0.010));
            CHECK(left(w, 49) == doctest::Approx(0.054));
            CHECK(w.data[2 * 49 + 1] == doctest::Approx(-0.054));
        }
        SUBCASE("a pickup: audible from the start of the pattern in the middle of the excerpt")
        {
            k.offsetMs = -20.0;  // d = 10 + 20 = 30
            const Sound w = computeWave(k, file, kRate);
            CHECK(w.frames() == 50);
            CHECK(left(w, 0) == doctest::Approx(0.030));
            CHECK(left(w, 49) == doctest::Approx(0.079));
        }
        SUBCASE("the end of the excerpt comes before the end of the pattern")
        {
            k.offsetMs = 5.0;
            k.endS = 0.040;  // E = 40, b = 40 − 5 = 35
            const Sound w = computeWave(k, file, kRate);
            CHECK(w.frames() == 35);
            CHECK(left(w, 34) == doctest::Approx(0.039));
        }
        SUBCASE("the file ends before the pattern")
        {
            k.offsetMs = 0.0;
            k.lengthMs = 500.0;
            const Sound w = computeWave(k, file, kRate);
            CHECK(w.frames() == 90);  // 100 − 10
        }
        SUBCASE("Gain and both fades linear in samples")
        {
            k.offsetMs = 5.0;  // a = 5, b = 50
            k.gainDb = -6.0;
            k.fadeInMs = 10.0;  // zehn Abtastwerte
            k.fadeOutMs = 4.0;  // vier
            const double g = std::pow(10.0, -6.0 / 20.0);
            const Sound w = computeWave(k, file, kRate);
            CHECK(left(w, 5) == 0.0);                                         // (5 − 5) / 10
            CHECK(left(w, 8) == doctest::Approx(0.013 * g * 0.3));             // (8 − 5) / 10
            CHECK(left(w, 20) == doctest::Approx(0.025 * g));                  // voll
            CHECK(left(w, 47) == doctest::Approx(0.052 * g * 0.75));           // (50 − 47) / 4
            CHECK(left(w, 49) == doctest::Approx(0.054 * g * 0.25));           // (50 − 49) / 4
            CHECK(waveGainFactor(0.0) == 1.0);
            CHECK(waveGainFactor(kWaveGainMinDb) == 0.0);
        }
        SUBCASE("nothing to hear: empty")
        {
            k.startS = 0.5;  // hinter dem Ende der Datei
            CHECK(computeWave(k, file, kRate).frames() == 0);
            k.startS = 0.0;
            k.offsetMs = 60.0;  // hinter dem Ende des Musters
            CHECK(computeWave(k, file, kRate).frames() == 0);
        }
        SUBCASE("this much of the file is needed")
        {
            k.offsetMs = -20.0;
            CHECK(waveNeededSeconds(k) == doctest::Approx(0.010 + 0.070 + 0.01));
            k.endS = 0.040;
            CHECK(waveNeededSeconds(k) == doctest::Approx(0.040 + 0.01));
        }
    }

    TEST_CASE("Loop Wave 15c: the loop core plays from the start of the pattern in every repeat")
    {
        Loop loop = waveLoop(QStringLiteral("/irgendwo/voc.wav"));
        const Procedure procedure = plane(loop, kRate);
        REQUIRE(procedure.soundNames.size() == 1);
        REQUIRE(procedure.voices.size() == 1);
        REQUIRE(procedure.voices[0].strikes.size() == 2);
        CHECK(procedure.voices[0].strikes[0].frame == 500);
        CHECK(procedure.voices[0].strikes[1].frame == 1000);
        CHECK(procedure.passFrames == 1500);

        WaveSound w;
        REQUIRE(parseWaveSound(procedure.soundNames[0], w));
        const auto sound = std::make_shared<const Sound>(computeWave(w, ramp(200), kRate));
        REQUIRE(sound->frames() == 200);  // die Datei endet vor dem Muster (500)
        const double factor = std::pow(10.0, -6.0 / 20.0) * 0.5;  // Fader und Lautstaerke des Loops

        std::vector<float> out(2 * 1500);
        compute(procedure, {sound}, 0, 1500, out.data());
        CHECK(out[2 * 499] == 0.0f);
        CHECK(out[2 * 500] == 0.0f);  // die Rampe beginnt bei 0
        CHECK(out[2 * 600] == doctest::Approx(0.100 * factor));
        CHECK(out[2 * 699] == doctest::Approx(0.199 * factor));
        CHECK(out[2 * 700] == 0.0f);
        CHECK(out[2 * 1100] == doctest::Approx(0.100 * factor));  // die zweite Wiederholung beginnt neu
        CHECK(out[2 * 1100 + 1] == doctest::Approx(-0.100 * factor));

        SUBCASE("computed in blocks: the same values")
        {
            std::vector<float> piece(2 * 77);
            compute(procedure, {sound}, 1050, 77, piece.data());
            for (int i = 0; i < 77; ++i)
            {
                CAPTURE(i);
                CHECK(piece[static_cast<std::size_t>(2 * i)] == out[static_cast<std::size_t>(2 * (1050 + i))]);
            }
        }
        SUBCASE("Expression of the pattern and on the clip: the level e²")
        {
            loop.pattern[0].timeLanes.from(ControlLane::Expression) = {{0.0, 0.5}};
            loop.channels[0].clips[0].expression = {{0.0, 0.8}};
            loop.sanitize();
            const Procedure with = plane(loop, kRate);
            std::vector<float> softer(2 * 1500);
            compute(with, {sound}, 0, 1500, softer.data());
            CHECK(softer[2 * 600] == doctest::Approx(0.100 * factor * 0.4 * 0.4));
        }
        SUBCASE("a channel off or a pattern without a file: no voice")
        {
            Loop off1 = loop;
            off1.channels[0].an = false;
            CHECK(plane(off1, kRate).voices.empty());
            Loop without = loop;
            without.pattern[0].wave.file.clear();
            CHECK(plane(without, kRate).voices.empty());
        }
        SUBCASE("computeClip (Freeze; Export): the clip alone; fader 0 dB; volume 1")
        {
            const std::optional<Loop> version = clipVersion(loop, ClipPlace{0, 1}, {});
            REQUIRE(version.has_value());
            REQUIRE(version->soundNames() == procedure.soundNames);
            const std::optional<Waveform> waveform =
                computeClip(loop, ClipPlace{0, 1}, kRate, std::make_shared<const Sounds>(Sounds{sound}), {});
            REQUIRE(waveform.has_value());
            CHECK(waveform->clipFrames == 1000);  // zwei Wiederholungen
            CHECK(left(waveform->sound, 100) == doctest::Approx(0.100));
            CHECK(left(waveform->sound, 600) == doctest::Approx(0.100));
            CHECK(left(waveform->sound, 300) == 0.0);
        }
    }

    TEST_CASE("Loop Wave 15c: the tone job decodes; cuts and remembers")
    {
        toneCache().clear();
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString file = QDir(folder.path()).filePath(QStringLiteral("voc.wav"));
        {
            QFile f(file);
            REQUIRE(f.open(QIODevice::WriteOnly));  // gelesen wird ueber den Dekodierer
            f.write("x");
        }
        const Loop loop = waveLoop(file);
        const QStringList names = loop.soundNames();
        REQUIRE(names.size() == 1);
        WaveSound w;
        REQUIRE(parseWaveSound(names[0], w));

        Counter counter;
        {
            ToneJob job(names, kRate, counter.decoder());
            CHECK_FALSE(job.fromCache());
            job.computeHere();
            CHECK(job.report().isEmpty());
            const Sounds sounds = job.sounds();
            REQUIRE(sounds.size() == 1);
            REQUIRE(sounds[0] != nullptr);
            CHECK(sounds[0]->data == computeWave(w, ramp(200), kRate).data);
        }
        CHECK(counter.times == 1);
        CHECK(counter.maxSeconds == doctest::Approx(waveNeededSeconds(w)));
        {
            ToneJob again(names, kRate, counter.decoder());
            CHECK(again.fromCache());  // aus dem Tonspeicher
        }
        CHECK(counter.times == 1);

        SUBCASE("a file that does not exist: silent with a line in the report")
        {
            const QString missing = QDir(folder.path()).filePath(QStringLiteral("weg.wav"));
            ToneJob job(waveLoop(missing).soundNames(), kRate, [](const QString&, int, double) {
                return std::vector<float>{};
            });
            job.computeHere();
            CHECK(job.sounds()[0] == nullptr);
            CHECK(job.report() == QStringList{QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(missing))});
        }
        toneCache().clear();
    }

    TEST_CASE("Loop Wave 15c: the fingerprint of the clip follows the content of the file")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const auto write = [&](const QString& name, const QByteArray& content) {
            const QString filePath = QDir(folder.path()).filePath(name);
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(content);
            return filePath;
        };
        const QString a = write(QStringLiteral("a.wav"), "Aufnahme A");
        const Loop loop = waveLoop(a);
        const ClipPlace place{0, 1};
        const QByteArray previous = clipFingerprint(loop, place, kRate, {});
        REQUIRE_FALSE(previous.isEmpty());

        // dieselbe Aufnahme an einem anderen Ort: derselbe Abdruck
        const QString copy = write(QStringLiteral("kopie.wav"), "Aufnahme A");
        CHECK(clipFingerprint(waveLoop(copy), place, kRate, {}) == previous);
        // eine andere Aufnahme: ein anderer
        const QString b = write(QStringLiteral("b.wav"), "Aufnahme B");
        CHECK(clipFingerprint(waveLoop(b), place, kRate, {}) != previous);
        // was klingt, aendert ihn; die Herkunft nicht
        Loop louder = loop;
        louder.pattern[0].wave.gainDb = 3.0;
        CHECK(clipFingerprint(louder, place, kRate, {}) != previous);
        Loop withOrigin = loop;
        withOrigin.pattern[0].wave.origin = Origin(waveLoop(b));
        CHECK(clipFingerprint(withOrigin, place, kRate, {}) == previous);
    }
}
