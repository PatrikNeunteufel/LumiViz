/**
 ****************************************************************************************
 * @file   test_ComposerMeasurement.cpp
 * @brief  Composer, stage C2a: measurement run of a composition in the real render thread
 *         (docs/ui/Composer_Konzept.md §9c "goes to C2": times in the
 *         release build, image memory measured)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Not a test in the strict sense: the case only runs if
 * `LUMIVIZ_COMPOSER_MEASUREMENT=<datei.lvcomp>` is set, otherwise it ends at once
 * (without a skip). It runs the composition once from start to end — on the
 * real window, in the real render thread, without a frame limit (Unlimited), with
 * artificial audio data — and prints the measurement of the image source together with the
 * frame rate of the thread.
 *
 *  - `LUMIVIZ_COMPOSER_MEASUREMENT_SIZE=1920x1080` (default) — image size in
 *    physical pixels
 *  - `LUMIVIZ_COMPOSER_MEASUREMENT_OUTPUT=<datei.txt>` — the lines additionally into
 *    a file
 *
 * Which GPU is measured is determined by the Windows entry of the exe
 * (UserGpuPreferences); the first line of the measurement names it.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestWindow.hpp"
#include "UI/widgets/VisualizerRenderThread.hpp"
#include "composer/ImageSource.hpp"
#include "composer/Composition.hpp"
#include "visualizers/IVisualizer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QMutex>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

using namespace lumi::composer;

namespace
{

/// The "one visualizer" beside the image source — the thread needs it.
struct EmptyVisualizer : IVisualizer
{
    std::atomic<bool> created{false};
    [[nodiscard]] QString visualizerId() const override { return QStringLiteral("leer"); }
    [[nodiscard]] QString visualizerName() const override { return QStringLiteral("Leer"); }
    [[nodiscard]] QString visualizerDescription() const override { return {}; }
    void initialize() override { created = true; }
    void render(float) override
    {
        QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
        f->glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        f->glClear(GL_COLOR_BUFFER_BIT);
    }
    void resize(const QSize&) override {}
    void cleanup() override { created = false; }
    [[nodiscard]] bool isInitialized() const override { return created; }
};

}  // namespace

TEST_CASE("C2a Measurement run: a composition in the render thread (only with LUMIVIZ_COMPOSER_MEASUREMENT)")
{
    const QString file = qEnvironmentVariable("LUMIVIZ_COMPOSER_MEASUREMENT");
    if (file.isEmpty()) return;

    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QGuiApplication app{argc, argv};

    // Movement table: in slices like the app (LUMIVIZ_MOVEMENT_SLICE_MS,
    // default here 0 = at once as in all tests); the cache starts empty
    struct Slice
    {
        ~Slice()
        {
            MultiEffectVisualizer::setMovementSliceMs(0.0);
            MultiEffectVisualizer::clearMovementCache();
        }
    } sliceRestore;
    const double sliceMs = qEnvironmentVariable("LUMIVIZ_MOVEMENT_SLICE_MS").toDouble();
    MultiEffectVisualizer::clearMovementCache();
    MultiEffectVisualizer::setMovementSliceMs(sliceMs);

    Composition composition;
    QStringList report;
    REQUIRE(loadComposition(file, composition, &report));
    for (const QString& row : report) MESSAGE(row.toStdString());

    QSize size(1920, 1080);
    const QStringList parts =
        qEnvironmentVariable("LUMIVIZ_COMPOSER_MEASUREMENT_SIZE").split(QLatin1Char('x'));
    if (parts.size() == 2 && parts[0].toInt() > 0 && parts[1].toInt() > 0)
        size = QSize(parts[0].toInt(), parts[1].toInt());

    VisualizerGLWindow window;
    QOpenGLContext context;
    context.setFormat(window.requestedFormat());
    REQUIRE(context.create());
    QMutex renderMutex;
    VisualizerRenderThread thread(window, context, renderMutex);
    window.attachThread(&thread);
    context.moveToThread(&thread);
    thread.setPacing(RenderPacing::Unlimited, 60);

    std::vector<double> frameRates;
    QObject::connect(&thread, &VisualizerRenderThread::fpsMeasured, &app,
                     [&](double fps) { frameRates.push_back(fps); });
    thread.start();

    // Window size in logical pixels, so that the image has the requested
    // physical ones
    window.setFlags(Qt::FramelessWindowHint);
    window.setPosition(0, 0);
    testwindow::placeWindow(window);  // first the screen, then its scaling
    const qreal dpr = window.devicePixelRatio();
    window.resize(static_cast<int>(std::lround(size.width() / dpr)),
                   static_cast<int>(std::lround(size.height() / dpr)));
    window.show();

    EmptyVisualizer chain;
    thread.setVisualizer(&chain, nullptr);

    auto source = std::make_unique<ImageSource>();
    ImageSource* q = source.get();
    q->setComposition(composition);
    const std::int64_t length = q->clock().lengthMs();
    REQUIRE(length > 0);
    q->clock().start();
    thread.setImageSource(q, nullptr);

    // Artificial audio data, about 60 times per second: a moving tone with
    // a beat every half second
    std::vector<float> spectrum(256), waveform(576);
    QElapsedTimer run;
    run.start();
    bool done = false;
    while (!done && run.elapsed() < length + 20000)
    {
        const double t = run.elapsed() / 1000.0;
        const double strike = std::exp(-8.0 * std::fmod(t, 0.5));
        for (size_t i = 0; i < waveform.size(); ++i)
            waveform[i] = static_cast<float>(
                (0.3 + 0.6 * strike) * std::sin(0.05 * static_cast<double>(i) * (1.0 + std::sin(t)) + 6.0 * t));
        for (size_t i = 0; i < spectrum.size(); ++i)
            spectrum[i] = static_cast<float>(
                std::clamp((0.2 + 0.8 * strike) * std::exp(-static_cast<double>(i) / 40.0), 0.0, 1.0));
        thread.updateAudio(spectrum.data(), static_cast<int>(spectrum.size()), waveform.data(),
                          static_cast<int>(waveform.size()));
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        QThread::msleep(16);
        QMutexLocker support(&renderMutex);
        done = q->measurement().images > 0 && !q->clock().running();
    }

    QStringList rows;
    {
        QMutexLocker support(&renderMutex);
        rows = q->measurement().asText();
        rows += q->startUpText();
        for (const QString& row : q->report()) rows << QStringLiteral("  remark: %1").arg(row);
    }
    if (!frameRates.empty())
    {
        std::vector<double> sorted = frameRates;
        std::sort(sorted.begin(), sorted.end());
        double sum = 0.0;
        for (double f : sorted) sum += f;
        rows << QStringLiteral("  thread frame rate (unlimited, swap included): mean %1, median %2, "
                                 "lowest %3, highest %4 per second")
                      .arg(sum / static_cast<double>(sorted.size()), 0, 'f', 0)
                      .arg(sorted[sorted.size() / 2], 0, 'f', 0)
                      .arg(sorted.front(), 0, 'f', 0)
                      .arg(sorted.back(), 0, 'f', 0);
    }
    rows << QStringLiteral("  movement table: %1, %2 table(s) shared")
                  .arg(sliceMs > 0.0 ? QStringLiteral("slices of %1 ms").arg(sliceMs)
                                       : QStringLiteral("at once"))
                  .arg(MultiEffectVisualizer::movementTablesInCache());
    rows.prepend(QStringLiteral("Composer measurement: %1").arg(file));
    for (const QString& row : rows) MESSAGE(row.toStdString());

    const QString out = qEnvironmentVariable("LUMIVIZ_COMPOSER_MEASUREMENT_OUTPUT");
    if (!out.isEmpty())
    {
        QFile f(out);
        if (f.open(QIODevice::WriteOnly | QIODevice::Text))
            f.write((rows.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8());
    }

    CHECK(done);
    thread.setImageSource(nullptr, std::move(source));
    thread.stopAndWait();
    window.attachThread(nullptr);
}
