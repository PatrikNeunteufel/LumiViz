/**
 ****************************************************************************************
 * @file   BackupDialogs.cpp
 * @brief  Exporting and importing the user's own data — the three dialogs
 *         (docs/core-services/Datenablage_Konzept.md §4a, stage A4b)
 ****************************************************************************************
 */

#include "UI/dialogs/BackupDialogs.hpp"

#include "AppInfo.hpp"
#include "UI/dialogs/PackageDialogs.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"
#include "package/Import.hpp"
#include "services/IEventBus.hpp"
#include "services/events/UIEvents.hpp"
#include "core/Language.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTreeWidget>
#include <QVBoxLayout>

using lumi::core::language::trTable;

namespace lumi::ui
{

namespace ds = lumi::core::databackup;

namespace
{

const char* const kLastFolder = "data/lastExportDir";  // a path: never goes into an export itself
const QString kSettingsId = QStringLiteral("settings");

QFrame* tick(QWidget* parent)
{
    auto* line = new QFrame(parent);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    return line;
}

QString dateAndSize(const QDateTime& time, qint64 bytes)
{
    return QStringLiteral("%1 · %2").arg(time.toString(QStringLiteral("yyyy-MM-dd")), sizeAsText(bytes));
}

/// "Visualizer presets · equalizer": the area and the subfolder in it.
QString groupTitle(const ds::Area& range, const QString& rel)
{
    const QString folder = rel.left(rel.lastIndexOf(QLatin1Char('/')));
    QString below = folder;
    for (const QString& root : range.folder)
        if (folder.compare(root, Qt::CaseInsensitive) == 0 ||
            folder.startsWith(root + QLatin1Char('/'), Qt::CaseInsensitive))
            below = folder.mid(root.size() + 1);
    return below.isEmpty() ? trTable(range.title) : QStringLiteral("%1 · %2").arg(trTable(range.title), below);
}

QString startFolder(QSettings& settings)
{
    const QString remembered = settings.value(QLatin1String(kLastFolder)).toString();
    if (!remembered.isEmpty() && QFileInfo(remembered).isDir()) return remembered;
    const QString documents = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    return documents.isEmpty() ? QDir::homePath() : documents;
}

}  // namespace

QString sizeAsText(qint64 bytes)
{
    if (bytes < 1024) return QStringLiteral("%1 B").arg(bytes);
    if (bytes < 1024 * 1024) return QStringLiteral("%1 KB").arg((bytes + 512) / 1024);
    return QStringLiteral("%1 MB").arg(static_cast<double>(bytes) / (1024.0 * 1024.0), 0, 'f', 1);
}

// =============================================================================
// Export your data
// =============================================================================

DataExportDialog::DataExportDialog(const QString& userFolder, QWidget* parent, QSettings* settings)
    : QDialog(parent), m_folder(userFolder), m_storedSettings(settings)
{
    setObjectName(QStringLiteral("dataExportDialog"));
    setWindowTitle(tr("Export your data"));

    auto* outer = new QVBoxLayout(this);

    auto* all = new QPushButton(tr("Select all"), this);
    all->setObjectName(QStringLiteral("dataExportAll"));
    auto* none = new QPushButton(tr("Select none"), this);
    none->setObjectName(QStringLiteral("dataExportNone"));
    auto* header = new QHBoxLayout;
    header->addWidget(all);
    header->addWidget(none);
    header->addStretch(1);
    outer->addLayout(header);

    // --- the areas: at the top the user's own by name, set apart Settings and the lyrics
    auto* top = new QGridLayout;
    auto* bottom = new QGridLayout;
    top->setColumnStretch(0, 1);
    bottom->setColumnStretch(0, 1);
    // Settings comes before the lyrics in the sketch: row 0 of the lower block
    m_settings = new QCheckBox(tr("Settings (favorites, recent lists, options)"), this);
    m_settings->setObjectName(QStringLiteral("dataExport_settings"));
    m_settings->setToolTip(tr("Shortcuts, favorites and options. Window layout, remembered folders and the "
                              "Shadertoy API key are never exported."));
    connect(m_settings, &QCheckBox::toggled, this, [this] { updateSum(); });
    bottom->addWidget(m_settings, 0, 0);
    int rowTop = 0;
    int rowBottom = 1;
    for (const ds::Area& range : ds::areas())
    {
        const int number = static_cast<int>(ds::collect(m_folder, range).size());
        m_count[range.id] = number;
        auto* checkBox = new QCheckBox(trTable(range.title), this);
        checkBox->setObjectName(QStringLiteral("dataExport_") + range.id);
        checkBox->setChecked(range.initiallyOn);
        auto* count = new QLabel(QString::number(number), this);
        count->setEnabled(false);  // gray: an info
        QGridLayout* gridLayout = range.initiallyOn ? top : bottom;
        int& series = range.initiallyOn ? rowTop : rowBottom;
        gridLayout->addWidget(checkBox, series, 0);
        gridLayout->addWidget(count, series, 1, Qt::AlignRight);
        ++series;
        connect(checkBox, &QCheckBox::toggled, this, [this] { updateSum(); });
        m_checkBoxes[range.id] = checkBox;
    }

    outer->addLayout(top);
    outer->addWidget(tick(this));
    outer->addLayout(bottom);
    outer->addWidget(tick(this));

    // --- where to
    QSettings own;
    QSettings& s = m_storedSettings != nullptr ? *m_storedSettings : own;
    m_target = new QLineEdit(this);
    m_target->setObjectName(QStringLiteral("dataExportPath"));
    m_target->setMinimumWidth(360);
    m_target->setText(QDir::toNativeSeparators(
        QDir(startFolder(s)).filePath(QStringLiteral("LumiViz_%1%2")
                                          .arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")),
                                               QLatin1String(ds::kExtension)))));
    auto* browse = new QPushButton(tr("Browse..."), this);
    browse->setObjectName(QStringLiteral("dataExportBrowse"));
    auto* filePath = new QHBoxLayout;
    filePath->addWidget(m_target, 1);
    filePath->addWidget(browse);
    outer->addLayout(filePath);

    m_sum = new QLabel(this);
    m_sum->setObjectName(QStringLiteral("dataExportSummary"));
    m_sum->setEnabled(false);
    auto* cancel = new QPushButton(tr("Cancel"), this);
    m_export = new QPushButton(tr("Export"), this);
    m_export->setObjectName(QStringLiteral("dataExportRun"));
    m_export->setDefault(true);
    auto* foot = new QHBoxLayout;
    foot->addWidget(m_sum, 1);
    foot->addWidget(cancel);
    foot->addWidget(m_export);
    outer->addLayout(foot);

    connect(all, &QPushButton::clicked, this, [this] {
        for (const auto& [id, checkBox] : m_checkBoxes) checkBox->setChecked(true);
        m_settings->setChecked(true);
    });
    connect(none, &QPushButton::clicked, this, [this] {
        for (const auto& [id, checkBox] : m_checkBoxes) checkBox->setChecked(false);
        m_settings->setChecked(false);
    });
    connect(browse, &QPushButton::clicked, this, [this] { selectTarget(); });
    connect(m_target, &QLineEdit::textChanged, this, [this] { updateSum(); });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_export, &QPushButton::clicked, this, [this] { exportData(); });

    updateSum();
}

void DataExportDialog::setOn(const QString& id, bool on)
{
    if (id == kSettingsId)
        m_settings->setChecked(on);
    else if (const auto match = m_checkBoxes.find(id); match != m_checkBoxes.end())
        match->second->setChecked(on);
}

bool DataExportDialog::isOn(const QString& id) const
{
    if (id == kSettingsId) return m_settings->isChecked();
    const auto match = m_checkBoxes.find(id);
    return match != m_checkBoxes.end() && match->second->isChecked();
}

void DataExportDialog::setTarget(const QString& filePath)
{
    m_target->setText(QDir::toNativeSeparators(filePath));
}

QString DataExportDialog::target() const
{
    return QDir::fromNativeSeparators(m_target->text().trimmed());
}

ds::ExportSelection DataExportDialog::choice() const
{
    ds::ExportSelection choice;
    for (const ds::Area& range : ds::areas())
        if (isOn(range.id)) choice.areas << range.id;
    choice.settings = m_settings->isChecked();
    return choice;
}

void DataExportDialog::updateSum()
{
    int files = 0;
    int groups = 0;
    for (const auto& [id, checkBox] : m_checkBoxes)
    {
        if (!checkBox->isChecked() || m_count[id] == 0) continue;
        files += m_count[id];
        ++groups;
    }
    QString text = tr("%1 file(s) in %2 group(s)").arg(files).arg(groups);
    if (m_settings->isChecked()) text += tr(", and settings");
    m_sum->setText(text);
    m_export->setEnabled((files > 0 || m_settings->isChecked()) && !target().isEmpty());
}

void DataExportDialog::selectTarget()
{
    QString filePath = QFileDialog::getSaveFileName(this, tr("Export your data"), target(),
                                                tr("LumiViz data (*%1)").arg(QLatin1String(ds::kExtension)));
    if (filePath.isEmpty()) return;
    if (!filePath.endsWith(QLatin1String(ds::kExtension), Qt::CaseInsensitive)) filePath += QLatin1String(ds::kExtension);
    setTarget(filePath);
}

ds::ExportResult DataExportDialog::execute()
{
    QSettings own;
    QSettings& s = m_storedSettings != nullptr ? *m_storedSettings : own;
    const ds::ExportSelection selected = choice();
    const QJsonObject values = selected.settings ? ds::readSettings(s) : QJsonObject();
    QString filePath = target();
    if (!filePath.endsWith(QLatin1String(ds::kExtension), Qt::CaseInsensitive)) filePath += QLatin1String(ds::kExtension);
    const ds::ExportResult result = ds::exportData(m_folder, selected, values, filePath, lumi::appVersion());
    if (result.ok) s.setValue(QLatin1String(kLastFolder), QFileInfo(filePath).absolutePath());
    return result;
}

void DataExportDialog::exportData()
{
    QString filePath = target();
    if (!filePath.endsWith(QLatin1String(ds::kExtension), Qt::CaseInsensitive)) filePath += QLatin1String(ds::kExtension);
    if (QFileInfo::exists(filePath) &&
        QMessageBox::question(this, windowTitle(),
                              tr("%1 already exists.\nReplace it?").arg(QDir::toNativeSeparators(filePath))) !=
            QMessageBox::Yes)
        return;
    const ds::ExportResult result = execute();
    if (!result.ok)
    {
        QMessageBox::warning(this, windowTitle(), tr("The export failed.\n%1").arg(result.errorText));
        return;
    }
    QMessageBox::information(this, windowTitle(),
                             tr("Exported %1 file(s) in %2 group(s)%3 to\n%4")
                                 .arg(result.files)
                                 .arg(result.areas)
                                 .arg(m_settings->isChecked() ? tr(" and your settings") : QString(),
                                      QDir::toNativeSeparators(filePath)));
    accept();
}

// =============================================================================
// Let me decide for each file
// =============================================================================

namespace
{
constexpr int kColumnName = 0;
constexpr int kColumnMine = 1;
constexpr int kColumnImported = 2;
constexpr int kRoleRel = Qt::UserRole + 1;
}  // namespace

DataPerFileDialog::DataPerFileDialog(const std::vector<ds::ImportArea>& areas, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("dataImportDecideDialog"));

    auto* outer = new QVBoxLayout(this);
    auto* set = new QLabel(
        tr("Tick what you want to keep. Both ticked: the imported file gets a number added to its name. "
           "Nothing ticked: yours stays."),
        this);
    set->setWordWrap(true);
    set->setEnabled(false);
    outer->addWidget(set);

    // set whole columns — in the sketch checkboxes in the table header; a header
    // cannot hold checkboxes in Qt, hence two buttons above it
    auto* allMine = new QPushButton(tr("Keep all mine"), this);
    allMine->setObjectName(QStringLiteral("dataDecideAllMine"));
    auto* allImported = new QPushButton(tr("Take all imported"), this);
    allImported->setObjectName(QStringLiteral("dataDecideAllImported"));
    auto* both = new QPushButton(tr("Keep both everywhere"), this);
    both->setObjectName(QStringLiteral("dataDecideAllBoth"));
    auto* buttons = new QHBoxLayout;
    buttons->addWidget(allMine);
    buttons->addWidget(allImported);
    buttons->addWidget(both);
    buttons->addStretch(1);
    outer->addLayout(buttons);

    m_list = new QTreeWidget(this);
    m_list->setObjectName(QStringLiteral("dataDecideList"));
    m_list->setColumnCount(3);
    m_list->setHeaderLabels({tr("Name"), tr("Mine"), tr("Imported")});
    m_list->setRootIsDecorated(false);
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setUniformRowHeights(true);
    m_list->header()->setStretchLastSection(false);
    m_list->header()->setSectionResizeMode(kColumnName, QHeaderView::Stretch);
    m_list->header()->setSectionResizeMode(kColumnMine, QHeaderView::ResizeToContents);
    m_list->header()->setSectionResizeMode(kColumnImported, QHeaderView::ResizeToContents);
    outer->addWidget(m_list, 1);

    QString group;
    QTreeWidgetItem* header = nullptr;
    for (const ds::ImportArea& importArea : areas)
    {
        const ds::Area* range = ds::findArea(importArea.id);
        if (range == nullptr) continue;
        for (const ds::ImportFile& file : importArea.files)
        {
            if (file.state != ds::State::NameTaken) continue;
            const QString title = groupTitle(*range, file.rel);
            if (header == nullptr || title != group)
            {
                group = title;
                header = new QTreeWidgetItem(m_list, {title});
                header->setFirstColumnSpanned(true);
                header->setFlags(Qt::ItemIsEnabled);
                header->setForeground(kColumnName, palette().color(QPalette::Disabled, QPalette::Text));
            }
            const bool importIsNewer = file.changed > file.ownChanged;
            const bool ownIsNewer = file.ownChanged > file.changed;
            auto* row = new QTreeWidgetItem(header);
            row->setText(kColumnName, QFileInfo(file.rel).completeBaseName());
            // the icon of the file kind, where there is one (S120, decision Patrik
            // A2 a): files of different kinds are listed below each other here. A
            // gradient is a `.json` — it carries the icon of its area.
            QIcon kind = fileIconForExtension(QFileInfo(file.rel).suffix());
            if (kind.isNull() && range->id == QLatin1String("gradients")) kind = fileKindIcon(QStringLiteral("grad"));
            // without an icon an empty one of the same size: the names line up
            if (kind.isNull())
            {
                QPixmap empty(m_list->iconSize().isValid() ? m_list->iconSize() : QSize(16, 16));
                empty.fill(Qt::transparent);
                kind = QIcon(empty);
            }
            row->setIcon(kColumnName, kind);
            row->setToolTip(kColumnName, QDir::toNativeSeparators(file.rel));
            row->setData(kColumnName, kRoleRel, file.rel);
            row->setText(kColumnMine, dateAndSize(file.ownChanged, file.ownSize) +
                                             (ownIsNewer ? tr("  newer") : QString()));
            row->setText(kColumnImported, dateAndSize(file.changed, file.size) +
                                                   (importIsNewer ? tr("  newer") : QString()));
            row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
            row->setCheckState(kColumnMine, Qt::Checked);
            row->setCheckState(kColumnImported, Qt::Unchecked);
            m_rows.push_back(row);
        }
    }
    m_list->expandAll();
    setWindowTitle(tr("%1 name(s) already exist").arg(rows()));

    m_sum = new QLabel(this);
    m_sum->setObjectName(QStringLiteral("dataDecideSummary"));
    m_sum->setEnabled(false);
    auto* back = new QPushButton(tr("Back"), this);
    auto* advance = new QPushButton(tr("Import"), this);
    advance->setObjectName(QStringLiteral("dataDecideImport"));
    advance->setDefault(true);
    auto* foot = new QHBoxLayout;
    foot->addWidget(m_sum, 1);
    foot->addWidget(back);
    foot->addWidget(advance);
    outer->addLayout(foot);

    connect(allMine, &QPushButton::clicked, this, [this] { setAll(true, false); });
    connect(allImported, &QPushButton::clicked, this, [this] { setAll(false, true); });
    connect(both, &QPushButton::clicked, this, [this] { setAll(true, true); });
    connect(m_list, &QTreeWidget::itemChanged, this, [this] { updateSum(); });
    connect(back, &QPushButton::clicked, this, &QDialog::reject);
    connect(advance, &QPushButton::clicked, this, &QDialog::accept);

    resize(640, 420);
    updateSum();
}

int DataPerFileDialog::rows() const
{
    return static_cast<int>(m_rows.size());
}

void DataPerFileDialog::set(const QString& rel, bool mine, bool imported)
{
    for (QTreeWidgetItem* row : m_rows)
    {
        if (row->data(kColumnName, kRoleRel).toString() != rel) continue;
        row->setCheckState(kColumnMine, mine ? Qt::Checked : Qt::Unchecked);
        row->setCheckState(kColumnImported, imported ? Qt::Checked : Qt::Unchecked);
    }
}

void DataPerFileDialog::setAll(bool mine, bool imported)
{
    for (QTreeWidgetItem* row : m_rows)
    {
        row->setCheckState(kColumnMine, mine ? Qt::Checked : Qt::Unchecked);
        row->setCheckState(kColumnImported, imported ? Qt::Checked : Qt::Unchecked);
    }
}

std::map<QString, ds::Choice> DataPerFileDialog::choice() const
{
    std::map<QString, ds::Choice> choice;
    for (const QTreeWidgetItem* row : m_rows)
    {
        const bool mine = row->checkState(kColumnMine) == Qt::Checked;
        const bool imported = row->checkState(kColumnImported) == Qt::Checked;
        // both off: nothing is deleted — the user's own stays
        choice[row->data(kColumnName, kRoleRel).toString()] =
            imported ? (mine ? ds::Choice::Both : ds::Choice::Imported) : ds::Choice::Mine;
    }
    return choice;
}

QString DataPerFileDialog::sum() const
{
    return m_sum->text();
}

void DataPerFileDialog::updateSum()
{
    if (m_sum == nullptr) return;  // during the build-up
    int keeps = 0;
    int replaced = 0;
    int both = 0;
    for (const auto& [rel, what] : choice())
    {
        if (what == ds::Choice::Mine)
            ++keeps;
        else if (what == ds::Choice::Imported)
            ++replaced;
        else
            ++both;
    }
    m_sum->setText(
        tr("Keeps %1 of yours, replaces %2, adds %3 under a new name").arg(keeps).arg(replaced).arg(both));
}

// =============================================================================
// Import data
// =============================================================================

DataImportDialog::DataImportDialog(const QString& file, const QString& userFolder, QWidget* parent,
                                     QSettings* settings)
    : QDialog(parent), m_file(file), m_folder(userFolder), m_storedSettings(settings),
      m_content(ds::openFile(file, userFolder))
{
    setObjectName(QStringLiteral("dataImportDialog"));
    setWindowTitle(tr("Import data"));

    auto* outer = new QVBoxLayout(this);
    auto* header = new QLabel(this);
    header->setObjectName(QStringLiteral("dataImportHead"));
    header->setEnabled(false);
    header->setWordWrap(true);
    // the file icon of the export before the name (S120, decision Patrik A2 a)
    auto* headerRow = new QHBoxLayout;
    if (const QIcon marker = fileKindIcon(QStringLiteral("lvdata")); !marker.isNull())
    {
        auto* icon = new QLabel(this);
        icon->setObjectName(QStringLiteral("dataImportHeadIcon"));
        icon->setPixmap(marker.pixmap(18, 18));
        headerRow->addWidget(icon);  // centered like the text beside it
    }
    headerRow->addWidget(header, 1);
    outer->addLayout(headerRow);

    auto* cancel = new QPushButton(tr("Cancel"), this);
    m_import = new QPushButton(tr("Import"), this);
    m_import->setObjectName(QStringLiteral("dataImportRun"));
    m_import->setDefault(true);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("dataImportHint"));
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_import, &QPushButton::clicked, this, [this] { importData(); });

    if (!m_content.ok)
    {
        header->setText(tr("%1\n%2").arg(QFileInfo(file).fileName(), m_content.errorText));
        m_import->setEnabled(false);
    }
    else
    {
        QString text = tr("%1 · exported with LumiViz %2").arg(QFileInfo(file).fileName(), m_content.appVersion);
        if (m_content.exported.isValid())
            text += tr(" on %1").arg(m_content.exported.toString(QStringLiteral("yyyy-MM-dd")));
        if (m_content.omitted > 0)
            text += tr("\n%1 entr(ies) do not belong to any group and are left out.").arg(m_content.omitted);
        header->setText(text);

        // --- only the areas contained in the file
        auto* gridLayout = new QGridLayout;
        gridLayout->setColumnStretch(0, 1);
        int series = 0;
        for (const ds::ImportArea& importArea : m_content.areas)
        {
            const ds::Area* range = ds::findArea(importArea.id);
            if (range == nullptr) continue;
            auto* checkBox = new QCheckBox(trTable(range->title), this);
            checkBox->setObjectName(QStringLiteral("dataImport_") + range->id);
            checkBox->setChecked(true);
            const int takenCount = importArea.takenCount();
            auto* number = new QLabel(takenCount > 0 ? tr("%1 · %2 exist").arg(importArea.files.size()).arg(takenCount)
                                                 : QString::number(importArea.files.size()),
                                    this);
            number->setEnabled(false);
            gridLayout->addWidget(checkBox, series, 0);
            gridLayout->addWidget(number, series, 1, Qt::AlignRight);
            ++series;
            m_checkBoxes[range->id] = checkBox;
            connect(checkBox, &QCheckBox::toggled, this, [this] { refresh(); });
        }
        if (m_content.hasSettings)
        {
            m_settings = new QCheckBox(tr("Settings"), this);
            m_settings->setObjectName(QStringLiteral("dataImport_settings"));
            m_settings->setToolTip(tr("Shortcuts, favorites and options from the file replace yours. "
                                      "Everything else in your settings stays."));
            auto* replaced = new QLabel(tr("replaces yours"), this);
            replaced->setEnabled(false);
            gridLayout->addWidget(m_settings, series, 0);
            gridLayout->addWidget(replaced, series, 1, Qt::AlignRight);
            connect(m_settings, &QCheckBox::toggled, this, [this] { refresh(); });
        }
        outer->addLayout(gridLayout);
        outer->addWidget(tick(this));

        // --- the rule for same names (D7 a)
        auto* prompt = new QLabel(tr("If a name already exists"), this);
        outer->addWidget(prompt);
        auto* group = new QButtonGroup(this);
        const auto rule = [&](ds::Rule r, const QString& text, const char* name) {
            auto* button = new QRadioButton(text, this);
            button->setObjectName(QLatin1String(name));
            group->addButton(button);
            outer->addWidget(button);
            m_rules[r] = button;
        };
        rule(ds::Rule::KeepMine, tr("Keep mine, skip the imported one"), "dataImportKeepMine");
        rule(ds::Rule::Replace, tr("Replace mine"), "dataImportReplace");
        rule(ds::Rule::KeepBoth, tr("Keep both, add a number to the imported name"), "dataImportKeepBoth");
        rule(ds::Rule::PerFile, tr("Let me decide for each file"), "dataImportDecide");
        m_rules[ds::Rule::KeepMine]->setChecked(true);
        outer->addWidget(tick(this));
    }

    auto* foot = new QHBoxLayout;
    foot->addWidget(m_hint, 1);
    foot->addWidget(cancel);
    foot->addWidget(m_import);
    outer->addLayout(foot);

    refresh();
}

void DataImportDialog::setOn(const QString& id, bool on)
{
    if (id == kSettingsId)
    {
        if (m_settings != nullptr) m_settings->setChecked(on);
    }
    else if (const auto match = m_checkBoxes.find(id); match != m_checkBoxes.end())
        match->second->setChecked(on);
}

bool DataImportDialog::isOn(const QString& id) const
{
    if (id == kSettingsId) return m_settings != nullptr && m_settings->isChecked();
    const auto match = m_checkBoxes.find(id);
    return match != m_checkBoxes.end() && match->second->isChecked();
}

void DataImportDialog::setRule(ds::Rule rule)
{
    if (const auto match = m_rules.find(rule); match != m_rules.end()) match->second->setChecked(true);
}

ds::Rule DataImportDialog::rule() const
{
    for (const auto& [rule, button] : m_rules)
        if (button->isChecked()) return rule;
    return ds::Rule::KeepMine;
}

int DataImportDialog::takenCount() const
{
    int number = 0;
    for (const ds::ImportArea& range : m_content.areas)
        if (isOn(range.id)) number += range.takenCount();
    return number;
}

void DataImportDialog::refresh()
{
    if (!m_content.ok)
    {
        m_hint->clear();
        return;
    }
    const int number = takenCount();
    m_hint->setText(number > 0 ? tr("%1 name(s) already exist").arg(number) : tr("No name exists yet"));
    // without a same name there is nothing to settle
    for (const auto& [rule, button] : m_rules) button->setEnabled(number > 0);
    bool anything = isOn(kSettingsId);
    for (const auto& [id, checkBox] : m_checkBoxes) anything = anything || checkBox->isChecked();
    m_import->setEnabled(anything);
}

ds::ImportResult DataImportDialog::execute()
{
    m_settingsApplied = 0;
    ds::ImportSelection choice;
    for (const ds::ImportArea& range : m_content.areas)
        if (isOn(range.id)) choice.areas << range.id;
    choice.rule = rule();
    choice.perFile = m_perFile;
    ds::ImportResult result = ds::importData(m_file, m_folder, choice);
    if (result.ok && isOn(kSettingsId))
    {
        QSettings own;
        QSettings& s = m_storedSettings != nullptr ? *m_storedSettings : own;
        m_settingsApplied = ds::writeSettings(s, m_content.settings);
    }
    return result;
}

void DataImportDialog::importData()
{
    if (rule() == ds::Rule::PerFile && takenCount() > 0)
    {
        std::vector<ds::ImportArea> selected;
        for (const ds::ImportArea& range : m_content.areas)
            if (isOn(range.id)) selected.push_back(range);
        DataPerFileDialog list(selected, this);
        if (list.exec() != QDialog::Accepted) return;  // Back: continue here
        m_perFile = list.choice();
    }
    const ds::ImportResult result = execute();
    if (!result.ok)
    {
        QMessageBox::warning(this, windowTitle(), tr("The import failed.\n%1").arg(result.errorText));
        return;
    }
    QStringList rows;
    rows << tr("%1 new file(s)").arg(result.imported);
    if (result.replaced > 0) rows << tr("%1 of yours replaced").arg(result.replaced);
    if (result.renamed > 0) rows << tr("%1 added under a new name").arg(result.renamed);
    if (result.skipped > 0) rows << tr("%1 skipped — the name exists").arg(result.skipped);
    if (result.same > 0) rows << tr("%1 already there, identical").arg(result.same);
    if (m_settingsApplied > 0) rows << tr("%1 setting(s) replaced").arg(m_settingsApplied);
    QMessageBox::information(
        this, windowTitle(),
        tr("Import finished.\n\n%1\n\nA list that is open right now shows new entries the next time it is "
           "filled; settings apply after a restart.")
            .arg(rows.join(QLatin1Char('\n'))));
    accept();
}

// =============================================================================
// From the settings panel
// =============================================================================

void showDataExport(QWidget* parent)
{
    const QString folder = ds::userFolder();
    if (folder.isEmpty())
    {
        QMessageBox::warning(parent, QObject::tr("User Data"), QObject::tr("Qt reports no writable data location."));
        return;
    }
    DataExportDialog dialog(folder, parent);
    dialog.exec();
}

void showDataImport(QWidget* parent, IEventBus* bus, int rate)
{
    const QString folder = ds::userFolder();
    if (folder.isEmpty())
    {
        QMessageBox::warning(parent, QObject::tr("User Data"), QObject::tr("Qt reports no writable data location."));
        return;
    }
    QSettings settings;
    const QString file =
        QFileDialog::getOpenFileName(parent, QObject::tr("Import data"), startFolder(settings),
                                     QObject::tr("LumiViz data (*%1);;All files (*)").arg(QLatin1String(ds::kExtension)));
    if (file.isEmpty()) return;
    settings.setValue(QLatin1String(kLastFolder), QFileInfo(file).absolutePath());
    if (lumi::package::isPackage(file))
    {
        // a package from Publish: the Import package dialog (Publish_Konzept.md P2 a, P8 a)
        showImportPackage(parent, file, bus, rate);
        return;
    }
    DataImportDialog dialog(file, folder, parent);
    if (!dialog.content().ok)
    {
        QMessageBox::warning(parent, QObject::tr("Import data"),
                             QObject::tr("%1 cannot be imported.\n%2")
                                 .arg(QDir::toNativeSeparators(file), dialog.content().errorText));
        return;
    }
    // open lists reload, caches are dropped (S125)
    if (dialog.exec() == QDialog::Accepted && bus != nullptr) bus->publish(UserDataImportedEvent{});
}

}  // namespace lumi::ui
