/**
 * @file test_LoopDrumQuellen.cpp
 * @brief Loop, Stufe 11c, Schritt 1: eine Drum-Spur mit drei Arten von Klang —
 *        aus dem Kit, ein eigenes Sample, ein Instrument mit Note und Laenge;
 *        `.lvloop` in Fassung 4; die Art „Drums"
 *        (docs/audio/Loop_Konzept.md §4h; Entscheide K1 a, K2 a, K3 a, Patrik S115)
 *
 * Ohne Ton, ohne Fenster. Eigene Samples liegen in einem Wegwerf-Ordner, die
 * Engine aus Pappe gibt beim Dekodieren einen gerechneten Sinus heraus.
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Kit.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Sample.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cmath>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// Eigene Samples in einem Wegwerf-Ordner; nach dem Fall ist nichts gemerkt.
struct Folder
{
    QTemporaryDir tmp;
    QString samples;
    Folder()
    {
        REQUIRE(tmp.isValid());
        samples = QDir(tmp.path()).filePath(QStringLiteral("samples"));
        setOwnSampleFolderForTests(samples);
        forgetSampleData();
    }
    ~Folder()
    {
        setOwnSampleFolderForTests(QString());
        forgetSampleData();
    }
    [[nodiscard]] QString file(const QString& rel, const QByteArray& content) const
    {
        const QString filePath = QDir(tmp.path()).filePath(rel);
        REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
        QFile f(filePath);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(content);
        return filePath;
    }
};

/// Ein Sinus von einer Sekunde in `rate`, rechts halb so laut.
std::vector<float> sinus(int rate)
{
    std::vector<float> data(2 * static_cast<std::size_t>(rate));
    for (std::size_t t = 0; t < static_cast<std::size_t>(rate); ++t)
    {
        const auto value = static_cast<float>(0.8 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(t) / rate));
        data[2 * t] = value;
        data[2 * t + 1] = 0.5f * value;
    }
    return data;
}

/// Die Engine aus Pappe dekodiert: was es als Datei gibt, ist ein Sinus.
class DecodeEngine : public fake::FakeMixEngine
{
public:
    QStringList asked;
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int sampleRate, double) override
    {
        asked << QFileInfo(filePath).fileName();
        return QFileInfo::exists(filePath) ? sinus(sampleRate) : std::vector<float>{};
    }
};

/// Ein Drumkit „D" mit drei Spuren: aus dem Kit, ein eigenes Sample, ein Instrument.
Loop threeSources(const QString& instrument)
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("D");
    Track zap{QStringLiteral("Zap"), QStringLiteral("kit:snare"), 0.7, 0.0, false};
    zap.instrument = instrument;
    zap.height = 36;
    zap.durationMs = 400;
    m.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                {QStringLiteral("Knock"), QStringLiteral("user:knock"), 0.8, -0.5, false},
                zap};
    m.rows = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0.5}};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("Loop drum sources")
{
    TEST_CASE("Loop drum track: three kinds of sound — what it plays; the names in the procedure")
    {
        // --- eine Spur spielt ihren Klang, oder den Ton ihres Instruments
        Track lane;
        CHECK(lane.instrument.isEmpty());
        CHECK(lane.height == 60);
        CHECK(lane.durationMs == 250);
        CHECK(lane.isPlaying().isEmpty());
        lane.sound = QStringLiteral("kit:kick");
        CHECK(lane.isPlaying() == QStringLiteral("kit:kick"));
        lane.instrument = QStringLiteral("user:kick_2");
        lane.height = 36;
        lane.durationMs = 500;
        CHECK(lane.isPlaying() == QStringLiteral("inst:user:kick_2:36:500"));  // der Klang zaehlt nicht mehr, bleibt aber stehen
        CHECK(lane.sound == QStringLiteral("kit:kick"));
        QString instrument;
        int height = 0;
        int duration = 0;
        REQUIRE(parseTone(lane.isPlaying(), instrument, height, duration));
        CHECK(instrument == QStringLiteral("user:kick_2"));
        CHECK(height == 36);
        CHECK(duration == 500);

        CHECK(isOwnSound(QStringLiteral("user:knock")));
        CHECK_FALSE(isOwnSound(QStringLiteral("kit:kick")));
        CHECK_FALSE(isOwnSound(QStringLiteral("C:/x/knock.wav")));

        // --- der Loop nennt je Spur, was sie spielt; der Ablauf bindet die Schlaege daran
        const Loop loop = threeSources(QStringLiteral("organ"));
        CHECK(loop.soundNames() ==
              QStringList{QStringLiteral("kit:kick"), QStringLiteral("user:knock"), QStringLiteral("inst:organ:36:400")});
        const Procedure procedure = plane(loop, 44100);
        REQUIRE(procedure.voices.size() == 3);
        CHECK(procedure.voices[0].sound == 0);
        CHECK(procedure.voices[1].sound == 1);
        CHECK(procedure.voices[2].sound == 2);
        REQUIRE(procedure.voices[2].strikes.size() == 2);
        CHECK(procedure.voices[2].strikes[0].left == doctest::Approx(0.7f));  // die Lautstaerke der Spur gilt auch dem Ton
        CHECK(procedure.voices[2].strikes[1].left == doctest::Approx(0.35f));

        // eine andere Note oder Laenge ist ein anderer Ton; zwei Spuren mit demselben teilen ihn sich
        Loop two = loop;
        two.pattern[0].lanes[0] = two.pattern[0].lanes[2];
        CHECK(two.soundNames() == QStringList{QStringLiteral("inst:organ:36:400"), QStringLiteral("user:knock")});
        two.pattern[0].lanes[0].height = 38;
        CHECK(two.soundNames().size() == 3);
        CHECK(two.soundNames().first() == QStringLiteral("inst:organ:38:400"));
    }

    TEST_CASE("Loop drum track in the file: version 4 — an own sample keeps its name; the instrument with note and length")
    {
        const Folder u;
        (void)u.file(QStringLiteral("samples/knock.wav"), "AAAA");
        const QString instFile = u.file(QStringLiteral("loops/zap.lvinst"), "{}");
        const QString basis = QDir(u.tmp.path()).filePath(QStringLiteral("loops"));
        const Loop loop = threeSources(instFile);

        const QJsonObject json = alsJson(loop, basis);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // die Felder gibt es seit Fassung 4; geschrieben wird die juengste
        const QJsonArray lanes = json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks")).toArray();
        REQUIRE(lanes.size() == 3);
        CHECK(lanes.at(0).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("kit:kick"));
        CHECK_FALSE(lanes.at(0).toObject().contains(QStringLiteral("instrument")));
        CHECK_FALSE(lanes.at(0).toObject().contains(QStringLiteral("note")));
        // ein eigenes Sample ist kein Pfad: es steht da, wie es heisst
        CHECK(lanes.at(1).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("user:knock"));
        // das Instrument: eine Datei unter dem Ordner des Loops steht relativ; der Klang bleibt daneben stehen
        const QJsonObject zap = lanes.at(2).toObject();
        CHECK(zap.value(QStringLiteral("instrument")).toString() == QStringLiteral("zap.lvinst"));
        CHECK(zap.value(QStringLiteral("note")).toInt() == 36);
        CHECK(zap.value(QStringLiteral("length")).toInt() == 400);
        CHECK(zap.value(QStringLiteral("sound")).toString() == QStringLiteral("kit:snare"));

        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, basis, &report));
        CHECK(report.isEmpty());
        CHECK(loaded == loop);

        // --- ein mitgeliefertes oder eigenes Instrument steht beim Namen
        Loop named = threeSources(QStringLiteral("user:kick_2"));
        const QJsonObject json2 = alsJson(named, basis);
        CHECK(json2.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks")).toArray().at(2).toObject()
                  .value(QStringLiteral("instrument")).toString() == QStringLiteral("user:kick_2"));
        REQUIRE(fromJson(json2, loaded, basis, &report));
        CHECK(loaded == named);
        CHECK(report.isEmpty());  // ob es das Instrument gibt, sagt erst das Laden der Klaenge

        // --- was fehlt, steht im Bericht: das Sample, die Datei des Instruments
        REQUIRE(deleteOwnSample(QStringLiteral("knock")));
        QFile::remove(instFile);
        REQUIRE(fromJson(json, loaded, basis, &report));
        CHECK(report == QStringList{QStringLiteral("Sample not found: user:knock"),
                                     QStringLiteral("File not found: ") + QDir::toNativeSeparators(instFile)});
        CHECK(loaded == loop);  // der Loop steht trotzdem da, wie er war

        // --- eine Datei der Fassung 3 kennt das alles nicht: die Spur spielt ihren Klang
        QJsonObject old = json;
        old[QStringLiteral("version")] = 3;
        {
            QJsonArray pattern = old.value(QStringLiteral("patterns")).toArray();
            QJsonObject m = pattern.at(0).toObject();
            QJsonArray tracks = m.value(QStringLiteral("tracks")).toArray();
            QJsonObject third = tracks.at(2).toObject();
            third.remove(QStringLiteral("instrument"));
            third.remove(QStringLiteral("note"));
            third.remove(QStringLiteral("length"));
            tracks[2] = third;
            m[QStringLiteral("tracks")] = tracks;
            pattern[0] = m;
            old[QStringLiteral("patterns")] = pattern;
        }
        report.clear();
        REQUIRE(fromJson(old, loaded, basis, &report));
        const Track& without = loaded.pattern[0].lanes[2];
        CHECK(without.instrument.isEmpty());
        CHECK(without.height == 60);
        CHECK(without.durationMs == 250);
        CHECK(without.isPlaying() == QStringLiteral("kit:snare"));

        // --- Werte in ihren Grenzen; eine Fassung von morgen sagt es
        QJsonObject wild = json;
        {
            QJsonArray pattern = wild.value(QStringLiteral("patterns")).toArray();
            QJsonObject m = pattern.at(0).toObject();
            QJsonArray tracks = m.value(QStringLiteral("tracks")).toArray();
            QJsonObject third = tracks.at(2).toObject();
            third[QStringLiteral("note")] = 999;
            third[QStringLiteral("length")] = 0;
            tracks[2] = third;
            QJsonObject first = tracks.at(0).toObject();
            first[QStringLiteral("instrument")] = QStringLiteral("organ");
            first[QStringLiteral("length")] = 99999999;
            tracks[0] = first;
            m[QStringLiteral("tracks")] = tracks;
            pattern[0] = m;
            wild[QStringLiteral("patterns")] = pattern;
            wild[QStringLiteral("version")] = alsJson(Loop{}).value(QStringLiteral("version")).toInt() + 1;  // von morgen
        }
        report.clear();
        REQUIRE(fromJson(wild, loaded, basis, &report));
        CHECK(loaded.pattern[0].lanes[2].height == 127);
        CHECK(loaded.pattern[0].lanes[2].durationMs == 1);
        CHECK(loaded.pattern[0].lanes[0].durationMs == 30000);
        CHECK(report.contains(QStringLiteral("File was written by a newer version")));
    }

    TEST_CASE("Loop drum track: an own sample is loaded — and played as an instrument it sounds like the file")
    {
        const Folder u;
        DecodeEngine engine;
        (void)u.file(QStringLiteral("samples/knock.wav"), "AAAA");

        // --- ein eigenes Sample als Klang einer Spur: die Engine dekodiert seine Datei
        CHECK(soundFile(QStringLiteral("user:knock")) == QDir(u.samples).filePath(QStringLiteral("knock.wav")));
        CHECK(soundFile(QStringLiteral("user:gibt_es_nicht")).isEmpty());
        CHECK(soundFile(QStringLiteral("user:../samples/knock")).isEmpty());  // nichts ausserhalb des Ordners
        QStringList report;
        const Sounds direct =
            loadSounds({QStringLiteral("user:knock"), QStringLiteral("user:gibt_es_nicht")}, engine, 48000, &report);
        REQUIRE(direct.size() == 2);
        REQUIRE(direct[0] != nullptr);
        CHECK(direct[0]->data == sinus(48000));
        CHECK(direct[1] == nullptr);
        CHECK(report == QStringList{QStringLiteral("Sound not loaded: user:gibt_es_nicht")});

        // --- dasselbe Sample in einer Sample-Schicht, gespielt bei seinem Grundton und so lang, wie es ist
        //     (das macht „Edit sound..." aus einer Spur): es klingt wie die Datei — nicht halb so laut
        Instrument instrument;
        instrument.title = QStringLiteral("Knock 2");
        Layer& s = instrument.layers[0];
        s.oscillation = Oscillation::Sample;
        s.sample = QStringLiteral("user:knock");
        s.rootNote = 60;
        s.attackMs = 0.0;
        s.hold = 1.0;
        const QString filePath = QDir(u.tmp.path()).filePath(QStringLiteral("knock_2.lvinst"));
        REQUIRE(saveInstrument(instrument, filePath));
        Track lane;
        lane.instrument = filePath;
        lane.height = 60;
        lane.durationMs = 1000;
        report.clear();
        const Sounds asTone = loadSounds({lane.isPlaying()}, engine, 48000, &report);
        REQUIRE(asTone.size() == 1);
        CHECK(report.isEmpty());
        REQUIRE(asTone[0] != nullptr);
        REQUIRE(asTone[0]->frames() >= 48000);
        bool same = true;
        for (std::size_t i = 0; i < 2 * 47999; ++i)
            if (asTone[0]->data[i] != direct[0]->data[i]) same = false;
        CHECK(same);
        // dahinter ist nichts mehr: die Aufnahme ist zu Ende
        float rest = 0.0f;
        for (std::size_t i = 2 * 48000; i < asTone[0]->data.size(); ++i) rest = std::max(rest, std::abs(asTone[0]->data[i]));
        CHECK(rest == 0.0f);
    }

    TEST_CASE("Loop drum track: a sample layer names a sound of the kit — and the kind Drums")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};

        // --- `kit:kick` in einer Sample-Schicht: die Datei des Kits, auf jedem Rechner
        const QString kick = soundFile(QStringLiteral("kit:kick"));
        REQUIRE_FALSE(kick.isEmpty());
        CHECK(sampleFile(QStringLiteral("kit:kick")) == kick);
        CHECK(QFileInfo::exists(sampleFile(QStringLiteral("kit:kick"))));
        CHECK(sampleTitle(QStringLiteral("kit:kick")) == QStringLiteral("kick"));
        CHECK(sampleFile(QStringLiteral("kit:../kit/kick")).isEmpty());  // nur Namen, die das Kit kennt
        CHECK_FALSE(isOwnSample(QStringLiteral("kit:kick")));

        // --- die neunte Art: zwischen Percussion und Unusual; ein Schlag spielt tief
        const std::vector<InstrumentArt>& kinds = instrumentKinds();
        REQUIRE(kinds.size() == 9);
        CHECK(QLatin1String(kinds[6].key) == QLatin1String("percussion"));
        CHECK(QLatin1String(kinds[7].key) == QLatin1String("drums"));
        CHECK(QLatin1String(kinds[7].title) == QLatin1String("Drums"));
        CHECK(QLatin1String(kinds[8].key) == QLatin1String("unusual"));
        CHECK(validKind(QStringLiteral("Drums")) == QStringLiteral("drums"));
        CHECK(kindTitle(QStringLiteral("drums")) == QStringLiteral("Drums"));
        CHECK(InstrumentPalette::pitchForKind(QStringLiteral("drums")) == 36);
        CHECK(InstrumentPalette::pitchForKind(QStringLiteral("bass")) == 36);
        CHECK(InstrumentPalette::pitchForKind(QStringLiteral("keys")) == 60);
        // ein Instrument mit dieser Art liest und schreibt sich
        Instrument strike;
        strike.title = QStringLiteral("Kick 2");
        strike.art = QStringLiteral("drums");
        Instrument loaded;
        REQUIRE(fromJson(alsJson(strike), loaded));
        CHECK(loaded.art == QStringLiteral("drums"));
    }
}
