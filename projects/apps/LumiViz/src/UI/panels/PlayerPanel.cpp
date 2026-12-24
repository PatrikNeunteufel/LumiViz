/**
 ****************************************************************************************
 * @file   PlayerPanel.cpp
 * @brief  PlayerPanel implementation with full audio integration
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.0.0
 ****************************************************************************************
 */

#include "UI/panels/PlayerPanel.hpp"
#include "services/ServiceContainer.hpp"
#include "services/IEventBus.hpp"
#include "audio/IAudioPlayer.hpp"
#include "audio/AudioEvents.hpp"
#include "audio/Resume.hpp"  // Resume playback (S88)
#include "UI/widgets/AudioFiles.hpp"
#include "composer/AppConnection.hpp"  // Composer seam N5: transport with a leading audio channel
#include "loop/OpenLoops.hpp"             // runningLoop (S127, 7a)

#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSlider>
#include <QStyle>
#include <QTimer>

#include <BasicLogger.h>

#include <algorithm>

// =============================================================================
// Construction
// =============================================================================

PlayerPanel::PlayerPanel(ServiceContainer& services, QWidget* parent)
    : PanelBase(services, QStringLiteral("player"), tr("Player"), parent)
{
    setupUI();
    setupConnections();

    // Initial state
    updatePlayButton(false);
    updateMuteButton(false);

    // Drag an audio file / playlist entry here = play (S84)
    setAcceptDrops(true);

    // PERMANENT subscription (survives onDeactivate): the transport hotkeys should
    // work without this panel being visible or having the focus —
    // the same construction as the preset browsing in the import browser
    // (docs/ui/Hotkey_Konzept.md §3/§8).
    if (auto* bus = eventBus())
    {
        m_transportSubscription = bus->subscribeScoped<TransportCommandEvent>(
            [this](const TransportCommandEvent& e) { onTransportCommand(e.action); });
    }
}

// =============================================================================
// Drop = play (S84)
// =============================================================================

void PlayerPanel::dragEnterEvent(QDragEnterEvent* event)
{
    dragMoveEvent(event);
}

void PlayerPanel::dragMoveEvent(QDragMoveEvent* event)
{
    lumi::ui::acceptPlayable(event, services());
}

void PlayerPanel::dropEvent(QDropEvent* event)
{
    lumi::ui::dropPlayable(event, services());
}

// =============================================================================
// IPanel Implementation
// =============================================================================

int PlayerPanel::preferredArea() const
{
    return Qt::BottomDockWidgetArea;
}

// =============================================================================
// Lifecycle
// =============================================================================

void PlayerPanel::onActivate()
{
    subscribeToEvents();
    
    // Sync with current audio state
    if (auto* player = services().tryResolve<IAudioPlayer>())
    {
        updatePlayButton(player->isPlaying());
        onVolumeChangedEvent(player->volume(), player->isMuted());
        // S87: Repeat comes saved from the player (like the playlist's Shuffle/Loop)
        m_loopEnabled = (player->repeatMode() == IAudioPlayer::RepeatMode::One);
        updateLoopButton(m_loopEnabled);

        if (player->hasTrack())
        {
            auto track = player->currentTrack();
            onTrackChanged(track.title, track.artist, track.durationMs);
            onPlaybackPositionChanged(player->positionMs(), track.durationMs);
        }
    }

    // Composer seam N5, display (docs/ui/Composer_Konzept.md §8, §12.2): if the
    // Composer leads the audio, its state applies — the running song of the
    // composition and whether it is playing — instead of that of the (paused) player.
    const lumi::composer::AudioState status = lumi::composer::audioState();
    if (status.isLeading)
    {
        updatePlayButton(status.running);
        if (status.hasSong)
        {
            onTrackChanged(status.song.title, status.song.artist, status.song.durationMs);
            onPlaybackPositionChanged(status.positionMs, status.song.durationMs);
        }
    }
    // the same for a loop that the Loop panel reports as the running song (S127, 7a)
    else if (const TrackInfo* loop = lumi::loop::runningLoop())
    {
        updatePlayButton(true);
        onTrackChanged(loop->title, loop->artist, loop->durationMs);
    }

    // Composer seam N5, display (docs/ui/Composer_Konzept.md §12.2; visual test S99, A2): as long as the
    // panel is not visible it has no subscription and misses the empty song change with which the Composer
    // hands over the audio. If now neither the player has a title nor the Composer a running song, the idle
    // state applies — not what was shown here before the panel was hidden.
    const auto* player = services().tryResolve<IAudioPlayer>();
    if ((player == nullptr || !player->hasTrack()) && !(status.isLeading && status.hasSong) &&
        lumi::loop::runningLoop() == nullptr)
    {
        showIdleState();
    }
    // if there is only a switched-off clip at the position, the panel shows it (S130, C1 c)
    if (status.isLeading && status.hasDisabled) showSwitchedOff(status.out, status.disabledPositionMs);
}

void PlayerPanel::onDeactivate()
{
    unsubscribeFromEvents();
}

// =============================================================================
// Event Subscription
// =============================================================================

void PlayerPanel::subscribeToEvents()
{
    auto* eventBus = services().tryResolve<IEventBus>();
    if (eventBus == nullptr)
    {
        BasicLogger::logWarning("PlayerPanel: EventBus not available");
        return;
    }
    
    // Track changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<TrackChangedEvent>(
        [this](const TrackChangedEvent& e) {
            // Composer seam N5, display (docs/ui/Composer_Konzept.md §8, §12.2;
            // Patrik's decision, S99): a song change without a file means that no
            // title is loaded any more — the Composer has handed over the audio, and the
            // player has none. The panel goes to its idle state.
            if (e.track.filePath.isEmpty())
            {
                showIdleState();
                return;
            }
            onTrackChanged(e.track.title, e.track.artist, e.track.durationMs);
        }));

    // S130, Patrik's decision C1 c: a switched-off clip of the Composer at the position
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<lumi::composer::DisabledClipEvent>(
        [this](const lumi::composer::DisabledClipEvent& e) { showSwitchedOff(e.clip, e.positionMs); }));

    // Playback state changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<PlaybackStateEvent>(
        [this](const PlaybackStateEvent& e) {
            bool isPlaying = (e.state == PlaybackState::Playing);
            bool isPaused = (e.state == PlaybackState::Paused);
            onPlaybackStateChanged(isPlaying, isPaused);
        }));

    // Position changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<PlaybackPositionEvent>(
        [this](const PlaybackPositionEvent& e) {
            onPlaybackPositionChanged(e.positionMs, e.durationMs);
        }));

    // Volume changed
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<VolumeChangedEvent>(
        [this](const VolumeChangedEvent& e) {
            onVolumeChangedEvent(e.volume, e.muted);
        }));

    // Playback mode changed (shuffle/repeat)
    m_eventSubscriptions.push_back(eventBus->subscribeScoped<PlaybackModeChangedEvent>(
        [this](const PlaybackModeChangedEvent& e) {
            // repeatMode: 0=None, 1=One (single track), 2=All (playlist)
            bool loopOne = (e.repeatMode == 1);
            m_loopEnabled = loopOne;
            updateLoopButton(loopOne);
        }));

    BasicLogger::logDebug("PlayerPanel: Subscribed to audio events");
}

void PlayerPanel::unsubscribeFromEvents()
{
    // RAII handles unsubscribe on destruction; clearing releases them now.
    m_eventSubscriptions.clear();
    
    BasicLogger::logDebug("PlayerPanel: Unsubscribed from audio events");
}

// =============================================================================
// Button Handlers
// =============================================================================

// The buttons do not execute anything themselves, they announce the same intent as a
// hotkey — otherwise there would be two truths for "next song".
void PlayerPanel::onPlayClicked()
{
    publishTransport(TransportCommandEvent::Action::PlayPause);
}

void PlayerPanel::onStopClicked()
{
    publishTransport(TransportCommandEvent::Action::Stop);
}

void PlayerPanel::onPrevClicked()
{
    publishTransport(TransportCommandEvent::Action::Previous);
}

void PlayerPanel::onNextClicked()
{
    publishTransport(TransportCommandEvent::Action::Next);
}

void PlayerPanel::onMuteClicked()
{
    publishTransport(TransportCommandEvent::Action::ToggleMute);
}

// =============================================================================
// Transport
// =============================================================================

void PlayerPanel::publishTransport(TransportCommandEvent::Action action)
{
    if (auto* bus = eventBus())
    {
        bus->publish(TransportCommandEvent{action});
        return;
    }
    // Without a bus the button would otherwise have no effect.
    onTransportCommand(action);
}

void PlayerPanel::onTransportCommand(TransportCommandEvent::Action action)
{
    // Composer seam N5 (docs/ui/Composer_Konzept.md §12.2): if an audio channel
    // of the Composer leads the player, Play / Pause, Stop, Next and Previous
    // control the whole Composer. Otherwise — and for volume and mute — the
    // command goes to the player as always.
    if (lumi::composer::transport(action)) return;

    auto* player = services().tryResolve<IAudioPlayer>();
    if (player == nullptr)
    {
        BasicLogger::logWarning("PlayerPanel: transport command without player");
        return;
    }

    /// Step size of the volume hotkeys — 5 % corresponds to one grid step
    /// of the control and takes 20 key presses for the full range.
    constexpr float kVolumeStep = 0.05f;

    using Action = TransportCommandEvent::Action;
    switch (action)
    {
        case Action::PlayPause: player->togglePlayPause(); break;
        case Action::Stop: player->stop(); break;
        case Action::Next: player->next(); break;
        case Action::Previous: player->previous(); break;
        case Action::ToggleMute: player->toggleMute(); break;
        case Action::VolumeUp:
            player->setVolume(std::min(1.0f, player->volume() + kVolumeStep));
            break;
        case Action::VolumeDown:
            player->setVolume(std::max(0.0f, player->volume() - kVolumeStep));
            break;
    }
}

// =============================================================================
// Slider Handlers
// =============================================================================

void PlayerPanel::onVolumeChanged(int value)
{
    if (auto* player = services().tryResolve<IAudioPlayer>())
    {
        float volume = static_cast<float>(value) / 100.0f;
        player->setVolume(volume);
    }
}

void PlayerPanel::onProgressPressed()
{
    m_isSeeking = true;
}

void PlayerPanel::onProgressReleased()
{
    m_isSeeking = false;

    // Composer seam N5, display (docs/ui/Composer_Konzept.md §8, §12.2): if the
    // Composer leads the audio, the click jumps within the running song of the
    // composition — the Composer computes the position on its timeline from it.
    if (lumi::composer::seekInSong(static_cast<double>(m_pProgressSlider->value()) / 1000.0))
    {
        return;
    }

    // Seek to final position
    if (auto* player = services().tryResolve<IAudioPlayer>())
    {
        float fraction = static_cast<float>(m_pProgressSlider->value()) / 1000.0f;
        player->seekFraction(fraction);
    }
}

void PlayerPanel::onProgressMoved(int value)
{
    if (m_isSeeking && m_currentDurationMs > 0)
    {
        // Update time label while seeking (preview)
        int posMs = static_cast<int>((static_cast<float>(value) / 1000.0f) * 
                                      static_cast<float>(m_currentDurationMs));
        m_pTimeLabel->setText(formatTime(posMs) + " / " + formatTime(m_currentDurationMs));
    }
}

// =============================================================================
// Event Handlers
// =============================================================================

void PlayerPanel::onTrackChanged(const QString& title, const QString& artist, int durationMs)
{
    m_currentDurationMs = durationMs;
    m_showsOff = false;
    
    // Update track info
    QString displayTitle = title.isEmpty() ? tr("Unknown Title") : title;
    // Composer seam N5, display (Patrik's decision, S98): if the Composer leads the
    // audio, it is the running song of the composition — "Composer - <Song>".
    if (lumi::composer::leadsAudio())
        displayTitle = tr("Composer - %1").arg(displayTitle);
    // S127, Patrik's decision 7a: if the Loop panel plays the whole loop, it is the running song
    else if (lumi::loop::runningLoop() != nullptr)
        displayTitle = tr("Loop - %1").arg(displayTitle);
    m_pTrackLabel->setText(displayTitle);
    
    QString displayArtist = artist.isEmpty() ? tr("Unknown Artist") : artist;
    m_pArtistLabel->setText(displayArtist);
    
    // Reset progress
    m_pProgressSlider->setValue(0);
    m_pTimeLabel->setText(formatTime(0) + " / " + formatTime(durationMs));
    
    BasicLogger::logInfo("PlayerPanel: Track changed - " + displayTitle.toStdString());
}

void PlayerPanel::showSwitchedOff(const TrackInfo& clip, int positionMs)
{
    if (clip.filePath.isEmpty())
    {
        // over: again the running song of the Composer, where it was — or nothing
        if (!m_showsOff) return;
        m_showsOff = false;
        const lumi::composer::AudioState status = lumi::composer::audioState();
        if (status.isLeading && status.hasSong)
        {
            onTrackChanged(status.song.title, status.song.artist, status.song.durationMs);
            onPlaybackPositionChanged(status.positionMs, status.song.durationMs);
        }
        else
        {
            showIdleState();
        }
        return;
    }
    // as on the timeline (S126, D1 c): the name with "(off)"
    const QString title = clip.title.isEmpty() ? tr("Unknown Title") : clip.title;
    m_pTrackLabel->setText(tr("Composer - %1 (off)").arg(title));
    m_pArtistLabel->setText(clip.artist.isEmpty() ? tr("Unknown Artist") : clip.artist);
    m_showsOff = true;
    if (!m_isSeeking) showPosition(positionMs, clip.durationMs);
}

void PlayerPanel::showIdleState()
{
    m_showsOff = false;
    m_currentDurationMs = 0;
    m_pTrackLabel->setText(tr("No track loaded"));
    m_pArtistLabel->setText(QString());
    m_pProgressSlider->setValue(0);
    m_pTimeLabel->setText(QStringLiteral("00:00 / 00:00"));
}

void PlayerPanel::onPlaybackStateChanged(bool isPlaying, bool isPaused)
{
    Q_UNUSED(isPaused);
    updatePlayButton(isPlaying);
}

void PlayerPanel::onPlaybackPositionChanged(int positionMs, int durationMs)
{
    // Don't update while user is seeking
    if (m_isSeeking)
    {
        return;
    }
    showPosition(positionMs, durationMs);
}

void PlayerPanel::showPosition(int positionMs, int durationMs)
{
    m_currentDurationMs = durationMs;

    // Update progress slider (0-1000 range for precision)
    if (durationMs > 0)
    {
        int sliderValue = static_cast<int>((static_cast<float>(positionMs) / 
                                            static_cast<float>(durationMs)) * 1000.0f);
        m_pProgressSlider->setValue(sliderValue);
    }
    
    // Update time label
    m_pTimeLabel->setText(formatTime(positionMs) + " / " + formatTime(durationMs));
}

void PlayerPanel::onVolumeChangedEvent(float volume, bool muted)
{
    // Update volume slider without triggering signal
    m_pVolumeSlider->blockSignals(true);
    m_pVolumeSlider->setValue(static_cast<int>(volume * 100.0f));
    m_pVolumeSlider->blockSignals(false);
    
    updateMuteButton(muted);
}

// =============================================================================
// Helpers
// =============================================================================

QString PlayerPanel::formatTime(int ms)
{
    int totalSeconds = ms / 1000;
    int minutes = totalSeconds / 60;
    int seconds = totalSeconds % 60;
    
    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

void PlayerPanel::updatePlayButton(bool isPlaying)
{
    // Composer seam N5, display (Patrik's decision, S98): as long as the Composer
    // leads the audio, the loop button is grayed out — the loop is in the
    // Composer panel. Here, because the Composer reports "playing / paused" when
    // taking over and when releasing, and the panel passes through here then.
    if (lumi::composer::leadsAudio())
    {
        m_pLoopButton->setEnabled(false);
        m_pLoopButton->setToolTip(tr("The Composer plays the audio — set the loop in the Composer panel"));
    }
    else if (!m_pLoopButton->isEnabled())
    {
        m_pLoopButton->setEnabled(true);
        updateLoopButton(m_loopEnabled);
    }

    if (isPlaying)
    {
        m_pPlayButton->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
        m_pPlayButton->setToolTip(tr("Pause"));
    }
    else
    {
        m_pPlayButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        m_pPlayButton->setToolTip(tr("Play"));
    }
}

void PlayerPanel::updateMuteButton(bool muted)
{
    if (muted)
    {
        m_pMuteButton->setIcon(style()->standardIcon(QStyle::SP_MediaVolumeMuted));
        m_pMuteButton->setToolTip(tr("Unmute"));
    }
    else
    {
        m_pMuteButton->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));
        m_pMuteButton->setToolTip(tr("Mute"));
    }
}

void PlayerPanel::onLoopClicked()
{
    auto* player = services().tryResolve<IAudioPlayer>();
    if (player == nullptr)
    {
        return;
    }
    
    m_loopEnabled = !m_loopEnabled;
    player->setRepeatMode(m_loopEnabled ? IAudioPlayer::RepeatMode::One 
                                        : IAudioPlayer::RepeatMode::None);
    updateLoopButton(m_loopEnabled);
    
    BasicLogger::logDebug("PlayerPanel: Single-track loop " + 
                          std::string(m_loopEnabled ? "enabled" : "disabled"));
}

void PlayerPanel::updateLoopButton(bool enabled)
{
    m_pLoopButton->setChecked(enabled);
    
    if (enabled)
    {
        m_pLoopButton->setStyleSheet(
            "QPushButton { background-color: #4a6fa5; border-radius: 4px; }");
        m_pLoopButton->setToolTip(tr("Repeat current track (ON)"));
    }
    else
    {
        m_pLoopButton->setStyleSheet(QString());
        m_pLoopButton->setToolTip(tr("Repeat current track"));
    }
}

void PlayerPanel::updateResumeButton(bool enabled)
{
    m_pResumeButton->setChecked(enabled);
    m_pResumeButton->setStyleSheet(
        enabled ? QStringLiteral("QPushButton { background-color: #4a6fa5; border-radius: 4px; }")
                : QString());
    m_pResumeButton->setToolTip(
        enabled ? tr("Resume playback after restart (ON): closing LumiViz while a track "
                     "plays continues it at the same position next time")
                : tr("Resume playback after restart"));
}

// =============================================================================
// UI Setup
// =============================================================================

void PlayerPanel::setupUI()
{
    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(4);

    // Track info section
    m_pTrackLabel = new QLabel(tr("No track loaded"), this);
    m_pTrackLabel->setAlignment(Qt::AlignCenter);
    m_pTrackLabel->setStyleSheet("font-weight: bold; font-size: 12px;");
    mainLayout->addWidget(m_pTrackLabel);
    
    m_pArtistLabel = new QLabel(QString(), this);
    m_pArtistLabel->setAlignment(Qt::AlignCenter);
    m_pArtistLabel->setStyleSheet("color: gray; font-size: 10px;");
    mainLayout->addWidget(m_pArtistLabel);

    // Progress section
    m_pProgressSlider = new QSlider(Qt::Horizontal, this);
    m_pProgressSlider->setRange(0, 1000);  // 0.1% precision
    m_pProgressSlider->setValue(0);
    mainLayout->addWidget(m_pProgressSlider);

    // Time label
    m_pTimeLabel = new QLabel(QStringLiteral("00:00 / 00:00"), this);
    m_pTimeLabel->setAlignment(Qt::AlignCenter);
    m_pTimeLabel->setStyleSheet("font-size: 10px;");
    mainLayout->addWidget(m_pTimeLabel);

    // Control buttons
    auto* buttonLayout = new QHBoxLayout();
    buttonLayout->addStretch();

    m_pPrevButton = new QPushButton(this);
    m_pPrevButton->setIcon(style()->standardIcon(QStyle::SP_MediaSkipBackward));
    m_pPrevButton->setToolTip(tr("Previous"));
    m_pPrevButton->setFixedSize(32, 32);
    buttonLayout->addWidget(m_pPrevButton);

    m_pPlayButton = new QPushButton(this);
    m_pPlayButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    m_pPlayButton->setToolTip(tr("Play"));
    m_pPlayButton->setFixedSize(40, 40);
    buttonLayout->addWidget(m_pPlayButton);

    m_pStopButton = new QPushButton(this);
    m_pStopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    m_pStopButton->setToolTip(tr("Stop"));
    m_pStopButton->setFixedSize(32, 32);
    buttonLayout->addWidget(m_pStopButton);

    m_pNextButton = new QPushButton(this);
    m_pNextButton->setIcon(style()->standardIcon(QStyle::SP_MediaSkipForward));
    m_pNextButton->setToolTip(tr("Next"));
    m_pNextButton->setFixedSize(32, 32);
    buttonLayout->addWidget(m_pNextButton);

    // Loop button (single track repeat)
    m_pLoopButton = new QPushButton(this);
    m_pLoopButton->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
    m_pLoopButton->setCheckable(true);
    m_pLoopButton->setToolTip(tr("Repeat current track"));
    m_pLoopButton->setFixedSize(32, 32);
    buttonLayout->addWidget(m_pLoopButton);

    // Resume playback (S88, Patrik's request): continue playing there after the restart
    m_pResumeButton = new QPushButton(this);
    m_pResumeButton->setObjectName(QStringLiteral("playerResume"));
    m_pResumeButton->setIcon(style()->standardIcon(QStyle::SP_MediaSeekForward));
    m_pResumeButton->setCheckable(true);
    m_pResumeButton->setFixedSize(32, 32);
    buttonLayout->addWidget(m_pResumeButton);
    updateResumeButton(lumi::audio::resumeOn());
    connect(m_pResumeButton, &QPushButton::clicked, this, [this](bool on) {
        lumi::audio::setResume(on);
        updateResumeButton(on);
    });
    // the switch in Settings → Audio may have changed the value
    auto* resumeTimer = new QTimer(this);
    resumeTimer->setInterval(1000);
    connect(resumeTimer, &QTimer::timeout, this, [this]() {
        const bool on = lumi::audio::resumeOn();
        if (m_pResumeButton->isChecked() != on) updateResumeButton(on);
    });
    resumeTimer->start();

    buttonLayout->addSpacing(20);

    // Volume section
    m_pMuteButton = new QPushButton(this);
    m_pMuteButton->setIcon(style()->standardIcon(QStyle::SP_MediaVolume));
    m_pMuteButton->setToolTip(tr("Mute"));
    m_pMuteButton->setFixedSize(24, 24);
    m_pMuteButton->setFlat(true);
    buttonLayout->addWidget(m_pMuteButton);

    m_pVolumeSlider = new QSlider(Qt::Horizontal, this);
    m_pVolumeSlider->setRange(0, 100);
    m_pVolumeSlider->setValue(80);
    m_pVolumeSlider->setMaximumWidth(100);
    m_pVolumeSlider->setToolTip(tr("Volume"));
    buttonLayout->addWidget(m_pVolumeSlider);

    // Composer seam N18 (docs/ui/Composer_Konzept.md §12.2; S101): the
    // mute button for announcements — lowers the audio according to the selected
    // mute profile. The speaker button above remains the hard mute.
    buttonLayout->addWidget(lumi::composer::createMuteButton(services(), this));

    buttonLayout->addStretch();
    mainLayout->addLayout(buttonLayout);
}

void PlayerPanel::setupConnections()
{
    // Buttons
    connect(m_pPlayButton, &QPushButton::clicked, this, &PlayerPanel::onPlayClicked);
    connect(m_pStopButton, &QPushButton::clicked, this, &PlayerPanel::onStopClicked);
    connect(m_pPrevButton, &QPushButton::clicked, this, &PlayerPanel::onPrevClicked);
    connect(m_pNextButton, &QPushButton::clicked, this, &PlayerPanel::onNextClicked);
    connect(m_pMuteButton, &QPushButton::clicked, this, &PlayerPanel::onMuteClicked);
    connect(m_pLoopButton, &QPushButton::clicked, this, &PlayerPanel::onLoopClicked);
    
    // Volume slider
    connect(m_pVolumeSlider, &QSlider::valueChanged, this, &PlayerPanel::onVolumeChanged);
    
    // Progress slider - track drag start/end for seeking
    connect(m_pProgressSlider, &QSlider::sliderPressed, this, &PlayerPanel::onProgressPressed);
    connect(m_pProgressSlider, &QSlider::sliderReleased, this, &PlayerPanel::onProgressReleased);
    connect(m_pProgressSlider, &QSlider::sliderMoved, this, &PlayerPanel::onProgressMoved);
}

// =============================================================================
// SELF-REGISTRATION
// =============================================================================
// NOTE: Registration is now handled centrally in PanelAutoReg.cpp
// to avoid linker issues with static libraries (dead code elimination).
// The REGISTER_PANEL macro is no longer used here.
