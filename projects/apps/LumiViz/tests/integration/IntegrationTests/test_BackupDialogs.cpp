/**
 * @file test_BackupDialogs.cpp
 * @brief The dialogs for export and import of the user's own data
 *        (docs/core-services/Datenablage_Konzept.md §4a, stage A4b) — without
 *        a shown window, in throwaway folders, the settings in an
 *        INI file.
 *
 * Images to look at: `LUMIVIZ_EXPORT_DIALOG_IMAGE`, `LUMIVIZ_IMPORT_DIALOG_IMAGE`
 * and `LUMIVIZ_IMPORT_CHOICE_IMAGE=<datei.png>`.
 */

#include <doctest.h>

#include "UI/dialogs/BackupDialogs.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

namespace
{

namespace ds = lumi::core::databackup;
using lumi::ui::DataExportDialog;
using lumi::ui::DataImportDialog;
using lumi::ui::DataPerFileDialog;

void place(const QString& root, const QString& rel, const QByteArray& content)
{
    const QString filePath = QDir(root).filePath(rel);
    REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
    QFile file(filePath);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QByteArray read(const QString& root, const QString& rel)
{
    QFile file(QDir(root).filePath(rel));
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray("<fehlt>");
}

void fill(const QString& root)
{
    place(root, QStringLiteral("presets/visuals/equalizer/Neon bars.json"), "neon");
    place(root, QStringLiteral("presets/visuals/equalizer/Warm glow.json"), "warm");
    place(root, QStringLiteral("presets/visuals/superscope/Spiral 3.json"), "spiral");
    place(root, QStringLiteral("presets/gradients/Sunset.json"), "sunset");
    place(root, QStringLiteral("presets/gradients/Ice.json"), "ice");
    place(root, QStringLiteral("nodepresets/simpleScope/Ring.json"), "ring");
    place(root, QStringLiteral("karaoke/trails/Glow.lvtrail"), "trail");
    place(root, QStringLiteral("composer/fades/Soft.lvfade"), "fade");
    place(root, QStringLiteral("lyrics/Lied.lrc"), "[00:01.00]la");
    place(root, QStringLiteral("lyrics/offsets.json"), "{}");
}

struct Setup
{
    QTemporaryDir tmp;
    QString source;
    QString target;
    QString file;
    QSettings settings;

    Setup()
        : source(QDir(tmp.path()).filePath(QStringLiteral("quelle"))),
          target(QDir(tmp.path()).filePath(QStringLiteral("ziel"))),
          file(QDir(tmp.path()).filePath(QStringLiteral("sicherung.lvdata"))),
          settings(QDir(tmp.path()).filePath(QStringLiteral("einstellungen.ini")), QSettings::IniFormat)
    {
        REQUIRE(tmp.isValid());
        REQUIRE(QDir().mkpath(source));
        REQUIRE(QDir().mkpath(target));
        fill(source);
    }
};

void image(QWidget& window, const char* variable)
{
    window.resize(window.sizeHint().expandedTo(window.size()));
    const QImage capture = window.grab().toImage();
    CHECK_FALSE(capture.isNull());
    if (const QString target = qEnvironmentVariable(variable); !target.isEmpty()) CHECK(capture.save(target));
}

}  // namespace

TEST_CASE("Data backup dialog Export: areas with number; lyrics and settings off at first; the sum counts along")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Setup a;

    DataExportDialog dialog(a.source, nullptr, &a.settings);
    CHECK(dialog.windowTitle() == QStringLiteral("Export your data"));

    // one row per area; everything own that has a name is on at first
    for (const ds::Area& range : ds::areas())
    {
        CAPTURE(range.id.toStdString());
        auto* checkBox = dialog.findChild<QCheckBox*>(QStringLiteral("dataExport_") + range.id);
        REQUIRE(checkBox != nullptr);
        CHECK(checkBox->text() == range.title);
        CHECK(checkBox->isChecked() == range.initiallyOn);
    }
    CHECK_FALSE(dialog.isOn(QStringLiteral("settings")));
    CHECK_FALSE(dialog.isOn(QStringLiteral("lyrics")));

    auto* sum = dialog.findChild<QLabel*>(QStringLiteral("dataExportSummary"));
    auto* button = dialog.findChild<QPushButton*>(QStringLiteral("dataExportRun"));
    REQUIRE(sum != nullptr);
    REQUIRE(button != nullptr);
    // 3 + 2 + 1 + 1 + 1 files in five areas (without the lyrics)
    CHECK(sum->text() == QStringLiteral("8 file(s) in 5 group(s)"));
    CHECK(button->isEnabled());
    // the suggested name carries the date and the extension
    CHECK(QFileInfo(dialog.target()).fileName().startsWith(QStringLiteral("LumiViz_20")));
    CHECK(dialog.target().endsWith(QStringLiteral(".lvdata")));

    dialog.setOn(QStringLiteral("lyrics"), true);
    dialog.setOn(QStringLiteral("settings"), true);
    CHECK(sum->text() == QStringLiteral("10 file(s) in 6 group(s), and settings"));
    image(dialog, "LUMIVIZ_EXPORT_DIALOG_IMAGE");

    // Select none: nothing to export, the button is off; Select all gets everything
    dialog.findChild<QPushButton*>(QStringLiteral("dataExportNone"))->click();
    CHECK(sum->text() == QStringLiteral("0 file(s) in 0 group(s)"));
    CHECK_FALSE(button->isEnabled());
    CHECK(dialog.choice().areas.isEmpty());
    dialog.findChild<QPushButton*>(QStringLiteral("dataExportAll"))->click();
    CHECK(dialog.choice().areas.size() == static_cast<int>(ds::areas().size()));
    CHECK(dialog.choice().settings);
    CHECK(button->isEnabled());

    // no export without a target
    dialog.setTarget(QString());
    CHECK_FALSE(button->isEnabled());
}

TEST_CASE("Data backup dialog Export: writes the file; remembers the folder; appends the extension")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Setup a;
    a.settings.setValue(QStringLiteral("player/shuffle"), true);
    a.settings.setValue(QStringLiteral("shadertoy/apiKey"), QStringLiteral("GEHEIM"));

    DataExportDialog dialog(a.source, nullptr, &a.settings);
    dialog.setOn(QStringLiteral("settings"), true);
    dialog.setOn(QStringLiteral("composer"), false);
    // typed without an extension
    dialog.setTarget(QDir(a.tmp.path()).filePath(QStringLiteral("sicherung")));
    const ds::ExportResult result = dialog.execute();
    REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
    CHECK(result.files == 7);
    CHECK(result.areas == 4);
    REQUIRE(QFileInfo::exists(a.file));
    CHECK(QDir(a.settings.value(QStringLiteral("data/lastExportDir")).toString()) == QDir(a.tmp.path()));

    const ds::Content content = ds::openFile(a.file, a.target);
    REQUIRE(content.ok);
    CHECK(content.areas.size() == 4);
    CHECK(content.hasSettings);
    CHECK(content.settings.value(QStringLiteral("player/shuffle")).toBool());
    CHECK_FALSE(content.settings.contains(QStringLiteral("shadertoy/apiKey")));
    CHECK_FALSE(content.settings.contains(QStringLiteral("data/lastExportDir")));
}

TEST_CASE("Data backup dialog Import: only what is in the file; numbers and equal names; the four rules")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Setup a;
    a.settings.setValue(QStringLiteral("player/shuffle"), true);
    {
        DataExportDialog exportDialog(a.source, nullptr, &a.settings);
        exportDialog.setOn(QStringLiteral("settings"), true);
        exportDialog.setOn(QStringLiteral("composer"), false);  // is then not in the file
        exportDialog.setTarget(a.file);
        REQUIRE(exportDialog.execute().ok);
    }
    // at the target: two names taken, one file the same
    place(a.target, QStringLiteral("presets/visuals/equalizer/Neon bars.json"), "meine fassung");
    place(a.target, QStringLiteral("presets/gradients/Sunset.json"), "mein abend");
    place(a.target, QStringLiteral("presets/gradients/Ice.json"), "ice");

    QSettings targetSettings(QDir(a.tmp.path()).filePath(QStringLiteral("ziel.ini")), QSettings::IniFormat);
    targetSettings.setValue(QStringLiteral("player/shuffle"), false);

    DataImportDialog dialog(a.file, a.target, nullptr, &targetSettings);
    REQUIRE(dialog.content().ok);
    CHECK(dialog.windowTitle() == QStringLiteral("Import data"));
    auto* header = dialog.findChild<QLabel*>(QStringLiteral("dataImportHead"));
    REQUIRE(header != nullptr);
    CHECK(header->text().startsWith(QStringLiteral("sicherung.lvdata · exported with LumiViz ")));
    // in front of it the file icon of the export (S120)
    auto* headIcon = dialog.findChild<QLabel*>(QStringLiteral("dataImportHeadIcon"));
    REQUIRE(headIcon != nullptr);
    CHECK_FALSE(headIcon->pixmap().isNull());

    // only the areas from the file: no Composer, no lyrics, no empty ones
    for (const char* present : {"visuals", "gradients", "nodepresets", "karaoke", "settings"})
    {
        CAPTURE(present);
        CHECK(dialog.findChild<QCheckBox*>(QStringLiteral("dataImport_") + QLatin1String(present)) != nullptr);
    }
    for (const char* missing : {"composer", "lyrics", "shadertemplates", "shadertoy", "instruments"})
    {
        CAPTURE(missing);
        CHECK(dialog.findChild<QCheckBox*>(QStringLiteral("dataImport_") + QLatin1String(missing)) == nullptr);
    }
    CHECK(dialog.isOn(QStringLiteral("visuals")));
    CHECK_FALSE(dialog.isOn(QStringLiteral("settings")));  // off at first: they replace

    auto* hint = dialog.findChild<QLabel*>(QStringLiteral("dataImportHint"));
    REQUIRE(hint != nullptr);
    CHECK(dialog.takenCount() == 2);
    CHECK(hint->text() == QStringLiteral("2 name(s) already exist"));
    CHECK(dialog.rule() == ds::Rule::KeepMine);
    for (const char* name : {"dataImportKeepMine", "dataImportReplace", "dataImportKeepBoth", "dataImportDecide"})
    {
        auto* button = dialog.findChild<QRadioButton*>(QLatin1String(name));
        REQUIRE(button != nullptr);
        CHECK(button->isEnabled());
    }
    image(dialog, "LUMIVIZ_IMPORT_DIALOG_IMAGE");

    // one area deselected: its names no longer count
    dialog.setOn(QStringLiteral("gradients"), false);
    CHECK(dialog.takenCount() == 1);
    CHECK(hint->text() == QStringLiteral("1 name(s) already exist"));
    dialog.setOn(QStringLiteral("visuals"), false);
    CHECK(hint->text() == QStringLiteral("No name exists yet"));
    CHECK_FALSE(dialog.findChild<QRadioButton*>(QStringLiteral("dataImportReplace"))->isEnabled());
    // nothing at all selected: Import is off
    dialog.setOn(QStringLiteral("nodepresets"), false);
    dialog.setOn(QStringLiteral("karaoke"), false);
    CHECK_FALSE(dialog.findChild<QPushButton*>(QStringLiteral("dataImportRun"))->isEnabled());

    // everything on again, "Replace mine", plus the settings
    for (const char* id : {"visuals", "gradients", "nodepresets", "karaoke", "settings"})
        dialog.setOn(QLatin1String(id), true);
    dialog.setRule(ds::Rule::Replace);
    CHECK(dialog.rule() == ds::Rule::Replace);
    const ds::ImportResult result = dialog.execute();
    REQUIRE_MESSAGE(result.ok, result.errorText.toStdString());
    CHECK(result.replaced == 2);
    CHECK(result.same == 1);
    CHECK(result.imported == 4);
    CHECK(read(a.target, QStringLiteral("presets/visuals/equalizer/Neon bars.json")) == "neon");
    CHECK(read(a.target, QStringLiteral("presets/gradients/Sunset.json")) == "sunset");
    CHECK_FALSE(QFileInfo::exists(QDir(a.target).filePath(QStringLiteral("composer"))));
    CHECK(dialog.settingsApplied() == 1);
    CHECK(targetSettings.value(QStringLiteral("player/shuffle")).toBool());
}

TEST_CASE("Data backup dialog Import: without the check mark at Settings your own stay")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Setup a;
    a.settings.setValue(QStringLiteral("player/shuffle"), true);
    {
        DataExportDialog exportDialog(a.source, nullptr, &a.settings);
        exportDialog.setOn(QStringLiteral("settings"), true);
        exportDialog.setTarget(a.file);
        REQUIRE(exportDialog.execute().ok);
    }
    QSettings targetSettings(QDir(a.tmp.path()).filePath(QStringLiteral("ziel.ini")), QSettings::IniFormat);
    targetSettings.setValue(QStringLiteral("player/shuffle"), false);

    DataImportDialog dialog(a.file, a.target, nullptr, &targetSettings);
    REQUIRE(dialog.content().ok);
    REQUIRE(dialog.execute().ok);
    CHECK(dialog.settingsApplied() == 0);
    CHECK_FALSE(targetSettings.value(QStringLiteral("player/shuffle")).toBool());
}

TEST_CASE("Data backup dialog Import: a file that cannot be read — message and Import off")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Setup a;
    place(a.tmp.path(), QStringLiteral("sicherung.lvdata"), "kein archiv");

    DataImportDialog dialog(a.file, a.target, nullptr, &a.settings);
    CHECK_FALSE(dialog.content().ok);
    auto* header = dialog.findChild<QLabel*>(QStringLiteral("dataImportHead"));
    REQUIRE(header != nullptr);
    CHECK(header->text().contains(dialog.content().errorText));
    CHECK_FALSE(dialog.findChild<QPushButton*>(QStringLiteral("dataImportRun"))->isEnabled());
    CHECK(dialog.findChild<QRadioButton*>(QStringLiteral("dataImportReplace")) == nullptr);
}

TEST_CASE("Data backup dialog Per file: one row per equal name; the check marks make the selection")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    Setup a;
    REQUIRE(ds::exportData(a.source, {{QStringLiteral("visuals"), QStringLiteral("gradients")}, false}, {}, a.file,
                           QStringLiteral("0.12.0"))
                .ok);
    const QString neon = QStringLiteral("presets/visuals/equalizer/Neon bars.json");
    const QString warm = QStringLiteral("presets/visuals/equalizer/Warm glow.json");
    const QString spiral = QStringLiteral("presets/visuals/superscope/Spiral 3.json");
    const QString sunset = QStringLiteral("presets/gradients/Sunset.json");
    for (const QString& rel : {neon, warm, spiral, sunset}) place(a.target, rel, "meine fassung");
    place(a.target, QStringLiteral("presets/gradients/Ice.json"), "ice");  // the same: no row

    const ds::Content content = ds::openFile(a.file, a.target);
    REQUIRE(content.ok);
    DataPerFileDialog list(content.areas);
    CHECK(list.rows() == 4);
    CHECK(list.windowTitle() == QStringLiteral("4 name(s) already exist"));
    // at first the own one stays everywhere
    CHECK(list.sum() == QStringLiteral("Keeps 4 of yours, replaces 0, adds 0 under a new name"));
    for (const auto& [rel, what] : list.choice()) CHECK(what == ds::Choice::Mine);

    list.set(neon, false, true);    // take the imported one
    list.set(warm, true, true);     // both
    list.set(spiral, false, false);  // both off: the own one stays
    CHECK(list.sum() == QStringLiteral("Keeps 2 of yours, replaces 1, adds 1 under a new name"));
    const auto choice = list.choice();
    CHECK(choice.at(neon) == ds::Choice::Imported);
    CHECK(choice.at(warm) == ds::Choice::Both);
    CHECK(choice.at(spiral) == ds::Choice::Mine);
    CHECK(choice.at(sunset) == ds::Choice::Mine);
    // S120: a row carries the icon of its file type where there is one — the
    // history that of its area, a visualizer preset (`.json`) none
    {
        auto* tree = list.findChild<QTreeWidget*>(QStringLiteral("dataDecideList"));
        REQUIRE(tree != nullptr);
        int withIcon = 0;
        int withoutIcon = 0;
        for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it)
        {
            if ((*it)->childCount() > 0) continue;  // a header row
            // without an icon there is an empty one, so that the names line up
            REQUIRE_FALSE((*it)->icon(0).isNull());
            const QImage icon = (*it)->icon(0).pixmap(16, 16).toImage().convertToFormat(QImage::Format_ARGB32);
            bool has = false;
            for (int y = 0; y < icon.height() && !has; ++y)
                for (int x = 0; x < icon.width() && !has; ++x) has = qAlpha(icon.pixel(x, y)) != 0;
            CAPTURE((*it)->text(0).toStdString());
            CHECK(has == ((*it)->text(0) == QStringLiteral("Sunset")));
            (has ? withIcon : withoutIcon) += 1;
        }
        CHECK(withIcon == 1);
        CHECK(withoutIcon == 3);
    }
    image(list, "LUMIVIZ_IMPORT_CHOICE_IMAGE");

    // the choice through the import dialog: exactly that happens
    DataImportDialog dialog(a.file, a.target, nullptr, &a.settings);
    dialog.setRule(ds::Rule::PerFile);
    dialog.setPerFile(choice);
    const ds::ImportResult result = dialog.execute();
    REQUIRE(result.ok);
    CHECK(result.replaced == 1);
    CHECK(result.renamed == 1);
    CHECK(result.skipped == 2);
    CHECK(result.same == 1);
    CHECK(read(a.target, neon) == "neon");
    CHECK(read(a.target, warm) == "meine fassung");
    CHECK(read(a.target, QStringLiteral("presets/visuals/equalizer/Warm glow_2.json")) == "warm");
    CHECK(read(a.target, spiral) == "meine fassung");

    // the three buttons above the list set whole columns
    list.findChild<QPushButton*>(QStringLiteral("dataDecideAllImported"))->click();
    CHECK(list.sum() == QStringLiteral("Keeps 0 of yours, replaces 4, adds 0 under a new name"));
    list.findChild<QPushButton*>(QStringLiteral("dataDecideAllBoth"))->click();
    CHECK(list.sum() == QStringLiteral("Keeps 0 of yours, replaces 0, adds 4 under a new name"));
    list.findChild<QPushButton*>(QStringLiteral("dataDecideAllMine"))->click();
    CHECK(list.sum() == QStringLiteral("Keeps 4 of yours, replaces 0, adds 0 under a new name"));
}

TEST_CASE("Data backup dialog: sizeAsText")
{
    CHECK(lumi::ui::sizeAsText(0) == QStringLiteral("0 B"));
    CHECK(lumi::ui::sizeAsText(812) == QStringLiteral("812 B"));
    CHECK(lumi::ui::sizeAsText(1024) == QStringLiteral("1 KB"));
    CHECK(lumi::ui::sizeAsText(2600) == QStringLiteral("3 KB"));
    CHECK(lumi::ui::sizeAsText(1500000) == QStringLiteral("1.4 MB"));
}
