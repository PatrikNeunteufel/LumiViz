/**
 ****************************************************************************************
 * @file   MilkdropVisualizer.hpp
 * @brief  MilkDrop preset host — MD1 render core (import phase roadmap 6, M3)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * Own visualizer next to MultiEffect (fixed frame pipeline, no effect chain —
 * MilkDrop_Import_Konzept.md §2.1). M3: double buffer, warp mesh with per_pixel
 * equations (per VERTEX), decay, basic waveform (modes 0-7), borders, darken
 * center, MD1 composite (video echo + gamma + brighten/darken/solarize/invert).
 * M4: custom waves + shapes (init/per_frame/per_point with t1-t8 snapshots,
 * up to 16 each — MD3 superset) and motion vectors (reverse propagation
 * through the warp mesh).
 * M5: blur pyramid (3 levels x H+V passes over 6 downsampled textures, ref
 * BlurPasses) + shader stage B — Md1Default/Md1Plus classified shaders render
 * exactly via baked constants (decay/echo/gamma/filters + linear blur mixes);
 * Custom shaders keep the live MD1 fallback (import report says so).
 *
 * Y convention (§2.1): ONE internal math space, no per-draw flips — the single
 * vertical flip happens at the composite (presentation) pass.
 * Shaders (S130, decisions WP1/WP2): every texture we hold (feedback, blur,
 * loaded images) lies GL-up; preset shaders see the reference's space (uv,
 * uv_orig, ang with y DOWN) and read through `lv_koord` in the preamble — the
 * one conversion. Since S131 (S1 a) the same fields also give `rad`/`ang` and
 * the wrap of plain `sampler_main` as the reference does, and (S2 a) square
 * matrices built in the shader are filled row by row like HLSL. Fields
 * warpYOriginal/compYOriginal = false bring back the old look (up to S130).
 *
 * Scripts: EEL (Dialect::Milkdrop) via ScriptSlotHost — Init = per_frame_init,
 * Frame = per_frame, Point = per_pixel. q1-q64 snapshots per the M2 contract
 * (§2.4); `monitor` persists across frames. Audio inputs come from MilkLoudness
 * (bass/mid/treb relative to the long-term average + *_att).
 *
 * Threading: loadMilkFile() is called from the GUI thread under the widget's
 * renderMutex() (MainWindow import path, like MultiEffect::loadAvsFile); it
 * touches no GL. All GL objects live in the render thread (context-change
 * detection like PulsingVisualizer).
 ****************************************************************************************
 */

#pragma once

#include "visualizers/VisualizerBase.hpp"

#include "scripting/ScriptContext.hpp"
#include "scripting/ScriptSlotHost.hpp"
#include "visualizers/milkdrop/MilkdropAudio.hpp"
#include "visualizers/milkdrop/MilkdropLayout.hpp"
#include "visualizers/milkdrop/MilkdropPresetState.hpp"
#include "visualizers/modules/IModule.hpp"
#include "visualizers/modules/processing/MilkLoudness.hpp"
#include "visualizers/render/FeedbackBuffer.hpp"
#include "visualizers/render/ScopeRenderer.hpp"

#include <QImage>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QString>
#include <QStringList>

#include <array>
#include <map>
#include <set>
#include <memory>
#include <vector>

class QOpenGLContext;
class QOpenGLFunctions;

/**
 * @class MilkdropVisualizer
 * @brief MD1 MilkDrop pipeline: warp feedback + waveform + composite
 */
class MilkdropVisualizer : public VisualizerBase
{
public:
    static constexpr int kDefaultMeshX = 32;  ///< original default grid
    static constexpr int kDefaultMeshY = 24;
    static constexpr int kMaxMeshX = 96;      ///< cap, consistent with the DM cap (§6.1)
    static constexpr int kMaxMeshY = 72;
    static constexpr int kWaveSamples = 480;  ///< NUM_WAVEFORM_SAMPLES (defines.h:188)
    static constexpr int kWaveBuffer = 576;   ///< sample buffer incl. peek-ahead

    MilkdropVisualizer();
    ~MilkdropVisualizer() override = default;

    /**
     * @brief Load and translate a .milk preset (no GL; call under renderMutex())
     * @param report Optional import notes (parser warnings, transpile errors)
     * @return false when the file is not a MilkDrop preset at all
     */
    bool loadMilkFile(const QString& path, QStringList* report = nullptr);

    /**
     * @brief Load a translated preset from a .lvfx sister document (M6; no GL,
     *        call under renderMutex()) — MilkdropSerializer format
     */
    bool loadPresetDocument(const QString& path, QStringList* report = nullptr);

    /// @brief Save the current preset as a .lvfx sister document (M6)
    [[nodiscard]] bool savePresetDocument(const QString& path) const;

    /**
     * @brief Adopt an already-translated preset (N1 mega node: the chain node's
     *        params are the SSOT). No GL — scripts compile and shaders
     *        transpile here; GL programs rebuild lazily on the next frame.
     * @param presetDir Texture search base (C2 lookup paths)
     */
    void applyPresetState(lumi::milkdrop::PresetState state, const QString& presetDir,
                          QStringList* report = nullptr);

    /**
     * @brief Embedded images from the .lvfx (S43): key = texture base name
     *        or sprite imageName, value = Base64 of the original file bytes.
     *        Set BEFORE applyPresetState — the loader uses them as a fallback
     *        if the file is not found in the asset folders.
     */
    void setEmbeddedImages(std::map<std::string, std::string> images)
    {
        m_embeddedImages = std::move(images);
    }

    /// HG3: progress source from the host (host group runtime; the playlist
    /// will later provide the real slot duration). < 0 = own 60-s cycle.
    void setProgressOverride(double p) { m_progressOverride = p; }

    /**
     * @brief Buffer change (S66): register the inherited share of the feedback image for the
     *        NEXT frame (no GL — the render thread applies it
     *        before the frame). keep 1 = keep (no-op), 0 = like a cold start
     *        (fresh noise seed), in between = mix of inheritance/seed.
     */
    void requestInheritedFeedback(double keep);

    /**
     * @brief Buffer change "Fade out" (S66): the inherited image dies away over
     *        `seconds` — the echo is damped additionally every frame
     *        (after the warp, BEFORE the fresh drawings of the new preset).
     *        Afterwards only the preset's own share is left in the buffer.
     */
    void requestFeedbackFadeOut(double seconds);

    /**
     * @brief View fade (S67): on ⇒ after every fresh noise seed
     *        (cold-start/resize seed, clear/fading wipe) the
     *        composite fades in from black for ~0.5 s — purely cosmetic on the target,
     *        the buffer dynamics (amplifier ignition) stay untouched.
     *        Default OFF (test benches/triage unchanged); the app switches
     *        it on via QSettings `milkdrop/sichtBlende`.
     */
    void setViewFade(bool an);

    /// @brief Currently loaded preset state (for tests/panel)
    [[nodiscard]] const lumi::milkdrop::PresetState& presetState() const { return m_state; }

    /// @brief Test/Debug (C1): assembled GLSL fragment for a preset shader text;
    ///        `referenceSpace` = the fields warpYOriginal/compYOriginal (S130, default true)
    [[nodiscard]] static std::string debugAssembleFragment(const std::string& hlslText,
                                                           bool isWarp, bool referenceSpace = true);
    /// @brief Test/Debug (C1): the custom passes' vertex shader source
    [[nodiscard]] static const char* debugCustomVertexShader();

    /// @brief Transpiled GLSL of the LOADED preset ("" = MD1 path) — regression
    ///        gate for prepareCustomShaders (Session 41 finding) + standalone
    [[nodiscard]] const std::string& warpCustomSource() const { return m_warpCustomSrc; }
    [[nodiscard]] const std::string& compCustomSource() const { return m_compCustomSrc; }
    /// @brief First GL compile/link error of the custom programs ("" = none)
    [[nodiscard]] const std::string& customGlError() const { return m_customGlError; }

    // =========================================================================
    // Parameters (generic ConfigPanel + VisualizerPresetManager support)
    // =========================================================================

    [[nodiscard]] bool hasParameterSupport() const override { return true; }
    [[nodiscard]] std::vector<lumi::modules::ModuleParamDesc> paramDescs() const override;
    [[nodiscard]] bool getParam(const std::string& id,
                                lumi::modules::ParamValue& out) const override;
    bool setParam(const std::string& id, const lumi::modules::ParamValue& value) override;
    void resetToDefaults() override;

protected:
    void onInitialize() override;
    void onRender(float deltaTime) override;
    void onResize(const QSize& size) override;
    void onCleanup() override;

private:
    // --- per-frame variable block (post-per_frame values driving the render) ---------
    struct FrameVars
    {
        double zoom = 1.0, zoomExp = 1.0, rot = 0.0, warp = 1.0;
        double cx = 0.5, cy = 0.5, dx = 0.0, dy = 0.0, sx = 1.0, sy = 1.0;
        double decay = 0.98, gamma = 2.0;
        double echoZoom = 2.0, echoAlpha = 0.0;
        int echoOrient = 0;
        double waveA = 0.8, waveR = 1.0, waveG = 1.0, waveB = 1.0;
        double waveX = 0.5, waveY = 0.5, waveMystery = 0.0;
        int waveMode = 0;
        bool waveDots = false, waveThick = false, waveAdditive = false, waveBrighten = true;
        bool darkenCenter = false, wrap = true;
        bool invert = false, brighten = false, darken = false, solarize = false;
        double obSize = 0.01, obR = 0, obG = 0, obB = 0, obA = 0;
        double ibSize = 0.01, ibR = 0.25, ibG = 0.25, ibB = 0.25, ibA = 0;
        double mvX = 12.0, mvY = 9.0, mvDX = 0.0, mvDY = 0.0, mvL = 0.9;
        double mvR = 1.0, mvG = 1.0, mvB = 1.0, mvA = 1.0;
        std::array<double, 3> blurMin{0.0, 0.0, 0.0};   ///< blurN_min (per-frame vars)
        std::array<double, 3> blurMax{1.0, 1.0, 1.0};
        double blurEdgeDarken = 0.25;
        std::array<double, 32> qVals{};                 ///< q1-q32 (custom shaders, C1)
        // Styling (S80, not original behavior): preset values, per_frame
        // may overwrite them (drift_lin/dir/rad/ang/cx/cy, weich). Angles
        // here in radians; whether they take effect is decided by the switches in the preset.
        double linStrength = 0.0, linDirection = 0.0;
        double radStrength = 0.0, radAngle = 0.0, radCx = 0.5, radCy = 0.5;
        double soft = 0.0;
    };

    /// One custom wave/shape at runtime: definition + its own script host
    /// (shared preset context) + the frozen post-init t1-t8 values
    struct WaveRuntime
    {
        lumi::milkdrop::WaveState def;
        std::unique_ptr<lumi::scripting::ScriptSlotHost> script;
        std::array<double, 8> tInit{};
    };
    struct ShapeRuntime
    {
        lumi::milkdrop::ShapeState def;
        std::unique_ptr<lumi::scripting::ScriptSlotHost> script;
        std::array<double, 8> tInit{};
    };

    /// One preset sprite at runtime (MilkDrop2077 [SPRITEn]): PRIVATE script
    /// context like the original texmgr slots (no reg/q sharing) + life state
    struct SpriteRuntime
    {
        lumi::milkdrop::SpriteState def;
        std::shared_ptr<lumi::scripting::ScriptContext> context;
        std::unique_ptr<lumi::scripting::ScriptSlotHost> script;
        bool varsSeeded = false;  ///< start values (Sprite* keys) set once
        bool dead = false;        ///< done!=0 → finished (until the preset reload)
    };

    // --- script plumbing ---------------------------------------------------------------
    /// Adopt a translated state: scripts + report + runtime reset (shared tail
    /// of loadMilkFile / loadPresetDocument)
    void applyState(lumi::milkdrop::PresetState state, QStringList* report);
    void rebuildScripts(QStringList* report);
    void runPerFrameInit();
    void pushFrameInputs();                 ///< preset values + audio/time into the engine
    void pullFrameOutputs(FrameVars& fv);   ///< read i/o vars back after per_frame
    void updateAudio(float deltaTime);
    void pushCommonInputs(lumi::scripting::LuaScriptEngine& engine);  ///< audio/time set

    // --- render passes (render thread, context current) ---------------------------------
    bool ensureGlResources();
    void releaseGlResources();
    /// @brief Blur levels the baked composite actually samples (0 = skip passes)
    [[nodiscard]] int activeBlurLevels() const;
    bool ensureBlurTargets(int sourceW, int sourceH);
    void releaseBlurTargets();
    /// Cold-start seed (S63): fill both feedback textures with deterministic
    /// full-range noise — amplifier presets without an energy source
    /// of their own need inherited buffer content (original: undef. VRAM)
    void seedFeedbackNoise(int w, int h);
    /// Cold-start base (S66): the deterministic seed noise as an RGBA8
    /// buffer (or zeros under LUMIVIZ_MILKDROP_NOSEED) — shared source
    /// of seedFeedbackNoise and applyInheritedFeedback
    [[nodiscard]] static std::vector<unsigned char> coldStartBase(int w, int h,
                                                                   bool seedOn);
    /// Buffer change (S66): both feedback textures = inheritance*keep + seed*(1-keep)
    /// (keep<=0: pure seed without readback). Render thread, context current.
    void applyInheritedFeedback(int w, int h, double keep);
    /// @brief H+V blur chain over the previous frame (call BEFORE beginFrame)
    void runBlurPasses(const FrameVars& fv);
    void computeWarpMesh(const FrameVars& fv);
    void drawWarpPass(const FrameVars& fv);
    /// erzwungen = debug overlay (S76): draws even at mv_a=0, alpha 1 —
    /// called as a post-composite overlay, not in the feedback loop
    void drawMotionVectors(const FrameVars& fv, bool forced = false);
    void drawCustomShapes();
    void drawCustomWaves();
    void drawBasicWave(const FrameVars& fv);
    void drawBorders(const FrameVars& fv);
    void drawDarkenCenter();
    void compositeToScreen(const FrameVars& fv);
    /// Calibration grid overlay on the SCREEN (after composite — never enters
    /// the feedback loop); toggled via the `render.debugGrid` parameter
    void drawDebugGrid();
    void drawColorQuads(const float* vertexData, int vertexCount, unsigned int glMode);

    /// bilinear lookup in the warp-mesh UVs: where did (fx,fy) come from?
    [[nodiscard]] bool reversePropagate(double fx, double fy, double& outX,
                                        double& outY) const;

    // --- Stage C1: transpiled custom shaders (GLSL) ---------------------------------------
    /// Transpile Custom warp/comp HLSL at load time (fills m_warp/compCustomSrc)
    void prepareCustomShaders(QStringList* report);
    bool ensureCustomPrograms();      ///< (re)build GL programs when sources changed
    void releaseCustomGl();
    bool ensureNoiseTextures();
    /// C2: resolve + load the preset's custom textures (GUI thread, QImage)
    void loadCustomTextures(const std::vector<std::string>& samplerNames,
                            QStringList* report);
    void ensureCustomTextureUploads();  ///< render thread: QImage -> GL textures
    /// Bind every sampler the program actually uses + feed the per-frame uniforms.
    /// `referenceSpace` = the pass's field warpYOriginal/compYOriginal: plain
    /// `sampler_main` then wraps like the reference (S131, S1 a), else bTexWrap;
    /// the 2D noise samplers get the GL-up copy `m_noiseTexGl` (S3 a).
    void feedCustomUniforms(QOpenGLShaderProgram& program, const FrameVars& fv,
                            unsigned int mainTexture, bool referenceSpace);

    // --- Preset sprites (MilkDrop2077; port of DrawUserSprites) ---------------------------
    void rebuildSprites(QStringList* report);   ///< tail of applyState (GUI, no GL)
    void loadSpriteImages(QStringList* report); ///< GUI thread: QImage + Colorkey→Alpha
    void ensureSpriteUploads();                 ///< render thread (tied to the rev)
    /// Draw over the image after the composite; burn!=0 additionally into the
    /// feedback buffer (the next frame warps it), done!=0 finishes the sprite
    void drawUserSprites();

    // --- preset -------------------------------------------------------------------------
    lumi::milkdrop::PresetState m_state;
    std::shared_ptr<lumi::scripting::ScriptContext> m_context;
    std::unique_ptr<lumi::scripting::ScriptSlotHost> m_script;
    std::vector<WaveRuntime> m_waveRt;      ///< enabled custom waves (M4)
    std::vector<ShapeRuntime> m_shapeRt;    ///< enabled custom shapes (M4)
    bool m_initRan = false;
    double m_monitor = 0.0;                 ///< persists across frames (original)

    // --- audio / time ---------------------------------------------------------------------
    lumi::modules::MilkLoudness m_loudness;
    double m_time = 0.0;
    double m_fps = 60.0;
    long m_frame = 0;
    // Loudness diagnostics (S43): min/max since the last trace line
    // (first line after ~1 s, then ~every 5 s)
    int m_traceFrames = 0;
    bool m_traceFirst = true;
    double m_traceBassMin = 1.0;
    double m_traceBassMax = 1.0;
    std::array<float, kWaveBuffer> m_waveL{};     ///< smoothed waveform (basic wave, spec §0)
    std::array<float, kWaveBuffer> m_waveR{};
    std::array<float, kWaveBuffer> m_waveRawL{};  ///< unsmoothed (custom waves filter themselves)
    std::array<float, kWaveBuffer> m_waveRawR{};
    std::vector<float> m_spectrumL;               ///< frame copies (custom spectrum waves)
    std::vector<float> m_spectrumR;

    // --- GL ------------------------------------------------------------------------------
    QOpenGLContext* m_lastContext = nullptr;
    /// Composite target: the draw FBO bound on ENTRY to onRender (standalone:
    /// Qt default FBO; mega node: active chain buffer of the MultiEffect host)
    unsigned int m_targetFbo = 0;
    lumi::render::FeedbackBuffer m_feedback;
    /// Buffer change (S66): registered inherited share for the next frame
    /// (-1 = nothing pending; the GUI thread writes under renderMutex, the render
    /// thread consumes before the frame)
    double m_pendingInheritedFeedback = -1.0;
    /// Cold-start seed is pending — it is laid only AFTER the first frame,
    /// because the original core zeroes the buffer in the first frame (S75).
    bool m_seedPending = false;
    /// Styling (S80): accumulator + pendulum phase for drift/blur
    /// (MilkdropLayout.hpp). Runs on across edits so that dragging a control
    /// does not make the image jump.
    lumi::milkdrop::LayoutRun m_layoutRun;
    /// Stream matching log (S80): draw count at the end of the previous frame
    std::uint64_t m_randLogState = 0;
    /// Audio like MilkDrop 2 (S80, PresetState::audioOriginal): waveform,
    /// spectrum, alignment and band energies of the core (MilkdropAudio.hpp) —
    /// source of the custom waves and of bass/mid/treb
    lumi::milkdrop::MilkdropAudio m_milkAudio;
    /// Load diagnostics (S66): >0 = trace the audio feed for this many more frames
    int m_traceLoadFrames = 0;
    /// Timed fade-out (S66): remaining time/duration in seconds (<=0 = inactive).
    /// During the remaining time a dim pass damps the echo after the warp such
    /// that after the duration the inheritance falls below 8-bit visibility.
    double m_inheritedFadeOutRemaining = 0.0;
    double m_inheritedFadeOutDuration = 0.0;
    /// View fade (S67): the composite fades in from black after a fresh seed
    /// (cosmetic, see setViewFade). Remainder in seconds, <=0 = inactive.
    static constexpr double kViewFadeSec = 0.5;
    bool m_viewFadeOn = false;
    double m_viewFadeRemaining = 0.0;
    lumi::render::ScopeRenderer m_scope;
    std::unique_ptr<QOpenGLShaderProgram> m_warpProgram;    ///< pos+uv, prev texture × decay
    std::unique_ptr<QOpenGLShaderProgram> m_textureProgram; ///< pos+uv quad × uniform color
    std::unique_ptr<QOpenGLShaderProgram> m_colorProgram;   ///< pos+rgba (borders/filters)
    std::unique_ptr<QOpenGLShaderProgram> m_shapeProgram;   ///< pos+uv+rgba (textured shapes)
    std::unique_ptr<QOpenGLShaderProgram> m_blurHProgram;   ///< long horizontal blur pass
    std::unique_ptr<QOpenGLShaderProgram> m_blurVProgram;   ///< short vertical + edge darken
    std::unique_ptr<QOpenGLShaderProgram> m_blurLayerProgram; ///< composite blur term (scale+bias)
    std::array<unsigned int, 6> m_blurTex{};                ///< 6 chain textures (raw GL ids)
    std::array<unsigned int, 6> m_blurFbo{};
    std::array<std::array<int, 2>, 6> m_blurSizes{};
    int m_blurSrcW = 0;                                     ///< chain layout source size
    int m_blurSrcH = 0;

    // --- Stage C1: custom shader runtime --------------------------------------------------
    std::string m_warpCustomSrc;    ///< assembled GLSL fragment source ("" = MD1 path)
    std::string m_compCustomSrc;
    int m_customRev = 0;            ///< bumped on load; render thread rebuilds lazily
    int m_customBuiltRev = -1;
    std::unique_ptr<QOpenGLShaderProgram> m_warpCustomProgram;
    std::unique_ptr<QOpenGLShaderProgram> m_compCustomProgram;
    std::string m_customGlError;    ///< first GL compile/link error (panel/debug)
    std::array<unsigned int, 4> m_noiseTex{};   ///< lq, lq_lite, mq, hq (AddNoiseTex-Port)
    /// The same bytes mirrored row by row = GL orientation like buffers, blur and images:
    /// bound when the pass reads in the space of the reference (S131, decision S3 a);
    /// `m_noiseTex` (D3D row order) stays for "as before" — bit-identical up to S129.
    std::array<unsigned int, 4> m_noiseTexGl{};
    std::array<unsigned int, 2> m_noiseVolTex{};///< noisevol lq, hq (AddNoiseVol-Port, C3)
    unsigned int m_placeholderTex = 0;          ///< 1x1 grey (missing textures)
    std::array<unsigned int, 4> m_samplerObj{}; ///< wrapLin, clampLin, wrapPoint, clampPoint
    /// Start value of the engine PRNG — the cold-start reset on the
    /// buffer change "Clear" (S66) jumps back to it as well
    static constexpr unsigned int kRandSeedInit = 0x9e3779b9u;
    unsigned int m_randSeed = kRandSeedInit;    ///< rand_frame/rand_preset PRNG
    std::array<float, 4> m_hueRandStart{};      ///< fShader wash phases (m_fRandStart port)
    double m_progressOverride = -1.0;           ///< HG3: progress from the host (<0 = 60-s cycle)

    // --- Preset-Sprites (MilkDrop2077) -----------------------------------------------------
    std::vector<SpriteRuntime> m_spriteRt;
    std::map<std::string, QImage> m_spriteImages;       ///< imageName -> RGBA (colorkey applied)
    std::map<std::string, unsigned int> m_spriteTexIds; ///< Uploads (render thread)
    int m_spriteUploadRev = -1;                         ///< Upload revision (= m_customRev)
    std::unique_ptr<QOpenGLShaderProgram> m_spriteProgram;  ///< tex × color, uUseTexAlpha

    // --- Stage C2: custom textures (asset pack / next to the preset) -----------------------
    QString m_presetDir;                                    ///< Search base for textures
    std::map<std::string, std::string> m_embeddedImages;    ///< .lvfx embedding (S43)
    /**
     * @brief Random parameters of a rotation matrix (`rot_s/d/f/vf/uf` 1..4)
     *
     * Rolled once per preset (`state.cpp:RandomizePresetVars`): base angle,
     * rotation speed per axis and a shift. The four `rot_rand*`
     * are NOT here — they are re-rolled every frame.
     */
    struct RotParams
    {
        float base[3]{};   ///< Start angle x/y/z
        float speed[3]{};  ///< Angle per second x/y/z
        float xlate[3]{};  ///< Shift x/y/z
    };
    std::array<RotParams, 20> m_rotParams{};

    /// Sampler uniforms declared by the preset (including those without a file found) —
    /// only these are bound, so that the placeholder does not hit a foreign uniform
    std::set<std::string> m_customSamplerNames;
    std::map<std::string, QImage> m_customImages;           ///< sampler-Uniform-Name -> Bild
    std::map<std::string, std::array<int, 2>> m_texSizes;   ///< Base name -> (w,h)
    std::map<std::string, unsigned int> m_customTexIds;     ///< Uploads (render thread)
    int m_texUploadRev = -1;                                ///< Upload revision (= m_customRev)
    std::unique_ptr<QOpenGLVertexArrayObject> m_shapeVao;
    std::unique_ptr<QOpenGLBuffer> m_shapeVbo;
    std::unique_ptr<QOpenGLVertexArrayObject> m_meshVao;
    std::unique_ptr<QOpenGLBuffer> m_meshVbo;
    std::unique_ptr<QOpenGLVertexArrayObject> m_quadVao;
    std::unique_ptr<QOpenGLBuffer> m_quadVbo;
    std::vector<float> m_meshData;          ///< triangulated pos.xy + uv per vertex
    std::vector<double> m_vertexUv;         ///< (gx+1)*(gy+1)*2 warp UVs (math space)

    // --- Diagnostic trace (Session 41): log only state changes, no frame spam -------------
    struct TraceState
    {
        int rev = -2;                              ///< -2 = never logged yet
        bool warpSrc = false, compSrc = false;     ///< Custom GLSL present?
        bool warpProg = false, compProg = false;   ///< GL programs built?
        bool glError = false;                      ///< m_customGlError set?
        bool glResFail = false;                    ///< ensureGlResources failed
        bool operator==(const TraceState&) const = default;
    };
    TraceState m_traceState;         ///< most recently logged render state
    int m_traceWarpDrawRev = -1;     ///< Custom branch in drawWarpPass reported (per rev)
    int m_traceCompDrawRev = -1;     ///< Custom branch in compositeToScreen reported
    bool m_traceGlInfoLogged = false;

    // --- parameters ----------------------------------------------------------------------
    int m_meshX = kDefaultMeshX;
    int m_meshY = kDefaultMeshY;
    bool m_debugGrid = false;   ///< calibration grid overlay (Config panel toggle)
    bool m_debugMv = false;     ///< motion-vector overlay (analysis, S76)

    // aspect factors of the internal surface (plugin.cpp:2035)
    double m_aspectX = 1.0, m_aspectY = 1.0;
};
