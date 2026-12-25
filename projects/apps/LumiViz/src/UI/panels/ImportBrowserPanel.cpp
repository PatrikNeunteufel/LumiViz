/**
 ****************************************************************************************
 * @file   ImportBrowserPanel.cpp
 * @brief  ImportBrowserPanel implementation
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 * @version 1.0.0
 ****************************************************************************************
 */

#include "UI/panels/ImportBrowserPanel.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "composer/AppConnection.hpp"  // Composer seam N8: OpenCompositionEvent (double-click on .lvcomp)
#include "UI/PresetLists.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"  // karaokeStore (S92)
#include "UI/widgets/FileList.hpp"
#include "UI/widgets/PresetTypeIcons.hpp"
#include "services/ServiceContainer.hpp"
#include "services/IEventBus.hpp"
#include "services/events/UIEvents.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QComboBox>
#include <QLabel>
#include <QStyle>
#include <QFileDialog>
#include <QFileInfo>
#include <QSettings>
#include <QCoreApplication>
#include <QMenu>
#include <QTimer>

#include <BasicLogger.h>

#include <algorithm>

namespace
{
/// Default start folder: the directory of the exe (S73).
///
/// Since S73 the bundled folder `presets/` is there (root CMakeLists,
/// POST_BUILD) — whoever resets or starts the app for the first time thus
/// sees something loadable right away. Previously `QDir::homePath()` was here, and the
/// browser opened in the user folder, where there is guaranteed to be no preset.
QString defaultStartDir()
{
    return QCoreApplication::applicationDirPath();
}
}  // namespace

// =============================================================================
// Construction
// =============================================================================

ImportBrowserPanel::ImportBrowserPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("import_browser"), tr("Effect Browser"), parent)
{
    // Restore last folder + filter before the UI reads them (settingsPrefix() is
    // valid once the base constructor has run).
    QSettings settings;
    settings.beginGroup(settingsPrefix());
    const QString lastDir = settings.value(QStringLiteral("lastDir")).toString();
    m_filter = static_cast<Filter>(std::clamp(
        settings.value(QStringLiteral("filter"), static_cast<int>(Filter::All)).toInt(),
        static_cast<int>(Filter::Avs), static_cast<int>(Filter::Favorites)));
    settings.endGroup();

    // S93 (decision Patrik 1a): the running preset belongs to the main window
    // (UI/StartPreset.hpp) — it saves it and loads it at startup. The
    // browser only MARKS what is running and remembers its own
    // folder. It does NOT change by itself to where the running preset
    // comes from; there is the button "to the active preset" for that.
    m_lastPreset = lumi::ui::PresetLists::runningChainPreset();

    QString start = lastDir;
    if (start.isEmpty() || !QDir(start).exists())
    {
        start = defaultStartDir();
    }
    m_dir = QDir(start);

    setupUI();
    setupConnections();

    // Fill the list IMMEDIATELY (S73), not only in onActivate().
    //
    // The browsing hotkey exists expressly to work without a visible panel
    // (docs/ui/Hotkey_Konzept.md §1) — but it reads the list. If the panel
    // had never been open since startup, the list was empty, and `preset.next`/
    // `preset.previous` did nothing after every restart until something had been
    // loaded in the browser once. A directory listing costs nothing.
    refresh();

    // Permanent subscription (survives onDeactivate): the Settings panel can
    // reset the remembered folder while this panel is hidden.
    if (auto* bus = eventBus())
    {
        m_resetSubscription = bus->subscribeScoped<ResetImportBrowserDirEvent>(
            [this](const ResetImportBrowserDirEvent&) { resetStoredDir(); });
        // Also PERMANENT: the hotkey should browse without this panel having to
        // have the focus or even be visible — that is exactly what
        // it is for (docs/ui/Hotkey_Konzept.md §1, stage 1).
        m_stepSubscription = bus->subscribeScoped<PresetStepEvent>(
            [this](const PresetStepEvent& e) { onPresetStep(e.delta); });
        // PERMANENT (finding Patrik S93): the running preset is reported by the
        // main window — no matter whether it came via this browser, the preset row,
        // File → Load or Save As. The browser marks it if its
        // folder shows it.
        m_runningSubscription = bus->subscribeScoped<CurrentPresetChangedEvent>(
            [this](const CurrentPresetChangedEvent& e) {
                rememberRunningPreset(QString::fromStdString(e.path));
            });
    }
}

// =============================================================================
// IPanel Implementation
// =============================================================================

int ImportBrowserPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

void ImportBrowserPanel::onActivate()
{
    subscribeToEvents();
    refresh();
}

void ImportBrowserPanel::onDeactivate()
{
    // RAII handles unsubscribe on destruction; clearing releases them now.
    m_eventSubscriptions.clear();
}

void ImportBrowserPanel::saveState()
{
    PanelBase::saveState();

    QSettings settings;
    settings.beginGroup(settingsPrefix());
    settings.setValue(QStringLiteral("lastDir"), m_dir.absolutePath());
    settings.setValue(QStringLiteral("filter"), static_cast<int>(m_filter));
    settings.endGroup();
}

void ImportBrowserPanel::restoreState()
{
    PanelBase::restoreState();
    refresh();
}

void ImportBrowserPanel::rememberRunningPreset(const QString& filePath)
{
    // Only remember and mark — it is saved, and loaded at startup, by the
    // main window (UI/StartPreset.hpp). Empty = new chain without a name: then
    // nothing is running that could be marked. The folder of the browser
    // stays where it is.
    m_lastPreset = filePath;
    updateJumpButton();
    if (m_pListWidget == nullptr) return;
    if (m_lastPreset.isEmpty())
        m_pListWidget->setCurrentRow(-1);
    else
        selectLastPresetInList();
}

bool ImportBrowserPanel::jumpToActivePreset()
{
    if (m_lastPreset.isEmpty() || !QFileInfo::exists(m_lastPreset))
    {
        setStatus(tr("No active preset to jump to"));
        return false;
    }
    const auto isSteady = [this] {
        const QListWidgetItem* item = m_pListWidget->currentItem();
        return item != nullptr && !item->isHidden() &&
               QFileInfo(item->data(Qt::UserRole).toString()) == QFileInfo(m_lastPreset);
    };
    // The view "★ Favorites" has no folder — if the active preset is not visible
    // there, go back to the folder view.
    if (m_filter == Filter::Favorites)
    {
        m_pListWidget->setCurrentRow(-1);
        selectLastPresetInList();
        if (isSteady()) return true;
        m_pFilterCombo->setCurrentIndex(static_cast<int>(Filter::All));
    }
    m_pListWidget->setCurrentRow(-1);
    navigateTo(QFileInfo(m_lastPreset).absolutePath());
    if (!isSteady())
    {
        // Type filter or search text hide it: clear both
        m_pSearchEdit->clear();
        m_pFilterCombo->setCurrentIndex(static_cast<int>(Filter::All));
        selectLastPresetInList();
    }
    return isSteady();
}

void ImportBrowserPanel::updateJumpButton()
{
    if (m_pJumpButton == nullptr) return;
    const bool present = !m_lastPreset.isEmpty();
    m_pJumpButton->setEnabled(present);
    m_pJumpButton->setToolTip(
        present ? tr("Jump to the active preset: show its folder and mark it\n%1")
                 .arg(QDir::toNativeSeparators(m_lastPreset))
           : tr("Jump to the active preset (none is running)"));
}

// =============================================================================
// Event Subscription
// =============================================================================

void ImportBrowserPanel::subscribeToEvents()
{
    auto* bus = eventBus();
    if (bus == nullptr)
    {
        BasicLogger::logWarning("ImportBrowserPanel: EventBus not available");
        return;
    }

    m_eventSubscriptions.push_back(bus->subscribeScoped<AvsImportResultEvent>(
        [this](const AvsImportResultEvent& e) {
            onImportResult(e.path, e.ok, e.noteCount);
        }));
    // S91: a star in the preset row (or here) — marking and
    // favorites view follow
    m_eventSubscriptions.push_back(bus->subscribeScoped<PresetListsChangedEvent>(
        [this](const PresetListsChangedEvent&) { refresh(); }));
}

// =============================================================================
// Navigation
// =============================================================================

void ImportBrowserPanel::navigateTo(const QString& dirPath)
{
    QDir target(dirPath);
    if (!target.exists())
    {
        setStatus(tr("Folder not found: %1").arg(dirPath));
        return;
    }
    target.makeAbsolute();
    m_dir = target;
    // Remember immediately (S93) — since the browser starts in ITS OWN folder
    // and no longer in that of the running preset, the start depends
    // on this value; not every path reaches saveState().
    {
        QSettings settings;
        settings.beginGroup(settingsPrefix());
        settings.setValue(QStringLiteral("lastDir"), m_dir.absolutePath());
        settings.endGroup();
    }
    refresh();
}

QStringList ImportBrowserPanel::currentNameFilters() const
{
    switch (m_filter)
    {
        case Filter::Avs:  return {QStringLiteral("*.avs")};
        case Filter::Milk: return {QStringLiteral("*.milk")};
        case Filter::Lvfx:
            // `*.lvcomp`: Composer seam N8 (docs/ui/Composer_Konzept.md §12.2; S100)
            return {QStringLiteral("*.lvfx"), QStringLiteral("*.lvfx2"), QStringLiteral("*.lvkar"),
                    QStringLiteral("*.lvcomp")};
        case Filter::All:  break;
        case Filter::Favorites: break;  // no folder view — refreshFavorites()
    }
    return {QStringLiteral("*.avs"), QStringLiteral("*.milk"),
            QStringLiteral("*.lvfx"), QStringLiteral("*.lvfx2"), QStringLiteral("*.lvkar"),
            QStringLiteral("*.lvcomp")};
}

int ImportBrowserPanel::entryTypeForSuffix(const QString& suffix)
{
    if (suffix.compare(QStringLiteral("milk"), Qt::CaseInsensitive) == 0) return Type_Milk;
    if (suffix.compare(QStringLiteral("lvfx"), Qt::CaseInsensitive) == 0) return Type_Lvfx;
    if (suffix.compare(QStringLiteral("lvfx2"), Qt::CaseInsensitive) == 0) return Type_Lvfx;
    if (suffix.compare(QStringLiteral("lvkar"), Qt::CaseInsensitive) == 0) return Type_Karaoke;
    if (suffix.compare(QStringLiteral("lvcomp"), Qt::CaseInsensitive) == 0) return Type_Composition;
    return Type_Avs;
}

void ImportBrowserPanel::refresh()
{
    if (m_pListWidget == nullptr) return;

    // S91: the view "★ Favorites" has no folder — path line, Up and
    // Browse are inactive there
    const bool folder = m_filter != Filter::Favorites;
    m_pPathEdit->setEnabled(folder);
    m_pUpButton->setEnabled(folder);
    m_pBrowseButton->setEnabled(folder);
    if (!folder)
    {
        refreshFavorites();
        return;
    }

    m_pListWidget->clear();
    m_pPathEdit->setText(m_dir.absolutePath());

    const QIcon dirIcon = style()->standardIcon(QStyle::SP_DirIcon);
    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);
    const QIcon upIcon = style()->standardIcon(QStyle::SP_FileDialogToParent);

    // Parent entry (unless at a filesystem root).
    // Only preset files are draggable (S84), folders and ".." are not.
    const auto notDraggable = [](QListWidgetItem* item) {
        item->setFlags(item->flags() & ~Qt::ItemIsDragEnabled);
    };
    if (!m_dir.isRoot())
    {
        auto* up = new QListWidgetItem(upIcon, QStringLiteral(".."), m_pListWidget);
        up->setData(Qt::UserRole, m_dir.absolutePath());
        up->setData(Qt::UserRole + 1, Type_Up);
        notDraggable(up);
    }

    // Sub-folders first (always shown, regardless of the preset filter).
    const QFileInfoList dirs = m_dir.entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : dirs)
    {
        auto* item = new QListWidgetItem(dirIcon, fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, Type_Dir);
        item->setToolTip(fi.absoluteFilePath());
        notDraggable(item);
    }

    // Matching preset files — format icon per extension (avs/milkdrop/lumiviz,
    // shared with the effect chain panel); fallback = generic file icon.
    const bool haveTypeIcons = !lumi::ui::presetIconDir().isEmpty();
    const QFileInfoList files = m_dir.entryInfoList(
        currentNameFilters(), QDir::Files, QDir::Name | QDir::IgnoreCase);
    int presetCount = 0;
    // S92 (decision Patrik 2a): the store of the running karaoke layer
    // (`current.lvkar`) is not a preset — it would only load into itself
    // and is blocked as a save target. Recognized by the path, not by the name.
    const QString store = MultiEffectVisualizer::karaokeStore().isEmpty()
                               ? QString()
                               : lumi::ui::PresetLists::normal(MultiEffectVisualizer::karaokeStore());
    for (const QFileInfo& fi : files)
    {
        if (!store.isEmpty() &&
            lumi::ui::PresetLists::normal(fi.absoluteFilePath())
                    .compare(store, Qt::CaseInsensitive) == 0)
            continue;
        const QIcon& icon = haveTypeIcons
                                ? lumi::ui::presetTypeIconForSuffix(fi.suffix())
                                : fileIcon;
        // S91: favorites carry a star before the name
        const int type = entryTypeForSuffix(fi.suffix());
        // a composition (Composer seam N8) is not a preset: no favorite
        const bool favorite = type != Type_Composition &&
                             lumi::ui::PresetLists::isFavorite(
                                 type == Type_Karaoke ? lumi::ui::PresetKind::Karaoke : lumi::ui::PresetKind::Chain,
                                 fi.absoluteFilePath());
        auto* item = new QListWidgetItem(
            icon, favorite ? QString::fromUtf8("★ ") + fi.fileName() : fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, type);
        item->setToolTip(fi.absoluteFilePath());
        // a composition cannot be dragged into the chain (Composer seam N8)
        if (type == Type_Composition) notDraggable(item);
        ++presetCount;
    }

    // Re-apply the current search text to the freshly built list.
    onSearchChanged(m_pSearchEdit->text());

    // Mark the running preset whenever the list is rebuilt (S73) —
    // so that it is visible what is currently showing. Mere marking, it is
    // NOT loaded: loading depends on restoreLastPreset() or on the user.
    selectLastPresetInList();

    setStatus(tr("%1 preset(s) · %2 folder(s)").arg(presetCount).arg(dirs.size()));
}

void ImportBrowserPanel::refreshFavorites()
{
    using lumi::ui::PresetKind;
    using lumi::ui::PresetLists;
    m_pListWidget->clear();
    m_pPathEdit->setText(tr("Favorites from all folders"));

    // Chain and karaoke favorites in one list, ordered by file name
    QFileInfoList files;
    for (const PresetKind kind : {PresetKind::Chain, PresetKind::Karaoke})
        for (const QString& filePath : PresetLists::favorites(kind)) files.append(QFileInfo(filePath));
    std::sort(files.begin(), files.end(), [](const QFileInfo& a, const QFileInfo& b) {
        const int c = a.fileName().compare(b.fileName(), Qt::CaseInsensitive);
        return c != 0 ? c < 0 : a.absoluteFilePath() < b.absoluteFilePath();
    });

    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);
    const bool haveTypeIcons = !lumi::ui::presetIconDir().isEmpty();
    for (const QFileInfo& fi : files)
    {
        const QIcon& icon =
            haveTypeIcons ? lumi::ui::presetTypeIconForSuffix(fi.suffix()) : fileIcon;
        auto* item = new QListWidgetItem(icon, fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, entryTypeForSuffix(fi.suffix()));
        if (fi.exists())
        {
            item->setToolTip(fi.absoluteFilePath());
        }
        else
        {
            // the file no longer exists: gray, drops out of the list when
            // opened (as in the dropdown of the preset row)
            item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
            item->setToolTip(tr("File not found: %1").arg(fi.absoluteFilePath()));
            item->setFlags(item->flags() & ~Qt::ItemIsDragEnabled);
        }
    }
    onSearchChanged(m_pSearchEdit->text());
    selectLastPresetInList();
    setStatus(tr("%1 favorite(s)").arg(files.size()));
}

bool ImportBrowserPanel::toggleFavorite(int series)
{
    using lumi::ui::PresetKind;
    using lumi::ui::PresetLists;
    if (m_pListWidget == nullptr || series < 0 || series >= m_pListWidget->count()) return false;
    const QListWidgetItem* item = m_pListWidget->item(series);
    const int type = item->data(Qt::UserRole + 1).toInt();
    if (type != Type_Avs && type != Type_Milk && type != Type_Lvfx && type != Type_Karaoke)
        return false;
    const QString filePath = item->data(Qt::UserRole).toString();
    const PresetKind kind = type == Type_Karaoke ? PresetKind::Karaoke : PresetKind::Chain;
    PresetLists::setFavorite(kind, filePath, !PresetLists::isFavorite(kind, filePath));
    // the preset rows of the panels follow; if this panel is visible,
    // the event also arrives here — otherwise rebuild the list ourselves
    bool reported = false;
    if (auto* bus = eventBus())
    {
        bus->publish(PresetListsChangedEvent{});
        reported = !m_eventSubscriptions.empty();
    }
    if (!reported) refresh();
    return true;
}

void ImportBrowserPanel::setFavoritesView(bool on)
{
    m_pFilterCombo->setCurrentIndex(static_cast<int>(on ? Filter::Favorites : Filter::All));
}

void ImportBrowserPanel::showContextMenu(const QPoint& position)
{
    using lumi::ui::PresetKind;
    using lumi::ui::PresetLists;
    const QListWidgetItem* item = m_pListWidget->itemAt(position);
    if (item == nullptr) return;
    const int type = item->data(Qt::UserRole + 1).toInt();
    if (type != Type_Avs && type != Type_Milk && type != Type_Lvfx && type != Type_Karaoke) return;
    const bool favorite = PresetLists::isFavorite(
        type == Type_Karaoke ? PresetKind::Karaoke : PresetKind::Chain,
        item->data(Qt::UserRole).toString());
    const int series = m_pListWidget->row(item);
    QMenu menu(this);
    const QAction* toggleAction =
        menu.addAction(favorite ? tr("Remove from favorites") : tr("Add to favorites"));
    if (lumi::ui::showMenu(menu, m_pListWidget->viewport()->mapToGlobal(position)) == toggleAction)
        toggleFavorite(series);
}

void ImportBrowserPanel::selectLastPresetInList()
{
    if (m_lastPreset.isEmpty() || m_pListWidget == nullptr) return;

    const QFileInfo wanted(m_lastPreset);
    for (int row = 0; row < m_pListWidget->count(); ++row)
    {
        QListWidgetItem* item = m_pListWidget->item(row);
        if (QFileInfo(item->data(Qt::UserRole).toString()) != wanted) continue;
        m_pListWidget->setCurrentRow(row);
        m_pListWidget->scrollToItem(item);
        return;
    }
}

// =============================================================================
// Slots
// =============================================================================

void ImportBrowserPanel::onItemDoubleClicked(QListWidgetItem* item)
{
    if (item == nullptr) return;
    openEntry(item->data(Qt::UserRole + 1).toInt(),
              item->data(Qt::UserRole).toString());
}

void ImportBrowserPanel::openEntry(int type, const QString& path)
{
    // S91: a favorite whose file no longer exists drops out of the list
    // (only in the view "★ Favorites" — in the folder it is not listed at all)
    if (m_filter == Filter::Favorites && type != Type_Up && type != Type_Dir &&
        !QFileInfo::exists(path))
    {
        const QString name = QFileInfo(path).fileName();
        lumi::ui::PresetLists::forget(type == Type_Karaoke ? lumi::ui::PresetKind::Karaoke
                                                              : lumi::ui::PresetKind::Chain,
                                        path);
        if (auto* bus = eventBus()) bus->publish(PresetListsChangedEvent{});
        refresh();
        setStatus(tr("Removed from favorites — file not found: %1").arg(name));
        return;
    }

    // The main window reports back what is running after loading
    // (rememberRunningPreset) — nothing is anticipated here (S93).
    switch (type)
    {
        case Type_Up:
            onUpClicked();
            return;

        case Type_Dir:
            navigateTo(path);
            return;

        case Type_Avs:
            if (auto* bus = eventBus())
            {
                bus->publish(ImportAvsPresetEvent{path.toStdString()});
            }
            return;

        case Type_Milk:
            if (auto* bus = eventBus())
            {
                bus->publish(ImportMilkPresetEvent{path.toStdString()});
            }
            return;

        case Type_Lvfx:
            if (auto* bus = eventBus())
            {
                bus->publish(LoadEffectChainEvent{path.toStdString()});
                setStatus(tr("↺ loading chain %1").arg(QFileInfo(path).fileName()));
            }
            return;

        case Type_Karaoke:  // S89: into the karaoke layer, the chain stays
            if (auto* bus = eventBus())
            {
                bus->publish(LoadKaraokePresetEvent{path.toStdString()});
                setStatus(tr("↺ loading karaoke preset %1").arg(QFileInfo(path).fileName()));
            }
            return;

        case Type_Composition:
            // Composer seam N8 (docs/ui/Composer_Konzept.md §12.2; S100): the same
            // path as File → Open Composition — with the confirmation if there is anything unsaved
            if (auto* bus = eventBus())
            {
                lumi::composer::OpenCompositionEvent openEvent;
                openEvent.path = path.toStdString();
                bus->publish(openEvent);
                setStatus(tr("↺ opening composition %1").arg(QFileInfo(path).fileName()));
            }
            return;

        default:
            return;
    }
}

// =============================================================================
// Preset-Navigation (Hotkey `preset.next` / `preset.previous`)
// =============================================================================

int ImportBrowserPanel::nextPresetRow(const QList<int>& types, int from, int delta)
{
    if (types.isEmpty() || delta == 0) return -1;
    const int step = delta > 0 ? 1 : -1;
    // From "no selection", start at the respective end, so that the first
    // key press loads something instead of doing nothing.
    int row = from;
    if (row < 0 || row >= types.size()) row = step > 0 ? -1 : types.size();
    const auto isPreset = [&](int lineText) {
        const int type = types.at(lineText);
        // Folders and ".." are skipped — stage 1 only browses the
        // presets of the ACTIVE directory, without recursion (decision 2).
        return type == Type_Avs || type == Type_Milk || type == Type_Lvfx;
    };
    for (row += step; row >= 0 && row < types.size(); row += step)
    {
        if (isPreset(row)) return row;
    }
    // Wrap around at the end (decision Patrik S60, §9.3): the first preset from the
    // other end — but not the one browsing started from.
    for (row = step > 0 ? 0 : static_cast<int>(types.size()) - 1;
         row >= 0 && row < types.size(); row += step)
    {
        if (row == from) return -1;
        if (isPreset(row)) return row;
    }
    return -1;
}

void ImportBrowserPanel::onPresetStep(int delta)
{
    if (m_pListWidget == nullptr) return;

    QList<int> types;
    types.reserve(m_pListWidget->count());
    for (int i = 0; i < m_pListWidget->count(); ++i)
    {
        types.append(m_pListWidget->item(i)->data(Qt::UserRole + 1).toInt());
    }

    const int from = m_pListWidget->currentRow();
    const int row = nextPresetRow(types, from, delta);
    BasicLogger::logDebug("ImportBrowserPanel: step " + std::to_string(delta) +
                          " from " + std::to_string(from) +
                          " -> " + std::to_string(row) + " (" +
                          std::to_string(types.size()) + " entries)");
    if (row < 0)
    {
        setStatus(m_filter == Filter::Favorites ? tr("No other favorite to step to")
                                                : tr("No other preset in this folder"));
        return;
    }
    m_pListWidget->setCurrentRow(row);
    m_pListWidget->scrollToItem(m_pListWidget->item(row));
    // The same path as a double-click — one truth for "load entry".
    onItemDoubleClicked(m_pListWidget->item(row));
    // Wrapped around (§9.3): say that it continues from the front or the back — after
    // loading, so that the loading message does not overwrite it.
    const bool wrapped = from >= 0 && from < types.size() && (delta > 0 ? row < from : row > from);
    if (wrapped)
        setStatus(delta > 0 ? tr("Back to the first preset") : tr("Back to the last preset"));
}

void ImportBrowserPanel::onUpClicked()
{
    QDir up = m_dir;
    if (up.cdUp())
    {
        navigateTo(up.absolutePath());
    }
}

void ImportBrowserPanel::onBrowseClicked()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this, tr("Choose preset folder"), m_dir.absolutePath());
    if (!dir.isEmpty())
    {
        navigateTo(dir);
    }
}

void ImportBrowserPanel::onPathEntered()
{
    navigateTo(m_pPathEdit->text().trimmed());
}

void ImportBrowserPanel::onFilterChanged(int index)
{
    m_filter = static_cast<Filter>(index);
    refresh();
}

void ImportBrowserPanel::onSearchChanged(const QString& text)
{
    for (int i = 0; i < m_pListWidget->count(); ++i)
    {
        auto* item = m_pListWidget->item(i);
        // The ".." entry stays visible so navigation is never filtered away.
        const bool isUp = item->data(Qt::UserRole + 1).toInt() == Type_Up;
        const bool matches = isUp || text.isEmpty() ||
                             item->text().contains(text, Qt::CaseInsensitive);
        item->setHidden(!matches);
    }
}

// =============================================================================
// Import feedback
// =============================================================================

void ImportBrowserPanel::onImportResult(const std::string& path, bool ok, int noteCount)
{
    const QFileInfo fi(QString::fromStdString(path));
    if (!ok)
    {
        setStatus(tr("✗ %1 — not a valid AVS preset").arg(fi.fileName()));
    }
    else if (noteCount > 0)
    {
        setStatus(tr("⚠ %1 — imported with %2 note(s)").arg(fi.fileName()).arg(noteCount));
    }
    else
    {
        setStatus(tr("✓ %1 — imported").arg(fi.fileName()));
    }
}

void ImportBrowserPanel::resetStoredDir()
{
    QSettings settings;
    settings.beginGroup(settingsPrefix());
    settings.remove(QStringLiteral("lastDir"));
    settings.endGroup();

    const QString target = defaultStartDir();
    navigateTo(target);
    setStatus(tr("Start folder reset to %1").arg(target));
    BasicLogger::logInfo("ImportBrowserPanel: stored start folder reset");
}

void ImportBrowserPanel::setStatus(const QString& text)
{
    if (m_pStatusLabel != nullptr)
    {
        m_pStatusLabel->setText(text);
    }
}

// =============================================================================
// UI Setup
// =============================================================================

void ImportBrowserPanel::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    // Navigation row: Up · path · Browse
    auto* navLayout = new QHBoxLayout();

    m_pUpButton = new QPushButton(this);
    m_pUpButton->setIcon(style()->standardIcon(QStyle::SP_FileDialogToParent));
    m_pUpButton->setToolTip(tr("Up one folder"));
    m_pUpButton->setFixedWidth(32);
    navLayout->addWidget(m_pUpButton);

    m_pPathEdit = new QLineEdit(this);
    m_pPathEdit->setPlaceholderText(tr("Folder path…"));
    navLayout->addWidget(m_pPathEdit, 1);

    m_pBrowseButton = new QPushButton(this);
    m_pBrowseButton->setIcon(style()->standardIcon(QStyle::SP_DirOpenIcon));
    m_pBrowseButton->setToolTip(tr("Choose folder…"));
    m_pBrowseButton->setFixedWidth(32);
    navLayout->addWidget(m_pBrowseButton);

    // S93 (request Patrik): the browser does not follow the running preset by
    // itself — this button changes to its folder and marks it.
    m_pJumpButton = new QPushButton(QStringLiteral("◎"), this);
    m_pJumpButton->setObjectName(QStringLiteral("effectBrowserJump"));
    m_pJumpButton->setFixedWidth(32);
    navLayout->addWidget(m_pJumpButton);
    updateJumpButton();

    mainLayout->addLayout(navLayout);

    // Filter row: kind combo · search
    auto* filterLayout = new QHBoxLayout();

    m_pFilterCombo = new QComboBox(this);
    m_pFilterCombo->addItem(tr("AVS (*.avs)"));         // Filter::Avs
    m_pFilterCombo->addItem(tr("MilkDrop (*.milk)"));   // Filter::Milk
    m_pFilterCombo->addItem(tr("LumiViz (*.lvfx)"));    // Filter::Lvfx
    m_pFilterCombo->addItem(tr("All"));                 // Filter::All
    m_pFilterCombo->addItem(tr("★ Favorites"));         // Filter::Favorites (S91)
    m_pFilterCombo->setObjectName(QStringLiteral("effectBrowserFilter"));
    m_pFilterCombo->setCurrentIndex(static_cast<int>(m_filter));
    m_pFilterCombo->setToolTip(
        tr("Which preset types to list. \"★ Favorites\" shows your favorites from all folders "
           "in one list (right-click a preset to add or remove it)."));
    filterLayout->addWidget(m_pFilterCombo);

    m_pSearchEdit = new QLineEdit(this);
    m_pSearchEdit->setPlaceholderText(tr("Filter…"));
    m_pSearchEdit->setClearButtonEnabled(true);
    filterLayout->addWidget(m_pSearchEdit, 1);

    mainLayout->addLayout(filterLayout);

    // Entry list
    // Drag presets into the Effect Chain (S84): as a file URL, there a
    // preset reference. Folders and ".." are not draggable (flags in refresh()).
    auto* list = new lumi::ui::FileList(this);
    list->pathToDrag = [](const QListWidgetItem* item) {
        const int type = item->data(Qt::UserRole + 1).toInt();
        return type == Type_Avs || type == Type_Milk || type == Type_Lvfx
                   ? item->data(Qt::UserRole).toString()
                   : QString();
    };
    m_pListWidget = list;
    m_pListWidget->setObjectName(QStringLiteral("effectBrowserListe"));
    m_pListWidget->setAlternatingRowColors(true);
    m_pListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    // S91: right-click — set / unset a favorite without loading
    m_pListWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_pListWidget, &QWidget::customContextMenuRequested, this,
            &ImportBrowserPanel::showContextMenu);
    mainLayout->addWidget(m_pListWidget, 1);

    // Status line
    m_pStatusLabel = new QLabel(this);
    m_pStatusLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pStatusLabel->setWordWrap(true);
    mainLayout->addWidget(m_pStatusLabel);
}

void ImportBrowserPanel::setupConnections()
{
    connect(m_pListWidget, &QListWidget::itemDoubleClicked,
            this, &ImportBrowserPanel::onItemDoubleClicked);
    connect(m_pUpButton, &QPushButton::clicked,
            this, &ImportBrowserPanel::onUpClicked);
    connect(m_pBrowseButton, &QPushButton::clicked,
            this, &ImportBrowserPanel::onBrowseClicked);
    connect(m_pJumpButton, &QPushButton::clicked, this,
            [this] { (void)jumpToActivePreset(); });
    connect(m_pPathEdit, &QLineEdit::returnPressed,
            this, &ImportBrowserPanel::onPathEntered);
    connect(m_pFilterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ImportBrowserPanel::onFilterChanged);
    connect(m_pSearchEdit, &QLineEdit::textChanged,
            this, &ImportBrowserPanel::onSearchChanged);
}
