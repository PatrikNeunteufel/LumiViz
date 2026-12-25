/**
 * @file test_LoopKitWindow.cpp
 * @brief Loop, stage 21c: the window Kits (docs/audio/Loop_Konzept.md §4l,
 *        decisions K7 a, K8 a, Patrik S123)
 *
 * Without sound and without a shown window; own kits in a throwaway folder,
 * the bundled ones from the repo, own settings (`LumiVizTest` /
 * `LoopKitWindow`). `LUMIVIZ_KIT_WINDOW_IMAGE=<file.png>` stores two images:
 * a bundled kit and (with `_mine`) an own one.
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

#include "LoopWithoutEngine.hpp"  // bundledLoops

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

/// A loop with a drum pattern "Grund" (Kick, Snare) that names `kit`.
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

        // --- a bundled kit: open, with a lock, nothing to change
        window.openFile(QStringLiteral("808"));
        CHECK(window.soundRef() == QStringLiteral("808"));
        CHECK(window.kit().title == QStringLiteral("808"));
        CHECK(window.isWriteProtected());
        CHECK(window.hintLine() == QStringLiteral("Built-in, read-only — Duplicate makes your own copy"));
        const QStringList list = window.listRows();
        CHECK(list.first() == QStringLiteral("[Built-in kits]"));
        CHECK(list.contains(QStringLiteral("*808")));
        CHECK(list.contains(QStringLiteral("classic")));
        CHECK_FALSE(list.contains(QStringLiteral("[My kits]")));  // no own ones yet
        CHECK(list.size() == 1 + static_cast<int>(bundledKits().size()));
        CHECK_FALSE(window.list()->currentItem()->icon(0).isNull());  // the lock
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
        // the Sound selection names what the role plays: an instrument or a sample; no Record sample...
        CHECK(window.soundLines(0).first() == QStringLiteral("instrument:drum_kick_808"));
        CHECK(window.soundSelection(1)->currentData().toString() == QStringLiteral("lib:snare_808"));
        CHECK(window.soundLines(1).contains(QStringLiteral("[Samples]")));
        CHECK(window.soundLines(1).contains(QStringLiteral("Sample file...")));
        CHECK_FALSE(window.soundLines(1).contains(QStringLiteral("Record sample...")));

        // a kit that does not exist: the first of the list
        window.openFile(QStringLiteral("gibt_es_nicht"));
        CHECK(window.soundRef() == bundledKits().front().name);
        CHECK_FALSE(window.select(QStringLiteral("gibt_es_nicht")));
        REQUIRE(window.select(QStringLiteral("808")));

        // --- Duplicate: an own copy, written and opened at once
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
        CHECK(window.list()->currentItem()->icon(0).isNull());  // an own one: no lock
        CHECK(window.soundSelection(1)->isEnabled());
        // once more: the next number
        REQUIRE(window.select(QStringLiteral("808")));
        CHECK(window.duplicate() == QStringLiteral("user:808_copy_2"));
        CHECK(window.kit().title == QStringLiteral("808 copy 2"));

        // --- Rename: the title changes, the file keeps its name
        REQUIRE(window.select(QStringLiteral("user:808_copy")));
        CHECK_FALSE(window.renameTo(QStringLiteral("   ")));
        REQUIRE(window.renameTo(QStringLiteral("Mein 808")));
        CHECK(written == 1);
        CHECK(window.soundRef() == QStringLiteral("user:808_copy"));
        DrumKit loaded;
        REQUIRE(fetchKit(QStringLiteral("user:808_copy"), loaded));
        CHECK(loaded.title == QStringLiteral("Mein 808"));
        CHECK(window.list()->currentItem()->text(0) == QStringLiteral("Mein 808"));
        // a manual change stays open on Rename, unsaved
        REQUIRE(window.setLoudness(0, 0.5));
        REQUIRE(window.renameTo(QStringLiteral("Mein 808 neu")));
        CHECK(window.changed());
        REQUIRE(fetchKit(QStringLiteral("user:808_copy"), loaded));
        CHECK(loaded.title == QStringLiteral("Mein 808 neu"));
        DrumKit original;  // since stage 27d the volume comes from the measurement (make_kits.py), not as a number here
        REQUIRE(fetchKit(QStringLiteral("808"), original));
        CHECK(loaded.sounds[0].loudness == doctest::Approx(original.sounds[0].loudness));  // what is written is what was saved
        REQUIRE(window.undo());  // Undo takes back the change, not the title
        CHECK(window.kit().title == QStringLiteral("Mein 808 neu"));
        CHECK_FALSE(window.changed());

        // --- Delete: the file is gone, the first of the list is open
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

        // --- Sound, Volume, Pan: one step each for Undo
        REQUIRE(window.setSound(1, QStringLiteral("kit:clap")));
        CHECK(window.kit().sounds[1].sound == QStringLiteral("kit:clap"));
        CHECK(window.soundSelection(1)->currentData().toString() == QStringLiteral("kit:clap"));
        CHECK_FALSE(window.setSound(1, QStringLiteral("kit:clap")));  // the same once more: no step
        REQUIRE(window.setLoudness(1, 0.25));
        REQUIRE(window.setPan(1, -0.5));
        CHECK(window.kit().sounds[1].loudness == doctest::Approx(0.25));
        CHECK(window.kit().sounds[1].pan == doctest::Approx(-0.5));
        auto* table = window.table();
        CHECK(qobject_cast<QSlider*>(table->cellWidget(1, 2))->value() == 25);
        CHECK(qobject_cast<QSlider*>(table->cellWidget(1, 3))->value() == -50);
        REQUIRE(window.setLoudness(1, 7.0));  // within the limits
        CHECK(window.kit().sounds[1].loudness == doctest::Approx(1.0));
        CHECK(window.changed());
        CHECK(window.windowTitle().endsWith(QStringLiteral(" *")));
        CHECK(window.findChild<QPushButton*>(QStringLiteral("kitsSave"))->isEnabled());
        // an instrument: note by its kind, Length 250 ms; a sound after that takes it away again
        REQUIRE(window.setInstrument(2, QStringLiteral("drum_clap")));
        CHECK(window.kit().sounds[2].instrument == QStringLiteral("drum_clap"));
        CHECK(window.kit().sounds[2].height == 36);
        CHECK(window.kit().sounds[2].durationMs == kTrackDurationMs);
        CHECK(window.soundLines(2).first() == QStringLiteral("instrument:drum_clap"));
        // the selection has stayed one and the same row (adjusted in place)
        SoundSelection* selection2 = window.soundSelection(2);
        REQUIRE(window.setSound(2, QStringLiteral("kit:clap")));
        CHECK(window.soundSelection(2) == selection2);
        CHECK(window.kit().sounds[2].instrument.isEmpty());

        // --- Instrument... opens the window Instruments for the role; Use sets it
        REQUIRE(window.openPalette(0, false));
        InstrumentPalette* palette = window.instrumentWindow();
        REQUIRE(palette != nullptr);
        REQUIRE(palette->select(QStringLiteral("drum_kick_808")));
        REQUIRE(palette->useSelected());
        CHECK(window.kit().sounds[0].instrument == QStringLiteral("drum_kick_808"));
        // Ctrl+Z in the window Instruments: the undo of the kit
        palette->undo();
        CHECK(window.kit().sounds[0].instrument == start.sounds[0].instrument);
        palette->redo();
        CHECK(window.kit().sounds[0].instrument == QStringLiteral("drum_kick_808"));

        // --- Add role: the next number per kind, at its place
        const QStringList free = window.freeRoles();
        CHECK(free.contains(QStringLiteral("kick 2")));
        CHECK(free.contains(QStringLiteral("tom 2")));
        CHECK(free.contains(QStringLiteral("ride")));
        CHECK(free.contains(QStringLiteral("perc 1")));
        CHECK_FALSE(free.contains(QStringLiteral("tom 1")));
        // the button Add role ▾: its menu names exactly these roles when opened
        auto* newButton = window.findChild<QPushButton*>(QStringLiteral("kitsAddRole"));
        REQUIRE(newButton != nullptr);
        REQUIRE(newButton->menu() != nullptr);
        Q_EMIT newButton->menu()->aboutToShow();
        QStringList inMenu;
        for (const QAction* entry : newButton->menu()->actions()) inMenu << entry->text();
        CHECK(inMenu == free);
        CHECK(window.addRole(QStringLiteral("snare")) == -1);  // already there
        CHECK(window.addRole(QStringLiteral("cowbell")) == -1);  // not a role
        const int ride = window.addRole(QStringLiteral("ride"));
        CHECK(ride == 5);  // after open hat, before tom 1 (the order of the kinds)
        CHECK(window.row() == ride);
        CHECK(table->item(ride, 0)->text() == QStringLiteral("ride"));
        CHECK(window.kit().sounds[static_cast<std::size_t>(ride)].sound.isEmpty());
        CHECK(window.soundLines(ride).first() == QStringLiteral("(none)"));
        CHECK_FALSE(window.playRole(ride));  // plays nothing
        CHECK_FALSE(qobject_cast<QToolButton*>(table->cellWidget(ride, 4))->isEnabled());
        REQUIRE(window.setSound(ride, QStringLiteral("kit:hat_open")));
        CHECK(window.addRole(QStringLiteral("perc 1")) == 7);  // at the very end after tom 1
        CHECK(window.kit().sounds.size() == 8);
        // --- Remove role
        REQUIRE(window.removeRole(7));
        CHECK(window.kit().sounds.size() == 7);
        CHECK_FALSE(window.removeRole(9));

        // --- Undo to the start, Redo to the end
        const DrumKit end = window.kit();
        int steps = 0;
        while (window.undo()) ++steps;
        CHECK(window.kit() == start);
        CHECK_FALSE(window.changed());
        CHECK(table->rowCount() == 6);
        for (int n = 0; n < steps; ++n) REQUIRE(window.redo());
        CHECK(window.kit() == end);
        CHECK_FALSE(window.redo());
        // a new change takes Redo away
        REQUIRE(window.undo());
        REQUIRE(window.setPan(0, 0.1));
        CHECK_FALSE(window.canRedo());

        // --- Save: the file carries the current state, Undo remains possible afterwards
        const DrumKit saved = window.kit();
        CHECK(window.save() == QStringLiteral("user:classic_copy"));
        CHECK(written == 1);
        CHECK_FALSE(window.changed());
        DrumKit loaded;
        REQUIRE(fetchKit(QStringLiteral("user:classic_copy"), loaded));
        CHECK(loaded == saved);
        CHECK(window.canUndo());

        // --- ▶ and Play all: tracks with sound, volume and pan of the role
        REQUIRE(window.playRole(1));
        REQUIRE(auditioned.size() == 1);
        REQUIRE(auditioned[0].size() == 1);
        CHECK(auditioned[0][0].sound == QStringLiteral("kit:clap"));
        CHECK(auditioned[0][0].role == QStringLiteral("snare"));
        CHECK(auditioned[0][0].loudness == doctest::Approx(1.0));
        CHECK(auditioned[0][0].pan == doctest::Approx(-0.5));
        REQUIRE(window.playAll());
        REQUIRE(auditioned.size() == 2);
        // perc 1 came back with the undo before setPan, without a sound: it does not play along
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
        // only the bundled loops from asset/Asset.cmake are counted, not working files
        // under asset/loop (KF1 a, S167, like W1 a)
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

        // --- the recently opened loops: most recent first, at most ten, only existing ones
        CHECK(recentlyOpenedLoops().isEmpty());
        const QString withKit = QDir(tmp.path()).filePath(QStringLiteral("mit_808.lvloop"));
        const QString withoutKit = QDir(tmp.path()).filePath(QStringLiteral("ohne_kit.lvloop"));
        REQUIRE(saveLoop(loopWithKit(QStringLiteral("808")), withKit));
        REQUIRE(saveLoop(loopWithKit(QString()), withoutKit));
        rememberOpenedLoop(withKit);
        rememberOpenedLoop(withoutKit);
        rememberOpenedLoop(QDir(tmp.path()).filePath(QStringLiteral("weg.lvloop")));  // does not exist
        CHECK(recentlyOpenedLoops() == QStringList{QFileInfo(withoutKit).absoluteFilePath(), QFileInfo(withKit).absoluteFilePath()});
        rememberOpenedLoop(withKit);  // once more: to the front, not twice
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

        // --- Edit kits... in the drum editor: the window on the kit of the pattern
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
        // Used by: the open loop and the file among the recently opened ones
        CHECK(window->userLine().startsWith(QStringLiteral("Used by: the open loop, mit_808 · counted: built-in loops")));
        CHECK(window->findChild<QLabel*>(QStringLiteral("kitsUsedBy"))->text() == window->userLine());
        REQUIRE(window->select(QStringLiteral("classic")));
        CHECK(window->userLine().startsWith(QStringLiteral("Not used by any loop LumiViz knows")));

        // ▶ in the window goes out through the editor
        int auditioned = 0;
        QObject::connect(&editor, &DrumEditor::kitAuditionRequested, &editor, [&](const std::vector<Track>&) { ++auditioned; });
        REQUIRE(window->playRole(0));
        CHECK(auditioned == 1);

        // an own kit, saved in the window: the Kit button then says "(changed)"
        REQUIRE(window->select(QStringLiteral("808")));
        REQUIRE(window->duplicate() == QStringLiteral("user:808_copy"));
        CHECK(editor.kitLines().contains(QStringLiteral("user:808_copy")));  // right away in the menu
        REQUIRE(editor.applyKit(QStringLiteral("user:808_copy")));
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy"));
        REQUIRE(window->setLoudness(1, 0.1));  // snare
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy"));  // only after Save
        REQUIRE_FALSE(window->save().isEmpty());
        CHECK(editor.kitText() == QStringLiteral("Kit: 808 copy (changed)"));
        auto* button = editor.findChild<QPushButton*>(QStringLiteral("drumKit"));
        REQUIRE(button != nullptr);
        CHECK(button->text() == editor.kitText());
        // Edit kits... once more, on the same kit: nothing is lost
        REQUIRE(window->setPan(1, 0.4));
        editor.openKits(false);
        CHECK(window->changed());
        CHECK(window->kit().sounds[1].pan == doctest::Approx(0.4));
        REQUIRE(window->undo());
        CHECK_FALSE(window->changed());

        // --- the Sound selection: a long name ends with "…" in the narrow field and is given in full in the tooltip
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

        // --- Play all in the panel: without an audio engine nothing is played, nothing breaks
        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        LoopPanel panel(services);
        CHECK_FALSE(panel.playStrikes({}));
        panel.fresh();
        CHECK_FALSE(panel.playStrikes({Track{}}));  // plays nothing
        CHECK_FALSE(panel.playStrikes(std::vector<Track>(3, loopWithKit(QString()).pattern[0].lanes[0])));

        // `LUMIVIZ_KIT_WINDOW_IMAGE=<datei.png>` stores two images: a bundled kit, an own one (`_mine`)
        if (const QString image = qEnvironmentVariable("LUMIVIZ_KIT_WINDOW_IMAGE"); !image.isEmpty())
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
