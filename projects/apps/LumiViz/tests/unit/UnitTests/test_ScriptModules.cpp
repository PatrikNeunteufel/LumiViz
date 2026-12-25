/**
 ****************************************************************************************
 * @file   test_ScriptModules.cpp
 * @brief  Tests for the scriptable field modules (import phase roadmap 4.2):
 *         ScriptGridModule (per grid node) and ScriptLutModule (per LUT entry)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/modules/scripting/ScriptGridModule.hpp"
#include "visualizers/modules/scripting/ScriptLutModule.hpp"
#include "visualizers/modules/SuperscopeModule.hpp"

#include <array>
#include <cmath>
#include <memory>
#include <vector>

using lumi::modules::GridNode;
using lumi::modules::ScriptGridModule;
using lumi::modules::ScriptLutModule;
using lumi::modules::SuperscopeModule;
using lumi::scripting::ScriptContext;

// =============================================================================
// ScriptGridModule
// =============================================================================

TEST_CASE("ScriptGridModule: without a Point script the field returns the identity")
{
    ScriptGridModule grid;
    grid.setGridSize(5, 5);
    grid.execute(800.0f, 600.0f, false, 1.0f / 60.0f);

    const GridNode& corner = grid.node(0, 0);
    CHECK(corner.u == doctest::Approx(-1.0f));
    CHECK(corner.v == doctest::Approx(-1.0f));
    const GridNode& center = grid.node(2, 2);
    CHECK(center.u == doctest::Approx(0.0f));
    CHECK(center.v == doctest::Approx(0.0f));
    CHECK(center.alpha == doctest::Approx(1.0f));
    CHECK(grid.field().size() == 25);
}

TEST_CASE("ScriptGridModule: Rect mode — identity script and zoom")
{
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setRectCoords(true);

    SUBCASE("identity: x=x; y=y")
    {
        grid.setPointCode("x=x; y=y");
        grid.execute(100.0f, 100.0f, false, 0.016f);
        CHECK(grid.lastScriptError().empty());
        CHECK(grid.node(0, 0).u == doctest::Approx(-1.0f));
        CHECK(grid.node(2, 2).u == doctest::Approx(1.0f));
        CHECK(grid.node(1, 1).u == doctest::Approx(0.0f));
    }

    SUBCASE("zoom: source coordinate scaled (x*0.5 = 2x zoom)")
    {
        grid.setPointCode("x=x*0.5; y=y*0.5");
        grid.execute(100.0f, 100.0f, false, 0.016f);
        CHECK(grid.node(0, 0).u == doctest::Approx(-0.5f));
        CHECK(grid.node(0, 0).v == doctest::Approx(-0.5f));
        CHECK(grid.node(2, 2).u == doctest::Approx(0.5f));
    }
}

TEST_CASE("ScriptGridModule: Polar mode (AVS default) — d manipulation")
{
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    // Halve the radius: classic "zoom in" movement
    grid.setPointCode("d=d*0.5");
    grid.execute(100.0f, 100.0f, false, 0.016f);
    CHECK(grid.lastScriptError().empty());

    // Corner (-1,-1): d=sqrt(2) -> 0.7071..., the direction stays 225 degrees
    const GridNode& corner = grid.node(0, 0);
    CHECK(corner.u == doctest::Approx(-0.5f).epsilon(0.001));
    CHECK(corner.v == doctest::Approx(-0.5f).epsilon(0.001));
    // The center stays at the center
    CHECK(grid.node(1, 1).u == doctest::Approx(0.0f));
    CHECK(grid.node(1, 1).v == doctest::Approx(0.0f));
}

TEST_CASE("ScriptGridModule: absolute d uses AVS normalization (corner=1)")
{
    // AVS builtin #15 "psychotic beaming": d=0.15 sets the radius absolutely.
    // New convention: d is normalized to the corner (=1), back * sqrt(2) ->
    // the corner ends up at cos(225°)*0.15*sqrt(2) = -0.15 (the old one would be -0.106).
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setPointCode("d = 0.15");
    grid.execute(100.0f, 100.0f, false, 0.016f);
    CHECK(grid.lastScriptError().empty());

    const GridNode& corner = grid.node(0, 0);
    CHECK(corner.u == doctest::Approx(-0.15f).epsilon(0.01));
    CHECK(corner.v == doctest::Approx(-0.15f).epsilon(0.01));
}

TEST_CASE("ScriptGridModule: rotation by 90 degrees in Polar mode")
{
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setPointCode("r=r+$PI/2");
    grid.execute(100.0f, 100.0f, false, 0.016f);

    // The point on the right (1, 0) moves down in AVS SCREEN space (S46,
    // finding A: the script border mirrors y — GL v=-1; before that,
    // rotation scripts turned mirror-inverted and the gate expected +1)
    const GridNode& right = grid.node(2, 1);
    CHECK(right.u == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(right.v == doctest::Approx(-1.0f).epsilon(0.001));
}

TEST_CASE("ScriptGridModule: d/r in PIXEL space on a non-square area (S2)")
{
    // r_dmove.cpp:324-332 / r_trans.cpp:459-464: d = pixel distance / half
    // the diagonal, r = atan2 over pixel offsets. Area 200x100: halfW=100,
    // halfH=50, maxD=sqrt(100^2+50^2)=111.8034. Pure d scaling is identical in
    // both conventions — the discriminating ones are rotation and
    // absolute d values.
    ScriptGridModule grid;
    grid.setGridSize(3, 3);

    SUBCASE("identity stays identity")
    {
        grid.setPointCode("d=d");
        grid.execute(200.0f, 100.0f, false, 0.016f);
        CHECK(grid.node(0, 0).u == doctest::Approx(-1.0f).epsilon(0.001));
        CHECK(grid.node(0, 0).v == doctest::Approx(-1.0f).epsilon(0.001));
    }

    SUBCASE("rotation is rigid in pixels: right (100 px) -> down (100 px = 2*halfH)")
    {
        grid.setPointCode("r=r+$PI/2");
        grid.execute(200.0f, 100.0f, false, 0.016f);
        const GridNode& right = grid.node(2, 1);
        CHECK(right.u == doctest::Approx(0.0f).epsilon(0.001));
        // The NDC bug gave 1.0 here (rotation in the normalized square);
        // S46 finding A: AVS rotates in screen space (y+ down) -> GL v=-2
        CHECK(right.v == doctest::Approx(-2.0f).epsilon(0.001));
    }

    SUBCASE("absolute d: 0.5 = half the diagonal in pixels")
    {
        grid.setPointCode("d=0.5");
        grid.execute(200.0f, 100.0f, false, 0.016f);
        const GridNode& right = grid.node(2, 1);
        // 0.5 * 111.8034 px / halfW = 0.559 (NDC-Bug: 0.707)
        CHECK(right.u == doctest::Approx(0.559017f).epsilon(0.001));
        CHECK(right.v == doctest::Approx(0.0f).epsilon(0.001));
    }
}

TEST_CASE("ScriptGridModule: alpha only if mentioned in the script")
{
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setRectCoords(true);
    grid.setPointCode("x=x; y=y; alpha=0.25");
    grid.execute(100.0f, 100.0f, false, 0.016f);
    CHECK(grid.node(1, 1).alpha == doctest::Approx(0.25f));
}

TEST_CASE("ScriptGridModule: Frame script controls the field through variables")
{
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setRectCoords(true);
    grid.setInitCode("zoom=1");
    grid.setFrameCode("zoom=zoom*0.5");
    grid.setPointCode("x=x*zoom; y=y*zoom");

    grid.execute(100.0f, 100.0f, false, 0.016f);   // zoom = 0.5
    CHECK(grid.node(2, 2).u == doctest::Approx(0.5f));
    grid.execute(100.0f, 100.0f, false, 0.016f);   // zoom = 0.25
    CHECK(grid.node(2, 2).u == doctest::Approx(0.25f));
}

TEST_CASE("ScriptGridModule: a shared context connects the grid and other carriers")
{
    auto ctx = std::make_shared<ScriptContext>();
    ScriptGridModule grid(ctx);
    grid.setGridSize(3, 3);
    grid.setRectCoords(true);
    ctx->setReg(5, 0.5);
    grid.setPointCode("x=x*reg05; y=y");
    grid.execute(100.0f, 100.0f, false, 0.016f);
    CHECK(grid.node(2, 2).u == doctest::Approx(0.5f));
}

TEST_CASE("SuperscopeModule: shared context — scope reads and writes reg")
{
    // AVS keeps reg00..reg99 GLOBAL. The scope host used to get NO
    // context and thus an isolated set of its own: every reg read 0
    // (finding S50). In "Mister Santa" all scopes fetch the
    // camera matrix from reg00..reg11 of a Dynamic Movement — the complete
    // foreground therefore stayed invisible while the background was right.
    static const std::vector<float> kSilence(576, 0.0f);
    auto ctx = std::make_shared<ScriptContext>();
    ctx->setReg(7, 0.5);

    SuperscopeModule scope(ctx);
    scope.setLuaMode(true);
    scope.setAspectCorrection(false);
    scope.setPointCount(2);
    scope.setPointCode("x=reg07; y=0; reg08=0.25");
    const auto pts = scope.execute(kSilence.data(), kSilence.data(), kSilence.data(),
                                   kSilence.data(), static_cast<int>(kSilence.size()),
                                   100, 100, false, 0.016f);
    REQUIRE(pts.size() >= 1);
    CHECK(pts[0].x == doctest::Approx(0.5f));      // read
    CHECK(ctx->reg(8) == doctest::Approx(0.25));   // and written back

    // Without a context the scope stays by itself — the standalone
    // LumiViz visualizers deliberately share nothing.
    SuperscopeModule solo;
    solo.setLuaMode(true);
    solo.setAspectCorrection(false);
    solo.setPointCount(2);
    solo.setPointCode("x=reg07; y=0");
    const auto sp = solo.execute(kSilence.data(), kSilence.data(), kSilence.data(),
                                 kSilence.data(), static_cast<int>(kSilence.size()),
                                 100, 100, false, 0.016f);
    REQUIRE(sp.size() >= 1);
    CHECK(sp[0].x == doctest::Approx(0.0f));
}

TEST_CASE("ScriptGridModule: syntax error -> identity + error message")
{
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setPointCode("d=((");
    grid.execute(100.0f, 100.0f, false, 0.016f);
    CHECK_FALSE(grid.lastScriptError().empty());
    CHECK(grid.node(0, 0).u == doctest::Approx(-1.0f));   // Identity
}

TEST_CASE("ScriptGridModule: Frame runs BEFORE Beat (r_dmove.cpp:297-298; S47)")
{
    // AVS order: frame code computes with the beat values of the PREVIOUS
    // frame — beat before frame triggered every beat effect one frame too early.
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setRectCoords(true);
    grid.setBeatCode("ti=0.5");
    grid.setFrameCode("t=t-ti");
    grid.setPointCode("x=x+t; y=y");
    grid.execute(100.0f, 100.0f, true, 0.016f);   // Beat-Frame 0
    CHECK(grid.lastScriptError().empty());
    CHECK(grid.node(1, 1).u == doctest::Approx(0.0f));    // t still 0 (ti afterwards)
    grid.execute(100.0f, 100.0f, false, 0.016f);
    CHECK(grid.node(1, 1).u == doctest::Approx(-0.5f));   // now t = -ti
}

TEST_CASE("ScriptGridModule: visdata BEFORE the first compile reaches the frame 0 beat (S47)")
{
    // Regression gate: setVisData() before the first execute() had no effect (no
    // script host) — beat/init of the very first frame saw zero audio and
    // getspec returned 0 (that is how the Wormhole missed its frame 0 beat).
    std::array<unsigned char, 576 * 4> vis{};
    for (int i = 0; i < 576 * 2; ++i) vis[i] = 200;   // Spectrum L/R
    ScriptGridModule grid;
    grid.setGridSize(3, 3);
    grid.setRectCoords(true);
    grid.setBeatCode("amp=getspec(0.5,1,0)");
    grid.setPointCode("x=x; y=y; alpha=amp");
    grid.setVisData(vis.data(), 0.0);                 // BEFORE the first execute()
    grid.execute(100.0f, 100.0f, true, 0.016f);
    CHECK(grid.lastScriptError().empty());
    CHECK(grid.node(1, 1).alpha == doctest::Approx(200.0f / 255.0f).epsilon(0.01));
}

// =============================================================================
// ScriptLutModule
// =============================================================================

TEST_CASE("ScriptLutModule: without a Level script the LUT is the identity")
{
    ScriptLutModule lut;
    lut.execute(false, 0.016f);
    CHECK(lut.lut(0, 0) == doctest::Approx(0.0f));
    CHECK(lut.lut(1, 128) == doctest::Approx(128.0f / 255.0f));
    CHECK(lut.lut(2, 255) == doctest::Approx(1.0f));
}

TEST_CASE("ScriptLutModule: invert script mirrors the LUT")
{
    ScriptLutModule lut;
    lut.setLevelCode("red=1-red; green=1-green; blue=1-blue");
    lut.execute(false, 0.016f);
    CHECK(lut.lastScriptError().empty());
    CHECK(lut.lut(0, 0) == doctest::Approx(1.0f));
    CHECK(lut.lut(0, 255) == doctest::Approx(0.0f));
    CHECK(lut.lut(1, 128) == doctest::Approx(1.0f - 128.0f / 255.0f));
}

TEST_CASE("ScriptLutModule: channels independent and values clamped")
{
    ScriptLutModule lut;
    lut.setLevelCode("red=red*2; green=0.5; blue=blue-10");
    lut.execute(false, 0.016f);
    CHECK(lut.lut(0, 255) == doctest::Approx(1.0f));    // 2.0 clamped
    CHECK(lut.lut(0, 64) == doctest::Approx(128.0f / 255.0f).epsilon(0.01));
    CHECK(lut.lut(1, 200) == doctest::Approx(0.5f));
    CHECK(lut.lut(2, 100) == doctest::Approx(0.0f));    // negative clamped
}

TEST_CASE("ScriptLutModule: recompute=false computes once and true every frame")
{
    ScriptLutModule lut;
    lut.setInitCode("gain=1");
    lut.setFrameCode("gain=gain*0.5");
    lut.setLevelCode("red=red*gain; green=green*gain; blue=blue*gain");

    SUBCASE("once (default)")
    {
        lut.execute(false, 0.016f);   // gain=0.5, LUT built
        const float first = lut.lut(0, 255);
        CHECK(first == doctest::Approx(0.5f));
        lut.execute(false, 0.016f);   // gain=0.25, LUT stays
        CHECK(lut.lut(0, 255) == doctest::Approx(first));
    }

    SUBCASE("recompute")
    {
        lut.setRecompute(true);
        lut.execute(false, 0.016f);   // gain=0.5
        CHECK(lut.lut(0, 255) == doctest::Approx(0.5f));
        lut.execute(false, 0.016f);   // gain=0.25
        CHECK(lut.lut(0, 255) == doctest::Approx(0.25f));
    }
}

TEST_CASE("ScriptLutModule: Beat script affects the next recomputation")
{
    ScriptLutModule lut;
    lut.setRecompute(true);
    lut.setInitCode("boost=1");
    lut.setBeatCode("boost=2");
    lut.setLevelCode("red=red*boost; green=green; blue=blue");

    lut.execute(false, 0.016f);
    CHECK(lut.lut(0, 128) == doctest::Approx(128.0f / 255.0f));
    lut.execute(true, 0.016f);   // Beat: boost=2
    CHECK(lut.lut(0, 128) == doctest::Approx(1.0f));   // clamped at 2*0.502
}

TEST_CASE("ScriptLutModule: a shared context feeds the Level script")
{
    auto ctx = std::make_shared<ScriptContext>();
    ScriptLutModule lut(ctx);
    ctx->setReg(3, 0.5);
    lut.setLevelCode("red=red*reg03; green=green*reg03; blue=blue*reg03");
    lut.execute(false, 0.016f);
    CHECK(lut.lut(0, 255) == doctest::Approx(0.5f));
}

// =============================================================================
// SuperscopeModule — the base color is preset before the point code (AVS r_sscope)
// =============================================================================

TEST_CASE("SuperscopeModule: Frame BEFORE Beat + visdata at the first compile (S47)")
{
    // r_sscope.cpp:271-273: Init once, then FRAME, then Beat. And: visdata
    // set BEFORE the first execute() must reach the frame 0 beat
    // (getspec > 0) — both together are the Wormhole gate.
    std::array<unsigned char, 576 * 4> vis{};
    for (int i = 0; i < 576 * 2; ++i) vis[i] = 200;   // Spectrum L/R
    const std::vector<float> silence(576, 0.0f);
    SuperscopeModule ss;
    ss.setLuaMode(true);
    ss.setPointCount(2);
    ss.setInitCode("n=2");
    ss.setBeatCode("ti=getspec(0.5,1,0)");
    ss.setFrameCode("t=t-ti");
    ss.setPointCode("x=i*2-1; y=t");
    ss.setVisData(vis.data(), 0.0);                   // BEFORE the first execute()
    auto pts = ss.execute(silence.data(), silence.data(), silence.data(),
                          silence.data(), 576, 100, 100, true, 0.016f);
    REQUIRE(!pts.empty());
    CHECK(pts[0].y == doctest::Approx(0.0f));         // Frame before beat: t still 0
    pts = ss.execute(silence.data(), silence.data(), silence.data(),
                     silence.data(), 576, 100, 100, false, 0.016f);
    REQUIRE(!pts.empty());
    // t = -ti with ti = getspec = 200/255 (sign depending on the y convention)
    CHECK(std::abs(pts[0].y) == doctest::Approx(200.0f / 255.0f).epsilon(0.01));
}

TEST_CASE("SuperscopeModule: the base color of the table is preset; code can modulate it")
{
    const std::vector<float> silence(576, 0.0f);
    auto run = [&](const char* point) {
        SuperscopeModule ss;
        ss.setLuaMode(true);
        ss.setPointCount(4);
        ss.setColorTable({0x00FF0000u});  // pure red table
        ss.setColorBlend(1);              // Table only
        ss.setPointCode(point);
        return ss.execute(silence.data(), silence.data(), silence.data(),
                          silence.data(), 576, 100, 100, false, 0.016f);
    };

    SUBCASE("code without color -> keeps the base color")
    {
        const auto pts = run("x=i*2-1; y=0");
        REQUIRE(!pts.empty());
        CHECK(pts[0].r == doctest::Approx(1.0f));
        CHECK(pts[0].g == doctest::Approx(0.0f));
        CHECK(pts[0].b == doctest::Approx(0.0f));
    }
    SUBCASE("code modulates the base color (red=red*0.5)")
    {
        const auto pts = run("x=i*2-1; y=0; red=red*0.5");
        REQUIRE(!pts.empty());
        CHECK(pts[0].r == doctest::Approx(0.5f));
    }
    SUBCASE("code overrides the base color absolutely")
    {
        const auto pts = run("x=i*2-1; y=0; blue=1; red=0");
        REQUIRE(!pts.empty());
        CHECK(pts[0].r == doctest::Approx(0.0f));
        CHECK(pts[0].b == doctest::Approx(1.0f));
    }
}
