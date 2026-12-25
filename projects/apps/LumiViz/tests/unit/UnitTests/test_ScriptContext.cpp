/**
 ****************************************************************************************
 * @file   test_ScriptContext.cpp
 * @brief  Tests for the shared script context (import phase roadmap 4.1):
 *         gmegabuf sharing across engines, reg/q sync via the ScriptSlotHost,
 *         q snapshot semantics (MilkDrop model), error paths of the SlotHost
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/LuaScriptEngine.hpp"
#include "scripting/ScriptContext.hpp"
#include "scripting/ScriptSlotHost.hpp"

#include <memory>

using lumi::scripting::LuaScriptEngine;
using lumi::scripting::ScriptContext;
using lumi::scripting::ScriptSlotHost;
using Slot = ScriptSlotHost::Slot;

// =============================================================================
// ScriptContext pur
// =============================================================================

TEST_CASE("ScriptContext: reg/q limits and defaults")
{
    ScriptContext ctx;
    CHECK(ctx.reg(0) == 0.0);
    CHECK(ctx.reg(99) == 0.0);
    ctx.setReg(7, 1.5);
    CHECK(ctx.reg(7) == 1.5);
    ctx.setReg(-1, 9.0);   // out of range: ignored
    ctx.setReg(100, 9.0);
    CHECK(ctx.reg(-1) == 0.0);
    CHECK(ctx.reg(100) == 0.0);

    ctx.setQ(1, 2.0);
    ctx.setQ(64, 3.0);
    CHECK(ctx.q(1) == 2.0);
    CHECK(ctx.q(64) == 3.0);
    ctx.setQ(0, 9.0);      // q is 1-based
    ctx.setQ(65, 9.0);
    CHECK(ctx.q(0) == 0.0);
    CHECK(ctx.q(65) == 0.0);
}

TEST_CASE("ScriptContext: q snapshot semantics (MilkDrop model)")
{
    ScriptContext ctx;

    // "Init" writes q1=5 -> freeze the snapshot
    ctx.setQ(1, 5.0);
    ctx.captureInitSnapshot();

    // "Frame" changes q1 -> frame snapshot
    ctx.setQ(1, 7.0);
    ctx.captureFrameSnapshot();

    // "Point" runs may change q ...
    ctx.setQ(1, 100.0);
    // ... restoring to the frame state brings them back
    ctx.restoreFrameSnapshot();
    CHECK(ctx.q(1) == 7.0);

    // Start of frame: back to the post-init state
    ctx.restoreInitSnapshot();
    CHECK(ctx.q(1) == 5.0);
}

// =============================================================================
// gmegabuf sharing across engines
// =============================================================================

TEST_CASE("ScriptContext: two engines share gmegabuf through the context")
{
    auto ctx = std::make_shared<ScriptContext>();
    LuaScriptEngine writer(ctx);
    LuaScriptEngine reader(ctx);

    REQUIRE(writer.compile(LuaScriptEngine::Slot::Frame,
                           "eel.gmbwrite(3, 42.5)", "ctx.writer"));
    REQUIRE(writer.run(LuaScriptEngine::Slot::Frame));

    double out = 0.0;
    REQUIRE(reader.evalNumber("eel.gmbread(3)", out));
    CHECK(out == 42.5);

    // megabuf stays engine-local
    REQUIRE(writer.compile(LuaScriptEngine::Slot::Frame,
                           "eel.mbwrite(3, 7.0)", "ctx.writer"));
    REQUIRE(writer.run(LuaScriptEngine::Slot::Frame));
    REQUIRE(reader.evalNumber("eel.mbread(3)", out));
    CHECK(out == 0.0);
}

TEST_CASE("ScriptContext: without an explicit context engines stay isolated")
{
    LuaScriptEngine a;
    LuaScriptEngine b;

    REQUIRE(a.compile(LuaScriptEngine::Slot::Frame, "eel.gmbwrite(0, 1.0)", "iso.a"));
    REQUIRE(a.run(LuaScriptEngine::Slot::Frame));

    double out = 1.0;
    REQUIRE(b.evalNumber("eel.gmbread(0)", out));
    CHECK(out == 0.0);   // previous behavior: private contexts
}

// =============================================================================
// ScriptSlotHost: EEL quartet + reg/q sync
// =============================================================================

TEST_CASE("ScriptSlotHost: EEL compiles and runs and the result is in the env")
{
    ScriptSlotHost host("test");
    host.setSource(Slot::Frame, "x=1+2; y=x*2");
    REQUIRE(host.compileAll());
    REQUIRE(host.run(Slot::Frame));
    CHECK(host.engine().number("x") == doctest::Approx(3.0));
    CHECK(host.engine().number("y") == doctest::Approx(6.0));
}

TEST_CASE("ScriptSlotHost: reg variables travel through the shared context")
{
    auto ctx = std::make_shared<ScriptContext>();
    ScriptSlotHost producer("producer", ctx);
    ScriptSlotHost consumer("consumer", ctx);

    producer.setSource(Slot::Frame, "reg07=12.5; reg42=reg07*2");
    consumer.setSource(Slot::Frame, "r=reg42+reg07");
    REQUIRE(producer.compileAll());
    REQUIRE(consumer.compileAll());

    REQUIRE(producer.run(Slot::Frame));
    CHECK(ctx->reg(7) == doctest::Approx(12.5));
    CHECK(ctx->reg(42) == doctest::Approx(25.0));

    REQUIRE(consumer.run(Slot::Frame));
    CHECK(consumer.engine().number("r") == doctest::Approx(37.5));
}

TEST_CASE("ScriptSlotHost: q variables synchronize with the context")
{
    auto ctx = std::make_shared<ScriptContext>();
    ScriptSlotHost frameHost("frame", ctx);
    ScriptSlotHost pointHost("point", ctx);

    frameHost.setSource(Slot::Frame, "q1=3; q64=q1+1");
    pointHost.setSource(Slot::Point, "r=q64*10+q1");
    REQUIRE(frameHost.compileAll());
    REQUIRE(pointHost.compileAll());

    REQUIRE(frameHost.run(Slot::Frame));
    CHECK(ctx->q(1) == doctest::Approx(3.0));
    CHECK(ctx->q(64) == doctest::Approx(4.0));

    REQUIRE(pointHost.run(Slot::Point));
    CHECK(pointHost.engine().number("r") == doctest::Approx(43.0));
}

TEST_CASE("ScriptSlotHost: scripts without reg/q leave the context untouched")
{
    auto ctx = std::make_shared<ScriptContext>();
    ctx->setReg(0, 5.0);
    ScriptSlotHost host("clean", ctx);
    host.setSource(Slot::Frame, "a=1; b=2");
    REQUIRE(host.compileAll());
    REQUIRE(host.run(Slot::Frame));
    CHECK(ctx->reg(0) == 5.0);
}

TEST_CASE("ScriptSlotHost: a transpile error clears the slot and others run")
{
    ScriptSlotHost host("err");
    host.setSource(Slot::Init, "x=1");
    host.setSource(Slot::Frame, "x=((");   // Syntax error
    CHECK_FALSE(host.compileAll());
    CHECK_FALSE(host.lastError().empty());
    CHECK(host.has(Slot::Init));
    CHECK_FALSE(host.has(Slot::Frame));
    REQUIRE(host.run(Slot::Init));
    CHECK(host.engine().number("x") == doctest::Approx(1.0));
}

TEST_CASE("ScriptSlotHost: sourceMentions matches whole words and is case-insensitive")
{
    ScriptSlotHost host("mention");
    host.setSource(Slot::Point, "RED=i; shredder=2; bored=3");
    CHECK(host.sourceMentions(Slot::Point, "red"));        // RED (EEL case-insensitiv)
    CHECK(host.sourceMentions(Slot::Point, "shredder"));
    CHECK_FALSE(host.sourceMentions(Slot::Point, "green"));  // not contained
    CHECK_FALSE(host.sourceMentions(Slot::Point, "blue"));   // "bored" does not count
    CHECK_FALSE(host.sourceMentions(Slot::Point, "hred"));   // a partial word does not count
}

TEST_CASE("ScriptSlotHost: Superscope-like procedure through a shared context")
{
    // Two script carriers of one preset: the frame carrier computes, the point carrier
    // consumes — the pattern of the upcoming grid/LUT modules.
    auto ctx = std::make_shared<ScriptContext>();
    ScriptSlotHost a("a", ctx);
    ScriptSlotHost b("b", ctx);

    a.setSource(Slot::Init, "reg00=100");
    a.setSource(Slot::Frame, "reg00=reg00+1");
    b.setSource(Slot::Point, "y=reg00/200");
    REQUIRE(a.compileAll());
    REQUIRE(b.compileAll());

    REQUIRE(a.run(Slot::Init));
    for (int frame = 0; frame < 3; ++frame)
    {
        REQUIRE(a.run(Slot::Frame));
        REQUIRE(b.run(Slot::Point));
    }
    CHECK(ctx->reg(0) == doctest::Approx(103.0));
    CHECK(b.engine().number("y") == doctest::Approx(103.0 / 200.0));
}
