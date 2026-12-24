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

#include "FakeTone.hpp"
#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/BarRuler.hpp"
#include "loop/WaveEditor.hpp"
#include "PitchFolder.hpp"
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

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopWaveBarRuler"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Drei Sekunden gleichmaessiger Ton, gleich in welcher Rate.
std::vector<float> threeSeconds(const QString&, int rate, double)
{
    return std::vector<float>(static_cast<std::size_t>(2 * 3 * rate), 0.5f);
}

/// Eine Datei mit Inhalt (gelesen wird ueber den Dekodierer).
QString write(const QString& folder, const QString& name)
{
    REQUIRE(QDir().mkpath(folder));
    const QString filePath = QDir(folder).filePath(name);
    QFile f(filePath);
    REQUIRE(f.open(QIODevice::WriteOnly));
    f.write("RIFF");
    return filePath;
}

/// 120 BPM, 4/4 (ein Takt = 2 s); im Kanal K ein Drum-Clip D (4 Takte) ab Takt 8.
Loop withDrums()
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
class FakeWaveEngine : public fake::FakeMixEngine
{
public:
    [[nodiscard]] std::vector<float> decodeStereo(const QString& file, int rate, double seconds) override
    {
        return threeSeconds(file, rate, seconds);
    }
};

}  // namespace

TEST_SUITE("LoopWaveBarRuler")
{
    TEST_CASE("Loop Wave 15e: newWaveClip in the model")
    {
        Loop loop = withDrums();
        // 5 s bei 2 s je Takt: 3 Takte, vor dem Drum-Clip ist Platz
        const std::optional<ClipPlace> one = newWaveClip(loop, 0, 0, QStringLiteral("/a/voc.wav"), QStringLiteral("voc"), 5.0);
        REQUIRE(one.has_value());
        CHECK(*one == ClipPlace{0, 0});
        const Pattern* voc = loop.findPattern(QStringLiteral("voc"));
        REQUIRE(voc != nullptr);
        CHECK(voc->art == PatternKind::Wave);
        CHECK(voc->bars == 3);
        CHECK(voc->wave.file == QStringLiteral("/a/voc.wav"));
        CHECK(voc->wave.referenceBpm == 120.0);
        // derselbe Titel noch einmal: ein neuer Name; ohne Laenge vier Takte
        const std::optional<ClipPlace> two = newWaveClip(loop, 0, 12, QStringLiteral("/a/voc.wav"), QStringLiteral("voc"), 0.0);
        REQUIRE(two.has_value());
        CHECK(loop.findPattern(QStringLiteral("voc 1"))->bars == kBarsNew);
        // kein Platz (3 Takte ab Takt 6 reichen in den Drum-Clip): ein neuer Kanal
        const std::optional<ClipPlace> three = newWaveClip(loop, 0, 6, QStringLiteral("/a/voc.wav"), QStringLiteral("voc"), 5.0);
        REQUIRE(three.has_value());
        CHECK(three->channel == 1);
        CHECK(loop.channels[1].name == QStringLiteral("voc 2"));
        CHECK(loop.channels[1].clips[0].startBar == 6);
        // nichts zu tun
        CHECK_FALSE(newWaveClip(loop, 0, 0, QString(), QStringLiteral("x"), 1.0).has_value());
        CHECK_FALSE(newWaveClip(loop, 9, 0, QStringLiteral("/a/voc.wav"), QStringLiteral("x"), 1.0).has_value());
    }

    TEST_CASE("Loop Wave 15e: bar ruler — New wave clip...; wave and markers")
    {
        Application application;
        OwnSettings settings;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString file = write(QDir(folder.path()).filePath(QStringLiteral("aufnahmen")), QStringLiteral("voc.wav"));
        setSampleCopyChoice(SampleCopy::InPlace);  // S2 a gemerkt: keine Frage

        BarRuler axis;  // nicht gezeigt
        axis.resize(900, 260);
        axis.setLoop(withDrums(), true);
        axis.setDecoder(&threeSeconds);
        Loop last;
        QStringList reported;
        QObject::connect(&axis, &BarRuler::edited, [&](const Loop& fresh, const QString& was) {
            last = fresh;
            reported << was;
        });
        QString title;
        BarRuler::setFileChoiceForTests([&](bool, const QString& t, const QString&, const QString&) {
            title = t;
            return file;
        });

        // das Menue eines freien Takts: New wave clip... hinter New instrument clip
        QStringList texts;
        lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
            QAction* wave = nullptr;
            for (QAction* a : menu.actions())
            {
                if (a->isSeparator()) continue;
                texts << a->text();
                if (a->text() == QStringLiteral("New wave clip...")) wave = a;
            }
            return wave;
        });
        const QPoint free(axis.xOfBar(0) + 4, axis.clipRectangle(0, 0).center().y());
        QContextMenuEvent right(QContextMenuEvent::Mouse, free, axis.mapToGlobal(free));
        QCoreApplication::sendEvent(&axis, &right);
        lumi::ui::setMenuObserverForTests({});
        const qsizetype instrument = texts.indexOf(QStringLiteral("New instrument clip"));
        REQUIRE(instrument >= 0);
        CHECK(texts.value(instrument + 1) == QStringLiteral("New wave clip..."));
        CHECK(title == QStringLiteral("New wave clip"));
        CHECK(reported == QStringList{QStringLiteral("New wave clip")});
        const Pattern* voc = last.findPattern(QStringLiteral("voc"));
        REQUIRE(voc != nullptr);
        CHECK(voc->art == PatternKind::Wave);
        CHECK(voc->bars == 2);  // 3 s bei 2 s je Takt
        CHECK(voc->wave.file == file);
        REQUIRE(axis.selection() != nullptr);
        CHECK(axis.selection()->pattern == QStringLiteral("voc"));
        CHECK(axis.waveImage(file).seconds == doctest::Approx(3.0));

        // die Marken
        Pattern m = *voc;
        CHECK(BarRuler::waveMarker(m).isEmpty());
        m.wave.followsTempo = true;
        CHECK(BarRuler::waveMarker(m) == QStringLiteral("~"));
        m.wave.autotune.sections = {{0.0, 1.0, 60, 0, 1.0, 0.0}};
        CHECK(BarRuler::waveMarker(m) == QStringLiteral("~♪"));

        SUBCASE("copied to your own samples: user:<name>")
        {
            QTemporaryDir samples;
            REQUIRE(samples.isValid());
            setOwnSampleFolderForTests(samples.path());
            setSampleCopyChoice(SampleCopy::Copy);
            axis.setLoop(last, true);
            REQUIRE(axis.newWaveClip(0, 12));
            setOwnSampleFolderForTests(QString());
            CHECK(last.findPattern(QStringLiteral("voc 1"))->wave.file == QStringLiteral("user:voc"));
        }
        SUBCASE("cancelled: nothing")
        {
            BarRuler::setFileChoiceForTests([](bool, const QString&, const QString&, const QString&) { return QString(); });
            CHECK_FALSE(axis.newWaveClip(0, 12));
            CHECK(reported.size() == 1);
        }
        BarRuler::setFileChoiceForTests({});

        const QString image = qEnvironmentVariable("LUMIVIZ_WAVE_ACHSE_BILD");
        if (!image.isEmpty())
        {
            Loop showWindow = last;
            Pattern* w = patternIn(showWindow, QStringLiteral("voc"));
            w->wave.followsTempo = true;
            w->wave.autotune.sections = {{0.5, 1.0, 62, 0, 1.0, 20.0}};
            showWindow.channels[0].clips[0].repeats = 3;
            showWindow.sanitize();
            axis.setLoop(showWindow, true);
            CHECK(axis.grab().save(image));
        }
    }

    TEST_CASE("Loop Wave 15e: the Loop panel opens the Wave editor")
    {
        PitchFolder pitch;  // Stufe 15i: der Editor misst im Hintergrund
        Application application;
        OwnSettings settings;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString file = write(folder.path(), QStringLiteral("voc.wav"));
        ServiceContainer services;
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new FakeWaveEngine); });
        LoopPanel panel(services);  // nicht gezeigt
        panel.fresh();
        REQUIRE(panel.barRuler()->insertWaveClip(0, 0, file));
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
        Loop renamed = panel.loop();
        REQUIRE(renameBase(renamed, QStringLiteral("voc"), QStringLiteral("Lead")));
        panel.setLoop(renamed);
        CHECK(editor->pattern() == QStringLiteral("Lead"));
    }

    TEST_CASE("Loop Wave 15e: Publish packs the file as a sample together with its origin")
    {
        Application application;
        OwnSettings settings;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString recordings = QDir(folder.path()).filePath(QStringLiteral("aufnahmen"));
        const QString voc = write(recordings, QStringLiteral("voc.wav"));
        const QString kick = write(recordings, QStringLiteral("kick_rec.wav"));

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
        const QString loopFile = QDir(folder.path()).filePath(QStringLiteral("loops/w.lvloop"));
        REQUIRE(QDir().mkpath(QFileInfo(loopFile).absolutePath()));
        REQUIRE(saveLoop(loop, loopFile));

        const lumi::package::FoundItem foundItem = lumi::package::collect(loopFile);
        REQUIRE_MESSAGE(foundItem.ok, foundItem.errorText.toStdString());
        CHECK(foundItem.find(lumi::package::Art::Sample, QStringLiteral("voc")) != nullptr);
        CHECK(foundItem.find(lumi::package::Art::Sample, QStringLiteral("kick_rec")) != nullptr);

        const QString package = QDir(folder.path()).filePath(lumi::package::packageName(foundItem));
        REQUIRE(lumi::package::pack(foundItem, package, QStringLiteral("1.2.3")).ok);
        const lumi::package::PackageContent content = lumi::package::openPackage(package);
        REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
        const QJsonObject packed = QJsonDocument::fromJson(lumi::package::packageData(package, content.mainPath)).object();
        const QJsonObject pattern = packed.value(QStringLiteral("patterns")).toArray()[0].toObject();
        CHECK(pattern.value(QStringLiteral("file")).toString() == QStringLiteral("user:voc"));
        const QJsonObject origin = pattern.value(QStringLiteral("origin")).toObject().value(QStringLiteral("loop")).toObject();
        const QJsonObject lane =
            origin.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("tracks")).toArray()[0].toObject();
        CHECK(lane.value(QStringLiteral("sound")).toString() == QStringLiteral("user:kick_rec"));
    }
}
