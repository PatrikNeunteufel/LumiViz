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
std::vector<float> rampe(int frames)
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
double links(const Sound& k, std::int64_t frame)
{
    return frame < k.frames() ? k.data[static_cast<std::size_t>(2 * frame)] : 0.0;
}

/// Ein Loop mit 120 BPM, einem Schlag je Takt und vier Schritten je Schlag (ein Takt = 500
/// Abtastwerte bei 1000 Hz); ein Wave-Muster von einem Takt, zwei Wiederholungen ab Takt 1.
Loop waveLoop(const QString& datei)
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
    m.wave.file = datei;
    loop.pattern = {m};
    Channel k{QStringLiteral("Vocals"), true, {{QStringLiteral("Voc"), 1, 2}}};
    k.gainDb = -6.0;
    loop.channels = {k};
    loop.sanitize();
    return loop;
}

/// Ein Dekodierer, der die Rampe liefert und mitschreibt, wie oft und wie weit er gerufen wurde.
struct Zaehler
{
    int mal = 0;
    double maxSekunden = 0.0;
    Decoder dekodierer()
    {
        return [this](const QString&, int, double sekunden) {
            ++mal;
            maxSekunden = sekunden;
            return rampe(200);
        };
    }
};

}  // namespace

TEST_SUITE("LoopWaveKlang")
{
    TEST_CASE("Loop Wave 15c: der Name beschreibt den Klang genau")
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
        WaveSound zurueck;
        REQUIRE(parseWaveSound(name, zurueck));
        CHECK(zurueck == k);  // Bit fuer Bit, auch 2/3
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:1,2,3|x.wav"), zurueck));
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:1,2,3,4,5,6,7"), zurueck));  // ohne Datei
        CHECK_FALSE(parseWaveSound(QStringLiteral("inst:piano:60:500"), zurueck));

        SUBCASE("aus dem Muster: Lage und Laenge beim Tempo und Raster des Loops")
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
            Loop andere = loop;
            andere.pattern[0].wave.referenceBpm = 90.0;
            andere.pattern[0].wave.pitchKind = PitchKind::Voice;
            CHECK(andere.soundNames() == loop.soundNames());
            andere.bpm = 100.0;
            CHECK(andere.soundNames() != loop.soundNames());
        }
    }

    TEST_CASE("Loop Wave 15f: die Spur Pitch — im Namen nur, wenn sie wirkt, und der Ton steigt")
    {
        Loop loop;  // 120 BPM, 4/4, vier Schritte je Schlag: ein Schritt 125 ms
        Pattern m;
        m.name = QStringLiteral("Voc");
        m.art = PatternKind::Wave;
        m.bars = 1;
        m.wave.file = QStringLiteral("user:take_1");
        loop.pattern = {m};
        loop.sanitize();
        const QString ohne = waveSoundName(waveSoundOf(loop, loop.pattern[0]));
        CHECK_FALSE(ohne.contains(QLatin1Char(';')));
        // Punkte, die nichts aendern: derselbe Name wie ohne Spur (Freeze-Abdruck und Tonspeicher bleiben)
        loop.pattern[0].timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, 0.0}};
        loop.sanitize();
        CHECK(waveSoundName(waveSoundOf(loop, loop.pattern[0])) == ohne);
        // ein Punkt, der wirkt: alle Punkte in ms im Namen, genau zurueckzulesen
        loop.pattern[0].timeLanes.from(ControlLane::Pitch) = {{0.0, 0.0}, {8.0, 2.5}};
        loop.sanitize();
        const WaveSound mit = waveSoundOf(loop, loop.pattern[0]);
        CHECK(mit.pitch == std::vector<LanePoint>{{0.0, 0.0}, {1000.0, 2.5}});
        const QString name = waveSoundName(mit);
        CHECK(name.contains(QStringLiteral(";0:0;1000:2.5|user:take_1")));
        WaveSound zurueck;
        REQUIRE(parseWaveSound(name, zurueck));
        CHECK(zurueck == mit);
        CHECK_FALSE(parseWaveSound(QStringLiteral("wave:1,2,3,4,5,6,7;1000|x.wav"), zurueck));

        SUBCASE("rechneWave: ohne Spur unveraendert, mit +12 eine Oktave hoeher, gleich lang")
        {
            constexpr int rate = 48000;
            std::vector<float> datei(static_cast<std::size_t>(2 * rate));
            for (int i = 0; i < rate; ++i)
                datei[static_cast<std::size_t>(2 * i)] = datei[static_cast<std::size_t>(2 * i + 1)] =
                    static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979323846 * 440.0 * i / rate));
            WaveSound k;
            k.lengthMs = 1000.0;
            const Sound roh = computeWave(k, datei, rate);
            CHECK(roh.data == datei);  // Gain 0 dB, keine Blenden: die Datei selbst
            k.pitch = {{0.0, 12.0}};
            const Sound hoeher = computeWave(k, datei, rate);
            REQUIRE(hoeher.frames() == roh.frames());
            // aufsteigende Nulldurchgaenge in der Mitte: doppelt so viele
            const auto durchgaenge = [](const Sound& klang) {
                int z = 0;
                for (std::int64_t i = 12000; i < 36000; ++i)
                    if (klang.data[static_cast<std::size_t>(2 * (i - 1))] < 0.0f && klang.data[static_cast<std::size_t>(2 * i)] >= 0.0f) ++z;
                return z;
            };
            CHECK(durchgaenge(roh) == doctest::Approx(220).epsilon(0.01));
            CHECK(durchgaenge(hoeher) == doctest::Approx(440).epsilon(0.01));
        }
    }

    TEST_CASE("Loop Wave 15c: rechneWave gegen von Hand gerechnete Abtastwerte")
    {
        const std::vector<float> datei = rampe(100);
        WaveSound k;
        k.startS = 0.010;   // ab Abtastwert 10 der Datei
        k.lengthMs = 50.0;  // das Muster: 50 Abtastwerte

        SUBCASE("Lage hinter dem Anfang: Stille davor, dann die Datei ab dem Ausschnitt")
        {
            k.offsetMs = 5.0;  // d = 10 − 5 = 5, hoerbar ab 5
            const Sound w = computeWave(k, datei, kRate);
            CHECK(w.frames() == 50);  // bis zum Ende des Musters
            CHECK(links(w, 4) == 0.0);
            CHECK(links(w, 5) == doctest::Approx(0.010));
            CHECK(links(w, 49) == doctest::Approx(0.054));
            CHECK(w.data[2 * 49 + 1] == doctest::Approx(-0.054));
        }
        SUBCASE("ein Auftakt: hoerbar ab dem Musteranfang, mitten im Ausschnitt")
        {
            k.offsetMs = -20.0;  // d = 10 + 20 = 30
            const Sound w = computeWave(k, datei, kRate);
            CHECK(w.frames() == 50);
            CHECK(links(w, 0) == doctest::Approx(0.030));
            CHECK(links(w, 49) == doctest::Approx(0.079));
        }
        SUBCASE("das Ende des Ausschnitts kommt vor dem Ende des Musters")
        {
            k.offsetMs = 5.0;
            k.endS = 0.040;  // E = 40, b = 40 − 5 = 35
            const Sound w = computeWave(k, datei, kRate);
            CHECK(w.frames() == 35);
            CHECK(links(w, 34) == doctest::Approx(0.039));
        }
        SUBCASE("die Datei endet vor dem Muster")
        {
            k.offsetMs = 0.0;
            k.lengthMs = 500.0;
            const Sound w = computeWave(k, datei, kRate);
            CHECK(w.frames() == 90);  // 100 − 10
        }
        SUBCASE("Gain und beide Blenden, linear in Abtastwerten")
        {
            k.offsetMs = 5.0;  // a = 5, b = 50
            k.gainDb = -6.0;
            k.fadeInMs = 10.0;  // zehn Abtastwerte
            k.fadeOutMs = 4.0;  // vier
            const double g = std::pow(10.0, -6.0 / 20.0);
            const Sound w = computeWave(k, datei, kRate);
            CHECK(links(w, 5) == 0.0);                                         // (5 − 5) / 10
            CHECK(links(w, 8) == doctest::Approx(0.013 * g * 0.3));             // (8 − 5) / 10
            CHECK(links(w, 20) == doctest::Approx(0.025 * g));                  // voll
            CHECK(links(w, 47) == doctest::Approx(0.052 * g * 0.75));           // (50 − 47) / 4
            CHECK(links(w, 49) == doctest::Approx(0.054 * g * 0.25));           // (50 − 49) / 4
            CHECK(waveGainFactor(0.0) == 1.0);
            CHECK(waveGainFactor(kWaveGainMinDb) == 0.0);
        }
        SUBCASE("nichts zu hoeren: leer")
        {
            k.startS = 0.5;  // hinter dem Ende der Datei
            CHECK(computeWave(k, datei, kRate).frames() == 0);
            k.startS = 0.0;
            k.offsetMs = 60.0;  // hinter dem Ende des Musters
            CHECK(computeWave(k, datei, kRate).frames() == 0);
        }
        SUBCASE("so viel der Datei wird gebraucht")
        {
            k.offsetMs = -20.0;
            CHECK(waveNeededSeconds(k) == doctest::Approx(0.010 + 0.070 + 0.01));
            k.endS = 0.040;
            CHECK(waveNeededSeconds(k) == doctest::Approx(0.040 + 0.01));
        }
    }

    TEST_CASE("Loop Wave 15c: der Rechenkern spielt je Wiederholung ab dem Anfang des Musters")
    {
        Loop loop = waveLoop(QStringLiteral("/irgendwo/voc.wav"));
        const Procedure ablauf = plane(loop, kRate);
        REQUIRE(ablauf.soundNames.size() == 1);
        REQUIRE(ablauf.voices.size() == 1);
        REQUIRE(ablauf.voices[0].strikes.size() == 2);
        CHECK(ablauf.voices[0].strikes[0].frame == 500);
        CHECK(ablauf.voices[0].strikes[1].frame == 1000);
        CHECK(ablauf.passFrames == 1500);

        WaveSound w;
        REQUIRE(parseWaveSound(ablauf.soundNames[0], w));
        const auto klang = std::make_shared<const Sound>(computeWave(w, rampe(200), kRate));
        REQUIRE(klang->frames() == 200);  // die Datei endet vor dem Muster (500)
        const double faktor = std::pow(10.0, -6.0 / 20.0) * 0.5;  // Fader und Lautstaerke des Loops

        std::vector<float> aus(2 * 1500);
        compute(ablauf, {klang}, 0, 1500, aus.data());
        CHECK(aus[2 * 499] == 0.0f);
        CHECK(aus[2 * 500] == 0.0f);  // die Rampe beginnt bei 0
        CHECK(aus[2 * 600] == doctest::Approx(0.100 * faktor));
        CHECK(aus[2 * 699] == doctest::Approx(0.199 * faktor));
        CHECK(aus[2 * 700] == 0.0f);
        CHECK(aus[2 * 1100] == doctest::Approx(0.100 * faktor));  // die zweite Wiederholung beginnt neu
        CHECK(aus[2 * 1100 + 1] == doctest::Approx(-0.100 * faktor));

        SUBCASE("in Bloecken gerechnet: dieselben Werte")
        {
            std::vector<float> stueck(2 * 77);
            compute(ablauf, {klang}, 1050, 77, stueck.data());
            for (int i = 0; i < 77; ++i)
            {
                CAPTURE(i);
                CHECK(stueck[static_cast<std::size_t>(2 * i)] == aus[static_cast<std::size_t>(2 * (1050 + i))]);
            }
        }
        SUBCASE("Expression des Musters und am Clip: der Pegel e²")
        {
            loop.pattern[0].timeLanes.from(ControlLane::Expression) = {{0.0, 0.5}};
            loop.channels[0].clips[0].expression = {{0.0, 0.8}};
            loop.sanitize();
            const Procedure mit = plane(loop, kRate);
            std::vector<float> leiser(2 * 1500);
            compute(mit, {klang}, 0, 1500, leiser.data());
            CHECK(leiser[2 * 600] == doctest::Approx(0.100 * faktor * 0.4 * 0.4));
        }
        SUBCASE("ein Kanal aus, ein Muster ohne Datei: keine Stimme")
        {
            Loop aus1 = loop;
            aus1.channels[0].an = false;
            CHECK(plane(aus1, kRate).voices.empty());
            Loop ohne = loop;
            ohne.pattern[0].wave.file.clear();
            CHECK(plane(ohne, kRate).voices.empty());
        }
        SUBCASE("rechneClip (Freeze, Export): der Clip allein, Fader 0 dB, Lautstaerke 1")
        {
            const std::optional<Loop> fassung = clipVersion(loop, ClipPlace{0, 1}, {});
            REQUIRE(fassung.has_value());
            REQUIRE(fassung->soundNames() == ablauf.soundNames);
            const std::optional<Waveform> welle =
                computeClip(loop, ClipPlace{0, 1}, kRate, std::make_shared<const Sounds>(Sounds{klang}), {});
            REQUIRE(welle.has_value());
            CHECK(welle->clipFrames == 1000);  // zwei Wiederholungen
            CHECK(links(welle->sound, 100) == doctest::Approx(0.100));
            CHECK(links(welle->sound, 600) == doctest::Approx(0.100));
            CHECK(links(welle->sound, 300) == 0.0);
        }
    }

    TEST_CASE("Loop Wave 15c: der Tonauftrag dekodiert, schneidet und merkt")
    {
        toneCache().clear();
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString datei = QDir(ordner.path()).filePath(QStringLiteral("voc.wav"));
        {
            QFile f(datei);
            REQUIRE(f.open(QIODevice::WriteOnly));  // gelesen wird ueber den Dekodierer
            f.write("x");
        }
        const Loop loop = waveLoop(datei);
        const QStringList namen = loop.soundNames();
        REQUIRE(namen.size() == 1);
        WaveSound w;
        REQUIRE(parseWaveSound(namen[0], w));

        Zaehler zaehler;
        {
            ToneJob auftrag(namen, kRate, zaehler.dekodierer());
            CHECK_FALSE(auftrag.fromCache());
            auftrag.computeHere();
            CHECK(auftrag.report().isEmpty());
            const Sounds klaenge = auftrag.sounds();
            REQUIRE(klaenge.size() == 1);
            REQUIRE(klaenge[0] != nullptr);
            CHECK(klaenge[0]->data == computeWave(w, rampe(200), kRate).data);
        }
        CHECK(zaehler.mal == 1);
        CHECK(zaehler.maxSekunden == doctest::Approx(waveNeededSeconds(w)));
        {
            ToneJob nochmal(namen, kRate, zaehler.dekodierer());
            CHECK(nochmal.fromCache());  // aus dem Tonspeicher
        }
        CHECK(zaehler.mal == 1);

        SUBCASE("eine Datei, die es nicht gibt: still, mit Zeile im Bericht")
        {
            const QString fehlt = QDir(ordner.path()).filePath(QStringLiteral("weg.wav"));
            ToneJob auftrag(waveLoop(fehlt).soundNames(), kRate, [](const QString&, int, double) {
                return std::vector<float>{};
            });
            auftrag.computeHere();
            CHECK(auftrag.sounds()[0] == nullptr);
            CHECK(auftrag.report() == QStringList{QStringLiteral("Sound not loaded: %1").arg(QDir::toNativeSeparators(fehlt))});
        }
        toneCache().clear();
    }

    TEST_CASE("Loop Wave 15c: der Abdruck des Clips folgt dem Inhalt der Datei")
    {
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const auto schreibe = [&](const QString& name, const QByteArray& inhalt) {
            const QString pfad = QDir(ordner.path()).filePath(name);
            QFile f(pfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(inhalt);
            return pfad;
        };
        const QString a = schreibe(QStringLiteral("a.wav"), "Aufnahme A");
        const Loop loop = waveLoop(a);
        const ClipPlace ort{0, 1};
        const QByteArray vorher = clipFingerprint(loop, ort, kRate, {});
        REQUIRE_FALSE(vorher.isEmpty());

        // dieselbe Aufnahme an einem anderen Ort: derselbe Abdruck
        const QString kopie = schreibe(QStringLiteral("kopie.wav"), "Aufnahme A");
        CHECK(clipFingerprint(waveLoop(kopie), ort, kRate, {}) == vorher);
        // eine andere Aufnahme: ein anderer
        const QString b = schreibe(QStringLiteral("b.wav"), "Aufnahme B");
        CHECK(clipFingerprint(waveLoop(b), ort, kRate, {}) != vorher);
        // was klingt, aendert ihn; die Herkunft nicht
        Loop lauter = loop;
        lauter.pattern[0].wave.gainDb = 3.0;
        CHECK(clipFingerprint(lauter, ort, kRate, {}) != vorher);
        Loop mitHerkunft = loop;
        mitHerkunft.pattern[0].wave.origin = Origin(waveLoop(b));
        CHECK(clipFingerprint(mitHerkunft, ort, kRate, {}) == vorher);
    }
}
