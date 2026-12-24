/**
 ****************************************************************************************
 * @file   VideoFrameCache.cpp
 * @brief  Implementation des frame-genauen Video-Decoder-Caches (Qt Multimedia)
 *
 * @author Patrik Neunteufel
 * @date   Juli 2026 (fps-Feld August 2026, S70)
 * @version 1.1.0
 ****************************************************************************************
 */

#include "services/VideoFrameCache.hpp"

#include "services/VideoFrameUtil.hpp"  // toImage-Ersatz (Befund S70)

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

/// Auf ein Signal warten, hoechstens `ms` Millisekunden; false = Timeout.
/// Verschachtelte Event-Loop auf dem Decoder-Thread (QMediaPlayer braucht eine).
/// `abbruch` wird zyklisch geprueft: `QThread::quit()` beendet eine
/// VERSCHACHTELTE Loop nicht — ohne diesen Wachtimer haengt der Abbau bis zum
/// vollen Timeout (Lebenszyklus-Vertrag 6.4.3, Befund S71).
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
constexpr qint64 kMaxBytes = 256ll * 1024 * 1024;  ///< dekodierte Frames gesamt

} // namespace

VideoFrameCache& VideoFrameCache::instance()
{
    static VideoFrameCache* s_instance = [] {
        auto* c = new VideoFrameCache();
        // LAG-BEFUND S70: der Vollausbau eines laengeren Videos (Seek je
        // Frame + verschachtelte Event-Loops) fror auf dem Main-Thread das
        // UI ein (Drag&Drop tot). Das Dekodieren laeuft deshalb auf einem
        // EIGENEN Decoder-Thread mit Event-Loop; QMediaPlayer lebt dort.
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
    // Abbruch ZUERST: der Decoder verlaesst auch eine verschachtelte
    // Event-Loop (Wachtimer in warteAuf) — quit() alleine taete das nicht.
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
    // Laden auf dem Main-Thread anstossen (dort laeuft die Event-Loop)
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

    // Auf die Medien-Analyse warten (FFmpeg oeffnet + parst asynchron)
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

    // Frame-Zahl aus Bildrate x Dauer (Frame-Schritt: wir holen jeden Frame
    // per Seek — deterministisch, unabhaengig von der Abspielgeschwindigkeit)
    double fps = mediaPlayer.metaData().value(QMediaMetaData::VideoFrameRate).toDouble();
    if (fps <= 0.0 || fps > 240.0) fps = 25.0;
    const qint64 durationMs = mediaPlayer.duration();
    const int n = std::clamp(
        static_cast<int>(durationMs * fps / 1000.0 + 0.5), 1, kMaxFrames);

    mediaPlayer.pause();  // Decoder scharf stellen, Position steuerbar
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
        // Frame-Mitte anfahren, damit Rundung nicht auf die Frame-Grenze faellt
        const qint64 target = static_cast<qint64>((i + 0.5) * 1000.0 / fps);
        mediaPlayer.setPosition(std::min(target, durationMs - 1));
        if (!waitFor(&sink, &QVideoSink::videoFrameChanged, 3000, &m_cancel))
            break;
        const QVideoFrame frame = sink.videoFrame();
        if (!frame.isValid()) break;
        // S70: map()+Rohbytes statt toImage() — das liefert unter Qt 6.10.1
        // schwarze Bilder (Befund-Doku: VideoFrameUtil.hpp).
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
    clip->fps = fps;  // vor dem Umschalten schreiben (Leser-Vertrag s. Clip)
    clip->status.store(DONE);
}

} // namespace lumi::services
