/**
 * @file ImageSource.hpp
 * @brief Composer: the composition as an image source of the app
 *        (docs/ui/Composer_Konzept.md §5, §12.2 seam R3, stage C2a)
 *
 * The image source puts itself in the place of the one renderer via the Composer
 * seam R3: the render thread calls it for each frame, it asks its clock for the
 * position, lets the playback compute the image of this position and draws
 * the mix into the window. It passes audio data on to the renderers of the
 * clips.
 *
 * **If the clock is stopped, the clips are stopped:** they are only computed if the clock
 * is running or position, size or composition have changed. Otherwise
 * the last mix is shown once more. **The karaoke layer keeps
 * running meanwhile** — also in a gap and after the end of the composition.
 *
 * Threads: `initialize` / `render` / `resize` / `cleanup` and the
 * audio calls come from the render thread. The control (`setComposition`,
 * `clock()`, info) is called by the GUI thread — **under the render mutex** of the
 * facade, like every access to a running visualizer.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"
#include "composer/Clock.hpp"
#include "composer/Playback.hpp"
#include "visualizers/IVisualizer.hpp"

#include <QElapsedTimer>
#include <QSize>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

class MultiEffectVisualizer;

namespace lumi::composer
{

class Playback;

/// What the image source records over its runtime (C2a, measurement). The times
/// are on the CPU side — how long the GL calls take, not how long the GPU
/// computes; the GPU load is shown by the frame rate with Frame Mode Unlimited.
struct Measurement
{
    int images = 0;               ///< frames actually computed
    double durationSeconds = 0.0;   ///< from the first to the last computed frame
    double computeSumMs = 0.0;  ///< Playback: compute and mix clips
    double computeMaxMs = 0.0;
    std::int64_t computeMaxPositionMs = 0;  ///< Position of the longest frame
    double firstFrameMs = 0.0;            ///< includes the creation of the first renderers
    double laterMaxMs = 0.0;            ///< longest frame AFTER the first (jerk when warming up)
    std::int64_t laterMaxPositionMs = 0;
    double drawSumMs = 0.0;         ///< the mix into the target
    double drawMaxMs = 0.0;
    int drawn = 0;
    int rendererMax = 0;  ///< highest number of simultaneous renderers (including the karaoke carrier)
    /// Free graphics memory according to the driver (GL_NVX_gpu_memory_info), in kB;
    /// negative = the driver does not report it. The value covers the whole
    /// system — other programs count too.
    int memoryFreeBeforeKb = -1;
    int memoryFreeLowestKb = -1;
    int memoryTotalKb = -1;
    /// Every frame after the first that took longer than `kLongMs`: position
    /// and duration (at most `kLongFramesMax` entries, after that they are only counted).
    static constexpr double kLongMs = 50.0;
    static constexpr int kLongFramesMax = 40;
    struct LongFrame
    {
        std::int64_t positionMs = 0;
        double ms = 0.0;
        int renderer = 0;  ///< renderers after this frame
    };
    std::vector<LongFrame> longFrames;
    int longFramesTotal = 0;
    QString gpu;      ///< GL_RENDERER — the GPU the measurement ran on
    QSize size;    ///< image size of the last computed frame

    [[nodiscard]] double computeMeanMs() const { return images > 0 ? computeSumMs / images : 0.0; }
    [[nodiscard]] double drawMeanMs() const
    {
        return drawn > 0 ? drawSumMs / drawn : 0.0;
    }
    /// The summary as lines for the log.
    [[nodiscard]] QStringList alsText() const;
};

class ImageSource : public IVisualizer
{
public:
    ImageSource();
    /// With its own clock (test: replaceable time source).
    explicit ImageSource(Clock clock);
    ~ImageSource() override;
    ImageSource(const ImageSource&) = delete;
    ImageSource& operator=(const ImageSource&) = delete;

    // --- Control (GUI thread, under the render mutex) ----------------------

    /// New composition: the clock stops at the start, its length is that of the
    /// composition. The renderers of the old one are unloaded with the next frame
    /// (that needs the GL context).
    void setComposition(Composition composition);
    /// Editing (C3a): the same composition in a changed version — the clock
    /// keeps its position and run state, the clips keep their renderers (C3c).
    void replaceComposition(Composition composition);
    [[nodiscard]] Clock& clock() { return m_clock; }
    [[nodiscard]] const Clock& clock() const { return m_clock; }

    /// Where the mixed image is drawn. Default (negative): the default
    /// framebuffer of the context, i.e. the window.
    void setTarget(int framebuffer) { m_target = framebuffer; }

    // --- State of the clock for the display (C2b) — readable WITHOUT mutex --
    /// Records the state of the clock. Called by the render thread per frame and by
    /// the GUI side after every intervention in the clock (under the render mutex).
    void mirrorState()
    {
        m_stateStamp.store(wallClockMs());
        m_statePosition.store(m_clock.positionMs());
        m_stateRunning.store(m_clock.running());
        m_stateAtEnd.store(m_clock.atEnd());
        m_stateLength.store(m_clock.lengthMs());
        m_stateLoop.store(m_clock.loop());
        m_stateSecond.store(m_clock.secondPositionMs());
        m_stateOverlap.store(m_clock.overlapMs());
        m_stateWrapped.store(m_clock.wrapped());
    }
    [[nodiscard]] std::int64_t statePositionMs() const { return m_statePosition.load(); }
    /// The position in the rear window that runs at the same time in the loop
    /// (overlap, S99); -1 = none.
    [[nodiscard]] std::int64_t stateSecondPositionMs() const { return m_stateSecond.load(); }
    /// Length and effective overlap as the clock has them — for the display.
    [[nodiscard]] std::int64_t stateLengthMs() const { return m_stateLength.load(); }
    [[nodiscard]] std::int64_t stateOverlapMs() const { return m_stateOverlap.load(); }
    /// Both positions NOW, extrapolated from the mirrored state.
    struct Positions
    {
        std::int64_t positionMs = 0;
        std::int64_t secondMs = -1;
        std::int64_t wrapInMs = -1;  ///< until the loop wraps around; -1 = it does not
    };
    [[nodiscard]] Positions statePositionsNow() const
    {
        Positions now{m_statePosition.load(), m_stateSecond.load(), -1};
        if (!m_stateRunning.load()) return now;
        const std::int64_t raw = now.positionMs + std::max<std::int64_t>(0, wallClockMs() - m_stateStamp.load());
        const std::int64_t length = m_stateLength.load();
        if (length <= 0) return {raw, -1, -1};
        if (!m_stateLoop.load()) return {std::min(raw, length), -1, -1};
        const std::int64_t window = m_stateOverlap.load();
        const std::int64_t roundTrip = length - window;
        now.positionMs = raw % roundTrip;
        // if the loop has wrapped since the last frame, the end is here now
        const bool endReached = m_stateWrapped.load() || raw >= roundTrip;
        now.secondMs = window > 0 && endReached && now.positionMs < window ? now.positionMs + roundTrip : -1;
        now.wrapInMs = roundTrip - now.positionMs;
        return now;
    }
    /// The position of the clock NOW, extrapolated from the mirrored state —
    /// for the audio (C5b). The mirrored state is as old as the last frame;
    /// if the render thread is computing a long one (a preset loads), the
    /// position would lag by its duration, and the audio would be set to a
    /// stale position (finding in the listening test S98, in the log next to
    /// "RenderThread: render 139 ms"). Applies to the default wall clock.
    [[nodiscard]] std::int64_t statePositionNowMs() const { return statePositionsNow().positionMs; }
    [[nodiscard]] bool stateRunning() const { return m_stateRunning.load(); }
    /// The clock has come to a stop at the end by itself.
    [[nodiscard]] bool stateAtEnd() const { return m_stateAtEnd.load(); }

    // --- Pinning a clip for Effect Chain (C3c) — GUI under the mutex ---
    //
    // Procedure on the GUI side: `pinClip` (request) → wait until `pinApplied`
    // → `pinnedRenderer` (protected from then on) → bind the user interface
    // to it. To detach: first bind the user interface elsewhere, then `releaseHold`.

    /// Pin this clip: it keeps a renderer even when it is not running.
    /// (-1, -1) = none. Takes effect with the next frame.
    void pinClip(int channel, int clip);
    /// Has the render thread already processed the last request (and a waiting
    /// version of the composition)? Readable WITHOUT mutex.
    [[nodiscard]] bool pinApplied() const { return m_appliedNumber.load() == m_requestNumber.load(); }
    /// The renderer of the pinned clip, nullptr = none (yet). What is handed out
    /// here is not deleted by the image source until `releaseHold` has been
    /// called — not even when its clip disappears or the GL context goes away.
    [[nodiscard]] MultiEffectVisualizer* pinnedRenderer();
    /// The same pointer, for comparison only: nothing is protected by it.
    [[nodiscard]] const MultiEffectVisualizer* pinnedRendererViewOnly() const;
    /// The user interface is no longer attached to the renderer handed out.
    void releaseHold();
    /// The chain of the pinned clip was saved under this name (C3c step 2) —
    /// call BEFORE `replaceComposition` with the new link, then the clip keeps
    /// its renderer.
    void renamePinnedClip(const QString& file);
    /// Counts every time the pinned clip has a different renderer than in the
    /// frame before (also: none any more). Readable WITHOUT mutex.
    [[nodiscard]] int pinRevision() const { return m_pinRevision.load(); }

    // --- Info (state of the last frame) ------------------------------------
    [[nodiscard]] std::int64_t lastPositionMs() const { return m_lastPosition; }
    [[nodiscard]] int rendererCount() const;
    [[nodiscard]] int mixedClips() const;
    /// Was the karaoke layer on top of the mixed image in the last frame?
    [[nodiscard]] bool karaokeOverlaid() const;
    /// The karaoke layer of the app (S101) — GUI under the mutex. The carrier
    /// of the playback receives it with the next frame, also again after a
    /// loss of the GL context.
    void setKaraokeLayer(lumi::multieffect::ChainNode layer);
    /// The renderer that computes the karaoke layer — for viewing only (tests).
    [[nodiscard]] const MultiEffectVisualizer* karaokeHolderViewOnly() const;
    /// What was noticed while sanitizing and while creating the renderers.
    [[nodiscard]] QStringList report() const;
    /// How many frames were really computed (not just shown once more).
    [[nodiscard]] int computedFrames() const { return m_computed; }
    /// Times, renderers and graphics memory since this image source was created.
    [[nodiscard]] const Measurement& measurement() const { return m_measurement; }
    /// The start-up per clip as lines for the log: loading, creating, first and
    /// second frame — one line per created renderer of the running composition.
    [[nodiscard]] QStringList startUpText() const;
    /// How often audio data was passed to a renderer (test).
    [[nodiscard]] int debugAudioPassed() const { return m_audioPassed; }

    // --- IVisualizer -------------------------------------------------------
    [[nodiscard]] QString visualizerId() const override { return QStringLiteral("composer"); }
    [[nodiscard]] QString visualizerName() const override { return QStringLiteral("Composer"); }
    [[nodiscard]] QString visualizerDescription() const override
    {
        return QStringLiteral("Plays a composition: visual clips on channels, mixed over time");
    }

    void initialize() override;
    void render(float deltaTime) override;
    void resize(const QSize& size) override;
    void cleanup() override;
    [[nodiscard]] bool isInitialized() const override { return m_created; }

    void updateSpectrum(const float* spectrum, int count) override;
    void updateWaveform(const float* waveform, int count) override;
    void updateAudioStereo(const float* specInterleaved, int binsPerCh,
                           const float* waveInterleaved, int frames, int channels) override;

private:
    /// Renderers added since the last frame receive the most recently passed
    /// audio data — otherwise they wait until the next snapshot.
    void supplyNew();
    void passAll(MultiEffectVisualizer& renderer);

    Clock m_clock;
    [[nodiscard]] static std::int64_t wallClockMs()
    {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
    std::atomic<std::int64_t> m_statePosition{0};
    std::atomic<std::int64_t> m_stateStamp{0};
    std::atomic<std::int64_t> m_stateLength{0};
    std::atomic<bool> m_stateLoop{false};
    std::atomic<std::int64_t> m_stateSecond{-1};
    std::atomic<std::int64_t> m_stateOverlap{0};
    std::atomic<bool> m_stateWrapped{false};
    std::atomic<bool> m_stateRunning{false};
    std::atomic<bool> m_stateAtEnd{false};
    std::unique_ptr<Playback> m_playback;  ///< lives between initialize and cleanup
    Composition m_pending;                     ///< set, but not yet adopted
    bool m_newComposition = false;
    bool m_replaceOnly = false;  ///< the waiting one is the edited version of the running one

    // the pinned clip (C3c)
    int m_pinnedChannel = -1;  ///< the request of the GUI
    int m_pinnedClip = -1;
    ParkingSlot m_park;
    bool m_clearParking = false;  ///< the parked renderer is free: delete it with the next frame
    bool m_sameAfterCreation = false;  ///< after cleanup the same composition waits again
    std::atomic<int> m_requestNumber{0};     ///< counts requests and new versions (GUI)
    std::atomic<int> m_appliedNumber{0};  ///< what the render thread has processed of them
    std::atomic<int> m_pinRevision{0};
    MultiEffectVisualizer* m_lastPinned = nullptr;  ///< only for comparison, never use it
    QStringList m_sanitizeReport;
    QStringList m_lastStartUp;  ///< start-up lines of the clips at the last cleanup

    QSize m_size;
    QSize m_lastSize;
    std::int64_t m_lastPosition = -1;
    bool m_frameValid = false;  ///< the mixer holds a valid image
    bool m_lastKaraoke = false;  ///< was the karaoke layer present in the last computed frame?
    std::optional<lumi::multieffect::ChainNode> m_karaokeLayer;  ///< the layer of the app (S101)
    bool m_karaokeLayerNew = false;  ///< the playback does not have it yet
    bool m_created = false;
    int m_target = -1;
    int m_computed = 0;
    int m_audioPassed = 0;
    Measurement m_measurement;
    QElapsedTimer m_runtime;  ///< from the first computed frame on

    // most recently passed audio data
    std::vector<float> m_spectrum;
    std::vector<float> m_waveform;
    std::vector<float> m_spectrumStereo;
    std::vector<float> m_waveStereo;
    int m_stereoBins = 0;
    int m_stereoFrames = 0;
    int m_stereoChannels = 0;
    std::vector<MultiEffectVisualizer*> m_supplied;  ///< renderers of the last frame
};

}  // namespace lumi::composer
