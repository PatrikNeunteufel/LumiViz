/**
 ****************************************************************************************
 * @file   PlaylistPanel.cpp
 * @brief  PlaylistPanel implementation with full playlist integration
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.1.0
 ****************************************************************************************
 */

#include "UI/panels/PlaylistPanel.hpp"
#include "services/ServiceContainer.hpp"
#include "services/IEventBus.hpp"
#include "audio/IPlaylist.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/AudioEvents.hpp"
#include "audio/IAudioEngine.hpp"  // Dauer je Titel (S87)
#include "UI/widgets/AudioFiles.hpp"

#include <QApplication>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QLineEdit>
#include <QStyle>
#include <QFileDialog>
#include <QFileInfo>
#include <QFile>
#include <QTextStream>

#include <BasicLogger.h>

#include <algorithm>
#include <functional>
#include <numeric>

namespace
{

/**
 * Zeichnet die Zeile wie gewohnt und setzt die Dauer des Titels rechts daneben
 * (S87). Der Text des Eintrags bleibt der Dateiname — Suche, Drag und Tests
 * sehen keine Aenderung; die Dauer liegt unter `PlaylistPanel::kDauerRolle`.
 */
class DurationDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    /// Die Zeile ist so breit wie die Liste, nicht wie ihr laengster Name —
    /// sonst stuende die Dauer rechts ausserhalb des Sichtbaren (Befund
    /// Patrik S87). Der Name wird gekuerzt, die Dauer bleibt am rechten Rand.
    [[nodiscard]] QSize sizeHint(const QStyleOptionViewItem& option,
                                 const QModelIndex& index) const override
    {
        return {1, QStyledItemDelegate::sizeHint(option, index).height()};
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);
        const QString duration =
            PlaylistPanel::durationText(index.data(PlaylistPanel::kDurationRole).toInt());
        const QStyle* style = opt.widget != nullptr ? opt.widget->style() : QApplication::style();
        if (duration.isEmpty())
        {
            style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);
            return;
        }
        // Hintergrund ueber die ganze Zeile, der Name davor in der verkuerzten
        const int width = opt.fontMetrics.horizontalAdvance(duration) + 14;
        QStyleOptionViewItem reason = opt;
        reason.text.clear();
        style->drawControl(QStyle::CE_ItemViewItem, &reason, painter, opt.widget);
        QStyleOptionViewItem name = opt;
        name.rect.adjust(0, 0, -width, 0);
        name.backgroundBrush = Qt::NoBrush;
        painter->save();
        painter->setFont(opt.font);  // der laufende Titel steht fett
        style->drawItemText(painter,
                            name.rect.adjusted(4, 0, 0, 0),
                            Qt::AlignLeft | Qt::AlignVCenter, opt.palette, true,
                            opt.fontMetrics.elidedText(opt.text, Qt::ElideRight,
                                                       name.rect.width() - 4),
                            (opt.state & QStyle::State_Selected) != 0 ? QPalette::HighlightedText
                                                                     : QPalette::Text);
        QColor color = opt.palette.color((opt.state & QStyle::State_Selected) != 0
                                             ? QPalette::HighlightedText
                                             : QPalette::Text);
        color.setAlpha(170);  // zurueckgenommen: der Name ist die Hauptsache
        painter->setPen(color);
        painter->drawText(opt.rect.adjusted(0, 0, -6, 0), Qt::AlignRight | Qt::AlignVCenter, duration);
        painter->restore();
    }
};

/**
 * Liste der Playlist mit eigener Drag-&-Drop-Behandlung (S84).
 *
 * Vorher `InternalMove`: Qt sortierte nur die ANZEIGE um, der Playlist-Dienst
 * erfuhr davon nichts — danach spielte ein Doppelklick den Titel, der im Dienst
 * an dieser Zeile stand, also einen anderen. Jetzt gilt wie im Kettenbaum: der
 * Dienst ordnet, die Liste wird aus ihm neu aufgebaut (PlaylistChangedEvent).
 *
 * Gezogen wird als Datei-URL + Zeilennummern (`kPlaylistZeilenMime`), die
 * Form, die Player, Visualisierung und spaeter die Timeline annehmen.
 */
class PlaylistListWidget : public QListWidget
{
public:
    using QListWidget::QListWidget;

    std::function<QStringList(const QMimeData*)> audioFrom;  ///< Audiodateien eines Drags
    std::function<void(const QList<int>& rows, int target)> onRowsDrop;
    std::function<void(const QStringList& files, int target)> onFileDrop;

protected:
    [[nodiscard]] QStringList mimeTypes() const override
    {
        return {QStringLiteral("text/uri-list"),
                QString::fromUtf8(lumi::ui::kPlaylistRowsMime)};
    }

    [[nodiscard]] QMimeData* mimeData(const QList<QListWidgetItem*>& items) const override
    {
        QList<int> rows;
        for (const QListWidgetItem* item : items) rows.append(row(item));
        std::sort(rows.begin(), rows.end());
        QStringList paths;
        QByteArray list;
        for (int z : rows)
        {
            paths.append(item(z)->data(Qt::UserRole).toString());
            if (!list.isEmpty()) list += ',';
            list += QByteArray::number(z);
        }
        QMimeData* data = lumi::ui::fileMime(paths);
        if (data != nullptr)
            data->setData(QString::fromUtf8(lumi::ui::kPlaylistRowsMime), list);
        return data;
    }

    [[nodiscard]] Qt::DropActions supportedDropActions() const override
    {
        return Qt::CopyAction | Qt::MoveAction;
    }

    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (!accepts(event)) { event->ignore(); return; }
        QListWidget::dragEnterEvent(event);
    }

    void dragMoveEvent(QDragMoveEvent* event) override
    {
        if (!accepts(event)) { event->ignore(); return; }
        QListWidget::dragMoveEvent(event);  // setzt den Einfuege-Indikator
        if (event->isAccepted())
            event->setDropAction(event->source() == this ? Qt::MoveAction : Qt::CopyAction);
    }

    void dropEvent(QDropEvent* event) override
    {
        if (!accepts(event)) { event->ignore(); return; }
        const int target = targetRow(event->position().toPoint());
        if (event->source() == this)
        {
            const QList<int> rows = lumi::ui::playlistRows(event->mimeData());
            if (onRowsDrop && !rows.isEmpty()) onRowsDrop(rows, target);
        }
        else if (onFileDrop && audioFrom)
        {
            const QStringList files = audioFrom(event->mimeData());
            if (!files.isEmpty()) onFileDrop(files, target);
        }
        // Wie im Kettenbaum: nie selbst verschieben (die Liste entsteht aus dem
        // Dienst neu), und IgnoreAction, damit startDrag keine Zeilen loescht.
        event->setDropAction(Qt::IgnoreAction);
        event->accept();
    }

private:
    [[nodiscard]] bool accepts(const QDropEvent* event) const
    {
        if (event->source() == this) return true;
        return audioFrom && !audioFrom(event->mimeData()).isEmpty();
    }

    /// Einfuegestelle = Zeile, VOR der eingefuegt wird (count() = ans Ende).
    [[nodiscard]] int targetRow(QPoint pos) const
    {
        const QListWidgetItem* item = itemAt(pos);
        if (item == nullptr) return count();
        const int rowIndex = row(item);
        return dropIndicatorPosition() == QAbstractItemView::AboveItem ? rowIndex : rowIndex + 1;
    }
};

}  // namespace

std::vector<int> PlaylistPanel::newOrder(int count, const QList<int>& rows, int target)
{
    std::vector<int> rest;
    std::vector<int> dragged;
    for (int i = 0; i < count; ++i)
        (rows.contains(i) ? dragged : rest).push_back(i);
    // Einfuegestelle in der Liste OHNE die gezogenen Zeilen
    int position = 0;
    for (int i = 0; i < std::min(target, count); ++i)
        if (!rows.contains(i)) ++position;
    rest.insert(rest.begin() + position, dragged.begin(), dragged.end());
    return rest;
}

// =============================================================================
// Construction
// =============================================================================

PlaylistPanel::PlaylistPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("playlist"), tr("Playlist"), parent)
{
    setupUI();
    setupConnections();
}

// =============================================================================
// IPanel Implementation
// =============================================================================

int PlaylistPanel::preferredArea() const
{
    return Qt::RightDockWidgetArea;
}

// =============================================================================
// Lifecycle
// =============================================================================

void PlaylistPanel::onActivate()
{
    subscribeToEvents();
    refreshPlaylist();
    
    // Sync with player state
    if (auto* player = services().tryResolve<IAudioPlayer>())
    {
        highlightCurrentTrack(player->playlistIndex());
        
        // Sync shuffle/loop state
        m_shuffleEnabled = player->shuffle();
        m_loopEnabled = (player->repeatMode() == IAudioPlayer::RepeatMode::All);
        updateShuffleButton(m_shuffleEnabled);
        updateLoopButton(m_loopEnabled);
    }
}

void PlaylistPanel::onDeactivate()
{
    unsubscribeFromEvents();
}

void PlaylistPanel::saveState()
{
    PanelBase::saveState();
    // Playlist is saved by the Playlist service itself
}

void PlaylistPanel::restoreState()
{
    PanelBase::restoreState();
    refreshPlaylist();
}

// =============================================================================
// Event Subscription
// =============================================================================

void PlaylistPanel::subscribeToEvents()
{
    auto* eventBus = services().tryResolve<IEventBus>();
    if (eventBus == nullptr)
    {
        BasicLogger::logWarning("PlaylistPanel: EventBus not available");
        return;
    }
    
    // Playlist content changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<PlaylistChangedEvent>(
        [this](const PlaylistChangedEvent& /*e*/) {
            onPlaylistChanged();
        }));

    // Current track index changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<PlaylistIndexChangedEvent>(
        [this](const PlaylistIndexChangedEvent& e) {
            onPlaylistIndexChanged(e.currentIndex, e.previousIndex);
        }));

    // Playback mode (shuffle/loop) changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<PlaybackModeChangedEvent>(
        [this](const PlaybackModeChangedEvent& e) {
            onPlaybackModeChanged(e.shuffle, e.repeatMode);
        }));

    BasicLogger::logDebug("PlaylistPanel: Subscribed to playlist events");
}

void PlaylistPanel::unsubscribeFromEvents()
{
    // RAII handles unsubscribe on destruction; clearing releases them now.
    m_eventSubscriptions.clear();
}

// =============================================================================
// Slots
// =============================================================================

void PlaylistPanel::onAddClicked()
{
    QStringList files = QFileDialog::getOpenFileNames(
        this,
        tr("Add Audio Files"),
        QString(),
        tr("Audio Files (*.mp3 *.wav *.flac *.ogg *.m4a);;All Files (*)")
    );

    if (files.isEmpty())
    {
        return;
    }
    
    auto* playlist = services().tryResolve<IPlaylist>();
    if (playlist == nullptr)
    {
        // Fallback: Just add to UI (will be lost)
        for (const QString& file : files)
        {
            QFileInfo fi(file);
            m_pListWidget->addItem(fi.fileName());
        }
        return;
    }
    
    // Add to playlist service
    for (const QString& file : files)
    {
        playlist->addTrack(file);
    }
    
    BasicLogger::logInfo("PlaylistPanel: Added " + std::to_string(files.size()) + " files");
}

void PlaylistPanel::onRemoveClicked()
{
    QList<QListWidgetItem*> selectedItems = m_pListWidget->selectedItems();
    if (selectedItems.isEmpty())
    {
        return;
    }
    
    // Get indices and sort descending (remove from back to front to keep indices valid)
    QList<int> indices;
    for (auto* item : selectedItems)
    {
        indices.append(m_pListWidget->row(item));
    }
    std::sort(indices.begin(), indices.end(), std::greater<int>());
    
    auto* playlist = services().tryResolve<IPlaylist>();
    if (playlist != nullptr)
    {
        for (int idx : indices)
        {
            playlist->removeTrack(idx);
        }
    }
    else
    {
        // Fallback: Just remove from UI
        for (int idx : indices)
        {
            delete m_pListWidget->takeItem(idx);
        }
    }
}

void PlaylistPanel::onClearClicked()
{
    auto* playlist = services().tryResolve<IPlaylist>();
    if (playlist != nullptr)
    {
        playlist->clear();
    }
    else
    {
        m_pListWidget->clear();
    }
}

void PlaylistPanel::onItemDoubleClicked(QListWidgetItem* item)
{
    if (item == nullptr)
    {
        return;
    }
    
    int index = m_pListWidget->row(item);
    
    // Play this track
    auto* player = services().tryResolve<IAudioPlayer>();
    if (player != nullptr)
    {
        player->playIndex(index);
    }
}

void PlaylistPanel::moveRows(IPlaylist& playlist, const QList<int>& rows, int target)
{
    const std::vector<int> expectedOrder = newOrder(playlist.count(), rows, target);
    // Stelle fuer Stelle herstellen: vorne ist nach Schritt i alles fertig,
    // der gesuchte Titel liegt also immer HINTER i.
    std::vector<int> actual(expectedOrder.size());
    std::iota(actual.begin(), actual.end(), 0);
    for (int i = 0; i < static_cast<int>(expectedOrder.size()); ++i)
    {
        const auto it = std::find(actual.begin() + i, actual.end(), expectedOrder[static_cast<size_t>(i)]);
        const int from = static_cast<int>(it - actual.begin());
        if (from == i) continue;
        playlist.moveTrack(from, i);
        const int title = *it;
        actual.erase(it);
        actual.insert(actual.begin() + i, title);
    }
}

void PlaylistPanel::onSearchChanged(const QString& text)
{
    for (int i = 0; i < m_pListWidget->count(); ++i)
    {
        auto* item = m_pListWidget->item(i);
        bool matches = text.isEmpty() || 
                       item->text().contains(text, Qt::CaseInsensitive);
        item->setHidden(!matches);
    }
}

void PlaylistPanel::onSelectionChanged()
{
    // Enable/disable remove button based on selection
    bool hasSelection = !m_pListWidget->selectedItems().isEmpty();
    m_pRemoveButton->setEnabled(hasSelection);
}

void PlaylistPanel::onShuffleClicked()
{
    auto* player = services().tryResolve<IAudioPlayer>();
    if (player == nullptr)
    {
        return;
    }
    
    m_shuffleEnabled = !m_shuffleEnabled;
    player->setShuffle(m_shuffleEnabled);
    updateShuffleButton(m_shuffleEnabled);
    
    BasicLogger::logDebug("PlaylistPanel: Shuffle " + 
                          std::string(m_shuffleEnabled ? "enabled" : "disabled"));
}

void PlaylistPanel::onLoopClicked()
{
    auto* player = services().tryResolve<IAudioPlayer>();
    if (player == nullptr)
    {
        return;
    }
    
    m_loopEnabled = !m_loopEnabled;
    player->setRepeatMode(m_loopEnabled ? IAudioPlayer::RepeatMode::All 
                                        : IAudioPlayer::RepeatMode::None);
    updateLoopButton(m_loopEnabled);
    
    BasicLogger::logDebug("PlaylistPanel: Loop " + 
                          std::string(m_loopEnabled ? "enabled" : "disabled"));
}

void PlaylistPanel::onSaveClicked()
{
    auto* playlist = services().tryResolve<IPlaylist>();
    if (playlist == nullptr || playlist->isEmpty())
    {
        return;
    }
    
    QString filePath = QFileDialog::getSaveFileName(
        this,
        tr("Save Playlist"),
        QString(),
        tr("M3U Playlist (*.m3u);;All Files (*)")
    );
    
    if (filePath.isEmpty())
    {
        return;
    }
    
    // Ensure .m3u extension
    if (!filePath.endsWith(".m3u", Qt::CaseInsensitive))
    {
        filePath += ".m3u";
    }
    
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        BasicLogger::logError("Failed to save playlist: " + filePath.toStdString());
        return;
    }
    
    QTextStream out(&file);
    out << "#EXTM3U\n";
    
    for (int i = 0; i < playlist->count(); ++i)
    {
        QString trackPath = playlist->filePathAt(i);
        out << trackPath << "\n";
    }
    
    file.close();
    BasicLogger::logInfo("Playlist saved: " + filePath.toStdString() + 
                         " (" + std::to_string(playlist->count()) + " tracks)");
}

void PlaylistPanel::onLoadClicked()
{
    QString filePath = QFileDialog::getOpenFileName(
        this,
        tr("Load Playlist"),
        QString(),
        tr("Playlist Files (*.m3u *.m3u8 *.pls);;All Files (*)")
    );
    
    if (filePath.isEmpty())
    {
        return;
    }
    
    auto* playlist = services().tryResolve<IPlaylist>();
    if (playlist == nullptr)
    {
        return;
    }
    
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        BasicLogger::logError("Failed to load playlist: " + filePath.toStdString());
        return;
    }
    
    // Clear current playlist
    playlist->clear();
    
    QTextStream in(&file);
    QFileInfo playlistFileInfo(filePath);
    QString playlistDir = playlistFileInfo.absolutePath();
    int addedCount = 0;
    
    while (!in.atEnd())
    {
        QString line = in.readLine().trimmed();
        
        // Skip empty lines and comments
        if (line.isEmpty() || line.startsWith('#'))
        {
            continue;
        }
        
        // Handle relative paths
        QString trackPath = line;
        if (!QFileInfo(trackPath).isAbsolute())
        {
            trackPath = playlistDir + "/" + line;
        }
        
        // Check if file exists
        if (QFile::exists(trackPath))
        {
            playlist->addTrack(trackPath);
            addedCount++;
        }
        else
        {
            BasicLogger::logWarning("Playlist track not found: " + trackPath.toStdString());
        }
    }
    
    file.close();
    BasicLogger::logInfo("Playlist loaded: " + filePath.toStdString() + 
                         " (" + std::to_string(addedCount) + " tracks)");
}

// =============================================================================
// Event Handlers
// =============================================================================

void PlaylistPanel::onPlaylistChanged()
{
    refreshPlaylist();
}

void PlaylistPanel::onPlaylistIndexChanged(int newIndex, int /*oldIndex*/)
{
    highlightCurrentTrack(newIndex);
}

void PlaylistPanel::onPlaybackModeChanged(bool shuffle, int repeatMode)
{
    m_shuffleEnabled = shuffle;
    m_loopEnabled = (repeatMode == 2);  // 2 = RepeatMode::All (playlist loop)
    updateShuffleButton(shuffle);
    updateLoopButton(m_loopEnabled);
}

void PlaylistPanel::updateShuffleButton(bool enabled)
{
    if (m_pShuffleButton == nullptr)
    {
        return;
    }
    
    m_pShuffleButton->setChecked(enabled);
    
    // Visual feedback - change style when active
    if (enabled)
    {
        m_pShuffleButton->setStyleSheet(
            "QPushButton { background-color: #4a6fa5; border: 1px solid #6a8fc5; }");
    }
    else
    {
        m_pShuffleButton->setStyleSheet("");
    }
}

void PlaylistPanel::updateLoopButton(bool enabled)
{
    if (m_pLoopButton == nullptr)
    {
        return;
    }
    
    m_pLoopButton->setChecked(enabled);
    
    // Visual feedback - change style when active
    if (enabled)
    {
        m_pLoopButton->setStyleSheet(
            "QPushButton { background-color: #4a6fa5; border: 1px solid #6a8fc5; }");
    }
    else
    {
        m_pLoopButton->setStyleSheet("");
    }
}

// =============================================================================
// Playlist Sync
// =============================================================================

void PlaylistPanel::refreshPlaylist()
{
    m_pListWidget->clear();
    
    auto* playlist = services().tryResolve<IPlaylist>();
    if (playlist == nullptr)
    {
        return;
    }
    
    int count = playlist->count();
    for (int i = 0; i < count; ++i)
    {
        QString filePath = playlist->filePathAt(i);
        QFileInfo fi(filePath);
        
        auto* item = new QListWidgetItem(fi.fileName(), m_pListWidget);
        item->setData(Qt::UserRole, filePath);
        item->setToolTip(filePath);
        // schon gelesene Dauer gleich wieder zeigen; der Rest kommt nach
        if (const auto it = m_durations.constFind(filePath); it != m_durations.constEnd())
            item->setData(kDurationRole, it.value());
    }
    if (m_durationTimer != nullptr) m_durationTimer->start();
    // Der Suchbegriff steht noch im Feld — die neu gebaute Liste muss ihm
    // folgen (Befund Patrik S87: nach Aus- und Einblenden war der Filter weg,
    // der Begriff aber noch da; dasselbe nach jeder Aenderung der Playlist).
    if (m_pSearchEdit != nullptr && !m_pSearchEdit->text().isEmpty())
        onSearchChanged(m_pSearchEdit->text());

    // Restore highlight
    highlightCurrentTrack(m_currentPlayingIndex);
    
    BasicLogger::logDebug("PlaylistPanel: Refreshed playlist with " + 
                          std::to_string(count) + " tracks");
}

QString PlaylistPanel::durationText(int ms)
{
    if (ms <= 0) return QString();
    const int seconds = (ms + 500) / 1000;
    const QString rest = QStringLiteral("%1:%2")
                             .arg((seconds / 60) % 60, seconds >= 3600 ? 2 : 1, 10, QLatin1Char('0'))
                             .arg(seconds % 60, 2, 10, QLatin1Char('0'));
    return seconds >= 3600 ? QStringLiteral("%1:%2").arg(seconds / 3600).arg(rest) : rest;
}

void PlaylistPanel::fillDurations()
{
    // je Takt nur ein paar Dateien: das Oeffnen kostet, die Liste soll
    // waehrenddessen bedienbar bleiben
    auto* engine = services().tryResolve<IAudioEngine>();
    int loaded = 0;
    bool open = false;
    for (int i = 0; i < m_pListWidget->count(); ++i)
    {
        QListWidgetItem* item = m_pListWidget->item(i);
        const QString filePath = item->data(Qt::UserRole).toString();
        if (filePath.isEmpty() || m_durations.contains(filePath)) continue;
        if (engine == nullptr || loaded >= 6)
        {
            open = engine != nullptr;
            break;
        }
        const int ms = engine->probeDurationMs(filePath);
        m_durations.insert(filePath, ms);
        ++loaded;
        // derselbe Titel kann mehrfach in der Liste stehen
        for (int k = i; k < m_pListWidget->count(); ++k)
            if (m_pListWidget->item(k)->data(Qt::UserRole).toString() == filePath)
                m_pListWidget->item(k)->setData(kDurationRole, ms);
    }
    if (!open && m_durationTimer != nullptr) m_durationTimer->stop();
}

void PlaylistPanel::highlightCurrentTrack(int index)
{
    m_currentPlayingIndex = index;
    
    // Reset all items to normal font
    for (int i = 0; i < m_pListWidget->count(); ++i)
    {
        auto* item = m_pListWidget->item(i);
        QFont font = item->font();
        font.setBold(false);
        item->setFont(font);
    }
    
    // Highlight current with bold font only (no background)
    if (index >= 0 && index < m_pListWidget->count())
    {
        auto* item = m_pListWidget->item(index);
        QFont font = item->font();
        font.setBold(true);
        item->setFont(font);
        
        // Scroll to make visible
        m_pListWidget->scrollToItem(item);
    }
}

// =============================================================================
// UI Setup
// =============================================================================

void PlaylistPanel::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    // Search
    m_pSearchEdit = new QLineEdit(this);
    m_pSearchEdit->setPlaceholderText(tr("Search..."));
    m_pSearchEdit->setClearButtonEnabled(true);
    mainLayout->addWidget(m_pSearchEdit);

    // List
    auto* list = new PlaylistListWidget(this);
    list->setObjectName(QStringLiteral("playlistListe"));
    list->audioFrom = [this](const QMimeData* data) {
        return lumi::ui::audioFiles(data, services());
    };
    list->onRowsDrop = [this](const QList<int>& rows, int target) {
        if (auto* playlist = services().tryResolve<IPlaylist>())
            moveRows(*playlist, rows, target);
    };
    list->onFileDrop = [this](const QStringList& files, int target) {
        auto* playlist = services().tryResolve<IPlaylist>();
        if (playlist == nullptr) return;
        for (const QString& file : files)
            if (playlist->insertTrack(std::min(target, playlist->count()), file)) ++target;
    };
    m_pListWidget = list;
    m_pListWidget->setAlternatingRowColors(true);
    // S87 (Wunsch Patrik): die Laenge je Titel, rechts in der Zeile
    m_pListWidget->setItemDelegate(new DurationDelegate(m_pListWidget));
    // kein waagrechtes Rollen: die Zeile folgt der Breite des Panels, der
    // volle Pfad steht im Tooltip
    m_pListWidget->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_pListWidget->setResizeMode(QListView::Adjust);
    m_durationTimer = new QTimer(this);
    m_durationTimer->setInterval(30);
    connect(m_durationTimer, &QTimer::timeout, this, &PlaylistPanel::fillDurations);
    // Umsortieren, Hineinziehen (Audio Browser, Explorer) und Hinausziehen
    // (Player, Visualisierung) — s. PlaylistListe (S84).
    m_pListWidget->setDragDropMode(QAbstractItemView::DragDrop);
    m_pListWidget->setDefaultDropAction(Qt::MoveAction);
    m_pListWidget->setDropIndicatorShown(true);
    m_pListWidget->setSelectionMode(QAbstractItemView::ExtendedSelection);
    mainLayout->addWidget(m_pListWidget, 1);

    // All buttons in one row
    auto* buttonLayout = new QHBoxLayout();

    m_pAddButton = new QPushButton(this);
    m_pAddButton->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    m_pAddButton->setToolTip(tr("Add files"));
    buttonLayout->addWidget(m_pAddButton);

    m_pRemoveButton = new QPushButton(this);
    m_pRemoveButton->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    m_pRemoveButton->setToolTip(tr("Remove selected"));
    m_pRemoveButton->setEnabled(false);
    buttonLayout->addWidget(m_pRemoveButton);

    m_pClearButton = new QPushButton(this);
    m_pClearButton->setIcon(style()->standardIcon(QStyle::SP_DialogResetButton));
    m_pClearButton->setToolTip(tr("Clear playlist"));
    buttonLayout->addWidget(m_pClearButton);

    buttonLayout->addSpacing(8);

    // Save/Load buttons
    m_pSaveButton = new QPushButton(this);
    m_pSaveButton->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    m_pSaveButton->setToolTip(tr("Save playlist"));
    buttonLayout->addWidget(m_pSaveButton);

    m_pLoadButton = new QPushButton(this);
    m_pLoadButton->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    m_pLoadButton->setToolTip(tr("Load playlist"));
    buttonLayout->addWidget(m_pLoadButton);

    buttonLayout->addStretch();

    // Shuffle button with icon
    m_pShuffleButton = new QPushButton(this);
    m_pShuffleButton->setText(QStringLiteral("🔀"));  // Unicode shuffle symbol
    m_pShuffleButton->setCheckable(true);
    m_pShuffleButton->setToolTip(tr("Shuffle mode - play random next track"));
    m_pShuffleButton->setFixedWidth(32);
    buttonLayout->addWidget(m_pShuffleButton);

    // Loop button with icon
    m_pLoopButton = new QPushButton(this);
    m_pLoopButton->setText(QStringLiteral("🔁"));  // Unicode repeat symbol
    m_pLoopButton->setCheckable(true);
    m_pLoopButton->setToolTip(tr("Loop playlist - restart from beginning after last track"));
    m_pLoopButton->setFixedWidth(32);
    buttonLayout->addWidget(m_pLoopButton);

    mainLayout->addLayout(buttonLayout);
}

void PlaylistPanel::setupConnections()
{
    connect(m_pAddButton, &QPushButton::clicked, 
            this, &PlaylistPanel::onAddClicked);
    connect(m_pRemoveButton, &QPushButton::clicked, 
            this, &PlaylistPanel::onRemoveClicked);
    connect(m_pClearButton, &QPushButton::clicked, 
            this, &PlaylistPanel::onClearClicked);
    connect(m_pSaveButton, &QPushButton::clicked,
            this, &PlaylistPanel::onSaveClicked);
    connect(m_pLoadButton, &QPushButton::clicked,
            this, &PlaylistPanel::onLoadClicked);
    connect(m_pShuffleButton, &QPushButton::clicked,
            this, &PlaylistPanel::onShuffleClicked);
    connect(m_pLoopButton, &QPushButton::clicked,
            this, &PlaylistPanel::onLoopClicked);
    connect(m_pListWidget, &QListWidget::itemDoubleClicked,
            this, &PlaylistPanel::onItemDoubleClicked);
    connect(m_pListWidget, &QListWidget::itemSelectionChanged,
            this, &PlaylistPanel::onSelectionChanged);
    connect(m_pSearchEdit, &QLineEdit::textChanged,
            this, &PlaylistPanel::onSearchChanged);
}

// =============================================================================
// SELF-REGISTRATION
// =============================================================================
// NOTE: Registration is now handled centrally in PanelAutoReg.cpp
// to avoid linker issues with static libraries (dead code elimination).
// The REGISTER_PANEL macro is no longer used here.
