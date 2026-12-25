/**
 ****************************************************************************************
 * @file   test_ComposerImageSource.cpp
 * @brief  Composer, stage C2a: the composition as the image source of the app
 *         (docs/ui/Composer_Konzept.md §5, §12.2 seam R3)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 *  - The image source alone (offscreen context, target image of its own): the position
 *    of the clock determines the image; if the clock is stopped, so is the image; audio data
 *    goes to the renderers of the clips, newly added ones included; cleaning up
 *    and creating again keep the composition.
 *  - The image source in the real render thread on the real window: the image of the
 *    composition arrives in the window (captured via `requestCapture`), and
 *    after removing it the one visualizer computes again.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestWindow.hpp"
#include "UI/widgets/VisualizerRenderThread.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/AppConnection.hpp"
#include "composer/ImageSource.hpp"
#include "services/ServiceContainer.hpp"
#include "composer/Composition.hpp"
#include "composer/Clock.hpp"
#include "visualizers/IVisualizer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/multieffect/LyricsModel.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QMutex>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <functional>
#include <memory>

using namespace lumi::multieffect;
using namespace lumi::composer;

namespace
{

/// Preset file that fills the image with a single color.
QString colorPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = color;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

/// Preset file with state of its own: moving bars and feedback.
QString barPreset(const QTemporaryDir& dir, const QString& name, uint32_t color)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = true;
    clear.params = cp;
    ChainNode beam;
    beam.params = DebugBarsParams{color, -2.5f};
    ChainNode blit;
    blit.params = BlitterFeedbackParams{};
    root.children = {clear, beam, blit};
    const QString filePath = dir.filePath(name);
    REQUIRE(saveChainToFile(root, filePath));
    return filePath;
}

Channel visualChannel(const QString& name, const QString& file, std::int64_t start, std::int64_t end)
{
    VisualClip c;
    c.file = file;
    c.startMs = start;
    c.endMs = end;
    Channel k;
    k.kind = ChannelKind::Visual;
    k.name = name;
    k.clips = {c};
    return k;
}

int different(const QImage& a, const QImage& b)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    return n;
}

bool wait(const std::function<bool()>& condition, int maxMs = 8000)
{
    QElapsedTimer clock;
    clock.start();
    while (!condition())
    {
        if (clock.elapsed() > maxMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

/// The "one visualizer" of the app for the thread test: fills the window with green.
struct GreenVisualizer : IVisualizer
{
    std::atomic<bool> created{false};
    std::atomic<int> images{0};
    QSize size;

    [[nodiscard]] QString visualizerId() const override { return QStringLiteral("gruen"); }
    [[nodiscard]] QString visualizerName() const override { return QStringLiteral("Gruen"); }
    [[nodiscard]] QString visualizerDescription() const override { return {}; }
    void initialize() override { created = true; }
    void render(float) override
    {
        QOpenGLContext* k = QOpenGLContext::currentContext();
        QOpenGLFunctions* f = k->functions();
        f->glBindFramebuffer(GL_FRAMEBUFFER, k->defaultFramebufferObject());
        f->glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
        f->glClear(GL_COLOR_BUFFER_BIT);
        ++images;
    }
    void resize(const QSize& s) override { size = s; }
    void cleanup() override { created = false; }
    [[nodiscard]] bool isInitialized() const override { return created; }
};

}  // namespace

TEST_SUITE("ComposerImageSource")
{
    TEST_CASE("C2a Image source: the position of the clock determines the image; when the clock stands still so does the image")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};
        QOpenGLContext ctx;
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        QOffscreenSurface surface;
        bool good = ctx.create();
        if (good)
        {
            surface.setFormat(ctx.format());
            surface.create();
            good = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QString beam = barPreset(dir, QStringLiteral("Balken.lvfx"), 0xFFFFFF);

        // Red 0–1000 at the bottom, blue 500–1500 above it, bars 2000–4000
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), red, 0, 1000));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), blue, 500, 1500));
        k.channels.push_back(visualChannel(QStringLiteral("CH3"), beam, 2000, 4000));

        std::int64_t time = 0;  // the wall clock of the test
        ImageSource source{Clock([&time] { return time; })};
        const QSize size(64, 48);
        QOpenGLFramebufferObject target(size);
        source.setTarget(static_cast<int>(target.handle()));
        source.setComposition(k);
        CHECK(source.clock().lengthMs() == 4000);
        CHECK_FALSE(source.clock().running());

        const float spectrum[4] = {0.1f, 0.2f, 0.3f, 0.4f};
        source.updateSpectrum(spectrum, 4);  // before creating: only remembered
        CHECK(source.debugAudioPassed() == 0);

        source.initialize();
        source.resize(size);
        REQUIRE(source.isInitialized());
        const QColor kRed(255, 0, 0), kBlue(0, 0, 255), kBlack(0, 0, 0);

        // --- position 0, clock stopped: red; the new renderer receives what was remembered
        source.render(0.016f);
        CHECK(target.toImage().pixelColor(32, 24) == kRed);
        CHECK(source.mixedClips() == 1);
        CHECK(source.computedFrames() == 1);
        // Red is running, blue and bars are prewarmed (pre-roll 2 s) — all
        // three receive what was remembered exactly once
        CHECK(source.rendererCount() == 3);
        CHECK(source.debugAudioPassed() == 3);

        // while the clock is stopped nothing is recomputed — the image stays
        source.render(0.016f);
        source.render(0.016f);
        CHECK(source.computedFrames() == 1);
        CHECK(target.toImage().pixelColor(32, 24) == kRed);

        // --- jump with the clock stopped: compute once, then stand still again ----
        source.clock().jumpTo(700);
        source.render(0.016f);
        CHECK(target.toImage().pixelColor(32, 24) == kBlue);  // Blue lies above red
        CHECK(source.mixedClips() == 2);
        CHECK(source.lastPositionMs() == 700);
        source.render(0.016f);
        CHECK(source.computedFrames() == 2);

        // Audio data goes to every existing renderer
        const int previous = source.debugAudioPassed();
        source.updateSpectrum(spectrum, 4);
        CHECK(source.debugAudioPassed() == previous + source.rendererCount());

        // --- gap: black --------------------------------------------------
        source.clock().jumpTo(1700);
        source.render(0.016f);
        CHECK(target.toImage().pixelColor(32, 24) == kBlack);
        CHECK(source.mixedClips() == 0);

        // --- clock running: every frame is computed, the visual moves --
        source.clock().jumpTo(2000);
        source.clock().start();
        CHECK(source.clock().running());
        time += 100;
        source.render(0.1f);
        const QImage a = target.toImage();
        time += 100;
        source.render(0.1f);
        const QImage b = target.toImage();
        CHECK(source.lastPositionMs() == 2200);
        CHECK(different(a, b) > 0);
        const int computed = source.computedFrames();

        // --- stop: the image stands still, over several frames too ----------------
        source.clock().stop();
        time += 500;
        source.render(0.1f);
        const QImage c = target.toImage();
        source.render(0.1f);
        CHECK(different(c, target.toImage()) == 0);
        CHECK(source.computedFrames() == computed);  // Position unchanged: nothing computed
        CHECK(different(b, c) == 0);

        // --- end of the composition: the clock stops, the image is black --------
        source.clock().start();
        time += 10000;
        source.render(0.1f);
        CHECK_FALSE(source.clock().running());
        CHECK(source.lastPositionMs() == 4000);
        CHECK(target.toImage().pixelColor(32, 24) == kBlack);

        // --- size changes with the clock stopped: recompute once ------
        source.clock().jumpTo(200);
        source.render(0.016f);
        const int beforeSize = source.computedFrames();
        const QSize large(96, 72);
        QOpenGLFramebufferObject target2(large);
        source.setTarget(static_cast<int>(target2.handle()));
        source.resize(large);
        source.render(0.016f);
        CHECK(source.computedFrames() == beforeSize + 1);
        CHECK(target2.toImage().pixelColor(90, 66) == kRed);

        // --- measurement: counts what was computed ------------------------------
        {
            const Measurement& m = source.measurement();
            CHECK(m.images == source.computedFrames());
            CHECK(m.drawn > m.images);  // still images are only shown again
            CHECK(m.rendererMax == 3);
            CHECK(m.computeSumMs > 0.0);
            CHECK(m.computeMaxMs >= m.computeMeanMs());
            CHECK(m.firstFrameMs > 0.0);
            CHECK(m.computeMaxMs >= m.firstFrameMs);
            CHECK(m.drawMaxMs >= m.drawMeanMs());
            // Graphics memory: either both values or none
            CHECK((m.memoryFreeBeforeKb >= 0) == (m.memoryFreeLowestKb >= 0));
            if (m.memoryFreeBeforeKb >= 0)
            {
                CHECK(m.memoryFreeLowestKb <= m.memoryFreeBeforeKb);
            }
            CHECK_FALSE(m.gpu.isEmpty());
            CHECK(m.size == large);  // the size of the last computed frame
            const QStringList text = m.asText();
            REQUIRE(text.size() == 6);
            CHECK(text[0].contains(QStringLiteral("%1 frames computed").arg(m.images)));
            for (const QString& row : text) MESSAGE(row.toStdString());
        }
        CHECK(Measurement{}.asText().size() == 1);  // nothing computed: one line

        // --- start-up per clip: red on entering, blue and bars prewarmed;
        //     after the jumps new renderers were added — each is listed once
        {
            const QStringList startUp = source.startUpText();
            CHECK(startUp.size() >= 3);
            // in the first frame: first the prewarmed ones, then the running one
            CHECK(startUp[0].contains(QStringLiteral("warmed up")));
            CHECK(startUp[0].contains(QStringLiteral("Blau.lvfx")));
            CHECK(startUp[1].contains(QStringLiteral("Balken.lvfx")));
            CHECK(startUp[2].contains(QStringLiteral("on entry")));
            CHECK(startUp[2].contains(QStringLiteral("Rot.lvfx")));
            for (const QString& row : startUp) MESSAGE(row.toStdString());
        }

        // --- clean up and create again: the composition is still there ------
        const QStringList startUpBefore = source.startUpText();
        const int framesBefore = source.measurement().images;
        source.cleanup();
        CHECK_FALSE(source.isInitialized());
        CHECK(source.rendererCount() == 0);
        // Measurement and start-up stay readable — this way the summary also
        // gets into the log when the app is quit with a composition running
        CHECK(source.measurement().images == framesBefore);
        CHECK(source.startUpText() == startUpBefore);
        CHECK_FALSE(source.startUpText().isEmpty());
        source.initialize();
        source.resize(large);
        source.clock().jumpTo(700);
        source.render(0.016f);
        CHECK(target2.toImage().pixelColor(48, 36) == kBlue);

        // --- missing file: reported, the image stays black ----------------
        Composition missing;
        missing.channels.push_back(
            visualChannel(QStringLiteral("CH1"), dir.filePath(QStringLiteral("gibtsnicht.lvfx")), 0, 1000));
        source.setComposition(missing);
        CHECK(source.clock().positionMs() == 0);  // new composition: paused at the start
        source.render(0.016f);
        CHECK(target2.toImage().pixelColor(48, 36) == kBlack);
        CHECK_FALSE(source.report().isEmpty());

        source.cleanup();
    }

    TEST_CASE("C2a Image source: when the clock stands still so do the clips — the karaoke layer keeps running")
    {
        // Finding Patrik S94 (Sichttest A4 / B7): the displayed lyrics
        // froze as soon as the composition was over.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};
        QOpenGLContext ctx;
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        QOffscreenSurface surface;
        bool good = ctx.create();
        if (good)
        {
            surface.setFormat(ctx.format());
            surface.create();
            good = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        struct KaraokeRestore
        {
            ~KaraokeRestore()
            {
                MultiEffectVisualizer::setKaraokeLayer(false);
                MultiEffectVisualizer::setLyrics(lumi::multieffect::lyrics::Lyrics{});
                MultiEffectVisualizer::notifyPlayPosition(0);
            }
        } back;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString beam = barPreset(dir, QStringLiteral("Balken.lvfx"), 0xFFFFFF);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), beam, 0, 2000));

        std::int64_t time = 0;
        ImageSource source{Clock([&time] { return time; })};
        const QSize size(256, 128);
        QOpenGLFramebufferObject target(size);
        source.setTarget(static_cast<int>(target.handle()));
        source.setComposition(k);
        source.initialize();
        source.resize(size);

        // the clock runs to 500 ms and stops there
        MultiEffectVisualizer::setKaraokeLayer(false);
        source.clock().start();
        for (int i = 0; i < 5; ++i)
        {
            time += 100;
            source.render(0.1f);
        }
        source.clock().stop();
        source.render(0.1f);
        const QImage clipStopped = target.toImage();
        const int computed = source.computedFrames();
        source.render(0.1f);
        CHECK(source.computedFrames() == computed);  // without the layer: nothing to do
        CHECK_FALSE(source.karaokeOverlaid());

        // Layer on, clock still stopped: every frame is mixed anew, the text
        // lies above it — and changes with the playhead of the song
        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setLyricsTitleOffset(0);
        MultiEffectVisualizer::setLyrics(
            lumi::multieffect::lyrics::readLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeLayer(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);
        for (int i = 0; i < 5; ++i) source.render(1.0f / 60.0f);
        CHECK(source.computedFrames() == computed + 5);
        CHECK(source.karaokeOverlaid());
        const QImage line1 = target.toImage();
        CHECK(different(line1, clipStopped) > 0);

        MultiEffectVisualizer::notifyPlayPosition(14000);  // next line
        for (int i = 0; i < 5; ++i) source.render(1.0f / 60.0f);
        CHECK(source.karaokeOverlaid());
        CHECK(different(target.toImage(), line1) > 0);  // the text has moved on

        // Layer off: the text is gone, and the clip is still exactly as it was
        // when it stopped — it was not computed further in the meantime
        MultiEffectVisualizer::setKaraokeLayer(false);
        source.render(1.0f / 60.0f);
        CHECK_FALSE(source.karaokeOverlaid());
        CHECK(different(target.toImage(), clipStopped) == 0);
        const int afterOff = source.computedFrames();
        source.render(1.0f / 60.0f);
        CHECK(source.computedFrames() == afterOff);  // quiet again

        // End of the composition: black, the clock is stopped — the text runs anyway
        MultiEffectVisualizer::setKaraokeLayer(true);
        source.clock().start();
        time += 10000;
        source.render(0.1f);
        CHECK_FALSE(source.clock().running());
        CHECK(source.mixedClips() == 0);
        MultiEffectVisualizer::notifyPlayPosition(11000);
        for (int i = 0; i < 5; ++i) source.render(1.0f / 60.0f);
        CHECK(source.karaokeOverlaid());
        const QImage endLine1 = target.toImage();
        MultiEffectVisualizer::notifyPlayPosition(14000);
        for (int i = 0; i < 5; ++i) source.render(1.0f / 60.0f);
        CHECK(different(target.toImage(), endLine1) > 0);

        source.cleanup();
    }

    TEST_CASE("C3c Image source: the pinned clip keeps its renderer — even outside its time and across the loss of the GL context")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};
        QOpenGLContext ctx;
        QSurfaceFormat fmt;
        fmt.setVersion(3, 3);
        fmt.setProfile(QSurfaceFormat::CoreProfile);
        ctx.setFormat(fmt);
        QOffscreenSurface surface;
        bool good = ctx.create();
        if (good)
        {
            surface.setFormat(ctx.format());
            surface.create();
            good = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!good)
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);

        // Red 0–10 s, blue 60–70 s (far away: neither running nor prewarmed)
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), red, 0, 10000));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), blue, 60000, 70000));
        std::int64_t time = 0;
        ImageSource source{Clock([&time] { return time; })};
        const QSize size(64, 48);
        QOpenGLFramebufferObject target(size);
        source.setTarget(static_cast<int>(target.handle()));
        source.setComposition(k);
        source.initialize();
        source.resize(size);
        const auto center = [&] { return target.toImage().pixelColor(32, 24); };
        const QColor kRed(255, 0, 0), kGreen(0, 255, 0);

        source.render(0.016f);
        CHECK(source.pinApplied());
        CHECK(source.rendererCount() == 1);  // only red
        CHECK(source.pinnedRenderer() == nullptr);  // nothing pinned

        // --- pin blue: it gets a renderer although it is not its turn
        const int status = source.pinRevision();
        source.pinClip(1, 0);
        CHECK_FALSE(source.pinApplied());  // only with the next frame
        const int previous = source.computedFrames();
        source.render(0.016f);  // the clock is stopped — the request still computes once
        CHECK(source.computedFrames() == previous + 1);
        CHECK(source.pinApplied());
        CHECK(source.pinRevision() == status + 1);
        CHECK(source.rendererCount() == 2);
        CHECK(source.pinnedRendererViewOnly() != nullptr);
        MultiEffectVisualizer* const blueRenderer = source.pinnedRenderer();  // protected from now on
        REQUIRE(blueRenderer != nullptr);
        CHECK(center() == kRed);  // it is not mixed: its time has not come

        // as long as the interface is attached to it, every frame is computed (clock stopped)
        source.render(0.016f);
        source.render(0.016f);
        CHECK(source.computedFrames() == previous + 3);

        // --- change its chain (like Effect Chain) and jump to its position: green
        {
            ChainNode root;
            root.params = ListParams{};
            ChainNode fillNode;
            ClearParams cp;
            cp.color = 0x00FF00;
            fillNode.params = cp;
            root.children.push_back(std::move(fillNode));
            (void)blueRenderer->setChain(std::move(root));
        }
        source.clock().jumpTo(65000);
        source.render(0.016f);
        CHECK(center() == kGreen);
        CHECK(source.pinnedRenderer() == blueRenderer);

        // --- the GL context goes and comes back (window reparented): the same renderer,
        //     the same changed chain — the pointer of the interface stayed valid
        source.cleanup();
        CHECK(source.pinnedRenderer() == blueRenderer);  // parked, not deleted
        CHECK(blueRenderer->chain().children.size() == 1);
        source.initialize();
        source.resize(size);
        source.render(0.016f);
        CHECK(source.pinnedRenderer() == blueRenderer);
        CHECK(center() == kGreen);

        // --- edit the composition: blue is deleted. The renderer the interface
        //     is attached to stays alive until the interface releases it
        Composition without = k;
        without.channels[1].clips.clear();
        source.replaceComposition(without);
        source.render(0.016f);
        CHECK(source.pinnedRendererViewOnly() == nullptr);  // nothing is pinned any more
        CHECK(blueRenderer->chain().children.size() == 1);        // the object is still alive
        source.pinClip(-1, -1);
        source.releaseHold();
        source.render(0.016f);  // now it goes (on the render thread)
        CHECK(source.pinnedRenderer() == nullptr);

        // --- pin another clip while the interface is still attached to the first:
        //     the first stays valid until the second has been handed out
        source.replaceComposition(k);
        source.pinClip(1, 0);
        source.render(0.016f);
        MultiEffectVisualizer* const one = source.pinnedRenderer();
        REQUIRE(one != nullptr);
        source.clock().jumpTo(30000);  // neither red nor blue is running
        source.pinClip(0, 0);
        source.render(0.016f);  // Blue is no longer pinned and it is not its turn: parked
        CHECK(one->chain().children.size() == 1);  // lebt
        MultiEffectVisualizer* const two = source.pinnedRenderer();
        REQUIRE(two != nullptr);
        CHECK(two != one);
        source.render(0.016f);  // the old one is free and goes
        CHECK(source.pinnedRenderer() == two);

        source.cleanup();
    }

    TEST_CASE("C2a Image source in the render thread: the image of the composition arrives in the window")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blue = colorPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);

        VisualizerGLWindow window;
        QOpenGLContext context;
        context.setFormat(window.requestedFormat());
        if (!context.create())
        {
            MESSAGE("No GL context possible (headless?) — skipped");
            return;
        }
        QMutex renderMutex;
        VisualizerRenderThread thread(window, context, renderMutex);
        window.attachThread(&thread);
        context.moveToThread(&thread);
        thread.setPacing(RenderPacing::Unlimited, 60);
        thread.start();
        window.resize(160, 120);
        testwindow::placeWindow(window);
        window.show();

        QImage capture;
        int captures = 0;
        QObject::connect(&thread, &VisualizerRenderThread::frameCaptured, &app,
                         [&](const QImage& image) {
                             capture = image;
                             ++captures;
                         });
        const auto captureFrame = [&]() {
            const int previous = captures;
            thread.requestCapture();
            return wait([&] { return captures > previous; });
        };
        const auto center = [&]() {
            return capture.pixelColor(capture.width() / 2, capture.height() / 2);
        };

        GreenVisualizer chain;
        thread.setVisualizer(&chain, nullptr);
        if (!wait([&] { return chain.images >= 3; }))
        {
            MESSAGE("Window does not become visible (headless?) — skipped");
            thread.stopAndWait();
            window.attachThread(nullptr);
            return;
        }
        REQUIRE(captureFrame());
        CHECK(center() == QColor(0, 255, 0));  // Slot empty: the one visualizer

        // --- composition: red 0–60 s, above it blue from 30 s -------------------
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), red, 0, 60000));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), blue, 30000, 60000));
        auto source = std::make_unique<ImageSource>();
        ImageSource* q = source.get();
        q->setComposition(k);
        q->clock().start();
        thread.setImageSource(q, nullptr);
        REQUIRE(wait([&] {
            QMutexLocker support(&renderMutex);
            return q->computedFrames() >= 3;
        }));
        REQUIRE(captureFrame());
        CHECK(center() == QColor(255, 0, 0));
        {
            QMutexLocker support(&renderMutex);
            CHECK(q->mixedClips() == 1);
            CHECK(q->report().isEmpty());
        }

        // Jump from the GUI side, under the render mutex
        {
            QMutexLocker support(&renderMutex);
            q->clock().jumpTo(40000);
        }
        REQUIRE(wait([&] {
            QMutexLocker support(&renderMutex);
            return q->lastPositionMs() >= 40000;
        }));
        REQUIRE(captureFrame());
        CHECK(center() == QColor(0, 0, 255));

        // Change the window size: the image still fills the whole window
        window.resize(220, 140);
        REQUIRE(wait([&] { return chain.size.width() > 160 * window.devicePixelRatio(); }));
        REQUIRE(captureFrame());
        REQUIRE(captureFrame());  // certainly a frame AFTER the resize
        CHECK(capture.pixelColor(capture.width() - 3, capture.height() - 3) == QColor(0, 0, 255));
        CHECK(capture.pixelColor(2, 2) == QColor(0, 0, 255));

        // --- removing: the one visualizer computes again --------------------
        thread.setImageSource(nullptr, std::move(source));
        const int advance = chain.images;
        REQUIRE(wait([&] { return chain.images >= advance + 3; }));
        REQUIRE(captureFrame());
        CHECK(center() == QColor(0, 255, 0));

        thread.stopAndWait();
        window.attachThread(nullptr);
    }

    TEST_CASE("C2a AppConnection: switch a .lvcomp on and off through the facade")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString red = colorPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), red, 0, 60000));
        const QString file = dir.filePath(QStringLiteral("probe.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();

        QImage capture;
        int captures = 0;
        QObject::connect(&widget, &VisualizerWidget::frameCaptured, &app,
                         [&](const QImage& image) {
                             capture = image;
                             ++captures;
                         });
        const auto captureFrame = [&]() {
            const int previous = captures;
            widget.requestScreenshot();
            return wait([&] { return captures > previous; });
        };
        const auto center = [&]() {
            return capture.pixelColor(capture.width() / 2, capture.height() / 2);
        };
        if (!widget.hasVisualizer() || !captureFrame())
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        const QColor kRed(255, 0, 0);
        CHECK_FALSE(lumi::composer::isCompositionRunning(widget));
        IVisualizer* const chain = widget.visualizer();

        // no composition: nothing changes
        const QString nonsense = dir.filePath(QStringLiteral("unsinn.lvcomp"));
        {
            QFile f(nonsense);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{\"irgendwas\": 1}");
        }
        CHECK_FALSE(startComposition(widget, nonsense));
        CHECK_FALSE(isCompositionRunning(widget));

        // switch on: the composition delivers the image, the chain stays the host
        QStringList report;
        REQUIRE(startComposition(widget, file, &report));
        CHECK(report.isEmpty());
        CHECK(isCompositionRunning(widget));
        CHECK(widget.visualizer() == chain);
        REQUIRE(wait([&] {
            QMutexLocker support(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            return q != nullptr && q->computedFrames() >= 3;
        }));
        REQUIRE(captureFrame());
        CHECK(center() == kRed);
        {
            QMutexLocker support(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            REQUIRE(q != nullptr);
            CHECK(q->clock().running());  // C2a: the clock starts at once
        }

        // the measurement of the running composition is readable from outside
        CHECK(measurementOfComposition(widget).size() == 6);

        // opening once more replaces the running one
        REQUIRE(startComposition(widget, file));
        CHECK(isCompositionRunning(widget));

        // switch off: the chain delivers the image again
        closeComposition(widget);
        CHECK_FALSE(isCompositionRunning(widget));
        CHECK(widget.visualizer() == chain);
        REQUIRE(captureFrame());
        REQUIRE(captureFrame());  // certainly a frame AFTER the removal
        CHECK(center() != kRed);
        CHECK(measurementOfComposition(widget).isEmpty());
        closeComposition(widget);  // doing it twice does no harm

        // --- the app is quit with a composition running (finding S94): the
        //     summary gets into the log on quitting, nothing hangs. This test does not
        //     check the log itself — only that the path runs.
        REQUIRE(startComposition(widget, file));
        REQUIRE(wait([&] {
            QMutexLocker support(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            return q != nullptr && q->computedFrames() >= 3;
        }));
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
        QApplication::exec();  // triggers aboutToQuit
        CHECK(isCompositionRunning(widget));              // nobody has closed it
        CHECK(measurementOfComposition(widget).size() == 6);  // and it is still readable
    }

    TEST_CASE("C5b Image source: the position NOW — the mirrored state extrapolated")
    {
        // Finding in the listening test S98: the mirrored status is as old as the last frame; while
        // the render thread computed a long one, the audio got a stale position. No GL needed.
        ImageSource q;
        q.clock().jumpTo(1000);
        q.mirrorState();
        QThread::msleep(60);
        CHECK(q.statePositionNowMs() == 1000);  // the clock is stopped: nothing is extrapolated

        q.clock().start();
        q.mirrorState();
        QThread::msleep(150);  // nobody mirrors — as during a long frame
        CHECK(q.statePositionMs() < 1020);  // the status is old ...
        const std::int64_t now = q.statePositionNowMs();
        CHECK(now >= 1140);  // ... the position NOW is not
        CHECK(now < 1500);
        CHECK(std::llabs(now - q.clock().positionMs()) < 15);  // it agrees with the clock itself

        // at the end it stops; in the loop it continues from the front
        q.clock().setLengthMs(1200);
        q.mirrorState();
        QThread::msleep(150);
        CHECK(q.statePositionNowMs() == 1200);
        q.clock().setLoop(true);
        q.clock().jumpTo(1150);
        q.clock().start();
        q.mirrorState();
        QThread::msleep(150);
        const std::int64_t aroundPosition = q.statePositionNowMs();
        CHECK(aroundPosition >= 90);
        CHECK(aroundPosition < 400);

        // --- overlap in the loop (S99): both positions, extrapolated
        ImageSource r;
        r.clock().setLengthMs(10000);
        r.clock().setOverlapMs(2000);  // Cycle 8 s
        r.clock().setLoop(true);
        // the clock is stopped in the rear window: both positions as the clock names them
        r.clock().jumpTo(8500);
        r.mirrorState();
        CHECK(r.statePositionMs() == 500);
        CHECK(r.stateSecondPositionMs() == 8500);
        CHECK(r.stateOverlapMs() == 2000);
        CHECK(r.stateLengthMs() == 10000);
        CHECK(r.statePositionsNow().positionMs == 500);
        CHECK(r.statePositionsNow().secondMs == 8500);
        // it is running, nobody mirrors: both advance together
        r.clock().start();
        r.mirrorState();
        QThread::msleep(150);
        ImageSource::Positions both = r.statePositionsNow();
        CHECK(both.positionMs >= 640);
        CHECK(both.positionMs < 1000);
        CHECK(both.secondMs == both.positionMs + 8000);
        CHECK(std::llabs(both.positionMs - r.clock().positionMs()) < 15);
        // mirrored shortly before the wrap of the FIRST round, read afterwards: the end is there now
        r.clock().jumpTo(7950);
        r.mirrorState();
        CHECK(r.stateSecondPositionMs() == -1);  // first round: no end yet that plays into it
        QThread::msleep(150);
        both = r.statePositionsNow();
        CHECK(both.positionMs >= 90);
        CHECK(both.positionMs < 400);
        CHECK(both.secondMs == both.positionMs + 8000);
        // a jump into the front window: no second position
        r.clock().jumpTo(300);
        r.mirrorState();
        QThread::msleep(40);
        CHECK(r.statePositionsNow().secondMs == -1);
    }
}
