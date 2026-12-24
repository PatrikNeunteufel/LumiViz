/**
 * @file test_LoopAufnahme.cpp
 * @brief Loop, Stufe 11b, Schritt 1: der Kern hinter „Record sample" — eine
 *        Aufnahme zuschneiden, als WAV schreiben, zu den eigenen Samples
 *        legen; die Aufnahme ueber die Audio-Engine
 *        (docs/audio/Loop_Konzept.md §4h)
 *
 * Ohne Fenster. Die Aufnahmen sind gerechnet; eigene Samples liegen in einem
 * Wegwerf-Ordner. **Der letzte Fall nimmt ueber die BassEngine vom
 * Standard-Eingang auf (zusammen rund eine Sekunde) und laeuft deshalb nur
 * mit `LUMIVIZ_AUFNAHME_BELEG=1`** — gespeichert wird nichts.
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "audio/BassEngine.hpp"
#include "loop/Recording.hpp"
#include "loop/Instrument.hpp"
#include "loop/Sample.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 48000;
constexpr double kPi = 3.14159265358979323846;

/// Stille, ein Ton, Stille — in Sekunden; `grund` ist ein leises Rauschen ueber allem.
std::vector<float> withPauses(double before, double toneSec, double after, float level = 0.5f, float reason = 0.0f)
{
    const auto a = static_cast<std::size_t>(before * kRate);
    const auto b = static_cast<std::size_t>(toneSec * kRate);
    const auto c = static_cast<std::size_t>(after * kRate);
    std::vector<float> data(2 * (a + b + c), 0.0f);
    std::uint32_t x = 99u;
    for (std::size_t t = 0; t < a + b + c; ++t)
    {
        x = x * 1664525u + 1013904223u;
        float value = reason * static_cast<float>(static_cast<double>(x >> 8) / 8388608.0 - 1.0);
        if (t >= a && t < a + b) value += level * static_cast<float>(std::sin(2.0 * kPi * 440.0 * static_cast<double>(t - a) / kRate + 1.0));
        data[2 * t] = value;
        data[2 * t + 1] = 0.5f * value;
    }
    return data;
}

quint32 read32(const QByteArray& data, int ab)
{
    return qFromLittleEndian<quint32>(data.constData() + ab);
}
quint16 read16(const QByteArray& data, int ab)
{
    return qFromLittleEndian<quint16>(data.constData() + ab);
}
qint16 readValue(const QByteArray& data, int index)
{
    return qFromLittleEndian<qint16>(data.constData() + 44 + 2 * index);
}

/// Eigene Samples in einem Wegwerf-Ordner.
struct RecordingFolder
{
    QTemporaryDir tmp;
    QString folder;
    RecordingFolder()
    {
        REQUIRE(tmp.isValid());
        folder = QDir(tmp.path()).filePath(QStringLiteral("samples"));
        setOwnSampleFolderForTests(folder);
        forgetSampleData();
    }
    ~RecordingFolder()
    {
        setOwnSampleFolderForTests(QString());
        forgetSampleData();
    }
};

}  // namespace

TEST_SUITE("Loop recording")
{
    TEST_CASE("Loop recording: the silence at the edges — the excerpt with a little room before and after")
    {
        // 0,2 s Stille, 0,5 s Ton, 0,3 s Stille
        const std::vector<float> data = withPauses(0.2, 0.5, 0.3);
        const Excerpt a = withoutSilence(data, kRate);
        // 5 ms vor dem ersten Ton, 30 ms nach dem letzten
        CHECK(a.from == doctest::Approx(9600 - 240).epsilon(0.01));
        CHECK(a.to == doctest::Approx(9600 + 24000 + 1440).epsilon(0.005));
        CHECK(a.frames() > 24000);
        CHECK(a.frames() < 24000 + 240 + 1440 + 100);

        // ein leises Grundrauschen zaehlt als Stille (unter 2 % der Spitze)
        const Excerpt withNoise = withoutSilence(withPauses(0.2, 0.5, 0.3, 0.5f, 0.004f), kRate);
        CHECK(withNoise.from == doctest::Approx(9600 - 240).epsilon(0.02));
        CHECK(withNoise.to == doctest::Approx(9600 + 24000 + 1440).epsilon(0.01));

        // der Ton reicht bis an die Raender: nichts faellt weg, nichts geht ueber die Aufnahme hinaus
        const std::vector<float> full = withPauses(0.0, 0.5, 0.0);
        CHECK(withoutSilence(full, kRate) == Excerpt{0, 24000});

        // alles still, leer, ohne Rate: die Aufnahme bleibt ganz
        CHECK(withoutSilence(std::vector<float>(2 * 4800, 0.0f), kRate) == Excerpt{0, 4800});
        CHECK(withoutSilence({}, kRate) == Excerpt{0, 0});
        CHECK(withoutSilence(data, 0) == Excerpt{0, 48000});

        CHECK(peakIn(data, {0, 48000}) == doctest::Approx(0.5f).epsilon(0.01));
        CHECK(peakIn(data, {0, 9000}) == 0.0f);
        CHECK(peakIn(data, {-50, 10000000}) == doctest::Approx(0.5f).epsilon(0.01));  // begrenzt, kein Absturz
    }

    TEST_CASE("Loop recording: cut out — the fade at both ends; Normalize; the sides stay")
    {
        const std::vector<float> data = withPauses(0.2, 0.5, 0.3);
        const Excerpt center{12000, 24000};  // mitten im Ton
        const std::vector<float> piece = cutOut(data, kRate, center, false);
        REQUIRE(piece.size() == 2 * 12000);
        // die Enden liegen auf null, dazwischen steht die Aufnahme unveraendert
        CHECK(piece[0] == 0.0f);
        CHECK(piece[1] == 0.0f);
        CHECK(piece[piece.size() - 2] == 0.0f);
        CHECK(piece[2 * 6000] == data[2 * (12000 + 6000)]);
        CHECK(piece[2 * 6000 + 1] == data[2 * (12000 + 6000) + 1]);  // rechts bleibt rechts
        CHECK(piece[2 * 96] == data[2 * (12000 + 96)]);              // nach 2 ms ist die Blende vorbei
        CHECK(std::abs(piece[2 * 48]) < std::abs(data[2 * (12000 + 48)]) + 1e-6f);
        CHECK(peakIn(piece, {0, 12000}) == doctest::Approx(0.5f).epsilon(0.01));

        // Normalize: der groesste Betrag wird 0,9; die Form bleibt
        const std::vector<float> loudness = cutOut(data, kRate, center, true);
        CHECK(peakIn(loudness, {0, 12000}) == doctest::Approx(0.9f).epsilon(0.001));
        CHECK(loudness[2 * 6000] == doctest::Approx(piece[2 * 6000] * 0.9f / peakIn(piece, {0, 12000})).epsilon(0.001));
        // Stille bleibt Stille
        const std::vector<float> still = cutOut(data, kRate, {0, 4800}, true);
        CHECK(peakIn(still, {0, 4800}) == 0.0f);

        // der Ausschnitt wird auf die Aufnahme begrenzt; nichts darin: leer
        CHECK(cutOut(data, kRate, {40000, 99999999}, false).size() == 2 * 8000);
        CHECK(cutOut(data, kRate, {-100, 100}, false).size() == 2 * 100);
        CHECK(cutOut(data, kRate, {5000, 5000}, false).empty());
        CHECK(cutOut(data, kRate, {9000, 100}, false).empty());
        CHECK(cutOut({}, kRate, {0, 100}, false).empty());
        // ein sehr kurzer Ausschnitt: die Blende nimmt hoechstens je die Haelfte
        const std::vector<float> brief = cutOut(data, kRate, {12000, 12010}, false);
        REQUIRE(brief.size() == 20);
        CHECK(brief[0] == 0.0f);
        // derselbe Aufruf ergibt dieselben Werte
        CHECK(cutOut(data, kRate, center, true) == loudness);
    }

    TEST_CASE("Loop recording: the WAV file — stereo and 16 bit; the BassEngine reads it again")
    {
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("probe.wav"));
        // vier Abtastwerte: links, rechts
        const std::vector<float> data = {0.5f, -0.5f, 1.0f, -1.0f, 1.7f, -3.0f, 0.0f, 0.25f};
        REQUIRE(writeWav(filePath, data, 44100));

        QFile file(filePath);
        REQUIRE(file.open(QIODevice::ReadOnly));
        const QByteArray raw = file.readAll();
        REQUIRE(raw.size() == 44 + 16);
        CHECK(raw.left(4) == QByteArray("RIFF"));
        CHECK(read32(raw, 4) == 36u + 16u);
        CHECK(raw.mid(8, 8) == QByteArray("WAVEfmt "));
        CHECK(read32(raw, 16) == 16u);
        CHECK(read16(raw, 20) == 1);        // PCM
        CHECK(read16(raw, 22) == 2);        // Stereo
        CHECK(read32(raw, 24) == 44100u);
        CHECK(read32(raw, 28) == 44100u * 4u);
        CHECK(read16(raw, 32) == 4);
        CHECK(read16(raw, 34) == 16);
        CHECK(raw.mid(36, 4) == QByteArray("data"));
        CHECK(read32(raw, 40) == 16u);
        CHECK(readValue(raw, 0) == 16384);   // 0,5
        CHECK(readValue(raw, 1) == -16384);
        CHECK(readValue(raw, 2) == 32767);
        CHECK(readValue(raw, 3) == -32767);
        CHECK(readValue(raw, 4) == 32767);   // ueber 1: begrenzt
        CHECK(readValue(raw, 5) == -32767);
        CHECK(readValue(raw, 6) == 0);
        CHECK(readValue(raw, 7) == 8192);

        // was sich nicht schreiben laesst
        CHECK_FALSE(writeWav(filePath, {}, 44100));
        CHECK_FALSE(writeWav(filePath, data, 0));
        CHECK_FALSE(writeWav(QDir(tmp.path()).filePath(QStringLiteral("gibt/es/nicht/x.wav")), data, 44100));

        // --- eine laengere Aufnahme, von der BassEngine dekodiert: dieselben Werte auf 16 Bit genau
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        BassEngine engine;
        if (!engine.initialize())
        {
            MESSAGE("no output device: reading back is not checked (" << engine.getLastError().toStdString() << ")");
            return;
        }
        const std::vector<float> tone = cutOut(withPauses(0.0, 0.25, 0.0), kRate, {0, 12000}, false);
        const QString tonePath = QDir(tmp.path()).filePath(QStringLiteral("ton.wav"));
        REQUIRE(writeWav(tonePath, tone, kRate));
        const std::vector<float> loaded = engine.decodeStereo(tonePath, kRate, 30.0);
        REQUIRE(loaded.size() == tone.size());
        double deviation = 0.0;
        for (std::size_t i = 0; i < tone.size(); ++i)
            deviation = std::max(deviation, static_cast<double>(std::abs(loaded[i] - tone[i])));
        MESSAGE("WAV through the BassEngine: " << loaded.size() / 2 << " samples, largest deviation " << std::to_string(deviation));
        CHECK(deviation < 1.0 / 32000.0);
    }

    TEST_CASE("Loop recording: save among your own samples — name; suggestion; replace")
    {
        const RecordingFolder u;
        const std::vector<float> tone = cutOut(withPauses(0.0, 0.25, 0.0), kRate, {0, 12000}, false);

        CHECK(suggestRecordingTitle() == QStringLiteral("Recording"));
        const std::uint64_t previous = instrumentRevision();
        CHECK(saveRecording(tone, kRate, QStringLiteral("Table Knock")) == QStringLiteral("user:table_knock"));
        CHECK(QFileInfo::exists(QDir(u.folder).filePath(QStringLiteral("table_knock.wav"))));
        CHECK(ownSamples() == QStringList{QStringLiteral("user:table_knock")});
        CHECK(instrumentRevision() > previous);  // wer Toene gerechnet hat, rechnet neu

        // der Vorschlag: der erste freie
        CHECK(saveRecording(tone, kRate, QStringLiteral("Recording")) == QStringLiteral("user:recording"));
        CHECK(suggestRecordingTitle() == QStringLiteral("Recording 2"));
        CHECK(saveRecording(tone, kRate, QStringLiteral("Recording 2")) == QStringLiteral("user:recording_2"));
        CHECK(suggestRecordingTitle() == QStringLiteral("Recording 3"));

        // derselbe Name noch einmal: ersetzt; was dazu gemerkt war, ist vergessen
        rememberSampleData(QStringLiteral("user:table_knock"), kRate, tone);
        REQUIRE(sampleData(QStringLiteral("user:table_knock")) != nullptr);
        const std::vector<float> shorter(tone.begin(), tone.begin() + 2 * 4800);
        CHECK(saveRecording(shorter, kRate, QStringLiteral("table knock")) == QStringLiteral("user:table_knock"));
        CHECK(sampleData(QStringLiteral("user:table_knock")) == nullptr);
        CHECK(QFileInfo(QDir(u.folder).filePath(QStringLiteral("table_knock.wav"))).size() == 44 + 4 * 4800);
        CHECK(ownSamples().size() == 3);

        // lag unter dem Namen eine Datei mit anderer Endung, bleibt nur die Aufnahme
        {
            QFile old(QDir(u.folder).filePath(QStringLiteral("cello.mp3")));
            REQUIRE(old.open(QIODevice::WriteOnly));
            old.write("x");
        }
        CHECK(saveRecording(tone, kRate, QStringLiteral("Cello")) == QStringLiteral("user:cello"));
        CHECK(QFileInfo::exists(QDir(u.folder).filePath(QStringLiteral("cello.wav"))));
        CHECK_FALSE(QFileInfo::exists(QDir(u.folder).filePath(QStringLiteral("cello.mp3"))));
        CHECK(sampleFile(QStringLiteral("user:cello")) == QDir(u.folder).filePath(QStringLiteral("cello.wav")));

        // woraus kein Name wird, und was leer ist
        CHECK(saveRecording(tone, kRate, QStringLiteral("???")).isEmpty());
        CHECK(saveRecording({}, kRate, QStringLiteral("Leer")).isEmpty());
        CHECK(saveRecording(tone, 0, QStringLiteral("Ohne Rate")).isEmpty());
        CHECK(ownSamples().size() == 4);
    }

    TEST_CASE("Loop recording: an engine that cannot record says so")
    {
        fake::FakeMixEngine engine;
        CHECK(engine.getRecordDevices().empty());
        CHECK_FALSE(engine.recordStart(-1, kRate, 1.0));
        CHECK_FALSE(engine.isRecording());
        CHECK(engine.recordedFrames() == 0);
        CHECK(engine.recordLevel() == 0.0f);
        CHECK(engine.recordStop().empty());

        // die BassEngine ohne laufende Aufnahme: nichts abzuholen, falsche Angaben werden abgelehnt
        BassEngine bass;
        CHECK_FALSE(bass.isRecording());
        CHECK(bass.recordedFrames() == 0);
        CHECK(bass.recordStop().empty());
        CHECK_FALSE(bass.recordStart(-1, 0, 1.0));
        CHECK_FALSE(bass.recordStart(-1, kRate, 0.0));
        CHECK_FALSE(bass.isRecording());
    }

    TEST_CASE("Loop recording with input: the BassEngine records — ends by itself and can be cancelled")
    {
        if (qEnvironmentVariableIntValue("LUMIVIZ_AUFNAHME_BELEG") != 1)
        {
            MESSAGE("records from the default input — runs only with LUMIVIZ_AUFNAHME_BELEG=1; nothing checked");
            return;
        }
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};
        BassEngine engine;
        const bool withOutput = engine.initialize();

        const std::vector<AudioDeviceInfo> inputs = engine.getRecordDevices();
        std::string list;
        for (const AudioDeviceInfo& e : inputs)
            list += "\n  " + std::to_string(e.id) + ": " + e.name.toStdString() + (e.isDefault ? " [Standard]" : "") +
                     (e.isLoopback ? " [Mitschnitt der Ausgabe]" : "");
        MESSAGE("Inputs of the BassEngine (" << (withOutput ? std::string("with") : std::string("without")) << " output device):" << list);
        if (!engine.recordStart(-1, kRate, 0.5))
        {
            MESSAGE("no input could be opened (" << engine.getLastError().toStdString() << "): nothing checked");
            return;
        }
        CHECK(engine.isRecording());

        // --- eine halbe Sekunde: die Aufnahme endet von selbst, genau bei der verlangten Menge
        QElapsedTimer clock;
        clock.start();
        std::int64_t before = 0;
        std::int64_t smallestStep = 0;
        float level = 0.0f;
        while (engine.isRecording() && clock.elapsed() < 3000)
        {
            QThread::msleep(2);
            const std::int64_t now = engine.recordedFrames();
            if (now > before && (smallestStep == 0 || now - before < smallestStep)) smallestStep = now - before;
            before = now;
            level = std::max(level, engine.recordLevel());
        }
        const qint64 durationMs = clock.elapsed();
        CHECK_FALSE(engine.isRecording());
        CHECK(engine.recordedFrames() == 24000);
        const std::vector<float> data = engine.recordStop();
        CHECK(data.size() == 2 * 24000);
        CHECK(engine.recordStop().empty());  // abgeholt ist abgeholt
        CHECK(engine.recordedFrames() == 0);
        MESSAGE("half a second requested: finished after " << durationMs << " ms, smallest increase " << smallestStep
                << " samples (" << std::to_string(1000.0 * static_cast<double>(smallestStep) / kRate)
                << " ms), largest level " << std::to_string(level) << ", peak of the recording "
                << std::to_string(peakIn(data, {0, 24000})));

        // --- abgebrochen nach rund 300 ms: was bis dahin kam
        REQUIRE(engine.recordStart(-1, kRate, 30.0));
        QThread::msleep(300);
        const std::vector<float> brief = engine.recordStop();
        CHECK_FALSE(engine.isRecording());
        CHECK(brief.size() % 2 == 0);
        CHECK(brief.size() / 2 < 24000u);
        MESSAGE("cancelled after 300 ms: " << brief.size() / 2 << " samples");
        // danach kommt nichts mehr an
        QThread::msleep(150);
        CHECK(engine.recordedFrames() == 0);

        // --- eine neue Aufnahme verwirft die laufende
        REQUIRE(engine.recordStart(-1, kRate, 30.0));
        QThread::msleep(120);
        REQUIRE(engine.recordStart(-1, kRate, 30.0));
        CHECK(engine.recordedFrames() < 4800);
        (void)engine.recordStop();
        if (withOutput) CHECK(engine.isInitialized());
    }
}
