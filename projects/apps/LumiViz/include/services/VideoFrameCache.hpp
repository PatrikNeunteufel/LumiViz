/**
 ****************************************************************************************
 * @file   VideoFrameCache.hpp
 * @brief  Frame-accurate video decoder cache via Qt Multimedia (FFmpeg backend)
 *
 * @author Patrik Neunteufel
 * @date   July 2026 (fps field + decoder thread August 2026, S70/S71)
 * @version 1.3.0
 *
 * @details
 * Stage 1 of the video path (decision S59): the AVS `avi` node still
 * prefers to decode via VfW (bit-faithful to the reference) — but if VfW fails
 * on the codec (64-bit Windows no longer knows old codecs such as Indeo 3.2),
 * this cache steps in: it decodes the file ONCE completely into
 * a frame list from which the node reads deterministically BY INDEX —
 * the frame step requirement of the exploration (Offene_Punkte §7): Qt delivers
 * frames clock-driven, reproducible runs need index access.
 *
 * Threading: `hole()` is suitable for the render thread (mutex + queued invoke);
 * since S70 decoding runs on a decoder thread of its OWN with an
 * event loop (QMediaPlayer needs one — but not that of the GUI:
 * fully decoding a longer video on the main thread froze the UI,
 * lag finding S70). The caller polls `Clip::status` and reads `frames`
 * only at DONE — after that the clip is immutable. `cancel()`
 * cancels running load operations — also from within a NESTED
 * event loop (guard timer in `waitFor`; `QThread::quit()` does NOT end such a
 * loop). The thread teardown runs via `shutDown()` from
 * `Application::shutdown()`, not via an aboutToQuit lambda
 * (lifecycle contract 6.1, docs/core-services/Bootstrap_Integration.md).
 ****************************************************************************************
 */

#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QString>

#include <atomic>
#include <memory>
#include <vector>

class QThread;

namespace lumi::services {

/**
 * @class VideoFrameCache
 * @brief Decodes video files once into QImage lists (one clip per path)
 */
class VideoFrameCache : public QObject
{
    // deliberately WITHOUT Q_OBJECT: no own signals/slots — the queued invoke
    // uses the lambda overload, waiting for signals uses foreign QObjects
public:
    /// State of a clip (values of Clip::status)
    enum Status
    {
        LOADING = 0,
        DONE = 1,
        LOAD_FAILED = -1
    };

    struct Clip
    {
        /// RGBX8888, top-down; read only when status == DONE (immutable
        /// after that — loading writes only BEFORE switching over)
        std::vector<QImage> frames;
        /// Frame rate of the source (S70, for playback at the original tempo); like
        /// `frames` read only after DONE. 25 = fallback value of the loading.
        double fps = 25.0;
        std::atomic<int> status{LOADING};
    };

    static VideoFrameCache& instance();

    /**
     * @brief Trigger loading (once per path) and return the clip
     * @return never nullptr; poll the state via Clip::status
     */
    std::shared_ptr<Clip> fetch(const QString& filePath);

    /// Cancel running load operations (the clip becomes FAILED).
    void cancel() { m_cancel.store(true, std::memory_order_release); }

    /// Cancel + orderly end of the decoder thread. Called from
    /// `Application::shutdown()` — deliberately NOT via an aboutToQuit lambda:
    /// the teardown position must be fixed and must not depend on
    /// when the service happened to be needed first
    /// (lifecycle contract 6.1, docs/core-services/Bootstrap_Integration.md).
    void shutDown();

private:
    explicit VideoFrameCache() = default;

    /// Runs on the decoder thread (queued invoke from hole(); S70)
    void load(const QString& filePath, std::shared_ptr<Clip> clip);

    QMutex m_mutex;
    QHash<QString, std::shared_ptr<Clip>> m_clips;
    std::atomic<bool> m_cancel{false};  ///< see cancel()
    QThread* m_thread = nullptr;          ///< Decoder thread, see shutDown()
};

} // namespace lumi::services
