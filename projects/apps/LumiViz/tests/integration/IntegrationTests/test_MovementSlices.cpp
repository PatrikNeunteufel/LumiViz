/**
 ****************************************************************************************
 * @file   test_MovementSlices.cpp
 * @brief  Movement table in slices (S94): the same table, built over several
 *         frames, plus the shared table cache
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * The Movement node evaluates its script per pixel (r_trans). In one
 * piece this freezes the image for about half a second in Full HD. Shown here:
 *  - The table built in slices is entry by entry the table from
 *    one piece, even with a script that carries state from pixel to pixel.
 *  - In the renderer: default "immediate" as always; in slice mode the image
 *    after the build is bit-identical to the image from immediate mode; the second
 *    renderer takes the finished table from the cache; a script that reads the
 *    shared state also builds in slices, but does not share its
 *    table (decision Patrik S94).
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/Mixer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/modules/scripting/ScriptGridModule.hpp"
#include "visualizers/multieffect/EffectChain.hpp"

#include <QGuiApplication>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QSurfaceFormat>

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

using namespace lumi::multieffect;
using lumi::modules::ScriptGridModule;

namespace
{

/// Table in slices with the smallest budget (one line per call).
std::vector<int> inSlices(ScriptGridModule& grid, int w, int h, bool wrap, bool subpixel,
                            int* calls)
{
    REQUIRE(grid.beginTransTable(w, h, wrap, subpixel));
    int n = 0;
    ScriptGridModule::TransBuild status = ScriptGridModule::TransBuild::Running;
    while (status == ScriptGridModule::TransBuild::Running)
    {
        CHECK(grid.transTableBuilding());
        status = grid.continueTransTable(1.0e-9);
        ++n;
        REQUIRE(n <= h + 1);
    }
    REQUIRE(status == ScriptGridModule::TransBuild::Done);
    if (calls != nullptr) *calls = n;
    std::vector<int> tab = grid.takeTransTable();
    CHECK_FALSE(grid.transTableBuilding());
    return tab;
}

ChainNode movementChain(const std::string& code, bool rect)
{
    ChainNode root;
    root.params = ListParams{};
    ChainNode clear;
    clear.params = ClearParams{};
    ChainNode beam;
    beam.params = DebugBarsParams{0x40C0FF, -2.5f};
    ChainNode move;
    MovementParams mp;
    mp.code = code;
    mp.rectCoords = rect;
    move.params = mp;
    root.children = {clear, beam, move};
    return root;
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

/// Restores the process-wide default at the end, even after a REQUIRE.
struct SliceGuard
{
    ~SliceGuard()
    {
        MultiEffectVisualizer::setMovementSliceMs(0.0);
        MultiEffectVisualizer::clearMovementCache();
    }
};

}  // namespace

TEST_SUITE("MovementSlices")
{
    // Not a test in the strict sense: runs only with LUMIVIZ_MOVEMENT_PROBE=<preset>
    // and renders the preset once immediately and once in slices,
    // LUMIVIZ_MOVEMENT_PROBE_IMAGES frames each (default 300) at 1280 x 720, without
    // audio and with a fixed clock. Writes `sofort.png` and `scheiben.png` to
    // LUMIVIZ_MOVEMENT_PROBE_OUTPUT and states the difference of the final images,
    // for findings like "looks different in the app" (sichttest S94, F7).
    TEST_CASE("Probe: a preset at once against in slices (only with LUMIVIZ_MOVEMENT_PROBE)")
    {
        const QString preset = qEnvironmentVariable("LUMIVIZ_MOVEMENT_PROBE");
        if (preset.isEmpty()) return;
        const QString out = qEnvironmentVariable("LUMIVIZ_MOVEMENT_PROBE_OUTPUT");
        int images = qEnvironmentVariableIntValue("LUMIVIZ_MOVEMENT_PROBE_IMAGES");
        if (images <= 0) images = 300;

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
        REQUIRE(ctx.create());
        surface.setFormat(ctx.format());
        surface.create();
        REQUIRE(ctx.makeCurrent(&surface));
        SliceGuard guard;

        const QSize size(1280, 720);
        QImage end[2];
        int doneFrom[2] = {-1, -1};
        for (int mode = 0; mode < 2; ++mode)
        {
            MultiEffectVisualizer::clearMovementCache();
            MultiEffectVisualizer::setMovementSliceMs(mode == 0 ? 0.0 : 4.0);
            MultiEffectVisualizer vis;
            const QString extension = preset.section(QLatin1Char('.'), -1).toLower();
            const bool loaded = extension == QLatin1String("avs")    ? vis.loadAvsFile(preset)
                                 : extension == QLatin1String("milk") ? vis.loadMilkFile(preset)
                                                                   : vis.loadChainFile(preset);
            REQUIRE(loaded);
            // fixed beat and artificial audio data, the same in both runs;
            // without them many presets do not work at all (lists "on beat")
            vis.setBeatPeriodOverride(30);
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            std::vector<float> spectrum(256), waveform(576);
            for (int i = 0; i < images; ++i)
            {
                const double t = i / 60.0;
                const double strike = std::exp(-8.0 * std::fmod(t, 0.5));
                for (size_t n = 0; n < waveform.size(); ++n)
                    waveform[n] = static_cast<float>((0.3 + 0.6 * strike) *
                                                  std::sin(0.05 * static_cast<double>(n) + 6.0 * t));
                for (size_t n = 0; n < spectrum.size(); ++n)
                    spectrum[n] = static_cast<float>((0.2 + 0.8 * strike) *
                                                     std::exp(-static_cast<double>(n) / 40.0));
                vis.updateSpectrum(spectrum.data(), static_cast<int>(spectrum.size()));
                vis.updateWaveform(waveform.data(), static_cast<int>(waveform.size()));
                image.render(vis, 1.0f / 60.0f, size);
                if (vis.movementTableBuilding()) doneFrom[mode] = i + 1;  // last build frame + 1
            }
            end[mode] = image.image().convertToFormat(QImage::Format_RGB32);
            if (!out.isEmpty())
                end[mode].save(out + (mode == 0 ? QStringLiteral("/sofort.png")
                                                   : QStringLiteral("/scheiben.png")));
            vis.cleanup();
        }
        long long sum = 0;
        int different = 0;
        for (int y = 0; y < size.height(); ++y)
            for (int x = 0; x < size.width(); ++x)
            {
                const QRgb a = end[0].pixel(x, y);
                const QRgb b = end[1].pixel(x, y);
                const int d = std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b)) +
                              std::abs(qBlue(a) - qBlue(b));
                sum += d;
                if (d != 0) ++different;
            }
        const double area = static_cast<double>(size.width()) * size.height();
        MESSAGE("Probe " << preset.toStdString() << ": after " << images
                         << " frames — table in slices done from frame " << doneFrom[1]
                         << " (-1 = never being built)"
                         << "; different pixels " << different << " ("
                         << 100.0 * different / area << " %), mean deviation per channel "
                         << static_cast<double>(sum) / (area * 3.0) << " of 255");
    }

    TEST_CASE("Table in slices == table in one piece; entry by entry")
    {
        struct Case
        {
            const char* code;
            bool rect, wrap, subpixel;
        };
        const Case cases[] = {
            {"x = x + (cos(y * 18) * .02); y = y + (sin(x * 14) * .03);", true, false, true},
            {"r = r + 0.04; d = d * (0.96 + cos(d * $PI) * 0.05);", false, false, true},
            {"r = cos(r * 3)", false, true, true},
            {"x=x+0.25;y=y+0.25", true, false, false},
            {"y = (r*6)/($PI); x = d;", true, true, false},
            // carries state from pixel to pixel: only equal in the same order
            {"n = n + 1; x = x + sin(n * 0.001) * 0.1;", true, false, true},
        };
        constexpr int w = 97, h = 61;  // odd: w/2 and h/2 round
        for (const Case& f : cases)
        {
            CAPTURE(f.code);
            ScriptGridModule whole;
            whole.setPointCode(f.code);
            whole.setRectCoords(f.rect);
            std::vector<int> target;
            REQUIRE(whole.buildTransTable(w, h, f.wrap, f.subpixel, target));

            ScriptGridModule piece;
            piece.setPointCode(f.code);
            piece.setRectCoords(f.rect);
            int calls = 0;
            const std::vector<int> actual = inSlices(piece, w, h, f.wrap, f.subpixel, &calls);
            CHECK(calls == h);  // one line per call
            REQUIRE(actual.size() == target.size());
            CHECK(actual == target);
        }
    }

    TEST_CASE("Slices: progress; large budget; without point slot; restart in the middle of the build")
    {
        constexpr int w = 40, h = 30;
        ScriptGridModule grid;
        grid.setPointCode("x=x*0.9");
        grid.setRectCoords(true);
        CHECK(grid.continueTransTable(1.0) == ScriptGridModule::TransBuild::Error);  // nothing begun

        REQUIRE(grid.beginTransTable(w, h, false, true));
        CHECK(grid.transTableProgress() == doctest::Approx(0.0));
        CHECK(grid.continueTransTable(1.0e-9) == ScriptGridModule::TransBuild::Running);
        CHECK(grid.transTableProgress() == doctest::Approx(1.0 / h));

        // starting anew discards the half-finished build; without a limit it goes through in one piece
        REQUIRE(grid.beginTransTable(w, h, false, true));
        CHECK(grid.continueTransTable(0.0) == ScriptGridModule::TransBuild::Done);
        const std::vector<int> a = grid.takeTransTable();
        std::vector<int> b;
        REQUIRE(grid.buildTransTable(w, h, false, true, b));
        CHECK(a == b);

        ScriptGridModule empty;
        CHECK_FALSE(empty.beginTransTable(w, h, false, true));
        CHECK_FALSE(empty.transTableBuilding());
    }

    TEST_CASE("Renderer: default at once; in slices bit-identical after the build; memory; impure script")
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
        SliceGuard guard;
        CHECK(MultiEffectVisualizer::movementSliceMs() == doctest::Approx(0.0));  // default
        MultiEffectVisualizer::clearMovementCache();

        const QSize size(96, 64);
        const std::string code = "x = x + (cos(y * 18) * .02); y = y + (sin(x * 14) * .03);";
        constexpr int kFrames = 80;  // more than the lines: the build is certainly done
        constexpr float kDelta = 0.02f;

        // --- immediate: the table is there in the first frame ----------------
        std::vector<QImage> target;
        {
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(code, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < kFrames; ++i)
            {
                image.render(vis, kDelta, size);
                CHECK_FALSE(vis.movementTableBuilding());
                target.push_back(image.image());
            }
            vis.cleanup();
        }
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 0);  // immediate shares nothing
        CHECK(different(target[0], target[kFrames - 1]) > 0);               // the bars move

        // --- in slices: the grid first, after the build the same images ------
        MultiEffectVisualizer::setMovementSliceMs(1.0e-9);  // one line per frame
        int doneFrom = -1;
        {
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(code, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < kFrames; ++i)
            {
                image.render(vis, kDelta, size);
                if (vis.movementTableBuilding())
                {
                    CHECK(doneFrom < 0);  // once done, always done
                }
                else
                {
                    if (doneFrom < 0) doneFrom = i;
                    CAPTURE(i);
                    CHECK(different(image.image(), target[static_cast<size_t>(i)]) == 0);
                }
            }
            vis.cleanup();
        }
        // smallest budget: one line when the node is visited, one in the frame tick
        CHECK(doneFrom > 1);
        CHECK(doneFrom <= size.height());
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);

        // --- second renderer: the table comes from the cache -----------------
        {
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(code, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < 3; ++i)
            {
                image.render(vis, kDelta, size);
                CHECK_FALSE(vis.movementTableBuilding());
                CHECK(different(image.image(), target[static_cast<size_t>(i)]) == 0);
            }
            // another size = another table: a build again
            const QSize large(128, 80);
            vis.resize(large);
            image.render(vis, kDelta, large);
            CHECK(vis.movementTableBuilding());
            vis.cleanup();
        }
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);  // the half-finished build does not count

        // --- reads the shared state (decision Patrik S94: a): also builds
        //     in slices, but is not shared. reg00 is never set
        //     here (0), so the table is the same as in immediate mode.
        const std::string impure = "x = x + reg00 * 0.01 + 0.05;";
        QImage impureExpected;
        {
            MultiEffectVisualizer::setMovementSliceMs(0.0);
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(impure, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            for (int i = 0; i < kFrames; ++i) image.render(vis, kDelta, size);
            impureExpected = image.image();
            vis.cleanup();
            MultiEffectVisualizer::setMovementSliceMs(1.0e-9);
        }
        for (int run = 0; run < 2; ++run)
        {
            CAPTURE(run);
            MultiEffectVisualizer vis;
            vis.setChain(movementChain(impure, true));
            vis.initialize();
            vis.resize(size);
            lumi::composer::Canvas image;
            image.render(vis, kDelta, size);
            CHECK(vis.movementTableBuilding());  // the second run also builds by itself
            for (int i = 1; i < kFrames; ++i) image.render(vis, kDelta, size);
            CHECK_FALSE(vis.movementTableBuilding());
            CHECK(different(image.image(), impureExpected) == 0);
            vis.cleanup();
        }
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);  // nothing added
    }

    TEST_CASE("Renderer: the build goes on every frame even when the node only gets its turn on the beat")
    {
        // Finding Patrik S94 (sichttest F7, "more pixelated"): a Movement in a
        // list that only computes on the beat got one slice per beat; the
        // grid image stayed for many seconds.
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
        SliceGuard guard;
        MultiEffectVisualizer::clearMovementCache();
        MultiEffectVisualizer::setMovementSliceMs(1.0e-9);  // one line per slice

        // root → list "only on the beat, for one frame" → Movement
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode beam;
        beam.params = DebugBarsParams{0x40C0FF, -2.5f};
        ChainNode beatList;
        ListParams lp;
        lp.onBeatRender = true;
        lp.onBeatFrames = 1;
        beatList.params = lp;
        ChainNode move;
        MovementParams mp;
        mp.code = "x = x * 0.9; y = y * 0.9;";
        mp.rectCoords = true;
        move.params = mp;
        beatList.children = {move};
        root.children = {clear, beam, beatList};

        const QSize size(96, 64);  // 64 lines
        MultiEffectVisualizer vis;
        vis.setChain(root);
        vis.setBeatPeriodOverride(30);  // beat on frame 0, 30, 60, 90 …
        vis.initialize();
        vis.resize(size);
        lumi::composer::Canvas image;
        int buildFrames = 0;
        for (int i = 0; i < 100; ++i)
        {
            image.render(vis, 0.02f, size);
            if (vis.movementTableBuilding()) ++buildFrames;
        }
        // Four visits of the node alone would have given four lines; with the
        // build per frame the table is there after a good 64 frames and has been
        // adopted at the beat on frame 90 (and is in the cache).
        CHECK(buildFrames > 30);
        CHECK(buildFrames < 70);
        CHECK_FALSE(vis.movementTableBuilding());
        CHECK(MultiEffectVisualizer::movementTablesInCache() == 1);
        vis.cleanup();
    }
}
