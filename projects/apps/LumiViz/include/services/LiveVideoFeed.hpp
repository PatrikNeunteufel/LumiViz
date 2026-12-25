/**
 ****************************************************************************************
 * @file   LiveVideoFeed.hpp
 * @brief  Live video sources per chain node: file streaming + camera (Qt Multimedia)
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.4.0
 *
 * @details
 * Counterpart to VideoFrameCache (which deterministically decodes COMPLETELY into
 * memory): this service delivers CLOCK-DRIVEN frames — file streaming
 * via QMediaPlayer (long videos without RAM cost) and camera via
 * QCamera/QMediaCaptureSession. Both lead into one QVideoSink per feed; the
 * latest image is available as an RGBX8888 QImage under a mutex
 * (`lastFrame`), the render thread fetches it per frame. Live means not
 * reproducible — probes/standalone use the VideoFrameCache path of the
 * videoSource node (streaming off).
 *
 * CAMERA CONTRACT (exploration Offene_Punkte §7): a camera device NEVER starts
 * automatically — `startCamera()` is a no-op as long as `allowCamera()` has not
 * been set in THIS app run by an explicit user action (panel button,
 * Settings test recording). So loading a preset alone never opens
 * the Windows permission dialog.
 *
 * SINGLE-THREAD OWNERSHIP (rework S71, decision Patrik — the core of the solution):
 * ALL Qt Multimedia objects of a feed (QCamera, QMediaCaptureSession,
 * QMediaPlayer, QVideoSink) are created, used and
 * destroyed on the MEDIA THREAD. The main thread only issues jobs ("create feed", "end
 * feed") and waits for the confirmation when shutting down.
 *
 * Up to S71 pipeline (main thread) and frame processing (own thread) were
 * SEPARATE — that was the actual disease: the pipeline died on
 * one thread while the other still held its frames. Every safeguard
 * at this seam (dead flag, barrier, build latch, quit loop) only treated
 * symptoms. On ONE thread frame processing and teardown can no longer
 * overtake each other; besides, the conversion runs in the delivery context again,
 * which according to S70 is the only safe place for hardware frames. In addition
 * Media Foundation (COM) binds its objects to the apartment of the creating
 * thread — on the media thread they no longer depend on the GUI apartment
 * that ~QGuiApplication clears away.
 *
 * Threading: startFile/startCamera/stop are suitable for the render thread
 * (queued invoke on the media thread). `lastFrame`/`frameNumber` copy
 * under a mutex and are allowed from any thread.
 *
 * SHUTDOWN CONTRACT (finding S71): a feed is NEVER stopped or destroyed
 * while one of its frames is still being processed. `deactivateFeed()` is
 * the ONLY teardown place — dead flag, disconnect the sink, barrier, THEN
 * stop/destroy. Since the single-thread ownership the barrier on the
 * media thread is a no-op (by definition no frame can run in
 * parallel there); it stays as a safeguard for calls from outside.
 ****************************************************************************************
 */

#pragma once

#include <QImage>
#include <QMutex>
#include <QObject>
#include <QString>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

class QThread;
class QVideoSink;

namespace lumi::services {

/**
 * @class LiveVideoFeed
 * @brief Holds one running video/camera feed per chain node (main thread)
 */
class LiveVideoFeed : public QObject
{
    // deliberately WITHOUT Q_OBJECT: no own signals/slots — the queued invoke
    // uses the lambda overload (pattern VideoFrameCache)
public:
    static LiveVideoFeed& instance();

    /// Camera permission for this app run — set only from an explicit
    /// user action (panel button/Settings), never on loading.
    void allowCamera() { m_cameraAllowed.store(true, std::memory_order_release); }
    [[nodiscard]] bool cameraAllowed() const
    {
        return m_cameraAllowed.load(std::memory_order_acquire);
    }

    /// User-local folder for the camera test recordings (is created);
    /// deliberately OUTSIDE the repo (camera material is personal).
    static QString testRecordingsFolder();

    /// Start file streaming or let it go on (idempotent, may be called per
    /// frame; only a source change rebuilds the feed). `tempo` acts
    /// as the playback rate and may change continuously.
    void startFile(std::uint64_t nodeId, const QString& filePath, bool loop,
                     double tempo);

    /// Start the camera (idempotent). NO-OP without `allowCamera()` in this
    /// app run. `deviceId` = QCameraDevice::id() as a UTF-8 string; an
    /// unknown ID starts nothing (no retry spam until the ID changes).
    void startCamera(std::uint64_t nodeId, const QString& deviceId);

    /// End and release the feed of the node (idempotent).
    void stop(std::uint64_t nodeId);

    /// End ALL feeds SYNCHRONOUSLY (main thread). Also sets the
    /// shutdown latch (no more restarts).
    void stopAll();

    /// Set the shutdown latch WITHOUT stopping — connected to aboutToQuit:
    /// from here on nothing starts any more, but the running camera stays
    /// alive until the GL/window teardown is through (S70: a DYING
    /// MF/D3D pipeline during the GL teardown jammed the GPU channel,
    /// the main thread hung in nvoglv64).
    void prepareQuit() { m_finished.store(true, std::memory_order_release); }

    /// Complete teardown of the service AFTER the window/GL teardown (called from
    /// Application::shutdown, between MainWindow and QApplication teardown):
    /// stopAll + orderly end of the converter thread.
    void shutDown();

    /// Did ANY Qt Multimedia feed run in this app run (camera OR
    /// file streaming OR a Settings test recording)? Controls the
    /// emergency exit in Application::shutdown.
    /// FINDING S71: the criterion used earlier, "camera ran", was too narrow —
    /// a run with a file-only feed hung just the same (log 00:28:55), because the
    /// converter blockage is not camera-specific. The test recording of the
    /// Settings panel reports itself via `rememberForeignFeed()`.
    [[nodiscard]] bool feedHasRun() const
    {
        return m_feedHasRun.load(std::memory_order_acquire);
    }

    /// Report a Qt Multimedia run outside this service (Settings
    /// test recording, see feedHasRun()).
    void rememberForeignFeed() { m_feedHasRun.store(true, std::memory_order_release); }

    /// Running image number of the feed (0 = none yet) — the cheap
    /// prior check: `lastFrame` is worthwhile only once it has changed
    /// (the conversion there is costly; lag finding S70).
    std::uint64_t frameNumber(std::uint64_t nodeId);

    /**
     * @brief Last image of the feed (RGBX8888, top-down)
     *
     * Converts the RAW frame stored most recently on the CALLER's thread
     * (render thread) — never on the GUI thread (lag finding S70). First
     * check via `frameNumber` whether there is a new frame at all.
     * @param frameNumber running image number (0 = none yet)
     * @return Null image as long as no frame has arrived or the conversion fails
     */
    QImage lastFrame(std::uint64_t nodeId, std::uint64_t* frameNumber = nullptr);

private:
    explicit LiveVideoFeed() = default;

    struct Feed;

    /// Run on the MEDIA THREAD (queued invoke from startFile/-Camera):
    /// all Qt Multimedia objects come into being there and also die there.
    void buildFile(std::uint64_t nodeId, const QString& filePath, bool loop,
                   double tempo);
    void buildCamera(std::uint64_t nodeId, const QString& deviceId);
    /// Disposes of stopped feeds (m_graveyard) on the media thread. The
    /// queued lambda of stop() deliberately carries NO ownership — if the
    /// event never lands (shutdown), stopAll() clears up. Otherwise the
    /// QCamera dies when the event queue is discarded (S70 finding #2).
    void clearGraveyard();
    /**
     * @brief Tear down an existing feed of this node according to the contract
     *
     * FINDING S71: `m_feeds[nodeId] = fresh` destroyed an old feed as a
     * side effect of the assignment — UNDER the mutex and without the shutdown contract.
     * Exactly the poisonous trigger: the QCamera dies while the converter is still
     * mapping its frames and at the same time waiting on the same mutex. Every
     * build* path therefore clears away the predecessor FIRST, without the mutex.
     */
    void cleanUpOldFeed(std::uint64_t nodeId);
    /// Register a build job; false = one is already running for this node
    /// on the same source (then do NOT queue again). See `m_inBuild`.
    bool reserveBuild(std::uint64_t nodeId, const QString& source);
    /// Deregister the build job (every exit of buildFile/buildCamera).
    void unregisterBuild(std::uint64_t nodeId);
    /**
     * @brief Shut down ONE feed according to the contract (MEDIA THREAD)
     *
     * The only allowed shutdown order (see SHUTDOWN CONTRACT above):
     * 1. set the dead flag — from now on every frame is left alone,
     * 2. disconnect the sink — no new frames arrive any more,
     * 3. `converterBarrier()` — a no-op on the media thread (no frame can
     *    run in parallel there), a safeguard for calls from outside,
     * 4. only THEN stop() and destruction of the Qt Multimedia objects.
     */
    void deactivateFeed(const std::shared_ptr<Feed>& feed);
    /**
     * @brief Ensure that no frame is being processed any more
     *
     * Fulfilled immediately on the media thread itself (the handler runs there,
     * it cannot run at the same time). From outside: post an empty lambda behind
     * the queue and wait for it (semaphore with timeout, no
     * nested event loop).
     */
    void converterBarrier(int maxMs);
    /// Sink connection: convert every image to RGBX8888 and store it in the
    /// feed under `mutex`. Sink and context live on the media thread — the
    /// delivery is therefore DIRECT and the conversion runs in the delivery context
    /// (S70: the only safe place for hardware frames).
    void connectSink(QVideoSink* sink, QMutex* mutex, QObject* context,
                       const std::shared_ptr<Feed>& feed);
    /// Execute on the media thread and wait for the completion message
    /// (semaphore + timeout, NOT BlockingQueued: a hanging
    /// media thread may delay the teardown, not jam it).
    /// @return false = timeout, the work is NOT confirmed
    bool onMediaThread(const std::function<void()>& work, int maxMs);

    QMutex m_mutex;
    std::unordered_map<std::uint64_t, std::shared_ptr<Feed>> m_feeds;
    /// BUILD LATCH (finding S71): running build job per node (value =
    /// target source). The render thread calls `start*` in EVERY frame; until the
    /// queued build is through, the feed is not yet in `m_feeds` — without
    /// this latch every frame would queue another build job, and
    /// each of them clears away (cleanUpOldFeed) the camera just
    /// built: an endless loop of setup and teardown that blocks the media
    /// thread and never lets the camera come up.
    std::unordered_map<std::uint64_t, QString> m_inBuild;
    /// Stopped feeds until they are disposed of on the media thread
    std::vector<std::shared_ptr<Feed>> m_graveyard;
    /// MEDIA THREAD (rework S71): carries the COMPLETE Qt Multimedia side —
    /// setup, frame processing and teardown of all feeds. The main thread
    /// only issues jobs (see SINGLE-THREAD OWNERSHIP in the file header).
    QThread* m_mediaThread = nullptr;
    QObject* m_mediaContext = nullptr;  ///< Job context on m_mediaThread
    std::atomic<bool> m_cameraAllowed{false};
    std::atomic<bool> m_feedHasRun{false};  ///< see feedHasRun()
    /// Shutdown latch (S70): after stopAll() NOTHING may start any more —
    /// the render thread goes on calling start*() until the window teardown and
    /// would otherwise queue a fresh camera pipeline in the middle of the teardown
    /// (the main thread hung in nvoglv64: MF start against GL teardown).
    std::atomic<bool> m_finished{false};
};

} // namespace lumi::services
