/**
 ****************************************************************************************
 * @file   test_ListEnabledGlSmoke.cpp
 * @brief  GL gate for the `enabled` semantics of an Effect List with EEL code
 *         (S50): the switch saved in the preset is only the INITIAL VALUE
 *         of the EEL variable, after that the script decides
 *         (r_list.cpp:399 sets it, :419 reads it back).
 *
 * The idiom behind it occurs 75 times in the pack "Whacko Revisited" alone: the list
 * is SWITCHED OFF in the preset and switches itself on through
 * `enabled=bnot(equal(lw,w)*equal(lh,h))` in the first frame (and after every
 * resize), to fill a global buffer once. Whoever skips the node because of the
 * switch never executes the code — the list stays off forever and the buffer
 * stays empty.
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

constexpr int kSize = 64;

double centerLuma(const QImage& img)
{
    const QColor c = img.pixelColor(img.width() / 2, img.height() / 2);
    return (c.redF() + c.greenF() + c.blueF()) / 3.0;
}

/// Chain: a list (possibly disabled, with EEL) that clears to WHITE.
ChainNode makeChain(bool listEnabled, const std::string& frameCode)
{
    ChainNode root;
    root.params = ListParams{};

    ChainNode inner;
    ListParams lp;
    lp.useCode = !frameCode.empty();
    lp.frameCode = frameCode;
    inner.params = lp;
    inner.enabled = listEnabled;

    ChainNode clear;
    ClearParams cp;
    cp.color = 0xFFFFFF;
    inner.children.push_back(std::move(clear));
    inner.children.back().params = cp;

    root.children.push_back(std::move(inner));
    return root;
}

double renderCenter(ChainNode chain)
{
    MultiEffectVisualizer vis;
    vis.setChain(std::move(chain));
    vis.initialize();
    vis.resize(QSize(kSize, kSize));
    QOpenGLContext::currentContext()->functions()->glViewport(0, 0, kSize, kSize);
    vis.render(1.0f / 60.0f);
    const QImage img = vis.debugGrabRootSurface();
    REQUIRE(!img.isNull());
    return centerLuma(img);
}

}  // namespace

TEST_CASE("ListEnabledGlSmoke: EEL code overrides the saved switch")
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

    // Reference: enabled list without code -> white.
    CHECK(renderCenter(makeChain(true, "")) > 0.9);
    // Existing behavior: a disabled list without code stays off -> black.
    CHECK(renderCenter(makeChain(false, "")) < 0.05);

    // Core of the gate: saved as disabled, but the code switches on.
    CHECK(renderCenter(makeChain(false, "enabled=1;")) > 0.9);
    // Opposite direction: saved as enabled, but the code switches off.
    CHECK(renderCenter(makeChain(true, "enabled=0;")) < 0.05);
    // Without an assignment the initial value wins — in BOTH directions.
    CHECK(renderCenter(makeChain(false, "q=1;")) < 0.05);
    CHECK(renderCenter(makeChain(true, "q=1;")) > 0.9);
}
