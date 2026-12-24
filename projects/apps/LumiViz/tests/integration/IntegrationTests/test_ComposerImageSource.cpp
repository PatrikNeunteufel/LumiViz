/**
 ****************************************************************************************
 * @file   test_ComposerBildquelle.cpp
 * @brief  Composer, Stufe C2a: die Komposition als Bildquelle der App
 *         (docs/ui/Composer_Konzept.md §5, §12.2 Naht R3)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 *  - Die Bildquelle allein (Offscreen-Kontext, eigenes Zielbild): die Stelle
 *    der Uhr bestimmt das Bild; steht die Uhr, steht das Bild; Audiodaten
 *    gehen an die Renderer der Clips, auch an neu dazugekommene; Aufraeumen
 *    und erneutes Anlegen behalten die Komposition.
 *  - Die Bildquelle im echten Render-Thread am echten Fenster: das Bild der
 *    Komposition kommt im Fenster an (Aufnahme ueber `requestCapture`), und
 *    nach dem Wegnehmen rechnet wieder der eine Visualizer.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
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

/// Preset-Datei, die das Bild einfarbig fuellt.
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

/// Preset-Datei mit eigenem Zustand: wandernde Balken und Feedback.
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
    k.art = ChannelKind::Visual;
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

/// Der „eine Visualizer" der App fuer den Thread-Test: fuellt das Fenster gruen.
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

        // Rot 0–1000 unten, Blau 500–1500 darueber, Balken 2000–4000
        Composition k;
        k.channels.push_back(visualChannel(QStringLiteral("CH1"), red, 0, 1000));
        k.channels.push_back(visualChannel(QStringLiteral("CH2"), blue, 500, 1500));
        k.channels.push_back(visualChannel(QStringLiteral("CH3"), beam, 2000, 4000));

        std::int64_t time = 0;  // die Wanduhr des Tests
        ImageSource source{Clock([&time] { return time; })};
        const QSize size(64, 48);
        QOpenGLFramebufferObject target(size);
        source.setTarget(static_cast<int>(target.handle()));
        source.setComposition(k);
        CHECK(source.clock().lengthMs() == 4000);
        CHECK_FALSE(source.clock().running());

        const float spectrum[4] = {0.1f, 0.2f, 0.3f, 0.4f};
        source.updateSpectrum(spectrum, 4);  // vor dem Anlegen: nur gemerkt
        CHECK(source.debugAudioPassed() == 0);

        source.initialize();
        source.resize(size);
        REQUIRE(source.isInitialized());
        const QColor kRed(255, 0, 0), kBlue(0, 0, 255), kBlack(0, 0, 0);

        // --- Stelle 0, Uhr steht: Rot; der neue Renderer bekommt das Gemerkte
        source.render(0.016f);
        CHECK(target.toImage().pixelColor(32, 24) == kRed);
        CHECK(source.mixedClips() == 1);
        CHECK(source.computedFrames() == 1);
        // Rot laeuft, Blau und Balken sind vorgewaermt (Vorlauf 2 s) — alle
        // drei bekommen das Gemerkte genau einmal
        CHECK(source.rendererCount() == 3);
        CHECK(source.debugAudioPassed() == 3);

        // steht die Uhr, wird nicht neu gerechnet — das Bild bleibt
        source.render(0.016f);
        source.render(0.016f);
        CHECK(source.computedFrames() == 1);
        CHECK(target.toImage().pixelColor(32, 24) == kRed);

        // --- Sprung bei stehender Uhr: einmal rechnen, dann wieder stehen ----
        source.clock().jumpTo(700);
        source.render(0.016f);
        CHECK(target.toImage().pixelColor(32, 24) == kBlue);  // Blau liegt ueber Rot
        CHECK(source.mixedClips() == 2);
        CHECK(source.lastPositionMs() == 700);
        source.render(0.016f);
        CHECK(source.computedFrames() == 2);

        // Audiodaten gehen an jeden vorhandenen Renderer
        const int previous = source.debugAudioPassed();
        source.updateSpectrum(spectrum, 4);
        CHECK(source.debugAudioPassed() == previous + source.rendererCount());

        // --- Luecke: schwarz --------------------------------------------------
        source.clock().jumpTo(1700);
        source.render(0.016f);
        CHECK(target.toImage().pixelColor(32, 24) == kBlack);
        CHECK(source.mixedClips() == 0);

        // --- laufende Uhr: jedes Bild wird gerechnet, das Visual bewegt sich --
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

        // --- Stopp: das Bild steht, auch ueber mehrere Bilder ----------------
        source.clock().stop();
        time += 500;
        source.render(0.1f);
        const QImage c = target.toImage();
        source.render(0.1f);
        CHECK(different(c, target.toImage()) == 0);
        CHECK(source.computedFrames() == computed);  // Stelle unveraendert: nichts gerechnet
        CHECK(different(b, c) == 0);

        // --- Ende der Komposition: die Uhr haelt, das Bild ist schwarz --------
        source.clock().start();
        time += 10000;
        source.render(0.1f);
        CHECK_FALSE(source.clock().running());
        CHECK(source.lastPositionMs() == 4000);
        CHECK(target.toImage().pixelColor(32, 24) == kBlack);

        // --- Groesse aendert sich bei stehender Uhr: einmal neu rechnen ------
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

        // --- Messung: zaehlt, was gerechnet wurde ------------------------------
        {
            const Measurement& m = source.measurement();
            CHECK(m.images == source.computedFrames());
            CHECK(m.drawn > m.images);  // stehende Bilder werden nur noch einmal gezeigt
            CHECK(m.rendererMax == 3);
            CHECK(m.computeSumMs > 0.0);
            CHECK(m.computeMaxMs >= m.computeMeanMs());
            CHECK(m.firstFrameMs > 0.0);
            CHECK(m.computeMaxMs >= m.firstFrameMs);
            CHECK(m.drawMaxMs >= m.drawMeanMs());
            // Grafikspeicher: entweder beide Werte oder keiner
            CHECK((m.memoryFreeBeforeKb >= 0) == (m.memoryFreeLowestKb >= 0));
            if (m.memoryFreeBeforeKb >= 0)
            {
                CHECK(m.memoryFreeLowestKb <= m.memoryFreeBeforeKb);
            }
            CHECK_FALSE(m.gpu.isEmpty());
            CHECK(m.size == large);  // die Groesse des letzten gerechneten Bilds
            const QStringList text = m.alsText();
            REQUIRE(text.size() == 6);
            CHECK(text[0].contains(QStringLiteral("%1 frames computed").arg(m.images)));
            for (const QString& row : text) MESSAGE(row.toStdString());
        }
        CHECK(Measurement{}.alsText().size() == 1);  // nichts gerechnet: eine Zeile

        // --- Anlauf je Clip: Rot beim Betreten, Blau und Balken vorgewaermt;
        //     nach den Spruengen kamen Renderer neu dazu — jeder steht einmal da
        {
            const QStringList startUp = source.startUpText();
            CHECK(startUp.size() >= 3);
            // im ersten Bild: erst die vorgewaermten, dann der laufende
            CHECK(startUp[0].contains(QStringLiteral("warmed up")));
            CHECK(startUp[0].contains(QStringLiteral("Blau.lvfx")));
            CHECK(startUp[1].contains(QStringLiteral("Balken.lvfx")));
            CHECK(startUp[2].contains(QStringLiteral("on entry")));
            CHECK(startUp[2].contains(QStringLiteral("Rot.lvfx")));
            for (const QString& row : startUp) MESSAGE(row.toStdString());
        }

        // --- Aufraeumen und erneut anlegen: die Komposition ist noch da ------
        const QStringList startUpBefore = source.startUpText();
        const int framesBefore = source.measurement().images;
        source.cleanup();
        CHECK_FALSE(source.isInitialized());
        CHECK(source.rendererCount() == 0);
        // Messung und Anlauf bleiben lesbar — so kommt die Zusammenfassung
        // auch ins Log, wenn die App mit laufender Komposition beendet wird
        CHECK(source.measurement().images == framesBefore);
        CHECK(source.startUpText() == startUpBefore);
        CHECK_FALSE(source.startUpText().isEmpty());
        source.initialize();
        source.resize(large);
        source.clock().jumpTo(700);
        source.render(0.016f);
        CHECK(target2.toImage().pixelColor(48, 36) == kBlue);

        // --- fehlende Datei: gemeldet, das Bild bleibt schwarz ----------------
        Composition missing;
        missing.channels.push_back(
            visualChannel(QStringLiteral("CH1"), dir.filePath(QStringLiteral("gibtsnicht.lvfx")), 0, 1000));
        source.setComposition(missing);
        CHECK(source.clock().positionMs() == 0);  // neue Komposition: angehalten am Anfang
        source.render(0.016f);
        CHECK(target2.toImage().pixelColor(48, 36) == kBlack);
        CHECK_FALSE(source.report().isEmpty());

        source.cleanup();
    }

    TEST_CASE("C2a Image source: when the clock stands still so do the clips — the karaoke layer keeps running")
    {
        // Befund Patrik S94 (Sichttest A4 / B7): der eingeblendete Songtext
        // blieb stehen, sobald die Komposition zu Ende war.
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

        // die Uhr laeuft bis 500 ms und haelt dort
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
        CHECK(source.computedFrames() == computed);  // ohne Ebene: nichts zu tun
        CHECK_FALSE(source.karaokeOverlaid());

        // Ebene an, Uhr steht weiter: jedes Bild wird neu gemischt, der Text
        // liegt darueber — und wechselt mit der Abspielstelle des Lieds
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

        MultiEffectVisualizer::notifyPlayPosition(14000);  // naechste Zeile
        for (int i = 0; i < 5; ++i) source.render(1.0f / 60.0f);
        CHECK(source.karaokeOverlaid());
        CHECK(different(target.toImage(), line1) > 0);  // der Text ist weitergelaufen

        // Ebene aus: der Text ist weg, und der Clip steht noch genau so da wie
        // beim Halt — er wurde in der Zwischenzeit nicht weitergerechnet
        MultiEffectVisualizer::setKaraokeLayer(false);
        source.render(1.0f / 60.0f);
        CHECK_FALSE(source.karaokeOverlaid());
        CHECK(different(target.toImage(), clipStopped) == 0);
        const int afterOff = source.computedFrames();
        source.render(1.0f / 60.0f);
        CHECK(source.computedFrames() == afterOff);  // wieder Ruhe

        // Ende der Komposition: schwarz, die Uhr haelt — der Text laeuft trotzdem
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

        // Rot 0–10 s, Blau 60–70 s (weit weg: weder laufend noch vorgewaermt)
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
        CHECK(source.rendererCount() == 1);  // nur Rot
        CHECK(source.pinnedRenderer() == nullptr);  // nichts festgehalten

        // --- Blau festhalten: er bekommt einen Renderer, obwohl er nicht dran ist
        const int status = source.pinRevision();
        source.pinClip(1, 0);
        CHECK_FALSE(source.pinApplied());  // erst mit dem naechsten Bild
        const int previous = source.computedFrames();
        source.render(0.016f);  // die Uhr steht — der Wunsch rechnet trotzdem einmal
        CHECK(source.computedFrames() == previous + 1);
        CHECK(source.pinApplied());
        CHECK(source.pinRevision() == status + 1);
        CHECK(source.rendererCount() == 2);
        CHECK(source.pinnedRendererViewOnly() != nullptr);
        MultiEffectVisualizer* const blueRenderer = source.pinnedRenderer();  // ab jetzt geschuetzt
        REQUIRE(blueRenderer != nullptr);
        CHECK(center() == kRed);  // gemischt wird er nicht: seine Zeit ist nicht da

        // solange die Oberflaeche an ihm haengt, wird jedes Bild gerechnet (Uhr steht)
        source.render(0.016f);
        source.render(0.016f);
        CHECK(source.computedFrames() == previous + 3);

        // --- seine Kette aendern (wie Effect Chain) und an seine Stelle springen: gruen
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

        // --- der GL-Kontext geht und kommt (Fenster umgehaengt): derselbe Renderer,
        //     dieselbe geaenderte Kette — der Zeiger der Oberflaeche blieb gueltig
        source.cleanup();
        CHECK(source.pinnedRenderer() == blueRenderer);  // geparkt, nicht geloescht
        CHECK(blueRenderer->chain().children.size() == 1);
        source.initialize();
        source.resize(size);
        source.render(0.016f);
        CHECK(source.pinnedRenderer() == blueRenderer);
        CHECK(center() == kGreen);

        // --- die Komposition bearbeiten: Blau wird geloescht. Der Renderer, an dem die
        //     Oberflaeche haengt, bleibt am Leben, bis sie ihn freigibt
        Composition without = k;
        without.channels[1].clips.clear();
        source.replaceComposition(without);
        source.render(0.016f);
        CHECK(source.pinnedRendererViewOnly() == nullptr);  // festgehalten ist nichts mehr
        CHECK(blueRenderer->chain().children.size() == 1);        // das Objekt lebt noch
        source.pinClip(-1, -1);
        source.releaseHold();
        source.render(0.016f);  // jetzt geht er (auf dem Render-Thread)
        CHECK(source.pinnedRenderer() == nullptr);

        // --- einen anderen Clip festhalten, waehrend die Oberflaeche noch am ersten haengt:
        //     der erste bleibt gueltig, bis der zweite herausgegeben ist
        source.replaceComposition(k);
        source.pinClip(1, 0);
        source.render(0.016f);
        MultiEffectVisualizer* const one = source.pinnedRenderer();
        REQUIRE(one != nullptr);
        source.clock().jumpTo(30000);  // weder Rot noch Blau laeuft
        source.pinClip(0, 0);
        source.render(0.016f);  // Blau ist nicht mehr festgehalten und nicht dran: geparkt
        CHECK(one->chain().children.size() == 1);  // lebt
        MultiEffectVisualizer* const two = source.pinnedRenderer();
        REQUIRE(two != nullptr);
        CHECK(two != one);
        source.render(0.016f);  // der alte ist frei und geht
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
        CHECK(center() == QColor(0, 255, 0));  // Platz leer: der eine Visualizer

        // --- Komposition: Rot 0–60 s, darueber Blau ab 30 s -------------------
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

        // Sprung von der GUI-Seite, unter dem Render-Mutex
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

        // Fenstergroesse aendern: das Bild fuellt weiter das ganze Fenster
        window.resize(220, 140);
        REQUIRE(wait([&] { return chain.size.width() > 160 * window.devicePixelRatio(); }));
        REQUIRE(captureFrame());
        REQUIRE(captureFrame());  // sicher ein Bild NACH dem Resize
        CHECK(capture.pixelColor(capture.width() - 3, capture.height() - 3) == QColor(0, 0, 255));
        CHECK(capture.pixelColor(2, 2) == QColor(0, 0, 255));

        // --- Wegnehmen: der eine Visualizer rechnet wieder --------------------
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

        // keine Komposition: nichts aendert sich
        const QString nonsense = dir.filePath(QStringLiteral("unsinn.lvcomp"));
        {
            QFile f(nonsense);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{\"irgendwas\": 1}");
        }
        CHECK_FALSE(startComposition(widget, nonsense));
        CHECK_FALSE(isCompositionRunning(widget));

        // einschalten: die Komposition liefert das Bild, die Kette bleibt der Host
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
            CHECK(q->clock().running());  // C2a: die Uhr startet sofort
        }

        // die Messung der laufenden Komposition ist von aussen lesbar
        CHECK(measurementOfComposition(widget).size() == 6);

        // noch einmal oeffnen ersetzt die laufende
        REQUIRE(startComposition(widget, file));
        CHECK(isCompositionRunning(widget));

        // ausschalten: die Kette liefert wieder das Bild
        closeComposition(widget);
        CHECK_FALSE(isCompositionRunning(widget));
        CHECK(widget.visualizer() == chain);
        REQUIRE(captureFrame());
        REQUIRE(captureFrame());  // sicher ein Bild NACH dem Wegnehmen
        CHECK(center() != kRed);
        CHECK(measurementOfComposition(widget).isEmpty());
        closeComposition(widget);  // zweimal schadet nicht

        // --- die App wird mit laufender Komposition beendet (Befund S94): die
        //     Zusammenfassung kommt beim Beenden ins Log, nichts haengt. Das
        //     Log selbst prueft dieser Test nicht — nur, dass der Weg laeuft.
        REQUIRE(startComposition(widget, file));
        REQUIRE(wait([&] {
            QMutexLocker support(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            return q != nullptr && q->computedFrames() >= 3;
        }));
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
        QApplication::exec();  // loest aboutToQuit aus
        CHECK(isCompositionRunning(widget));              // niemand hat sie geschlossen
        CHECK(measurementOfComposition(widget).size() == 6);  // und sie ist noch lesbar
    }

    TEST_CASE("C5b Image source: the position NOW — the mirrored state extrapolated")
    {
        // Befund im Hoertest S98: der gespiegelte Stand ist so alt wie das letzte Bild; rechnet
        // der Render-Thread ein langes, bekam der Ton eine veraltete Stelle. Kein GL noetig.
        ImageSource q;
        q.clock().jumpTo(1000);
        q.mirrorState();
        QThread::msleep(60);
        CHECK(q.statePositionNowMs() == 1000);  // die Uhr steht: nichts wird hochgerechnet

        q.clock().start();
        q.mirrorState();
        QThread::msleep(150);  // niemand spiegelt — wie waehrend eines langen Bildes
        CHECK(q.statePositionMs() < 1020);  // der Stand ist alt ...
        const std::int64_t now = q.statePositionNowMs();
        CHECK(now >= 1140);  // ... die Stelle JETZT nicht
        CHECK(now < 1500);
        CHECK(std::llabs(now - q.clock().positionMs()) < 15);  // sie stimmt mit der Uhr selbst

        // am Ende haelt sie; in der Schleife laeuft sie vorn weiter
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

        // --- Ueberlappung in der Schleife (S99): beide Stellen, hochgerechnet
        ImageSource r;
        r.clock().setLengthMs(10000);
        r.clock().setOverlapMs(2000);  // Umlauf 8 s
        r.clock().setLoop(true);
        // die Uhr steht im hinteren Fenster: beide Stellen, wie die Uhr sie nennt
        r.clock().jumpTo(8500);
        r.mirrorState();
        CHECK(r.statePositionMs() == 500);
        CHECK(r.stateSecondPositionMs() == 8500);
        CHECK(r.stateOverlapMs() == 2000);
        CHECK(r.stateLengthMs() == 10000);
        CHECK(r.statePositionsNow().positionMs == 500);
        CHECK(r.statePositionsNow().secondMs == 8500);
        // sie laeuft, niemand spiegelt: beide ruecken zusammen vor
        r.clock().start();
        r.mirrorState();
        QThread::msleep(150);
        ImageSource::Positions both = r.statePositionsNow();
        CHECK(both.positionMs >= 640);
        CHECK(both.positionMs < 1000);
        CHECK(both.secondMs == both.positionMs + 8000);
        CHECK(std::llabs(both.positionMs - r.clock().positionMs()) < 15);
        // kurz vor dem Umschlag der ERSTEN Runde gespiegelt, danach gelesen: das Ende ist jetzt da
        r.clock().jumpTo(7950);
        r.mirrorState();
        CHECK(r.stateSecondPositionMs() == -1);  // erste Runde: noch kein Ende, das hineinspielt
        QThread::msleep(150);
        both = r.statePositionsNow();
        CHECK(both.positionMs >= 90);
        CHECK(both.positionMs < 400);
        CHECK(both.secondMs == both.positionMs + 8000);
        // ein Sprung ins vordere Fenster: keine zweite Stelle
        r.clock().jumpTo(300);
        r.mirrorState();
        QThread::msleep(40);
        CHECK(r.statePositionsNow().secondMs == -1);
    }
}
