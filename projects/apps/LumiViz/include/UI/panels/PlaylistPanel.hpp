/**
 ****************************************************************************************
 * @file   PlaylistPanel.hpp
 * @brief  Playlist management panel
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.1.0
 *
 * @details
 * ## PlaylistPanel
 *
 * Provides playlist management:
 * - Track list display with current track highlight (bold)
 * - Add/Remove tracks via file dialog
 * - Search/Filter functionality
 * - Drag & Drop reordering
 * - Double-click to play
 * - Shuffle mode (random next track)
 * - Loop mode (repeat playlist)
 *
 * ## Integration
 *
 * ```
 * ┌─────────────────┐     Events       ┌───────────────┐
 * │    IPlaylist    │ ────────────────►│ PlaylistPanel │
 * │                 │                  │               │
 * ├─────────────────┤                  └───────┬───────┘
 * │   IAudioPlayer  │◄─────────────────────────┘
 * └─────────────────┘   playIndex(n)
 * ```
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include <QHash>
#include <QList>
#include <QString>

#include <vector>

class QTimer;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QLineEdit;
class IPlaylist;

/**
 * @class PlaylistPanel
 * @brief Panel for playlist management
 */
class PlaylistPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit PlaylistPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~PlaylistPanel() override = default;

    [[nodiscard]] int preferredArea() const override;

    /**
     * @brief Order after moving `rows` before the row `target`
     *        (S84; `target` = count means to the end)
     * @return old indices in the new order; the dragged ones keep
     *         their order among themselves. Free of widgets, testable.
     */
    [[nodiscard]] static std::vector<int> newOrder(int count, const QList<int>& rows,
                                                          int target);

    /// Put the dragged rows before `target` — in the SERVICE (moveTrack); the list
    /// follows via the PlaylistChangedEvent (S84). Previously Qt only reordered the
    /// display, and a double-click then played the wrong title.
    static void moveRows(IPlaylist& playlist, const QList<int>& rows, int target);

    /// Role of the list entries under which the duration in ms is stored (S87);
    /// 0 / not set = not read yet or not readable.
    static constexpr int kDurationRole = 0x0101;  // Qt::UserRole + 1

    /// `3:07` or `1:02:03` — the display of the duration on the right in the row.
    [[nodiscard]] static QString durationText(int ms);

protected:
    void onActivate() override;
    void onDeactivate() override;
    void saveState() override;
    void restoreState() override;

private Q_SLOTS:
    void onAddClicked();
    void onRemoveClicked();
    void onClearClicked();
    void onShuffleClicked();
    void onLoopClicked();
    void onSaveClicked();
    void onLoadClicked();
    void onItemDoubleClicked(QListWidgetItem* item);
    void onSearchChanged(const QString& text);
    void onSelectionChanged();

private:
    void setupUI();
    void setupConnections();
    void subscribeToEvents();
    void unsubscribeFromEvents();
    
    // Sync with playlist service
    void refreshPlaylist();
    void highlightCurrentTrack(int index);
    void updateShuffleButton(bool enabled);
    void updateLoopButton(bool enabled);
    
    // Event handlers
    void onPlaylistChanged();
    void onPlaylistIndexChanged(int newIndex, int oldIndex);
    void onPlaybackModeChanged(bool shuffle, int repeatMode);

    // UI Elements
    QLineEdit* m_pSearchEdit = nullptr;
    QListWidget* m_pListWidget = nullptr;
    QPushButton* m_pAddButton = nullptr;
    QPushButton* m_pRemoveButton = nullptr;
    QPushButton* m_pClearButton = nullptr;
    QPushButton* m_pSaveButton = nullptr;
    QPushButton* m_pLoadButton = nullptr;
    QPushButton* m_pShuffleButton = nullptr;
    QPushButton* m_pLoopButton = nullptr;
    
    // S87: duration per title — read bit by bit, so that a long list does not
    // stall the interface (path -> ms, 0 = not readable)
    void fillDurations();
    QTimer* m_durationTimer = nullptr;
    QHash<QString, int> m_durations;

    // State
    int m_currentPlayingIndex = -1;
    bool m_shuffleEnabled = false;
    bool m_loopEnabled = false;
};
