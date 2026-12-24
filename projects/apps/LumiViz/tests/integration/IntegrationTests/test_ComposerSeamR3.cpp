/**
 ****************************************************************************************
 * @file   test_ComposerSeamR3.cpp
 * @brief  Composer, stage C2a: the Composer seam R3 in the render thread — an
 *         image source beside the one visualizer (docs/ui/Composer_Konzept.md §12.2)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The comparison run and the other unit tests do not touch the render thread —
 * this test is the evidence for R3. It runs the real thread on
 * a real window, with counting visualizers without GL of their own:
 *  - Slot empty ("Composer off"): the one visualizer is created, receives
 *    audio data and computes every frame.
 *  - Slot occupied: the image source computes, the visualizer rests, both receive
 *    audio data and size.
 *  - Removal: the image source is cleaned up and deleted on the render thread,
 *    the visualizer continues to compute.
 *  - Shutdown with the slot occupied: both are cleaned up.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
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

/// Visualizer without GL of its own: counts what the render thread does with it.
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

/// Wait until the condition holds — the event loop keeps running meanwhile
/// (the window needs it for expose and resize).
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
        // --- slot empty: the one visualizer as always -----------------------
        CHECK(chain.creates == 1);
        CHECK(chain.createThread.load() == &thread);
        CHECK(chain.cleanUps == 0);
        thread.updateAudio(spectrum, 4, nullptr, 0);
        CHECK(wait([&] { return chain.spectra == 1; }));
        // a snapshot is passed on exactly once, not per frame
        const int framesBefore = chain.images;
        CHECK(wait([&] { return chain.images >= framesBefore + 5; }));
        CHECK(chain.spectra == 1);

        // --- slot occupied: the image source computes, the chain rests -----------
        auto source = std::make_unique<Counter>();
        source->reportDelete = true;
        Counter* q = source.get();
        thread.setImageSource(q, nullptr);
        REQUIRE(wait([&] { return q->images >= 1; }));
        CHECK(q->creates == 1);
        CHECK(q->createThread.load() == &thread);
        CHECK(q->sizes >= 1);  // receives the window size on creation

        const int chainBefore = chain.images;
        const int sourceBefore = q->images;
        CHECK(wait([&] { return q->images >= sourceBefore + 5; }));
        CHECK(chain.images == chainBefore);
        CHECK(chain.cleanUps == 0);  // stays created

        // audio data to both
        thread.updateAudio(spectrum, 4, nullptr, 0);
        CHECK(wait([&] { return q->spectra == 1 && chain.spectra == 2; }));

        // size to both
        const int chainResizes = chain.sizes;
        const int sourceResizes = q->sizes;
        window.resize(200, 150);
        CHECK(wait([&] {
            return chain.sizes > chainResizes && q->sizes > sourceResizes;
        }));

        // --- removal: clean up and delete on the render thread --------
        g_deleted = 0;
        thread.setImageSource(nullptr, std::move(source));
        REQUIRE(wait([&] { return g_deleted == 1; }));
        CHECK(g_cleanedUpBeforeDelete == 1);
        CHECK(g_deleteThread.load() == &thread);

        const int chainAfter = chain.images;
        CHECK(wait([&] { return chain.images >= chainAfter + 5; }));
        CHECK(chain.creates == 1);  // never created again
        CHECK(chain.cleanUps == 0);

        // --- shutdown with the slot occupied ------------------------------
        Counter second;  // belongs to the test, as otherwise to the facade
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
            // Under the render mutex the thread stands before the next frame —
            // both commands are then certain to be in the same pass, or the
            // first one has not been touched yet.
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
