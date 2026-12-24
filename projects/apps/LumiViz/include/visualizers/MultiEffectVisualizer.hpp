/**
 ****************************************************************************************
 * @file   MultiEffectVisualizer.hpp
 * @brief  Multi-effect chain host — renders an AVS-style effect chain
 *         (Import Roadmap 5.1 skeleton + 5.2 blend engine/nesting)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 0.2.0
 *
 * @details
 * Hosts a lumi::multieffect::ChainNode tree and renders it after the AVS model
 * (analysis doc §5.1): a persistent ping-pong FBO pair as working surface —
 * render effects draw in place on the current buffer, transform effects read
 * current → write partner → swap. The frame result is blitted to the window's
 * framebuffer at the end.
 *
 * 5.2: non-root lists own a persistent buffer pair (AVS thisfb) — the parent
 * image is blended in (in-blend), the children render on the list surface, the
 * result is blended back (out-blend). Blend batch 1 per decision E3; the rest
 * falls back to Replace (compile warning). OnBeat activation and the EEL list
 * slot pair (init/frame → enabled/clear/beat/alphain/alphaout) run per list;
 * all script hosts share one preset-local ScriptContext (decision §10.3).
 *
 * Threading contract (Visualizer_Architecture §12): all GL objects live on the
 * render thread; GUI-side chain edits must hold the widget's renderMutex() and
 * run compileChain() afterwards (decision E4/E5).
 ****************************************************************************************
 */

#pragma once

#include "visualizers/VisualizerBase.hpp"
#include "visualizers/MilkdropVisualizer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"
#include "visualizers/multieffect/TextTags.hpp"
#include "visualizers/modules/processing/BeatEstimator.hpp"
#include "visualizers/modules/processing/BeatModule.hpp"
#include "visualizers/modules/SuperscopeModule.hpp"
#include "visualizers/modules/scripting/ScriptGridModule.hpp"
#include "visualizers/modules/scripting/ScriptLutModule.hpp"
#include "visualizers/render/OffscreenBufferPool.hpp"
#include "visualizers/render/ScopeRenderer.hpp"
#include "scripting/ScriptContext.hpp"
#include "scripting/ScriptSlotHost.hpp"
#include "services/VideoFrameCache.hpp"
#include "shape/DrawShape.hpp"  // Shape node (S121)

#include <QImage>
#include <QMatrix4x4>
#include <QOpenGLBuffer>
#include <QOpenGLFramebufferObject>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>

#include <QVector3D>

#include <array>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

/**
 * @class MultiEffectVisualizer
 * @brief IVisualizer hosting an editable multi-effect chain (AVS import target)
 */
class MultiEffectVisualizer : public VisualizerBase
{
public:
    MultiEffectVisualizer();
    ~MultiEffectVisualizer() override = default;

    // =========================================================================
    // Chain access — GUI writes only under the widget's renderMutex() (§12)
    // =========================================================================

    /** Replace the whole chain (runs the compile pass; returns its result). */
    lumi::multieffect::CompileResult setChain(lumi::multieffect::ChainNode root);

    /** Mutable chain root — caller must hold renderMutex() and re-compile. */
    [[nodiscard]] lumi::multieffect::ChainNode& chain() { return m_root; }
    [[nodiscard]] const lumi::multieffect::ChainNode& chain() const { return m_root; }

    /** Re-run the chain compile pass after in-place edits (decision E4). */
    lumi::multieffect::CompileResult recompileChain();

    /**
     * Unsaved changes (S89): the chain counts as changed if it would be saved
     * differently than at the remembered revision. What is compared is the
     * saved form itself — moving a field there and back is not a change, and
     * what lives only at runtime (script values, selection of the Host Switcher,
     * node ids) does not count. Remembering happens automatically after `setChain` and
     * `loadChainFile`; after SAVING the caller calls
     * `rememberChainRevision()` (saveChainFile is const). All under the
     * render mutex.
     */
    void rememberChainRevision();
    [[nodiscard]] bool chainChanged() const;
    /// Cheap version for a display that asks often: compares anew only after
    /// a panel edit, otherwise the last result applies.
    [[nodiscard]] bool chainProbablyChanged() const;
    /// The same for the karaoke layer. Remembering happens after loading a
    /// karaoke preset, after `setKaraokeDefaults` and in the constructor; after
    /// saving under a name the caller calls `rememberKaraokeRevision()`.
    /// The automatic writing of the store does NOT count as saving.
    void rememberKaraokeRevision();
    [[nodiscard]] bool karaokeChanged() const;

    /**
     * Last GL compile error of a Shadertoy OR Mesh Warp node
     * ("" = no error; both types share the stError field of the LeafRuntime —
     * a node is exactly one type). The panel editor shows it when it is
     * (re)built and polls it after Apply (S69) — thanks to `#line 1` in the
     * wrapper the driver logs carry the LINES OF THE USER CODE.
     */
    [[nodiscard]] std::string shadertoyError(uint64_t nodeId) const
    {
        const auto it = m_leafRuntimes.find(nodeId);
        return it != m_leafRuntimes.end() ? it->second.stError : std::string();
    }

    /**
     * @brief Parse an .avs file, translate it into the chain, and install it.
     * @param path Absolute path to a Nullsoft AVS preset.
     * @param outReport Optional: receives parser + translation warnings.
     * @return true if the file parsed as an AVS preset (unsupported effects are
     *         conserved as passthrough, not a failure).
     *
     * GUI-thread call — the caller must hold the widget's renderMutex() (the
     * render thread walks the chain). The full File-menu/editor hookup is 5.7.
     */
    bool loadAvsFile(const QString& path, QStringList* outReport = nullptr);

    /**
     * @brief Parse a .milk preset and install it as a single-Milkdrop-node
     *        chain (N2 routing — decision E1/E2). GUI thread, under
     *        renderMutex(); no GL (the render thread applies revisions lazily).
     * @return false only when the file does not parse as a MilkDrop preset.
     */
    bool loadMilkFile(const QString& path, QStringList* outReport = nullptr);
    /// S63: .milk→.milk change without a runtime reset — an existing Milkdrop root
    /// only gets new params (revision++), the feedback history is
    /// kept (original semantics: a preset inherits the image of its predecessor)
    bool replaceMilkdropPresetInPlace(lumi::milkdrop::PresetState& state,
                                      const QString& presetDir,
                                      std::map<std::string, std::string> embeddedImages);

    /**
     * @brief Load a translated milkdrop .lvfx sister document (M6.1 format)
     *        and install it as a single-Milkdrop-node chain. GUI thread,
     *        under renderMutex().
     */
    bool loadMilkDocument(const QString& path, QStringList* outReport = nullptr);

    /** Save the current chain as a host preset (.lvfx JSON). */
    bool saveChainFile(const QString& path) const;

    /** Load a host preset (.lvfx). GUI-thread call — hold renderMutex() (5.7 UI). */
    bool loadChainFile(const QString& path, QStringList* outReport = nullptr);

    /**
     * @brief Build a preset file as a node tree WITHOUT touching the running
     *        chain (S82, "Preset as Group"): .avs, .milk, .lvfx and the
     *        Milkdrop sister .lvfx — the same translators and path
     *        resolutions as the load* functions above, but no
     *        render scale node (it acts globally, design §5) and no
     *        runtime reset. The root is always a ListParams list.
     *        Pure function, no lock needed.
     * @param outReport Problems; lines with "ℹ" are confirmations.
     * @return false = file unreadable/unknown (outRoot unchanged).
     */
    [[nodiscard]] static bool buildPresetTree(const QString& path,
                                              lumi::multieffect::ChainNode& outRoot,
                                              QStringList* outReport = nullptr);

    /**
     * @brief Content of a host group from a buildPresetTree tree (S82):
     *        all nodeIds set to 0 (compileChain assigns new ones). If the root
     *        carries settings of its own (clear, blend, OnBeat, list code — with AVS
     *        for example "clear every frame"), it is kept as ONE inner Effect
     *        List; otherwise its children become the group content directly.
     *        Before (button "import .lvfx into this group") these
     *        settings were silently lost.
     */
    [[nodiscard]] static std::vector<lumi::multieffect::ChainNode>
    presetGroupChildren(lumi::multieffect::ChainNode root);

    /**
     * @brief Resolve preset links (S82) in the subtree: every host group with
     *        `link` gets its content fresh from `sourceFile` (relative =
     *        against `baseDir`). Runs automatically when any .lvfx is loaded; the
     *        editor calls it after a path change / "Reload". Pure function.
     * @param report Links that cannot be loaded, cycles, problems of the source.
     */
    static void resolvePresetReferences(lumi::multieffect::ChainNode& node,
                                        const QString& baseDir, QStringList* report);

    /**
     * @brief Divisor of the render scale node that loadAvsFile automatically
     *        inserts as the first child (decision S47, variant 2): the value comes
     *        from the app setting and acts ONLY at the moment of the import —
     *        after that the node in the preset is the only truth. 1 = neutral.
     */
    void setImportRenderScaleDivisor(int divisor)
    {
        m_importRenderScaleDivisor = divisor < 1 ? 1 : (divisor > 8 ? 8 : divisor);
    }

    /**
     * @brief App default for the buffer swap on a .milk→.milk change
     *        (S66, settings panel): applies when the Milkdrop node is set to
     *        BufferSwap::AppSetting. As with the render scale, set it before
     *        every loadMilk* call under renderMutex().
     * @param mode  keep/clear/fading (AppSetting is invalid here
     *               and falls back to keep)
     * @param fading inherited share 0..1 for the fading mode
     */
    void setMilkdropBufferChangeDefault(lumi::multieffect::BufferSwap mode,
                                         double fading, double fadeOutSec = 2.0)
    {
        using lumi::multieffect::BufferSwap;
        m_milkBufferChangeDefault =
            mode == BufferSwap::AppSetting ? BufferSwap::Keep : mode;
        m_milkBufferFadingDefault =
            fading < 0.0 ? 0.0 : (fading > 1.0 ? 1.0 : fading);
        m_milkBufferFadeOutSecDefault =
            fadeOutSec < 0.1 ? 0.1 : (fadeOutSec > 60.0 ? 60.0 : fadeOutSec);
    }

    /**
     * @brief View fade (S67, settings panel `milkdrop/sichtBlende`): on ⇒
     *        Milkdrop nodes fade in from black over ~0.5 s after a fresh noise
     *        seed (cold start/resize/clear wipe) (purely cosmetic).
     *        Set under renderMutex() like the other Milkdrop defaults.
     */
    void setMilkdropViewFade(bool on) { m_milkViewFade = on; }

    /**
     * @brief Deterministically forces a beat every N frames instead of the
     *        detector (0 = detector) — counterpart of AvsRef --beat-period
     *        for frame-exact diffs of history presets (S46 rule:
     *        beat divergence makes them drift apart after ~100 frames).
     *        Frame counting starts at 0 per loaded preset (beat on 0, N, …).
     */
    void setBeatPeriodOverride(int frames)
    {
        m_beatPeriodOverride = frames > 0 ? frames : 0;
        m_beatPeriodFrame = 0;
    }

    /**
     * @brief Beat TRACK instead of a fixed period (S74) — sibling of
     *        setBeatPeriodOverride() for the music-derived check signal.
     *
     * A fixed period does not fit a signal whose dynamics come from a
     * real recording: there the beats are where the music has
     * them. @p flags is a cyclically read array of @p length flags (one
     * frame per entry, 0/1); the memory belongs to the caller and must outlive the
     * visualizer (in the tool it is static program memory).
     *
     * Overrides the period; @p flags = nullptr switches back.
     */
    void setBeatTrackOverride(const unsigned char* flags, int length)
    {
        m_beatTrack = (flags != nullptr && length > 0) ? flags : nullptr;
        m_beatTrackLength = (m_beatTrack != nullptr) ? length : 0;
        m_beatPeriodFrame = 0;
    }

    /**
     * @brief Test hook (GL gates, S48): copy of the current root surface as
     *        an image — call only with a current GL context (after render());
     *        empty as long as no frame has been rendered. Reads the internal
     *        surface BEFORE the present (independent of the window framebuffer).
     */
    [[nodiscard]] QImage debugGrabRootSurface() const;
    /// Test seam (S88): is there a runtime for the node? / how many are there?
    [[nodiscard]] bool debugHasRuntime(uint64_t nodeId) const
    {
        return m_leafRuntimes.count(nodeId) != 0;
    }
    [[nodiscard]] std::size_t debugRuntimeCount() const { return m_leafRuntimes.size(); }

    // ---- Composer seam (docs/ui/Composer_Konzept.md §12.2) -----------------
    // The Composer lets several renderers run side by side and mixes
    // their finished images. For this it needs three things from the renderer — none
    // of them touches the image computation, and the default is always the
    // behavior from before the Composer.

    /// Composer seam R1: where the present draws to. 0 (default) = the
    /// window, as always. Otherwise the number of a framebuffer object of the
    /// caller: the renderer stores its finished image there — including Render
    /// Scale and post bloom, at the size of the viewport that is set.
    void setPresentTarget(unsigned int framebuffer) { m_presentTarget = framebuffer; }
    [[nodiscard]] unsigned int presentTarget() const { return m_presentTarget; }
    /// Composer seam R2: this instance leaves out the karaoke layer (default:
    /// no). The switch of the layer is shared by all renderers; if several
    /// run, each would otherwise draw the lyrics over its image (C0b).
    void setSkipKaraoke(bool skip) { m_skipKaraoke = skip; }
    [[nodiscard]] bool skipKaraoke() const { return m_skipKaraoke; }
    /// Composer seam R2: composite the karaoke layer computed in this frame onto the
    /// BOUND framebuffer — so that a mixer can draw it once over the
    /// mixed image. Does nothing if the layer was not active in this
    /// frame. The renderer itself calls the same at the end of its
    /// present.
    /// `level` (S101, row KARAOKE of the Composer): a factor 0…1 on the
    /// strength of each part; 1 (default) = as before.
    void overlayKaraokeLayer(float level = 1.0f) { overlayKaraoke(level); }
    /// Composer seam R2 (extended with N16, S101): counts every change of the
    /// karaoke layer — every `recompileKaraoke()`. The Composer reads from it
    /// whether it has to put the layer into its karaoke carrier anew. Read under
    /// the render mutex.
    [[nodiscard]] std::uint64_t karaokeVersion() const { return m_karaokeVersion; }

    // ---- Movement table in slices (S94) -------------------------------------
    // The Movement node evaluates its script per PIXEL and creates a
    // table — in Full HD about half a second during which the image stands still.
    // In slice mode the same table is created spread over several
    // frames; until it is done, the node draws via the 96 x 72
    // grid. Finished tables are shared by all renderers of the process —
    // unless the script reads the shared state of the chain, the
    // random stream, audio or the clock: then it is still built in slices
    // (decision Patrik S94), but reads these values spread over several
    // frames, and its table stays with this one renderer.

    /// Time slice per frame and node in milliseconds. **0 (default) =
    /// immediately, in one piece, as always** — this is how the standalones, the
    /// comparison run and the unit tests run.
    static void setMovementSliceMs(double ms);
    [[nodiscard]] static double movementSliceMs();
    /// The slice of the app when "spread" is selected in the settings.
    static constexpr double kMovementSliceAppMs = 4.0;
    /// QSettings key of the setting Performance → Movement Table:
    /// false (default of the app) = spread over several frames, true = in
    /// one piece like the AVS original.
    static constexpr const char* kMovementSetting = "performance/movementTableAtOnce";
    /// Is a Movement table still being created in this instance? (Status of the
    /// last frame — the Composer keeps prewarming a clip for that long.)
    [[nodiscard]] bool movementTableBuilding() const { return m_movementBuilding > 0; }
    /// The shared cache of finished tables (test, cleanup).
    static void clearMovementCache();
    [[nodiscard]] static std::size_t movementTablesInCache();

    /**
     * @brief Report a song change (S82) — Host Switcher (song slot, "advance on
     *        song change"). A process-wide counter instead of a flag
     *        per instance: every visualizer sees the change exactly once, no matter
     *        how many windows are running. Thread-safe, no lock needed.
     *        Kept general: further modules can read the same counter.
     */
    static void notifySongChanged();
    /// S86: song change WITH the tags of the new title — the text node inserts
    /// them into templates such as `[{artist} – ]{title}` (TextTags.hpp). The tags
    /// stay until the next title replaces them; a visualizer created
    /// later sees them as well. Thread-safe.
    static void notifySongChanged(const lumi::multieffect::texttags::SongTags& tags);

    /// S86 (lyrics node): the lyrics of the running title. Set on a
    /// song change (after the search, `audio/SongtextQuelle`), later also
    /// by tools (online fetch, later synchronization). Thread-safe.
    static void setLyrics(const lumi::multieffect::lyrics::Lyrics& text);
    /// Info on the lyrics that are set, for the interface (S87: as a table
    /// instead of one long line — request by Patrik S86).
    struct LyricsSpec
    {
        bool present = false;  ///< there is a text
        bool synced = false;
        int rows = 0;
        std::string source;    ///< "embedded", "user folder: x.lrc", "LRCLIB, saved: x.lrc" …
        std::string origin;  ///< Note from the file ("LRCLIB id 7, fetched …"), empty = none
        std::string file;     ///< absolute path, empty = embedded / not saved
        lumi::multieffect::lyrics::Fetch fetch = lumi::multieffect::lyrics::Fetch::Idle;
    };
    [[nodiscard]] static LyricsSpec lyricsSpec();
    /// S88 (decision Patrik a): offset in ms that applies only to the RUNNING
    /// title — in addition to the field `offsetMs` of the node and to
    /// `[offset:]` of the file, same meaning (positive = text earlier). The
    /// store is `audio::lyricsTitleOffsetMs` (`offsets.json`); the
    /// window sets the value on a song change, the interface when it is
    /// adjusted. Thread-safe.
    static void setLyricsTitleOffset(std::int64_t ms);
    [[nodiscard]] static std::int64_t lyricsTitleOffsetMs();
    /**
     * Karaoke layer (S88, KE1 — docs/visuals/Karaoke_Ebene_Konzept.md): the
     * lyrics of the running title over ANY preset, without a lyrics node in
     * the chain. The layer computes into its own textures and is composited only at
     * present — the root surface (the feedback of the next frame)
     * stays untouched. If the running chain itself contains an
     * enabled lyrics node, the layer steps back ("the chain
     * wins"). Process-wide switch, thread-safe; default off.
     */
    static void setKaraokeLayer(bool on);
    [[nodiscard]] static bool karaokeLayer();
    /// Host Switcher (S89): clear the buffers of the resting groups of this switcher
    /// — they start completely fresh the next time they are entered. Call under the
    /// render mutex; it takes effect in the next frame. In the script of the
    /// switcher `clearbuffers = 1` does the same.
    void clearSwitcherBuffer(uint64_t switcherNodeId) { m_buffersToClear.insert(switcherNodeId); }

    /// "The chain wins": does the running chain contain an enabled
    /// lyrics node (itself and all containers above it on, host groups
    /// according to the selection of the switcher)? Then the layer draws nothing. Call
    /// under the render mutex (reads the chain) — the karaoke panel uses it to show
    /// "Preset shows its own lyrics" (KE4).
    [[nodiscard]] bool chainShowsLyrics() const;
    /**
     * KE2: the tree of the layer — a root with child 0 = lyrics node and
     * child 1 = trail list. Edited like the chain: change it under the render
     * mutex, then `recompileKaraoke()`. Files carry the chain format
     * (extension `.lvkar`, decision Patrik S89); only what has the form
     * lyrics + list is loaded — otherwise the layer stays as it is.
     */
    [[nodiscard]] lumi::multieffect::ChainNode& karaokeChain() { return m_karaokeRoot; }
    [[nodiscard]] const lumi::multieffect::ChainNode& karaokeChain() const { return m_karaokeRoot; }
    lumi::multieffect::CompileResult recompileKaraoke();
    void setKaraokeDefaults();  ///< back to the bundled look (like KE1)
    [[nodiscard]] bool loadKaraokeFile(const QString& filePath, QStringList* report = nullptr);
    [[nodiscard]] bool saveKaraokeFile(const QString& filePath) const;
    /// S92 (trail presets): replace only the trail list of the layer — the
    /// lyrics node stays, and so does whether the trail is on. `list` as from
    /// `trailpresets::load`. Under the render mutex. false = not an Effect List.
    bool setKaraokeTrailList(lumi::multieffect::ChainNode list);
    /// Store of the running layer (`<user data>/karaoke/current.lvkar`):
    /// the window sets it at the start; every instance created after that loads
    /// the file in its constructor if it exists. Empty (default, tests) =
    /// load nothing. Thread-safe.
    static void setKaraokeStore(const QString& file);
    [[nodiscard]] static QString karaokeStore();
    /**
     * Blend mode of the karaoke layer (K6, decision Patrik a): per part — current
     * line and trail — how the layer blends with the image behind it, and
     * how strongly (0..100 %). Modes (numbers = values of the setting):
     * 0 Normal (opaque with alpha) · 1 Additive · 2 50/50 · 3 Subtract ·
     * 4 Invert (white text inverts the color below it) · 5 XOR ·
     * 6 Multiply · 7 Maximum · 8 Minimum. 0–2 as in the Blend field of the
     * lyrics node. For the line the contour always stays normal — only the
     * fill blends. Default: line Normal, trail Additive, 100 % each.
     *
     * Since S89 (KE2) blend mode and strength are in the NODES of the layer
     * (fields `blend` / `blendStrength` of Lyrics and Lyrics Trail) and
     * are edited and saved there. `setKaraokeMix` now sets only
     * the values with which the bundled layer is BUILT
     * (constructor, `setKaraokeDefaults`) — for tests and the takeover.
     */
    enum class KaraokePart { Line = 0, Trail = 1 };
    static constexpr int kKaraokeBlendKinds = 9;
    static void setKaraokeMix(KaraokePart part, int mixMode, int strengthPercent);
    [[nodiscard]] static int karaokeMixMode(KaraokePart part);
    [[nodiscard]] static int karaokeStrength(KaraokePart part);
    /// One-time takeover of the settings up to S88 (QSettings
    /// `karaoke/LineBlend|LineStrength|TrailBlend|TrailStrength`): if there is
    /// no store yet, it is written with these values; the
    /// keys disappear in any case. true = store written.
    static bool applyOldKaraokeMix();
    /// Test seam: the image as it appears in the window (root surface + karaoke
    /// layer), at the window size of the last frame (K4 b: the line of the
    /// layer is rasterized there; without Render Scale equal to the chain resolution).
    /// `debugGrabRootSurface` never sees the layer.
    [[nodiscard]] QImage debugGrabWithKaraoke();
    /// Test seam: did the layer draw in the last frame (not stepped back)?
    [[nodiscard]] bool debugKaraokeDrawn() const { return m_karaokeDrawn; }
    /// Copy of the lyrics that are set (S87: comparison in the alternatives dialog).
    [[nodiscard]] static lumi::multieffect::lyrics::Lyrics lyrics();
    /// Status of the online fetch for the running title (S87) — the window
    /// passes it through from `audio/SongtextOnline`. Thread-safe.
    static void setLyricsFetch(lumi::multieffect::lyrics::Fetch status);
    /// Absolute path of the file of the lyrics that are set; empty = embedded,
    /// not saved or no text.
    [[nodiscard]] static std::string lyricsFile();
    /// Playback position of the player in ms (S86): the player reports it
    /// 10–30 times per second, in between counting continues on the wall clock
    /// as long as it is running (`notifyPlayState`). Thread-safe.
    static void notifyPlayPosition(std::int64_t positionMs);
    static void notifyPlayState(bool running);
    /// Playback tempo (S91, Lyrics Sync): 1.0 = as recorded, 0.5 = half as
    /// fast. The extrapolation between two reports counts the wall clock
    /// with this factor — otherwise it would run away from the player.
    static void notifyPlayTempo(double tempo);
    [[nodiscard]] static std::int64_t playPositionMs();
    /// Test seam (S91): fix the wall clock of the extrapolation (ms);
    /// negative = the real clock again.
    static void debugSetWallClockMs(std::int64_t ms);

    /**
     * @brief Test hook (S82): running group of a Host Switcher (index
     *        1..count), 0 = has not run yet / unknown.
     */
    [[nodiscard]] int debugSwitcherIndex(uint64_t nodeId) const;

    /** @brief Test hook (S87): last script error of a Host Switcher, empty = none. */
    [[nodiscard]] std::string debugSwitcherError(uint64_t nodeId) const;

    /**
     * @brief Is a host group running at the moment (S82)? The persisted `enabled`
     *        as long as no Host Switcher leads it — otherwise that switcher's selection.
     */
    [[nodiscard]] bool effectiveEnabled(const lumi::multieffect::ChainNode& node) const;

protected:
    void onInitialize() override;
    void onRender(float deltaTime) override;
    void onResize(const QSize& size) override;
    void onCleanup() override;

private:
    // =========================================================================
    // Surfaces
    // =========================================================================

    /** One ping-pong FBO pair (root working surface or a list's thisfb). */
    struct SurfacePair
    {
        std::unique_ptr<QOpenGLFramebufferObject> fbo[2];
        int currentIndex = 0;

        [[nodiscard]] QOpenGLFramebufferObject* current() const
        {
            return fbo[currentIndex].get();
        }
        [[nodiscard]] QOpenGLFramebufferObject* partner() const
        {
            return fbo[1 - currentIndex].get();
        }
        [[nodiscard]] bool ready() const { return fbo[0] && fbo[1]; }
        void swap() { currentIndex = 1 - currentIndex; }
        void destroy()
        {
            fbo[0].reset();
            fbo[1].reset();
            currentIndex = 0;
        }
    };

    /** One FyrewurX spark (NDC position/velocity, remaining life). */
    struct FwSpark
    {
        float x = 0.0f, y = 0.0f;
        float vx = 0.0f, vy = 0.0f;
        float life = 0.0f;     ///< seconds remaining
        float lifeMax = 1.0f;  ///< spawn lifetime (for the fade)
        float r = 1.0f, g = 1.0f, b = 1.0f;
    };

    /** One Starfield particle (normalized coords, z in (0,1]). */
    /// A star as in r_stars.cpp: X/Y are INTEGER pixel distances to the
    /// image center, Z the depth, Speed the individual tempo factor.
    struct Star
    {
        int x = 0;
        int y = 0;
        float z = 1.0f;
        float speed = 0.5f;
    };

    /** One Dot-Fountain particle (polar around the fountain axis). */
    /// A point of the Dot Fountain height wall (`FountainPoint`, r_dotfnt.cpp:46).
    /// The field is a 30x256 LATTICE, not a particle swarm: 30 spokes times
    /// 256 aging steps. Per frame each step slips one further back
    /// and gets its physics on the way; step 0 is set anew from the spectrum.
    struct FountainP
    {
        float r = 0.0f;   ///< radius from the axis
        float dr = 0.0f;  ///< radius increase per frame
        float h = 0.0f;   ///< height
        float dh = 0.0f;  ///< height increase per frame
        float ax = 0.0f;  ///< sin(spoke angle) — once on creation
        float ay = 0.0f;  ///< cos(spoke angle)
        uint32_t c = 0;   ///< color from the 64-entry table
    };

    /// S90, LB1: a rasterized glyph image with its place in the image. The
    /// rectangle is given in shares of the image size, y from the top — a strip
    /// instead of the whole image, so that frequent re-rasterizing stays cheap.
    struct GlyphImage
    {
        unsigned int tex = 0;  ///< GL RGBA (deleted in releaseLeafRuntime)
        std::string status;     ///< state key behind the texture
        float x = 0.0f;
        float y = 0.0f;
        float b = 1.0f;
        float h = 1.0f;
        bool present = false;       ///< carries the image of the current line of this frame
        /// S90, B2 a: on the mask path the image is composed on the graphics
        /// card — then it lives in this canvas, premultiplied.
        std::unique_ptr<QOpenGLFramebufferObject> fbo;
        unsigned int displayTex = 0;  ///< the texture to be composited (`tex` or that of the canvas)
        bool premult = false;   ///< color is premultiplied with the coverage (canvas)
    };
    /// S90, B2 a: a word (or a piece of a line) as a mask — rasterized once,
    /// after that size, placement and color are parameters of the graphics card. R carries
    /// the coverage of the fill, G that of the contour stroke. The dimensions are in
    /// pixels of the reference size (`lyricsMaskRef`), relative to the origin on
    /// the baseline.
    struct WordMask
    {
        unsigned int tex = 0;  ///< 0 = nothing to draw (only whitespace)
        float bx = 0.0f, by = 0.0f, bb = 0.0f, bh = 0.0f;  ///< frame of the mask
        float before = 0.0f;    ///< advance of the whole piece
        float center = 0.0f;  ///< center of the letters (without whitespace at the edge)
    };

    /** Per-leaf render-thread state (beat counters, scripts), keyed by nodeId. */
    struct LeafRuntime
    {
        int beatCounter = 0;     ///< OnBeat Clear: beats since last clear
        int beatFramesLeft = 0;  ///< Colorfade: frames the beat faders stay on
        /// Colorfade: the running fader state (`faderpos` in r_colorfade).
        /// It moves ONE step per frame toward its target when
        /// `slowFade` is set — so it has to live across frames.
        /// `fadeSeeded` additionally records whether it has already been set once from
        /// the preset values (start value, see `interfRotationSeed`).
        int fadePos[3] = {0, 0, 0};
        bool fadeSeeded = false;
        int mirrorRBeat = 0;     ///< Mirror onbeat-random: current direction bits
        float mirrorF[4] = {0.0f, 0.0f, 0.0f, 0.0f};  ///< smooth factors per direction
        int mirrorFrames = 0;    ///< Mirror: frame counter for the `slower` ramp

        // Color Modifier: scripted 256-entry LUT + its GL upload
        std::unique_ptr<lumi::modules::ScriptLutModule> lut;
        unsigned int lutTexture = 0;  ///< GL 256x1 RGB texture (deleted in onCleanup)
        std::string lutCompiled;      ///< source snapshot the module was built from

        // Color Map: 256x1 gradient LUT texture built from the stops (r_colormap)
        unsigned int cmTexture = 0;   ///< GL 256x1 RGB texture (deleted in onCleanup)
        std::string cmSnapshot;       ///< stop snapshot the texture was built from

        // Picture / Texer: decoded image texture (r_picture / Texer / Texer II)
        unsigned int picTexture = 0;  ///< GL RGBA texture (deleted in onCleanup)
        int picW = 0;
        int picH = 0;
        std::string picSnapshot;      ///< image data behind the texture — change = rebuild

        // Text (r_text): word-cycler state + rendered glyph texture
        int textCurWord = 0;
        int textNf = 0;                ///< frames since last word switch
        int textOddEven = 0;           ///< insertBlank alternator
        int textNb = 0;                ///< onbeat: frames the beat word stays
        float textRandX = 0.0f;        ///< randomPos offset (fraction of width)
        float textRandY = 0.0f;
        std::string textSnapshot;      ///< draw-state snapshot behind textTexture
        unsigned int textTexture = 0;  ///< GL RGBA glyph layer (deleted in onCleanup)
        /// Lyrics with blend mode (S88, K6): the contour ring separate from the
        /// fill — it always goes on normally, only the fill blends.
        std::string textSnapshot2;
        unsigned int textTexture2 = 0;
        /// Lyrics (S86): line and beat counter of the unsynced block and
        /// the lyrics revision they belong to (new title = from the start).
        int lyricsLine = 0;
        int lyricsBeats = 0;
        /// S90, LB4: current word of the unsynced block (0 = before the
        /// first) — maintained as soon as a `wordtrigger` has occurred.
        int lyricsWord = 0;
        bool lyricsWordMode = false;
        uint64_t lyricsRevision = 0;
        /// S88, for the lyrics trail: the fields of the lyrics node as it
        /// last really drew them (AFTER its script — "Karaoke
        /// Bounce" moves the line), and for the unsynced block the line before
        /// the last change together with its time on the sim clock (`m_time`).
        lumi::multieffect::LyricsParams lyricsEffective;
        bool lyricsEffectivePresent = false;
        /// S89: the values with which the MOST RECENTLY ENDED line was
        /// drawn — maintained only if the node carries Line code (then it may
        /// place the lines differently, and the trail needs the old one).
        lumi::multieffect::LyricsParams lyricsOldEffective;
        bool lyricsOldEffectivePresent = false;
        int lyricsPreviousLine = -1;         ///< -1 = no line change since the title change
        /// S89: line number the script last saw (slot Line);
        /// -1 = none yet — the first frame counts as a line change
        int lyricsScriptLine = -1;
        /// S91, lyrics trail: the gone line its script last
        /// saw (slot Line), and — unsynced — when it went
        int trailScriptLine = 0;
        float trailScriptChange = -1.0f;
        /// S90: line and word (line * 100000 + word) the script last
        /// saw (slot Word); -1 = nothing yet
        std::int64_t lyricsScriptWord = -1;
        float lyricsChangeTime = 0.0f;
        /// S90, LB1 (line buffer): the image of the CURRENT line, rasterized
        /// separately from the other rows — [0] fill or everything,
        /// [1] the contour ring (only with a separate contour). When the line
        /// changes forward, it moves to `lyricsOldImage` (swap of the textures,
        /// no re-rasterizing) — that is what the lyrics trail composites.
        GlyphImage lyricsImage[2];
        GlyphImage lyricsOldImage[2];
        /// S90, B2 a (mask path): the other rows as a canvas, the
        /// mask stock (key = weight + text) and what it is valid for —
        /// font, reference size in raster pixels, stroke width. When the
        /// key changes, the stock is cleared and rasterized anew.
        /// S90, B3 a1: width of the longest line of the lyrics at a 100 px
        /// font and what it is valid for (lyrics revision, font)
        std::string lyricsSongKey;
        double lyricsSongWidth100 = 0.0;
        GlyphImage lyricsRest[2];
        std::unordered_map<std::string, WordMask> lyricsMasks;
        std::string lyricsMaskKey;
        float lyricsMaskRef = 0.0f;
        float lyricsMaskHeight = 0.0f;   ///< line height of the font at the reference size
        float lyricsMaskAscent = 0.0f;  ///< ascent at the reference size
        /// S90, LB2: current size per word of the current line — it glides
        /// after its target (field wordFlowMs) — and the line it belongs to.
        std::vector<float> lyricsWordScale;
        int lyricsWordLine = -1;
        float lyricsWordTime = 0.0f;  ///< sim clock (`m_time`) of the last step
        int lyricsImageLine = -1;  ///< index of the line in `lyricsImage`; -1 = none
        int lyricsOldLine = -1;   ///< index of the line in `lyricsOldImage`; -1 = none

        // AVI (r_avi): VfW stream handles (opaque void* — vfw.h stays in the .cpp)
        void* aviFile = nullptr;       ///< PAVIFILE
        void* aviStream = nullptr;     ///< PAVISTREAM
        void* aviGetFrame = nullptr;   ///< PGETFRAME
        int aviLength = 0;
        int aviFrameIndex = 0;
        int aviPersistLeft = 0;        ///< beat persist window countdown
        std::int64_t aviLastMs = 0;    ///< last frame advance (speed throttle)
        bool aviTried = false;         ///< open attempted once (no retry spam)
        std::string aviPath;           ///< opened path — change = reopen
        int aviWarnedBpp = 0;          ///< bit depth already reported as unsupported
        unsigned int aviTexture = 0;   ///< GL RGBA frame texture (deleted in onCleanup)
        /// Qt Multimedia fallback (S59): frame cache for codecs that the
        /// 64-bit VfW does not decode (Indeo & co.)
        std::shared_ptr<lumi::services::VideoFrameCache::Clip> aviClip;

        // Texer II / Triangle: EEL point-loop scripts
        std::unique_ptr<lumi::scripting::ScriptSlotHost> texerHost;
        std::string texerCompiled;
        std::unique_ptr<lumi::scripting::ScriptSlotHost> triHost;
        std::string triCompiled;

        /// Parameter script of a node (strand D): init/frame/beat compute
        /// the controls per frame. Created only if there really is code.
        std::unique_ptr<lumi::scripting::ScriptSlotHost> paramHost;
        std::string paramCompiled;
        /**
         * Carried-forward state of the script quantities (decision Patrik S54).
         *
         * Without it the init slot could not achieve anything: presetting from
         * the params ran BEFORE every frame and overwrote what init had set
         * once. Now only the first frame presets from the params —
         * after that this table carries the value on, and the frames keep
         * advancing it.
         *
         * `paramSeen` holds the last seen PARAM value: if the user turns
         * the control, the control wins and carrying forward starts anew.
         * Otherwise every control would be dead as soon as there is a script in the node.
         */
        std::unordered_map<std::string, double> paramState;
        std::unordered_map<std::string, double> paramSeen;
        /// Last error message of the parameter script ("" = no error).
        /// Also the lock against one message per frame (S54).
        std::string paramError;
        /// Block F (F2): structure fields whose change from the frame slot
        /// has already been discarded and reported once (one message per field).
        std::set<std::string> structureReported;
        /// Block F (F2, E3): last accepted script value of a
        /// structure field (from Init/Song/Beat) together with the control value it
        /// belongs to. The frame copy is created anew from the params every frame —
        /// without this store the field would fall back to the control between two
        /// beats and trigger rebuilds precisely because of that. If the
        /// user turns the control, the control applies again (like paramSeen).
        struct StructureValue
        {
            double value = 0.0;
            double basis = 0.0;
        };
        std::unordered_map<std::string, StructureValue> structureValue;
        /// Block F (F2b, S85): last fed-in control value per
        /// table variable of a node with its OWN script host (fractals, 3D …) —
        /// the same role as `paramSeen`: if the user moves the control,
        /// the control wins; otherwise the script carries the value forward.
        std::unordered_map<std::string, double> fieldHostSeen;
        /// SuperScope (S86): `colorCycleFrames` after the slots of the last
        /// frame (0 = none) — the module needs the value BEFORE the slots,
        /// so a script value takes effect one frame later.
        int scopeCycleAfter = 0;
        /// SuperScope (S86): last script value of `pointcount` passed on
        /// to `n` — `n` stays the master, a write to `pointcount`
        /// is applied once.
        double scopePcNext = std::numeric_limits<double>::quiet_NaN();

        /**
         * Bloom: the values computed by the parameter script, so that they reach
         * the **present path**.
         *
         * `post` is on by default, and then `runBloom` returns immediately —
         * the glow is created only at present. Up to S54 the script never ran in
         * exactly this normal case, its three fields had no effect
         * in the panel (found by the field probes). Now `runBloom`
         * ALWAYS computes the script and stores the result here.
         */
        float bloomIntensity = 1.0f;
        float bloomThreshold = 0.0f;
        int bloomRadius = 8;
        float bloomVigStrength = 0.3f;

        // Movement / Dynamic Movement: scripted displacement grid
        std::unique_ptr<lumi::modules::ScriptGridModule> grid;
        std::string gridCompiled;
        int gridFieldW = 0;  ///< surface size the static field was computed for
        int gridFieldH = 0;
        /// Movement sourcemapped runtime bits (r_trans member state; bit1
        /// toggles bit0 on every beat); -1 = seed from params on first frame
        int moveSourceMapped = -1;
        int moveSourceMappedSeen = -1;  ///< most recently applied preset value
        /// Movement (r_trans): per-pixel table as an R32I texture — as in the
        /// original rebuilt only on a size/script change (expensive!)
        unsigned int moveTabTex = 0;  ///< GL R32I w*h (deleted in onCleanup)
        /// Grain (r_grain): depthBuffer as an RG8 texture; the random draws of the
        /// original run through the shared preset stream (S49)
        unsigned int grainTex = 0;
        int grainW = 0;
        int grainH = 0;
        bool grainSeeded = false;
        int moveTabW = 0;
        int moveTabH = 0;
        std::string moveTabKey;  ///< script + flags behind the table
        /// Building in slices (S94): key of the table being created at the moment,
        /// and the fallback module for the grid image until then
        std::string moveBuildKey;
        std::uint64_t moveBuildFrame = 0;  ///< frame in which a slice last ran
        std::unique_ptr<lumi::modules::ScriptGridModule> gridFallback;
        std::string gridFallbackCompiled;

        // SuperScope: scripted point generator (drawn via the shared renderer)
        std::unique_ptr<lumi::modules::SuperscopeModule> scope;
        std::string scopeCompiled;

        // Roto Blitter (r_rotblit, S48): direction and zoom ease state —
        // the rotation itself accumulates through the FEEDBACK, not here.
        bool rotoSeeded = false;
        float rotoRev = 1.0f;     ///< target direction (+1/-1; the beat toggles it)
        float rotoRevPos = 1.0f;  ///< eased direction factor
        int rotoFpos = 31;        ///< scale_fpos (Zoom-Ease)
        // Blitter Feedback (r_blit, S48): fpos ease (+-3/frame toward scale)
        bool bfSeeded = false;
        int bfFpos = 30;

        // Custom BPM
        std::int64_t customLastMs = 0;  ///< arbitrary-mode last emit time
        int customSkipCount = 0;        ///< skip-mode beat counter
        int customBeatCount = 0;        ///< all beats since the preset start (skipfirst)

        // Mosaic: on-beat quality ease-back (r_mosaic thisQuality/nF)
        float mosaicQuality = 0.0f;  ///< current interpolated block count (0 = init)
        int mosaicFramesLeft = 0;    ///< frames left easing back to `quality`

        // Buffer Save: alternate-direction toggle (r_stack dir_ch)
        bool bufDirCh = false;

        // FyrewurX: live sparks (spawned per beat, gravity-integrated)
        std::vector<FwSpark> fwSparks;

        // SuperScope: gradient preset the module currently holds (reload on change)
        std::string scopeGradientLoaded;

        // Interferences: accumulating rotation + on-beat morph state (r_interf)
        bool interfSeeded = false;
        /// Running rotation angle in 1/255 revolutions. INTEGER as in the
        /// reference (`rotation` is an int there, r_interf.cpp:384) — a
        /// float sum adds up differently.
        int interfRotation = 0;
        float interfStatus = 0.0f;    ///< beat-morph phase (0..pi)
        /// The preset value with which the counter above was set. `rotation`
        /// is a START VALUE: after seeding `interfRotation`
        /// runs on by itself, and a panel edit calls only `recompileChain()`
        /// — without this comparison a new value never arrived (strand F, S57).
        int interfRotationSeed = -1;

        // Water: previous frame buffer (r_water lastframe); render-thread owned
        std::unique_ptr<QOpenGLFramebufferObject> waterLast;
        int waterW = 0;
        int waterH = 0;

        // Bump: EEL light-position script + eased depth (r_bump)
        std::unique_ptr<lumi::scripting::ScriptSlotHost> bumpHost;
        std::string bumpCompiled;
        float bumpX = 0.5f;      ///< light position (0..1)
        float bumpY = 0.5f;
        float bumpDepth = 0.0f;  ///< eased strength (0 = uninitialised)
        int bumpFramesLeft = 0;  ///< frames left easing depth back

        // Dynamic Shift: EEL global-offset script (r_shift)
        std::unique_ptr<lumi::scripting::ScriptSlotHost> shiftHost;
        std::string shiftCompiled;

        // Dynamic Distance Modifier: EEL radial-distance script (r_ddm)
        std::unique_ptr<lumi::scripting::ScriptSlotHost> ddmHost;
        std::string ddmCompiled;

        // Jheriko: Global — EEL that sets preset-global reg/gmegabuf
        std::unique_ptr<lumi::scripting::ScriptSlotHost> jherikoHost;
        std::string jherikoCompiled;
        bool jherikoInited = false;

        // Interleave: eased stripe spacing (r_interleave cur_x/cur_y)
        bool interSeeded = false;
        float interCurX = 1.0f;
        float interCurY = 1.0f;

        // Scope-render effects (r_simple/oscstar/oscring/rotstar)
        int scopeColorPos = 0;      ///< colour-table cycle position
        float scopeRot = 0.0f;      ///< accumulating rotation (oscstar/oscring/rotstar)
        float bsRv[2] = {3.14159f, 0.0f};  ///< Bass Spin per-channel angle
        float bsV[2] = {0.0f, 0.0f};       ///< Bass Spin per-channel angular velocity
        /// Bass Spin: in the original last_a is ONE member across both channels
        /// (r_bspin.cpp — the left channel influences the a of the right one; S48)
        int bsLastA = 0;
        int bsLx[2][2] = {{0, 0}, {0, 0}};  ///< last peak [spoke][channel] (px)
        int bsLy[2][2] = {{0, 0}, {0, 0}};

        // Moving Particle: spring-particle state (r_parts)
        bool mpSeeded = false;
        float mpCx = 0.0f, mpCy = 0.0f;   ///< spring target (randomized on beat)
        float mpVx = 0.0f, mpVy = 0.0f;   ///< velocity
        float mpPx = 0.0f, mpPy = 0.0f;   ///< position (-1..1)
        float mpSize = 8.0f;              ///< eased radius

        // Bloom (Lights stage 1): small glow RTs — [0] downsample/Gauss target,
        // [1] Gauss intermediate buffer; size = surface / 2^downsample
        std::unique_ptr<QOpenGLFramebufferObject> bloomRt[2];
        int bloomW = 0;
        int bloomH = 0;

        // 3D Camera (Lights stage 1): EEL slots init/frame/beat — may
        // overwrite the camera parameters (dynamic module parameters)
        std::unique_ptr<lumi::scripting::ScriptSlotHost> cam3dHost;
        std::string cam3dCompiled;

        // SuperScope 3D (Lights stage 1): EEL quartet (x/y/z/size/rgb)
        std::unique_ptr<lumi::scripting::ScriptSlotHost> scope3dHost;
        std::string scope3dCompiled;

        // Terrain 3D (Lights stage 2): height simulation + mesh grid
        std::unique_ptr<lumi::scripting::ScriptSlotHost> terrainHost;
        std::string terrainCompiled;
        std::vector<float> terrainBase;  ///< h0 (procedural, fixed seed)
        std::vector<float> terrainH;     ///< current heights
        std::vector<float> terrainV;     ///< spring velocities
        int terrainRes = 0;              ///< resolution of the buffers (reset on change)
        std::unique_ptr<QOpenGLVertexArrayObject> terrainVao;
        std::unique_ptr<QOpenGLBuffer> terrainVbo;  ///< pos.xyz (je Frame)
        std::unique_ptr<QOpenGLBuffer> terrainIbo;  ///< quad triangles (per res)
        int terrainIndexCount = 0;

        // Glow Orbs (Lights stage 2): EEL quartet (Point per orb)
        std::unique_ptr<lumi::scripting::ScriptSlotHost> orbsHost;
        std::string orbsCompiled;

        // Shape (S121): EEL quartet (Point per point of the line), the
        // prepared drawing and the state of the pen for Show circles
        std::unique_ptr<lumi::scripting::ScriptSlotHost> shapeHost;
        std::string shapeCompiled;
        std::string shapeRef;        ///< what `shapeForm` stands for
        bool shapeRead = false;       ///< `shapeRef` has been tried (even if it failed)
        std::uint64_t shapeVersion = 0;  ///< `drawingVersion` when reading (stage 20a)
        lumi::shape::DrawShape drawnShape;
        double shapeRoundTrip = 0.0;        ///< 0 … 1

        // XY Scope (S121): EEL quartet (Point per sample) and the gradient
        // as a table — recomputed only when a different one is selected
        std::unique_ptr<lumi::scripting::ScriptSlotHost> xyHost;
        std::string xyCompiled;
        std::string xyGradientName;
        std::vector<QVector3D> xyGradient;

        // Water Bump: RGBA16F height ping-pong (.r current, .g previous height)
        std::unique_ptr<QOpenGLFramebufferObject> wbHeight[2];
        int wbCur = 0;   ///< index of the current height buffer
        int wbW = 0;
        int wbH = 0;

        // Starfield: CPU star particles + warp-speed ease (r_stars)
        std::vector<Star> stars;
        float starSpeed = 0.0f;    ///< CurrentSpeed (r_stars); 0 = uninitialisiert
        int starBeatFrames = 0;    ///< nc — frames until WarpSpeed applies again
        float starIncBeat = 0.0f;  ///< incBeat — step size of the return
        int starW = 0;             ///< size for which the stars were set
        int starH = 0;

        int timescopeX = 0;        ///< Timescope: current spectrogram column

        // Dot Grid / Plane / Fountain (r_dotgrid/dotpln/dotfnt)
        float dotColorPos = 0.0f;  ///< Dot Grid: colour-table cycle position
        float dotOffX = 0.0f;      ///< Dot Grid: scroll offset
        float dotOffY = 0.0f;
        float dotRot = 0.0f;       ///< Dot Fountain: accumulating rotation
        /// Preset start angle with which `dotRot` was seeded (construction as in
        /// `interfRotationSeed`: START VALUE, after that the angle runs by itself).
        float dotRotSeed = std::numeric_limits<float>::quiet_NaN();
        std::vector<FountainP> fountain;  ///< Dot Fountain particles

        // Dot Plane (r_dotpln, S48 rewrite): scrolling 64x64 grid with
        // physics; the injection row carries height AND color from the spectrum
        // (color_tab[byte>>2]) — the color travels with the row.
        std::vector<float> dpHeights;    ///< atable (64*64)
        std::vector<float> dpVel;        ///< vtable
        std::vector<uint32_t> dpColors;  ///< ctable (FB-Ints)
        float dpR = 0.0f;                ///< accumulated rotation (degrees)
        /// Preset start angle with which `dpR` was seeded (see `dotRotSeed`).
        float dpRSeed = std::numeric_limits<float>::quiet_NaN();
        bool dpSeeded = false;

        int apeChanMode = -1;      ///< Channel Shift on-beat held permutation
        int apeChanSeed = -1;      ///< preset value from which apeChanMode was seeded

        // Fractal 2D (Batch H): EEL view-driver + gradient palette LUT
        std::unique_ptr<lumi::scripting::ScriptSlotHost> fracHost;
        std::string fracCompiled;      ///< source snapshot the host was built from
        bool fracInited = false;       ///< init slot has run once
        unsigned int fracLut = 0;      ///< GL 256x1 RGB palette (deleted in onCleanup)
        std::string fracLutSnapshot;   ///< gradient preset the LUT was baked from
        /// CPU color table of the point clouds (Strange Attractor, Flame) — new only
        /// when the gradient changes. Up to S84 it was created anew EVERY frame,
        /// and each time a fresh ColorGradientModule read all the user's own
        /// gradient files from disk (finding S84: ~36 loads per second).
        std::array<QVector3D, 256> cpuLut{};
        std::string cpuLutSnapshot;
        bool cpuLutValid = false;
        float fracColorPhase = 0.0f;   ///< accumulated palette drift (colorCycle)
        float fracTime = 0.0f;         ///< accumulated animation phase (Domain Warp / Zoomer log-zoom)
        float fracRot = 0.0f;          ///< Fractal Zoomer: accumulated rotation (S48: its own field, was rotoAngle)

        // Strange Attractor / Flame (Batch H): persistent orbit + view rotation
        double saX = 0.1, saY = 0.0, saZ = 0.0;  ///< current orbit position
        float saRot = 0.0f;            ///< accumulated view rotation
        bool saSeeded = false;

        // Reaction-Diffusion (Batch H): RGBA16F ping-pong (A in .r, B in .g)
        std::unique_ptr<QOpenGLFramebufferObject> rdBuf[2];
        int rdCur = 0;
        int rdW = 0;
        int rdH = 0;
        bool rdSeeded = false;

        // Video Delay: per-node frame ring buffer (r_videodelay)
        std::vector<std::unique_ptr<QOpenGLFramebufferObject>> delayRing;
        int delayHead = 0;
        int delayFilled = 0;
        int delayW = 0;
        int delayH = 0;

        // Milkdrop mega node (N1, decision E1): the complete MilkDrop core as an
        // engine per node; GL release via cleanup() in resetRuntimes
        std::unique_ptr<MilkdropVisualizer> milk;
        uint64_t milkRevision = 0;  ///< most recently applied params revision
        /// Buffer swap (S66): last seen changeCounter — on a new
        /// status the host announces changeInherited to the core
        uint64_t milkChangeCounter = 0;

        // Shadertoy node (strand S, S65): wrapper program compiled per node.
        // The program dies with m_leafRuntimes.clear() (the context is current there).
        std::unique_ptr<QOpenGLShaderProgram> stProgram;
        std::string stCompiled;  ///< code snapshot behind the programs (all passes)
        std::string stError;     ///< last compile error ("" = ok; the panel queries it)
        int stFrame = 0;         ///< iFrame since compilation (deterministic)
        // Multipass (S4): buffers A..D as RGBA32F ping-pong at chain resolution.
        // After every buffer render cur is SWAPPED — so a
        // later pass automatically reads the fresh image, an earlier/self-
        // referencing one the previous frame (original semantics).
        std::unique_ptr<QOpenGLShaderProgram> stBufProgram[4];
        std::unique_ptr<QOpenGLFramebufferObject> stBufFbo[4][2];
        int stBufCur[4] = {0, 0, 0, 0};
        int stBufW = 0;
        int stBufH = 0;

        // Mesh Warp node (strand G1, S69): vertex warp program + lattice.
        // Compile errors end up in the SHARED stError (a node is exactly
        // ONE type — so shadertoyError() also returns Mesh Warp errors to
        // the panel dialog). Qt GL objects die with m_leafRuntimes.clear()
        // (the context is current there — Shadertoy pattern).
        std::unique_ptr<QOpenGLShaderProgram> mwProgram;
        std::string mwCompiled;   ///< code snapshot behind the program
        std::unique_ptr<QOpenGLVertexArrayObject> mwVao;
        std::unique_ptr<QOpenGLBuffer> mwVbo;  ///< lattice vertices (x,y 0..1)
        std::unique_ptr<QOpenGLBuffer> mwIbo;  ///< triangle indices
        int mwGridX = 0;          ///< lattice for which VBO/IBO are built
        int mwGridY = 0;
        int mwIndexCount = 0;
        int mwFrame = 0;          ///< uFrame since compilation (deterministic)

        // GPU particle node (strand G2, S69): update + render program,
        // state as RGBA32F ping-pong (one texel = pos.xy + vel.xy).
        // Compile errors again in the shared stError (see Mesh Warp note).
        std::unique_ptr<QOpenGLShaderProgram> gpUpdate;
        std::unique_ptr<QOpenGLShaderProgram> gpRender;
        std::string gpCompiled;   ///< forceCode snapshot behind the programs
        std::unique_ptr<QOpenGLFramebufferObject> gpStateFbo[2];
        int gpCur = 0;            ///< index of the CURRENT state
        int gpRows = 0;           ///< state rows for which the FBOs exist
        bool gpFresh = true;      ///< the next update pass initializes (uReset)

        // videoSource node (S70): LumiViz source node file/camera/test recording.
        // Frame step runs through the VideoFrameCache (deterministic),
        // camera/streaming through the LiveVideoFeed (driven by the clock).
        std::shared_ptr<lumi::services::VideoFrameCache::Clip> vsClip;
        std::string vsSource;     ///< resolved source (change detection, S55 rule)
        unsigned int vsTexture = 0;  ///< GL texture of the most recently uploaded image
        int vsTexW = 0;           ///< image dimensions of the texture (for the fitting)
        int vsTexH = 0;
        int vsLastIndex = -1;     ///< most recently uploaded cache frame index
        double vsPhase = 0.0;     ///< frame step accumulator (sim clock x fps x tempo)
        std::uint64_t vsLiveNumber = 0;  ///< most recently uploaded live image number
        bool vsLive = false;      ///< live feed started -> stop() on cleanup

        // Pixel Filter node (S70): fragment program of the user filter.
        // Compile errors again in the shared stError (see Mesh Warp note).
        std::unique_ptr<QOpenGLShaderProgram> pfProgram;
        std::string pfCompiled;   ///< code snapshot behind the program
        int pfFrame = 0;          ///< uFrame since compilation (deterministic)

        // ISF filter node (S72): its own program PAIR — unlike the
        // other GPU nodes, an ISF shader also brings a vertex stage
        // with it. Compile errors again in the shared stError.
        std::unique_ptr<QOpenGLShaderProgram> isfProgram;
        std::string isfFragCompiled;  ///< fragment snapshot behind the program
        std::string isfVertCompiled;  ///< vertex snapshot behind the program
        /// The sampler names are part of the shader TEXT (uniform lines) —
        /// if the source list changes, it has to be recompiled.
        std::string isfSourceSignature;
        /// Likewise the controls: their names and types are uniform lines
        /// in the prelude.
        std::string isfParamSignature;
        int isfFrame = 0;         ///< FRAMEINDEX since compilation
        /// Geometry for single triangle and lattice. The quad needs none —
        /// the shared `m_quadVao` serves for that (same attribute layout).
        std::unique_ptr<QOpenGLVertexArrayObject> isfVao;
        std::unique_ptr<QOpenGLBuffer> isfVbo;
        int isfVertexCount = 0;  ///< vertices in the VBO
        int isfGeometryKind = -1;    ///< geometry kind for which the buffer was built
        int isfGeoX = 0;          ///< lattice size for which it was built
        int isfGeoY = 0;
        /// Multipass (ISF `PASSES`): one buffer PAIR per TARGET. The pair is
        /// necessary because a pass may read its OWN target — that is
        /// the feedback case (`PERSISTENT`): the previous frame is read,
        /// the new image is written. Without a pair the same buffer would be read
        /// and written at the same time (undefined).
        struct IsfTarget
        {
            std::array<std::unique_ptr<QOpenGLFramebufferObject>, 2> fbo;
            int cur = 0;   ///< which of the two carries the FRESH image
            int imageWidth = 0;
            int imageHeight = 0;
            bool floatingPoint = false;
        };
        std::vector<IsfTarget> isfTargets;
        std::string isfPassSignature;  ///< snapshot for which the targets are built
    };

    /** Render-thread state of one list node, keyed by ChainNode::nodeId. */
    struct ListRuntime
    {
        SurfacePair surface;       ///< persistent thisfb (trails inside the list)
        int beatFramesLeft = 0;    ///< OnBeat activation window
        bool needsClear = true;    ///< first use → clear
        bool seenThisFrame = false;
        // EEL list slots (compiled lazily on the render thread).
        // NB: member cannot be named "slots" — Qt reserves that keyword.
        std::unique_ptr<lumi::scripting::ScriptSlotHost> slotHost;
        std::string compiledInit;   ///< sources the current compile is based on
        std::string compiledFrame;
        std::string compiledSong;   ///< Song-Slot (S82)
    };

    /**
     * Render-thread state of one host group (HG1), keyed by nodeId: an own
     * persistent surface (the group's feedback image — never cleared per
     * frame), an OWN buffer pool (Buffer-Save slots do not leak between
     * groups) and an OWN ScriptContext (reg/q/gmegabuf group-local).
     */
    struct GroupRuntime
    {
        SurfacePair surface;
        bool needsClear = true;
        bool seenThisFrame = false;
        std::unique_ptr<lumi::render::OffscreenBufferPool> pool;
        std::shared_ptr<lumi::scripting::ScriptContext> context;
        /// HG2: blend weight 0..1 — follows `enabled` over crossfadeSeconds
        /// (starting at 0 = freshly activated groups fade IN); a
        /// deactivated group keeps rendering until the weight reaches 0.
        double blendWeight = 0.0;
        /// Block F (S86): `crossfadeSeconds` after the parameter script of the
        /// last frame (< 0 = none). The script runs AFTER the children,
        /// the blend weight is moved before that — so a script value applies
        /// from the next frame on.
        double crossfadeScript = -1.0;
        /// HG3: runtime since (re)activation of the group — progress source
        /// for Milkdrop nodes in the group (a playlist will later provide the
        /// real slot duration); reset on a fresh start after a complete fade-out.
        double activeSeconds = 0.0;
    };

    bool ensureSurfacePair(SurfacePair& pair, int width, int height,
                           bool* outResized = nullptr);
    void destroySurfaces();
    bool ensurePipelines();

    // Active render target = top of the surface stack (root at the bottom).
    [[nodiscard]] SurfacePair& active() { return *m_surfaceStack.back(); }
    void bindActive();

    // =========================================================================
    // Chain walk (render thread)
    // =========================================================================

    void renderNode(const lumi::multieffect::ChainNode& node);
    void renderList(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::ListParams& params);
    /// Host group (HG1): children render onto the persistent group buffer
    /// (feedback, no per-frame clear) with the group's own buffer pool +
    /// ScriptContext; blendOut mixes the group image onto the parent.
    void renderHostGroup(const lumi::multieffect::ChainNode& node,
                         const lumi::multieffect::HostGroupParams& params);
    void runClear(const lumi::multieffect::ChainNode& node,
                 const lumi::multieffect::ClearParams& params);
    /// Milkdrop mega node (N1): renders the fixed MilkDrop pipeline into the
    /// active chain buffer (composite target = the FBO bound at the core's frame start)
    void runMilkdropNode(const lumi::multieffect::ChainNode& node,
                         const lumi::multieffect::MilkdropNodeParams& params);
    /// Pass host audio (channel copies) through to the Milkdrop core, interleaved
    void feedMilkAudio(MilkdropVisualizer& milk);
    void runFadeout(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::FadeoutParams& params);
    void runInvert();
    void runBrightness(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::BrightnessParams& params);
    void runFastBrightness(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::FastBrightnessParams& params);
    void runBlur(const lumi::multieffect::ChainNode& node,
                const lumi::multieffect::BlurParams& params);
    void runMirror(const lumi::multieffect::ChainNode& node,
                   const lumi::multieffect::MirrorParams& params);
    void runOnBeatClear(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::OnBeatClearParams& params);
    void runColorfade(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::ColorfadeParams& params);
    void runColorModifier(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::ColorModifierParams& params);
    void runMovement(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::MovementParams& params);
    void runDynamicShift(const lumi::multieffect::ChainNode& node,
                         const lumi::multieffect::DynamicShiftParams& params);
    void runDynamicDistanceModifier(
        const lumi::multieffect::ChainNode& node,
        const lumi::multieffect::DynamicDistanceModifierParams& params);
    void runMovingParticle(const lumi::multieffect::ChainNode& node,
                           const lumi::multieffect::MovingParticleParams& params);
    void runColorMap(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::ColorMapParams& params);
    void runBufferBlend(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::BufferBlendParams& params);
    void runJherikoGlobal(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::JherikoGlobalParams& params);
    void runColorClip(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::ColorClipParams& params);
    void runUniqueTone(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::UniqueToneParams& params);
    void runInterleave(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::InterleaveParams& params);
    void runConvolution(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::ConvolutionParams& params);
    void runNormalise();
    void runMultiFilter(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::MultiFilterParams& params);
    void runAddBorders(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::AddBordersParams& params);
    void runSimpleScope(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::SimpleScopeParams& params);
    void runBassSpin(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::BassSpinParams& params);
    void runOscStar(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::OscStarParams& params);
    void runOscRing(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::OscRingParams& params);
    void runRotatingStars(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::RotatingStarsParams& params);
    void runPicture(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::PictureParams& params);
    void runText(const lumi::multieffect::ChainNode& node,
                 const lumi::multieffect::TextParams& params);
    void runLyrics(const lumi::multieffect::ChainNode& node,
                   const lumi::multieffect::LyricsParams& params);
    /// One image row of the lyrics: `front` in `color` (current line or words
    /// already sung), `back` in the preview color; `tiny` = half height.
    /// A piece of the current line with its own color and size (S90, LB2:
    /// a word — sung, right now, not yet).
    struct LyricsSegment
    {
        std::string text;
        std::uint32_t color = 0;
        float scale = 1.0f;  ///< size relative to the font of the line
    };
    struct LyricsDisplay
    {
        std::string front;
        std::string back;
        std::uint32_t color = 0;
        bool tiny = false;
        bool running = false;  ///< the current line (S90, LB1: its own line image)
        /// Not empty = the line piece by piece (LB2) instead of `front`/`back`.
        std::vector<LyricsSegment> pieces;
    };
    /// Which rows a call rasterizes and composites (S90, LB1). The placement
    /// is always computed over ALL rows — each is where it would be with `All`.
    enum class LyricsRows { All, Rest, Running };
    /// Rasterize rows (only when the state has changed) and lay them over the image —
    /// shared by Lyrics and Lyrics Trail (S87). `Running` rasterizes a
    /// strip into `rt.lyricsImage`.
    void drawLyricsLines(LeafRuntime& rt, const lumi::multieffect::LyricsParams& params,
                             const std::vector<LyricsDisplay>& rows,
                             LyricsRows series = LyricsRows::All);
    /// Lyrics Trail (S87): draw the line that has just ended once more at this
    /// position of the chain; font and placement from the lyrics node `source`.
    void runLyricsTrail(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::LyricsTrailParams& params);
    /// Shape (S121): the contours of a `.lvcontour` as lines, from their
    /// Fourier series with `harmonics` partials; EEL quartet with Point per
    /// point of the line; with `showCircles` also the circles and arms.
    void runShape(const lumi::multieffect::ChainNode& node,
                  const lumi::multieffect::ShapeParams& params);
    /// XY Scope (S121): left against right, one point per sample, at full
    /// precision; EEL quartet with Point per sample.
    void runXyScope(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::XyScopeParams& params);
    [[nodiscard]] const lumi::multieffect::ChainNode* findLyricsNode(
        const std::string& name) const;
    /// Lay the glyph texture `texture` over the current image (S86; the same
    /// pass as in the text node). blend: 0 replace, 1 additive, 2 50/50.
    /// `x/y/b/h` (S90): place of the texture in the image in shares, y from the top —
    /// the default is the whole image.
    void composeGlyphLayer(unsigned int texture, int blend, int strengthPercent = 100,
                           float x = 0.0f, float y = 0.0f, float b = 1.0f, float h = 1.0f,
                           bool premult = false);
    /// S90, decision B3 a1: one font size per song. Returns the factor
    /// (0.5..1) by which the font `px` (chain dimensions) is set smaller for ALL lines
    /// so that the longest line of the lyrics fits the
    /// width — font and line spacing go together, the placement stays stable
    /// over the song. What still does not fit at 50 % is shrunk individually.
    [[nodiscard]] double lyricsSongFactor(LeafRuntime& rt,
                                          const lumi::multieffect::LyricsParams& params,
                                          double px);
    /// S90, B2 a: compose the rows from word masks on the graphics card
    /// (instead of rasterizing them on the CPU) and composite them — for nodes whose
    /// fields can change per frame (script, modulation) or that
    /// highlight the current word. `basis` = the saved fields of the
    /// node (reference for mask size and stroke width).
    void drawLyricsMasks(LeafRuntime& rt, const lumi::multieffect::LyricsParams& basis,
                             const lumi::multieffect::LyricsParams& params,
                             const std::vector<LyricsDisplay>& rows);
    void runAvi(const lumi::multieffect::ChainNode& node,
                const lumi::multieffect::AviParams& params);
    /// Release the VfW handles of an AVI node (safe on empty runtimes).
    static void closeAviRuntime(LeafRuntime& rt);
    /// videoSource source node (S70): file (frame step/streaming),
    /// camera (live, only with permission) or test recording.
    void runVideoSource(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::VideoSourceParams& params);
    /// Pixel Filter node (S70): user GLSL per pixel (style filter strand).
    void runPixelFilter(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::PixelFilterParams& params);
    void runIsfFilter(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::IsfFilterParams& params);
    /// Provide the geometry buffers of the ISF node for the selected geometry kind
    /// (single triangle/lattice; the quad uses the shared `m_quadVao`).
    /// Rebuilds only if geometry kind or lattice size have changed.
    void ensureIsfGeometry(LeafRuntime& rt,
                               const lumi::multieffect::IsfFilterParams& params);
    /// Provide the buffers of the multipass targets (size from the
    /// WIDTH/HEIGHT expressions). Rebuilds only if declaration or
    /// image size have changed.
    void ensureIsfTargets(LeafRuntime& rt,
                           const lumi::multieffect::IsfFilterParams& params);
    /// GL blend state for an AVS BLEND_LINE mode 0..9 (S9; 8 falls back to add).
    static void applyLineBlend(int mode, int adjustAlpha);
    /// Restore GL_FUNC_ADD + disable blending after a line-blend draw.
    static void resetLineBlend();
    void runPictureII(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::PictureIIParams& params);
    void runTexer(const lumi::multieffect::ChainNode& node,
                  const lumi::multieffect::TexerParams& params);
    void runTexerII(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::TexerIIParams& params);
    void runTriangle(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::TriangleParams& params);
    /// Decode the base64 image into rt.picTexture once; true when ready.
    bool ensureEmbeddedTexture(LeafRuntime& rt, const std::string& imageData,
                               bool fallbackDot = false);
    /// Draw an embedded (base64) image over the frame, blended.
    void drawEmbeddedImage(LeafRuntime& rt, const std::string& imageData, int blend,
                           bool keepAspect);
    /// Draw a scope point-list via the shared ScopeRenderer. Honors an active
    /// Set Render Mode (S3/S9: BLEND_LINE + line width); additive otherwise.
    void drawScopeShape(const std::vector<lumi::modules::SuperscopePoint>& pts, bool dots);
    /// Dot-batch variant (Dot Grid/Plane/Fountain). blend: 0 replace,
    /// 1 additive, 2 50/50, 3 BLEND_LINE (follows SRM — reference default).
    void drawDots(const std::vector<lumi::modules::SuperscopePoint>& pts, float dotSize,
                  int blend = 3);
    void runDynamicMovement(const lumi::multieffect::ChainNode& node,
                            const lumi::multieffect::DynamicMovementParams& params);
    /** Shared grid-warp: run the module, build the mesh, sample current→partner. */
    /// Options for applyGridWarp beyond the mandatory grid geometry.
    struct GridWarpOptions
    {
        bool wrap = false;
        bool blend = false;        ///< alpha-mix moved pixel onto the original
        bool nomove = false;       ///< no displacement, alpha-blend source only
        bool staticField = false;  ///< evaluate the field only on compile/resize
        bool subpixel = true;      ///< bilinear (on) vs nearest (off) sampling
        unsigned int srcTexture = 0;  ///< warp source; 0 = current frame
    };
    void applyGridWarp(LeafRuntime& rt, int xres, int yres,
                       const GridWarpOptions& opt);
    /**
     * Bit-faithful warp pass for Dynamic Movement (r_dmove): the fixed-point table
     * of the lattice goes to the shader as an integer texture, and the shader
     * recomputes the separable integer interpolation of the original in closed form.
     * Returns false if the original aborts on this geometry (band of width 0).
     */
    bool applyGridWarpFx(LeafRuntime& rt, int xres, int yres,
                         const GridWarpOptions& opt);
    void applyGridScatter(LeafRuntime& rt, int xres, int yres,
                          const GridWarpOptions& opt);
    /**
     * Bit-faithful movement pass (r_trans): the point script runs per PIXEL into
     * a table (only on a size/script change), the shader decodes it
     * including the 5-bit subpixel. false = no live point slot (lattice fallback).
     */
    bool applyMovementTable(LeafRuntime& rt,
                            const lumi::multieffect::MovementParams& params);
    void runBlitterFeedback(const lumi::multieffect::ChainNode& node,
                            const lumi::multieffect::BlitterFeedbackParams& params);
    void runRotoBlitter(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::RotoBlitterParams& params);
    /**
     * Shared feedback pass (r_blit/r_rotblit, S48): affine sampling in
     * pixels (src = map*dest + off), wrap = tile modulo as in r_rotblit,
     * blend = BLEND_AVG with the original, subpixel = BLEND4 bilinear.
     */
    void feedbackPass(const QMatrix2x2& map, const QVector2D& off, bool wrap,
                      bool blend, bool subpixel);
    void runBufferSave(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::BufferSaveParams& params);
    void runFyrewurX(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::FyrewurXParams& params);
    void runMetaballs3D(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::Metaballs3DParams& params);
    void runTentacles3D(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::Tentacles3DParams& params);
    void runCustomBpm(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::CustomBpmParams& params);
    void runSetRenderMode(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::SetRenderModeParams& params);
    void runSuperScope(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::SuperScopeParams& params);
    void runDebugBars(const lumi::multieffect::DebugBarsParams& params);
    void runMosaic(const lumi::multieffect::ChainNode& node,
                   const lumi::multieffect::MosaicParams& params);
    void runGrain(const lumi::multieffect::ChainNode& node,
                  const lumi::multieffect::GrainParams& params);
    void runScatter(const lumi::multieffect::ScatterParams& params);
    void runInterferences(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::InterferencesParams& params);
    void runWater(const lumi::multieffect::ChainNode& node,
                  const lumi::multieffect::WaterParams& params);
    void runBump(const lumi::multieffect::ChainNode& node,
                 const lumi::multieffect::BumpParams& params);
    void runWaterBump(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::WaterBumpParams& params);
    /// Bloom (Lights stage 1), in-chain mode (post=false): create the glow
    /// and composite it additively onto the surface; post=true renders as a no-op
    /// (the glow is then created only at present — no feedback).
    void runBloom(const lumi::multieffect::ChainNode& node,
                  const lumi::multieffect::BloomParams& params);
    /// Create the bloom glow: downsample (+threshold) → separable
    /// 25-tap Gauss in rt.bloomRt; returns the glow texture (0 on error).
    /// `threshold`/`radius` are passed in separately because in the node they can
    /// come from the strand D frame copy and not from `params` (S54).
    unsigned int ensureBloomGlow(LeafRuntime& rt,
                                 const lumi::multieffect::BloomParams& params,
                                 unsigned int srcTexture, float threshold,
                                 int radius);
    /// 3D Camera (Lights stage 1): sets m_camera3d for the following 3D modules
    /// (frame state like Set Render Mode); EEL slots as dynamic params.
    void runCamera3D(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::Camera3DParams& params);
    /// SuperScope 3D (Lights stage 1): EEL point loop in world coordinates,
    /// projection via m_camera3d, additive soft sprites or lines.
    void runSuperScope3D(const lumi::multieffect::ChainNode& node,
                         const lumi::multieffect::SuperScope3DParams& params);
    /// Terrain 3D (Lights stage 2): heightfield sim (rings/relax/script
    /// megabuf) + dark mesh (depth) + additive lattice point sprites.
    void runTerrain3D(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::Terrain3DParams& params);
    /// Glow Orbs (Lights stage 2): ellipsoids (gradient+flash, depth) + halos.
    void runGlowOrbs(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::GlowOrbsParams& params);
    /// View/proj from m_camera3d (aspect = internal surface, near 0.05).
    void computeCamera3D(QMatrix4x4& view, QMatrix4x4& proj) const;
    /// Shared depth RT (stage 2 decision 1): attach the depth texture to the
    /// CURRENTLY bound draw FBO, clear it once per frame,
    /// depth test on. end3DDepth() detaches the attachment again.
    void begin3DDepth();
    void end3DDepth();
    void runStarfield(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::StarfieldParams& params);
    void runTimescope(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::TimescopeParams& params);
    void runDotGrid(const lumi::multieffect::ChainNode& node,
                    const lumi::multieffect::DotGridParams& params);
    void runDotPlane(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::DotPlaneParams& params);
    void runDotFountain(const lumi::multieffect::ChainNode& node,
                        const lumi::multieffect::DotFountainParams& params);
    void runChannelShift(const lumi::multieffect::ChainNode& node,
                         const lumi::multieffect::ChannelShiftParams& params);
    void runColorReduction(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::ColorReductionParams& params);
    void runMultiplier(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::MultiplierParams& params);
    void runVideoDelay(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::VideoDelayParams& params);
    void runMultiDelay(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::MultiDelayParams& params);
    void runFractal2D(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::Fractal2DParams& params);
    void runDomainWarp(const lumi::multieffect::ChainNode& node,
                       const lumi::multieffect::DomainWarpParams& params);
    void runFractal3D(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::Fractal3DParams& params);
    void runLyapunov(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::LyapunovParams& params);
    void runKleinian(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::KleinianParams& params);
    void runFractalZoomer(const lumi::multieffect::ChainNode& node,
                          const lumi::multieffect::FractalZoomerParams& params);
    void runStrangeAttractor(const lumi::multieffect::ChainNode& node,
                             const lumi::multieffect::StrangeAttractorParams& params);
    void runFlame(const lumi::multieffect::ChainNode& node,
                  const lumi::multieffect::FlameParams& params);
    void runReactionDiffusion(const lumi::multieffect::ChainNode& node,
                              const lumi::multieffect::ReactionDiffusionParams& params);
    /// Shadertoy node (strand S): one fragment pass at chain resolution.
    void runShadertoy(const lumi::multieffect::ChainNode& node,
                      const lumi::multieffect::ShadertoyParams& params);
    /// Mesh Warp node (strand G1, S69): user GLSL `warp()` per lattice vertex
    /// in the vertex shader — source UV remap of the current chain image.
    void runMeshWarp(const lumi::multieffect::ChainNode& node,
                     const lumi::multieffect::MeshWarpParams& params);
    /// GPU particle node (strand G2, S69): state ping-pong (pos+vel per
    /// texel) + instanced sprite draw; age/respawn hash-based.
    void runGpuParticles(const lumi::multieffect::ChainNode& node,
                         const lumi::multieffect::GpuParticlesParams& params);
    /// Upload the 512×2 audio texture of the Shadertoy contract (row 0 = FFT,
    /// row 1 = waveform, 0..1) — fresh on every call (1 KiB, not critical).
    void updateShadertoyAudioTexture();
    /// Bake a gradient preset into a node's 256x1 palette LUT (Batch H shared).
    void ensureFractalLut(LeafRuntime& rt, const std::string& preset);

    /// Rebuild m_visdata (AVS layout) from this frame's waveform + spectrum.
    void buildVisData();
    /// Raw visdata bytes (AVS contract, S48): getSpectrum()/getWaveform()
    /// are NORMALIZED (app scale) — effects faithful to AVS read
    /// these blocks instead (spectrum linear /16, waveform bytes ^128 convention);
    /// the same source as getspec/getosc of the scripts (one truth).
    [[nodiscard]] const unsigned char* visSpectrum(int channel) const
    {
        return m_visdata.data() + (channel & 1) * 576;
    }
    [[nodiscard]] const unsigned char* visWaveform(int channel) const
    {
        return m_visdata.data() + (2 + (channel & 1)) * 576;
    }
    /// Normalized wave/spectrum by the AVS channel field: 0 = left,
    /// 1 = right, everything else = center. `getWaveform()`/`getSpectrum()`
    /// mix stereo material to the center themselves (`mixToMono`), so
    /// the center case is exactly the previous call without a channel — a node with
    /// the usual default `channel = 2` keeps drawing unchanged.
    /// ONE place, because Osc Star and Osc Ring make the same selection (S57: there
    /// the channel was not read at all, both probes were silent).
    [[nodiscard]] std::vector<float> waveOfChannel(int channel) const
    {
        return (channel == 0 || channel == 1) ? getWaveformChannel(channel)
                                             : getWaveform();
    }
    [[nodiscard]] std::vector<float> specOfChannel(int channel) const
    {
        return (channel == 0 || channel == 1) ? getSpectrumChannel(channel)
                                             : getSpectrum();
    }
    /// Feed the shared audio contract (visdata + gettime + bass/mid/treb/vol/beat/
    /// time) into a script engine — every scripted module gets the same set (E1).
    void feedAudio(lumi::scripting::LuaScriptEngine& engine);

    /// A control value the parameter script may read and write.
    struct ParamVar
    {
        const char* name;  ///< EEL identifier (lowercase)
        double* value;     ///< in BEFORE the run, out AFTER it
    };

    /**
     * Run the parameter script of a node (strand D, Knoten_Parameter_Konzept §6).
     *
     * If all three sources are empty, NOTHING happens — no host, no transpiler,
     * no Lua call. Only a non-empty field costs compute time (opt-in).
     * The current control values go in as start values, so that a script
     * that sets only one variable leaves all others untouched.
     */
    void runParamScript(LeafRuntime& rt, const char* prefix, const std::string& init,
                        const std::string& frame, const std::string& beat,
                        const std::vector<ParamVar>& vars);

    [[nodiscard]] uint32_t nextRandom();  ///< host LCG (Mirror onbeat-random)

    /** Full-screen transform pass on the active pair: sample current, write partner, swap. */
    void transformPass(QOpenGLShaderProgram& shader);

    /**
     * Blend src over dst.current() into dst.partner(), then swap dst.
     * Ignore is a no-op. For BlendMode::Buffer, `bufferTexture` supplies the
     * global-buffer depth source (`bufferInvert` flips it); a missing buffer
     * (bufferTexture == 0) leaves dst untouched, matching AVS' `if (!buf) break`.
     */
    void blendPass(SurfacePair& dst, unsigned int srcTexture,
                   lumi::multieffect::BlendMode mode, int adjustAlpha,
                   unsigned int bufferTexture = 0, bool bufferInvert = false);

    /** Texture of pool slot `n` at the surface size, or 0 if nothing is saved. */
    unsigned int poolTexture(int n);

    lumi::multieffect::ChainNode m_root;

    // GL state (render thread only)
    SurfacePair m_rootSurface;
    /// Scratch ping-pong for blended Buffer-Save writes into pool FBOs
    SurfacePair m_bufferScratch;
    std::vector<SurfacePair*> m_surfaceStack;
    std::unordered_map<uint64_t, ListRuntime> m_listRuntimes;
    std::unordered_map<uint64_t, GroupRuntime> m_groupRuntimes;  ///< HG1

    /// Host Switcher (S82): runtime per switcher node — running group,
    /// time/beats since the last change, script.
    struct SwitcherRuntime
    {
        int index = -1;          ///< running group 0-based; -1 = fresh
        double seconds = 0.0;   ///< since the last change
        int beats = 0;           ///< since the last change
        bool seenThisFrame = false;
        uint32_t random = 0x5EED82u;  ///< xorshift state for "random"
        std::unique_ptr<lumi::scripting::ScriptSlotHost> host;
        std::string compiled;
        std::string error;
    };
    std::unordered_map<uint64_t, SwitcherRuntime> m_switcherRuntimes;

    // --- Song slot (S82): once per song change, for all script nodes ---
    /// Song change in THIS frame (counter notifySongChanged against the
    /// last seen status, per frame in onRender).
    bool m_frameSong = false;
    /// ~0 = no frame yet: the first frame adopts the status without
    /// earlier song changes counting as new
    uint64_t m_songSeen = ~uint64_t{0};
    /// Song code of the node renderNode is running at the moment (scope as with
    /// activeContext; lists set it anew for their children and back again).
    const std::string* m_nodeSong = nullptr;
    /// Slot "Line" (S89, request by Patrik): only the lyrics node sets this —
    /// for the duration of its runParamScript. Code of the slot, "the line has
    /// changed in this frame", and the values for `line` / `linecount`.
    const std::string* m_nodeLine = nullptr;
    bool m_frameLine = false;
    /// S90, LB3: the same for the current word — code of the slot "Word",
    /// "the word has changed in this frame", `word` and `wordcount`.
    const std::string* m_nodeWord = nullptr;
    bool m_frameWord = false;
    int m_wordNumber = 0;
    int m_wordCount = 0;
    /// S90, LB4: what the script of the lyrics node left behind in this frame as
    /// `linetrigger` / `wordtrigger` (0 = nothing).
    double m_lineTrigger = 0.0;
    double m_wordTrigger = 0.0;
    /// S90 (decision B1 a): state of the script variables right AFTER the Line
    /// field and which of them Line has changed — anew per run of runParamScript,
    /// empty outside a line change with Line code.
    std::vector<double> m_lineValue;
    std::vector<char> m_lineWritten;
    int m_lineNumber = 0;
    int m_lineCount = 0;
    /// Appendix to the compile comparisons of the script places: if only
    /// the song code changes, it is recompiled all the same.
    [[nodiscard]] std::string songKey() const;
    /// Set the song source into a freshly created host (next to Init/Frame/Beat).
    void setSong(lumi::scripting::ScriptSlotHost& host) const;
    /// Does the running node carry song code? (Places with "only if script")
    [[nodiscard]] bool hasSongCode() const { return m_nodeSong != nullptr && !m_nodeSong->empty(); }
    /// Execute the song slot if there was a song change in this frame — BEFORE Frame.
    void runSong(lumi::scripting::ScriptSlotHost& host) const;

    // --- Block F, stage F2: generic field control (Feldsteuerung_Konzept.md) ---
    /// Frame copy of the params of the node renderNode is running at the moment — set
    /// only if the node type is scripted through `runParamScript` and carries
    /// code. `runParamScript` then binds ALL fields of the field table and
    /// writes the results in here; the renderer reads exactly this
    /// copy (it gets it as `params`). Scope as with m_nodeSong.
    lumi::multieffect::EffectParams* m_controlledCopy = nullptr;
    /// Table fields into the variable list of a parameter script and, after
    /// the run, back into m_controlledCopy (type handling, structure rule E3).
    struct FieldBinding;
    void fieldBindingBefore(LeafRuntime& rt, std::vector<ParamVar>& vars,
                        std::vector<FieldBinding>& plan, std::vector<double>& values) const;
    void fieldBindingAfter(LeafRuntime& rt, bool fresh, const std::vector<ParamVar>& vars,
                         const std::vector<FieldBinding>& plan);
    /// Block F (F2b, S85): the same for modules with their OWN script host.
    /// `fieldHostBefore` feeds in the control values BEFORE the slots — at the start
    /// (`fresh`) and when the control has been moved; otherwise the script carries
    /// on. `fieldHostAfter` reads back into m_controlledCopy AFTER the slots
    /// (type handling, structure rule E3). `hand` = names that the renderer feeds in
    /// itself (colors continuous) — fieldHostBefore leaves them out; their
    /// script value ends up in the copy all the same. Names owned by the renderer
    /// (`fieldtable::rendererOwned`, such as SuperScope 3D `size` per point)
    /// are neither fed in nor read back. `without` (S86) excludes names
    /// from reading back too — for variables that the renderer evaluates by
    /// its own rule (Effect List `alphain`/`alphaout`).
    void fieldHostBefore(LeafRuntime& rt, lumi::scripting::LuaScriptEngine& engine, bool fresh,
                     const std::set<std::string>& hand = {});
    void fieldHostAfter(LeafRuntime& rt, lumi::scripting::LuaScriptEngine& engine, bool fresh,
                      const std::set<std::string>& without = {});

    // --- Block F, stage F4: modulation without a formula (S85) ---------------
    /// Runtime of a modulation (per node and field): LFO phase, held
    /// random value, smoothed audio source, beat envelope.
    struct ModState
    {
        double phase = 0.0;
        double holdTime = 0.0;
        double smooth = 0.0;
        double envelope = 0.0;
        uint32_t random = 0;  ///< 0 = not seeded yet
        double cycle = -1.0; ///< F4d: last seen beat cycle (random hold)
    };
    /// F4d (S86): beat clock of the modulation — position in beats (with fraction),
    /// seconds since the last beat, measured beat distance.
    /// S86: tags of the running title (copy for the render thread) and the
    /// status they belong to.
    lumi::multieffect::texttags::SongTags m_songTags;
    lumi::multieffect::lyrics::Lyrics m_lyrics;  ///< S86, same status as the tags
    uint64_t m_songTagsRevision = 0;
    double m_modBeatPhase = 0.0;
    double m_modBeatSince = 0.0;
    double m_modBeatPeriod = 0.5;
    bool m_modBeatFirst = true;
    std::unordered_map<uint64_t, std::unordered_map<std::string, ModState>> m_modState;
    /// Most recently applied value per node and field — for the display in the panel
    std::unordered_map<uint64_t, std::unordered_map<std::string, double>> m_modValues;
    /// audio bands once per frame (the modulation asks for them per field)
    bool m_modBandsValid = false;
    float m_modBass = 0.0f, m_modMid = 0.0f, m_modTreble = 0.0f;
    /// true if the node carries at least one active modulation and its
    /// node switch is on
    [[nodiscard]] static bool isModulated(const lumi::multieffect::ChainNode& node);
    /// Apply the modulations of the node to the frame copy `copy` (before the scripts, E5)
    void applyModulation(const lumi::multieffect::ChainNode& node,
                           lumi::multieffect::EffectParams& copy);
    [[nodiscard]] double modSourceValue(const lumi::multieffect::FieldModulation& m, ModState& z,
                                      uint64_t nodeId);

public:
    /// F4: most recently applied modulation value of a field (panel display);
    /// empty if the field was not modulated in this frame. The caller holds
    /// the render mutex.
    [[nodiscard]] std::optional<double> modulatedValue(uint64_t nodeId,
                                                        const std::string& field) const;

private:

public:
    /// For tests only: sees the finished frame copy after every controlled
    /// node (effect test Block F). Empty = off.
    using ParamObserver =
        std::function<void(const lumi::multieffect::ChainNode&,
                           const lumi::multieffect::EffectParams&)>;
    static void setParamObserver(ParamObserver observer);

private:
    /// Group nodeId -> running (true) / resting (false), set anew per frame by the
    /// switchers; if a group is missing, its `enabled` applies.
    std::unordered_map<uint64_t, bool> m_groupOverride;
    /// S89 (idea by Patrik): groups whose state a switcher holds with "Keep group
    /// state" — set anew per frame by the switchers. A resting
    /// group in it keeps image, runtime and its nested lists.
    std::unordered_set<uint64_t> m_groupBuffers;
    /// Switchers whose buffers are to be cleared (button in the panel) —
    /// processed by the render thread in runHostSwitchers.
    std::unordered_set<uint64_t> m_buffersToClear;
    /// Make the RESTING groups of the list really fresh (decision Patrik
    /// S89 a): image, runtime, pool, script context, nested lists and
    /// the runtimes of all nodes in them. Running groups stay untouched.
    void clearBuffersOf(const std::vector<std::string>& groups);
    /// Keep nested lists of a resting, buffered group
    /// alive (otherwise their runtimes are dropped at the end of the frame).
    void keepBuffersAlive(const lumi::multieffect::ChainNode& node);
    /// Advance all Host Switchers of the top level by one frame and
    /// set m_groupOverride — BEFORE the HG2 weight scan (onRender).
    void runHostSwitchers();
    /// HG2: running weight sum of the normalized group mix — starts
    /// per frame at the background share max(0, 1 - sum of fading groups)
    double m_blendRunningSum = 1.0;
    /// HG3: runtime of the ACTIVE group during the walk over its children (scope as
    /// with activePool/activeContext); -1 = outside any host group
    double m_groupActiveSeconds = -1.0;
    int m_surfaceWidth = 0;
    int m_surfaceHeight = 0;
    bool m_firstFrame = true;
    bool m_pendingRuntimeReset = false;  ///< a new chain was installed (loadAvsFile)
    /// S88: after `recompileChain()` (panel edit) the render thread clears away the
    /// runtimes of nodes that no longer exist in the chain.
    bool m_pendingRuntimePrune = false;
    uint64_t m_idHighWater = 1;         ///< next node id never assigned before (recompileChain)
    // --- unsaved changes (S89)
    QByteArray m_chainRevision;                       ///< the chain as it was last loaded/saved
    mutable bool m_chainTouched = false;          ///< there has been a panel edit since the last comparison
    mutable bool m_chainChangedLast = false;  ///< result of the last comparison
    QByteArray m_karaokeRevision;                      ///< the layer as it was last loaded/saved by name

    /** Free all per-node GL runtimes (render thread, context current). */
    // --- Karaoke layer (S88, KE1)
    void buildKaraokeLayer();     ///< create the fixed nodes of the layer (constructor)
    void computeKaraokeLayer();   ///< after the chain walk: rasterize the line, compute the trail list
    /// onto the bound framebuffer: trail additive, line with alpha;
    /// `level` = Composer seam R2: factor on the strength of each part
    void overlayKaraoke(float level = 1.0f);
    /// Tree of the layer (not in m_root): child 0 = lyrics node, child 1 = list
    /// (Drift, Fadeout, Lyrics Trail). The root itself is never rendered.
    lumi::multieffect::ChainNode m_karaokeRoot;
    /// Ids of the layer nodes: a separate counter far above anything the chain
    /// assigns — their runtimes never clash with those of the chain.
    static constexpr uint64_t kKaraokeIdBasis = 0xF000'0000'0000'0000ull;
    uint64_t m_karaokeIdHighWater = kKaraokeIdBasis + 1;
    /// Does the id belong to a node of the karaoke layer? Its runtimes
    /// survive a change of the chain (S91) — the trail does not break off.
    [[nodiscard]] static constexpr bool isKaraokeId(uint64_t id) { return id >= kKaraokeIdBasis; }
    [[nodiscard]] const lumi::multieffect::ChainNode* karaokeLyricsNode() const;
    [[nodiscard]] const lumi::multieffect::ChainNode* karaokeTrailNode() const;
    bool m_karaokeRunning = false;      ///< the walk of the layer is running (the trail follows its lyrics node)
    bool m_glyphRasterOnly = false;    ///< drawLyricsLines: rasterize, do not composite
    bool m_karaokeDrawn = false;  ///< the layer was active in this frame
    bool m_skipKaraoke = false;   ///< Composer seam R2: this instance never draws the layer
    std::uint64_t m_karaokeVersion = 0;  ///< Composer seam R2: counts `recompileKaraoke()`
    unsigned int m_presentTarget = 0;    ///< Composer seam R1: framebuffer of the present (0 = window)
    int m_movementBuilding = 0;           ///< S94: Movement nodes whose table is still being created in this frame
    std::uint64_t m_movementBuildFrame = 1;  ///< S94: counts the frames for building in slices
    /// K4 b: window size (viewport in onRender) — the line of the layer is
    /// rasterized in it; the trail stays at chain resolution.
    int m_windowWidth = 0;
    int m_windowHeight = 0;
    /// What `drawLyricsLines` rasterizes: everything into one texture (default) or,
    /// for the karaoke layer with a blend mode, fill and contour ring separately.
    enum class GlyphPart { All, FillOnly, ContourOnly };
    GlyphPart m_glyphPart = GlyphPart::All;
    /// Glyph images of the layer for this frame, in compositing order
    /// (S90, LB1: other rows and current line separate, each with its place).
    struct KaraokePlacement
    {
        unsigned int tex = 0;
        bool contour = false;  ///< contour ring: always goes on normally and at full strength
        float x = 0.0f, y = 0.0f, b = 1.0f, h = 1.0f;
        bool premult = false;  ///< canvas of the mask path (B2 a)
    };
    std::unique_ptr<QOpenGLShaderProgram> m_maskShader;  ///< word mask -> color (B2 a)
    std::vector<KaraokePlacement> m_karaokePlacements;
    unsigned int m_karaokeTrailTex = 0;  ///< image of the trail list (0 = none)
    /// Blend mode (0..8) and strength (0..100) for compositing — read per frame from the
    /// nodes of the layer (Lyrics and Lyrics Trail, after their scripts).
    int m_karaokeLineKind = 0;
    int m_karaokeLineStrength = 100;
    int m_karaokeTrailKind = 1;
    int m_karaokeTrailStrength = 100;
    std::unique_ptr<QOpenGLShaderProgram> m_overlayShader;  ///< texture 1:1, optionally y-mirrored

    /// Discard the runtimes of the chain (change of the chain); those of the
    /// karaoke layer stay, except on teardown (`alsoLayer`).
    void resetRuntimes(bool alsoLayer = false);
    /// Release GL objects, VfW handles, Milkdrop core and live feed of ONE runtime
    /// (render thread; without a GL context only the feed).
    void releaseLeafRuntime(uint64_t id, LeafRuntime& rt);
    /// S88: clear away the runtimes of all nodes that no longer exist in `m_root`
    /// (after a panel edit). Ids are never reused (S87) —
    /// without this the state of a removed node would stay around until the next
    /// load, and its video/camera feed would keep running.
    void cleanUpOrphanedRuntimes();

    std::unique_ptr<QOpenGLShaderProgram> m_fadeShader;
    std::unique_ptr<QOpenGLShaderProgram> m_invertShader;
    std::unique_ptr<QOpenGLShaderProgram> m_barsShader;
    std::unique_ptr<QOpenGLShaderProgram> m_blendShader;
    std::unique_ptr<QOpenGLShaderProgram> m_brightShader;
    std::unique_ptr<QOpenGLShaderProgram> m_blurShader;
    std::unique_ptr<QOpenGLShaderProgram> m_mirrorShader;
    /// field shader of the Metaballs 3D rebuild (S52)
    std::unique_ptr<QOpenGLShaderProgram> m_metaballShader;
    std::unique_ptr<QOpenGLShaderProgram> m_colorfadeShader;
    std::unique_ptr<QOpenGLShaderProgram> m_lutShader;
    std::unique_ptr<QOpenGLShaderProgram> m_warpShader;
    std::unique_ptr<QOpenGLShaderProgram> m_warpFxShader;  ///< r_dmove fixed point
    std::unique_ptr<QOpenGLShaderProgram> m_moveTabShader;  ///< r_trans table
    std::unique_ptr<QOpenGLShaderProgram> m_moveRemapShader;
    std::unique_ptr<QOpenGLShaderProgram> m_textShader;
    /// videoSource overlay (S70): fitting + opacity + blend in one pass
    std::unique_ptr<QOpenGLShaderProgram> m_videoShader;
    std::unique_ptr<QOpenGLShaderProgram> m_feedbackShader;
    std::unique_ptr<QOpenGLShaderProgram> m_mosaicShader;
    std::unique_ptr<QOpenGLShaderProgram> m_grainShader;
    std::unique_ptr<QOpenGLShaderProgram> m_scatterShader;
    std::unique_ptr<QOpenGLShaderProgram> m_interfShader;
    std::unique_ptr<QOpenGLShaderProgram> m_waterShader;
    std::unique_ptr<QOpenGLShaderProgram> m_bumpShader;
    std::unique_ptr<QOpenGLShaderProgram> m_presentShader;  ///< Quad-Present (Render Scale, S47)
    std::unique_ptr<QOpenGLShaderProgram> m_bloomDownShader;   ///< Bloom: Downsample + Threshold
    std::unique_ptr<QOpenGLShaderProgram> m_bloomGaussShader;  ///< Bloom: separable 25-tap Gauss
    std::unique_ptr<QOpenGLShaderProgram> m_bloomCompShader;   ///< Bloom: additives Composite + Vignette
    std::unique_ptr<QOpenGLShaderProgram> m_sprite3dShader;    ///< SuperScope 3D: Soft-Sprites
    std::unique_ptr<QOpenGLShaderProgram> m_terrain3dShader;   ///< Terrain 3D: opaque mesh + fog
    std::unique_ptr<QOpenGLShaderProgram> m_orb3dShader;       ///< Glow Orbs: ellipsoid + gradient
    std::unique_ptr<QOpenGLShaderProgram> m_flatShader;        ///< Flat-Color-Fill (my_triangle, S48)
    std::unique_ptr<QOpenGLShaderProgram> m_shiftShader;  ///< Dynamic Shift (r_shift)
    std::unique_ptr<QOpenGLShaderProgram> m_ddmShader;    ///< Dynamic Distance Modifier (r_ddm)
    std::unique_ptr<QOpenGLShaderProgram> m_colorMapShader;  ///< Color Map APE
    std::unique_ptr<QOpenGLShaderProgram> m_bufferBlendShader;  ///< Buffer blend APE
    std::unique_ptr<QOpenGLShaderProgram> m_pictureShader;      ///< Picture (r_picture)
    std::unique_ptr<QOpenGLShaderProgram> m_spriteShader;       ///< Texer / Texer II sprites
    std::unique_ptr<QOpenGLShaderProgram> m_colorClipShader;    ///< Color Clip (r_contrast)
    std::unique_ptr<QOpenGLShaderProgram> m_uniqueToneShader;   ///< Unique Tone (r_onetone)
    std::unique_ptr<QOpenGLShaderProgram> m_interleaveShader;   ///< Interleave (r_interleave)
    std::unique_ptr<QOpenGLShaderProgram> m_convolutionShader;  ///< Convolution APE
    std::unique_ptr<QOpenGLShaderProgram> m_normaliseShader;    ///< Normalise APE
    std::unique_ptr<QOpenGLShaderProgram> m_multiFilterShader;  ///< MultiFilter APE
    std::unique_ptr<QOpenGLShaderProgram> m_addBordersShader;   ///< Add Borders APE
    std::unique_ptr<QOpenGLFramebufferObject> m_reduceFbo;      ///< Normalise min/max readback (32x32)
    /// convolution pass 2 target (in-place edge, S59) — reads pass 1 + input
    std::unique_ptr<QOpenGLFramebufferObject> m_convScratch;
    std::unique_ptr<QOpenGLShaderProgram> m_wbPropShader;  ///< water-bump wave propagation
    std::unique_ptr<QOpenGLShaderProgram> m_wbDispShader;  ///< water-bump refraction
    std::unique_ptr<QOpenGLShaderProgram> m_timescopeShader;
    std::unique_ptr<QOpenGLShaderProgram> m_apeShader;  ///< Channel Shift / Color Reduction / Multiplier
    std::unique_ptr<QOpenGLShaderProgram> m_fractal2DShader;  ///< Fractal 2D escape-time (Batch H)
    std::unique_ptr<QOpenGLShaderProgram> m_domainWarpShader;  ///< Domain-warp fBm (Batch H)
    std::unique_ptr<QOpenGLShaderProgram> m_fractal3DShader;   ///< Fractal 3D raymarch (Batch H)
    std::unique_ptr<QOpenGLShaderProgram> m_lyapunovShader;    ///< Lyapunov (Batch H)
    std::unique_ptr<QOpenGLShaderProgram> m_kleinianShader;    ///< Kleinian tiling (Batch H)
    std::unique_ptr<QOpenGLShaderProgram> m_rdShader;          ///< Reaction-Diffusion sim/show (Batch H)
    unsigned int m_specTex = 0;  ///< 1D spectrum upload for Timescope (deleted in onCleanup)
    /// Shadertoy audio (strand S): shared 512×2 R8 texture (row 0 = FFT,
    /// row 1 = waveform); uploaded fresh per runShadertoy, released in onCleanup
    unsigned int m_stAudioTex = 0;
    /// FFT smoothing state of the Shadertoy audio texture (S67): WebAudio
    /// AnalyserNode contract — smoothingTimeConstant 0.8 on the MAGNITUDE,
    /// only after that the dB span [-100,-30] (getByteFrequencyData)
    std::array<float, 512> m_stAudioSmooth{};
    /// ISF audio (S72): ISF expects TWO separate textures — `audio` carries
    /// the waveform, `audioFFT` the spectrum (width = samples/bins, height =
    /// channels). Feeding them from the same calculation as the
    /// Shadertoy texture is intentional: the dB scale and the 0.8 smoothing
    /// (S67 finding) must not diverge, otherwise the same
    /// piece of music would look different depending on the node type.
    unsigned int m_isfWaveTex = 0;
    unsigned int m_isfFftTex = 0;
    /// Frame stamp of the three audio textures: EVERY node that wants audio
    /// requests them — without this guard a chain with three such
    /// nodes would upload the same data three times per frame.
    std::uint64_t m_audioTexFrame = 0;
    bool m_audioTexCurrent = false;
    /// Builds all three audio textures from ONE calculation — at most once
    /// per frame. `updateShadertoyAudioTexture` calls it as well.
    void updateAudioTextures();

    // Multi Delay: 6 host-shared frame ring buffers (r_multidelay), cleared with
    // the runtimes. Input nodes fill them; output nodes read the delayed frame.
    std::vector<std::unique_ptr<QOpenGLFramebufferObject>> m_mdRing[6];
    int m_mdHead[6] = {0, 0, 0, 0, 0, 0};
    int m_mdW = 0;
    int m_mdH = 0;
    std::unique_ptr<QOpenGLVertexArrayObject> m_quadVao;
    std::unique_ptr<QOpenGLBuffer> m_quadVbo;
    std::unique_ptr<QOpenGLVertexArrayObject> m_warpVao;
    std::unique_ptr<QOpenGLBuffer> m_warpVbo;
    std::vector<float> m_warpVertices;  ///< reused CPU scratch for the warp mesh
    /// r_dmove lattice table as an RGBA32I texture (x16, y16, a16, 0) + CPU scratch
    unsigned int m_warpTabTex = 0;
    std::vector<int> m_warpTab;
    // SuperScope 3D: dynamic sprite mesh (6 vertices per point:
    // center.xy + corner.xy + half.xy + rgb; uploaded anew per frame)
    std::unique_ptr<QOpenGLVertexArrayObject> m_sprite3dVao;
    std::unique_ptr<QOpenGLBuffer> m_sprite3dVbo;
    std::vector<float> m_sprite3dVertices;  ///< CPU scratch (like m_warpVertices)
    // Glow Orbs: shared unit sphere (16x12, position = normal)
    std::unique_ptr<QOpenGLVertexArrayObject> m_orbVao;
    std::unique_ptr<QOpenGLBuffer> m_orbVbo;
    std::unique_ptr<QOpenGLBuffer> m_orbIbo;
    int m_orbIndexCount = 0;
    // Flat-fill triangles (my_triangle substitute: Bass Spin mode 1, S48):
    // dynamic pos.xy mesh, uniform color, replace without blend
    std::unique_ptr<QOpenGLVertexArrayObject> m_triVao;
    std::unique_ptr<QOpenGLBuffer> m_triVbo;
    /// Draw GL_TRIANGLES from NDC pairs (x,y per vertex) in a uniform color
    void drawFlatTriangles(const std::vector<float>& xyNdc, const QVector3D& color);
    // Shared depth RT of the opaque 3D modules (stage 2 decision 1):
    // its own texture instead of an FBO attachment pair — survives the color ping-pong.
    unsigned int m_depth3dTex = 0;  ///< GL_DEPTH_COMPONENT24 (onCleanup)
    int m_depth3dW = 0;
    int m_depth3dH = 0;
    bool m_depth3dCleared = false;  ///< clear once per frame (onRender reset)

    std::unordered_map<uint64_t, LeafRuntime> m_leafRuntimes;
    std::vector<float> m_milkWaveScratch;  ///< interleaved audio copies (mega node)
    std::vector<float> m_milkSpecScratch;
    lumi::render::OffscreenBufferPool m_bufferPool;  ///< 8 global buffers (Buffer Save)
    /// HG1: Buffer Save slots of the ACTIVE scope — root points to m_bufferPool,
    /// inside a host group to its GroupRuntime::pool (no leak
    /// between groups). renderHostGroup switches over (stack discipline).
    lumi::render::OffscreenBufferPool* m_activePool = nullptr;
    [[nodiscard]] lumi::render::OffscreenBufferPool& activePool()
    {
        return m_activePool != nullptr ? *m_activePool : m_bufferPool;
    }
    lumi::render::ScopeRenderer m_scopeRenderer;     ///< shared scope draw (E6)
    uint32_t m_rng = 0x9E3779B9u;  ///< host-local LCG state

    // Chain-scoped beat (design doc block 4; mutable within the frame)
    lumi::modules::BeatModule m_beat;
    lumi::modules::BeatEstimator m_beatEstimator{0};
    bool m_frameBeat = false;  ///< beat flag effects/list scripts may mutate
    int m_beatPeriodOverride = 0;  ///< >0: Beat alle N Frames (AvsRef --beat-period)
    /// beat track of the music-derived check signal (S74); overrides the period
    const unsigned char* m_beatTrack = nullptr;
    int m_beatTrackLength = 0;
    int m_beatPeriodFrame = 0;     ///< frame counter of the override (reset on loading)
    int m_importRenderScaleDivisor = 1;  ///< auto render scale on the AVS import (S47)
    /// App default buffer swap (S66; the node setting AppSetting
    /// delegates here — keep = original semantics)
    lumi::multieffect::BufferSwap m_milkBufferChangeDefault =
        lumi::multieffect::BufferSwap::Keep;
    double m_milkBufferFadingDefault = 0.5;  ///< inherited share of the app default
    double m_milkBufferFadeOutSecDefault = 2.0;  ///< fade-out duration (s)
    bool m_milkViewFade = false;  ///< view fade after seeding (S67, QSettings)

    // Live render mode set by a Set Render Mode node for the following render
    // effects (AVS semantics). Reset at frame start; `set` means "override".
    struct RenderMode
    {
        bool set = false;    ///< a Set Render Mode node applied this frame
        int lineWidth = 1;   ///< line width for following scopes (px)
        /// AVS BLEND_LINE 0..9 (r_defs.h:267-283, S9). g_line_blend_mode
        /// starts as REPLACE (0), is reset per frame and saved/reset/restored
        /// around every list (r_list.cpp:693-694/744, S3).
        int lineBlend = 0;
        int alpha = 128;     ///< Adjustable-blend alpha 0..255
    };
    RenderMode m_renderMode;

    // 3D camera state, set by a camera3d node for the following
    // 3D modules (Lights stage 1). Reset per frame to the fallback camera:
    // position 0/0/+1/tan(fov/2), looking at the origin (three.js convention
    // as in Lights: x+ right, y+ up, z+ toward the viewer) — x/y in [-1,1] at
    // z=0 fill the image (vertically). Fog off (start >= end).
    struct Camera3D
    {
        QVector3D pos{0.0f, 0.0f, 3.7320508f};
        QVector3D target{0.0f, 0.0f, 0.0f};
        float fovDeg = 30.0f;
        float rollDeg = 0.0f;
        float fogStart = 0.0f;   ///< fog active only if fogEnd > fogStart
        float fogEnd = 0.0f;
        QVector3D fogColor{0.0f, 0.0f, 0.0f};
    };
    Camera3D m_camera3d;

    // AVS-layout visualisation data (spectrum L/R + waveform L/R, 576 each),
    // rebuilt once per frame and fed to every scripted engine (getspec/getosc).
    std::array<unsigned char, 576 * 4> m_visdata{};

    // Preset-local shared script state (decision §10.3)
    std::shared_ptr<lumi::scripting::ScriptContext> m_scriptContext;
    /// HG1: context of the ACTIVE scope — script hosts are created against
    /// it (reg/q/gmegabuf stay local to the group). Root = m_scriptContext.
    std::shared_ptr<lumi::scripting::ScriptContext> m_activeContext;
    [[nodiscard]] const std::shared_ptr<lumi::scripting::ScriptContext>& activeContext()
    {
        return m_activeContext ? m_activeContext : m_scriptContext;
    }

    // Frame-scoped inputs
    float m_time = 0.0f;       ///< seconds since init (DebugBars orbit)
    /// Clock value BEFORE the increment of this frame — this is the clock that
    /// EEL `gettime()` sees: AVS measures "seconds since start", the first
    /// frame reads 0. With `m_time` (already incremented) it read 1/60 — so a
    /// preset with a 1 s FPS counting window (el-vis_hypno07) fired its window
    /// one frame too early with counter value 0 and measured fps=0 (S59).
    /// DOUBLE, a separate accumulator: the float sum of m_time drifts by one
    /// millisecond after two dozen frames — exactly the granularity in which
    /// gettime() ticks.
    double m_scriptClock = 0.0;
    double m_scriptClockAccum = 0.0;  ///< sum of all dt (double)
    float m_deltaTime = 0.0f;  ///< seconds since last frame (script modules)
    float m_audioLevel = 0.0f; ///< smoothed waveform RMS 0..1
};
