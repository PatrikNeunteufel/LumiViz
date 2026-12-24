/**
 * @file test_PublishDialogs.cpp
 * @brief Publish, stage P-A: the dialogs Publish and Import package
 *        (docs/core-services/Publish_Konzept.md §4b–§4d; decisions P6 a, P7 a, P8 a)
 *        — without a shown window, inventory from `PackageInventory.hpp`, the
 *        settings in an ini file.
 *
 * Images to look at: `LUMIVIZ_PUBLISH_DIALOG_IMAGE` and
 * `LUMIVIZ_IMPORT_PACKAGE_IMAGE=<datei.png>`; since stage 30i
 * `LUMIVIZ_PUBLISH_FROZEN_IMAGE=<datei.png>` (Publish with frozen clips while
 * Publish is waiting; in addition `_import` for the import dialog).
 */

#include "PackageInventory.hpp"

#include "UI/dialogs/PackageDialogs.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/ShapeWindow.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"  // KitWindow holds it in a QPointer
#include "loop/KitWindow.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QToolButton>
#include <QTreeWidget>

namespace
{

namespace ds = lumi::core::databackup;
using lumi::ui::ImportPackageDialog;
using lumi::ui::PublishDialog;

struct DialogApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

void image(QWidget& window, const char* variable, const QString& extra = {})
{
    window.resize(window.sizeHint().expandedTo(window.size()));
    const QImage recording = window.grab().toImage();
    CHECK_FALSE(recording.isNull());
    QString target = qEnvironmentVariable(variable);
    if (target.isEmpty()) return;
    if (!extra.isEmpty())
    {
        const QFileInfo info(target);
        target = info.dir().filePath(info.completeBaseName() + extra + QLatin1Char('.') + info.suffix());
    }
    CHECK(recording.save(target));
}

/// A sound for the dialogs without an engine: the rate, nothing is decoded (samples stay silent).
lumi::ui::FreezeAudio silentTone()
{
    return {kFreezeRate, [](const QString&, int, double) { return std::vector<float>{}; }};
}

/// As long as it lives it answers the messages through `executeDialog` with Yes and remembers the names.
struct Messages
{
    QStringList names;
    Messages()
    {
        lumi::ui::setDialogObserverForTests([this](QDialog& d) {
            names << d.objectName();
            return static_cast<int>(QMessageBox::Yes);
        });
    }
    ~Messages() { lumi::ui::setDialogObserverForTests({}); }
};

QStringList children(const QTreeWidgetItem* item, int column = 0)
{
    QStringList texts;
    for (int i = 0; i < item->childCount(); ++i) texts << item->child(i)->text(column);
    return texts;
}

}  // namespace

TEST_SUITE("Publish")
{
    TEST_CASE("Publish dialog: the tree of the content with origin; Bundled gray and collapsed; Not found; Publish writes (P7 a)")
    {
        const DialogApp app;
        const Inventory b;
        QSettings settings(QDir(b.tmp.path()).filePath(QStringLiteral("einstellungen.ini")), QSettings::IniFormat);
        pb::FoundItem foundItem = pb::collect(b.loopFile);
        REQUIRE(foundItem.ok);
        PublishDialog dialog(foundItem, nullptr, &settings);
        CHECK(dialog.windowTitle() == QStringLiteral("Publish loop"));

        QTreeWidget* tree = dialog.contentTree();
        REQUIRE(tree->topLevelItemCount() == 3);  // the main thing, Bundled, Not found
        const QTreeWidgetItem* mainItem = tree->topLevelItem(0);
        CHECK(mainItem->text(0) == QStringLiteral("titan"));
        CHECK(mainItem->text(1) == QStringLiteral("Loop · main file"));
        CHECK(children(mainItem) == QStringList{QStringLiteral("Instruments (2)"), QStringLiteral("Kits (1)"),
                                           QStringLiteral("Shapes (1)"), QStringLiteral("Samples (3)")});
        const QTreeWidgetItem* instruments = mainItem->child(0);
        CHECK(children(instruments) == QStringList{QStringLiteral("bass"), QStringLiteral("pump_bass")});
        CHECK(instruments->child(0)->text(1) == QStringLiteral("yours · user:bass"));
        CHECK(instruments->child(1)->text(1) == QStringLiteral("next to the loop → user:pump_bass"));
        const QTreeWidgetItem* samples = mainItem->child(3);
        CHECK(samples->child(2)->text(1).startsWith(QDir::toNativeSeparators(b.snareFile)));
        CHECK(samples->child(2)->text(1).endsWith(QStringLiteral("→ user:snare_hit")));

        const QTreeWidgetItem* with = tree->topLevelItem(1);
        CHECK(with->text(0) == QStringLiteral("Bundled, not included (4)"));
        CHECK_FALSE(with->isExpanded());
        const QTreeWidgetItem* missing = tree->topLevelItem(2);
        CHECK(missing->text(0) == QStringLiteral("Not found (1)"));
        CHECK(children(missing) == QStringList{QStringLiteral("user:gibt_es_nicht")});
        CHECK(missing->isExpanded());

        CHECK(dialog.sum().startsWith(QStringLiteral("8 files, ")));
        QCheckBox* media = dialog.findChild<QCheckBox*>(QStringLiteral("publishMedia"));
        REQUIRE(media != nullptr);
        CHECK_FALSE(media->isEnabled());  // stage P-B

        const QString folder = QDir(b.tmp.path()).filePath(QStringLiteral("ausgabe"));
        REQUIRE(QDir().mkpath(folder));
        dialog.setTargetFolder(folder);
        dialog.setPackageName(QStringLiteral("mein_titan"));  // without an extension: it is added
        CHECK(QFileInfo(dialog.packageFile()).fileName() == QStringLiteral("mein_titan.lvdata"));
        image(dialog, "LUMIVIZ_PUBLISH_DIALOG_IMAGE");
        const pb::PackResult e = dialog.execute();
        REQUIRE_MESSAGE(e.ok, e.errorText.toStdString());
        CHECK(pb::isPackage(dialog.packageFile()));
        CHECK(QDir::fromNativeSeparators(settings.value(QStringLiteral("data/lastPublishDir")).toString()) == folder);
    }

    TEST_CASE("Import package dialog: header; Contents; Same names with comparison and choice; Notes; Save to (P8 a; P6 a)")
    {
        const DialogApp app;
        const Inventory b;
        const QString package = packTitan(b);
        const Receiver e(b.tmp.path());
        lp::Instrument theirs;
        theirs.title = QStringLiteral("Empfaenger Bass");
        REQUIRE(lp::saveInstrument(theirs, QDir(e.instruments).filePath(QStringLiteral("bass.lvinst"))));
        place(QDir(e.samples).filePath(QStringLiteral("kick.wav")), "eigener kick");
        place(QDir(e.samples).filePath(QStringLiteral("snare_hit.flac")), "andere snare");
        QSettings settings(QDir(b.tmp.path()).filePath(QStringLiteral("einstellungen.ini")), QSettings::IniFormat);

        ImportPackageDialog dialog(package, nullptr, &settings);
        REQUIRE(dialog.content().ok);
        CHECK(dialog.windowTitle() == QStringLiteral("Import package"));
        const QLabel* title = dialog.findChild<QLabel*>(QStringLiteral("importPackageTitle"));
        REQUIRE(title != nullptr);
        CHECK(title->text() == QStringLiteral("Import package — titan"));
        const QLabel* info = dialog.findChild<QLabel*>(QStringLiteral("importPackageInfo"));
        CHECK(info->text().startsWith(QStringLiteral("Loop · published ")));
        CHECK(info->text().contains(QStringLiteral("with LumiViz 1.2.3 · 8 files")));

        // Contents: the loop, then per file where it goes
        QTreeWidget* content = dialog.contentList();
        REQUIRE(content->topLevelItemCount() == 8);
        CHECK(content->topLevelItem(0)->text(1) == QStringLiteral("Loop → Save to (below)"));
        QStringList destination;
        for (int i = 1; i < content->topLevelItemCount(); ++i)
            destination << content->topLevelItem(i)->text(0) + QLatin1Char(' ') + content->topLevelItem(i)->text(1);
        CHECK(destination.contains(QStringLiteral("bass → Instruments, same name (see below)")));
        CHECK(destination.contains(QStringLiteral("kick → Samples, already here")));
        CHECK(destination.contains(QStringLiteral("pump_bass → Instruments, new")));

        // Same names: two rows, default Keep both with the new name, ▶ per side
        QTreeWidget* same = dialog.sameNames();
        REQUIRE(same != nullptr);
        CHECK(same->topLevelItemCount() == 2);
        const QString bassPath = QStringLiteral("data/instruments/bass.lvinst");
        const QString snarePath = QStringLiteral("data/samples/snare_hit.wav");
        auto* bassChoice = dialog.findChild<QComboBox*>(QStringLiteral("use_") + bassPath);
        REQUIRE(bassChoice != nullptr);
        CHECK(bassChoice->currentText() == QStringLiteral("Keep both → bass_2"));
        CHECK(dialog.choice(snarePath) == ds::Choice::Both);
        CHECK(dialog.sum() == QStringLiteral("Keep both renames 2 files; the package's loop will name them."));

        QStringList played;
        QObject::connect(&dialog, &ImportPackageDialog::auditionRequested,
                         [&played](int, const QString& file) { played << QFileInfo(file).fileName(); });
        auto* mineButton = dialog.findChild<QToolButton*>(QStringLiteral("playMine_snare_hit"));
        auto* theirsButton = dialog.findChild<QToolButton*>(QStringLiteral("playPackage_snare_hit"));
        REQUIRE(mineButton != nullptr);
        REQUIRE(theirsButton != nullptr);
        mineButton->click();
        theirsButton->click();
        CHECK(played == QStringList{QStringLiteral("snare_hit.flac"), QStringLiteral("snare_hit.wav")});

        // Notes: the sender's missing file, the bundled one is there
        const QStringList hints = dialog.hints();
        REQUIRE(hints.size() == 2);
        CHECK(hints[0].contains(QStringLiteral("user:gibt_es_nicht")));
        CHECK(hints[1].startsWith(QStringLiteral("Bundled with LumiViz, all present: ")));

        // Save to and Open after import
        CHECK(QFileInfo(dialog.target()).fileName() == QStringLiteral("titan.lvloop"));
        CHECK(dialog.openAfterImport());
        image(dialog, "LUMIVIZ_IMPORT_PACKAGE_IMAGE");

        dialog.setChoice(bassPath, ds::Choice::Mine);
        CHECK(dialog.sum() == QStringLiteral("Keep both renames 1 file; the package's loop will name them. "
                                               "Use mine keeps 1 file of yours."));
        dialog.setAll(ds::Choice::Imported);
        CHECK(dialog.choice(bassPath) == ds::Choice::Imported);
        dialog.setAll(ds::Choice::Both);
        dialog.setChoice(bassPath, ds::Choice::Mine);

        const QString target = QDir(e.loops).filePath(QStringLiteral("von_paket.lvloop"));
        dialog.setTarget(target);
        const pb::PackageResult result = dialog.execute();
        REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
        CHECK(result.ownTaken == 1);
        CHECK(result.renamed == 1);
        lp::Loop loop;
        REQUIRE(lp::loadLoop(target, loop));
        CHECK(loop.pattern.at(2).instrument == QStringLiteral("user:bass"));
        CHECK(QDir::fromNativeSeparators(settings.value(QStringLiteral("data/lastPackageDir")).toString()) == e.loops);
    }

    TEST_CASE("Publish buttons: Publish... in the Instrument Creator; in Kits; Edit shape and Record sample (P2 a)")
    {
        const DialogApp app;
        lp::InstrumentCreator creator;
        lp::KitWindow kits;
        lp::ShapeWindow shape;
        lp::RecordingWindow recording;
        const std::vector<std::pair<QWidget*, const char*>> places = {
            {&creator, "creatorPublish"}, {&kits, "kitsPublish"}, {&shape, "shapePublish"}, {&recording, "recordPublish"}};
        for (const auto& [window, name] : places)
        {
            CAPTURE(name);
            auto* button = window->findChild<QPushButton*>(QString::fromLatin1(name));
            REQUIRE(button != nullptr);
            CHECK(button->text() == QStringLiteral("Publish..."));
            CHECK_FALSE(button->toolTip().isEmpty());
        }
    }

    TEST_CASE("Import package dialog: without same names no list; a data backup cannot be imported")
    {
        const DialogApp app;
        const Inventory b;
        const QString package = packTitan(b);
        const Receiver e(b.tmp.path());
        QSettings settings(QDir(b.tmp.path()).filePath(QStringLiteral("einstellungen.ini")), QSettings::IniFormat);

        ImportPackageDialog empty(package, nullptr, &settings);
        REQUIRE(empty.content().ok);
        CHECK(empty.sameNames() == nullptr);
        CHECK(empty.sum().isEmpty());

        const QString backup = QDir(b.tmp.path()).filePath(QStringLiteral("sicherung.lvdata"));
        REQUIRE(ds::exportData(QDir(b.tmp.path()).filePath(QStringLiteral("user")), {{QStringLiteral("samples")}, false},
                               {}, backup, QStringLiteral("1.2.3"))
                    .ok);
        ImportPackageDialog none(backup, nullptr, &settings);
        CHECK_FALSE(none.content().ok);
        auto* button = none.findChild<QPushButton*>(QStringLiteral("importPackageGo"));
        REQUIRE(button != nullptr);
        CHECK_FALSE(button->isEnabled());
    }

    TEST_CASE("Publish dialog 30i: Frozen clips in the tree; check mark; sum; missing ones compute from the opening on and Publish waits (FP2 a)")
    {
        const DialogApp app;
        const FreezeSettings freezeSettings;
        const FrozenInventory b;
        const FrozenFolder folder(b.sender);
        REQUIRE(lp::storeFrozen(b.bass, waveform(0.25f), kFreezeRate));  // Drums is still missing
        QSettings settings(QDir(b.tmp.path()).filePath(QStringLiteral("einstellungen.ini")), QSettings::IniFormat);
        const pb::FoundItem foundItem = pb::collect(b.loopFile);
        REQUIRE(foundItem.ok);

        // without sound (as before): no group, no check box
        {
            PublishDialog without(foundItem, nullptr, &settings);
            CHECK(without.frozenGroup() == nullptr);
            CHECK(without.frozenCheckBox() == nullptr);
            CHECK_FALSE(without.isComputing());
            CHECK(without.sum().startsWith(QStringLiteral("8 files, ")));
        }

        PublishDialog dialog(foundItem, nullptr, &settings, silentTone());
        const QTreeWidgetItem* group = dialog.frozenGroup();
        REQUIRE(group != nullptr);
        CHECK(group->text(0) == QStringLiteral("Frozen clips (2)"));
        CHECK(group->parent() == dialog.contentTree()->topLevelItem(0));
        CHECK(children(group) == QStringList{QStringLiteral("Bass · bar 5"), QStringLiteral("Drums · bar 1")});
        CHECK(group->child(0)->text(1).startsWith(QStringLiteral("ready · ")));
        CHECK(group->child(1)->text(1).startsWith(QStringLiteral("computing")));  // from opening on
        CHECK(dialog.isComputing());

        QCheckBox* checkBox = dialog.frozenCheckBox();
        REQUIRE(checkBox != nullptr);
        CHECK(checkBox->text() == QStringLiteral("Include frozen clips"));
        CHECK(checkBox->isChecked());  // on by default
        CHECK(dialog.sum().startsWith(QStringLiteral("10 files, ")));
        checkBox->setChecked(false);
        CHECK(dialog.sum().startsWith(QStringLiteral("8 files, ")));
        CHECK_FALSE(settings.value(QStringLiteral("data/publishFrozen")).toBool());
        checkBox->setChecked(true);
        CHECK(settings.value(QStringLiteral("data/publishFrozen")).toBool());

        // Publish while computing is in progress: it waits, the footer shows the status
        const QString output = QDir(b.tmp.path()).filePath(QStringLiteral("ausgabe"));
        REQUIRE(QDir().mkpath(output));
        dialog.setTargetFolder(output);
        Messages messages;
        auto* publish = dialog.findChild<QPushButton*>(QStringLiteral("publishGo"));
        REQUIRE(publish != nullptr);
        publish->click();
        CHECK(dialog.isWaiting());
        CHECK_FALSE(publish->isEnabled());
        CHECK(dialog.sum().startsWith(QStringLiteral("Freezing clip 1 of 1")));
        CHECK(messages.names.isEmpty());
        image(dialog, "LUMIVIZ_PUBLISH_FROZEN_IMAGE");

        // computing done: Publish continues by itself
        dialog.waitForFreeze();
        CHECK_FALSE(dialog.isComputing());
        CHECK_FALSE(dialog.isWaiting());
        CHECK(group->child(1)->text(1).startsWith(QStringLiteral("ready · ")));
        CHECK(messages.names == QStringList{QStringLiteral("publishDone")});
        CHECK(dialog.result() == QDialog::Accepted);
        const pb::PackageContent content = pb::openPackage(dialog.packageFile());
        REQUIRE_MESSAGE(content.ok, content.errorText.toStdString());
        CHECK(content.frozen == 2);
        CHECK(QFileInfo::exists(lp::frozenFile(b.drums)));  // what was computed stays in the folder frozen

        // opening a second time: everything is present, nothing computes; without the check no waveform goes along
        PublishDialog second(foundItem, nullptr, &settings, silentTone());
        CHECK_FALSE(second.isComputing());
        REQUIRE(second.frozenCheckBox() != nullptr);
        second.frozenCheckBox()->setChecked(false);
        second.setTargetFolder(output);
        second.setPackageName(QStringLiteral("ohne_frozen"));
        const pb::PackResult withoutFrozen = second.execute();
        REQUIRE(withoutFrozen.ok);
        CHECK(withoutFrozen.frozen == 0);
    }

    TEST_CASE("Import package dialog 30i: Frozen clips in Contents; hint; message after the import (FP3 a)")
    {
        const DialogApp app;
        const FreezeSettings freezeSettings;
        const FrozenInventory b;
        QString package;
        {
            const FrozenFolder folder(b.sender);
            REQUIRE(lp::storeFrozen(b.bass, waveform(0.25f), kFreezeRate));
            REQUIRE(lp::storeFrozen(b.drums, waveform(-0.5f), kFreezeRate));
            package = packWith(b, {b.bass, b.drums}, QStringLiteral("titan.lvloop.lvdata"));
        }
        const Receiver e(b.tmp.path());
        const FrozenFolder folder(b.receiver);
        QSettings settings(QDir(b.tmp.path()).filePath(QStringLiteral("einstellungen.ini")), QSettings::IniFormat);

        ImportPackageDialog dialog(package, nullptr, &settings, kFreezeRate);
        REQUIRE(dialog.content().ok);
        const QLabel* info = dialog.findChild<QLabel*>(QStringLiteral("importPackageInfo"));
        REQUIRE(info != nullptr);
        CHECK(info->text().contains(QStringLiteral("· 10 files")));
        QTreeWidget* content = dialog.contentList();
        const QTreeWidgetItem* last = content->topLevelItem(content->topLevelItemCount() - 1);
        CHECK(last->text(0) == QStringLiteral("Frozen clips (2)"));
        CHECK(last->text(1).startsWith(QStringLiteral("→ frozen clips, ")));
        CHECK(dialog.hints().contains(QStringLiteral("Frozen clips: the receiver checks them on import")));
        image(dialog, "LUMIVIZ_PUBLISH_FROZEN_IMAGE", QStringLiteral("_import"));

        dialog.setTarget(QDir(e.loops).filePath(QStringLiteral("titan.lvloop")));
        const pb::PackageResult result = dialog.execute();
        REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
        CHECK(result.frozenPlaced == 2);
        CHECK(ImportPackageDialog::frozenMessage(result) == QStringLiteral("Frozen clips: 2 of 2 ready to play"));

        pb::PackageResult partly;
        partly.frozenClips = 3;
        partly.frozenReady = 2;
        CHECK(ImportPackageDialog::frozenMessage(partly) ==
              QStringLiteral("Frozen clips: 2 of 3 ready to play — 1 will be computed here"));
        CHECK(ImportPackageDialog::frozenMessage(pb::PackageResult{}).isEmpty());

        // without a rate (as before): nothing is stored
        ImportPackageDialog without(package, nullptr, &settings);
        without.setTarget(QDir(e.loops).filePath(QStringLiteral("titan_ohne.lvloop")));
        CHECK(without.execute().frozenClips == 0);
    }
}
