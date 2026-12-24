/**
 * @file test_LoopWaveTaktachse.cpp
 * @brief Loop, Stufe 15e: Wave-Clips in der Taktachse, im Loop-Panel und in Publish
 *        (docs/audio/Loop_Konzept.md §4p; Skizze SK15-1 a, Entscheide WV2 a, WV3 a)
 *
 * - Das Modell: `neuerWaveClip` — Laenge aus der Datei bei Bezugstempo, aufgerundet; der Name
 *   nach der Datei; ohne Platz ein neuer Kanal.
 * - Die Taktachse wie im Programm: *New wave clip...* im Menue eines freien Takts, mit
 *   Dateiwahl und der Frage S2 a (gemerkt); die Welle am Clip, die Marken ~ und ♪.
 * - Das Loop-Panel oeffnet fuer ein Wave-Muster den Wave editor; eine Aenderung dort kommt im
 *   Loop an.
 * - Publish packt die Datei als Sample mit, dazu, was die Herkunft nennt (WV2 a, WV7 a).
 *
 * Ohne Ton und ohne gezeigtes Fenster; der Dekodierer liefert drei Sekunden gleichmaessigen Ton.
 * `LUMIVIZ_WAVE_ACHSE_BILD=<datei.png>` legt ein Bild der Taktachse ab.
 */

#include <doctest.h>

#include "PappTon.hpp"
#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/BarRuler.hpp"
#include "loop/WaveEditor.hpp"
#include "TonhoehenOrdner.hpp"
#include "package/Import.hpp"
#include "package/Packing.hpp"
#include "package/Collector.hpp"
#include "services/ServiceContainer.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QSettings>
#include <QTemporaryDir>

#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopWaveTaktachse"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Drei Sekunden gleichmaessiger Ton, gleich in welcher Rate.
std::vector<float> dreiSekunden(const QString&, int rate, double)
{
    return std::vector<float>(static_cast<std::size_t>(2 * 3 * rate), 0.5f);
}

/// Eine Datei mit Inhalt (gelesen wird ueber den Dekodierer).
QString schreibe(const QString& ordner, const QString& name)
{
    REQUIRE(QDir().mkpath(ordner));
    const QString pfad = QDir(ordner).filePath(name);
    QFile f(pfad);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write("RIFF");
    return pfad;
}

/// 120 BPM, 4/4 (ein Takt = 2 s); im Kanal K ein Drum-Clip D (4 Takte) ab Takt 8.
Loop mitDrums()
{
    Loop loop;
    Pattern d;
    d.name = QStringLiteral("D");
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    loop.pattern = {d};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("D"), 8, 1}}}};
    loop.sanitize();
    return loop;
}

/// Die Engine aus Pappe, die dekodiert.
class WavePappEngine : public papp::PappMischEngine
{
public:
    [[nodiscard]] std::vector<float> decodeStereo(const QString& datei, int rate, double sekunden) override
    {
        return dreiSekunden(datei, rate, sekunden);
    }
};

}  // namespace

TEST_SUITE("LoopWaveTaktachse")
{
    TEST_CASE("Loop Wave 15e: neuerWaveClip im Modell")
    {
        Loop loop = mitDrums();
        // 5 s bei 2 s je Takt: 3 Takte, vor dem Drum-Clip ist Platz
        const std::optional<ClipPlace> eins = newWaveClip(loop, 0, 0, QStringLiteral("/a/voc.wav"), QStringLiteral("voc"), 5.0);
        REQUIRE(eins.has_value());
        CHECK(*eins == ClipPlace{0, 0});
        const Pattern* voc = loop.findPattern(QStringLiteral("voc"));
        REQUIRE(voc != nullptr);
        CHECK(voc->art == PatternKind::Wave);
        CHECK(voc->bars == 3);
        CHECK(voc->wave.file == QStringLiteral("/a/voc.wav"));
        CHECK(voc->wave.referenceBpm == 120.0);
        // derselbe Titel noch einmal: ein neuer Name; ohne Laenge vier Takte
        const std::optional<ClipPlace> zwei = newWaveClip(loop, 0, 12, QStringLiteral("/a/voc.wav"), QStringLiteral("voc"), 0.0);
        REQUIRE(zwei.has_value());
        CHECK(loop.findPattern(QStringLiteral("voc 1"))->bars == kBarsNew);
        // kein Platz (3 Takte ab Takt 6 reichen in den Drum-Clip): ein neuer Kanal
        const std::optional<ClipPlace> drei = newWaveClip(loop, 0, 6, QStringLiteral("/a/voc.wav"), QStringLiteral("voc"), 5.0);
        REQUIRE(drei.has_value());
        CHECK(drei->channel == 1);
        CHECK(loop.channels[1].name == QStringLiteral("voc 2"));
        CHECK(loop.channels[1].clips[0].startBar == 6);
        // nichts zu tun
        CHECK_FALSE(newWaveClip(loop, 0, 0, QString(), QStringLiteral("x"), 1.0).has_value());
        CHECK_FALSE(newWaveClip(loop, 9, 0, QStringLiteral("/a/voc.wav"), QStringLiteral("x"), 1.0).has_value());
    }

    TEST_CASE("Loop Wave 15e: Taktachse — New wave clip..., Welle und Marken")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString datei = schreibe(QDir(ordner.path()).filePath(QStringLiteral("aufnahmen")), QStringLiteral("voc.wav"));
        setSampleCopyChoice(SampleCopy::InPlace);  // S2 a gemerkt: keine Frage

        BarRuler achse;  // nicht gezeigt
        achse.resize(900, 260);
        achse.setLoop(mitDrums(), true);
        achse.setDecoder(&dreiSekunden);
        Loop letzter;
        QStringList gemeldet;
        QObject::connect(&achse, &BarRuler::edited, [&](const Loop& neu, const QString& was) {
            letzter = neu;
            gemeldet << was;
        });
        QString titel;
        BarRuler::setFileChoiceForTests([&](bool, const QString& t, const QString&, const QString&) {
            titel = t;
            return datei;
        });

        // das Menue eines freien Takts: New wave clip... hinter New instrument clip
        QStringList texte;
        lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
            QAction* wave = nullptr;
            for (QAction* a : menue.actions())
            {
                if (a->isSeparator()) continue;
                texte << a->text();
                if (a->text() == QStringLiteral("New wave clip...")) wave = a;
            }
            return wave;
        });
        const QPoint frei(achse.xOfBar(0) + 4, achse.clipRectangle(0, 0).center().y());
        QContextMenuEvent rechts(QContextMenuEvent::Mouse, frei, achse.mapToGlobal(frei));
        QCoreApplication::sendEvent(&achse, &rechts);
        lumi::ui::setzeMenueBeobachterFuerTests({});
        const qsizetype instrument = texte.indexOf(QStringLiteral("New instrument clip"));
        REQUIRE(instrument >= 0);
        CHECK(texte.value(instrument + 1) == QStringLiteral("New wave clip..."));
        CHECK(titel == QStringLiteral("New wave clip"));
        CHECK(gemeldet == QStringList{QStringLiteral("New wave clip")});
        const Pattern* voc = letzter.findPattern(QStringLiteral("voc"));
        REQUIRE(voc != nullptr);
        CHECK(voc->art == PatternKind::Wave);
        CHECK(voc->bars == 2);  // 3 s bei 2 s je Takt
        CHECK(voc->wave.file == datei);
        REQUIRE(achse.selection() != nullptr);
        CHECK(achse.selection()->pattern == QStringLiteral("voc"));
        CHECK(achse.waveImage(datei).seconds == doctest::Approx(3.0));

        // die Marken
        Pattern m = *voc;
        CHECK(BarRuler::waveMarker(m).isEmpty());
        m.wave.followsTempo = true;
        CHECK(BarRuler::waveMarker(m) == QStringLiteral("~"));
        m.wave.autotune.sections = {{0.0, 1.0, 60, 0, 1.0, 0.0}};
        CHECK(BarRuler::waveMarker(m) == QStringLiteral("~♪"));

        SUBCASE("zu den eigenen Samples kopiert: user:<name>")
        {
            QTemporaryDir samples;
            REQUIRE(samples.isValid());
            setOwnSampleFolderForTests(samples.path());
            setSampleCopyChoice(SampleCopy::Copy);
            achse.setLoop(letzter, true);
            REQUIRE(achse.newWaveClip(0, 12));
            setOwnSampleFolderForTests(QString());
            CHECK(letzter.findPattern(QStringLiteral("voc 1"))->wave.file == QStringLiteral("user:voc"));
        }
        SUBCASE("abgebrochen: nichts")
        {
            BarRuler::setFileChoiceForTests([](bool, const QString&, const QString&, const QString&) { return QString(); });
            CHECK_FALSE(achse.newWaveClip(0, 12));
            CHECK(gemeldet.size() == 1);
        }
        BarRuler::setFileChoiceForTests({});

        const QString bild = qEnvironmentVariable("LUMIVIZ_WAVE_ACHSE_BILD");
        if (!bild.isEmpty())
        {
            Loop zeigen = letzter;
            Pattern* w = patternIn(zeigen, QStringLiteral("voc"));
            w->wave.followsTempo = true;
            w->wave.autotune.sections = {{0.5, 1.0, 62, 0, 1.0, 20.0}};
            zeigen.channels[0].clips[0].repeats = 3;
            zeigen.sanitize();
            achse.setLoop(zeigen, true);
            CHECK(achse.grab().save(bild));
        }
    }

    TEST_CASE("Loop Wave 15e: das Loop-Panel oeffnet den Wave editor")
    {
        TonhoehenOrdner tonhoehe;  // Stufe 15i: der Editor misst im Hintergrund
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString datei = schreibe(ordner.path(), QStringLiteral("voc.wav"));
        ServiceContainer dienste;
        dienste.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new WavePappEngine); });
        LoopPanel panel(dienste);  // nicht gezeigt
        panel.fresh();
        REQUIRE(panel.barRuler()->insertWaveClip(0, 0, datei));
        const Pattern* voc = panel.loop().findPattern(QStringLiteral("voc"));
        REQUIRE(voc != nullptr);
        CHECK(voc->bars == 2);  // die Taktachse liest die Laenge ueber die Engine

        CHECK(panel.waveEditor() == nullptr);
        REQUIRE(panel.openEditor(QStringLiteral("voc"), false));
        WaveEditor* editor = panel.waveEditor();
        REQUIRE(editor != nullptr);
        CHECK(panel.editor() == nullptr);
        CHECK(panel.instrumentEditor() == nullptr);
        CHECK(editor->pattern() == QStringLiteral("voc"));
        CHECK(editor->fileInfoText().startsWith(QStringLiteral("3.00 s")));
        // eine Aenderung im Editor kommt im Loop an
        editor->findChild<QDoubleSpinBox*>(QStringLiteral("waveGain"))->setValue(-3.0);
        CHECK(panel.loop().findPattern(QStringLiteral("voc"))->wave.gainDb == -3.0);
        // die Basis heisst jetzt anders: der Editor folgt ihr
        Loop umbenannt = panel.loop();
        REQUIRE(renameBase(umbenannt, QStringLiteral("voc"), QStringLiteral("Lead")));
        panel.setLoop(umbenannt);
        CHECK(editor->pattern() == QStringLiteral("Lead"));
    }

    TEST_CASE("Loop Wave 15e: Publish packt die Datei als Sample mit, dazu die Herkunft")
    {
        Anwendung anwendung;
        EigeneEinstellungen einstellungen;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString aufnahmen = QDir(ordner.path()).filePath(QStringLiteral("aufnahmen"));
        const QString voc = schreibe(aufnahmen, QStringLiteral("voc.wav"));
        const QString kick = schreibe(aufnahmen, QStringLiteral("kick_rec.wav"));

        // die Herkunft: ein Drum-Clip, der ein Sample auf der Platte nennt
        Loop clip;
        Pattern d;
        d.name = QStringLiteral("D");
        d.lanes = {{QStringLiteral("Kick"), kick, 1.0, 0.0, false}};
        clip.pattern = {d};
        clip.channels = {{QStringLiteral("K"), true, {{QStringLiteral("D"), 0, 1}}}};
        clip.sanitize();
        Loop loop;
        Pattern w;
        w.name = QStringLiteral("Voc");
        w.art = PatternKind::Wave;
        w.wave.file = voc;
        w.wave.origin = Origin(clip);
        loop.pattern = {w};
        loop.channels = {{QStringLiteral("V"), true, {{QStringLiteral("Voc"), 0, 1}}}};
        loop.sanitize();
        const QString loopDatei = QDir(ordner.path()).filePath(QStringLiteral("loops/w.lvloop"));
        REQUIRE(QDir().mkpath(QFileInfo(loopDatei).absolutePath()));
        REQUIRE(saveLoop(loop, loopDatei));

        const lumi::package::FoundItem fund = lumi::package::collect(loopDatei);
        REQUIRE_MESSAGE(fund.ok, fund.errorText.toStdString());
        CHECK(fund.find(lumi::package::Art::Sample, QStringLiteral("voc")) != nullptr);
        CHECK(fund.find(lumi::package::Art::Sample, QStringLiteral("kick_rec")) != nullptr);

        const QString paket = QDir(ordner.path()).filePath(lumi::package::packageName(fund));
        REQUIRE(lumi::package::pack(fund, paket, QStringLiteral("1.2.3")).ok);
        const lumi::package::PackageContent inhalt = lumi::package::openPackage(paket);
        REQUIRE_MESSAGE(inhalt.ok, inhalt.errorText.toStdString());
        const QJsonObject gepackt = QJsonDocument::fromJson(lumi::package::packageData(paket, inhalt.mainPath)).object();
        const QJsonObject muster = gepackt.value(QStringLiteral("patterns")).toArray()[0].toObject();
        CHECK(muster.value(QStringLiteral("file")).toString() == QStringLiteral("user:voc"));
        const QJsonObject herkunft = muster.value(QStringLiteral("origin")).toObject().value(QStringLiteral("loop")).toObject();
        const QJsonObject spur =
            herkunft.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("tracks")).toArray()[0].toObject();
        CHECK(spur.value(QStringLiteral("sound")).toString() == QStringLiteral("user:kick_rec"));
    }
}
