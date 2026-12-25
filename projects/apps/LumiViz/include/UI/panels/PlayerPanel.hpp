/**
 ****************************************************************************************
 * @file   PlayerPanel.hpp
 * @brief  Audio player controls panel
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.0.0
 *
 * @details
 * ## PlayerPanel
 *
 * Provides audio playback controls:
 * - Play/Pause/Stop/Prev/Next buttons
 * - Volume slider with mute
 * - Progress slider with seek
 * - Track info display (title, artist, time)
 *
 * ## Integration
 *
 * ```
 * ┌─────────────────┐      Events       ┌──────────────┐
 * │   AudioPlayer   │ ─────────────────►│ PlayerPanel  │
 * │                 │◄───────────────── │              │
 * └─────────────────┘   User Actions    └──────────────┘
 * ```
 *
 * ## Events
 *
 * Subscribes to:
 * - TrackChangedEvent
 * - PlaybackStateEvent
 * - PlaybackPositionEvent
 * - VolumeChangedEvent
 ****************************************************************************************
 */

#pragma once

#include "PanelBase.hpp"

#include "audio/AudioEvents.hpp"

// Forward declarations
class QLabel;
class QPushButton;
class QSlider;
class IAudioPlayer;

/**
 * @class PlayerPanel
 * @brief Panel for audio playback controls
 */
class PlayerPanel : public PanelBase
{
    Q_OBJECT

public:
    explicit PlayerPanel(ServiceContainer& services, QWidget* parent = nullptr);
    ~PlayerPanel() override = default;

    [[nodiscard]] int preferredArea() const override;

protected:
    void onActivate() override;
    void onDeactivate() override;

    /// Drop an audio file or playlist entry = play it or jump to
    /// this entry (S84, `UI/widgets/AudioFiles.hpp`).
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private Q_SLOTS:
    // Button handlers
    void onPlayClicked();
    void onStopClicked();
    void onPrevClicked();
    void onNextClicked();
    void onMuteClicked();
    void onLoopClicked();
    
    // Slider handlers
    void onVolumeChanged(int value);
    void onProgressPressed();
    void onProgressReleased();
    void onProgressMoved(int value);

private:
    void setupUI();
    void setupConnections();
    void subscribeToEvents();
    void unsubscribeFromEvents();
    
    // Event handlers
    void onTrackChanged(const QString& title, const QString& artist, int durationMs);
    void onPlaybackStateChanged(bool isPlaying, bool isPaused);
    void onPlaybackPositionChanged(int positionMs, int durationMs);
    void onVolumeChangedEvent(float volume, bool muted);

    /// @brief No title loaded: "No track loaded", artist empty, bar and
    ///        time at zero (Composer seam N5, display).
    void showIdleState();
    /// @brief A switched-off clip of the Composer at the position (S130,
    ///        Patrik's decision C1 c): "Composer - <title> (off)", the bar
    ///        runs through it. Empty file = over: the running song again.
    void showSwitchedOff(const TrackInfo& clip, int positionMs);
    /// @brief Bar and time at `positionMs` of `durationMs`.
    void showPosition(int positionMs, int durationMs);

    /**
     * @brief Executes a transport command (hotkey, menu or own button).
     *
     * The only place where a transport intent meets `IAudioPlayer` —
     * the buttons publish the same command instead of calling the player
     * directly (`docs/ui/Hotkey_Konzept.md` §3).
     */
    void onTransportCommand(TransportCommandEvent::Action action);

    /// @brief Put a command on the bus (shared path for all buttons).
    void publishTransport(TransportCommandEvent::Action action);

    // Helper
    static QString formatTime(int ms);
    void updatePlayButton(bool isPlaying);
    void updateMuteButton(bool muted);
    void updateLoopButton(bool enabled);

    // UI Elements
    QLabel* m_pTrackLabel = nullptr;
    QLabel* m_pArtistLabel = nullptr;
    QLabel* m_pTimeLabel = nullptr;
    QPushButton* m_pPlayButton = nullptr;
    QPushButton* m_pStopButton = nullptr;
    QPushButton* m_pPrevButton = nullptr;
    QPushButton* m_pNextButton = nullptr;
    QPushButton* m_pMuteButton = nullptr;
    QPushButton* m_pLoopButton = nullptr;
    /// S88: "Resume playback" — continue playing there after the restart
    /// (`audio/Resume.hpp`; the same switch is in Settings → Audio)
    QPushButton* m_pResumeButton = nullptr;
    void updateResumeButton(bool enabled);
    QSlider* m_pVolumeSlider = nullptr;
    QSlider* m_pProgressSlider = nullptr;
    
    /// Permanent subscription (survives onDeactivate): the transport hotkeys must
    /// also work when this panel is invisible — that is exactly what they are for.
    IEventBus::SubscriberHandle m_transportSubscription;

    // State
    bool m_isSeeking = false;           ///< True while user is dragging progress
    bool m_loopEnabled = false;         ///< True when single-track loop is active
    int m_currentDurationMs = 0;        ///< Current track duration
    /// currently shows a switched-off clip of the Composer (S130, C1 c) —
    /// once it is over, the panel gets the running song from `audioState()`
    bool m_showsOff = false;
};
