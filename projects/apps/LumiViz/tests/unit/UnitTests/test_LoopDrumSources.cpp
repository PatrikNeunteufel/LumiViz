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
struct Ordner
{
    QTemporaryDir tmp;
    QString samples;
    Ordner()
    {
        REQUIRE(tmp.isValid());
        samples = QDir(tmp.path()).filePath(QStringLiteral("samples"));
        setOwnSampleFolderForTests(samples);
        forgetSampleData();
    }
    ~Ordner()
    {
        setOwnSampleFolderForTests(QString());
        forgetSampleData();
    }
    [[nodiscard]] QString datei(const QString& rel, const QByteArray& inhalt) const
    {
        const QString pfad = QDir(tmp.path()).filePath(rel);
        REQUIRE(QDir().mkpath(QFileInfo(pfad).absolutePath()));
        QFile f(pfad);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write(inhalt);
        return pfad;
    }
};

/// Ein Sinus von einer Sekunde in `rate`, rechts halb so laut.
std::vector<float> sinus(int rate)
{
    std::vector<float> daten(2 * static_cast<std::size_t>(rate));
    for (std::size_t t = 0; t < static_cast<std::size_t>(rate); ++t)
    {
        const auto wert = static_cast<float>(0.8 * std::sin(2.0 * kPi * 440.0 * static_cast<double>(t) / rate));
        daten[2 * t] = wert;
        daten[2 * t + 1] = 0.5f * wert;
    }
    return daten;
}

/// Die Engine aus Pappe dekodiert: was es als Datei gibt, ist ein Sinus.
class DekodierEngine : public papp::PappMischEngine
{
public:
    QStringList gefragt;
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int sampleRate, double) override
    {
        gefragt << QFileInfo(filePath).fileName();
        return QFileInfo::exists(filePath) ? sinus(sampleRate) : std::vector<float>{};
    }
};

/// Ein Drumkit „D" mit drei Spuren: aus dem Kit, ein eigenes Sample, ein Instrument.
Loop dreiQuellen(const QString& instrument)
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

TEST_SUITE("Loop Drum-Quellen")
{
    TEST_CASE("Loop Drum-Spur: drei Arten von Klang — was sie spielt, die Namen im Ablauf")
    {
        // --- eine Spur spielt ihren Klang, oder den Ton ihres Instruments
        Track spur;
        CHECK(spur.instrument.isEmpty());
        CHECK(spur.height == 60);
        CHECK(spur.durationMs == 250);
        CHECK(spur.isPlaying().isEmpty());
        spur.sound = QStringLiteral("kit:kick");
        CHECK(spur.isPlaying() == QStringLiteral("kit:kick"));
        spur.instrument = QStringLiteral("user:kick_2");
        spur.height = 36;
        spur.durationMs = 500;
        CHECK(spur.isPlaying() == QStringLiteral("inst:user:kick_2:36:500"));  // der Klang zaehlt nicht mehr, bleibt aber stehen
        CHECK(spur.sound == QStringLiteral("kit:kick"));
        QString instrument;
        int hoehe = 0;
        int dauer = 0;
        REQUIRE(parseTone(spur.isPlaying(), instrument, hoehe, dauer));
        CHECK(instrument == QStringLiteral("user:kick_2"));
        CHECK(hoehe == 36);
        CHECK(dauer == 500);

        CHECK(isOwnSound(QStringLiteral("user:knock")));
        CHECK_FALSE(isOwnSound(QStringLiteral("kit:kick")));
        CHECK_FALSE(isOwnSound(QStringLiteral("C:/x/knock.wav")));

        // --- der Loop nennt je Spur, was sie spielt; der Ablauf bindet die Schlaege daran
        const Loop loop = dreiQuellen(QStringLiteral("organ"));
        CHECK(loop.soundNames() ==
              QStringList{QStringLiteral("kit:kick"), QStringLiteral("user:knock"), QStringLiteral("inst:organ:36:400")});
        const Procedure ablauf = plane(loop, 44100);
        REQUIRE(ablauf.voices.size() == 3);
        CHECK(ablauf.voices[0].sound == 0);
        CHECK(ablauf.voices[1].sound == 1);
        CHECK(ablauf.voices[2].sound == 2);
        REQUIRE(ablauf.voices[2].strikes.size() == 2);
        CHECK(ablauf.voices[2].strikes[0].left == doctest::Approx(0.7f));  // die Lautstaerke der Spur gilt auch dem Ton
        CHECK(ablauf.voices[2].strikes[1].left == doctest::Approx(0.35f));

        // eine andere Note oder Laenge ist ein anderer Ton; zwei Spuren mit demselben teilen ihn sich
        Loop zwei = loop;
        zwei.pattern[0].lanes[0] = zwei.pattern[0].lanes[2];
        CHECK(zwei.soundNames() == QStringList{QStringLiteral("inst:organ:36:400"), QStringLiteral("user:knock")});
        zwei.pattern[0].lanes[0].height = 38;
        CHECK(zwei.soundNames().size() == 3);
        CHECK(zwei.soundNames().first() == QStringLiteral("inst:organ:38:400"));
    }

    TEST_CASE("Loop Drum-Spur in der Datei: Fassung 4 — ein eigenes Sample bleibt, wie es heisst; das Instrument mit Note und Laenge")
    {
        const Ordner u;
        (void)u.datei(QStringLiteral("samples/knock.wav"), "AAAA");
        const QString instDatei = u.datei(QStringLiteral("loops/zap.lvinst"), "{}");
        const QString basis = QDir(u.tmp.path()).filePath(QStringLiteral("loops"));
        const Loop loop = dreiQuellen(instDatei);

        const QJsonObject json = alsJson(loop, basis);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // die Felder gibt es seit Fassung 4; geschrieben wird die juengste
        const QJsonArray spuren = json.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks")).toArray();
        REQUIRE(spuren.size() == 3);
        CHECK(spuren.at(0).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("kit:kick"));
        CHECK_FALSE(spuren.at(0).toObject().contains(QStringLiteral("instrument")));
        CHECK_FALSE(spuren.at(0).toObject().contains(QStringLiteral("note")));
        // ein eigenes Sample ist kein Pfad: es steht da, wie es heisst
        CHECK(spuren.at(1).toObject().value(QStringLiteral("sound")).toString() == QStringLiteral("user:knock"));
        // das Instrument: eine Datei unter dem Ordner des Loops steht relativ; der Klang bleibt daneben stehen
        const QJsonObject zap = spuren.at(2).toObject();
        CHECK(zap.value(QStringLiteral("instrument")).toString() == QStringLiteral("zap.lvinst"));
        CHECK(zap.value(QStringLiteral("note")).toInt() == 36);
        CHECK(zap.value(QStringLiteral("length")).toInt() == 400);
        CHECK(zap.value(QStringLiteral("sound")).toString() == QStringLiteral("kit:snare"));

        Loop gelesen;
        QStringList bericht;
        REQUIRE(fromJson(json, gelesen, basis, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(gelesen == loop);

        // --- ein mitgeliefertes oder eigenes Instrument steht beim Namen
        Loop benannt = dreiQuellen(QStringLiteral("user:kick_2"));
        const QJsonObject json2 = alsJson(benannt, basis);
        CHECK(json2.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("tracks")).toArray().at(2).toObject()
                  .value(QStringLiteral("instrument")).toString() == QStringLiteral("user:kick_2"));
        REQUIRE(fromJson(json2, gelesen, basis, &bericht));
        CHECK(gelesen == benannt);
        CHECK(bericht.isEmpty());  // ob es das Instrument gibt, sagt erst das Laden der Klaenge

        // --- was fehlt, steht im Bericht: das Sample, die Datei des Instruments
        REQUIRE(deleteOwnSample(QStringLiteral("knock")));
        QFile::remove(instDatei);
        REQUIRE(fromJson(json, gelesen, basis, &bericht));
        CHECK(bericht == QStringList{QStringLiteral("Sample not found: user:knock"),
                                     QStringLiteral("File not found: ") + QDir::toNativeSeparators(instDatei)});
        CHECK(gelesen == loop);  // der Loop steht trotzdem da, wie er war

        // --- eine Datei der Fassung 3 kennt das alles nicht: die Spur spielt ihren Klang
        QJsonObject alt = json;
        alt[QStringLiteral("version")] = 3;
        {
            QJsonArray muster = alt.value(QStringLiteral("patterns")).toArray();
            QJsonObject m = muster.at(0).toObject();
            QJsonArray tracks = m.value(QStringLiteral("tracks")).toArray();
            QJsonObject dritte = tracks.at(2).toObject();
            dritte.remove(QStringLiteral("instrument"));
            dritte.remove(QStringLiteral("note"));
            dritte.remove(QStringLiteral("length"));
            tracks[2] = dritte;
            m[QStringLiteral("tracks")] = tracks;
            muster[0] = m;
            alt[QStringLiteral("patterns")] = muster;
        }
        bericht.clear();
        REQUIRE(fromJson(alt, gelesen, basis, &bericht));
        const Track& ohne = gelesen.pattern[0].lanes[2];
        CHECK(ohne.instrument.isEmpty());
        CHECK(ohne.height == 60);
        CHECK(ohne.durationMs == 250);
        CHECK(ohne.isPlaying() == QStringLiteral("kit:snare"));

        // --- Werte in ihren Grenzen; eine Fassung von morgen sagt es
        QJsonObject wild = json;
        {
            QJsonArray muster = wild.value(QStringLiteral("patterns")).toArray();
            QJsonObject m = muster.at(0).toObject();
            QJsonArray tracks = m.value(QStringLiteral("tracks")).toArray();
            QJsonObject dritte = tracks.at(2).toObject();
            dritte[QStringLiteral("note")] = 999;
            dritte[QStringLiteral("length")] = 0;
            tracks[2] = dritte;
            QJsonObject erste = tracks.at(0).toObject();
            erste[QStringLiteral("instrument")] = QStringLiteral("organ");
            erste[QStringLiteral("length")] = 99999999;
            tracks[0] = erste;
            m[QStringLiteral("tracks")] = tracks;
            muster[0] = m;
            wild[QStringLiteral("patterns")] = muster;
            wild[QStringLiteral("version")] = alsJson(Loop{}).value(QStringLiteral("version")).toInt() + 1;  // von morgen
        }
        bericht.clear();
        REQUIRE(fromJson(wild, gelesen, basis, &bericht));
        CHECK(gelesen.pattern[0].lanes[2].height == 127);
        CHECK(gelesen.pattern[0].lanes[2].durationMs == 1);
        CHECK(gelesen.pattern[0].lanes[0].durationMs == 30000);
        CHECK(bericht.contains(QStringLiteral("File was written by a newer version")));
    }

    TEST_CASE("Loop Drum-Spur: ein eigenes Sample wird geladen — und als Instrument gespielt klingt es wie die Datei")
    {
        const Ordner u;
        DekodierEngine engine;
        (void)u.datei(QStringLiteral("samples/knock.wav"), "AAAA");

        // --- ein eigenes Sample als Klang einer Spur: die Engine dekodiert seine Datei
        CHECK(soundFile(QStringLiteral("user:knock")) == QDir(u.samples).filePath(QStringLiteral("knock.wav")));
        CHECK(soundFile(QStringLiteral("user:gibt_es_nicht")).isEmpty());
        CHECK(soundFile(QStringLiteral("user:../samples/knock")).isEmpty());  // nichts ausserhalb des Ordners
        QStringList bericht;
        const Sounds direkt =
            loadSounds({QStringLiteral("user:knock"), QStringLiteral("user:gibt_es_nicht")}, engine, 48000, &bericht);
        REQUIRE(direkt.size() == 2);
        REQUIRE(direkt[0] != nullptr);
        CHECK(direkt[0]->data == sinus(48000));
        CHECK(direkt[1] == nullptr);
        CHECK(bericht == QStringList{QStringLiteral("Sound not loaded: user:gibt_es_nicht")});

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
        const QString pfad = QDir(u.tmp.path()).filePath(QStringLiteral("knock_2.lvinst"));
        REQUIRE(saveInstrument(instrument, pfad));
        Track spur;
        spur.instrument = pfad;
        spur.height = 60;
        spur.durationMs = 1000;
        bericht.clear();
        const Sounds alsTon = loadSounds({spur.isPlaying()}, engine, 48000, &bericht);
        REQUIRE(alsTon.size() == 1);
        CHECK(bericht.isEmpty());
        REQUIRE(alsTon[0] != nullptr);
        REQUIRE(alsTon[0]->frames() >= 48000);
        bool gleich = true;
        for (std::size_t i = 0; i < 2 * 47999; ++i)
            if (alsTon[0]->data[i] != direkt[0]->data[i]) gleich = false;
        CHECK(gleich);
        // dahinter ist nichts mehr: die Aufnahme ist zu Ende
        float rest = 0.0f;
        for (std::size_t i = 2 * 48000; i < alsTon[0]->data.size(); ++i) rest = std::max(rest, std::abs(alsTon[0]->data[i]));
        CHECK(rest == 0.0f);
    }

    TEST_CASE("Loop Drum-Spur: eine Sample-Schicht nennt einen Klang des Kits — und die Art Drums")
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
        const std::vector<InstrumentArt>& arten = instrumentKinds();
        REQUIRE(arten.size() == 9);
        CHECK(QLatin1String(arten[6].key) == QLatin1String("percussion"));
        CHECK(QLatin1String(arten[7].key) == QLatin1String("drums"));
        CHECK(QLatin1String(arten[7].title) == QLatin1String("Drums"));
        CHECK(QLatin1String(arten[8].key) == QLatin1String("unusual"));
        CHECK(validKind(QStringLiteral("Drums")) == QStringLiteral("drums"));
        CHECK(kindTitle(QStringLiteral("drums")) == QStringLiteral("Drums"));
        CHECK(InstrumentPalette::pitchForKind(QStringLiteral("drums")) == 36);
        CHECK(InstrumentPalette::pitchForKind(QStringLiteral("bass")) == 36);
        CHECK(InstrumentPalette::pitchForKind(QStringLiteral("keys")) == 60);
        // ein Instrument mit dieser Art liest und schreibt sich
        Instrument schlag;
        schlag.title = QStringLiteral("Kick 2");
        schlag.art = QStringLiteral("drums");
        Instrument gelesen;
        REQUIRE(fromJson(alsJson(schlag), gelesen));
        CHECK(gelesen.art == QStringLiteral("drums"));
    }
}
