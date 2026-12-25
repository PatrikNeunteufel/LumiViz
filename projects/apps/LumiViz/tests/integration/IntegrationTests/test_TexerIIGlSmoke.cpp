/**
 ****************************************************************************************
 * @file   test_TexerIIGlSmoke.cpp
 * @brief  GL smoke gate for Texer II (S50): renders the REAL chain
 *         (Clear -> Texer II) offscreen and pins the two properties
 *         measured against AvsRef — the default sprite is 20 px wide
 *         (not 16), and the renderer does NOT blend with a fixed additive mode but
 *         follows the BLEND_LINE mode with default REPLACE.
 *
 * Neither finding shows with ONE frame on black: replace and
 * additive give the same image there. They become visible only when sprites
 * lie on top of each other — that is, exactly in the presets that live from it
 * (Whacko Revisited: Milky Way Xtreme, High Voltage, Mister Santa).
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

constexpr int kSize = 128;

double luma(const QImage& img, int x, int y)
{
    const QColor c = img.pixelColor(x, y);
    return (c.redF() + c.greenF() + c.blueF()) / 3.0;
}

double lumaSum(const QImage& img)
{
    double sum = 0.0;
    for (int y = 0; y < img.height(); ++y)
        for (int x = 0; x < img.width(); ++x) sum += luma(img, x, y);
    return sum;
}

/// Width of the part of the row through the image center that carries any light at all.
int litWidth(const QImage& img, int y, double threshold = 8.0 / 255.0)
{
    int first = -1;
    int last = -1;
    for (int x = 0; x < img.width(); ++x)
    {
        if (luma(img, x, y) > threshold)
        {
            if (first < 0) first = x;
            last = x;
        }
    }
    return first < 0 ? 0 : last - first + 1;
}

}  // namespace

TEST_CASE("TexerIIGlSmoke: default sprite 20 px and blend follows the render mode")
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

    // Chain: Clear ONLY in the first frame -> Texer II with one sprite in the
    // center. Without Clear from frame 2 on, an additive blend shows at once as
    // growing energy.
    ChainNode root;
    root.params = ListParams{};

    ChainNode clear;
    ClearParams cp;
    cp.onlyFirst = true;
    clear.params = cp;

    ChainNode texer;
    TexerIIParams tp;
    tp.initCode = "n=1";
    tp.pointCode = "x=0;y=0;";  // one sprite, original size
    texer.params = tp;

    root.children.push_back(std::move(clear));
    root.children.push_back(std::move(texer));

    MultiEffectVisualizer vis;
    vis.setChain(std::move(root));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    ctx.functions()->glViewport(0, 0, kSize, kSize);

    const float dt = 1.0f / 60.0f;
    vis.render(dt);
    const QImage first = vis.debugGrabRootSurface();
    REQUIRE(!first.isNull());
    REQUIRE(first.width() == kSize);
    REQUIRE(first.height() == kSize);

    // Gate 1: the default sprite is 20 px wide. Measured against AvsRef with the
    // real texer2.ape: extent = 20 px * sizex, linear over sizex
    // 0.5..8. The old 16 px cone even reached only
    // 14 visible pixels because of the squared alpha.
    const int width = litWidth(first, kSize / 2);
    CHECK(width >= 19);
    CHECK(width <= 21);

    // Gate 2: center bright, border dark — the sprite sits where it should.
    CHECK(luma(first, kSize / 2, kSize / 2) > 0.9);
    CHECK(luma(first, 4, 4) < 0.01);

    // Gate 3: second frame WITHOUT Clear, the same sprite on the same position.
    // The default blend is REPLACE -> the energy must NOT grow. Rendered with a fixed
    // additive mode it rose to 1.86 times in the measurement.
    const double sumFirst = lumaSum(first);
    REQUIRE(sumFirst > 0.0);
    vis.render(dt);
    const QImage second = vis.debugGrabRootSurface();
    REQUIRE(!second.isNull());
    const double sumSecond = lumaSum(second);
    CHECK(sumSecond == doctest::Approx(sumFirst).epsilon(0.02));

    // Gate 4: with Set Render Mode = additive (1) it MUST grow, in contrast —
    // so the mode is really respected and not just ignored.
    ChainNode srm;
    SetRenderModeParams sp;
    sp.lineBlend = 1;  // additive
    srm.params = sp;
    vis.chain().children.insert(vis.chain().children.begin() + 1, std::move(srm));
    vis.recompileChain();
    vis.render(dt);  // frame with the clear state from above, now additive
    const double sumAdd = lumaSum(vis.debugGrabRootSurface());
    CHECK(sumAdd > sumFirst * 1.2);
}

TEST_CASE("TexerIIGlSmoke: w/h in the script and size from the frame slot")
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

    // One frame of the chain Clear -> Texer II with the given slots.
    const auto shot = [&ctx](const char* init, const char* frame,
                             const char* point) {
        ChainNode root;
        root.params = ListParams{};
        ChainNode clear;
        clear.params = ClearParams{};
        ChainNode texer;
        TexerIIParams tp;
        // "Resize" must be ON, otherwise sizex/sizey have by contract no effect at all
        // (sprite in original size) — the panel default is off, the
        // imports bring the flag along from the blob.
        tp.resizing = true;
        tp.initCode = init;
        tp.frameCode = frame;
        tp.pointCode = point;
        texer.params = tp;
        root.children.push_back(std::move(clear));
        root.children.push_back(std::move(texer));

        MultiEffectVisualizer vis;
        vis.setChain(std::move(root));
        vis.initialize();
        vis.resize(QSize(kSize, kSize));
        ctx.functions()->glViewport(0, 0, kSize, kSize);
        vis.render(1.0f / 60.0f);
        return vis.debugGrabRootSurface();
    };

    // Gate 1: `w` is the canvas width and reaches the frame slot. Without w
    // n=w*0.1 was equal to 0 — "Alien Alloy" (all four Texers compute this way) stayed
    // completely black (finding S51). Counter-check with the literal that results at
    // kSize=128: 128*0.1 = 12.8 -> 12 sprites, both images must
    // be identical. Pinned to AvsRef (probe 5_vars/texer2_n_aus_w: 6526 px,
    // exactly like the literal n=32 at 320x240).
    const char* spread = "x=(i-0.5)*1.6; y=0;";
    const QImage fromW = shot("", "n=w*0.1", spread);
    const QImage literal = shot("", "n=12", spread);
    REQUIRE(!fromW.isNull());
    const double sumFromW = lumaSum(fromW);
    CHECK(sumFromW > 0.0);
    CHECK(sumFromW == doctest::Approx(lumaSum(literal)).epsilon(0.001));

    // Gate 2: `h` likewise — sizey computed from h must yield the same as the
    // literal (128/64 = 2).
    const QImage hSize = shot("", "n=1; sizex=h/64; sizey=h/64", "x=0;y=0;");
    const QImage hLiteral = shot("", "n=1; sizex=2; sizey=2", "x=0;y=0;");
    CHECK(lumaSum(hSize) == doctest::Approx(lumaSum(hLiteral)).epsilon(0.001));

    // Gate 3: the size from the FRAME slot takes effect (sprite 20 px * 2 = 40),
    // the one from the INIT slot does NOT — AVS presets sizex/sizey anew per frame.
    // Measured (S51): AvsRef draws sizex=2 in the frame slot with 8945 pixels,
    // the same sizex=2 in the init slot only with 2247 (= default size). Exactly
    // this order was swapped: the presetting came AFTER the
    // frame slot and erased its result.
    CHECK(litWidth(hLiteral, kSize / 2) >= 38);
    CHECK(litWidth(hLiteral, kSize / 2) <= 42);
    const QImage initSize = shot("n=1; sizex=2; sizey=2", "", "x=0;y=0;");
    CHECK(litWidth(initSize, kSize / 2) >= 19);
    CHECK(litWidth(initSize, kSize / 2) <= 21);
}
