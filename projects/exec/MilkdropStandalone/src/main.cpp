/**
 ****************************************************************************************
 * @file   main.cpp
 * @brief  MilkdropStandalone — isolated test program for the C1/C2 render path
 *         (Session 41): drives the REAL MilkdropVisualizer in its own
 *         GL 3.3 core window, without app infrastructure (no docking, no
 *         panel, no render thread) — with a full diagnostic trace on the console
 *         and in `<TEMP>/lumiviz_milkdrop_trace.log`
 *
 * @author Patrik Neunteufel
 * @date   July 2026 (1.1.0: August 2026 — --ab switch run with frame hashes,
 *         --blende (view fade of the core) + --audio-beat (correlated
 *         band envelopes for beat detector presets), S67;
 *         1.2.0: August 2026 — --audio-datei, real music instead of a sine, S74)
 * @version 1.2.0
 *
 * @details
 * Usage:
 *   MilkdropStandalone [presetFileOrFolder] [--auto] [--frames N]
 *                      [--out DIR] [--size WxH]
 *   MilkdropStandalone A.milk B.milk --ab [--wechsel loeschen|behalten]
 *                      [--frames M] [--ab-frames N] [--audio-neustart]
 *   MilkdropStandalone preset.milk --audio-datei X.mp3 [--audio-start SEC]
 *                      [--audio-gain F] [--audio-stumm]
 *
 * - Without an argument the c1 calibration set is searched for
 *   (`asset/calibration/milkdrop/c1`, upward from the exe path).
 * - Interactive: ←/→ change preset · R reload · S screenshot ·
 *   G calibration grid · Esc quit.
 * - `--auto`: render N frames of each preset (default 120), screenshot +
 *   pixel statistics (proves "black or not"), then quit —
 *   exit code 0 only if all presets have reached the custom branch.
 * - `--ab` (S67, preset change guard): render the first preset for --frames M
 *   frames, then switch to the LAST preset (the same visualizer instance
 *   as in the app; `--wechsel loeschen` calls requestInheritedFeedback(0) before —
 *   exactly the app's clear path) and log an FNV-1a hash + mean RGB of the
 *   readback for each of --ab-frames N frames. Only ONE preset ⇒ cold start reference
 *   (hash immediately). Deterministic: audio is driven purely by m_time,
 *   dt fixed at 1/60 — two runs with the same M are bit-identical up to the switch.
 *
 * - `--audio-datei` (S74): real music instead of the synthetic signal —
 *   sampled by frame index, so still deterministic. In interactive mode
 *   the file also plays AUDIBLY (not in the --auto/--ab run).
 *   **For showcase and visual inspection only:** MilkdropRef generates its audio
 *   itself; against real music you would compare two different inputs.
 *
 * The visualizer runs in the GUI thread here (paintGL) — the same methods
 * that the render thread calls in the app. Audio is synthetic (sine +
 * beat pulse) so that waves/loudness are alive — or comes from a file
 * (`--audio-datei`).
 ****************************************************************************************
 */

#include "visualizers/MilkdropVisualizer.hpp"
#include "visualizers/milkdrop/MilkdropTrace.hpp"

#include "AudioFileSource.hpp"
#include "RefScreen.hpp"
#include "SynthAudio.hpp"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QKeyEvent>
#include <QMediaDevices>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLWindow>
#include <QScreen>
#include <QStringList>
#include <QSurfaceFormat>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

namespace
{

/// Fixed monitor for reference runs (S81, `LUMIVIZ_REF_BILDSCHIRM`,
/// RefScreen.hpp — the same value as in MilkdropRef). Mapped to the
/// QScreen by the top left corner: with QT_ENABLE_HIGHDPI_SCALING=0 (main)
/// Qt coordinates are physical pixels, like those of Win32.
void applyRefScreen(QWindow& window)
{
#ifdef _WIN32
    lumi::tool::RefMonitor mon;
    if (!lumi::tool::findRefScreen(mon, "[Standalone]")) return;
    const QPoint corner(mon.monitor.left, mon.monitor.top);
    for (QScreen* screen : QGuiApplication::screens())
    {
        if (screen->geometry().topLeft() != corner) continue;
        window.setScreen(screen);
        // without focus (decision Patrik S129, F1 a): the run should not disturb work
        // on the other screen; the tool takes no key input.
        // Before create(): the flag belongs to the native window.
        window.setFlag(Qt::WindowDoesNotAcceptFocus);
        // create() first: only the native window knows its frame metrics —
        // otherwise the title bar sticks out 31 px beyond the monitor (S81)
        window.create();
        window.setFramePosition(screen->availableGeometry().topLeft());
        return;
    }
    std::fprintf(stderr, "[Standalone] WARNUNG: kein QScreen an (%d,%d) — Standardort\n",
                 corner.x(), corner.y());
#else
    (void)window;
#endif
}

/// Search for the c1 calibration set upward from the exe directory (repo layout)
QString locateCalibrationDir()
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 10; ++i)
    {
        const QString candidate =
            dir.absoluteFilePath(QStringLiteral("asset/calibration/milkdrop/c1"));
        if (QFileInfo::exists(candidate)) return candidate;
        if (!dir.cdUp()) break;
    }
    return {};
}

/// Pixel statistics of an RGBA readback — backs the visual finding with numbers
struct FrameStats
{
    double meanR = 0.0, meanG = 0.0, meanB = 0.0;
    double minLuma = 1.0, maxLuma = 0.0;
    QString describe() const
    {
        return QStringLiteral("mean RGB=(%1, %2, %3), Luma min=%4 max=%5")
            .arg(meanR, 0, 'f', 3)
            .arg(meanG, 0, 'f', 3)
            .arg(meanB, 0, 'f', 3)
            .arg(minLuma, 0, 'f', 3)
            .arg(maxLuma, 0, 'f', 3);
    }
};

FrameStats computeStats(const std::vector<unsigned char>& rgba, int w, int h)
{
    FrameStats st;
    if (w <= 0 || h <= 0) return st;
    double sumR = 0.0, sumG = 0.0, sumB = 0.0;
    const std::size_t pixels = static_cast<std::size_t>(w) * h;
    for (std::size_t p = 0; p < pixels; ++p)
    {
        const double r = rgba[p * 4 + 0] / 255.0;
        const double g = rgba[p * 4 + 1] / 255.0;
        const double b = rgba[p * 4 + 2] / 255.0;
        sumR += r;
        sumG += g;
        sumB += b;
        const double luma = 0.2126 * r + 0.7152 * g + 0.0722 * b;
        st.minLuma = std::min(st.minLuma, luma);
        st.maxLuma = std::max(st.maxLuma, luma);
    }
    st.meanR = sumR / pixels;
    st.meanG = sumG / pixels;
    st.meanB = sumB / pixels;
    return st;
}

class StandaloneWindow : public QOpenGLWindow
{
public:
    StandaloneWindow(QStringList presets, bool autoMode, int autoFrames, QString shotDir,
                     bool silence, bool dumpShaders)
        : m_presets(std::move(presets))
        , m_auto(autoMode)
        , m_autoFrames(autoFrames)
        , m_shotDir(std::move(shotDir))
        , m_silence(silence)
        , m_dumpShaders(dumpShaders)
    {
        setTitle(QStringLiteral("LumiViz MilkdropStandalone"));
    }

    /// Upper limit of frames/s (S81, --fps-grenze); 0 = vsync only
    void setFpsLimit(int fps) { m_fpsLimit = std::max(0, fps); }

    /// Enable the A/B switch run (S67) — details in the file header
    void configureAbRun(bool clearBuffers, int abFrames, bool audioRestart)
    {
        m_ab = true;
        m_abClearBuffers = clearBuffers;
        m_abFrames = abFrames;
        m_abAudioRestart = audioRestart;
    }

    /// Enable the view fade of the core (S67, reproduce app behaviour)
    void setFade(bool an) { m_fade = an; }

    /// Correlated audio envelopes (S67, diagnosis of beat detector presets)
    void setAudioBeat(bool an) { m_audioBeat = an; }
    /// Beat rate in Hz (2.0 = 120 BPM). Values <= 0 are clamped to 2.0.
    void setBeatHz(double hz) { m_beatHz = hz > 0.0 ? hz : 2.0; }
    /// Moving spectral balance + harmonics in the wave.
    void setTimbre(bool an) { m_timbre = an; }

    /// Real music instead of the synthetic signal (S74). The pointer belongs
    /// to the caller and must outlive the window. NOT for
    /// reference comparisons — MilkdropRef generates its audio itself.
    void setAudioSource(const lumi::tool::AudioFileSource* source)
    {
        m_audioSource = source;
    }
    /// Also play the file audibly (only useful interactively)
    void setAudioAudible(bool an) { m_audioAudible = an; }

    /// Pattern of the synthetic signal (S74): klassisch = sine + beat pulse as
    /// before, musik = envelopes derived from a recording. Both are
    /// deterministic and can be generated identically by MilkdropRef.
    void setPattern(lumi::synth::Pattern m) { m_pattern = m; }

    /// Exit code of the --auto run: 0 only if all presets render custom
    [[nodiscard]] bool allCustom() const { return m_allCustom; }

protected:
    void initializeGL() override
    {
        std::printf("[Standalone] GL initialisiert: %s | %s\n",
                    reinterpret_cast<const char*>(
                        context()->functions()->glGetString(GL_VERSION)),
                    reinterpret_cast<const char*>(
                        context()->functions()->glGetString(GL_RENDERER)));
        m_viz = std::make_unique<MilkdropVisualizer>();
        m_viz->initialize();
        m_viz->setViewFade(m_fade);
        m_viz->resize(size());
        startSoundOutput();
        loadPreset(0);
    }

    void resizeGL(int w, int h) override
    {
        if (m_viz != nullptr) m_viz->resize(QSize(w, h));
    }

    void paintGL() override
    {
        if (m_viz == nullptr) return;
        m_frameTimer.start();
        feedAudio();
        m_viz->render(1.0f / 60.0f);
        ++m_frameInPreset;
        ++m_audioFrame;
        m_time += 1.0 / 60.0;

        if (m_ab)
        {
            stepAbRun();
        }
        else if (m_auto && m_frameInPreset >= m_autoFrames)
        {
            finishAutoPreset();
        }
        if (m_closing) return;
        // Endless loop, vsync-paced — so up to 240 frames/s on a 240 Hz
        // screen. --fps-grenze (S81) slows measurement runs down to what is needed: the
        // image depends only on the frame number (dt fixed at 1/60), not on the clock —
        // the limit saves load without changing the measurement.
        if (m_fpsLimit > 0)
        {
            const qint64 rest = 1000 / m_fpsLimit - m_frameTimer.elapsed();
            QTimer::singleShot(static_cast<int>(std::max<qint64>(0, rest)), this, [this] {
                if (!m_closing) update();
            });
        }
        else
        {
            update();
        }
    }

    bool event(QEvent* ev) override
    {
        // GL cleanup WHILE the platform window is still alive — afterwards there
        // is no context left that can be made current, and the GL wrapper dtors
        // of the visualizer would have nothing to act on (access violation)
        if (ev->type() == QEvent::Close)
        {
            // Silence the audio output BEFORE the GL teardown (lifecycle contract:
            // stop the suppliers first, then tear down the consumers)
            finishSoundOutput();
        }
        if (ev->type() == QEvent::Close && m_viz != nullptr)
        {
            makeCurrent();
            m_viz->cleanup();
            m_viz.reset();
            doneCurrent();
        }
        return QOpenGLWindow::event(ev);
    }

    void keyPressEvent(QKeyEvent* event) override
    {
        switch (event->key())
        {
        case Qt::Key_Escape: close(); break;
        case Qt::Key_Right: loadPreset(m_index + 1); break;
        case Qt::Key_Left: loadPreset(m_index - 1); break;
        case Qt::Key_R: loadPreset(m_index); break;
        case Qt::Key_S: m_shotRequested = true; update(); break;
        case Qt::Key_G:
            m_grid = !m_grid;
            if (m_viz != nullptr)
            {
                m_viz->setParam("render.debugGrid", lumi::modules::ParamValue{m_grid});
            }
            break;
        default: QOpenGLWindow::keyPressEvent(event); break;
        }
    }

    void paintOverGL() override
    {
        // Screenshot AFTER the frame (paintGL is done, default FBO filled)
        if (m_shotRequested)
        {
            m_shotRequested = false;
            saveShot(QStringLiteral("manuell"));
        }
    }

private:
    void loadPreset(int index)
    {
        if (m_presets.isEmpty() || m_viz == nullptr) return;
        m_index = ((index % m_presets.size()) + m_presets.size()) % m_presets.size();
        const QString& path = m_presets[m_index];
        std::printf("\n[Standalone] === Preset %d/%d: %s ===\n", m_index + 1,
                    static_cast<int>(m_presets.size()),
                    qPrintable(QFileInfo(path).fileName()));

        QStringList report;
        const bool ok = m_viz->loadMilkFile(path, &report);
        for (const QString& line : report)
        {
            std::printf("[Import] %s\n", qPrintable(line));
        }
        if (!ok) std::printf("[Standalone] LADEN FEHLGESCHLAGEN\n");
        std::printf("[Standalone] warpCustomSrc=%zu Zeichen, compCustomSrc=%zu Zeichen\n",
                    m_viz->warpCustomSource().size(), m_viz->compCustomSource().size());
        if (m_dumpShaders) dumpShaderSources(path);
        setTitle(QStringLiteral("MilkdropStandalone — %1")
                     .arg(QFileInfo(path).completeBaseName()));
        m_frameInPreset = 0;
        update();
    }

    /// Put the translated GLSL sources next to the screenshots (calibration diagnosis)
    void dumpShaderSources(const QString& presetPath)
    {
        QDir().mkpath(m_shotDir);
        const QString base = m_shotDir + QStringLiteral("/") +
                             QFileInfo(presetPath).completeBaseName();
        const auto write = [](const QString& file, const std::string& src) {
            if (src.empty()) return;
            QFile f(file);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
                f.write(src.data(), static_cast<qint64>(src.size()));
        };
        write(base + QStringLiteral("_warp.glsl"), m_viz->warpCustomSource());
        write(base + QStringLiteral("_comp.glsl"), m_viz->compCustomSource());
        std::printf("[Standalone] Shader-Dump: %s_{warp,comp}.glsl\n", qPrintable(base));
    }

    /// Start the audio output of the audio file (only if explicitly requested
    /// and an output device fits). If that fails, the run continues silently
    /// — the image does not depend on the audio output.
    void startSoundOutput()
    {
        if (!m_audioAudible || m_audioSource == nullptr || !m_audioSource->ready()) return;
        QAudioFormat fmt;
        fmt.setSampleRate(lumi::tool::AudioFileSource::kSampleRate);
        fmt.setChannelCount(lumi::tool::AudioFileSource::kChannels);
        fmt.setSampleFormat(QAudioFormat::Float);
        const QAudioDevice device = QMediaDevices::defaultAudioOutput();
        if (device.isNull() || !device.isFormatSupported(fmt))
        {
            std::printf("[Audio] kein passendes Ausgabegeraet — Lauf bleibt stumm\n");
            std::fflush(stdout);
            return;
        }
        m_provider = std::make_unique<lumi::tool::PcmProvider>(*m_audioSource);
        m_provider->open(QIODevice::ReadOnly);
        m_sink = std::make_unique<QAudioSink>(device, fmt);
        m_sink->start(m_provider.get());
        // Flush: the interactive run often ends by being aborted, and then
        // the line would stay in the buffer — yet it is exactly the one you want to see
        std::printf("[Audio] Klangausgabe laeuft (%s)\n", qPrintable(device.description()));
        std::fflush(stdout);
    }

    void finishSoundOutput()
    {
        if (m_sink != nullptr) m_sink->stop();
        m_sink.reset();
        if (m_provider != nullptr) m_provider->close();
        m_provider.reset();
    }

    /// Audio switch: real file if one is loaded — otherwise the
    /// synthetic signal. `--silence` overrides both (starvation test).
    void feedAudio()
    {
        if (m_audioSource != nullptr && m_audioSource->ready() && !m_silence)
        {
            static std::vector<float> wave(
                lumi::tool::AudioFileSource::kWaveFrames * 2);
            static std::vector<float> spec(lumi::tool::AudioFileSource::kBins * 2);
            m_audioSource->fillFrame(m_audioFrame, wave.data(), spec.data());
            m_viz->updateAudioStereo(spec.data(), lumi::tool::AudioFileSource::kBins,
                                     wave.data(),
                                     lumi::tool::AudioFileSource::kWaveFrames, 2);
            return;
        }
        feedSyntheticAudio();
    }

    /// Synthetic signal from the SHARED generator (S74). Until then the formula
    /// existed four times in the tree — here, in AvsStandalone and in both
    /// reference tools, each time as a copy. Now everyone includes the same
    /// `SynthAudio.hpp`; drifting apart is ruled out by construction.
    /// The defaults yield the old signal bit for bit — --klangfarbe,
    /// --audio-beat and --beat-hz have moved along unchanged, too.
    void feedSyntheticAudio()
    {
        lumi::synth::Options opt;
        opt.pattern = m_pattern;
        // MilkDrop flavour: bass/mids/highs get their OWN envelopes.
        // A common factor made them identical after the loudness normalization,
        // and presets that divide by band differences ran into
        // 0/0 NaN (S64).
        opt.flavor = lumi::synth::Flavor::Milkdrop;
        opt.beatHz = m_beatHz;
        opt.timbre = m_timbre;
        opt.audioBeat = m_audioBeat;
        opt.silence = m_silence;
        static lumi::synth::Frame sound;
        lumi::synth::create(m_audioFrame, opt, sound);
        m_viz->updateAudioStereo(sound.spec, lumi::synth::kBins, sound.wave,
                                 lumi::synth::kWaveFrames, 2);
    }

    FrameStats saveShot(const QString& tag)
    {
        const int w = std::max(1, width());
        const int h = std::max(1, height());
        std::vector<unsigned char> rgba(static_cast<std::size_t>(w) * h * 4);
        QOpenGLFunctions* f = context()->functions();
        f->glBindFramebuffer(GL_FRAMEBUFFER, context()->defaultFramebufferObject());
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

        const FrameStats stats = computeStats(rgba, w, h);
        QImage img(rgba.data(), w, h, w * 4, QImage::Format_RGBA8888);
        const QString base = m_presets.isEmpty()
                                 ? QStringLiteral("frame")
                                 : QFileInfo(m_presets[m_index]).completeBaseName();
        QDir().mkpath(m_shotDir);
        const QString file = QStringLiteral("%1/%2_%3.png").arg(m_shotDir, base, tag);
        // glReadPixels returns row 0 = bottom → mirror for the PNG view
        img.mirrored().save(file);
        std::printf("[Standalone] Screenshot: %s — %s\n", qPrintable(file),
                    qPrintable(stats.describe()));
        return stats;
    }

    /// A/B guard (S67): phase 0 = pre-roll preset, phase 1 = target preset with
    /// a hash per frame. With only ONE preset, phase 1 starts immediately (cold start
    /// reference in the same measurement format).
    void stepAbRun()
    {
        if (m_abPhase == 0)
        {
            if (m_presets.size() < 2)
            {
                m_abPhase = 1;  // Cold start run: measure immediately (this frame counts)
            }
            else if (m_frameInPreset >= m_autoFrames)
            {
                std::printf("[AB] Wechsel nach %d Frames: '%s' -> '%s' (Modus %s%s)\n",
                            m_frameInPreset,
                            qPrintable(QFileInfo(m_presets[m_index]).completeBaseName()),
                            qPrintable(QFileInfo(m_presets.last()).completeBaseName()),
                            m_abClearBuffers ? "Loeschen" : "Behalten",
                            m_abAudioRestart ? ", Audio-Uhr neu" : "");
                // App order (runMilkdropNode): first requestInheritedFeedback
                // (with keep=0 also resets the rand_preset seed), THEN
                // applyPresetState via loadMilkFile; the buffer wipe follows in
                // the next render() — exactly the app's clear path
                if (m_abClearBuffers) m_viz->requestInheritedFeedback(0.0);
                if (m_abAudioRestart)
                {
                    m_time = 0.0;
                    m_audioFrame = 0;  // applies to both sources (S74)
                }
                m_abPhase = 1;
                loadPreset(static_cast<int>(m_presets.size()) - 1);
                return;  // Frame 1 of the target preset is hashed by the next paintGL
            }
            else
            {
                return;
            }
        }

        FrameStats stats;
        const quint64 hash = frameHash(&stats);
        std::printf("[AB] f%04d hash=%016llx rgb=(%.4f, %.4f, %.4f)\n", m_frameInPreset,
                    static_cast<unsigned long long>(hash), stats.meanR, stats.meanG,
                    stats.meanB);
        // Image checkpoints for the visual comparison old/new
        if (m_frameInPreset == 1 || m_frameInPreset == 30 || m_frameInPreset == 120 ||
            m_frameInPreset == m_abFrames)
        {
            saveShot(QStringLiteral("ab_f%1").arg(m_frameInPreset, 4, 10, QLatin1Char('0')));
        }
        if (m_frameInPreset >= m_abFrames)
        {
            std::printf("[AB] fertig (%d Mess-Frames).\n", m_abFrames);
            std::fflush(stdout);
            m_closing = true;
            QTimer::singleShot(0, this, &QWindow::close);
        }
    }

    /// FNV-1a-64 over the complete RGBA readback of the current frame
    quint64 frameHash(FrameStats* statsOut)
    {
        const int w = std::max(1, width());
        const int h = std::max(1, height());
        std::vector<unsigned char> rgba(static_cast<std::size_t>(w) * h * 4);
        QOpenGLFunctions* f = context()->functions();
        f->glBindFramebuffer(GL_FRAMEBUFFER, context()->defaultFramebufferObject());
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
        if (statsOut != nullptr) *statsOut = computeStats(rgba, w, h);
        quint64 hv = 14695981039346656037ULL;
        for (const unsigned char b : rgba)
        {
            hv ^= b;
            hv *= 1099511628211ULL;
        }
        return hv;
    }

    void finishAutoPreset()
    {
        const FrameStats stats = saveShot(QStringLiteral("auto"));
        // Expect the custom path only if the preset actually HAS custom shaders
        // (MD1/sprite presets rightly run without — not a gate error)
        const auto& ps = m_viz->presetState();
        const bool expectCustom =
            ps.warpInfo.shaderClass == lumi::milk::ShaderClass::Custom ||
            ps.compInfo.shaderClass == lumi::milk::ShaderClass::Custom;
        const bool customActive =
            !m_viz->warpCustomSource().empty() || !m_viz->compCustomSource().empty();
        const bool looksBlack = stats.maxLuma < 0.02;
        std::printf("[Standalone] Ergebnis %s: custom=%s%s, GL-Fehler=%s, schwarz=%s\n",
                    qPrintable(QFileInfo(m_presets[m_index]).fileName()),
                    customActive ? "ja" : (expectCustom ? "NEIN(!)" : "nein"),
                    expectCustom ? "" : " (nicht erwartet)",
                    m_viz->customGlError().empty() ? "keiner"
                                                   : qPrintable(QString::fromStdString(
                                                         m_viz->customGlError()).left(120)),
                    looksBlack ? "JA(!)" : "nein");
        if ((expectCustom && !customActive) || !m_viz->customGlError().empty())
        {
            m_allCustom = false;
        }

        if (m_index + 1 < m_presets.size())
        {
            loadPreset(m_index + 1);
        }
        else
        {
            std::printf("\n[Standalone] --auto abgeschlossen (%d Presets), Ende.\n",
                        static_cast<int>(m_presets.size()));
            std::fflush(stdout);
            // Do NOT close directly from paintGL — window teardown in the middle of the
            // paint event crashes in Qt6Gui; let the event run its course first
            m_closing = true;
            QTimer::singleShot(0, this, &QWindow::close);
        }
    }

    std::unique_ptr<MilkdropVisualizer> m_viz;
    QStringList m_presets;
    int m_index = 0;
    bool m_auto = false;
    int m_autoFrames = 120;
    int m_fpsLimit = 0;           ///< S81: upper limit of frames/s, 0 = vsync only
    QElapsedTimer m_frameTimer;     ///< Duration of the current frame (for the limit)
    QString m_shotDir;
    int m_frameInPreset = 0;
    double m_time = 0.0;
    bool m_grid = false;
    bool m_shotRequested = false;
    bool m_allCustom = true;
    bool m_closing = false;
    bool m_silence = false;
    bool m_dumpShaders = false;
    bool m_fade = false;          ///< View fade (S67, app behaviour)
    bool m_audioBeat = false;       ///< correlated envelopes (S67, diagnosis)
    double m_beatHz = 2.0;          ///< Beat rate (S73), 2.0 = 120 BPM
    bool m_timbre = false;      ///< moving spectral balance (S73)
    bool m_ab = false;              ///< A/B switch run (S67)
    bool m_abClearBuffers = true;       ///< Switch mode: clear (otherwise keep)
    bool m_abAudioRestart = false; ///< Audio clock to 0 at the switch
    int m_abFrames = 300;           ///< Measurement frames after the switch
    int m_abPhase = 0;              ///< 0 = pre-roll, 1 = measurement phase
    /// Real music as audio source (S74) — owned by the caller
    const lumi::tool::AudioFileSource* m_audioSource = nullptr;
    /// Frame counter of the audio feed; continues across preset changes
    /// (m_frameInPreset restarts for each preset and is no use for this)
    std::int64_t m_audioFrame = 0;
    bool m_audioAudible = false;
    std::unique_ptr<lumi::tool::PcmProvider> m_provider;
    std::unique_ptr<QAudioSink> m_sink;
    /// Pattern of the synthetic signal (S74); default = the old behaviour
    lumi::synth::Pattern m_pattern = lumi::synth::Pattern::Classic;
};

} // namespace

int main(int argc, char* argv[])
{
    // Measuring tool: 1 logical pixel = 1 framebuffer pixel — otherwise, under
    // Windows scaling (e.g. 150 %), the visualizer renders only into the bottom left
    // part of the larger window and --size would depend on the display
    qputenv("QT_ENABLE_HIGHDPI_SCALING", "0");
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("MilkdropStandalone"));
    lumi::milkdrop::trace::setEcho(true);  // Trace to the console as well

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Isolierter C1/C2-Renderpfad-Test (Session 41)"));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("preset"),
                                 QStringLiteral(".milk-Datei oder Preset-Ordner "
                                                "(Default: c1-Kalibrier-Satz)"));
    const QCommandLineOption optAuto(QStringLiteral("auto"),
                                     QStringLiteral("Batch: alle Presets rendern, "
                                                    "Screenshots + Statistik, beenden"));
    const QCommandLineOption optFrames(QStringLiteral("frames"),
                                       QStringLiteral("Frames je Preset im --auto-Modus"),
                                       QStringLiteral("N"), QStringLiteral("120"));
    const QCommandLineOption optOut(QStringLiteral("out"),
                                    QStringLiteral("Screenshot-Verzeichnis"),
                                    QStringLiteral("DIR"),
                                    QDir::tempPath() + QStringLiteral("/lumiviz_standalone"));
    const QCommandLineOption optSize(QStringLiteral("size"),
                                     QStringLiteral("Fenstergroesse WxH"),
                                     QStringLiteral("WxH"), QStringLiteral("800x600"));
    const QCommandLineOption optSilence(
        QStringLiteral("silence"),
        QStringLiteral("Stille statt synthetischem Audio (Hunger-Test)"));
    const QCommandLineOption optDumpShaders(
        QStringLiteral("dump-shaders"),
        QStringLiteral("uebersetzte GLSL-Quellen nach --out schreiben"));
    const QCommandLineOption optSeed(
        QStringLiteral("seed"),
        QStringLiteral("Kaltstart-Saat aktivieren (App-Verhalten). Default ist "
                       "SAATLOS wie MilkdropRef mit genulltem WDDM-VRAM "
                       "(Entscheid Patrik S64)"));
    const QCommandLineOption optAb(
        QStringLiteral("ab"),
        QStringLiteral("A/B-Wechsellauf (S67): erstes Preset --frames Frames, dann "
                       "Wechsel aufs letzte Preset, --ab-frames Frames hashen"));
    const QCommandLineOption optAbFrames(QStringLiteral("ab-frames"),
                                         QStringLiteral("Mess-Frames nach dem Wechsel"),
                                         QStringLiteral("N"), QStringLiteral("300"));
    const QCommandLineOption optChange(
        QStringLiteral("wechsel"),
        QStringLiteral("Wechselmodus im --ab-Lauf: loeschen|behalten"),
        QStringLiteral("MODUS"), QStringLiteral("loeschen"));
    const QCommandLineOption optAudioRestart(
        QStringLiteral("audio-neustart"),
        QStringLiteral("Audio-Uhr beim --ab-Wechsel auf 0 setzen (Kaltstart-Vergleich)"));
    const QCommandLineOption optFade(
        QStringLiteral("blende"),
        QStringLiteral("Sicht-Blende aktivieren (~0,5 s Schwarz-Einblendung "
                       "nach frischer Saat — App-Verhalten)"));
    const QCommandLineOption optAudioBeat(
        QStringLiteral("audio-beat"),
        QStringLiteral("korrelierte Band-Huellkurven mit Jitter (Diagnose: "
                       "Beat-Detektor-Presets wie pixies feuern nur, wenn "
                       "alle Baender gemeinsam pulsieren)"));
    parser.addOption(optAuto);
    parser.addOption(optFrames);
    parser.addOption(optOut);
    parser.addOption(optSize);
    parser.addOption(optSilence);
    parser.addOption(optDumpShaders);
    parser.addOption(optSeed);
    parser.addOption(optAb);
    parser.addOption(optAbFrames);
    parser.addOption(optChange);
    parser.addOption(optAudioRestart);
    parser.addOption(optFade);
    const QCommandLineOption optBeatHz(
        QStringLiteral("beat-hz"),
        QStringLiteral("Schlagfolge des synthetischen Audios in Hz "
                       "(Vorgabe 2 = 120 BPM; 4 oder 6 fuer dichte Beats)"),
        QStringLiteral("HZ"), QStringLiteral("2"));
    const QCommandLineOption optTimbre(
        QStringLiteral("klangfarbe"),
        QStringLiteral("wandernde Spektralbalance (Bass<->Hoehen) und "
                       "Oberwellen in der Wave — sonst klingt jeder Frame "
                       "gleich gefaerbt und das Bild bleibt eintoenig"));
    // --- Real music as audio source (S74, task 6) ---------------------------------------
    const QCommandLineOption optAudioFile(
        QStringLiteral("audio-datei"),
        QStringLiteral("Audiodatei (MP3/WAV/FLAC/...) statt des synthetischen "
                       "Signals. NUR fuer Schaufenster und Augenschein — "
                       "MilkdropRef erzeugt sein Audio selbst, jeder "
                       "Referenzvergleich mit echter Musik ist wertlos"),
        QStringLiteral("PFAD"));
    const QCommandLineOption optAudioStart(
        QStringLiteral("audio-start"),
        QStringLiteral("Startversatz in der Audiodatei in Sekunden"),
        QStringLiteral("SEK"), QStringLiteral("0"));
    const QCommandLineOption optAudioGain(
        QStringLiteral("audio-gain"),
        QStringLiteral("Faktor auf Wellenform und Spektrum der Audiodatei "
                       "(Vorgabe 1). Echte Musik ist deutlich leiser als das "
                       "synthetische Signal"),
        QStringLiteral("F"), QStringLiteral("1"));
    const QCommandLineOption optAudioMuted(
        QStringLiteral("audio-stumm"),
        QStringLiteral("die Audiodatei NICHT hoerbar ausgeben (im --auto- und "
                       "--ab-Lauf ohnehin die Vorgabe)"));
    parser.addOption(optAudioBeat);
    parser.addOption(optBeatHz);
    parser.addOption(optTimbre);
    const QCommandLineOption optPattern(
        QStringLiteral("audio-muster"),
        QStringLiteral("Muster des SYNTHETISCHEN Signals: klassisch|musik. "
                       "klassisch = 220-Hz-Sinus + Beat-Puls (Vorgabe, "
                       "bit-identisch seit S41) · musik = aus einer Aufnahme "
                       "abgeleitete Bandhuellkurven, neu synthetisiert. BEIDE "
                       "sind deterministisch und von MilkdropRef identisch "
                       "erzeugbar — anders als --audio-datei"),
        QStringLiteral("NAME"), QStringLiteral("klassisch"));
    parser.addOption(optAudioFile);
    parser.addOption(optAudioStart);
    parser.addOption(optAudioGain);
    parser.addOption(optAudioMuted);
    parser.addOption(optPattern);
    const QCommandLineOption optFpsLimit(
        QStringLiteral("fps-grenze"),
        QStringLiteral("Bilder/s-Obergrenze (S81), 0 = nur vsync. Messlaeufe: 60 — "
                       "auf einem 240-Hz-Schirm sonst 4x mehr Last; das Bild "
                       "aendert sich nicht (dt fix 1/60)"),
        QStringLiteral("N"), QStringLiteral("0"));
    parser.addOption(optFpsLimit);
    parser.process(app);

    lumi::synth::Pattern pattern = lumi::synth::Pattern::Classic;
    if (!lumi::synth::patternFromText(qPrintable(parser.value(optPattern)), pattern))
    {
        std::fprintf(stderr, "FEHLER: --audio-muster erwartet klassisch|musik\n");
        return 2;
    }
    if (pattern == lumi::synth::Pattern::Music &&
        lumi::synth::builtInProfile().frames <= 0)
    {
        std::fprintf(stderr, "FEHLER: kein Musik-Profil eingebaut — erst mit "
                             "AvsStandalone --audio-profil-schreiben erzeugen\n");
        return 2;
    }
    // No seed = test bench contract: the same cold start as the reference renderer.
    // The app keeps its seed (amplifier presets as the FIRST preset of the
    // session); here comparability is what counts.
    if (!parser.isSet(optSeed)) qputenv("LUMIVIZ_MILKDROP_NOSEED", "1");

    // --- Build preset list (several paths allowed — the --ab run needs A and B)
    QStringList targets = parser.positionalArguments();
    if (targets.isEmpty()) targets << locateCalibrationDir();
    if (targets.first().isEmpty())
    {
        std::fprintf(stderr,
                     "FEHLER: kein Preset angegeben und c1-Kalibrier-Satz nicht gefunden\n");
        return 2;
    }
    QStringList presets;
    for (const QString& target : targets)
    {
        const QFileInfo info(target);
        if (info.isDir())
        {
            const QDir dir(target);
            for (const QString& f :
                 dir.entryList({QStringLiteral("*.milk")}, QDir::Files, QDir::Name))
            {
                presets << dir.absoluteFilePath(f);
            }
        }
        else if (info.isFile())
        {
            presets << info.absoluteFilePath();
        }
    }
    if (presets.isEmpty())
    {
        std::fprintf(stderr, "FEHLER: keine .milk-Presets unter '%s'\n",
                     qPrintable(targets.join(QStringLiteral("' '"))));
        return 2;
    }
    std::printf("[Standalone] %d Preset(s) | Trace: %s\n",
                static_cast<int>(presets.size()),
                qPrintable(lumi::milkdrop::trace::filePath()));

    // --- Window: GL 3.3 Core like the app -------------------------------------------------
    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
    fmt.setSwapInterval(1);
    QSurfaceFormat::setDefaultFormat(fmt);

    const QStringList wh = parser.value(optSize).split(QLatin1Char('x'));
    const int w = (wh.size() == 2) ? std::max(64, wh[0].toInt()) : 800;
    const int h = (wh.size() == 2) ? std::max(64, wh[1].toInt()) : 600;

    StandaloneWindow window(presets, parser.isSet(optAuto), parser.value(optFrames).toInt(),
                            parser.value(optOut), parser.isSet(optSilence),
                            parser.isSet(optDumpShaders));
    if (parser.isSet(optAb))
    {
        const QString mode = parser.value(optChange).toLower();
        if (mode != QStringLiteral("loeschen") && mode != QStringLiteral("behalten"))
        {
            std::fprintf(stderr, "FEHLER: --wechsel erwartet loeschen|behalten\n");
            return 2;
        }
        window.configureAbRun(mode == QStringLiteral("loeschen"),
                              std::max(1, parser.value(optAbFrames).toInt()),
                              parser.isSet(optAudioRestart));
    }
    window.setFade(parser.isSet(optFade));
    window.setFpsLimit(parser.value(optFpsLimit).toInt());
    window.setAudioBeat(parser.isSet(optAudioBeat));
    window.setBeatHz(parser.value(optBeatHz).toDouble());
    window.setTimbre(parser.isSet(optTimbre));
    window.setPattern(pattern);
    if (pattern == lumi::synth::Pattern::Music)
    {
        const lumi::synth::MusicProfile& p = lumi::synth::builtInProfile();
        std::printf("[Audio] Muster musik: %s, %d Bilder Schleife (%.2f s)\n", p.origin,
                    p.frames, p.frames / lumi::synth::kFrameRate);
    }

    // --- Load audio file BEFORE the GL window exists (decoding takes time) --------------
    lumi::tool::AudioFileSource audioSource;
    if (parser.isSet(optAudioFile))
    {
        QString errorText;
        audioSource.setGain(parser.value(optAudioGain).toDouble());
        if (!audioSource.load(parser.value(optAudioFile), &errorText))
        {
            std::fprintf(stderr, "FEHLER: Audiodatei nicht nutzbar — %s\n",
                         qPrintable(errorText));
            return 2;
        }
        audioSource.setStartSeconds(parser.value(optAudioStart).toDouble());
        std::printf("[Audio] '%s' geladen: %.1f s, Start bei %.1f s, Gain %.2f\n",
                    qPrintable(audioSource.source()), audioSource.durationSeconds(),
                    parser.value(optAudioStart).toDouble(),
                    parser.value(optAudioGain).toDouble());
        // Impossible to miss: with real music EVERY reference comparison is void
        std::printf("[Audio] ACHTUNG: echte Musik — NICHT fuer Referenzvergleiche "
                    "gegen MilkdropRef (dessen Audio ist synthetisch)\n");
        window.setAudioSource(&audioSource);
        // Audible only in the interactive run: batch and A/B runs should
        // be deterministic and run silently
        const bool batch = parser.isSet(optAuto) || parser.isSet(optAb);
        const bool audible = !batch && !parser.isSet(optAudioMuted);
        window.setAudioAudible(audible);
        std::printf("[Audio] hoerbare Ausgabe: %s\n",
                    audible ? "ja" : (batch ? "nein (Stapellauf)" : "nein (--audio-stumm)"));
        // Flush: the interactive run usually ends by being aborted, and then
        // the whole audio block would stay in the buffer
        std::fflush(stdout);
    }
    applyRefScreen(window);  // before resize: setScreen may touch the size
    window.resize(w, h);
    window.show();

    const int rc = app.exec();
    if (parser.isSet(optAuto) && !window.allCustom())
    {
        std::fprintf(stderr, "[Standalone] MINDESTENS EIN PRESET OHNE CUSTOM-PFAD\n");
        return 1;
    }
    return rc;
}
