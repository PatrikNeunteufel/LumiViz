/**
 * @file Playback.hpp
 * @brief Composer: turn a composition at a position of the timeline into an
 *        image (docs/ui/Composer_Konzept.md §5, stage C1b)
 *
 * One renderer per running clip; the mixer combines their images from bottom to
 * top in channel order, each clip with the level from its curve and its blend
 * mode. The background is black.
 *
 *  - **Pre-warming:** shortly before its start the renderer of a clip is
 *    created and computes one frame — the compiling does not fall into the
 *    first visible moment.
 *  - **Unloading:** when a clip ends (or the position jumps away), its renderer
 *    is thrown away. When it is entered again, it starts fresh.
 *  - **Karaoke layer:** the renderers of the clips omit it; a renderer of its own
 *    computes it, and it is placed once on top of the mixed image.
 *
 * No panel, no clock: whoever draws states the position. Needs a current GL
 * context — also on destruction.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"
#include "composer/Mixer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

#include <QSize>
#include <QStringList>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class MultiEffectVisualizer;

namespace lumi::composer
{

/// What creating a renderer cost (C2a, measurement). On the CPU side: how long
/// the calls take — depending on the driver, compiling the shaders happens
/// during creation or in the first frame.
struct StartUp
{
    int channel = 0;
    int clip = 0;
    QString file;
    std::int64_t positionMs = 0;  ///< position of the timeline at creation
    bool prewarmed = false;   ///< created before the start (otherwise on entering)
    double loadMs = 0.0;       ///< read the file, build the chain, compile the scripts (without GL)
    double creationMs = 0.0;     ///< initialize + resize (GL)
    double firstFrameMs = 0.0;
    double secondFrameMs = 0.0;  ///< 0 = not computed yet

    [[nodiscard]] double sumMs() const { return loadMs + creationMs + firstFrameMs; }
};

/// A renderer the user interface is attached to (C3c) must not disappear while
/// the user interface has it: what the playback drops is parked here — GL cleaned
/// up, the object with its chain alive. It is deleted only when the user
/// interface has released it.
struct ParkingSlot
{
    MultiEffectVisualizer* protectedRenderer = nullptr;      ///< the user interface has this one
    std::unique_ptr<MultiEffectVisualizer> parked;   ///< cleaned up but alive
    bool adoptable = false;  ///< the parked one belongs to the pinned clip: the clip gets it back
};

class Playback
{
public:
    Playback();
    ~Playback();
    Playback(const Playback&) = delete;
    Playback& operator=(const Playback&) = delete;

    /// New composition: all renderers are unloaded.
    void setComposition(Composition composition);
    /// Editing (C3c): the same composition in a changed version. A renderer stays if
    /// its clip — the same file — still exists, even in a different slot; the visual
    /// then continues without restarting. Only one that has no clip any more is
    /// unloaded.
    void replaceComposition(Composition composition);
    [[nodiscard]] const Composition& composition() const { return m_composition; }

    /// A clip is pre-warmed this long before its start (default 2 s; 0 = never).
    void setPreRollMs(std::int64_t ms) { m_preRollMs = ms < 0 ? 0 : ms; }
    [[nodiscard]] std::int64_t preRollMs() const { return m_preRollMs; }

    /// Compute the image of the position `positionMs`. `deltaSeconds` is the time
    /// since the last frame (for the motion in the visuals; the LEVELS come from the
    /// position alone). false = the mixer could not be created. The result is held
    /// by `mixer()`.
    ///
    /// `clipsStopped` (the clock is stopped): the clips are not computed again —
    /// their last frame is mixed once more —, but the karaoke layer continues with
    /// `deltaSeconds` (finding Patrik S94: the lyrics must not freeze when the
    /// composition holds or is over).
    ///
    /// `loop` (overlap in the loop, S99): see `LoopPlacement`.
    using LoopPlacement = lumi::composer::LoopPlacement;
    bool render(std::int64_t positionMs, float deltaSeconds, QSize size,
                 bool clipsStopped = false, LoopPlacement loop = {});
    [[nodiscard]] Mixer& mixer() { return m_mixer; }

    /// Throw away all renderers (e.g. before the GL context goes away).
    void unloadAll();

    // --- Info (panel, tests) -----------------------------------------------
    [[nodiscard]] int rendererCount() const
    {
        return static_cast<int>(m_runs.size() + m_freshRuns.size());
    }
    /// The second, freshly started instance of a clip that lies in both windows of
    /// the loop (`Composition::visualsOverlap`, S99); nullptr = it has none.
    [[nodiscard]] MultiEffectVisualizer* secondRendererOf(int channel, int clip) const
    {
        const auto place = m_freshRuns.find({channel, clip});
        return place != m_freshRuns.end() ? place->second.renderer.get() : nullptr;
    }
    /// Clips that were mixed in the last frame.
    [[nodiscard]] int mixedClips() const { return m_mixed; }
    /// Does the clip currently have a renderer (running or pre-warmed)?
    [[nodiscard]] bool hasRenderer(int channel, int clip) const
    {
        return m_runs.count({channel, clip}) != 0;
    }
    /// The renderer of the clip, nullptr = it currently has none.
    [[nodiscard]] MultiEffectVisualizer* rendererOf(int channel, int clip) const
    {
        const auto place = m_runs.find({channel, clip});
        return place != m_runs.end() ? place->second.renderer.get() : nullptr;
    }
    // --- A clip that is pinned (C3c: Effect Chain is attached to it) -----------

    /// Pin the clip: it always has a renderer, even when it is not currently running,
    /// and that one is not unloaded. (-1, -1) = none. When editing
    /// (`replaceComposition`) the pin follows its renderer.
    /// `otherClip` false: the same clip as before (a new playback after the loss of
    /// the GL context) — a parked renderer remains its own.
    void setPinned(int channel, int clip, bool otherClip = true);
    [[nodiscard]] std::pair<int, int> fixed() const { return m_pinned; }
    /// The chain of the pinned clip was saved under this name: from now on its
    /// renderer belongs to this file. This way the clip keeps it when the version of
    /// the composition with the new link arrives right after.
    void renamePinnedClip(const QString& file);
    /// Where a protected renderer stays when the playback drops it (the owner is the
    /// image source).
    void setParkingSlot(ParkingSlot* parkingSlot) { m_park = parkingSlot; }

    /// Was the karaoke layer on top of the mixed image in the last frame?
    [[nodiscard]] bool karaokeOverlaid() const { return m_karaokeOverlaid; }
    /// The karaoke layer of the app (S101): the carrier gets it inserted with the
    /// next frame — and again when it is recreated. The nodes keep their ids, so
    /// that the image of the trail survives a setting change. Without this call the
    /// carrier shows what was in the store at creation.
    void setKaraokeLayer(lumi::multieffect::ChainNode layer)
    {
        m_karaokeLayer = std::move(layer);
        m_karaokeLayerNew = true;
    }
    /// The renderer that computes the karaoke layer — for viewing only (tests);
    /// nullptr as long as the layer is off.
    [[nodiscard]] const MultiEffectVisualizer* karaokeHolder() const { return m_karaokeHolder.get(); }
    /// What went wrong while creating the renderers (missing / unreadable files).
    [[nodiscard]] const QStringList& report() const { return m_report; }
    /// Every renderer created for this composition, in the order of creation — also
    /// those already unloaded again.
    [[nodiscard]] const std::vector<StartUp>& startUps() const { return m_startUps; }

    /// Visit every existing renderer — e.g. to pass audio data.
    void forEachRenderer(const std::function<void(MultiEffectVisualizer&)>& action);

private:
    struct Run
    {
        std::unique_ptr<MultiEffectVisualizer> renderer;
        Canvas canvas;
        bool defective = false;  ///< file could not be loaded — do not try again every frame
        int startUp = -1;      ///< slot in m_startUps
        int images = 0;       ///< computed frames (for the measurement of the first two)
        /// The position in the clip at which this run was last mixed; -1 = never yet.
        /// After the window of the loop this decides which of two instances continues
        /// (S99).
        std::int64_t inClipMs = -1;
    };
    using Key = std::pair<int, int>;  ///< (channel, clip)

    /// `fresh`: the second instance of the clip (`m_freshRuns`) instead of the first.
    Run& ensureRun(const Key& s, const VisualClip& clip, QSize size,
                  std::int64_t positionMs, bool prewarmed, bool fresh = false);
    /// Compute one frame of the run; the first two are measured.
    void compute(Run& run, float deltaSeconds, QSize size);
    /// Give up the renderer of the run. A protected one is only cleaned up and
    /// parked, not deleted; `wasPinned` = it belonged to the pinned clip, which gets
    /// it back.
    void throwAway(Run& run, bool wasPinned);

    Key m_pinned{-1, -1};
    ParkingSlot* m_park = nullptr;
    Composition m_composition;
    Mixer m_mixer;
    std::map<Key, Run> m_runs;
    /// Second instances (Visuals overlap themselves, S99): a clip that lies in the
    /// front AND in the rear window of the loop runs twice in the window — the old
    /// instance (`m_runs`) plays the end, the fresh one here the start. Beyond the
    /// window the fresh one moves to `m_runs`.
    std::map<Key, Run> m_freshRuns;
    std::unique_ptr<MultiEffectVisualizer> m_karaokeHolder;
    Canvas m_karaokeCanvas;
    std::optional<lumi::multieffect::ChainNode> m_karaokeLayer;  ///< the layer of the app (S101)
    bool m_karaokeLayerNew = false;  ///< the carrier does not have it yet
    std::int64_t m_preRollMs = 2000;
    int m_mixed = 0;
    bool m_karaokeOverlaid = false;
    QStringList m_report;
    std::vector<StartUp> m_startUps;
};

}  // namespace lumi::composer
