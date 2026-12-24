/**
 * @file Session.cpp
 * @brief Composer: the loaded composition of a window and its transport (stage C2b)
 */

#include "composer/Session.hpp"

#include "UI/widgets/VisualizerWidget.hpp"
#include "audio/AudioEvents.hpp"
#include "audio/IAudioEngine.hpp"
#include "audio/IAudioPlayer.hpp"
#include "composer/AppConnection.hpp"  // DisabledClipEvent (S130)
#include "composer/Editing.hpp"
#include "composer/ImageSource.hpp"
#include "loop/Freeze.hpp"      // frozenOf (stage 30f)
#include "loop/Instrument.hpp"  // instrumentInfo, instrumentRevision (stage 29e)
#include "loop/Loop.hpp"
#include "loop/OpenLoops.hpp"
#include "services/IEventBus.hpp"
#include "services/ServiceContainer.hpp"
#include "services/events/UIEvents.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QMutexLocker>
#include <QSettings>
#include <QTimer>

#include <BasicLogger.h>

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <string>

namespace lumi::composer
{

namespace
{
const QLatin1String kResume("composer/resume");
const QLatin1String kLoop("composer/loop");
const QLatin1String kOpenHolds("composer/openHolds");
const QLatin1String kAtEnd("composer/atEnd");
const QLatin1String kPlayerResumes("composer/playerResumes");
const QLatin1String kResumesWhenSwitchedOn("composer/resumesWhenSwitchedOn");
const QLatin1String kNewClip("composer/newClipSeconds");
const QLatin1String kFollowPlayheadOn("composer/scrollWithPlayheadOn");
const QLatin1String kFollowPlayheadKind("composer/scrollWithPlayhead");
const QLatin1String kSync("composer/syncEffectChain");
const QLatin1String kSichttestPlays("composer/sichttestPlaysAfterLoad");
// the state across a restart
const QLatin1String kStateFile("composer/session/file");
const QLatin1String kStateOn("composer/session/on");
const QLatin1String kStatePosition("composer/session/positionMs");
const QLatin1String kStateWasRunning("composer/session/wasPlaying");

constexpr int kIntervalMs = 33;
}  // namespace

// =============================================================================
// Creation
// =============================================================================

Session::Session(VisualizerWidget& widget) : QObject(&widget), m_widget(widget)
{
    m_loop = QSettings().value(kLoop, false).toBool();

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(kIntervalMs);
    connect(m_tickTimer, &QTimer::timeout, this, &Session::onTick);

    // On an orderly quit: record the state for the next start and write the
    // measurement of a composition still running to the log (finding S94 —
    // otherwise it would never get there). The render thread is already stopped
    // then, the image source is still alive.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this]() {
        saveState();
        releaseAudio(false);  // while player and engine are still alive: the playlist is attached again
        detachChain();  // do not leave the panels attached to a clip while everything is being torn down
        logMeasurement();
    });
    m_sync = QSettings().value(kSync, false).toBool();
}

Session& Session::forWidget(VisualizerWidget& widget)
{
    if (Session* present = find(widget)) return *present;
    return *new Session(widget);  // child of the window
}

Session* Session::find(const VisualizerWidget& widget)
{
    return widget.findChild<Session*>(QString(), Qt::FindDirectChildrenOnly);
}

ImageSource* Session::source() const
{
    return dynamic_cast<ImageSource*>(m_widget.imageSource());
}

// =============================================================================
// The composition
// =============================================================================

bool Session::load(const QString& filePath, QStringList* report)
{
    Composition fresh;
    // C5: the audio engine knows the length of the songs — an audio clip never extends
    // beyond its song, one from an old file reaches to its end
    SongLength length;
    if (IAudioEngine* engine = m_widget.serviceContainer().tryResolve<IAudioEngine>())
        length = [engine](const QString& file) {
            return static_cast<std::int64_t>(engine->probeDurationMs(file));
        };
    if (!loadComposition(filePath, fresh, report, length)) return false;
    fresh.sanitize();  // what the panel shows is what is running
    // S100: a file without channel colors gets them here, in the order of the
    // channels — it does not count as changed by this, the colors are in the file
    // the next time it is saved
    fresh.assignColors();

    setOn(false);
    m_composition = std::move(fresh);
    m_saved = m_composition;
    m_file = QFileInfo(filePath).absoluteFilePath();
    m_loaded = true;
    ++m_loadCount;
    m_positionMs = 0;
    m_ranBeforeOff = false;  // a different composition does not "continue"
    prepareTones();     // H1 a: the tones of the loop clips right now, in the background
    Q_EMIT compositionChanged();
    Q_EMIT changed();
    return true;
}

bool Session::openFile(const QString& filePath, QStringList* report)
{
    if (!load(filePath, report)) return false;
    setOn(true);
    BasicLogger::logInfo("Composer: composition started: " +
                         QDir::toNativeSeparators(filePath).toStdString());
    if (!openHolds()) play();
    return true;
}

void Session::fresh()
{
    setOn(false);
    m_composition = newComposition();
    m_saved = m_composition;
    m_file.clear();
    m_loaded = true;
    ++m_loadCount;
    m_positionMs = 0;
    m_ranBeforeOff = false;  // a different composition does not "continue"
    BasicLogger::logInfo("Composer: new composition");
    Q_EMIT compositionChanged();
    Q_EMIT changed();
}

void Session::unload()
{
    if (!m_loaded) return;
    setOn(false);
    m_composition = Composition{};
    m_saved = Composition{};
    m_file.clear();
    m_loaded = false;
    ++m_loadCount;
    m_positionMs = 0;
    m_ranBeforeOff = false;  // a different composition does not "continue"
    BasicLogger::logInfo("Composer: composition closed");
    Q_EMIT compositionChanged();
    Q_EMIT changed();
}

// =============================================================================
// Editing and saving
// =============================================================================

void Session::applyComposition(Composition fresh)
{
    if (!m_loaded) return;
    fresh.sanitize();
    fresh.assignColors();  // in the session every channel has its color (S100), as after loading
    if (same(fresh, m_composition)) return;
    m_composition = std::move(fresh);
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->replaceComposition(m_composition);
        q->mirrorState();
    }
    m_positionMs = std::clamp<std::int64_t>(m_positionMs, 0, lengthMs());
    prepareTones();  // a new loop clip brings new tones (stage 29e)
    Q_EMIT compositionEdited();
    Q_EMIT changed();
}

bool Session::unsaved() const
{
    return m_loaded && !same(m_composition, m_saved);
}

bool Session::save()
{
    return m_loaded && saveTo(m_file);
}

bool Session::saveTo(const QString& filePath)
{
    if (!m_loaded || filePath.isEmpty()) return false;
    if (!saveComposition(m_composition, filePath)) return false;
    m_saved = m_composition;
    m_file = QFileInfo(filePath).absoluteFilePath();
    BasicLogger::logInfo("Composer: composition saved: " +
                         QDir::toNativeSeparators(m_file).toStdString());
    Q_EMIT changed();
    return true;
}

// =============================================================================
// Composer on
// =============================================================================

void Session::setOn(bool on)
{
    if (on == this->on()) return;
    if (on)
    {
        if (!m_loaded) return;
        // Set before the handover to the render thread — after that only under the
        // render mutex.
        auto fresh = std::make_unique<ImageSource>();
        fresh->setComposition(m_composition);
        fresh->clock().setLoop(m_loop);
        fresh->clock().jumpTo(m_positionMs);
        // Setting (request Patrik S98): if the composition was running when the Composer
        // was switched off, it continues when switched on
        if (m_ranBeforeOff && resumesWhenSwitchedOn())
        {
            // H2 a: only when the tones of the loop clips are there — otherwise it waits (stage 29e)
            prepareTones();
            if (tonesPresent())
                fresh->clock().start();
            else
                m_isWaitingForTones = true;
        }
        m_ranBeforeOff = false;
        fresh->mirrorState();
        {
            // the karaoke layer of the app already for the first frame (S101)
            QMutexLocker support(&m_widget.renderMutex());
            m_karaokeSource = nullptr;
            syncKaraoke(*fresh);
        }
        m_widget.setImageSource(std::move(fresh));
        if (!this->on()) return;  // the window has no render thread
        m_tickTimer->start();
        m_pinRevision = -1;
        bindChain();  // Effect Chain: to the clicked clip or to rest
        BasicLogger::logInfo("Composer: on");
    }
    else
    {
        m_ranBeforeOff = running() || m_isWaitingForTones;
        m_isWaitingForTones = false;
        detachChain();  // Effect Chain back to the chain BEFORE the renderers of the clips go
        releaseAudio();  // the player belongs to the playlist again
        logMeasurement();
        {
            QMutexLocker support(&m_widget.renderMutex());
            m_positionMs = source()->clock().returnMs();  // in the window of the loop, the rear position
        }
        m_tickTimer->stop();
        m_widget.setImageSource(nullptr);
        BasicLogger::logInfo("Composer: off");
    }
    Q_EMIT changed();
}

// =============================================================================
// Sync on Effect Chain (C3c)
// =============================================================================

namespace
{
IEventBus* g_bus = nullptr;
}  // namespace

void Session::setBus(IEventBus* bus)
{
    g_bus = bus;
}

void Session::setSync(bool on)
{
    if (on == m_sync) return;
    m_sync = on;
    QSettings().setValue(kSync, on);
    bindChain();
    Q_EMIT changed();
}

void Session::selectClip(int channel, int clip)
{
    if (channel == m_selectedChannel && clip == m_selectedClip) return;
    m_selectedChannel = channel;
    m_selectedClip = clip;
    // Not immediately: in the middle of an editing step the selection already names
    // the clip by its new number, but the image source does not know the new
    // version yet. The next timer tick sees both together.
    m_bindingPending = true;
}

namespace
{
int g_reportingDepth = 0;  ///< > 0: a session is currently sending its binding (seam N16)

/// For the duration of a binding notification — the bus delivers immediately.
struct ReportingBinding
{
    ReportingBinding() { ++g_reportingDepth; }
    ~ReportingBinding() { --g_reportingDepth; }
    ReportingBinding(const ReportingBinding&) = delete;
    ReportingBinding& operator=(const ReportingBinding&) = delete;
};
}  // namespace

bool Session::isReportingBinding()
{
    return g_reportingDepth > 0;
}

void Session::reportChain()
{
    if (g_bus == nullptr) return;
    IVisualizer* chain = m_widget.visualizer();
    const ReportingBinding message;
    g_bus->publish(VisualizerChangedEvent{
        chain != nullptr ? chain->visualizerId().toStdString() : std::string(),
        chain != nullptr ? chain->visualizerName().toStdString() : std::string(),
        static_cast<void*>(chain), &m_widget.renderMutex()});
}

void Session::reportNothing()
{
    if (g_bus == nullptr) return;
    const ReportingBinding message;
    g_bus->publish(VisualizerChangedEvent{std::string(), std::string(), nullptr,
                                          &m_widget.renderMutex()});
}

void Session::syncKaraoke(ImageSource& q)
{
    // The layer belongs to the renderer of the app: the Karaoke panel is attached to
    // it, even while a composition supplies the image. If it is not a Multi Effect,
    // there is no layer to pass on — the carrier keeps what it has.
    const auto* app = dynamic_cast<const MultiEffectVisualizer*>(m_widget.visualizer());
    if (app == nullptr)
    {
        m_karaokeSource = nullptr;
        return;
    }
    if (app == m_karaokeSource && app->karaokeVersion() == m_karaokeVersion) return;
    m_karaokeSource = app;
    m_karaokeVersion = app->karaokeVersion();
    q.setKaraokeLayer(app->karaokeChain());
}

void Session::detachChain()
{
    if (m_binding == Slur::Chain) return;
    reportChain();
    m_binding = Slur::Chain;
    m_bound = nullptr;
    m_bindingPending = false;
}

void Session::bindChain()
{
    if (g_bus == nullptr) return;
    ImageSource* q = source();
    if (q == nullptr)  // Composer off: the chain of the app
    {
        detachChain();
        return;
    }

    if (!m_sync || m_selectedChannel < 0)  // rests
    {
        if (m_binding != Slur::Idle)
        {
            // First to the chain: Visualizer Config ignores "nothing" and would
            // otherwise stay attached to a clip. Then Effect Chain to nothing.
            reportChain();
            reportNothing();
        }
        {
            QMutexLocker support(&m_widget.renderMutex());
            q->pinClip(-1, -1);
            q->releaseHold();
        }
        m_binding = Slur::Idle;
        m_bound = nullptr;
        m_bindingPending = false;
        return;
    }

    // The clicked clip: pin it, and as soon as the render thread is ready, attach
    // to its renderer.
    const MultiEffectVisualizer* target = nullptr;
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->pinClip(m_selectedChannel, m_selectedClip);
        if (!q->pinApplied())
        {
            m_bindingPending = true;  // until then things stay as they are — it is protected
            return;
        }
        target = q->pinnedRendererViewOnly();
    }
    m_bindingPending = target == nullptr;  // no renderer (yet): the timer tick tries again
    if (m_binding == Slur::Clip && target == m_bound) return;

    // Away from the previous one before it is released.
    reportChain();
    if (target == nullptr)
    {
        reportNothing();
        QMutexLocker support(&m_widget.renderMutex());
        q->releaseHold();
        m_binding = Slur::Idle;
        m_bound = nullptr;
        return;
    }
    MultiEffectVisualizer* renderer = nullptr;
    {
        QMutexLocker support(&m_widget.renderMutex());
        renderer = q->pinnedRenderer();  // protected from here on
    }
    if (renderer == nullptr)
    {
        reportNothing();
        m_binding = Slur::Idle;
        m_bound = nullptr;
        m_bindingPending = true;
        return;
    }
    const ReportingBinding message;
    g_bus->publish(VisualizerChangedEvent{renderer->visualizerId().toStdString(),
                                          renderer->visualizerName().toStdString(),
                                          static_cast<void*>(static_cast<IVisualizer*>(renderer)),
                                          &m_widget.renderMutex()});
    m_binding = Slur::Clip;
    m_bound = renderer;
}

// -----------------------------------------------------------------------------
// Saving the chain of a clip (C3c step 2)
// -----------------------------------------------------------------------------

QString Session::boundFile() const
{
    // If the binding is currently changing (a new selection, not processed yet), the
    // selection may already name a different clip.
    if (m_binding != Slur::Clip || m_bindingPending) return {};
    if (m_selectedChannel < 0 || m_selectedChannel >= static_cast<int>(m_composition.channels.size())) return {};
    const auto& clips = m_composition.channels[static_cast<std::size_t>(m_selectedChannel)].clips;
    if (m_selectedClip < 0 || m_selectedClip >= static_cast<int>(clips.size())) return {};
    return clips[static_cast<std::size_t>(m_selectedClip)].file;
}

bool Session::boundChainHasHostGroup() const
{
    if (m_binding != Slur::Clip || m_bound == nullptr) return false;
    QMutexLocker support(&m_widget.renderMutex());
    return lumi::multieffect::chainHasHostGroup(m_bound->chain());
}

std::vector<std::pair<int, int>> Session::otherClipsWithFile() const
{
    std::vector<std::pair<int, int>> other;
    const QString file = boundFile();
    if (file.isEmpty()) return other;
    for (int k = 0; k < static_cast<int>(m_composition.channels.size()); ++k)
    {
        const auto& clips = m_composition.channels[static_cast<std::size_t>(k)].clips;
        for (int c = 0; c < static_cast<int>(clips.size()); ++c)
        {
            if (k == m_selectedChannel && c == m_selectedClip) continue;
            if (QFileInfo(clips[static_cast<std::size_t>(c)].file) == QFileInfo(file))
                other.emplace_back(k, c);
        }
    }
    return other;
}

bool Session::saveClipChain(const QString& filePath, const std::vector<std::pair<int, int>>& alsoThese)
{
    const QString old = boundFile();
    ImageSource* q = source();
    if (old.isEmpty() || q == nullptr || m_bound == nullptr || filePath.isEmpty()) return false;
    // Save As only: the original stays as it is
    if (QFileInfo(filePath) == QFileInfo(old)) return false;
    const QString fresh = QFileInfo(filePath).absoluteFilePath();
    {
        QMutexLocker support(&m_widget.renderMutex());
        if (!m_bound->saveChainFile(fresh)) return false;
        m_bound->rememberChainRevision();  // from now on the chain counts as saved
        q->renamePinnedClip(fresh);   // its renderer now belongs to the new file
    }
    Composition version = m_composition;
    version.channels[static_cast<std::size_t>(m_selectedChannel)]
        .clips[static_cast<std::size_t>(m_selectedClip)]
        .file = fresh;
    for (const auto& [k, c] : alsoThese)
    {
        if (k < 0 || k >= static_cast<int>(version.channels.size())) continue;
        auto& clips = version.channels[static_cast<std::size_t>(k)].clips;
        if (c < 0 || c >= static_cast<int>(clips.size())) continue;
        if (QFileInfo(clips[static_cast<std::size_t>(c)].file) == QFileInfo(old))
            clips[static_cast<std::size_t>(c)].file = fresh;
    }
    BasicLogger::logInfo("Composer: clip preset saved as " + QDir::toNativeSeparators(fresh).toStdString());
    applyComposition(version);
    return true;
}

// =============================================================================
// Transport
// =============================================================================

void Session::play()
{
    if (!m_loaded) return;
    setOn(true);
    if (source() == nullptr) return;
    // H2 a (stage 29e): only when the tones of all loop clips are there — until then the clock stands still
    prepareTones();
    if (!tonesPresent())
    {
        m_isWaitingForTones = true;
        Q_EMIT changed();
        return;
    }
    m_isWaitingForTones = false;
    startClock();
}

void Session::startClock()
{
    ImageSource* q = source();
    if (q == nullptr) return;
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().start();
        q->mirrorState();
    }
    Q_EMIT changed();
}

void Session::waitForTones()
{
    if (m_tones != nullptr) m_tones->wait();
    if (m_isWaitingForTones && tonesPresent())
    {
        m_isWaitingForTones = false;
        startClock();
    }
}

void Session::discardTones()
{
    if (m_tones == nullptr) return;
    m_tones->abort();
    m_tonesDiscarded.push_back(std::move(m_tones));
}

bool Session::tonesPresent()
{
    if (m_tones == nullptr) return true;
    if (!m_tones->done()) return false;
    discardTones();  // done: the tones are in memory, its threads run out
    return true;
}

void Session::prepareTones()
{
    std::erase_if(m_tonesDiscarded, [](const std::unique_ptr<lumi::loop::ToneJob>& a) { return a->isResting(); });
    IAudioEngine* engine = m_widget.serviceContainer().tryResolve<IAudioEngine>();
    if (engine == nullptr || !m_loaded) return;  // without the engine no audio: nothing to wait for
    // the tones of all loop clips of the enabled audio channels, each loop file read once
    const lumi::loop::InstrumentLookup strings = lumi::loop::instrumentInfo();
    const int rate = engine->getSampleRate();
    QStringList names;
    QStringList loaded;
    for (const Channel& channel : m_composition.channels)
    {
        if (channel.kind != ChannelKind::Audio || !channel.on) continue;
        for (const Clip& clip : channel.clips)
        {
            if (!clip.on || !isLoop(clip.file) || loaded.contains(clip.file)) continue;
            loaded << clip.file;
            lumi::loop::Loop loop;
            if (!lumi::loop::getOpenLoop(clip.file, loop) && !lumi::loop::loadLoop(clip.file, loop)) continue;
            loop.sanitize();
            // frozen clips (stage 30f): their waveform instead of their tones
            names << loop.soundNames(strings, lumi::loop::frozenOf(loop, rate, strings));
        }
    }
    const std::uint64_t version = lumi::loop::instrumentRevision();
    if (m_tonesChecked && names == m_toneNames && rate == m_tonesRate && version == m_tonesVersion) return;
    discardTones();
    m_tonesChecked = true;
    m_toneNames = names;
    m_tonesRate = rate;
    m_tonesVersion = version;
    if (names.isEmpty()) return;
    auto job = std::make_unique<lumi::loop::ToneJob>(
        names, rate, [engine](const QString& file, int r, double maxSeconds) { return engine->decodeStereo(file, r, maxSeconds); });
    if (job->fromCache()) return;  // everything in memory: nothing to wait for
    job->start();
    m_tones = std::move(job);
}

void Session::pause()
{
    m_isWaitingForTones = false;
    ImageSource* q = source();
    if (q == nullptr) return;
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().stop();
        q->mirrorState();
    }
    Q_EMIT changed();
}

void Session::stop()
{
    m_isWaitingForTones = false;
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().stop();
        q->clock().toStart();
        q->mirrorState();
    }
    m_positionMs = 0;
    Q_EMIT changed();
}

void Session::jumpTo(std::int64_t positionMs)
{
    if (!m_loaded) return;
    positionMs = std::clamp<std::int64_t>(positionMs, 0, lengthMs());
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().jumpTo(positionMs);
        q->mirrorState();
    }
    m_positionMs = positionMs;
    Q_EMIT changed();
}

bool Session::running() const
{
    const ImageSource* q = source();
    return q != nullptr && q->stateRunning();
}

std::int64_t Session::positionMs() const
{
    const ImageSource* q = source();
    return q != nullptr ? q->statePositionMs() : m_positionMs;
}

std::int64_t Session::secondPositionMs() const
{
    const ImageSource* q = source();
    return q != nullptr ? q->stateSecondPositionMs() : -1;
}

void Session::setLoop(bool on)
{
    if (on == m_loop) return;
    m_loop = on;
    QSettings().setValue(kLoop, on);
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        q->clock().setLoop(on);
        q->mirrorState();
    }
    Q_EMIT changed();
}

void Session::onTick()
{
    ImageSource* q = source();
    if (q == nullptr)
    {
        m_tickTimer->stop();
        return;
    }
    // If the render thread is not computing right now (window covered), nobody
    // mirrors the state — then do it here, but without waiting for it.
    if (m_widget.renderMutex().tryLock())
    {
        q->mirrorState();
        syncKaraoke(*q);  // S101: what happened in the Karaoke panel applies here too
        m_widget.renderMutex().unlock();
    }
    // Effect Chain (C3c): catch up on what is still open — and follow if the
    // pinned clip has a different renderer (or none any more).
    if (m_bindingPending || q->pinRevision() != m_pinRevision)
    {
        m_pinRevision = q->pinRevision();
        bindChain();
        q = source();
        if (q == nullptr) return;
    }
    // H2 a (stage 29e): Play was waiting for the tones of the loop clips — now they are there
    if (m_isWaitingForTones && tonesPresent())
    {
        m_isWaitingForTones = false;
        startClock();
    }
    routeAudio(*q);  // C5: the audio channel controls the player
    if (q->stateAtEnd())
    {
        switch (atEnd())
        {
            case AtEnd::Hold:
                break;
            case AtEnd::ToStart:
                stop();
                break;
            case AtEnd::ComposerOff:
                setOn(false);
                m_positionMs = 0;
                Q_EMIT changed();
                return;
        }
    }
    Q_EMIT bar();
}

// =============================================================================
// The audio channel (C5)
// =============================================================================

namespace
{
Session* g_leadingSession = nullptr;  ///< who controls the player — there is only one player
}  // namespace

Session::~Session()
{
    if (g_leadingSession == this) g_leadingSession = nullptr;
}

Session* Session::leadingSession()
{
    return g_leadingSession;
}

void Session::routeAudio(ImageSource& q)
{
    IAudioPlayer* player = m_widget.serviceContainer().tryResolve<IAudioPlayer>();
    IAudioEngine* engine = m_widget.serviceContainer().tryResolve<IAudioEngine>();
    if (player == nullptr || engine == nullptr || m_composition.audioChannel() < 0)
    {
        releaseAudio();  // no player, no engine or no enabled audio channel
        return;
    }
    if (!m_audio.isLeading())
    {
        if (g_leadingSession != nullptr && g_leadingSession != this) return;  // a different session has it
        if (m_audioFailed) return;
        if (!m_audio.apply(*engine, *player))
        {
            m_audioFailed = true;
            BasicLogger::logWarning("Composer: the audio engine has no mixer — audio channels stay silent");
            return;
        }
        g_leadingSession = this;
        m_songWasRunning = false;
        m_reportedRunning = -1;
        m_positionTicks = 0;
        m_audioState = {};
        BasicLogger::logInfo("Composer: the audio channels play through the mixer");
        Q_EMIT changed();
    }
    // The clock leads: the position from the mirrored state, extrapolated to NOW —
    // without waiting for the render thread, and without a long frame there making
    // the position stale.
    const bool running = q.stateRunning();
    // In the loop with overlap (S99) the second position and the time until the
    // wrap-around are added.
    const ImageSource::Positions positions = q.statePositionsNow();
    AudioRouting::Result result = m_audio.bar(m_composition, positions.positionMs, running,
                                                LoopPlacement{positions.secondMs, positions.wrapInMs});
    IEventBus* bus = m_widget.serviceContainer().tryResolve<IEventBus>();
    // The player interfered (e.g. a double-click in the Audio Browser) and has been
    // stopped again: its notifications do not count — report the running song and
    // "running" once more.
    if (result.playerHalted)
    {
        m_reportedRunning = -1;
        if (result.hasSong && !result.songChanged && m_audioState.hasSong)
        {
            result.songChanged = true;
            result.song = m_audioState.song;
        }
    }

    // The disabled clip is over (S130, C1 c): report that first — a song change on
    // the same timer tick comes after it and applies.
    if (!result.hasDisabled && m_audioState.hasDisabled)
    {
        m_audioState.hasDisabled = false;
        m_audioState.out = {};
        if (bus != nullptr) bus->publish(DisabledClipEvent{});
    }

    // The running song goes the same ways as a track of the player — through the
    // bus: the song change (tags, lyrics, Tag View, Audio Browser, Player panel),
    // the position in the song and "running" (Player panel, renderer).
    if (result.songChanged)
    {
        m_audioState.hasSong = true;
        m_audioState.song = result.song;
        if (bus != nullptr)
        {
            TrackChangedEvent event;
            event.track = result.song;
            bus->publish(event);
        }
        BasicLogger::logInfo("Composer: current song: " +
                             QFileInfo(result.song.filePath).fileName().toStdString());
    }
    // "Running" on the bus means: the COMPOSITION is running (decision Patrik S98:
    // the Play button of the Player panel shows what pressing it does — even in a
    // gap).
    if (bus != nullptr && m_reportedRunning != (running ? 1 : 0))
    {
        PlaybackStateEvent state;
        state.state = running ? PlaybackState::Playing : PlaybackState::Paused;
        state.previousState = m_reportedRunning == 1 ? PlaybackState::Playing : PlaybackState::Paused;
        m_reportedRunning = running ? 1 : 0;
        bus->publish(state);
        m_songWasRunning = !result.songRunning;  // the renderer listens on the bus too: set it right immediately
    }
    // The position in the song: to the renderer on every timer tick, to the bus
    // about ten times per second — and immediately after a song change or jump. In
    // a gap none is sent: the bar of the Player panel holds.
    if (result.hasSong)
    {
        const int position = static_cast<int>(result.songPositionMs);
        const bool jump = std::abs(position - m_audioState.positionMs) > 500;
        ++m_positionTicks;
        if (result.songChanged ||
            (position != m_audioState.positionMs && (m_positionTicks >= 3 || jump)))
        {
            m_positionTicks = 0;
            m_audioState.positionMs = position;
            if (bus != nullptr)
            {
                PlaybackPositionEvent place;
                place.positionMs = position;
                place.durationMs = result.songDurationMs;
                place.progress = result.songDurationMs > 0
                                   ? static_cast<float>(position) / static_cast<float>(result.songDurationMs)
                                   : 0.0f;
                bus->publish(place);
            }
        }
        MultiEffectVisualizer::notifyPlayPosition(result.songPositionMs);
    }
    // Only a disabled clip at the position (S130, C1 c): to the Player panel alone,
    // with its position about ten times per second — not to the renderer and not as
    // a song change.
    if (result.hasDisabled)
    {
        const bool fresh = result.disabledChanged || !m_audioState.hasDisabled || result.playerHalted;
        if (result.disabledChanged)
        {
            m_audioState.out = result.out;
        }
        m_audioState.hasDisabled = true;
        const int position = static_cast<int>(result.disabledPositionMs);
        const bool jump = std::abs(position - m_audioState.disabledPositionMs) > 500;
        ++m_disabledTicks;
        if (fresh || (position != m_audioState.disabledPositionMs && (m_disabledTicks >= 3 || jump)))
        {
            m_disabledTicks = 0;
            m_audioState.disabledPositionMs = position;
            if (bus != nullptr)
            {
                DisabledClipEvent event;
                event.clip = m_audioState.out;
                event.positionMs = position;
                bus->publish(event);
            }
        }
    }
    // For the renderer "running" refers to the SONG: in a gap and after the end of a
    // song, karaoke and lyrics do not keep counting.
    if (result.songRunning != m_songWasRunning || result.songChanged)
    {
        m_songWasRunning = result.songRunning;
        MultiEffectVisualizer::notifyPlayState(m_songWasRunning);
    }
}

bool Session::seekInSong(double share)
{
    // if the Player panel shows a disabled clip (S130, C1 c), the click applies to it
    const std::int64_t target = m_audioState.hasDisabled ? m_audio.positionInDisabled(m_composition, share)
                                                : m_audio.positionInRunning(m_composition, share);
    if (target < 0) return false;
    jumpTo(target);
    return true;
}

void Session::releaseAudio(bool notifyBus)
{
    m_audioFailed = false;
    if (!m_audio.isLeading()) return;
    const int repositionCount = m_audio.repositionCount();
    // Setting (request Patrik S98): if the player was playing when the Composer took
    // over the audio, it now continues — not when quitting the app
    m_audio.releaseHold(notifyBus && playerResumesPlaying());
    if (g_leadingSession == this) g_leadingSession = nullptr;
    BasicLogger::logInfo("Composer: the player is back with the playlist (audio sources realigned " +
                         std::to_string(repositionCount) + " times)");
    // The player's track counts as the running song again — otherwise Karaoke and
    // Tag View would keep showing the last song of the composition.
    if (notifyBus)
    {
        IAudioPlayer* player = m_widget.serviceContainer().tryResolve<IAudioPlayer>();
        IEventBus* bus = m_widget.serviceContainer().tryResolve<IEventBus>();
        const bool isPlaying = player != nullptr && player->isPlaying();
        if (player != nullptr && player->hasTrack())
        {
            if (bus != nullptr)
            {
                TrackChangedEvent event;
                event.track = player->currentTrack();
                event.playlistIndex = player->playlistIndex();
                bus->publish(event);
                PlaybackPositionEvent place;
                place.positionMs = player->positionMs();
                place.durationMs = player->durationMs();
                place.progress = player->positionFraction();
                bus->publish(place);
            }
            MultiEffectVisualizer::notifyPlayPosition(player->positionMs());
        }
        // The player has no track (decision Patrik S99: a): an empty song change —
        // otherwise Player panel, Tag View, Karaoke and Audio Browser would keep
        // showing the last song of the composition. Only if one had been reported at
        // all.
        else if (bus != nullptr && (m_audioState.hasSong || m_audioState.hasDisabled))
        {
            bus->publish(TrackChangedEvent{});
        }
        // even without a track in the player: the Player panel learns that the
        // Composer no longer controls the audio (Play button, Loop button)
        if (bus != nullptr)
        {
            PlaybackStateEvent state;
            state.state = isPlaying ? PlaybackState::Playing : PlaybackState::Paused;
            state.previousState = m_reportedRunning == 1 ? PlaybackState::Playing : PlaybackState::Paused;
            bus->publish(state);
        }
        MultiEffectVisualizer::notifyPlayState(isPlaying);
        m_songWasRunning = false;
        m_reportedRunning = -1;
        m_audioState = {};
    }
    Q_EMIT changed();
}

bool Session::jumpToSong(bool before)
{
    const std::int64_t target = AudioRouting::songStart(m_composition, positionMs(), before);
    if (target < 0) return false;
    jumpTo(target);
    return true;
}

// =============================================================================
// Settings
// =============================================================================

bool Session::resumeOn()
{
    return QSettings().value(kResume, false).toBool();
}

void Session::setResume(bool on)
{
    QSettings().setValue(kResume, on);
}

bool Session::openHolds()
{
    return QSettings().value(kOpenHolds, false).toBool();
}

void Session::setOpenHolds(bool holds)
{
    QSettings().setValue(kOpenHolds, holds);
}

bool Session::playerResumesPlaying()
{
    return QSettings().value(kPlayerResumes, true).toBool();
}

void Session::setPlayerResumesPlaying(bool on)
{
    QSettings().setValue(kPlayerResumes, on);
}

bool Session::resumesWhenSwitchedOn()
{
    return QSettings().value(kResumesWhenSwitchedOn, true).toBool();
}

void Session::setResumesWhenSwitchedOn(bool on)
{
    QSettings().setValue(kResumesWhenSwitchedOn, on);
}

std::int64_t Session::newClipMs()
{
    const int seconds = QSettings().value(kNewClip, static_cast<int>(kNewClipMs / 1000)).toInt();
    return static_cast<std::int64_t>(std::clamp(seconds, 1, 600)) * 1000;
}

void Session::setNewClipSeconds(int seconds)
{
    QSettings().setValue(kNewClip, std::clamp(seconds, 1, 600));
}

bool Session::followPlayheadOn()
{
    return QSettings().value(kFollowPlayheadOn, true).toBool();
}

void Session::setFollowPlayheadOn(bool on)
{
    QSettings().setValue(kFollowPlayheadOn, on);
}

bool Session::followPlayheadPageWise()
{
    return QSettings().value(kFollowPlayheadKind, 0).toInt() == 1;
}

void Session::setFollowPlayheadPageWise(bool pageWise)
{
    QSettings().setValue(kFollowPlayheadKind, pageWise ? 1 : 0);
}

bool Session::sichttestPlaysAfterLoad()
{
    return QSettings().value(kSichttestPlays, false).toBool();
}

void Session::setSichttestPlaysAfterLoad(bool on)
{
    QSettings().setValue(kSichttestPlays, on);
}

AtEnd Session::atEnd()
{
    const int value = QSettings().value(kAtEnd, 0).toInt();
    return value == 1 ? AtEnd::ToStart : value == 2 ? AtEnd::ComposerOff : AtEnd::Hold;
}

void Session::setAtEnd(AtEnd kind)
{
    QSettings().setValue(kAtEnd, static_cast<int>(kind));
}

// =============================================================================
// Across a restart
// =============================================================================

void Session::saveState() const
{
    std::int64_t position = m_positionMs;
    bool wasRunning = false;
    if (ImageSource* q = source())
    {
        QMutexLocker support(&m_widget.renderMutex());
        position = q->clock().returnMs();  // in the window of the loop, the rear position
        wasRunning = q->clock().running();
    }
    QSettings s;
    s.setValue(kStateFile, m_loaded ? m_file : QString());
    s.setValue(kStateOn, on());
    s.setValue(kStatePosition, static_cast<qlonglong>(position));
    s.setValue(kStateWasRunning, wasRunning);
}

bool Session::redo(QStringList* report)
{
    QSettings s;
    const QString file = s.value(kStateFile).toString();
    if (file.isEmpty() || !QFileInfo::exists(file)) return false;
    if (!load(file, report)) return false;
    BasicLogger::logInfo("Composer: restored composition: " +
                         QDir::toNativeSeparators(file).toStdString());
    if (!resumeOn()) return true;  // in the panel, Composer off — the effect chain is running

    jumpTo(s.value(kStatePosition, 0).toLongLong());
    if (s.value(kStateOn, false).toBool())
    {
        setOn(true);
        if (s.value(kStateWasRunning, false).toBool()) play();
        BasicLogger::logInfo("Composer: resumed at " + std::to_string(positionMs() / 1000) + " s");
    }
    return true;
}

void Session::logMeasurement()
{
    QStringList rows;
    {
        QMutexLocker support(&m_widget.renderMutex());
        const ImageSource* q = source();
        if (q == nullptr) return;
        rows = q->measurement().asText() + q->startUpText();
    }
    for (const QString& row : rows) BasicLogger::logInfo(row.toStdString());
}

}  // namespace lumi::composer
