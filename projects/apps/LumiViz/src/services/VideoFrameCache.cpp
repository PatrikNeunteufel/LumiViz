/**
 ****************************************************************************************
 * @file   VideoFrameCache.cpp
 * @brief  Implementation of the frame-accurate video decoder cache (Qt Multimedia)
 *
 * @author Patrik Neunteufel
 * @date   July 2026 (fps field August 2026, S70)
 * @version 1.1.0
 ****************************************************************************************
 */

#include "services/VideoFrameCache.hpp"

#include "services/VideoFrameUtil.hpp"  // toImage replacement (finding S70)

#include <QCoreApplication>
#include <QEventLoop>
#include <QMediaMetaData>
#include <QMediaPlayer>
#include <QThread>
#include <QTimer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>

#include <algorithm>
#include <cstdio>

namespace lumi::services {

namespace {

/// Wait for a signal, at most `ms` milliseconds; false = timeout.
/// Nested event loop on the decoder thread (QMediaPlayer needs one).
/// `cancel` is checked cyclically: `QThread::quit()` does not end a
/// NESTED loop — without this guard timer the teardown hangs until the
/// full timeout (lifecycle contract 6.4.3, finding S71).
template <typename Sender, typename Signal>
bool waitFor(Sender* sender, Signal signal, int ms,
              const std::atomic<bool>* cancel = nullptr)
{
    QEventLoop loop;
    bool fired = false;
    QObject::connect(sender, signal, &loop, [&loop, &fired] {
        fired = true;
        loop.quit();
    });
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    QTimer guardTimer;
    if (cancel != nullptr)
    {
        QObject::connect(&guardTimer, &QTimer::timeout, &loop, [&loop, cancel] {
            if (cancel->load(std::memory_order_acquire)) loop.quit();
        });
        guardTimer.start(50);
    }
    loop.exec();
    return fired;
}

constexpr int kMaxFrames = 4096;
constexpr qint64 kMaxBytes = 256ll * 1024 * 1024;  ///< total number of decoded frames

} // namespace

VideoFrameCache& VideoFrameCache::instance()
{
    static VideoFrameCache* s_instance = [] {
        auto* c = new VideoFrameCache();
        // LAG FINDING S70: fully decoding a longer video (one seek per
        // frame + nested event loops) on the main thread froze the
        // UI (drag&drop dead). Decoding therefore runs on a decoder thread of its
        // OWN with an event loop; QMediaPlayer lives there.
        if (QCoreApplication::instance() != nullptr)
        {
            auto* thread = new QThread();
            thread->setObjectName(QStringLiteral("VideoFrameCache"));
            thread->start();
            c->moveToThread(thread);
            c->m_thread = thread;
        }
        return c;
    }();
    return *s_instance;
}

void VideoFrameCache::shutDown()
{
    // Cancel FIRST: the decoder also leaves a nested
    // event loop (guard timer in waitFor) — quit() alone would not do that.
    cancel();
    if (m_thread == nullptr || !m_thread->isRunning()) return;
    m_thread->quit();
    if (!m_thread->wait(5000))
    {
        std::fprintf(stderr,
                     "[VideoFrameCache] Decoder-Thread endete nicht in 5 s\n");
    }
}

std::shared_ptr<VideoFrameCache::Clip> VideoFrameCache::hole(const QString& filePath)
{
    QMutexLocker lock(&m_mutex);
    auto it = m_clips.find(filePath);
    if (it != m_clips.end()) return it.value();

    auto clip = std::make_shared<Clip>();
    m_clips.insert(filePath, clip);
    // Trigger loading on the main thread (the event loop runs there)
    QMetaObject::invokeMethod(
        this, [this, filePath, clip] { load(filePath, clip); }, Qt::QueuedConnection);
    return clip;
}

void VideoFrameCache::load(const QString& filePath, std::shared_ptr<Clip> clip)
{
    QMediaPlayer mediaPlayer;
    QVideoSink sink;
    mediaPlayer.setVideoSink(&sink);
    mediaPlayer.setSource(QUrl::fromLocalFile(filePath));

    // Wait for the media analysis (FFmpeg opens + parses asynchronously)
    const auto loaded = [&mediaPlayer] {
        const auto st = mediaPlayer.mediaStatus();
        return st == QMediaPlayer::LoadedMedia || st == QMediaPlayer::BufferedMedia ||
               st == QMediaPlayer::InvalidMedia;
    };
    for (int attempt = 0; attempt < 100 && !loaded(); ++attempt)
    {
        if (m_cancel.load(std::memory_order_acquire)) break;
        if (!waitFor(&mediaPlayer, &QMediaPlayer::mediaStatusChanged, 100, &m_cancel))
            break;
    }
    if (m_cancel.load(std::memory_order_acquire))
    {
        std::fprintf(stderr, "[VideoFrameCache] Laden abgebrochen: %s\n",
                     qPrintable(filePath));
        clip->status.store(LOAD_FAILED);
        return;
    }
    if (mediaPlayer.mediaStatus() == QMediaPlayer::InvalidMedia ||
        mediaPlayer.duration() <= 0)
    {
        std::fprintf(stderr, "[VideoFrameCache] nicht dekodierbar: %s\n",
                     qPrintable(filePath));
        clip->status.store(LOAD_FAILED);
        return;
    }

    // Number of frames from frame rate x duration (frame step: we fetch every frame
    // by seek — deterministic, independent of the playback speed)
    double fps = mediaPlayer.metaData().value(QMediaMetaData::VideoFrameRate).toDouble();
    if (fps <= 0.0 || fps > 240.0) fps = 25.0;
    const qint64 durationMs = mediaPlayer.duration();
    const int n = std::clamp(
        static_cast<int>(durationMs * fps / 1000.0 + 0.5), 1, kMaxFrames);

    mediaPlayer.pause();  // Arm the decoder, position controllable
    qint64 bytes = 0;
    for (int i = 0; i < n; ++i)
    {
        if (m_cancel.load(std::memory_order_acquire))
        {
            std::fprintf(stderr, "[VideoFrameCache] Laden abgebrochen: %s\n",
                         qPrintable(filePath));
            clip->status.store(LOAD_FAILED);
            return;
        }
        // Go to the center of the frame so that rounding does not hit the frame boundary
        const qint64 target = static_cast<qint64>((i + 0.5) * 1000.0 / fps);
        mediaPlayer.setPosition(std::min(target, durationMs - 1));
        if (!waitFor(&sink, &QVideoSink::videoFrameChanged, 3000, &m_cancel))
            break;
        const QVideoFrame frame = sink.videoFrame();
        if (!frame.isValid()) break;
        // S70: map()+raw bytes instead of toImage() — the latter delivers
        // black images under Qt 6.10.1 (finding documented in VideoFrameUtil.hpp).
        QImage img = videoFrameToImage(frame);
        if (img.isNull()) break;
        bytes += static_cast<qint64>(img.width()) * img.height() * 4;
        if (bytes > kMaxBytes)
        {
            std::fprintf(stderr,
                         "[VideoFrameCache] %s: Frame-Cache-Limit erreicht "
                         "(%d/%d Frames)\n",
                         qPrintable(filePath), i, n);
            break;
        }
        clip->frames.push_back(std::move(img));
    }

    if (clip->frames.empty())
    {
        std::fprintf(stderr, "[VideoFrameCache] keine Frames aus: %s\n",
                     qPrintable(filePath));
        clip->status.store(LOAD_FAILED);
        return;
    }
    std::printf("[VideoFrameCache] %s: %zu Frames @ %.3f fps dekodiert\n",
                qPrintable(filePath), clip->frames.size(), fps);
    clip->fps = fps;  // write before switching over (reader contract, see Clip)
    clip->status.store(DONE);
}

} // namespace lumi::services
