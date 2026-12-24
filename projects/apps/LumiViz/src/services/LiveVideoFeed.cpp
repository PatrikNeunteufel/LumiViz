/**
 ****************************************************************************************
 * @file   LiveVideoFeed.cpp
 * @brief  Implementation of the live video sources (file streaming + camera)
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.3.0
 ****************************************************************************************
 */

#include "services/LiveVideoFeed.hpp"

#include "services/VideoFrameUtil.hpp"  // toImage replacement (finding S70)

#include "BasicLogger.h"  // Feed diagnostics S71 (stderr is invisible in the GUI)

#include <QElapsedTimer>

#include <QCamera>
#include <QCameraDevice>
#include <QCameraFormat>
#include <QCoreApplication>
#include <QDir>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QSemaphore>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>

#include <cmath>
#include <cstdio>

namespace lumi::services {

/// A running feed. All Qt Multimedia objects live on the main thread
/// (only build* and stop touch them); `image`/`frameNumber` are under m_mutex.
/// LAG FINDING S70 (two attempts): (1) The RGBX conversion per camera frame on
/// the GUI thread froze the UI (drag&drop dead). (2) Conversion on the
/// RENDER thread hangs with hardware frames (map()/toImage() works
/// only in the delivery context) — the render thread blocked, closing the
/// window waited for it, the camera stayed on. SOLUTION: the
/// frame connection is delivered QUEUED to a CONVERTER thread of its own
/// (receiver context m_mediaContext); the handler converts THERE, returns the
/// pipeline buffer immediately and stores finished QImages under m_mutex
/// — GUI and render thread never touch a QVideoFrame.
struct LiveVideoFeed::Feed
{
    QString source;  ///< "datei:<pfad>|<loop>" or "kamera:<id>" (change detection)
    double tempo = 1.0;  ///< playback rate set most recently (file only)
    std::unique_ptr<QVideoSink> sink;
    std::unique_ptr<QMediaPlayer> mediaPlayer;
    std::unique_ptr<QCamera> camera;
    std::unique_ptr<QMediaCaptureSession> session;
    QImage image;                ///< last image (RGBX8888), under m_mutex
    std::uint64_t frameNumber = 0;   ///< running image number, under m_mutex
    /// DEAD FLAG (finding S71): from here on the converter touches no frame of this
    /// feed any more. MUST be set BEFORE stop()/destruction run —
    /// otherwise the converter maps into a dying pipeline and blocks in the
    /// driver (see SHUTDOWN CONTRACT in the header).
    std::atomic<bool> dead{false};
    /// DIAGNOSTICS S71: how many frames has the converter begun for this feed
    /// (`begun`) and finished converting (`done`)? If the two
    /// stay apart, the converter is stuck in the map() of this feed.
    std::atomic<std::uint64_t> begun{0};
    std::atomic<std::uint64_t> done{0};
};


LiveVideoFeed& LiveVideoFeed::instance()
{
    static LiveVideoFeed* s_instance = [] {
        auto* d = new LiveVideoFeed();
        // startFile/-Camera/stop may come from the render thread — the object (and
        // with it the queued invokes) belongs on the main thread with the event loop.
        if (auto* app = QCoreApplication::instance())
        {
            d->moveToThread(app->thread());
            // MEDIA THREAD (rework S71, see SINGLE-THREAD OWNERSHIP in the header):
            // carries the complete Qt Multimedia side — setup, frames and
            // teardown. The context is the receiver of all jobs; because
            // sinks and cameras come into being THERE, the frame signals are
            // delivered directly (conversion in the delivery context) and the teardown
            // can no longer overtake the frame processing.
            //
            // DECISIVE FINDING S71 (A/B on the test bench, real camera):
            // A thread of ITS OWN that has processed camera frames
            // prevents the process from ending — 2/2 hangs WITH the thread versus 3/3
            // clean exits WITHOUT it. This holds even if it was cleanly
            // ended before, and is independent of the media backend (FFmpeg
            // as well as WMF) and of whether the pipeline lives on the main or the
            // worker thread; a CoInitializeEx/CoUninitialize pair on
            // the thread did not help either. It is exactly the difference
            // to commit f93c83a, in which quitting was demonstrably clean
            // (there was NO extra thread there).
            //
            // DEFAULT is therefore the main thread: an app that cannot be
            // closed would be worse than the UI lag the
            // thread was introduced against (and which has become considerably smaller since the 720p/30fps
            // clamp). `LUMIVIZ_MEDIEN_THREAD=1`
            // switches it on again — for A/B measurements and in case
            // the lag does annoy after all.
            if (qEnvironmentVariable("LUMIVIZ_MEDIEN_THREAD",
                                     QStringLiteral("0")) == QLatin1String("1"))
            {
                d->m_mediaThread = new QThread();
                d->m_mediaThread->setObjectName(QStringLiteral("LiveVideoMedien"));
                d->m_mediaThread->start();
                d->m_mediaContext = new QObject();
                d->m_mediaContext->moveToThread(d->m_mediaThread);
                std::fprintf(stderr,
                             "[LiveVideoFeed] MEDIEN-THREAD AN — Prozessende "
                             "kann nach Kamera-Nutzung haengen (Befund S71)\n");
            }
            else
            {
                d->m_mediaContext = d;  // Jobs run on the main thread
            }
            // Shutdown hook (S70, third attempt): on aboutToQuit ONLY set the
            // latch (no more camera restarts) — the actual
            // stop runs in shutDown() AFTER the window/GL teardown
            // (Application::shutdown), because a dying MF/D3D pipeline
            // jams the GPU channel during the GL teardown (nvoglv64
            // hang). shutDown() is additionally connected as a safety net
            // in case shutdown() never runs (emergency exit) —
            // calling it twice is harmless (idempotent).
            QObject::connect(app, &QCoreApplication::aboutToQuit, d,
                             [d] { d->prepareQuit(); });
        }
        return d;
    }();
    return *s_instance;
}

bool LiveVideoFeed::onMediaThread(const std::function<void()>& work,
                                    int maxMs)
{
    if (m_mediaContext == nullptr || m_mediaThread == nullptr ||
        !m_mediaThread->isRunning())
    {
        work();  // no media thread (tests/emergency exit) => do it here
        return true;
    }
    if (QThread::currentThread() == m_mediaThread)
    {
        work();  // already there — a job to itself would be a deadlock
        return true;
    }
    // Completion message via semaphore instead of BlockingQueuedConnection: a
    // hanging media thread may DELAY the teardown, not jam it.
    // The shared_ptr keeps the semaphore alive in case we give up and the
    // lambda runs only later.
    auto done = std::make_shared<QSemaphore>();
    QMetaObject::invokeMethod(
        m_mediaContext,
        [work, done] {
            work();
            done->release();
        },
        Qt::QueuedConnection);
    return done->tryAcquire(1, maxMs);
}

void LiveVideoFeed::shutDown()
{
    // JOB + ACK (decision Patrik): the teardown runs WHERE the
    // multimedia objects live — the main thread only waits for the
    // completion message and ends the thread afterwards.
    if (!onMediaThread([this] { stopAll(); }, 5000))
    {
        BasicLogger::logWarning(
            "[LiveVideoFeed] Feed-Abbau auf dem Medien-Thread nicht "
            "bestaetigt (5 s) — Thread wird trotzdem beendet");
    }
    if (m_mediaThread != nullptr && m_mediaThread->isRunning())
    {
        QElapsedTimer clock;
        clock.start();
        // FINDING S71 (measured): ONE single `quit()` directly after the
        // feed teardown gets lost — `wait(5000)` then ran into the timeout in 3 of 3
        // runs, while the same call with a pause
        // before it came through after ~400 ms in 3 of 3 runs. Immediately after
        // the teardown the converter still processes events of the
        // multimedia pipeline and only afterwards becomes able to quit; a quit event posted
        // from inside helped just as little (also 3/3 timeout).
        // Therefore the quit is REPEATED until the thread accepts it —
        // self-correcting instead of using a guessed wait time, and in
        // total never longer than the previous 5 s.
        bool finished = false;
        for (int attempt = 0; attempt < 25 && !finished; ++attempt)
        {
            m_mediaThread->quit();
            finished = m_mediaThread->wait(200);
        }
        if (finished)
        {
            BasicLogger::logDebug("[LiveVideoFeed] Wandler-Thread beendet nach " +
                                  std::to_string(clock.elapsed()) + " ms");
        }
        else
        {
            // Even 25 attempts were not enough: then the converter is
            // really stuck (map() of a pipeline). Do NOT touch the context —
            // the thread might still be using it. The deactivateFeed lines
            // above show WHICH feed is holding it (begun > done).
            BasicLogger::logWarning(
                "[LiveVideoFeed] Wandler-Thread endete NICHT (25 Versuche) — "
                "s. stilllegen-Zeilen oben");
            return;
        }
    }
    // The context dies only AFTER the end of the thread, and directly: a
    // deleteLater() would be an event to a thread without an event loop and
    // would never be executed (the context including attached frames would be
    // left behind). Without a running thread there is no race here.
    // Exception: without a media thread the context IS the service itself.
    if (m_mediaContext != this) delete m_mediaContext;
    m_mediaContext = nullptr;
}

void LiveVideoFeed::converterBarrier(int maxMs)
{
    if (m_mediaContext == nullptr || m_mediaThread == nullptr ||
        !m_mediaThread->isRunning())
    {
        return;  // no running media thread => no frame in flight
    }
    if (QThread::currentThread() == m_mediaThread)
    {
        // We ARE the processor: the frame handler runs on exactly
        // this thread and therefore cannot run in parallel. Since the
        // single-thread ownership this is the normal case — the barrier costs
        // nothing here (and a job to itself would be a deadlock).
        return;
    }
    // The semaphore belongs to a shared_ptr, NOT to the stack: if the
    // wait time expires, the lambda is still in the converter queue and would
    // otherwise write to a dead stack frame.
    auto through = std::make_shared<QSemaphore>();
    // The lambda queues up BEHIND all frame events already delivered —
    // once it runs, they have been processed and their pipeline buffers are back.
    QElapsedTimer clock;
    clock.start();
    QMetaObject::invokeMethod(
        m_mediaContext, [through] { through->release(); }, Qt::QueuedConnection);
    if (!through->tryAcquire(1, maxMs))
    {
        BasicLogger::logWarning(
            "[LiveVideoFeed] Wandler-Barriere TIMEOUT nach " +
            std::to_string(maxMs) +
            " ms — der Wandler-Thread arbeitet nicht mehr");
    }
    else
    {
        BasicLogger::logDebug("[LiveVideoFeed] Wandler-Barriere durch nach " +
                              std::to_string(clock.elapsed()) + " ms");
    }
}

void LiveVideoFeed::deactivateFeed(const std::shared_ptr<Feed>& feed)
{
    if (feed == nullptr) return;
    // Diagnostics S71: is the converter stuck in exactly THIS feed? Then
    // `begun` is larger than `done`, and the barrier below will
    // inevitably run into the timeout.
    const auto beg = feed->begun.load(std::memory_order_acquire);
    const auto fer = feed->done.load(std::memory_order_acquire);
    BasicLogger::logDebug(
        "[LiveVideoFeed] stilllegen: quelle=" + feed->source.toStdString() +
        " frames_begonnen=" + std::to_string(beg) +
        " fertig=" + std::to_string(fer) +
        (beg != fer ? "  << WANDLER STECKT IN DIESEM FEED" : ""));
    // --- The SHUTDOWN CONTRACT (header). Order is everything here. ---
    // 1. Dead flag: from now on the converter leaves every frame of this feed
    //    alone instead of mapping it.
    feed->dead.store(true, std::memory_order_release);
    // 2. Disconnect the sink: no new frames arrive any more.
    if (feed->sink != nullptr) feed->sink->disconnect();
    // 3. Barrier: the frames already delivered are through and their
    //    pipeline buffers returned. WITHOUT this step
    //    step 4 blocks in the driver — that was the teardown deadlock (S71).
    converterBarrier(2000);
    // 4. Only NOW stop and destroy (main thread, synchronously).
    if (feed->camera != nullptr) feed->camera->stop();
    if (feed->mediaPlayer != nullptr) feed->mediaPlayer->stop();
    feed->session.reset();
    feed->camera.reset();
    feed->mediaPlayer.reset();
    feed->sink.reset();
}

void LiveVideoFeed::stopAll()
{
    // Shutdown latch FIRST: from now on nothing starts any more (not even the
    // build* events already queued — they check the latch when they run).
    m_finished.store(true, std::memory_order_release);
    std::unordered_map<std::uint64_t, std::shared_ptr<Feed>> feeds;
    std::vector<std::shared_ptr<Feed>> deadFeeds;
    {
        QMutexLocker lock(&m_mutex);
        feeds.swap(m_feeds);
        deadFeeds.swap(m_graveyard);  // also stop() leftovers that were never delivered (S70 #2)
        m_inBuild.clear();  // open build jobs lapse (the latch is set)
    }
    BasicLogger::logDebug(
        "[LiveVideoFeed] alleStoppen: aktive Feeds=" +
        std::to_string(feeds.size()) + " Friedhof=" + std::to_string(deadFeeds.size()));
    for (auto& [id, feed] : feeds) deadFeeds.push_back(feed);
    // The mutex is deliberately FREE here: the barrier in deactivateFeed waits
    // for the converter, and its handler wants exactly this mutex.
    for (auto& feed : deadFeeds) deactivateFeed(feed);
}

QString LiveVideoFeed::testRecordingsFolder()
{
    const QString basis =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString folder = basis + QStringLiteral("/testaufnahmen");
    QDir().mkpath(folder);
    return folder;
}

void LiveVideoFeed::startFile(std::uint64_t nodeId, const QString& filePath,
                                bool loop, double tempo)
{
    if (m_finished.load(std::memory_order_acquire)) return;  // Shutdown-Riegel
    const QString source =
        QStringLiteral("datei:%1|%2").arg(filePath).arg(loop ? 1 : 0);
    {
        QMutexLocker lock(&m_mutex);
        auto it = m_feeds.find(nodeId);
        if (it != m_feeds.end() && it->second->source == source)
        {
            // Only the tempo has changed — adjust the rate (queued).
            if (std::fabs(it->second->tempo - tempo) > 1e-6)
            {
                it->second->tempo = tempo;
                auto feed = it->second;
                // On the media thread: that is where the QMediaPlayer lives.
                QMetaObject::invokeMethod(
                    m_mediaContext,
                    [feed, tempo] {
                        if (feed->mediaPlayer != nullptr)
                            feed->mediaPlayer->setPlaybackRate(tempo);
                    },
                    Qt::QueuedConnection);
            }
            return;
        }
    }
    // Only ONE build job per node and source (see m_inBuild): the render thread
    // calls in here every frame until the feed exists.
    if (!reserveBuild(nodeId, source)) return;
    QMetaObject::invokeMethod(
        m_mediaContext,
        [this, nodeId, filePath, loop, tempo] { buildFile(nodeId, filePath, loop, tempo); },
        Qt::QueuedConnection);
}

void LiveVideoFeed::startCamera(std::uint64_t nodeId, const QString& deviceId)
{
    if (m_finished.load(std::memory_order_acquire)) return;  // Shutdown-Riegel
    if (!cameraAllowed()) return;  // Camera contract: never without permission
    const QString source = QStringLiteral("kamera:%1").arg(deviceId);
    {
        QMutexLocker lock(&m_mutex);
        auto it = m_feeds.find(nodeId);
        if (it != m_feeds.end() && it->second->source == source) return;
    }
    // Only ONE build job per node and source (see m_inBuild) — otherwise the
    // render thread queues another one every frame until the build is done, and each of them
    // clears away the camera just built (app freezes, S71).
    if (!reserveBuild(nodeId, source)) return;
    QMetaObject::invokeMethod(
        m_mediaContext, [this, nodeId, deviceId] { buildCamera(nodeId, deviceId); },
        Qt::QueuedConnection);
}

void LiveVideoFeed::stop(std::uint64_t nodeId)
{
    // Detach the feed under the mutex; OWNERSHIP stays with the service
    // (m_graveyard), NEVER in the queued lambda: if the event is only
    // discarded instead of delivered at shutdown, the last shared_ptr would otherwise destroy the
    // QCamera in the MIDDLE of ~QApplication — the main thread hangs
    // in Application::shutdown (S70 finding #2, stack proof by Patrik).
    {
        QMutexLocker lock(&m_mutex);
        auto it = m_feeds.find(nodeId);
        if (it == m_feeds.end()) return;
        m_graveyard.push_back(it->second);
        m_feeds.erase(it);
        BasicLogger::logDebug(
            "[LiveVideoFeed] stopp: node=" + std::to_string(nodeId) +
            " -> Friedhof(" + std::to_string(m_graveyard.size()) +
            ") aktive Feeds=" + std::to_string(m_feeds.size()));
    }
    QMetaObject::invokeMethod(
        m_mediaContext, [this] { clearGraveyard(); }, Qt::QueuedConnection);
}

bool LiveVideoFeed::reserveBuild(std::uint64_t nodeId, const QString& source)
{
    QMutexLocker lock(&m_mutex);
    auto it = m_inBuild.find(nodeId);
    if (it != m_inBuild.end() && it->second == source) return false;
    m_inBuild[nodeId] = source;
    return true;
}

void LiveVideoFeed::unregisterBuild(std::uint64_t nodeId)
{
    QMutexLocker lock(&m_mutex);
    m_inBuild.erase(nodeId);
}

void LiveVideoFeed::cleanUpOldFeed(std::uint64_t nodeId)
{
    std::shared_ptr<Feed> old;
    {
        QMutexLocker lock(&m_mutex);
        auto it = m_feeds.find(nodeId);
        if (it == m_feeds.end()) return;
        old = it->second;
        m_feeds.erase(it);
    }
    // DELIBERATELY WITHOUT MUTEX: deactivateFeed waits for the converter, and its
    // handler wants exactly this mutex — under the lock that would be a
    // certain deadlock (finding S71).
    BasicLogger::logDebug("[LiveVideoFeed] Alt-Feed ersetzen: node=" +
                          std::to_string(nodeId));
    deactivateFeed(old);
}

void LiveVideoFeed::clearGraveyard()
{
    std::vector<std::shared_ptr<Feed>> deadFeeds;
    {
        QMutexLocker lock(&m_mutex);
        deadFeeds.swap(m_graveyard);
    }
    // Qt objects are explicitly destroyed HERE in deactivateFeed (not only
    // with the last shared_ptr): if, for example, a tempo lambda in the
    // event queue still holds a reference, only an empty shell remains there.
    for (auto& feed : deadFeeds) deactivateFeed(feed);
}

std::uint64_t LiveVideoFeed::frameNumber(std::uint64_t nodeId)
{
    QMutexLocker lock(&m_mutex);
    auto it = m_feeds.find(nodeId);
    return it != m_feeds.end() ? it->second->frameNumber : 0;
}

QImage LiveVideoFeed::lastFrame(std::uint64_t nodeId, std::uint64_t* frameNumber)
{
    QMutexLocker lock(&m_mutex);
    auto it = m_feeds.find(nodeId);
    if (it == m_feeds.end())
    {
        if (frameNumber != nullptr) *frameNumber = 0;
        return {};
    }
    if (frameNumber != nullptr) *frameNumber = it->second->frameNumber;
    return it->second->image;  // QImage is COW — a shallow copy suffices
}

void LiveVideoFeed::connectSink(QVideoSink* sink, QMutex* mutex,
                                  QObject* context,
                                  const std::shared_ptr<Feed>& feed)
{
    std::weak_ptr<Feed> weak = feed;
    // The receiver context lives on the converter thread -> Qt delivers QUEUED:
    // the handler (and thus the expensive conversion) runs there — never on the
    // GUI thread (froze the UI) and never on the render thread (hangs
    // with hardware frames). Lag finding S70.
    QObject::connect(sink, &QVideoSink::videoFrameChanged, context,
                     [weak, mutex](const QVideoFrame& frame) {
                         auto feed = weak.lock();
                         // DEAD FLAG BEFORE the map(): mapping a frame of an already
                         // dying MF/D3D pipeline blocks in the
                         // driver and holds its buffer forever — that is exactly
                         // why the nvwgf2umx workers never died (finding S71).
                         // An early return gives the buffer back immediately.
                         if (feed == nullptr ||
                             feed->dead.load(std::memory_order_acquire) ||
                             !frame.isValid())
                         {
                             return;
                         }
                         // Diagnostics S71: begun/done diverge exactly
                         // when the converter is stuck in map().
                         feed->begun.fetch_add(1, std::memory_order_acq_rel);
                         QImage img = videoFrameToImage(frame);
                         feed->done.fetch_add(1, std::memory_order_acq_rel);
                         if (img.isNull()) return;
                         QMutexLocker lock(mutex);
                         feed->image = std::move(img);
                         ++feed->frameNumber;
                     });
}

void LiveVideoFeed::buildFile(std::uint64_t nodeId, const QString& filePath,
                              bool loop, double tempo)
{
    // Latch HERE too: the event may be delivered after stopAll()
    if (m_finished.load(std::memory_order_acquire))
    {
        unregisterBuild(nodeId);
        return;
    }
    // Tear down the predecessor FIRST, according to the contract (see cleanUpOldFeed)
    cleanUpOldFeed(nodeId);
    auto feed = std::make_shared<Feed>();
    feed->source = QStringLiteral("datei:%1|%2").arg(filePath).arg(loop ? 1 : 0);
    feed->tempo = tempo;
    feed->sink = std::make_unique<QVideoSink>();
    feed->mediaPlayer = std::make_unique<QMediaPlayer>();
    feed->mediaPlayer->setVideoSink(feed->sink.get());
    feed->mediaPlayer->setLoops(loop ? QMediaPlayer::Infinite : 1);
    feed->mediaPlayer->setSource(QUrl::fromLocalFile(filePath));
    feed->mediaPlayer->setPlaybackRate(tempo);
    connectSink(feed->sink.get(), &m_mutex, m_mediaContext, feed);
    feed->mediaPlayer->play();
    // The file path is also a Qt Multimedia pipeline with converter frames
    // — the emergency exit in Application::shutdown depends on it (finding S71:
    // a file-only run hung just like a camera run).
    m_feedHasRun.store(true, std::memory_order_release);

    QMutexLocker lock(&m_mutex);
    m_feeds[nodeId] = std::move(feed);
    m_inBuild.erase(nodeId);  // Build job done (see m_inBuild)
    BasicLogger::logDebug(
        "[LiveVideoFeed] DATEI gebaut: node=" + std::to_string(nodeId) +
        " aktive Feeds=" + std::to_string(m_feeds.size()) + " Friedhof=" +
        std::to_string(m_graveyard.size()));
}

void LiveVideoFeed::buildCamera(std::uint64_t nodeId, const QString& deviceId)
{
    // Latch HERE too: the event may be delivered after stopAll() —
    // without the latch a FRESH camera pipeline started in the middle of the
    // teardown (the main thread hung in nvoglv64; finding S70).
    if (m_finished.load(std::memory_order_acquire))
    {
        unregisterBuild(nodeId);
        return;
    }
    // Tear down the predecessor FIRST, according to the contract (see cleanUpOldFeed)
    cleanUpOldFeed(nodeId);
    // Resolve the device: ID first, description as fallback (device IDs
    // can change with a driver update).
    QCameraDevice device;
    const auto devices = QMediaDevices::videoInputs();
    for (const QCameraDevice& d : devices)
    {
        if (QString::fromUtf8(d.id()) == deviceId || d.description() == deviceId)
        {
            device = d;
            break;
        }
    }
    auto feed = std::make_shared<Feed>();
    feed->source = QStringLiteral("kamera:%1").arg(deviceId);
    if (device.isNull())
    {
        // No device — enter the feed nevertheless (change detection prevents
        // retry spam); the image stays empty, the node draws nothing.
        std::fprintf(stderr, "[LiveVideoFeed] Kamera nicht gefunden: %s\n",
                     qPrintable(deviceId));
        QMutexLocker lock(&m_mutex);
        m_feeds[nodeId] = std::move(feed);
        m_inBuild.erase(nodeId);  // Build job done (see m_inBuild)
        return;
    }
    feed->sink = std::make_unique<QVideoSink>();
    feed->camera = std::make_unique<QCamera>(device);
    // Tune the camera format (lag fine-tuning S70): moderate resolution around
    // 720p and <=30 fps instead of the device maximum — the RGBX conversion per
    // frame scales with the number of pixels (1080p60 costs >4x as much as
    // 720p30 and gains nothing for the visualizer).
    QCameraFormat best;
    double bestScore = 1e18;
    const auto formats = device.videoFormats();
    for (const QCameraFormat& fmt : formats)
    {
        const QSize s = fmt.resolution();
        if (s.isEmpty()) continue;
        const double pix = static_cast<double>(s.width()) * s.height();
        double note = std::fabs(pix - 1280.0 * 720.0);
        if (fmt.maxFrameRate() > 31.0) note += 5e5;  // lieber <= 30 fps
        if (note < bestScore)
        {
            bestScore = note;
            best = fmt;
        }
    }
    if (!best.isNull()) feed->camera->setCameraFormat(best);
    feed->session = std::make_unique<QMediaCaptureSession>();
    feed->session->setCamera(feed->camera.get());
    feed->session->setVideoSink(feed->sink.get());
    connectSink(feed->sink.get(), &m_mutex, m_mediaContext, feed);
    feed->camera->start();
    m_feedHasRun.store(true, std::memory_order_release);  // see feedHasRun()

    QMutexLocker lock(&m_mutex);
    m_feeds[nodeId] = std::move(feed);
    m_inBuild.erase(nodeId);  // Build job done (see m_inBuild)
    BasicLogger::logDebug(
        "[LiveVideoFeed] KAMERA gebaut: node=" + std::to_string(nodeId) +
        " aktive Feeds=" + std::to_string(m_feeds.size()) + " Friedhof=" +
        std::to_string(m_graveyard.size()));
}

} // namespace lumi::services
