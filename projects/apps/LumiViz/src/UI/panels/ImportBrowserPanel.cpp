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
#include "UI/widgets/Bedienhilfe.hpp"
#include "composer/AppAnbindung.hpp"  // Composer-Naht N8: OpenCompositionEvent (Doppelklick auf .lvcomp)
#include "UI/PresetListen.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"  // karaokeAblage (S92)
#include "UI/widgets/DateiListe.hpp"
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
/// Vorgabe-Startordner: das Verzeichnis der Exe (S73).
///
/// Dort liegt seit S73 der mitgelieferte Ordner `presets/` (Root-CMakeLists,
/// POST_BUILD) — wer zuruecksetzt oder die App zum ersten Mal startet, sieht
/// also sofort etwas Ladbares. Vorher stand hier `QDir::homePath()`, und der
/// Browser oeffnete im Benutzerordner, wo garantiert kein Preset liegt.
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
        static_cast<int>(Filter::Avs), static_cast<int>(Filter::Favoriten)));
    settings.endGroup();

    // S93 (Entscheid Patrik 1a): das laufende Preset gehoert dem Hauptfenster
    // (UI/StartPreset.hpp) — es sichert es und laedt es beim Start. Der
    // Browser MARKIERT nur noch, was laeuft, und merkt sich seinen eigenen
    // Ordner. Er wechselt NICHT von selbst dorthin, woher das laufende Preset
    // kommt; dafuer gibt es den Knopf „zum aktiven Preset".
    m_lastPreset = lumi::ui::PresetListen::laufendesKettenPreset();

    QString start = lastDir;
    if (start.isEmpty() || !QDir(start).exists())
    {
        start = defaultStartDir();
    }
    m_dir = QDir(start);

    setupUI();
    setupConnections();

    // Liste SOFORT fuellen (S73), nicht erst in onActivate().
    //
    // Der Blaettern-Hotkey ist ausdruecklich dafuer da, ohne sichtbares Panel
    // zu wirken (docs/ui/Hotkey_Konzept.md §1) — er liest aber die Liste. War
    // das Panel seit dem Start nie offen, war sie leer, und `preset.next`/
    // `preset.previous` taten nach jedem Neustart nichts, bis man einmal im
    // Browser etwas geladen hatte. Ein Verzeichnis-Listing kostet nichts.
    refresh();

    // Permanent subscription (survives onDeactivate): the Settings panel can
    // reset the remembered folder while this panel is hidden.
    if (auto* bus = eventBus())
    {
        m_resetSubscription = bus->subscribeScoped<ResetImportBrowserDirEvent>(
            [this](const ResetImportBrowserDirEvent&) { resetStoredDir(); });
        // Ebenfalls PERMANENT: der Hotkey soll blaettern, ohne dass dieses Panel
        // den Fokus oder ueberhaupt die Sichtbarkeit haben muss — genau dafuer
        // ist er da (docs/ui/Hotkey_Konzept.md §1, Stufe 1).
        m_stepSubscription = bus->subscribeScoped<PresetStepEvent>(
            [this](const PresetStepEvent& e) { onPresetStep(e.delta); });
        // PERMANENT (Befund Patrik S93): das laufende Preset meldet das
        // Hauptfenster — egal, ob es ueber diesen Browser, die Preset-Zeile,
        // File → Load oder Save As kam. Der Browser markiert es, wenn sein
        // Ordner es zeigt.
        m_laufendSubscription = bus->subscribeScoped<CurrentPresetChangedEvent>(
            [this](const CurrentPresetChangedEvent& e) {
                merkeLaufendesPreset(QString::fromStdString(e.path));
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

void ImportBrowserPanel::merkeLaufendesPreset(const QString& pfad)
{
    // Nur merken und markieren — gesichert und beim Start geladen wird es vom
    // Hauptfenster (UI/StartPreset.hpp). Leer = neue Kette ohne Namen: dann
    // laeuft nichts, was sich markieren liesse. Der Ordner des Browsers
    // bleibt, wo er ist.
    m_lastPreset = pfad;
    aktualisiereSprungKnopf();
    if (m_pListWidget == nullptr) return;
    if (m_lastPreset.isEmpty())
        m_pListWidget->setCurrentRow(-1);
    else
        selectLastPresetInList();
}

bool ImportBrowserPanel::springeZumAktivenPreset()
{
    if (m_lastPreset.isEmpty() || !QFileInfo::exists(m_lastPreset))
    {
        setStatus(tr("No active preset to jump to"));
        return false;
    }
    const auto steht = [this] {
        const QListWidgetItem* item = m_pListWidget->currentItem();
        return item != nullptr && !item->isHidden() &&
               QFileInfo(item->data(Qt::UserRole).toString()) == QFileInfo(m_lastPreset);
    };
    // Die Ansicht „★ Favorites" hat keinen Ordner — ist das aktive Preset dort
    // nicht zu sehen, zurueck in die Ordneransicht.
    if (m_filter == Filter::Favoriten)
    {
        m_pListWidget->setCurrentRow(-1);
        selectLastPresetInList();
        if (steht()) return true;
        m_pFilterCombo->setCurrentIndex(static_cast<int>(Filter::All));
    }
    m_pListWidget->setCurrentRow(-1);
    navigateTo(QFileInfo(m_lastPreset).absolutePath());
    if (!steht())
    {
        // Typfilter oder Suchtext verdecken es: beides loesen
        m_pSearchEdit->clear();
        m_pFilterCombo->setCurrentIndex(static_cast<int>(Filter::All));
        selectLastPresetInList();
    }
    return steht();
}

void ImportBrowserPanel::aktualisiereSprungKnopf()
{
    if (m_pJumpButton == nullptr) return;
    const bool da = !m_lastPreset.isEmpty();
    m_pJumpButton->setEnabled(da);
    m_pJumpButton->setToolTip(
        da ? tr("Jump to the active preset: show its folder and mark it\n%1")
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
    // S91: ein Stern in der Preset-Zeile (oder hier) — Markierung und
    // Favoriten-Ansicht ziehen nach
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
    // Sofort merken (S93) — seit der Browser beim Start in SEINEM Ordner
    // beginnt und nicht mehr in dem des laufenden Presets, haengt der Start
    // an diesem Wert; saveState() erreicht nicht jeder Weg.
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
            // `*.lvcomp`: Composer-Naht N8 (docs/ui/Composer_Konzept.md §12.2; S100)
            return {QStringLiteral("*.lvfx"), QStringLiteral("*.lvfx2"), QStringLiteral("*.lvkar"),
                    QStringLiteral("*.lvcomp")};
        case Filter::All:  break;
        case Filter::Favoriten: break;  // keine Ordneransicht — refreshFavoriten()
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
    if (suffix.compare(QStringLiteral("lvcomp"), Qt::CaseInsensitive) == 0) return Type_Komposition;
    return Type_Avs;
}

void ImportBrowserPanel::refresh()
{
    if (m_pListWidget == nullptr) return;

    // S91: die Ansicht „★ Favorites" hat keinen Ordner — Pfadzeile, Up und
    // Browse ruhen dort
    const bool ordner = m_filter != Filter::Favoriten;
    m_pPathEdit->setEnabled(ordner);
    m_pUpButton->setEnabled(ordner);
    m_pBrowseButton->setEnabled(ordner);
    if (!ordner)
    {
        refreshFavoriten();
        return;
    }

    m_pListWidget->clear();
    m_pPathEdit->setText(m_dir.absolutePath());

    const QIcon dirIcon = style()->standardIcon(QStyle::SP_DirIcon);
    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);
    const QIcon upIcon = style()->standardIcon(QStyle::SP_FileDialogToParent);

    // Parent entry (unless at a filesystem root).
    // Nur Preset-Dateien sind ziehbar (S84), Ordner und ".." nicht.
    const auto nichtZiehbar = [](QListWidgetItem* item) {
        item->setFlags(item->flags() & ~Qt::ItemIsDragEnabled);
    };
    if (!m_dir.isRoot())
    {
        auto* up = new QListWidgetItem(upIcon, QStringLiteral(".."), m_pListWidget);
        up->setData(Qt::UserRole, m_dir.absolutePath());
        up->setData(Qt::UserRole + 1, Type_Up);
        nichtZiehbar(up);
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
        nichtZiehbar(item);
    }

    // Matching preset files — Format-Icon je Endung (avs/milkdrop/lumiviz,
    // geteilt mit dem Effect-Chain-Panel); Fallback = generisches Datei-Icon.
    const bool haveTypeIcons = !lumi::ui::presetIconDir().isEmpty();
    const QFileInfoList files = m_dir.entryInfoList(
        currentNameFilters(), QDir::Files, QDir::Name | QDir::IgnoreCase);
    int presetCount = 0;
    // S92 (Entscheid Patrik 2a): die Ablage der laufenden Karaoke-Ebene
    // (`current.lvkar`) ist kein Preset — sie laedt sich nur in sich selbst
    // und ist als Speicherziel gesperrt. Erkannt am Pfad, nicht am Namen.
    const QString ablage = MultiEffectVisualizer::karaokeAblage().isEmpty()
                               ? QString()
                               : lumi::ui::PresetListen::normal(MultiEffectVisualizer::karaokeAblage());
    for (const QFileInfo& fi : files)
    {
        if (!ablage.isEmpty() &&
            lumi::ui::PresetListen::normal(fi.absoluteFilePath())
                    .compare(ablage, Qt::CaseInsensitive) == 0)
            continue;
        const QIcon& icon = haveTypeIcons
                                ? lumi::ui::presetTypeIconForSuffix(fi.suffix())
                                : fileIcon;
        // S91: Favoriten tragen einen Stern vor dem Namen
        const int type = entryTypeForSuffix(fi.suffix());
        // eine Komposition (Composer-Naht N8) ist kein Preset: kein Favorit
        const bool favorit = type != Type_Komposition &&
                             lumi::ui::PresetListen::istFavorit(
                                 type == Type_Karaoke ? lumi::ui::PresetArt::Karaoke : lumi::ui::PresetArt::Kette,
                                 fi.absoluteFilePath());
        auto* item = new QListWidgetItem(
            icon, favorit ? QString::fromUtf8("★ ") + fi.fileName() : fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, fi.absoluteFilePath());
        item->setData(Qt::UserRole + 1, type);
        item->setToolTip(fi.absoluteFilePath());
        // eine Komposition laesst sich nicht in die Kette ziehen (Composer-Naht N8)
        if (type == Type_Komposition) nichtZiehbar(item);
        ++presetCount;
    }

    // Re-apply the current search text to the freshly built list.
    onSearchChanged(m_pSearchEdit->text());

    // Das laufende Preset markieren, sooft die Liste neu entsteht (S73) —
    // damit sichtbar ist, was gerade zu sehen ist. Reines Markieren, es wird
    // NICHT geladen: das Laden haengt an restoreLastPreset() bzw. am Nutzer.
    selectLastPresetInList();

    setStatus(tr("%1 preset(s) · %2 folder(s)").arg(presetCount).arg(dirs.size()));
}

void ImportBrowserPanel::refreshFavoriten()
{
    using lumi::ui::PresetArt;
    using lumi::ui::PresetListen;
    m_pListWidget->clear();
    m_pPathEdit->setText(tr("Favorites from all folders"));

    // Ketten- und Karaoke-Favoriten in einer Liste, nach Dateiname geordnet
    QFileInfoList dateien;
    for (const PresetArt art : {PresetArt::Kette, PresetArt::Karaoke})
        for (const QString& pfad : PresetListen::favoriten(art)) dateien.append(QFileInfo(pfad));
    std::sort(dateien.begin(), dateien.end(), [](const QFileInfo& a, const QFileInfo& b) {
        const int c = a.fileName().compare(b.fileName(), Qt::CaseInsensitive);
        return c != 0 ? c < 0 : a.absoluteFilePath() < b.absoluteFilePath();
    });

    const QIcon fileIcon = style()->standardIcon(QStyle::SP_FileIcon);
    const bool haveTypeIcons = !lumi::ui::presetIconDir().isEmpty();
    for (const QFileInfo& fi : dateien)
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
            // die Datei gibt es nicht mehr: grau, faellt beim Oeffnen aus der
            // Liste (wie im Dropdown der Preset-Zeile)
            item->setForeground(palette().color(QPalette::Disabled, QPalette::Text));
            item->setToolTip(tr("File not found: %1").arg(fi.absoluteFilePath()));
            item->setFlags(item->flags() & ~Qt::ItemIsDragEnabled);
        }
    }
    onSearchChanged(m_pSearchEdit->text());
    selectLastPresetInList();
    setStatus(tr("%1 favorite(s)").arg(dateien.size()));
}

bool ImportBrowserPanel::schalteFavorit(int reihe)
{
    using lumi::ui::PresetArt;
    using lumi::ui::PresetListen;
    if (m_pListWidget == nullptr || reihe < 0 || reihe >= m_pListWidget->count()) return false;
    const QListWidgetItem* item = m_pListWidget->item(reihe);
    const int type = item->data(Qt::UserRole + 1).toInt();
    if (type != Type_Avs && type != Type_Milk && type != Type_Lvfx && type != Type_Karaoke)
        return false;
    const QString pfad = item->data(Qt::UserRole).toString();
    const PresetArt art = type == Type_Karaoke ? PresetArt::Karaoke : PresetArt::Kette;
    PresetListen::setzeFavorit(art, pfad, !PresetListen::istFavorit(art, pfad));
    // die Preset-Zeilen der Panels ziehen nach; ist dieses Panel sichtbar,
    // kommt das Ereignis auch hier an — sonst die Liste selbst neu aufbauen
    bool gemeldet = false;
    if (auto* bus = eventBus())
    {
        bus->publish(PresetListsChangedEvent{});
        gemeldet = !m_eventSubscriptions.empty();
    }
    if (!gemeldet) refresh();
    return true;
}

void ImportBrowserPanel::setFavoritenAnsicht(bool an)
{
    m_pFilterCombo->setCurrentIndex(static_cast<int>(an ? Filter::Favoriten : Filter::All));
}

void ImportBrowserPanel::zeigeKontextMenue(const QPoint& stelle)
{
    using lumi::ui::PresetArt;
    using lumi::ui::PresetListen;
    const QListWidgetItem* item = m_pListWidget->itemAt(stelle);
    if (item == nullptr) return;
    const int type = item->data(Qt::UserRole + 1).toInt();
    if (type != Type_Avs && type != Type_Milk && type != Type_Lvfx && type != Type_Karaoke) return;
    const bool favorit = PresetListen::istFavorit(
        type == Type_Karaoke ? PresetArt::Karaoke : PresetArt::Kette,
        item->data(Qt::UserRole).toString());
    const int reihe = m_pListWidget->row(item);
    QMenu menue(this);
    const QAction* schalten =
        menue.addAction(favorit ? tr("Remove from favorites") : tr("Add to favorites"));
    if (lumi::ui::zeigeMenue(menue, m_pListWidget->viewport()->mapToGlobal(stelle)) == schalten)
        schalteFavorit(reihe);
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
    // S91: ein Favorit, dessen Datei es nicht mehr gibt, faellt aus der Liste
    // (nur in der Ansicht „★ Favorites" — im Ordner steht er gar nicht)
    if (m_filter == Filter::Favoriten && type != Type_Up && type != Type_Dir &&
        !QFileInfo::exists(path))
    {
        const QString name = QFileInfo(path).fileName();
        lumi::ui::PresetListen::vergiss(type == Type_Karaoke ? lumi::ui::PresetArt::Karaoke
                                                              : lumi::ui::PresetArt::Kette,
                                        path);
        if (auto* bus = eventBus()) bus->publish(PresetListsChangedEvent{});
        refresh();
        setStatus(tr("Removed from favorites — file not found: %1").arg(name));
        return;
    }

    // Was laeuft, meldet das Hauptfenster nach dem Laden zurueck
    // (merkeLaufendesPreset) — hier wird nichts vorweggenommen (S93).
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

        case Type_Karaoke:  // S89: in die Karaoke-Ebene, die Kette bleibt
            if (auto* bus = eventBus())
            {
                bus->publish(LoadKaraokePresetEvent{path.toStdString()});
                setStatus(tr("↺ loading karaoke preset %1").arg(QFileInfo(path).fileName()));
            }
            return;

        case Type_Komposition:
            // Composer-Naht N8 (docs/ui/Composer_Konzept.md §12.2; S100): derselbe
            // Weg wie File → Open Composition — mit der Rueckfrage bei Ungespeichertem
            if (auto* bus = eventBus())
            {
                lumi::composer::OpenCompositionEvent oeffnen;
                oeffnen.path = path.toStdString();
                bus->publish(oeffnen);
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
    // Von "keine Auswahl" aus am jeweiligen Ende beginnen, damit der erste
    // Tastendruck etwas laedt statt ins Leere zu laufen.
    int row = from;
    if (row < 0 || row >= types.size()) row = step > 0 ? -1 : types.size();
    const auto istPreset = [&](int zeile) {
        const int type = types.at(zeile);
        // Ordner und ".." werden uebersprungen — Stufe 1 blaettert nur ueber die
        // Presets des AKTIVEN Verzeichnisses, ohne Rekursion (Entscheid 2).
        return type == Type_Avs || type == Type_Milk || type == Type_Lvfx;
    };
    for (row += step; row >= 0 && row < types.size(); row += step)
    {
        if (istPreset(row)) return row;
    }
    // Am Ende umlaufen (Entscheid Patrik S60, §9.3): vom anderen Ende her das
    // erste Preset — aber nicht das, von dem aus geblaettert wurde.
    for (row = step > 0 ? 0 : static_cast<int>(types.size()) - 1;
         row >= 0 && row < types.size(); row += step)
    {
        if (row == from) return -1;
        if (istPreset(row)) return row;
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
        setStatus(m_filter == Filter::Favoriten ? tr("No other favorite to step to")
                                                : tr("No other preset in this folder"));
        return;
    }
    m_pListWidget->setCurrentRow(row);
    m_pListWidget->scrollToItem(m_pListWidget->item(row));
    // Derselbe Weg wie ein Doppelklick — eine Wahrheit fuer "Eintrag laden".
    onItemDoubleClicked(m_pListWidget->item(row));
    // Umgelaufen (§9.3): sagen, dass es von vorn bzw. hinten weitergeht — nach
    // dem Laden, damit die Meldung des Ladens sie nicht ueberschreibt.
    const bool umgelaufen = from >= 0 && from < types.size() && (delta > 0 ? row < from : row > from);
    if (umgelaufen)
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

    // S93 (Wunsch Patrik): der Browser folgt dem laufenden Preset nicht von
    // selbst — dieser Knopf wechselt in dessen Ordner und markiert es.
    m_pJumpButton = new QPushButton(QStringLiteral("◎"), this);
    m_pJumpButton->setObjectName(QStringLiteral("effectBrowserJump"));
    m_pJumpButton->setFixedWidth(32);
    navLayout->addWidget(m_pJumpButton);
    aktualisiereSprungKnopf();

    mainLayout->addLayout(navLayout);

    // Filter row: kind combo · search
    auto* filterLayout = new QHBoxLayout();

    m_pFilterCombo = new QComboBox(this);
    m_pFilterCombo->addItem(tr("AVS (*.avs)"));         // Filter::Avs
    m_pFilterCombo->addItem(tr("MilkDrop (*.milk)"));   // Filter::Milk
    m_pFilterCombo->addItem(tr("LumiViz (*.lvfx)"));    // Filter::Lvfx
    m_pFilterCombo->addItem(tr("All"));                 // Filter::All
    m_pFilterCombo->addItem(tr("★ Favorites"));         // Filter::Favoriten (S91)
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
    // Presets in die Effect Chain ziehen (S84): als Datei-URL, dort ein
    // Presetverweis. Ordner und ".." sind nicht ziehbar (Flags in refresh()).
    auto* liste = new lumi::ui::DateiListe(this);
    liste->pfadZumZiehen = [](const QListWidgetItem* item) {
        const int type = item->data(Qt::UserRole + 1).toInt();
        return type == Type_Avs || type == Type_Milk || type == Type_Lvfx
                   ? item->data(Qt::UserRole).toString()
                   : QString();
    };
    m_pListWidget = liste;
    m_pListWidget->setObjectName(QStringLiteral("effectBrowserListe"));
    m_pListWidget->setAlternatingRowColors(true);
    m_pListWidget->setSelectionMode(QAbstractItemView::SingleSelection);
    // S91: Rechtsklick — Favorit setzen / nehmen, ohne zu laden
    m_pListWidget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_pListWidget, &QWidget::customContextMenuRequested, this,
            &ImportBrowserPanel::zeigeKontextMenue);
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
            [this] { (void)springeZumAktivenPreset(); });
    connect(m_pPathEdit, &QLineEdit::returnPressed,
            this, &ImportBrowserPanel::onPathEntered);
    connect(m_pFilterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ImportBrowserPanel::onFilterChanged);
    connect(m_pSearchEdit, &QLineEdit::textChanged,
            this, &ImportBrowserPanel::onSearchChanged);
}
