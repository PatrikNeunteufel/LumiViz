/**
 ****************************************************************************************
 * @file   main.cpp
 * @brief  AvsStandalone — isolated test program for the AVS render path
 *         (Session 43, modelled on MilkdropStandalone): drives the REAL
 *         MultiEffectVisualizer (loadAvsFile → translated chain) in its
 *         own GL 3.3 core window, without app infrastructure (no docking,
 *         no panel, no render thread)
 *
 * @author Patrik Neunteufel
 * @date   July 2026 (1.1.0: August 2026 — --audio-datei, real music instead of
 *         a sine, S74)
 * @version 1.1.0
 *
 * @details
 * Usage:
 *   AvsStandalone [presetFileOrFolder] [--auto] [--frames N]
 *                 [--out DIR] [--size WxH] [--render-scale N]
 *   AvsStandalone preset.avs --audio-datei X.mp3 [--audio-start SEC]
 *                 [--audio-gain F] [--audio-stumm]
 *
 * - `--render-scale N` (S73): divisor of the import render scale node, the
 *   counterpart of the app setting `import/avsRenderScaleDivisor`. **Until S73
 *   it was missing here altogether** — the standalone then renders unscaled, and
 *   classic AVS presets (fixed pixel sizes) fall apart into stripes in large
 *   windows. With the usual small windows this does not show, which is why the
 *   gap went unnoticed for so long. To reproduce the app's image you MUST set
 *   the same divisor as there.
 *
 * - Without an argument the reference corpus is searched for
 *   (`../ref/vis_avs/avs/vis_avs/presets`, upward from the exe path).
 * - Interactive: ←/→ change preset · R reload · S screenshot · Esc quit.
 * - `--auto`: render N frames of each preset (default 120), screenshot +
 *   pixel statistics, import report on the console (lines WITHOUT the ℹ prefix are
 *   warnings) — exit code 0 only if all presets have loaded.
 *
 * - `--audio-datei` (S74): real music instead of the synthetic signal —
 *   sampled by frame index, so still deterministic. In interactive mode
 *   the file also plays AUDIBLY (not in the --auto run).
 *   **For showcase and visual inspection only:** AvsRef generates its audio
 *   itself; against real music you would compare two different inputs.
 *
 * - Window: `LUMIVIZ_REF_BILDSCHIRM=DISPLAYn` puts it on a fixed
 *   monitor (S81, RefScreen.hpp); arguments and variables: README.md.
 *
 * The host runs in the GUI thread here (paintGL) — the same methods that the
 * render thread calls in the app. Audio is synthetic (sine +
 * beat pulse) so that scopes/beat effects are alive — or comes from a file
 * (`--audio-datei`).
 ****************************************************************************************
 */

#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "services/LiveVideoFeed.hpp"  // Camera permission + teardown measurement (S71)

#include "AudioFileSource.hpp"
#include "RefScreen.hpp"
#include "SynthAudio.hpp"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QCommandLineParser>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QDir>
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
#include <cstdlib>
#include <memory>
#include <vector>

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// Disables all nodes translated from APEs; returns their count.
int disableApeNodes(lumi::multieffect::ChainNode& node)
{
    int count = 0;
    if (node.fromApe && node.enabled)
    {
        node.enabled = false;
        ++count;
    }
    for (lumi::multieffect::ChainNode& child : node.children)
        count += disableApeNodes(child);
    return count;
}

/// Fixed monitor for reference runs (S81, `LUMIVIZ_REF_BILDSCHIRM`,
/// RefScreen.hpp — the same value as in MilkdropRef/MilkdropStandalone).
/// Mapped to the QScreen by the top left corner. Unlike MilkdropStandalone,
/// this tool does NOT switch off high-DPI scaling itself
/// (compare_avsref.py does that via QT_ENABLE_HIGHDPI_SCALING=0) —
/// the mapping still holds: Qt scales only the SIZE of a screen when
/// mapping, its origin stays in physical pixels.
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

/// Search for the reference corpus upward from the exe directory (../ref next to the repo)
QString locateCorpusDir()
{
    QDir dir(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 10; ++i)
    {
        const QString candidate = dir.absoluteFilePath(
            QStringLiteral("../ref/vis_avs/avs/vis_avs/presets"));
        if (QFileInfo::exists(candidate)) return QDir(candidate).absolutePath();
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
    StandaloneWindow(QStringList presets, bool autoMode, int autoFrames, QString shotDir)
        : m_presets(std::move(presets))
        , m_auto(autoMode)
        , m_autoFrames(autoFrames)
        , m_shotDir(std::move(shotDir))
    {
        setTitle(QStringLiteral("LumiViz AvsStandalone"));
    }

    /// Exit code of the --auto run: 0 only if all presets have loaded
    [[nodiscard]] bool allLoaded() const { return m_allLoaded; }

    /// --dump: print the translated chain as JSON after loading
    void setDumpChain(bool on) { m_dumpChain = on; }
    /// Fill the left and right spectrum channel differently (see
    /// feedSyntheticAudio). Off = default, so that existing measurements stay valid.
    void setStereoSpectrum(bool on) { m_stereoSpectrum = on; }

    /// --edit-nach FILE: after HALF of the frames, apply the parameters from FILE
    /// — without a runtime reset, i.e. exactly the way the panel changes a field
    /// (`recompileChain()` == `compileChain(m_root)`; only `loadChainFile`
    /// sets `m_pendingRuntimeReset`). This allows measuring whether a field does
    /// the same when EDITED as after save+load (suspicion by Patrik,
    /// S55). Both presets must have the same structure — otherwise it would be
    /// a preset change, not a field edit.
    void setEditAfter(QString file) { m_editAfter = std::move(file); }

    /// --save-every M: in the --auto run, save every Mth frame (frame
    /// counting as in AvsRef: 0-based, file name f%04d 1-based) — for
    /// sequence/GIF comparisons against the reference renderer (S46)
    void setSaveEvery(int every) { m_saveEvery = every; }

    /// --beat-period N: deterministic beat every N frames instead of the
    /// detector — counterpart of AvsRef --beat-period (frame-exact diffs)
    void setBeatPeriod(int frames) { m_beatPeriod = frames; }
    /// Divisor of the import render scale node (1 = neutral) — the app gets
    /// it from `import/avsRenderScaleDivisor`, here it comes from a switch.
    void setRenderScale(int divisor) { m_renderScale = divisor > 0 ? divisor : 1; }

    /// --no-ape: disable nodes translated from APEs (AvsRef does not know them)
    void setNoApe(bool on) { m_noApe = on; }

    /// Real music instead of the synthetic signal (S74). The pointer belongs
    /// to the caller and must outlive the window. NOT for
    /// reference comparisons — AvsRef generates its audio itself.
    void setAudioSource(const lumi::tool::AudioFileSource* source)
    {
        m_audioSource = source;
    }
    /// Also play the file audibly (only useful interactively)
    void setAudioAudible(bool an) { m_audioAudible = an; }

    /// Pattern of the synthetic signal (S74): klassisch = sine + beat pulse as
    /// before, musik = envelopes derived from a recording. Both are
    /// deterministic and can be generated identically on the reference side.
    void setPattern(lumi::synth::Pattern m) { m_pattern = m; }

protected:
    void initializeGL() override
    {
        std::printf("[Standalone] GL initialisiert: %s | %s\n",
                    reinterpret_cast<const char*>(
                        context()->functions()->glGetString(GL_VERSION)),
                    reinterpret_cast<const char*>(
                        context()->functions()->glGetString(GL_RENDERER)));
        m_viz = std::make_unique<MultiEffectVisualizer>();
        m_viz->initialize();
        m_viz->resize(size());
        m_viz->setBeatPeriodOverride(m_beatPeriod);
        // In the music pattern, the beat TRACK of the template supplies the beat — the
        // reference side computes with the same array (S74). An explicit
        // --beat-period overrides it, though: only a constant beat allows
        // measuring whether a finding is due to the render path or the test signal.
        if (m_pattern == lumi::synth::Pattern::Music && m_beatPeriod <= 0)
        {
            const lumi::synth::MusicProfile& p = lumi::synth::builtInProfile();
            if (p.frames > 0) m_viz->setBeatTrackOverride(p.beats, p.frames);
        }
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
        feedAudio();
        m_viz->render(1.0f / 60.0f);
        if (m_auto && m_saveEvery > 0 && m_frameInPreset % m_saveEvery == 0)
        {
            saveShot(QStringLiteral("f%1").arg(m_frameInPreset + 1, 4, 10,
                                               QLatin1Char('0')));
        }
        ++m_frameInPreset;
        ++m_audioFrame;
        m_time += 1.0 / 60.0;
        if (!m_editAfter.isEmpty() && !m_editDone
            && m_frameInPreset >= m_autoFrames / 2)
        {
            applyEdit();
        }

        if (m_auto && m_frameInPreset >= m_autoFrames)
        {
            finishAutoPreset();
        }
        if (!m_closing) update();  // Endless loop (vsync-paced)
    }

    bool event(QEvent* ev) override
    {
        // Silence the audio output BEFORE the GL teardown (lifecycle contract:
        // stop the suppliers first, then tear down the consumers)
        if (ev->type() == QEvent::Close) finishSoundOutput();
        // GL cleanup WHILE the platform window is still alive (see Milkdrop-
        // Standalone: afterwards the GL wrapper dtors have nothing to act on)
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
        default: QOpenGLWindow::keyPressEvent(event); break;
        }
    }

    void paintOverGL() override
    {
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

        // No renderMutex needed: the standalone has no render thread —
        // loading and render() run sequentially in the GUI thread.
        // Dispatch by extension: .lvfx/.lvfx2 (chain bisection!), .milk
        // (Milkdrop node in the host — the app's way, Session 63) or .avs
        QStringList report;
        const QString suffix = QFileInfo(path).suffix().toLower();
        const bool isChain = suffix == QStringLiteral("lvfx") ||
                             suffix == QStringLiteral("lvfx2");
        const bool isMilk = suffix == QStringLiteral("milk");
        // Import render scale as in the app (S73). Until then the standalone did
        // NOT know the divisor — it then renders unscaled, and
        // classic AVS presets (fixed pixel sizes) fall apart into bars in large
        // windows. In small windows it does not show, which
        // hid the gap for a long time. The app gets the value from
        // `import/avsRenderScaleDivisor`; here it comes via --render-scale,
        // so that the tool does not have to read app settings.
        m_viz->setImportRenderScaleDivisor(m_renderScale);

        const bool ok = isChain  ? m_viz->loadChainFile(path, &report)
                        : isMilk ? m_viz->loadMilkFile(path, &report)
                                 : m_viz->loadAvsFile(path, &report);
        int warnings = 0;
        for (const QString& line : report)
        {
            // Import report convention: only lines WITHOUT the ℹ prefix are warnings
            if (!line.startsWith(QStringLiteral("ℹ"))) ++warnings;
            std::printf("[Import] %s\n", qPrintable(line));
        }
        m_lastWarnings = warnings;
        if (!ok)
        {
            std::printf("[Standalone] LADEN FEHLGESCHLAGEN\n");
            m_allLoaded = false;
        }
        if (m_noApe && !isChain)
        {
            // AvsRef deliberately loads no APE DLLs (avsref_main.cpp:349-357) —
            // for the comparison we have to disable them as well, otherwise
            // you measure the APE instead of the fidelity of the rest of the preset (S49).
            const int off = disableApeNodes(m_viz->chain());
            if (off > 0)
            {
                m_viz->recompileChain();
                std::printf("[Standalone] --no-ape: %d APE-Knoten abgeschaltet\n", off);
            }
        }
        if (m_dumpChain)
        {
            const QJsonDocument doc(lumi::multieffect::chainToJson(m_viz->chain()));
            std::printf("[Chain]\n%s\n", doc.toJson(QJsonDocument::Indented).constData());
        }
        setTitle(QStringLiteral("AvsStandalone — %1")
                     .arg(QFileInfo(path).completeBaseName()));
        m_frameInPreset = 0;
        update();
    }

    /// Apply params recursively; false if the structure differs.
    static bool applyParams(lumi::multieffect::ChainNode& target,
                                 const lumi::multieffect::ChainNode& source)
    {
        if (target.children.size() != source.children.size()) return false;
        if (target.params.index() != source.params.index()) return false;
        target.params = source.params;
        for (std::size_t i = 0; i < target.children.size(); ++i)
            if (!applyParams(target.children[i], source.children[i])) return false;
        return true;
    }

    /// Reproduce the panel edit: swap params, recompile, NO
    /// runtime reset.
    void applyEdit()
    {
        m_editDone = true;
        lumi::multieffect::ChainNode fresh;
        QStringList report;
        if (!lumi::multieffect::loadChainFromFile(m_editAfter, fresh, &report))
        {
            std::fprintf(stderr, "FEHLER: --edit-nach nicht lesbar: %s\n",
                         qPrintable(m_editAfter));
            m_allLoaded = false;
            return;
        }
        if (!applyParams(m_viz->chain(), fresh))
        {
            std::fprintf(stderr, "FEHLER: --edit-nach hat eine andere Struktur "
                                 "(das waere ein Preset-Wechsel, kein Feld-Edit)\n");
            m_allLoaded = false;
            return;
        }
        m_viz->recompileChain();
        std::printf("[Standalone] Edit angewandt nach Frame %d\n", m_frameInPreset);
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
    /// synthetic signal.
    void feedAudio()
    {
        if (m_audioSource != nullptr && m_audioSource->ready())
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
    /// existed four times in the tree — here, in MilkdropStandalone and in
    /// both reference tools, each time as a copy. Now everyone includes
    /// the same `SynthAudio.hpp`; drifting apart is ruled out by
    /// construction. The defaults yield the old signal bit for bit.
    void feedSyntheticAudio()
    {
        lumi::synth::Options opt;
        opt.pattern = m_pattern;
        opt.flavor = lumi::synth::Flavor::Avs;
        // Default: BOTH spectrum channels equal. This is intentional — the
        // matrix, the module probes and all field probes depend on this signal; whoever
        // changes it has to remeasure everything. `--stereo-spektrum` (S55) makes
        // left/right distinguishable, so that channel fields can show
        // anything at all.
        opt.stereoSpectrum = m_stereoSpectrum;
        static lumi::synth::Frame sound;
        lumi::synth::create(m_audioFrame, opt, sound);
        m_viz->updateAudioStereo(sound.spec, lumi::synth::kBins, sound.wave,
                                 lumi::synth::kWaveFrames, 2);
    }

    FrameStats saveShot(const QString& tag)
    {
        // glReadPixels needs PHYSICAL pixels (rule to remember) — with the logical
        // size the shot read only the bottom left part under DPI scaling
        // (finding Session 44, text position seemed shifted).
        const qreal dpr = devicePixelRatio();
        const int w = std::max(1, static_cast<int>(width() * dpr));
        const int h = std::max(1, static_cast<int>(height() * dpr));
        std::vector<unsigned char> rgba(static_cast<std::size_t>(w) * h * 4);
        QOpenGLFunctions* f = context()->functions();
        f->glBindFramebuffer(GL_FRAMEBUFFER, context()->defaultFramebufferObject());
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

        const FrameStats stats = computeStats(rgba, w, h);
        QImage img(rgba.data(), w, h, w * 4, QImage::Format_RGBA8888);
        // fileName incl. extension (dot -> underscore): .avs and its .lvfx twin
        // share the base name — completeBaseName let the twin overwrite the
        // screenshot of the .avs (finding Session 45).
        const QString base = m_presets.isEmpty()
                                 ? QStringLiteral("frame")
                                 : QFileInfo(m_presets[m_index])
                                       .fileName()
                                       .replace(QLatin1Char('.'), QLatin1Char('_'));
        QDir().mkpath(m_shotDir);
        const QString file = QStringLiteral("%1/%2_%3.png").arg(m_shotDir, base, tag);
        // glReadPixels returns row 0 = bottom → mirror for the PNG view.
        // Save RGB without alpha: FBO alpha is not image content — alpha 0
        // pixels were shown as "white" phantom lines in the viewer (S45).
        img.flipped(Qt::Vertical)
            .convertToFormat(QImage::Format_RGB888)
            .save(file);
        std::printf("[Standalone] Screenshot: %s — %s\n", qPrintable(file),
                    qPrintable(stats.describe()));
        return stats;
    }

    void finishAutoPreset()
    {
        const FrameStats stats = saveShot(QStringLiteral("auto"));
        const bool looksBlack = stats.maxLuma < 0.02;
        std::printf("[Standalone] Ergebnis %s: Warnungen=%d, schwarz=%s\n",
                    qPrintable(QFileInfo(m_presets[m_index]).fileName()),
                    m_lastWarnings, looksBlack ? "JA(!)" : "nein");

        if (m_index + 1 < m_presets.size())
        {
            loadPreset(m_index + 1);
        }
        else
        {
            std::printf("\n[Standalone] --auto abgeschlossen (%d Presets), Ende.\n",
                        static_cast<int>(m_presets.size()));
            std::fflush(stdout);
            // Do NOT close directly from paintGL (Qt6Gui teardown crash) —
            // let the event run its course first
            m_closing = true;
            QTimer::singleShot(0, this, &QWindow::close);
        }
    }

    std::unique_ptr<MultiEffectVisualizer> m_viz;
    QStringList m_presets;
    int m_index = 0;
    bool m_auto = false;
    int m_autoFrames = 120;
    QString m_shotDir;
    int m_frameInPreset = 0;
    double m_time = 0.0;
    bool m_shotRequested = false;
    bool m_allLoaded = true;
    bool m_closing = false;
    bool m_dumpChain = false;
    bool m_stereoSpectrum = false;
    QString m_editAfter;   // --edit-nach: apply params at runtime
    bool m_editDone = false;
    int m_saveEvery = 0;
    int m_beatPeriod = 0;
    bool m_noApe = false;
    int m_lastWarnings = 0;
    /// --render-scale: divisor of the import render scale node (1 = neutral).
    /// Counterpart of the app setting `import/avsRenderScaleDivisor`.
    int m_renderScale = 1;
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
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("AvsStandalone"));

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Isolierter AVS-Renderpfad-Test (Session 43)"));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("preset"),
                                 QStringLiteral(".avs-Datei oder Preset-Ordner "
                                                "(Default: ref/vis_avs-Korpus)"));
    const QCommandLineOption optAuto(QStringLiteral("auto"),
                                     QStringLiteral("Batch: alle Presets rendern, "
                                                    "Screenshots + Statistik, beenden"));
    const QCommandLineOption optFrames(QStringLiteral("frames"),
                                       QStringLiteral("Frames je Preset im --auto-Modus"),
                                       QStringLiteral("N"), QStringLiteral("120"));
    const QCommandLineOption optOut(QStringLiteral("out"),
                                    QStringLiteral("Screenshot-Verzeichnis"),
                                    QStringLiteral("DIR"),
                                    QDir::tempPath() + QStringLiteral("/lumiviz_avs_standalone"));
    const QCommandLineOption optSize(QStringLiteral("size"),
                                     QStringLiteral("Fenstergroesse WxH"),
                                     QStringLiteral("WxH"), QStringLiteral("800x600"));
    const QCommandLineOption optDump(QStringLiteral("dump"),
                                     QStringLiteral("uebersetzte Chain nach dem Laden "
                                                    "als JSON ausgeben"));
    const QCommandLineOption optSaveEvery(
        QStringLiteral("save-every"),
        QStringLiteral("im --auto-Lauf jeden M-ten Frame speichern"),
        QStringLiteral("M"), QStringLiteral("0"));
    const QCommandLineOption optBeatPeriod(
        QStringLiteral("beat-period"),
        QStringLiteral("deterministischer Beat alle N Frames (wie AvsRef)"),
        QStringLiteral("N"), QStringLiteral("0"));
    const QCommandLineOption optRenderScale(
        QStringLiteral("render-scale"),
        QStringLiteral("Divisor des Import-Render-Scale-Knotens (1 = neutral). "
                       "Gegenstueck zur App-Einstellung "
                       "import/avsRenderScaleDivisor — klassische AVS-Presets "
                       "brauchen 2 oder 4, sonst zerfaellt das Bild bei "
                       "grossen Fenstern"),
        QStringLiteral("N"), QStringLiteral("1"));
    parser.addOption(optRenderScale);
    parser.addOption(optSaveEvery);
    parser.addOption(optBeatPeriod);
    parser.addOption(optAuto);
    parser.addOption(optFrames);
    parser.addOption(optOut);
    parser.addOption(optSize);
    const QCommandLineOption optStereoSpectrum(
        QStringLiteral("stereo-spektrum"),
        QStringLiteral("linken/rechten Spektrumkanal unterschiedlich fuellen "
                       "(fuer Kanalfelder; Vorgabe: beide gleich)"));
    parser.addOption(optDump);
    parser.addOption(optStereoSpectrum);
    const QCommandLineOption optEditAfter(
        QStringLiteral("edit-nach"),
        QStringLiteral("nach der halben Lauflaenge die Parameter aus DATEI "
                       "uebernehmen (bildet einen Panel-Edit nach)"),
        QStringLiteral("DATEI"));
    parser.addOption(optEditAfter);
    // MEASUREMENT SWITCH (S71, teardown investigation): permits the camera for this
    // run. The camera contract (Offene_Punkte §7) requires an
    // explicit user action — setting this flag explicitly IS
    // that action. Without the flag the standalone stays device-free as before, so
    // that probe/corpus runs never open a camera.
    const QCommandLineOption optCamera(
        QStringLiteral("kamera-freigeben"),
        QStringLiteral("Kamera fuer diesen Lauf freigeben (nur Messlaeufe!)"));
    parser.addOption(optCamera);
    // Measure the feed teardown at process end (lifecycle contract 6.1)
    const QCommandLineOption optFeedTime(
        QStringLiteral("feed-teardown-messen"),
        QStringLiteral("Dauer von LiveVideoFeed::herunterfahren() ausgeben"));
    parser.addOption(optFeedTime);
    // --- Real music as audio source (S74, task 6) ---------------------------------------
    const QCommandLineOption optAudioFile(
        QStringLiteral("audio-datei"),
        QStringLiteral("Audiodatei (MP3/WAV/FLAC/...) statt des synthetischen "
                       "Signals. NUR fuer Schaufenster und Augenschein — "
                       "AvsRef erzeugt sein Audio selbst, jeder "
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
        QStringLiteral("die Audiodatei NICHT hoerbar ausgeben (im --auto-Lauf "
                       "ohnehin die Vorgabe)"));
    // --- Pattern of the synthetic signal (S74, job from Patrik) --------------------------
    const QCommandLineOption optPattern(
        QStringLiteral("audio-muster"),
        QStringLiteral("Muster des SYNTHETISCHEN Signals: klassisch|musik. "
                       "klassisch = 220-Hz-Sinus + Beat-Puls (Vorgabe, "
                       "bit-identisch seit S43) · musik = aus einer Aufnahme "
                       "abgeleitete Bandhuellkurven samt Beat-Spur, neu "
                       "synthetisiert. BEIDE sind deterministisch und von "
                       "AvsRef identisch erzeugbar — anders als --audio-datei"),
        QStringLiteral("NAME"), QStringLiteral("klassisch"));
    const QCommandLineOption optWriteProfile(
        QStringLiteral("audio-profil-schreiben"),
        QStringLiteral("aus --audio-datei ein Musik-Profil rechnen und als "
                       "C++-Kopf schreiben (Ziel: "
                       "projects/exec/common/MusikProfil.hpp), dann beenden"),
        QStringLiteral("DATEI"));
    const QCommandLineOption optProfileDuration(
        QStringLiteral("audio-profil-dauer"),
        QStringLiteral("Laenge des Ausschnitts fuer --audio-profil-schreiben "
                       "in Sekunden (wird auf ganze Schlaege gerundet)"),
        QStringLiteral("SEK"), QStringLiteral("20"));
    parser.addOption(optAudioFile);
    parser.addOption(optAudioStart);
    parser.addOption(optAudioGain);
    parser.addOption(optAudioMuted);
    parser.addOption(optPattern);
    parser.addOption(optWriteProfile);
    parser.addOption(optProfileDuration);
    parser.process(app);

    // --- Write profile: separate mode, no window -----------------------------------------
    if (parser.isSet(optWriteProfile))
    {
        if (!parser.isSet(optAudioFile))
        {
            std::fprintf(stderr,
                         "FEHLER: --audio-profil-schreiben braucht --audio-datei\n");
            return 2;
        }
        lumi::tool::AudioFileSource source;
        QString errorText;
        if (!source.load(parser.value(optAudioFile), &errorText))
        {
            std::fprintf(stderr, "FEHLER: Audiodatei nicht nutzbar — %s\n",
                         qPrintable(errorText));
            return 2;
        }
        source.setStartSeconds(parser.value(optAudioStart).toDouble());
        if (!source.writeProfile(parser.value(optWriteProfile),
                                    parser.value(optProfileDuration).toDouble(), &errorText))
        {
            std::fprintf(stderr, "FEHLER: Profil nicht geschrieben — %s\n",
                         qPrintable(errorText));
            return 2;
        }
        return 0;
    }

    lumi::synth::Pattern pattern = lumi::synth::Pattern::Classic;
    if (!lumi::synth::patternFromText(qPrintable(parser.value(optPattern)), pattern))
    {
        std::fprintf(stderr, "FEHLER: --audio-muster erwartet klassisch|musik\n");
        return 2;
    }

    if (parser.isSet(optCamera))
    {
        lumi::services::LiveVideoFeed::instance().erlaubeKamera();
        std::printf("[Standalone] Kamera FREIGEGEBEN (Messlauf)\n");
    }

    // --- Build preset list ----------------------------------------------------------------
    QString target = parser.positionalArguments().isEmpty()
                         ? locateCorpusDir()
                         : parser.positionalArguments().first();
    if (target.isEmpty())
    {
        std::fprintf(stderr,
                     "FEHLER: kein Preset angegeben und ref/vis_avs-Korpus nicht gefunden\n");
        return 2;
    }
    QStringList presets;
    const QFileInfo info(target);
    if (info.isDir())
    {
        const QDir dir(target);
        for (const QString& f :
             dir.entryList({QStringLiteral("*.avs"), QStringLiteral("*.lvfx"),
                            QStringLiteral("*.lvfx2"), QStringLiteral("*.milk")},
                           QDir::Files, QDir::Name))
        {
            presets << dir.absoluteFilePath(f);
        }
    }
    else if (info.isFile())
    {
        presets << info.absoluteFilePath();
    }
    if (presets.isEmpty())
    {
        std::fprintf(stderr, "FEHLER: keine .avs-Presets unter '%s'\n", qPrintable(target));
        return 2;
    }
    std::printf("[Standalone] %d Preset(s)\n", static_cast<int>(presets.size()));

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
                            parser.value(optOut));
    window.setDumpChain(parser.isSet(optDump));
    window.setStereoSpectrum(parser.isSet(optStereoSpectrum));
    window.setEditAfter(parser.value(optEditAfter));
    window.setSaveEvery(parser.value(optSaveEvery).toInt());
    window.setBeatPeriod(parser.value(optBeatPeriod).toInt());
    window.setRenderScale(parser.value(optRenderScale).toInt());
    window.setPattern(pattern);
    if (pattern == lumi::synth::Pattern::Music)
    {
        const lumi::synth::MusicProfile& p = lumi::synth::builtInProfile();
        std::printf("[Audio] Muster musik: %s, %d Bilder Schleife (%.2f s)\n", p.origin,
                    p.frames, p.frames / lumi::synth::kFrameRate);
        if (p.frames <= 0)
        {
            std::fprintf(stderr, "FEHLER: kein Musik-Profil eingebaut — erst mit "
                                 "--audio-profil-schreiben erzeugen\n");
            return 2;
        }
    }

    // --- Load audio file BEFORE the GL window exists (decoding takes time) ----------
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
                    "gegen AvsRef (dessen Audio ist synthetisch)\n");
        window.setAudioSource(&audioSource);
        // Audible only in the interactive run: batch runs should be deterministic
        // and run silently
        const bool audible = !parser.isSet(optAuto) && !parser.isSet(optAudioMuted);
        window.setAudioAudible(audible);
        std::printf("[Audio] hoerbare Ausgabe: %s\n",
                    audible ? "ja"
                            : (parser.isSet(optAuto) ? "nein (Stapellauf)"
                                                     : "nein (--audio-stumm)"));
        // Flush: the interactive run usually ends by being aborted, and then
        // the whole audio block would stay in the buffer
        std::fflush(stdout);
    }
    applyRefScreen(window);  // before resize: setScreen may touch the size
    window.resize(w, h);
    window.show();

    const int rc = app.exec();

    // Feed teardown AFTER the event loop, as Application::shutdown does it
    // (lifecycle contract 6.1) — and measurable: this is exactly where the app hung.
    {
        QElapsedTimer clock;
        clock.start();
        lumi::services::LiveVideoFeed::instance().herunterfahren();
        const qint64 ms = clock.elapsed();
        if (parser.isSet(optFeedTime) || ms > 100)
        {
            std::printf("[Standalone] Feed-Teardown: %lld ms%s\n",
                        static_cast<long long>(ms),
                        ms > 1000 ? "   << BLOCKIERT" : "");
            std::fflush(stdout);
        }
    }

    if (parser.isSet(optAuto) && !window.allLoaded())
    {
        std::fprintf(stderr, "[Standalone] MINDESTENS EIN PRESET NICHT GELADEN\n");
        return 1;
    }
    // Marker S71: if this line appears, any hang after it is in
    // ~QGuiApplication or in foreign static destructors — NO longer
    // in our code. Only in the measurement run, so that probe runs stay quiet.
    if (parser.isSet(optFeedTime))
    {
        std::printf("[Standalone] main() fertig — ab hier ~QGuiApplication\n");
        std::fflush(stdout);
    }
    return rc;
}
