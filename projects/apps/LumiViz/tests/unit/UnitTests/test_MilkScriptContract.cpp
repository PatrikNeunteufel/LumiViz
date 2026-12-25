/**
 ****************************************************************************************
 * @file   test_MilkScriptContract.cpp
 * @brief  Golden tests for the Milk script contract (import phase roadmap 6, M2):
 *         function deltas (int=floor, $pi), real per_frame snippets end to end,
 *         q1-q64 snapshot flow (per_frame_init -> per_frame -> wave/per_pixel),
 *         t1-t8 restore pattern, MilkLoudness (bass/mid/treb + *_att)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include <EelTranspiler.hpp>

#include "scripting/LuaScriptEngine.hpp"
#include "scripting/ScriptContext.hpp"
#include "scripting/ScriptSlotHost.hpp"
#include "visualizers/modules/processing/MilkLoudness.hpp"

#include <cmath>
#include <memory>
#include <string>

using lumi::eel::Dialect;
using lumi::eel::transpile;
using lumi::modules::MilkLoudness;
using lumi::scripting::LuaScriptEngine;
using lumi::scripting::ScriptContext;
using lumi::scripting::ScriptSlotHost;
using Slot = LuaScriptEngine::Slot;

namespace
{

/// Transpile Milk EEL, execute it in the frame slot, read a variable
double evalMilk(const std::string& src, const char* resultVar = "r")
{
    auto result = transpile(src, Dialect::Milkdrop);
    CAPTURE(src);
    CAPTURE(result.error);
    REQUIRE(result.ok);
    LuaScriptEngine engine;
    CAPTURE(result.lua);
    REQUIRE(engine.compile(Slot::Frame, result.lua, "milk"));
    CAPTURE(engine.lastError());
    REQUIRE(engine.run(Slot::Frame));
    return engine.number(resultVar);
}

} // namespace

// =============================================================================
// Function deltas (corpus measurement Session 39: int() = 1153 call sites)
// =============================================================================

TEST_CASE("MilkContract: int() is a floor alias (nseel-eval.c:284) — NO trunc/round")
{
    CHECK(evalMilk("r=int(3.7);") == doctest::Approx(3.0));
    CHECK(evalMilk("r=int(3.2);") == doctest::Approx(3.0));
    // floor(-3.7) = -4 — truncation towards 0 would be -3, rounding would be -4
    CHECK(evalMilk("r=int(-3.7);") == doctest::Approx(-4.0));
    CHECK(evalMilk("r=int(-3.2);") == doctest::Approx(-4.0));
    CHECK(evalMilk("r=int(5);") == doctest::Approx(5.0));
}

TEST_CASE("MilkContract: $pi/$e/$phi literals (EEL2)")
{
    CHECK(evalMilk("r=$pi;") == doctest::Approx(3.14159265).epsilon(1e-6));
    CHECK(evalMilk("r=$e;") == doctest::Approx(2.71828183).epsilon(1e-6));
    CHECK(evalMilk("r=$phi;") == doctest::Approx(1.61803399).epsilon(1e-6));
}

TEST_CASE("MilkContract: statement sequences in function arguments (colorwall pattern)")
{
    // ';' sequence as an if branch, incl. an empty statement before the comma (`o9=0;,0`)
    auto result = transpile("bt=1; if(bt, t0=5; pk=4+2, 0); r=t0+pk;"
                            "if(bt, o8=0; o9=7;, 0);",
                            Dialect::Milkdrop);
    CAPTURE(result.error);
    REQUIRE(result.ok);
    LuaScriptEngine engine;
    REQUIRE(engine.compile(Slot::Frame, result.lua, "milk"));
    REQUIRE(engine.run(Slot::Frame));
    CHECK(engine.number("t0") == doctest::Approx(5.0));
    CHECK(engine.number("pk") == doctest::Approx(6.0));
    CHECK(engine.number("r") == doctest::Approx(11.0));
    CHECK(engine.number("o9") == doctest::Approx(7.0));

    // Sequence value = last statement: x = if(1, a=2;a*3, 0) -> 6
    CHECK(evalMilk("r=if(1, a=2; a*3, 0);") == doctest::Approx(6.0));
    // Lazy evaluation is preserved: the wrong branch does not run
    CHECK(evalMilk("n=0; r=if(0, n=99; 1, 2);") == doctest::Approx(2.0));
    CHECK(evalMilk("n=0; x=if(0, n=99; 1, 2); r=n;") == doctest::Approx(0.0));
}

// =============================================================================
// Real preset snippets end to end (Milk dialect)
// =============================================================================

TEST_CASE("MilkContract: per_frame snippet from 'Dragon Science' runs (beat gate)")
{
    // Concatenated as delivered by the MilkParser (lines without backtick, seamlessly)
    const std::string perFrame =
        "le=1+.5+2*sin(bass_att);"
        "bpulse=band(above(le,bth),above(le-bth,bblock));"
        "bblock=le-bth;"
        "bth=if(above(le,bth),le+114/(le+10)-7.407,"
        "bth+bth*.07/(bth-12)+below(bth,2.7)*.1*(2.7-bth));"
        "bth=if(above(bth,6),6,bth);"
        "q1=bpulse;";

    auto result = transpile(perFrame, Dialect::Milkdrop);
    CAPTURE(result.error);
    REQUIRE(result.ok);

    LuaScriptEngine engine;
    REQUIRE(engine.compile(Slot::Frame, result.lua, "dragon.per_frame"));
    engine.setNumber("bass_att", 1.2);
    engine.setNumber("bth", 0.0);
    REQUIRE(engine.run(Slot::Frame));
    // Numbers plausible: le = 1.5 + 2*sin(1.2)
    CHECK(engine.number("le") == doctest::Approx(1.5 + 2.0 * std::sin(1.2)).epsilon(1e-9));
    // q1 is 0 or 1 (band/above result)
    const double q1 = engine.number("q1");
    CHECK((q1 == doctest::Approx(0.0) || q1 == doctest::Approx(1.0)));
}

TEST_CASE("MilkContract: per_pixel snippet (zoom/rot on vertex inputs) runs")
{
    const std::string perPixel =
        "zoom = zoom + 0.01 * ( sin(2*cos(3*(sqrt(2)-rad)*ang)) + 1 );"
        "rot = 0.012;";
    auto result = transpile(perPixel, Dialect::Milkdrop);
    REQUIRE(result.ok);

    LuaScriptEngine engine;
    REQUIRE(engine.compile(Slot::Point, result.lua, "milk.per_pixel"));
    engine.setNumber("zoom", 1.0);
    engine.setNumber("rad", 0.5);
    engine.setNumber("ang", 1.0);
    REQUIRE(engine.run(Slot::Point));
    CHECK(engine.number("zoom") > 1.0);
    CHECK(engine.number("zoom") < 1.03);
    CHECK(engine.number("rot") == doctest::Approx(0.012));
}

// =============================================================================
// q1-q64 snapshot flow (MilkDrop frame model, milkdropfs.cpp:491-493, 673-674)
// =============================================================================

TEST_CASE("MilkContract: q flow init -> frame -> wave through ScriptContext snapshots")
{
    auto ctx = std::make_shared<ScriptContext>();
    ScriptSlotHost preset("preset", ctx, ScriptSlotHost::Dialect::Milkdrop);
    ScriptSlotHost wave("wave0", ctx, ScriptSlotHost::Dialect::Milkdrop);

    preset.setSource(Slot::Init, "q1=5; q2=10;");
    preset.setSource(Slot::Frame, "q1=q1+1;");
    wave.setSource(Slot::Frame, "wq=q1; q1=99;");  // the wave reads q1, dirties it
    REQUIRE(preset.compileAll());
    REQUIRE(wave.compileAll());

    // per_frame_init once; then freeze the q values (q_values_after_init)
    REQUIRE(preset.run(Slot::Init));
    ctx->captureInitSnapshot();
    CHECK(ctx->q(1) == doctest::Approx(5.0));

    for (int frame = 0; frame < 3; ++frame)
    {
        CAPTURE(frame);
        // Start of frame: q to the init state — EVERY frame (not cumulative!)
        ctx->restoreInitSnapshot();
        REQUIRE(preset.run(Slot::Frame));
        CHECK(ctx->q(1) == doctest::Approx(6.0));  // always 5+1, never 7/8/...
        ctx->captureFrameSnapshot();

        // The wave sees the post-frame state; its write accesses do not leak
        // into the next frame (restoreInitSnapshot overwrites them)
        REQUIRE(wave.run(Slot::Frame));
        CHECK(wave.engine().number("wq") == doctest::Approx(6.0));
        CHECK(ctx->q(1) == doctest::Approx(99.0));  // until the next restore

        // Point runs would use restoreFrameSnapshot: post-frame, not 99
        ctx->restoreFrameSnapshot();
        CHECK(ctx->q(1) == doctest::Approx(6.0));
    }

    // q2 stayed at the init state over all frames
    CHECK(ctx->q(2) == doctest::Approx(10.0));
}

// =============================================================================
// t1-t8: wave-/shape-local snapshots (milkdropfs.cpp:2278-2285, 2415)
// =============================================================================

TEST_CASE("MilkContract: t1-t8 restore pattern at engine level (M3 mechanics)")
{
    ScriptSlotHost wave("wave0", nullptr, ScriptSlotHost::Dialect::Milkdrop);
    wave.setSource(Slot::Init, "t1=3; t2=0.5;");
    wave.setSource(Slot::Frame, "t1=t1*2; t2=t2+1;");
    REQUIRE(wave.compileAll());

    // After the wave init: freeze the t values (t_values_after_init_code)
    REQUIRE(wave.run(Slot::Init));
    const double t1AfterInit = wave.engine().number("t1");
    const double t2AfterInit = wave.engine().number("t2");
    CHECK(t1AfterInit == doctest::Approx(3.0));

    for (int frame = 0; frame < 3; ++frame)
    {
        CAPTURE(frame);
        // Start of frame: reset t to the init state — changes of the
        // previous frame expire (original behavior, NO accumulating)
        wave.engine().setNumber("t1", t1AfterInit);
        wave.engine().setNumber("t2", t2AfterInit);
        REQUIRE(wave.run(Slot::Frame));
        CHECK(wave.engine().number("t1") == doctest::Approx(6.0));
        CHECK(wave.engine().number("t2") == doctest::Approx(1.5));
    }
}

// =============================================================================
// MilkLoudness: bass/mid/treb (imm_rel) + *_att (avg_rel), plugin.cpp:8749-8779
// =============================================================================

TEST_CASE("MilkLoudness: a stationary signal settles at 1.0")
{
    MilkLoudness loud;
    for (int i = 0; i < 300; ++i) loud.update(0.4, 0.3, 0.2, 30.0);
    CHECK(loud.bass() == doctest::Approx(1.0).epsilon(0.02));
    CHECK(loud.mid() == doctest::Approx(1.0).epsilon(0.02));
    CHECK(loud.treb() == doctest::Approx(1.0).epsilon(0.02));
    CHECK(loud.bassAtt() == doctest::Approx(1.0).epsilon(0.02));
    CHECK(loud.trebAtt() == doctest::Approx(1.0).epsilon(0.02));
}

TEST_CASE("MilkLoudness: beat spike — bass jumps at once and bass_att is damped")
{
    MilkLoudness loud;
    for (int i = 0; i < 300; ++i) loud.update(0.4, 0.3, 0.2, 30.0);

    loud.update(0.8, 0.3, 0.2, 30.0);  // Bass doubled for one frame
    CHECK(loud.bass() > 1.5);                  // imm_rel follows immediately
    CHECK(loud.bassAtt() > 1.0);               // avg_rel picks up ...
    CHECK(loud.bassAtt() < loud.bass());       // ... but damped
    CHECK(loud.mid() == doctest::Approx(1.0).epsilon(0.02));  // other bands quiet

    // Release: back to the base — bass falls immediately, att lags behind
    loud.update(0.4, 0.3, 0.2, 30.0);
    CHECK(loud.bass() == doctest::Approx(1.0).epsilon(0.05));
    CHECK(loud.bassAtt() > loud.bass() + 0.05);
}

TEST_CASE("MilkLoudness: silence reads as 1.0 (guard) and not inf/NaN")
{
    MilkLoudness loud;
    for (int i = 0; i < 200; ++i) loud.update(0.0, 0.0, 0.0, 30.0);
    CHECK(loud.bass() == doctest::Approx(1.0));
    CHECK(loud.bassAtt() == doctest::Approx(1.0));
    CHECK(std::isfinite(loud.trebAtt()));
}

TEST_CASE("MilkLoudness: fps correction — 60fps double steps ~ 30fps steps")
{
    MilkLoudness at30;
    MilkLoudness at60;
    // identical signal timeline: 2 s base, then 1 s louder
    for (int i = 0; i < 60; ++i) at30.update(0.4, 0.3, 0.2, 30.0);
    for (int i = 0; i < 120; ++i) at60.update(0.4, 0.3, 0.2, 60.0);
    for (int i = 0; i < 30; ++i) at30.update(0.6, 0.3, 0.2, 30.0);
    for (int i = 0; i < 60; ++i) at60.update(0.6, 0.3, 0.2, 60.0);
    CHECK(at30.bassAtt() == doctest::Approx(at60.bassAtt()).epsilon(0.05));
    CHECK(at30.bass() == doctest::Approx(at60.bass()).epsilon(0.05));
}

TEST_CASE("MilkLoudness: reset() goes back to the cold start")
{
    MilkLoudness loud;
    for (int i = 0; i < 100; ++i) loud.update(0.4, 0.3, 0.2, 30.0);
    loud.reset();
    CHECK(loud.frame() == 0);
    // The cold start ramps from 0 like the original (S64): frame 0 spikes to
    // ~1/(1-warmupRate) = 10 at 30 fps — presets are written for that
    loud.update(0.7, 0.1, 0.1, 30.0);
    CHECK(loud.bass() == doctest::Approx(10.0).epsilon(0.01));
}

TEST_CASE("MilkLoudness: cold start ramp — early values spike like the original (S64)")
{
    // The old first-value seed gave exactly 1.0 for ALL bands — presets
    // that divide by band differences (gb003: (bb-mn)/(mx-mn)) thus ran
    // GUARANTEED into an exact 0/0 NaN that sticks in the accumulator.
    // With the original ramp, band equality depends only on the rounding coincidence
    // of the band quotients — as in the reference. 60 fps: 1/(1-0.9^0.5) ~ 19.49
    MilkLoudness loud;
    loud.update(0.61, 0.37, 0.23, 60.0);
    CHECK(loud.bass() == doctest::Approx(19.49).epsilon(0.01));
    CHECK(std::isfinite(loud.mid()));
    CHECK(std::isfinite(loud.treb()));
}
