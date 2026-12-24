/**
 ****************************************************************************************
 * @file   test_BloomGlSmoke.cpp
 * @brief  GL smoke gate for the bloom module (Lights milestone 1, S48): renders
 *         the REAL chain (Clear -> SuperScope point -> Bloom) offscreen and
 *         checks the design conditions — neighbors light up, the peak
 *         stays, the total energy grows additively (~2x), Threshold 1
 *         turns the glow off (Lights_Module_Entwurf.md, module 1)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/MultiEffectVisualizer.hpp"

#include <QGuiApplication>
#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>

using namespace lumi::multieffect;

namespace {

constexpr int kSize = 128;  // Test surface (square, impulse in the center)

/// Mean brightness 0..1 of a pixel (QImage from toImage()).
double luma(const QImage& img, int x, int y)
{
    const QColor c = img.pixelColor(x, y);
    return (c.redF() + c.greenF() + c.blueF()) / 3.0;
}

/// Sum of the brightness over the whole image (energy metric of the gate).
double lumaSum(const QImage& img)
{
    double sum = 0.0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) sum += luma(img, x, y);
    return sum;
}

}  // namespace

TEST_CASE("BloomGlSmoke: impulse -> glow (neighbors > 0 and the peak stays and the sum is ~2x)")
{
    static int argc = 1;
    static char arg0[] = "UnitTests";
    static char* argv[] = {arg0, nullptr};
    QGuiApplication app(argc, argv);

    QSurfaceFormat fmt;
    fmt.setVersion(3, 3);
    fmt.setProfile(QSurfaceFormat::CoreProfile);

    QOpenGLContext ctx;
    ctx.setFormat(fmt);
    if (!ctx.create())
    {
        MESSAGE("No GL context possible (headless?) — smoke test skipped");
        return;
    }
    QOffscreenSurface surface;
    surface.setFormat(ctx.format());
    surface.create();
    REQUIRE(surface.isValid());
    REQUIRE(ctx.makeCurrent(&surface));

    // Chain: Clear (black) -> SuperScope (one white point, center) -> Bloom
    // (disabled at first — the first frame provides the reference without glow).
    ChainNode root;
    root.params = ListParams{};

    ChainNode clear;
    clear.params = ClearParams{};  // black, every frame, replace

    ChainNode scope;
    SuperScopeParams sp;
    sp.initCode = "n=1";
    sp.pointCode = "x=0;y=0;red=1;green=1;blue=1";
    sp.renderMode = 0;  // dots
    sp.dotSize = 8.0f;  // enough energy for the glow to survive in the 8-bit readback
    scope.params = sp;

    ChainNode bloom;
    BloomParams bp;
    bp.downsample = 1;  // Glow-RT 64x64
    bp.radius = 6;      // sigma 6 glow px ~= 12 px on the surface
    bp.post = false;    // In-chain mode: composite onto the surface (measurable
                        // via debugGrabRootSurface; post=true tests gate 5)
    bloom.params = bp;
    bloom.enabled = false;

    root.children.push_back(std::move(clear));
    root.children.push_back(std::move(scope));
    root.children.push_back(std::move(bloom));

    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    ctx.functions()->glViewport(0, 0, kSize, kSize);

    const float dt = 1.0f / 60.0f;
    vis.render(dt);
    const QImage before = vis.debugGrabRootSurface();
    REQUIRE(!before.isNull());
    REQUIRE(before.width() == kSize);

    const int cx = kSize / 2;
    const int cy = kSize / 2;
    // Reference image: point in the center bright, black 16 px beside it.
    REQUIRE(luma(before, cx, cy) > 0.9);
    REQUIRE(luma(before, cx + 16, cy) < 0.005);

    // Enable bloom (single-thread test: no renderMutex needed) and
    // render the same frame again — Clear makes every frame deterministic.
    vis.chain().children[2].enabled = true;
    vis.recompileChain();
    vis.render(dt);
    const QImage after = vis.debugGrabRootSurface();
    REQUIRE(!after.isNull());

    // Gate 1: neighbors outside the point now light up (soft glow).
    CHECK(luma(after, cx + 16, cy) > 0.01);
    CHECK(luma(after, cx, cy + 16) > 0.01);
    // Gate 2: the peak stays (additive composite never lowers the center).
    CHECK(luma(after, cx, cy) >= luma(before, cx, cy) - 0.01);
    // Gate 3: total energy grows additively — the blur preserves the energy, the
    // composite adds it once more (~2x; the clamp at the point costs a little).
    const double sumBefore = lumaSum(before);
    const double sumAfter = lumaSum(after);
    REQUIRE(sumBefore > 0.0);
    CHECK(sumAfter / sumBefore > 1.5);
    CHECK(sumAfter / sumBefore < 2.5);

    // Gate 4: Threshold 1.0 takes everything from the glow — image == reference (±2 %).
    {
        auto& params = std::get<BloomParams>(vis.chain().children[2].params);
        params.threshold = 1.0f;
    }
    vis.recompileChain();
    vis.render(dt);
    const QImage thresholded = vis.debugGrabRootSurface();
    CHECK(lumaSum(thresholded) == doctest::Approx(sumBefore).epsilon(0.02));
    CHECK(luma(thresholded, cx + 16, cy) < 0.005);

    // Gate 5: post=true (default) leaves the chain surface untouched — the
    // glow is only created at present (no feedback; S48 finding: in-chain,
    // the additive glow accumulated in fadeout chains up to white).
    {
        auto& params = std::get<BloomParams>(vis.chain().children[2].params);
        params.threshold = 0.0f;
        params.post = true;
    }
    vis.recompileChain();
    vis.render(dt);
    const QImage postSurface = vis.debugGrabRootSurface();
    CHECK(lumaSum(postSurface) == doctest::Approx(sumBefore).epsilon(0.02));
    CHECK(luma(postSurface, cx + 16, cy) < 0.005);

    vis.cleanup();
    ctx.doneCurrent();
}
