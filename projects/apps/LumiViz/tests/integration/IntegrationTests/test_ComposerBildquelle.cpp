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

#include "TestFenster.hpp"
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
QString farbPreset(const QTemporaryDir& dir, const QString& name, uint32_t farbe)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.color = farbe;
    clear.params = cp;
    root.children.push_back(std::move(clear));
    const QString pfad = dir.filePath(name);
    REQUIRE(saveChainToFile(root, pfad));
    return pfad;
}

/// Preset-Datei mit eigenem Zustand: wandernde Balken und Feedback.
QString balkenPreset(const QTemporaryDir& dir, const QString& name, uint32_t farbe)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = true;
    clear.params = cp;
    ChainNode balken;
    balken.params = DebugBarsParams{farbe, -2.5f};
    ChainNode blit;
    blit.params = BlitterFeedbackParams{};
    root.children = {clear, balken, blit};
    const QString pfad = dir.filePath(name);
    REQUIRE(saveChainToFile(root, pfad));
    return pfad;
}

Channel visualKanal(const QString& name, const QString& datei, std::int64_t start, std::int64_t ende)
{
    VisualClip c;
    c.file = datei;
    c.startMs = start;
    c.endMs = ende;
    Channel k;
    k.art = ChannelKind::Visual;
    k.name = name;
    k.clips = {c};
    return k;
}

int verschieden(const QImage& a, const QImage& b)
{
    if (a.size() != b.size()) return -1;
    int n = 0;
    for (int y = 0; y < a.height(); ++y)
        for (int x = 0; x < a.width(); ++x)
            if (a.pixel(x, y) != b.pixel(x, y)) ++n;
    return n;
}

bool warte(const std::function<bool()>& bedingung, int hoechstensMs = 8000)
{
    QElapsedTimer uhr;
    uhr.start();
    while (!bedingung())
    {
        if (uhr.elapsed() > hoechstensMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

/// Der „eine Visualizer" der App fuer den Thread-Test: fuellt das Fenster gruen.
struct GruenerVisualizer : IVisualizer
{
    std::atomic<bool> angelegt{false};
    std::atomic<int> bilder{0};
    QSize groesse;

    [[nodiscard]] QString visualizerId() const override { return QStringLiteral("gruen"); }
    [[nodiscard]] QString visualizerName() const override { return QStringLiteral("Gruen"); }
    [[nodiscard]] QString visualizerDescription() const override { return {}; }
    void initialize() override { angelegt = true; }
    void render(float) override
    {
        QOpenGLContext* k = QOpenGLContext::currentContext();
        QOpenGLFunctions* f = k->functions();
        f->glBindFramebuffer(GL_FRAMEBUFFER, k->defaultFramebufferObject());
        f->glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
        f->glClear(GL_COLOR_BUFFER_BIT);
        ++bilder;
    }
    void resize(const QSize& s) override { groesse = s; }
    void cleanup() override { angelegt = false; }
    [[nodiscard]] bool isInitialized() const override { return angelegt; }
};

}  // namespace

TEST_SUITE("ComposerBildquelle")
{
    TEST_CASE("C2a Bildquelle: die Stelle der Uhr bestimmt das Bild, steht die Uhr, steht das Bild")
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
        bool gut = ctx.create();
        if (gut)
        {
            surface.setFormat(ctx.format());
            surface.create();
            gut = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);
        const QString balken = balkenPreset(dir, QStringLiteral("Balken.lvfx"), 0xFFFFFF);

        // Rot 0–1000 unten, Blau 500–1500 darueber, Balken 2000–4000
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), rot, 0, 1000));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), blau, 500, 1500));
        k.channels.push_back(visualKanal(QStringLiteral("CH3"), balken, 2000, 4000));

        std::int64_t zeit = 0;  // die Wanduhr des Tests
        ImageSource quelle{Clock([&zeit] { return zeit; })};
        const QSize groesse(64, 48);
        QOpenGLFramebufferObject ziel(groesse);
        quelle.setTarget(static_cast<int>(ziel.handle()));
        quelle.setComposition(k);
        CHECK(quelle.clock().lengthMs() == 4000);
        CHECK_FALSE(quelle.clock().running());

        const float spektrum[4] = {0.1f, 0.2f, 0.3f, 0.4f};
        quelle.updateSpectrum(spektrum, 4);  // vor dem Anlegen: nur gemerkt
        CHECK(quelle.debugAudioPassed() == 0);

        quelle.initialize();
        quelle.resize(groesse);
        REQUIRE(quelle.isInitialized());
        const QColor kRot(255, 0, 0), kBlau(0, 0, 255), kSchwarz(0, 0, 0);

        // --- Stelle 0, Uhr steht: Rot; der neue Renderer bekommt das Gemerkte
        quelle.render(0.016f);
        CHECK(ziel.toImage().pixelColor(32, 24) == kRot);
        CHECK(quelle.mixedClips() == 1);
        CHECK(quelle.computedFrames() == 1);
        // Rot laeuft, Blau und Balken sind vorgewaermt (Vorlauf 2 s) — alle
        // drei bekommen das Gemerkte genau einmal
        CHECK(quelle.rendererCount() == 3);
        CHECK(quelle.debugAudioPassed() == 3);

        // steht die Uhr, wird nicht neu gerechnet — das Bild bleibt
        quelle.render(0.016f);
        quelle.render(0.016f);
        CHECK(quelle.computedFrames() == 1);
        CHECK(ziel.toImage().pixelColor(32, 24) == kRot);

        // --- Sprung bei stehender Uhr: einmal rechnen, dann wieder stehen ----
        quelle.clock().jumpTo(700);
        quelle.render(0.016f);
        CHECK(ziel.toImage().pixelColor(32, 24) == kBlau);  // Blau liegt ueber Rot
        CHECK(quelle.mixedClips() == 2);
        CHECK(quelle.lastPositionMs() == 700);
        quelle.render(0.016f);
        CHECK(quelle.computedFrames() == 2);

        // Audiodaten gehen an jeden vorhandenen Renderer
        const int vorher = quelle.debugAudioPassed();
        quelle.updateSpectrum(spektrum, 4);
        CHECK(quelle.debugAudioPassed() == vorher + quelle.rendererCount());

        // --- Luecke: schwarz --------------------------------------------------
        quelle.clock().jumpTo(1700);
        quelle.render(0.016f);
        CHECK(ziel.toImage().pixelColor(32, 24) == kSchwarz);
        CHECK(quelle.mixedClips() == 0);

        // --- laufende Uhr: jedes Bild wird gerechnet, das Visual bewegt sich --
        quelle.clock().jumpTo(2000);
        quelle.clock().start();
        CHECK(quelle.clock().running());
        zeit += 100;
        quelle.render(0.1f);
        const QImage a = ziel.toImage();
        zeit += 100;
        quelle.render(0.1f);
        const QImage b = ziel.toImage();
        CHECK(quelle.lastPositionMs() == 2200);
        CHECK(verschieden(a, b) > 0);
        const int gerechnet = quelle.computedFrames();

        // --- Stopp: das Bild steht, auch ueber mehrere Bilder ----------------
        quelle.clock().stop();
        zeit += 500;
        quelle.render(0.1f);
        const QImage c = ziel.toImage();
        quelle.render(0.1f);
        CHECK(verschieden(c, ziel.toImage()) == 0);
        CHECK(quelle.computedFrames() == gerechnet);  // Stelle unveraendert: nichts gerechnet
        CHECK(verschieden(b, c) == 0);

        // --- Ende der Komposition: die Uhr haelt, das Bild ist schwarz --------
        quelle.clock().start();
        zeit += 10000;
        quelle.render(0.1f);
        CHECK_FALSE(quelle.clock().running());
        CHECK(quelle.lastPositionMs() == 4000);
        CHECK(ziel.toImage().pixelColor(32, 24) == kSchwarz);

        // --- Groesse aendert sich bei stehender Uhr: einmal neu rechnen ------
        quelle.clock().jumpTo(200);
        quelle.render(0.016f);
        const int vorGroesse = quelle.computedFrames();
        const QSize gross(96, 72);
        QOpenGLFramebufferObject ziel2(gross);
        quelle.setTarget(static_cast<int>(ziel2.handle()));
        quelle.resize(gross);
        quelle.render(0.016f);
        CHECK(quelle.computedFrames() == vorGroesse + 1);
        CHECK(ziel2.toImage().pixelColor(90, 66) == kRot);

        // --- Messung: zaehlt, was gerechnet wurde ------------------------------
        {
            const Measurement& m = quelle.measurement();
            CHECK(m.images == quelle.computedFrames());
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
            CHECK(m.size == gross);  // die Groesse des letzten gerechneten Bilds
            const QStringList text = m.alsText();
            REQUIRE(text.size() == 6);
            CHECK(text[0].contains(QStringLiteral("%1 frames computed").arg(m.images)));
            for (const QString& zeile : text) MESSAGE(zeile.toStdString());
        }
        CHECK(Measurement{}.alsText().size() == 1);  // nichts gerechnet: eine Zeile

        // --- Anlauf je Clip: Rot beim Betreten, Blau und Balken vorgewaermt;
        //     nach den Spruengen kamen Renderer neu dazu — jeder steht einmal da
        {
            const QStringList anlauf = quelle.startUpText();
            CHECK(anlauf.size() >= 3);
            // im ersten Bild: erst die vorgewaermten, dann der laufende
            CHECK(anlauf[0].contains(QStringLiteral("warmed up")));
            CHECK(anlauf[0].contains(QStringLiteral("Blau.lvfx")));
            CHECK(anlauf[1].contains(QStringLiteral("Balken.lvfx")));
            CHECK(anlauf[2].contains(QStringLiteral("on entry")));
            CHECK(anlauf[2].contains(QStringLiteral("Rot.lvfx")));
            for (const QString& zeile : anlauf) MESSAGE(zeile.toStdString());
        }

        // --- Aufraeumen und erneut anlegen: die Komposition ist noch da ------
        const QStringList anlaufVorher = quelle.startUpText();
        const int bilderVorher = quelle.measurement().images;
        quelle.cleanup();
        CHECK_FALSE(quelle.isInitialized());
        CHECK(quelle.rendererCount() == 0);
        // Messung und Anlauf bleiben lesbar — so kommt die Zusammenfassung
        // auch ins Log, wenn die App mit laufender Komposition beendet wird
        CHECK(quelle.measurement().images == bilderVorher);
        CHECK(quelle.startUpText() == anlaufVorher);
        CHECK_FALSE(quelle.startUpText().isEmpty());
        quelle.initialize();
        quelle.resize(gross);
        quelle.clock().jumpTo(700);
        quelle.render(0.016f);
        CHECK(ziel2.toImage().pixelColor(48, 36) == kBlau);

        // --- fehlende Datei: gemeldet, das Bild bleibt schwarz ----------------
        Composition fehlt;
        fehlt.channels.push_back(
            visualKanal(QStringLiteral("CH1"), dir.filePath(QStringLiteral("gibtsnicht.lvfx")), 0, 1000));
        quelle.setComposition(fehlt);
        CHECK(quelle.clock().positionMs() == 0);  // neue Komposition: angehalten am Anfang
        quelle.render(0.016f);
        CHECK(ziel2.toImage().pixelColor(48, 36) == kSchwarz);
        CHECK_FALSE(quelle.report().isEmpty());

        quelle.cleanup();
    }

    TEST_CASE("C2a Bildquelle: steht die Uhr, stehen die Clips — die Karaoke-Ebene laeuft weiter")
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
        bool gut = ctx.create();
        if (gut)
        {
            surface.setFormat(ctx.format());
            surface.create();
            gut = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        struct KaraokeZurueck
        {
            ~KaraokeZurueck()
            {
                MultiEffectVisualizer::setKaraokeEbene(false);
                MultiEffectVisualizer::setSongtext(lumi::multieffect::lyrics::Songtext{});
                MultiEffectVisualizer::notifyPlayPosition(0);
            }
        } zurueck;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString balken = balkenPreset(dir, QStringLiteral("Balken.lvfx"), 0xFFFFFF);
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), balken, 0, 2000));

        std::int64_t zeit = 0;
        ImageSource quelle{Clock([&zeit] { return zeit; })};
        const QSize groesse(256, 128);
        QOpenGLFramebufferObject ziel(groesse);
        quelle.setTarget(static_cast<int>(ziel.handle()));
        quelle.setComposition(k);
        quelle.initialize();
        quelle.resize(groesse);

        // die Uhr laeuft bis 500 ms und haelt dort
        MultiEffectVisualizer::setKaraokeEbene(false);
        quelle.clock().start();
        for (int i = 0; i < 5; ++i)
        {
            zeit += 100;
            quelle.render(0.1f);
        }
        quelle.clock().stop();
        quelle.render(0.1f);
        const QImage clipSteht = ziel.toImage();
        const int gerechnet = quelle.computedFrames();
        quelle.render(0.1f);
        CHECK(quelle.computedFrames() == gerechnet);  // ohne Ebene: nichts zu tun
        CHECK_FALSE(quelle.karaokeOverlaid());

        // Ebene an, Uhr steht weiter: jedes Bild wird neu gemischt, der Text
        // liegt darueber — und wechselt mit der Abspielstelle des Lieds
        MultiEffectVisualizer::notifyPlayState(false);
        MultiEffectVisualizer::setSongtextTitelVersatz(0);
        MultiEffectVisualizer::setSongtext(
            lumi::multieffect::lyrics::leseLrc("[00:10.00]MMMM MMMM\n[00:13.00]IIII\n"));
        MultiEffectVisualizer::setKaraokeEbene(true);
        MultiEffectVisualizer::notifyPlayPosition(11000);
        for (int i = 0; i < 5; ++i) quelle.render(1.0f / 60.0f);
        CHECK(quelle.computedFrames() == gerechnet + 5);
        CHECK(quelle.karaokeOverlaid());
        const QImage zeile1 = ziel.toImage();
        CHECK(verschieden(zeile1, clipSteht) > 0);

        MultiEffectVisualizer::notifyPlayPosition(14000);  // naechste Zeile
        for (int i = 0; i < 5; ++i) quelle.render(1.0f / 60.0f);
        CHECK(quelle.karaokeOverlaid());
        CHECK(verschieden(ziel.toImage(), zeile1) > 0);  // der Text ist weitergelaufen

        // Ebene aus: der Text ist weg, und der Clip steht noch genau so da wie
        // beim Halt — er wurde in der Zwischenzeit nicht weitergerechnet
        MultiEffectVisualizer::setKaraokeEbene(false);
        quelle.render(1.0f / 60.0f);
        CHECK_FALSE(quelle.karaokeOverlaid());
        CHECK(verschieden(ziel.toImage(), clipSteht) == 0);
        const int nachAus = quelle.computedFrames();
        quelle.render(1.0f / 60.0f);
        CHECK(quelle.computedFrames() == nachAus);  // wieder Ruhe

        // Ende der Komposition: schwarz, die Uhr haelt — der Text laeuft trotzdem
        MultiEffectVisualizer::setKaraokeEbene(true);
        quelle.clock().start();
        zeit += 10000;
        quelle.render(0.1f);
        CHECK_FALSE(quelle.clock().running());
        CHECK(quelle.mixedClips() == 0);
        MultiEffectVisualizer::notifyPlayPosition(11000);
        for (int i = 0; i < 5; ++i) quelle.render(1.0f / 60.0f);
        CHECK(quelle.karaokeOverlaid());
        const QImage endeZeile1 = ziel.toImage();
        MultiEffectVisualizer::notifyPlayPosition(14000);
        for (int i = 0; i < 5; ++i) quelle.render(1.0f / 60.0f);
        CHECK(verschieden(ziel.toImage(), endeZeile1) > 0);

        quelle.cleanup();
    }

    TEST_CASE("C3c Bildquelle: der festgehaltene Clip behaelt seinen Renderer — auch ausserhalb seiner Zeit und ueber den Verlust des GL-Kontexts")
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
        bool gut = ctx.create();
        if (gut)
        {
            surface.setFormat(ctx.format());
            surface.create();
            gut = surface.isValid() && ctx.makeCurrent(&surface);
        }
        if (!gut)
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);

        // Rot 0–10 s, Blau 60–70 s (weit weg: weder laufend noch vorgewaermt)
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), rot, 0, 10000));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), blau, 60000, 70000));
        std::int64_t zeit = 0;
        ImageSource quelle{Clock([&zeit] { return zeit; })};
        const QSize groesse(64, 48);
        QOpenGLFramebufferObject ziel(groesse);
        quelle.setTarget(static_cast<int>(ziel.handle()));
        quelle.setComposition(k);
        quelle.initialize();
        quelle.resize(groesse);
        const auto mitte = [&] { return ziel.toImage().pixelColor(32, 24); };
        const QColor kRot(255, 0, 0), kGruen(0, 255, 0);

        quelle.render(0.016f);
        CHECK(quelle.pinApplied());
        CHECK(quelle.rendererCount() == 1);  // nur Rot
        CHECK(quelle.pinnedRenderer() == nullptr);  // nichts festgehalten

        // --- Blau festhalten: er bekommt einen Renderer, obwohl er nicht dran ist
        const int stand = quelle.pinRevision();
        quelle.pinClip(1, 0);
        CHECK_FALSE(quelle.pinApplied());  // erst mit dem naechsten Bild
        const int vorher = quelle.computedFrames();
        quelle.render(0.016f);  // die Uhr steht — der Wunsch rechnet trotzdem einmal
        CHECK(quelle.computedFrames() == vorher + 1);
        CHECK(quelle.pinApplied());
        CHECK(quelle.pinRevision() == stand + 1);
        CHECK(quelle.rendererCount() == 2);
        CHECK(quelle.pinnedRendererViewOnly() != nullptr);
        MultiEffectVisualizer* const blauer = quelle.pinnedRenderer();  // ab jetzt geschuetzt
        REQUIRE(blauer != nullptr);
        CHECK(mitte() == kRot);  // gemischt wird er nicht: seine Zeit ist nicht da

        // solange die Oberflaeche an ihm haengt, wird jedes Bild gerechnet (Uhr steht)
        quelle.render(0.016f);
        quelle.render(0.016f);
        CHECK(quelle.computedFrames() == vorher + 3);

        // --- seine Kette aendern (wie Effect Chain) und an seine Stelle springen: gruen
        {
            ChainNode wurzel;
            wurzel.params = ListParams{};
            ChainNode fuellen;
            ClearParams cp;
            cp.color = 0x00FF00;
            fuellen.params = cp;
            wurzel.children.push_back(std::move(fuellen));
            (void)blauer->setChain(std::move(wurzel));
        }
        quelle.clock().jumpTo(65000);
        quelle.render(0.016f);
        CHECK(mitte() == kGruen);
        CHECK(quelle.pinnedRenderer() == blauer);

        // --- der GL-Kontext geht und kommt (Fenster umgehaengt): derselbe Renderer,
        //     dieselbe geaenderte Kette — der Zeiger der Oberflaeche blieb gueltig
        quelle.cleanup();
        CHECK(quelle.pinnedRenderer() == blauer);  // geparkt, nicht geloescht
        CHECK(blauer->chain().children.size() == 1);
        quelle.initialize();
        quelle.resize(groesse);
        quelle.render(0.016f);
        CHECK(quelle.pinnedRenderer() == blauer);
        CHECK(mitte() == kGruen);

        // --- die Komposition bearbeiten: Blau wird geloescht. Der Renderer, an dem die
        //     Oberflaeche haengt, bleibt am Leben, bis sie ihn freigibt
        Composition ohne = k;
        ohne.channels[1].clips.clear();
        quelle.replaceComposition(ohne);
        quelle.render(0.016f);
        CHECK(quelle.pinnedRendererViewOnly() == nullptr);  // festgehalten ist nichts mehr
        CHECK(blauer->chain().children.size() == 1);        // das Objekt lebt noch
        quelle.pinClip(-1, -1);
        quelle.releaseHold();
        quelle.render(0.016f);  // jetzt geht er (auf dem Render-Thread)
        CHECK(quelle.pinnedRenderer() == nullptr);

        // --- einen anderen Clip festhalten, waehrend die Oberflaeche noch am ersten haengt:
        //     der erste bleibt gueltig, bis der zweite herausgegeben ist
        quelle.replaceComposition(k);
        quelle.pinClip(1, 0);
        quelle.render(0.016f);
        MultiEffectVisualizer* const eins = quelle.pinnedRenderer();
        REQUIRE(eins != nullptr);
        quelle.clock().jumpTo(30000);  // weder Rot noch Blau laeuft
        quelle.pinClip(0, 0);
        quelle.render(0.016f);  // Blau ist nicht mehr festgehalten und nicht dran: geparkt
        CHECK(eins->chain().children.size() == 1);  // lebt
        MultiEffectVisualizer* const zwei = quelle.pinnedRenderer();
        REQUIRE(zwei != nullptr);
        CHECK(zwei != eins);
        quelle.render(0.016f);  // der alte ist frei und geht
        CHECK(quelle.pinnedRenderer() == zwei);

        quelle.cleanup();
    }

    TEST_CASE("C2a Bildquelle im Render-Thread: das Bild der Komposition kommt im Fenster an")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QGuiApplication app{argc, argv};

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        const QString blau = farbPreset(dir, QStringLiteral("Blau.lvfx"), 0x0000FF);

        VisualizerGLWindow fenster;
        QOpenGLContext kontext;
        kontext.setFormat(fenster.requestedFormat());
        if (!kontext.create())
        {
            MESSAGE("Kein GL-Kontext moeglich (Headless?) — uebersprungen");
            return;
        }
        QMutex renderMutex;
        VisualizerRenderThread faden(fenster, kontext, renderMutex);
        fenster.attachThread(&faden);
        kontext.moveToThread(&faden);
        faden.setPacing(RenderPacing::Unlimited, 60);
        faden.start();
        fenster.resize(160, 120);
        testfenster::platziere(fenster);
        fenster.show();

        QImage aufnahme;
        int aufnahmen = 0;
        QObject::connect(&faden, &VisualizerRenderThread::frameCaptured, &app,
                         [&](const QImage& bild) {
                             aufnahme = bild;
                             ++aufnahmen;
                         });
        const auto nimmAuf = [&]() {
            const int vorher = aufnahmen;
            faden.requestCapture();
            return warte([&] { return aufnahmen > vorher; });
        };
        const auto mitte = [&]() {
            return aufnahme.pixelColor(aufnahme.width() / 2, aufnahme.height() / 2);
        };

        GruenerVisualizer kette;
        faden.setVisualizer(&kette, nullptr);
        if (!warte([&] { return kette.bilder >= 3; }))
        {
            MESSAGE("Fenster wird nicht sichtbar (Headless?) — uebersprungen");
            faden.stopAndWait();
            fenster.attachThread(nullptr);
            return;
        }
        REQUIRE(nimmAuf());
        CHECK(mitte() == QColor(0, 255, 0));  // Platz leer: der eine Visualizer

        // --- Komposition: Rot 0–60 s, darueber Blau ab 30 s -------------------
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), rot, 0, 60000));
        k.channels.push_back(visualKanal(QStringLiteral("CH2"), blau, 30000, 60000));
        auto quelle = std::make_unique<ImageSource>();
        ImageSource* q = quelle.get();
        q->setComposition(k);
        q->clock().start();
        faden.setImageSource(q, nullptr);
        REQUIRE(warte([&] {
            QMutexLocker halt(&renderMutex);
            return q->computedFrames() >= 3;
        }));
        REQUIRE(nimmAuf());
        CHECK(mitte() == QColor(255, 0, 0));
        {
            QMutexLocker halt(&renderMutex);
            CHECK(q->mixedClips() == 1);
            CHECK(q->report().isEmpty());
        }

        // Sprung von der GUI-Seite, unter dem Render-Mutex
        {
            QMutexLocker halt(&renderMutex);
            q->clock().jumpTo(40000);
        }
        REQUIRE(warte([&] {
            QMutexLocker halt(&renderMutex);
            return q->lastPositionMs() >= 40000;
        }));
        REQUIRE(nimmAuf());
        CHECK(mitte() == QColor(0, 0, 255));

        // Fenstergroesse aendern: das Bild fuellt weiter das ganze Fenster
        fenster.resize(220, 140);
        REQUIRE(warte([&] { return kette.groesse.width() > 160 * fenster.devicePixelRatio(); }));
        REQUIRE(nimmAuf());
        REQUIRE(nimmAuf());  // sicher ein Bild NACH dem Resize
        CHECK(aufnahme.pixelColor(aufnahme.width() - 3, aufnahme.height() - 3) == QColor(0, 0, 255));
        CHECK(aufnahme.pixelColor(2, 2) == QColor(0, 0, 255));

        // --- Wegnehmen: der eine Visualizer rechnet wieder --------------------
        faden.setImageSource(nullptr, std::move(quelle));
        const int weiter = kette.bilder;
        REQUIRE(warte([&] { return kette.bilder >= weiter + 3; }));
        REQUIRE(nimmAuf());
        CHECK(mitte() == QColor(0, 255, 0));

        faden.stopAndWait();
        fenster.attachThread(nullptr);
    }

    TEST_CASE("C2a AppAnbindung: eine .lvcomp ueber die Fassade ein- und ausschalten")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const QString rot = farbPreset(dir, QStringLiteral("Rot.lvfx"), 0xFF0000);
        Composition k;
        k.channels.push_back(visualKanal(QStringLiteral("CH1"), rot, 0, 60000));
        const QString datei = dir.filePath(QStringLiteral("probe.lvcomp"));
        REQUIRE(saveComposition(k, datei));

        ServiceContainer dienste;
        VisualizerWidget widget(dienste);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testfenster::platziere(widget);
        widget.show();

        QImage aufnahme;
        int aufnahmen = 0;
        QObject::connect(&widget, &VisualizerWidget::frameCaptured, &app,
                         [&](const QImage& bild) {
                             aufnahme = bild;
                             ++aufnahmen;
                         });
        const auto nimmAuf = [&]() {
            const int vorher = aufnahmen;
            widget.requestScreenshot();
            return warte([&] { return aufnahmen > vorher; });
        };
        const auto mitte = [&]() {
            return aufnahme.pixelColor(aufnahme.width() / 2, aufnahme.height() / 2);
        };
        if (!widget.hasVisualizer() || !nimmAuf())
        {
            MESSAGE("Kein Visualizer oder kein sichtbares Fenster (Headless?) — uebersprungen");
            return;
        }
        const QColor kRot(255, 0, 0);
        CHECK_FALSE(lumi::composer::isCompositionRunning(widget));
        IVisualizer* const kette = widget.visualizer();

        // keine Komposition: nichts aendert sich
        const QString unsinn = dir.filePath(QStringLiteral("unsinn.lvcomp"));
        {
            QFile f(unsinn);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write("{\"irgendwas\": 1}");
        }
        CHECK_FALSE(startComposition(widget, unsinn));
        CHECK_FALSE(isCompositionRunning(widget));

        // einschalten: die Komposition liefert das Bild, die Kette bleibt der Host
        QStringList bericht;
        REQUIRE(startComposition(widget, datei, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(isCompositionRunning(widget));
        CHECK(widget.visualizer() == kette);
        REQUIRE(warte([&] {
            QMutexLocker halt(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            return q != nullptr && q->computedFrames() >= 3;
        }));
        REQUIRE(nimmAuf());
        CHECK(mitte() == kRot);
        {
            QMutexLocker halt(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            REQUIRE(q != nullptr);
            CHECK(q->clock().running());  // C2a: die Uhr startet sofort
        }

        // die Messung der laufenden Komposition ist von aussen lesbar
        CHECK(measurementOfComposition(widget).size() == 6);

        // noch einmal oeffnen ersetzt die laufende
        REQUIRE(startComposition(widget, datei));
        CHECK(isCompositionRunning(widget));

        // ausschalten: die Kette liefert wieder das Bild
        closeComposition(widget);
        CHECK_FALSE(isCompositionRunning(widget));
        CHECK(widget.visualizer() == kette);
        REQUIRE(nimmAuf());
        REQUIRE(nimmAuf());  // sicher ein Bild NACH dem Wegnehmen
        CHECK(mitte() != kRot);
        CHECK(measurementOfComposition(widget).isEmpty());
        closeComposition(widget);  // zweimal schadet nicht

        // --- die App wird mit laufender Komposition beendet (Befund S94): die
        //     Zusammenfassung kommt beim Beenden ins Log, nichts haengt. Das
        //     Log selbst prueft dieser Test nicht — nur, dass der Weg laeuft.
        REQUIRE(startComposition(widget, datei));
        REQUIRE(warte([&] {
            QMutexLocker halt(&widget.renderMutex());
            auto* q = dynamic_cast<ImageSource*>(widget.imageSource());
            return q != nullptr && q->computedFrames() >= 3;
        }));
        QTimer::singleShot(0, &app, &QCoreApplication::quit);
        QApplication::exec();  // loest aboutToQuit aus
        CHECK(isCompositionRunning(widget));              // niemand hat sie geschlossen
        CHECK(measurementOfComposition(widget).size() == 6);  // und sie ist noch lesbar
    }

    TEST_CASE("C5b Bildquelle: die Stelle JETZT — der gespiegelte Stand, hochgerechnet")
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
        const std::int64_t jetzt = q.statePositionNowMs();
        CHECK(jetzt >= 1140);  // ... die Stelle JETZT nicht
        CHECK(jetzt < 1500);
        CHECK(std::llabs(jetzt - q.clock().positionMs()) < 15);  // sie stimmt mit der Uhr selbst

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
        const std::int64_t rund = q.statePositionNowMs();
        CHECK(rund >= 90);
        CHECK(rund < 400);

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
        ImageSource::Positions beide = r.statePositionsNow();
        CHECK(beide.positionMs >= 640);
        CHECK(beide.positionMs < 1000);
        CHECK(beide.secondMs == beide.positionMs + 8000);
        CHECK(std::llabs(beide.positionMs - r.clock().positionMs()) < 15);
        // kurz vor dem Umschlag der ERSTEN Runde gespiegelt, danach gelesen: das Ende ist jetzt da
        r.clock().jumpTo(7950);
        r.mirrorState();
        CHECK(r.stateSecondPositionMs() == -1);  // erste Runde: noch kein Ende, das hineinspielt
        QThread::msleep(150);
        beide = r.statePositionsNow();
        CHECK(beide.positionMs >= 90);
        CHECK(beide.positionMs < 400);
        CHECK(beide.secondMs == beide.positionMs + 8000);
        // ein Sprung ins vordere Fenster: keine zweite Stelle
        r.clock().jumpTo(300);
        r.mirrorState();
        QThread::msleep(40);
        CHECK(r.statePositionsNow().secondMs == -1);
    }
}
