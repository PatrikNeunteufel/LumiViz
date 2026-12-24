/**
 ****************************************************************************************
 * @file   test_ComposerNahtR3.cpp
 * @brief  Composer, Stufe C2a: die Composer-Naht R3 im Render-Thread — eine
 *         Bildquelle neben dem einen Visualizer (docs/ui/Composer_Konzept.md §12.2)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Der Vergleichslauf und die uebrigen Unit-Tests beruehren den Render-Thread
 * nicht — dieser Test ist der Beleg fuer R3. Er faehrt den echten Thread an
 * einem echten Fenster, mit zaehlenden Visualizern ohne eigenes GL:
 *  - Platz leer („Composer aus"): der eine Visualizer wird angelegt, bekommt
 *    Audiodaten und rechnet jedes Bild.
 *  - Platz besetzt: die Bildquelle rechnet, der Visualizer ruht, beide bekommen
 *    Audiodaten und Groesse.
 *  - Wegnehmen: die Bildquelle wird auf dem Render-Thread aufgeraeumt und
 *    geloescht, der Visualizer rechnet weiter.
 *  - Herunterfahren mit besetztem Platz: beide werden aufgeraeumt.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestWindow.hpp"
#include "UI/widgets/VisualizerRenderThread.hpp"
#include "visualizers/IVisualizer.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMutex>
#include <QOpenGLContext>
#include <QThread>

#include <atomic>
#include <functional>
#include <memory>

namespace
{

std::atomic<int> g_deleted{0};
std::atomic<int> g_cleanedUpBeforeDelete{0};
std::atomic<QThread*> g_deleteThread{nullptr};

/// Visualizer ohne eigenes GL: zaehlt, was der Render-Thread mit ihm tut.
struct Counter : IVisualizer
{
    std::atomic<bool> created{false};
    std::atomic<int> creates{0};
    std::atomic<int> images{0};
    std::atomic<int> sizes{0};
    std::atomic<int> cleanUps{0};
    std::atomic<int> spectra{0};
    std::atomic<QThread*> createThread{nullptr};
    bool reportDelete = false;

    ~Counter() override
    {
        if (!reportDelete) return;
        g_cleanedUpBeforeDelete = cleanUps.load();
        g_deleteThread = QThread::currentThread();
        ++g_deleted;
    }

    [[nodiscard]] QString visualizerId() const override { return QStringLiteral("zaehler"); }
    [[nodiscard]] QString visualizerName() const override { return QStringLiteral("Zaehler"); }
    [[nodiscard]] QString visualizerDescription() const override { return {}; }

    void initialize() override
    {
        createThread = QThread::currentThread();
        ++creates;
        created = true;
    }
    void render(float) override { ++images; }
    void resize(const QSize&) override { ++sizes; }
    void cleanup() override
    {
        ++cleanUps;
        created = false;
    }
    [[nodiscard]] bool isInitialized() const override { return created; }
    void updateSpectrum(const float*, int) override { ++spectra; }
};

/// Warten, bis die Bedingung gilt — die Ereignisschleife laeuft dabei weiter
/// (das Fenster braucht sie fuer Expose und Resize).
bool wait(const std::function<bool()>& condition, int maxMs = 5000)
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

}  // namespace

TEST_CASE("Composer R3: image source in the render thread — empty as always; occupied the source computes")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QGuiApplication app{argc, argv};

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

    Counter chain;
    thread.setVisualizer(&chain, nullptr);
    if (!wait([&] { return chain.images >= 3; }))
    {
        MESSAGE("Window does not become visible (headless?) — skipped");
        thread.stopAndWait();
        window.attachThread(nullptr);
        return;
    }

    const float spectrum[4] = {0.1f, 0.2f, 0.3f, 0.4f};

    SUBCASE("Procedure")
    {
        // --- Platz leer: der eine Visualizer wie immer -----------------------
        CHECK(chain.creates == 1);
        CHECK(chain.createThread.load() == &thread);
        CHECK(chain.cleanUps == 0);
        thread.updateAudio(spectrum, 4, nullptr, 0);
        CHECK(wait([&] { return chain.spectra == 1; }));
        // ein Snapshot wird genau einmal gereicht, nicht je Bild
        const int framesBefore = chain.images;
        CHECK(wait([&] { return chain.images >= framesBefore + 5; }));
        CHECK(chain.spectra == 1);

        // --- Platz besetzt: die Bildquelle rechnet, die Kette ruht -----------
        auto source = std::make_unique<Counter>();
        source->reportDelete = true;
        Counter* q = source.get();
        thread.setImageSource(q, nullptr);
        REQUIRE(wait([&] { return q->images >= 1; }));
        CHECK(q->creates == 1);
        CHECK(q->createThread.load() == &thread);
        CHECK(q->sizes >= 1);  // bekommt beim Anlegen die Fenstergroesse

        const int chainBefore = chain.images;
        const int sourceBefore = q->images;
        CHECK(wait([&] { return q->images >= sourceBefore + 5; }));
        CHECK(chain.images == chainBefore);
        CHECK(chain.cleanUps == 0);  // bleibt angelegt

        // Audiodaten an beide
        thread.updateAudio(spectrum, 4, nullptr, 0);
        CHECK(wait([&] { return q->spectra == 1 && chain.spectra == 2; }));

        // Groesse an beide
        const int chainResizes = chain.sizes;
        const int sourceResizes = q->sizes;
        window.resize(200, 150);
        CHECK(wait([&] {
            return chain.sizes > chainResizes && q->sizes > sourceResizes;
        }));

        // --- Wegnehmen: aufraeumen und loeschen auf dem Render-Thread --------
        g_deleted = 0;
        thread.setImageSource(nullptr, std::move(source));
        REQUIRE(wait([&] { return g_deleted == 1; }));
        CHECK(g_cleanedUpBeforeDelete == 1);
        CHECK(g_deleteThread.load() == &thread);

        const int chainAfter = chain.images;
        CHECK(wait([&] { return chain.images >= chainAfter + 5; }));
        CHECK(chain.creates == 1);  // nie neu angelegt
        CHECK(chain.cleanUps == 0);

        // --- Herunterfahren mit besetztem Platz ------------------------------
        Counter second;  // gehoert dem Test wie sonst der Fassade
        thread.setImageSource(&second, nullptr);
        REQUIRE(wait([&] { return second.images >= 1; }));
        thread.stopAndWait();
        CHECK(second.cleanUps == 1);
        CHECK(chain.cleanUps == 1);
    }

    SUBCASE("Set and take away in one go: never created but still deleted")
    {
        auto source = std::make_unique<Counter>();
        source->reportDelete = true;
        Counter* q = source.get();
        g_deleted = 0;
        {
            // Unter dem Render-Mutex steht der Thread vor dem naechsten Bild —
            // beide Kommandos liegen dann sicher im selben Durchlauf oder das
            // erste wurde noch nicht angefasst.
            QMutexLocker support(&renderMutex);
            thread.setImageSource(q, nullptr);
            thread.setImageSource(nullptr, std::move(source));
        }
        CHECK(wait([&] { return g_deleted == 1; }));
        const int chainAfter = chain.images;
        CHECK(wait([&] { return chain.images >= chainAfter + 5; }));
        thread.stopAndWait();
        CHECK(chain.cleanUps == 1);
    }

    thread.stopAndWait();
    window.attachThread(nullptr);
}
