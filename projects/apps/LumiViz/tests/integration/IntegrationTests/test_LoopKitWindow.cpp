/**
 * @file test_LoopKitFenster.cpp
 * @brief Loop, Stufe 21c: das Fenster Kits (docs/audio/Loop_Konzept.md §4l,
 *        Entscheide K7 a, K8 a, Patrik S123)
 *
 * Ohne Ton und ohne gezeigtes Fenster; eigene Kits in einem Wegwerf-Ordner,
 * die mitgelieferten aus dem Repo, eigene Einstellungen (`LumiVizTest` /
 * `LoopKitFenster`). `LUMIVIZ_KIT_FENSTER_BILD=<datei.png>` legt zwei Bilder
 * ab: ein mitgeliefertes Kit und (mit `_mine`) ein eigenes.
 */

#include <doctest.h>

#include "loop/DrumEditor.hpp"
#include "loop/DrumKit.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/KitWindow.hpp"
#include "loop/SoundSelection.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include "LoopWithoutEngine.hpp"  // mitgelieferteLoops

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>

#include <vector>

using namespace lumi::loop;

namespace
{

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopKitWindow"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Ein Loop mit einem Drum-Muster „Grund" (Kick, Snare), das `kit` nennt.
Loop loopWithKit(const QString& kit)
{
    Loop loop;
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 4;
    reason.kit = kit;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.8, 0.0, false}};
    reason.rows = {std::vector<double>(64, 0.0), std::vector<double>(64, 0.0)};
    reason.rows[0][0] = 1.0;
    reason.rows[1][4] = 1.0;
    loop.pattern = {reason};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 1}}}};
    return loop;
}

}  // namespace

TEST_SUITE("LoopKitWindow")
{
    TEST_CASE("Kits 21c: list; bundled are read-only; Duplicate; Rename; Delete")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString folder = QDir(tmp.path()).filePath(QStringLiteral("kits"));
        setOwnKitFolderForTests(folder);

        KitWindow window;
        int written = 0;
        int listChanged = 0;
        QObject::connect(&window, &KitWindow::saved, &window, [&] { ++written; });
        QObject::connect(&window, &KitWindow::kitsChanged, &window, [&] { ++listChanged; });

        // --- ein mitgeliefertes Kit: offen, mit Schloss, nichts zu aendern
        window.openFile(QStringLiteral("808"));
        CHECK(window.soundRef() == QStringLiteral("808"));
        CHECK(window.kit().title == QStringLiteral("808"));
        CHECK(window.isWriteProtected());
        CHECK(window.hintLine() == QStringLiteral("Built-in, read-only — Duplicate makes your own copy"));
        const QStringList list = window.listRows();
        CHECK(list.first() == QStringLiteral("[Built-in kits]"));
        CHECK(list.contains(QStringLiteral("*808")));
        CHECK(list.contains(QStringLiteral("classic")));
        CHECK_FALSE(list.contains(QStringLiteral("[My kits]")));  // noch keine eigenen
        CHECK(list.size() == 1 + static_cast<int>(bundledKits().size()));
        CHECK_FALSE(window.list()->currentItem()->icon(0).isNull());  // das Schloss
        REQUIRE(window.table()->rowCount() == 8);
        CHECK(window.table()->item(0, 0)->text() == QStringLiteral("kick"));
        CHECK(window.table()->item(7, 0)->text() == QStringLiteral("crash"));
        CHECK_FALSE(window.soundSelection(1)->isEnabled());
        CHECK_FALSE(window.setLoudness(1, 0.3));
        CHECK_FALSE(window.setSound(1, QStringLiteral("kit:snare")));
        CHECK(window.addRole(QStringLiteral("fx")) == -1);
        CHECK_FALSE(window.removeRole(0));
        CHECK_FALSE(window.openPalette(0, false));
        CHECK(window.save().isEmpty());
        CHECK_FALSE(window.renameTo(QStringLiteral("Mein 808")));
        CHECK_FALSE(window.deleteKit());
        CHECK_FALSE(window.changed());
        CHECK_FALSE(window.findChild<QPushButton*>(QStringLiteral("kitsSave"))->isEnabled());
        CHECK_FALSE(window.findChild<QPushButton*>(QStringLiteral("kitsRename"))->isEnabled());
        CHECK(window.findChild<QPushButton*>(QStringLiteral("kitsDuplicate"))->isEnabled());
        // die Auswahl Sound nennt, was die Rolle spielt: ein Instrument bzw. ein Sample; kein Record sample...
        CHECK(window.soundLines(0).first() == QStringLiteral("instrument:drum_kick_808"));
        CHECK(window.soundSelection(1)->currentData().toString() == QStringLiteral("lib:snare_808"));
        CHECK(window.soundLines(1).contains(QStringLiteral("[Samples]")));
        CHECK(window.soundLines(1).contains(QStringLiteral("Sample file...")));
        CHECK_FALSE(window.soundLines(1).contains(QStringLiteral("Record sample...")));

        // ein Kit, das es nicht gibt: das erste der Liste
        window.openFile(QStringLiteral("gibt_es_nicht"));
        CHECK(window.soundRef() == bundledKits().front().name);
        CHECK_FALSE(window.select(QStringLiteral("gibt_es_nicht")));
        REQUIRE(window.select(QStringLiteral("808")));

        // --- Duplicate: eine eigene Kopie, sofort geschrieben und offen
        CHECK(window.duplicate() == QStringLiteral("user:808_copy"));
        CHECK(listChanged == 1);
        CHECK(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("808_copy.lvkit"))));
        CHECK(window.soundRef() == QStringLiteral("user:808_copy"));
        CHECK(window.kit().title == QStringLiteral("808 copy"));
        CHECK_FALSE(window.isWriteProtected());
        CHECK(window.hintLine().isEmpty());
        CHECK(window.kit().sounds.size() == 8);
        CHECK(window.listRows().contains(QStringLiteral("[My kits]")));
        CHECK(window.listRows().last() == QStringLiteral("*user:808_copy"));
        CHECK(window.list()->currentItem()->icon(0).isNull());  // ein eigenes: kein Schloss
        CHECK(window.soundSelection(1)->isEnabled());
        // noch einmal: die naechste Nummer
        REQUIRE(window.select(QStringLiteral("808")));
        CHECK(window.duplicate() == QStringLiteral("user:808_copy_2"));
        CHECK(window.kit().title == QStringLiteral("808 copy 2"));

        // --- Rename: der Titel aendert sich, die Datei behaelt ihren Namen
        REQUIRE(window.select(QStringLiteral("user:808_copy")));
        CHECK_FALSE(window.renameTo(QStringLiteral("   ")));
        REQUIRE(window.renameTo(QStringLiteral("Mein 808")));
        CHECK(written == 1);
        CHECK(window.soundRef() == QStringLiteral("user:808_copy"));
        DrumKit loaded;
        REQUIRE(holeKit(QStringLiteral("user:808_copy"), loaded));
        CHECK(loaded.title == QStringLiteral("Mein 808"));
        CHECK(window.list()->currentItem()->text(0) == QStringLiteral("Mein 808"));
        // eine Aenderung von Hand bleibt beim Rename offen, ungespeichert
        REQUIRE(window.setLoudness(0, 0.5));
        REQUIRE(window.renameTo(QStringLiteral("Mein 808 neu")));
        CHECK(window.changed());
        REQUIRE(holeKit(QStringLiteral("user:808_copy"), loaded));
        CHECK(loaded.title == QStringLiteral("Mein 808 neu"));
        DrumKit original;  // das Volume steht seit Stufe 27d aus der Messung (make_kits.py), nicht als Zahl hier
        REQUIRE(holeKit(QStringLiteral("808"), original));
        CHECK(loaded.sounds[0].loudness == doctest::Approx(original.sounds[0].loudness));  // geschrieben ist, was gespeichert war
        REQUIRE(window.undo());  // Undo nimmt die Aenderung, nicht den Titel
        CHECK(window.kit().title == QStringLiteral("Mein 808 neu"));
        CHECK_FALSE(window.changed());

        // --- Delete: die Datei ist weg, das erste der Liste ist offen
        REQUIRE(window.select(QStringLiteral("user:808_copy_2")));
        REQUIRE(window.deleteKit());
        CHECK_FALSE(QFileInfo::exists(QDir(folder).filePath(QStringLiteral("808_copy_2.lvkit"))));
        CHECK(window.soundRef() == bundledKits().front().name);
        CHECK_FALSE(window.listRows().contains(QStringLiteral("user:808_copy_2")));
        CHECK(window.listRows().contains(QStringLiteral("user:808_copy")));
        setOwnKitFolderForTests(QString());
    }

    TEST_CASE("Kits 21c: edit roles — Sound; Volume; Pan; Add role; Remove role; Undo; Save; audition")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));

        KitWindow window;
        window.setKitSounds({QStringLiteral("kit:kick"), QStringLiteral("kit:snare"), QStringLiteral("kit:clap")});
        std::vector<std::vector<Track>> auditioned;
        QObject::connect(&window, &KitWindow::auditionRequested, &window,
                         [&](const std::vector<Track>& lanes) { auditioned.push_back(lanes); });
        int written = 0;
        QObject::connect(&window, &KitWindow::saved, &window, [&] { ++written; });
        window.openFile(QStringLiteral("classic"));
        REQUIRE(window.duplicate() == QStringLiteral("user:classic_copy"));
        const DrumKit start = window.kit();
        REQUIRE(start.sounds.size() == 6);  // kick, snare, clap, hat, open hat, tom 1
        CHECK_FALSE(window.canUndo());

        // --- Sound, Volume, Pan: je ein Schritt fuer Undo
        REQUIRE(window.setSound(1, QStringLiteral("kit:clap")));
        CHECK(window.kit().sounds[1].sound == QStringLiteral("kit:clap"));
        CHECK(window.soundSelection(1)->currentData().toString() == QStringLiteral("kit:clap"));
        CHECK_FALSE(window.setSound(1, QStringLiteral("kit:clap")));  // dasselbe noch einmal: kein Schritt
        REQUIRE(window.setLoudness(1, 0.25));
        REQUIRE(window.setPan(1, -0.5));
        CHECK(window.kit().sounds[1].loudness == doctest::Approx(0.25));
        CHECK(window.kit().sounds[1].pan == doctest::Approx(-0.5));
        auto* table = window.table();
        CHECK(qobject_cast<QSlider*>(table->cellWidget(1, 2))->value() == 25);
        CHECK(qobject_cast<QSlider*>(table->cellWidget(1, 3))->value() == -50);
        REQUIRE(window.setLoudness(1, 7.0));  // in den Grenzen
        CHECK(window.kit().sounds[1].loudness == doctest::Approx(1.0));
        CHECK(window.changed());
        CHECK(window.windowTitle().endsWith(QStringLiteral(" *")));
        CHECK(window.findChild<QPushButton*>(QStringLiteral("kitsSave"))->isEnabled());
        // ein Instrument: Note nach seiner Art, Length 250 ms; ein Klang danach nimmt es wieder weg
        REQUIRE(window.setInstrument(2, QStringLiteral("drum_clap")));
        CHECK(window.kit().sounds[2].instrument == QStringLiteral("drum_clap"));
        CHECK(window.kit().sounds[2].height == 36);
        CHECK(window.kit().sounds[2].durationMs == kTrackDurationMs);
        CHECK(window.soundLines(2).first() == QStringLiteral("instrument:drum_clap"));
        // die Auswahl ist ein und dieselbe Zeile geblieben (an Ort und Stelle nachgestellt)
        SoundSelection* selection2 = window.soundSelection(2);
        REQUIRE(window.setSound(2, QStringLiteral("kit:clap")));
        CHECK(window.soundSelection(2) == selection2);
        CHECK(window.kit().sounds[2].instrument.isEmpty());

        // --- Instrument... oeffnet das Fenster Instruments fuer die Rolle; Use setzt es
        REQUIRE(window.openPalette(0, false));
        InstrumentPalette* palette = window.instrumentWindow();
        REQUIRE(palette != nullptr);
        REQUIRE(palette->select(QStringLiteral("drum_kick_808")));
        REQUIRE(palette->useSelected());
        CHECK(window.kit().sounds[0].instrument == QStringLiteral("drum_kick_808"));
        // Ctrl+Z im Fenster Instruments: das Undo des Kits
        palette->undo();
        CHECK(window.kit().sounds[0].instrument == start.sounds[0].instrument);
        palette->redo();
        CHECK(window.kit().sounds[0].instrument == QStringLiteral("drum_kick_808"));

        // --- Add role: je Art die naechste Nummer, an ihren Platz
        const QStringList free = window.freeRoles();
        CHECK(free.contains(QStringLiteral("kick 2")));
        CHECK(free.contains(QStringLiteral("tom 2")));
        CHECK(free.contains(QStringLiteral("ride")));
        CHECK(free.contains(QStringLiteral("perc 1")));
        CHECK_FALSE(free.contains(QStringLiteral("tom 1")));
        // der Knopf Add role ▾: sein Menue nennt beim Aufklappen genau diese Rollen
        auto* newButton = window.findChild<QPushButton*>(QStringLiteral("kitsAddRole"));
        REQUIRE(newButton != nullptr);
        REQUIRE(newButton->menu() != nullptr);
        Q_EMIT newButton->menu()->aboutToShow();
        QStringList inMenu;
        for (const QAction* entry : newButton->menu()->actions()) inMenu << entry->text();
        CHECK(inMenu == free);
        CHECK(window.addRole(QStringLiteral("snare")) == -1);  // schon da
        CHECK(window.addRole(QStringLiteral("cowbell")) == -1);  // keine Rolle
        const int ride = window.addRole(QStringLiteral("ride"));
        CHECK(ride == 5);  // nach open hat, vor tom 1 (die Reihenfolge der Arten)
        CHECK(window.row() == ride);
        CHECK(table->item(ride, 0)->text() == QStringLiteral("ride"));
        CHECK(window.kit().sounds[static_cast<std::size_t>(ride)].sound.isEmpty());
        CHECK(window.soundLines(ride).first() == QStringLiteral("(none)"));
        CHECK_FALSE(window.playRole(ride));  // spielt nichts
        CHECK_FALSE(qobject_cast<QToolButton*>(table->cellWidget(ride, 4))->isEnabled());
        REQUIRE(window.setSound(ride, QStringLiteral("kit:hat_open")));
        CHECK(window.addRole(QStringLiteral("perc 1")) == 7);  // ganz hinten nach tom 1
        CHECK(window.kit().sounds.size() == 8);
        // --- Remove role
        REQUIRE(window.removeRole(7));
        CHECK(window.kit().sounds.size() == 7);
        CHECK_FALSE(window.removeRole(9));

        // --- Undo bis zum Anfang, Redo bis zum Ende
        const DrumKit end = window.kit();
        int steps = 0;
        while (window.undo()) ++steps;
        CHECK(window.kit() == start);
        CHECK_FALSE(window.changed());
        CHECK(table->rowCount() == 6);
        for (int n = 0; n < steps; ++n) REQUIRE(window.redo());
        CHECK(window.kit() == end);
        CHECK_FALSE(window.redo());
        // eine neue Aenderung nimmt Redo weg
        REQUIRE(window.undo());
        REQUIRE(window.setPan(0, 0.1));
        CHECK_FALSE(window.canRedo());

        // --- Save: die Datei traegt den Stand, Undo bleibt danach moeglich
        const DrumKit saved = window.kit();
        CHECK(window.save() == QStringLiteral("user:classic_copy"));
        CHECK(written == 1);
        CHECK_FALSE(window.changed());
        DrumKit loaded;
        REQUIRE(holeKit(QStringLiteral("user:classic_copy"), loaded));
        CHECK(loaded == saved);
        CHECK(window.canUndo());

        // --- ▶ und Play all: Spuren mit Klang, Volume und Pan der Rolle
        REQUIRE(window.playRole(1));
        REQUIRE(auditioned.size() == 1);
        REQUIRE(auditioned[0].size() == 1);
        CHECK(auditioned[0][0].sound == QStringLiteral("kit:clap"));
        CHECK(auditioned[0][0].role == QStringLiteral("snare"));
        CHECK(auditioned[0][0].loudness == doctest::Approx(1.0));
        CHECK(auditioned[0][0].pan == doctest::Approx(-0.5));
        REQUIRE(window.playAll());
        REQUIRE(auditioned.size() == 2);
        // perc 1 kam mit dem Undo vor setzePan zurueck, ohne Klang: sie spielt nicht mit
        REQUIRE(window.kit().sounds.size() == 8);
        CHECK(window.kit().sounds[7].role == QStringLiteral("perc 1"));
        CHECK(auditioned[1].size() == 7);
        CHECK(auditioned[1][0].instrument == QStringLiteral("drum_kick_808"));
        CHECK_FALSE(window.playRole(-1));
        setOwnKitFolderForTests(QString());
    }

    TEST_CASE("Kits 21c: Used by; Edit kits... in the drum editor; the selection Sound shortens; Play all in the panel")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        // gezaehlt werden nur die mitgelieferten Loops aus asset/Asset.cmake — Arbeitsdateien
        // unter asset/loop nicht (KF1 a, S167, wie W1 a)
        const QStringList delivered = looptest::bundledLoops();
        REQUIRE(delivered.size() >= 40);
        setBundledLoopsForTests(delivered);
        struct Restore
        {
            ~Restore() { setBundledLoopsForTests(std::nullopt); }
        } back;
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnKitFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("kits")));

        // --- die zuletzt geoeffneten Loops: juengster zuerst, hoechstens zehn, nur vorhandene
        CHECK(recentlyOpenedLoops().isEmpty());
        const QString withKit = QDir(tmp.path()).filePath(QStringLiteral("mit_808.lvloop"));
        const QString withoutKit = QDir(tmp.path()).filePath(QStringLiteral("ohne_kit.lvloop"));
        REQUIRE(saveLoop(loopWithKit(QStringLiteral("808")), withKit));
        REQUIRE(saveLoop(loopWithKit(QString()), withoutKit));
        rememberOpenedLoop(withKit);
        rememberOpenedLoop(withoutKit);
        rememberOpenedLoop(QDir(tmp.path()).filePath(QStringLiteral("weg.lvloop")));  // gibt es nicht
        CHECK(recentlyOpenedLoops() == QStringList{QFileInfo(withoutKit).absoluteFilePath(), QFileInfo(withKit).absoluteFilePath()});
        rememberOpenedLoop(withKit);  // noch einmal: nach vorn, nicht doppelt
        CHECK(recentlyOpenedLoops().first() == QFileInfo(withKit).absoluteFilePath());
        CHECK(recentlyOpenedLoops().size() == 2);
        for (int n = 0; n < 15; ++n) rememberOpenedLoop(QDir(tmp.path()).filePath(QStringLiteral("x%1.lvloop").arg(n)));
        CHECK(QSettings().value(QStringLiteral("loop/recentFiles")).toStringList().size() == kRecentLoopsMax);
        rememberOpenedLoop(withKit);
        CHECK(namesKit(loopWithKit(QStringLiteral("808")), QStringLiteral("808")));
        CHECK_FALSE(namesKit(loopWithKit(QStringLiteral("808")), QStringLiteral("classic")));
        CHECK(loopsWithKit(QStringLiteral("808"), {withKit, withoutKit, withKit}) == QStringList{QStringLiteral("mit_808")});
        CHECK_FALSE(bundledLoopFiles().isEmpty());
        CHECK(bundledLoopFiles().filter(QStringLiteral("/genres/")).size() >= 9);

        // --- Edit kits... im Drum-Editor: das Fenster auf dem Kit des Musters
        DrumEditor editor;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& fresh, const QString&) { editor.setLoop(fresh); });
        REQUIRE(editor.showPattern(loopWithKit(QString()), QStringLiteral("Grund")));
        REQUIRE(editor.applyKit(QStringLiteral("808")));
        CHECK(editor.kitWindow() == nullptr);
        editor.openKits(false);
        KitWindow* window = editor.kitWindow();
        REQUIRE(window != nullptr);
        CHECK(window->isHidden());
        CHECK(window->soundRef() == QStringLiteral("808"));
        // Used by: der offene Loop und die Datei unter den zuletzt geoeffneten
        CHECK(window->userLine().startsWith(QStringLiteral("Used by: the open loop, mit_808 · counted: built-in loops")));
        CHECK(window->findChild<QLabel*>(QStringLiteral("kitsUsedBy"))->text() == window->userLine());
        REQUIRE(window->select(QStringLiteral("classic")));
        CHECK(window->userLine().startsWith(QStringLiteral("Not used by any loop LumiViz knows")));

        // ▶ im Fenster geht ueber den Editor hinaus
        int auditioned = 0;
        QObject::connect(&editor, &DrumEditor::kitAuditionRequested, &editor, [&](const std::vector<Track>&) { ++auditioned; });
        REQUIRE(window->playRole(0));
        CHECK(auditioned == 1);

        // ein eigenes Kit, im Fenster gespeichert: der Knopf Kit sagt danach „(changed)"
        REQUIRE(window->select(QStringLiteral("808")));
        REQUIRE(window->duplicate() == QStringLiteral("user:808_copy"));
        CHECK(editor.kitLines().contains(QStringLiteral("user:808_copy")));  // gleich im Menue
        REQUIRE(editor.applyKit(QStringLiteral("user:808_copy")));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy"));
        REQUIRE(window->setLoudness(1, 0.1));  // snare
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy"));  // erst nach Save
        REQUIRE_FALSE(window->save().isEmpty());
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy (changed)"));
        auto* button = editor.findChild<QPushButton*>(QStringLiteral("drumKit"));
        REQUIRE(button != nullptr);
        CHECK(button->text() == editor.kitText());
        // Edit kits... noch einmal, auf demselben Kit: nichts geht verloren
        REQUIRE(window->setPan(1, 0.4));
        editor.openKits(false);
        CHECK(window->changed());
        CHECK(window->kit().sounds[1].pan == doctest::Approx(0.4));
        REQUIRE(window->undo());
        CHECK_FALSE(window->changed());

        // --- die Auswahl Sound: ein langer Name endet im schmalen Feld mit „…" und steht ganz im Tooltip
        SoundSelection selection;
        Track longLength;
        longLength.sound = QStringLiteral("C:/Proben/ein_sehr_langer_name_fuer_eine_aufnahme_mit_vielen_woertern.wav");
        selection.fill(longLength, {}, {}, {}, true);
        selection.resize(110, selection.sizeHint().height());
        CHECK(selection.currentText() == QStringLiteral("ein_sehr_langer_name_fuer_eine_aufnahme_mit_vielen_woertern.wav"));
        CHECK(selection.visibleText().endsWith(QString::fromUtf8("\xE2\x80\xA6")));
        CHECK(selection.visibleText().size() < selection.currentText().size());
        CHECK(selection.toolTip().startsWith(selection.currentText()));
        CHECK(selection.rows().contains(QStringLiteral("[File]")));
        CHECK(selection.rows().last() == QStringLiteral("Record sample..."));
        selection.resize(900, selection.height());
        CHECK(selection.visibleText() == selection.currentText());

        // --- Play all im Panel: ohne Audio-Engine wird nichts gespielt, nichts bricht
        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        LoopPanel panel(services);
        CHECK_FALSE(panel.playStrikes({}));
        panel.fresh();
        CHECK_FALSE(panel.playStrikes({Track{}}));  // spielt nichts
        CHECK_FALSE(panel.playStrikes(std::vector<Track>(3, loopWithKit(QString()).pattern[0].lanes[0])));

        // `LUMIVIZ_KIT_FENSTER_BILD=<datei.png>` legt zwei Bilder ab: ein mitgeliefertes Kit, ein eigenes (`_mine`)
        if (const QString image = qEnvironmentVariable("LUMIVIZ_KIT_FENSTER_BILD"); !image.isEmpty())
        {
            REQUIRE(window->select(QStringLiteral("808")));
            window->resize(880, 520);
            CHECK(window->grab().save(image));
            REQUIRE(window->select(QStringLiteral("user:808_copy")));
            REQUIRE(window->addRole(QStringLiteral("perc 1")) >= 0);
            REQUIRE(window->setSound(window->row(), QStringLiteral("lib:tambourine")));
            const QFileInfo target(image);
            CHECK(window->grab().save(target.dir().filePath(target.completeBaseName() + QStringLiteral("_mine.") + target.suffix())));
        }
        setOwnKitFolderForTests(QString());
    }
}
