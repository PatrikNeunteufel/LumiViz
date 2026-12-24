/**
 ****************************************************************************************
 * @file   test_LuaScriptEngine.cpp
 * @brief  Unit tests for the sandboxed Lua engine (import phase roadmap 1):
 *         sandbox whitelist, EEL prelude golden tests (import analysis §7.2),
 *         slot model (Init/Beat/Frame/Point), Superscope Lua mode and a
 *         performance measurement (1000 points, target according to the analysis: << 1 frame budget)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/LuaScriptEngine.hpp"
#include "visualizers/modules/SuperscopeModule.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <vector>

using lumi::scripting::LuaScriptEngine;
using Slot = LuaScriptEngine::Slot;

namespace
{

double evalOrFail(LuaScriptEngine& lua, const char* expr)
{
    double out = 0.0;
    const bool ok = lua.evalNumber(expr, out);
    CAPTURE(expr);
    CAPTURE(lua.lastError());
    REQUIRE(ok);
    return out;
}

} // namespace

// =============================================================================
// Audio analysis (getspec/getosc/gettime, AVS-faithful)
// =============================================================================

TEST_CASE("LuaEngine: audio — getspec/getosc/gettime read the VisData (true to AVS)")
{
    LuaScriptEngine lua;

    // Without VisData: everything 0.
    CHECK(evalOrFail(lua, "getspec(0.5, 0.05, 0)") == doctest::Approx(0.0));
    CHECK(evalOrFail(lua, "getosc(0.5, 0.05, 0)") == doctest::Approx(0.0));

    std::array<unsigned char, 576 * 4> vis{};
    for (int i = 0; i < 576; ++i)
    {
        vis[static_cast<size_t>(i)] = 255;          // spectrum L = full
        vis[static_cast<size_t>(i) + 576] = 255;    // spectrum R = full
        vis[static_cast<size_t>(i) + 1152] = 127;   // waveform L = max (+127)
        vis[static_cast<size_t>(i) + 1728] = 127;   // waveform R = max
    }
    lua.setVisData(vis.data());

    // getspec center: (255+255)/255 * 0.5 = 1.0
    CHECK(evalOrFail(lua, "getspec(0.5, 0.05, 0)") == doctest::Approx(1.0));
    // getspec L: 255/127.5 * 0.5 = 1.0
    CHECK(evalOrFail(lua, "getspec(0.5, 0.05, 1)") == doctest::Approx(1.0));
    // getosc center: (127+127)/255 = 254/255 ; getosc has no *0.5
    CHECK(evalOrFail(lua, "getosc(0.5, 0.05, 0)") == doctest::Approx(254.0 / 255.0));
    // getosc L: 127/127.5
    CHECK(evalOrFail(lua, "getosc(0.5, 0.05, 1)") == doctest::Approx(127.0 / 127.5));

    // gettime(sc) = scriptTime - sc.
    lua.setScriptTime(12.5);
    CHECK(evalOrFail(lua, "gettime(0)") == doctest::Approx(12.5));
    CHECK(evalOrFail(lua, "gettime(2.5)") == doctest::Approx(10.0));
}

TEST_CASE("LuaEngine: getspecdb — WebAudio dB scale of the Shadertoy audio texture (S67)")
{
    LuaScriptEngine lua;

    // Without VisData: linear 0 → below -100 dB → 0.
    CHECK(evalOrFail(lua, "getspecdb(0.5, 0.05, 0)") == doctest::Approx(0.0));

    // Full scale: linear 1.0 = 0 dB → clamped above -30 dB → 1.0.
    std::array<unsigned char, 576 * 4> vis{};
    for (int i = 0; i < 576; ++i)
    {
        vis[static_cast<size_t>(i)] = 255;
        vis[static_cast<size_t>(i) + 576] = 255;
    }
    lua.setVisData(vis.data());
    CHECK(evalOrFail(lua, "getspecdb(0.5, 0.05, 0)") == doctest::Approx(1.0));

    // Quiet tail: byte 1 on both sides ⇒ linear (1+1)/255·0.5 ≈ 0.00392 =
    // -48.1 dB ⇒ (−48.1+100)/70 ≈ 0.741 — linearly that would be practically 0,
    // in dB well usable (the key message of the S67 scale probe).
    for (int i = 0; i < 576 * 2; ++i) vis[static_cast<size_t>(i)] = 1;
    lua.setVisData(vis.data());
    const double lin = evalOrFail(lua, "getspec(0.5, 0.05, 0)");
    const double db = evalOrFail(lua, "getspecdb(0.5, 0.05, 0)");
    CHECK(lin == doctest::Approx(2.0 / 255.0 * 0.5));
    CHECK(db == doctest::Approx((20.0 * std::log10(2.0 / 255.0 * 0.5) + 100.0) / 70.0));
    CHECK(db > 0.7);  // dB makes the tail usable
}

// =============================================================================
// Sandbox
// =============================================================================

TEST_CASE("LuaEngine: sandbox — whitelist; no stdlib; unknown variables = 0")
{
    LuaScriptEngine lua;

    // Unknown variables read 0.0 (EEL semantics via __index)
    CHECK(evalOrFail(lua, "nosuchvar") == doctest::Approx(0.0));

    // io/os/load do not exist in the environment (read as 0.0, not as a table)
    CHECK(evalOrFail(lua, "io") == doctest::Approx(0.0));
    CHECK(evalOrFail(lua, "os") == doctest::Approx(0.0));
    CHECK(evalOrFail(lua, "load") == doctest::Approx(0.0));

    // The math subset is available unqualified
    CHECK(evalOrFail(lua, "sin(pi/2)") == doctest::Approx(1.0));
    CHECK(evalOrFail(lua, "atan2(1, 1)") == doctest::Approx(3.14159265 / 4.0));
    CHECK(evalOrFail(lua, "mod(5.5, 2)") == doctest::Approx(1.5));  // mod = fmod (native)
    CHECK(evalOrFail(lua, "pi2") == doctest::Approx(6.28318530717958647692));

    // Variable round trip via the C++ interface
    lua.setNumber("answer", 42.0);
    CHECK(lua.number("answer") == doctest::Approx(42.0));
    CHECK(lua.number("neverSet") == doctest::Approx(0.0));
}

// =============================================================================
// EEL prelude — golden tests (semantics contract import analysis §7.2)
// =============================================================================

TEST_CASE("LuaEngine: eel prelude — integer modulo (nseel_asm_mod; S48)")
{
    LuaScriptEngine lua;
    CHECK(evalOrFail(lua, "eel.mod(7, 3)") == doctest::Approx(1.0));
    // UNSIGNED remainder: int32(-7) wraps around 2^32 -> 4294967289 % 3 = 0
    // (AvsRef probe S48; the S44 |remainder| assumption was wrong — the Neon
    // Coaster depends on exactly this semantics with mf=getosc(..)*200%4).
    CHECK(evalOrFail(lua, "eel.mod(-7, 3)") == doctest::Approx(0.0));
    CHECK(evalOrFail(lua, "eel.mod(5, 0)") == doctest::Approx(0.0));    // Divisor -> max(,1)
    CHECK(evalOrFail(lua, "eel.mod(7.4, 3.2)") == doctest::Approx(1.0)); // round: 7 % 3
}

TEST_CASE("LuaEngine: eel prelude — epsilon logic (1e-5)")
{
    LuaScriptEngine lua;
    CHECK(evalOrFail(lua, "eel.equal(1, 1.000001)") == doctest::Approx(1.0));
    CHECK(evalOrFail(lua, "eel.equal(1, 1.00002)") == doctest::Approx(0.0));
    CHECK(evalOrFail(lua, "eel.band(0.000001, 5)") == doctest::Approx(0.0)); // |x|<=eps false
    CHECK(evalOrFail(lua, "eel.band(1, 2)") == doctest::Approx(1.0));
    CHECK(evalOrFail(lua, "eel.bor(0, 0.5)") == doctest::Approx(1.0));
    CHECK(evalOrFail(lua, "eel.bnot(0.000005)") == doctest::Approx(1.0));
    CHECK(evalOrFail(lua, "eel.above(2, 1)") == doctest::Approx(1.0));
    CHECK(evalOrFail(lua, "eel.below(2, 1)") == doctest::Approx(0.0));
}

TEST_CASE("LuaEngine: eel prelude — sqrt/sign/sigmoid/toint/bit ops")
{
    LuaScriptEngine lua;
    CHECK(evalOrFail(lua, "eel.sqrt(-4)") == doctest::Approx(2.0));  // sqrt(|x|), never NaN
    CHECK(evalOrFail(lua, "eel.sign(-3.2)") == doctest::Approx(-1.0));
    CHECK(evalOrFail(lua, "eel.sign(0)") == doctest::Approx(0.0));
    CHECK(evalOrFail(lua, "eel.sigmoid(0, 1)") == doctest::Approx(0.5));
    CHECK(evalOrFail(lua, "eel.toint(2.6)") == doctest::Approx(3.0));
    CHECK(evalOrFail(lua, "eel.bitand(6.4, 3)") == doctest::Approx(2.0)); // round(6.4)=6, 6&3
    CHECK(evalOrFail(lua, "eel.bitor(5, 2)") == doctest::Approx(7.0));
}

TEST_CASE("LuaEngine: eel prelude — rand is an integer and can be seeded deterministically")
{
    LuaScriptEngine luaA;
    LuaScriptEngine luaB;
    luaA.seedRandom(42);
    luaB.seedRandom(42);

    // Same seed -> same sequence (own PRNG, no math.random)
    for (int k = 0; k < 5; ++k)
    {
        CHECK(evalOrFail(luaA, "rand(1000)") == doctest::Approx(evalOrFail(luaB, "rand(1000)")));
    }

    // Value range 0..x-1, integer (decision import analysis §10.1)
    for (int k = 0; k < 100; ++k)
    {
        const double r = evalOrFail(luaA, "rand(10)");
        CHECK(r >= 0.0);
        CHECK(r <= 9.0);
        CHECK(r == doctest::Approx(std::floor(r)));
    }
}

TEST_CASE("LuaEngine: eel prelude — megabuf local to the engine; index rules")
{
    LuaScriptEngine lua;
    CHECK(evalOrFail(lua, "eel.mbwrite(5, 3.5)") == doctest::Approx(3.5)); // assign semantics
    CHECK(evalOrFail(lua, "eel.mbread(5)") == doctest::Approx(3.5));
    CHECK(evalOrFail(lua, "eel.mbread(99)") == doctest::Approx(0.0));      // Default 0
    CHECK(evalOrFail(lua, "eel.mbread(5.00005)") == doctest::Approx(3.5)); // floor(i+1e-4)
    evalOrFail(lua, "eel.mbwrite(-1, 7)");                                  // out-of-range: No-op
    CHECK(evalOrFail(lua, "eel.mbread(-1)") == doctest::Approx(0.0));

    // Engine-local (= preset-local, decision §10.3): a second engine sees nothing
    LuaScriptEngine other;
    CHECK(evalOrFail(other, "eel.mbread(5)") == doctest::Approx(0.0));
}

TEST_CASE("LuaEngine: app-global atomic register set (decision §10.3)")
{
    LuaScriptEngine luaA;
    LuaScriptEngine luaB;
    CHECK(evalOrFail(luaA, "app.gset(3, 1.25)") == doctest::Approx(1.25));
    CHECK(evalOrFail(luaB, "app.gget(3)") == doctest::Approx(1.25));  // shared process-wide
    CHECK(evalOrFail(luaB, "app.gget(99)") == doctest::Approx(0.0));  // out-of-range -> 0
    evalOrFail(luaA, "app.gset(3, 0)");  // clean up (static — test isolation)
}

// =============================================================================
// Slot-Modell
// =============================================================================

TEST_CASE("LuaEngine: slots — Init once; Frame accumulates; env shared")
{
    LuaScriptEngine lua;
    REQUIRE(lua.compile(Slot::Init, "counter = 10", "t.init"));
    REQUIRE(lua.compile(Slot::Frame, "counter = counter + 1", "t.frame"));
    CHECK(lua.has(Slot::Init));
    CHECK_FALSE(lua.has(Slot::Point));

    REQUIRE(lua.run(Slot::Init));
    REQUIRE(lua.run(Slot::Frame));
    REQUIRE(lua.run(Slot::Frame));
    REQUIRE(lua.run(Slot::Frame));
    CHECK(lua.number("counter") == doctest::Approx(13.0));

    // An empty source clears the slot (no error)
    REQUIRE(lua.compile(Slot::Frame, "   \n", "t.frame"));
    CHECK_FALSE(lua.has(Slot::Frame));
}

TEST_CASE("LuaEngine: error handling — compile errors and switch-off at runtime")
{
    LuaScriptEngine lua;

    // Syntax error: the slot stays empty, lastError set
    CHECK_FALSE(lua.compile(Slot::Point, "x = = 2", "t.point"));
    CHECK_FALSE(lua.has(Slot::Point));
    CHECK_FALSE(lua.lastError().empty());

    // Runtime error: the slot deactivates itself (no error spam in the render loop).
    // error() is deliberately NOT available in the sandbox — calling
    // an unknown function (= 0.0 via __index) is itself the error.
    lua.clearError();
    REQUIRE(lua.compile(Slot::Point, "boom()", "t.point"));
    CHECK_FALSE(lua.run(Slot::Point));
    CHECK_FALSE(lua.has(Slot::Point));
    CHECK(lua.lastError().find("boom") != std::string::npos);
}

// =============================================================================
// Superscope Lua mode (germ cell)
// =============================================================================

namespace
{

/// execute() call with synthetic audio (constant waveform)
std::vector<lumi::modules::SuperscopePoint> runScope(lumi::modules::SuperscopeModule& scope,
                                                     float audioValue = 0.25f,
                                                     bool isBeat = false)
{
    std::vector<float> wave(64, audioValue);
    return scope.execute(wave.data(), wave.data(), wave.data(), wave.data(),
                         static_cast<int>(wave.size()), 800, 600, isBeat, 1.0f / 60.0f);
}

} // namespace

TEST_CASE("Superscope Lua: Point script delivers geometry and Frame script sets n")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPointCount(32);
    scope.setAspectCorrection(false);  // otherwise w/h=800/600 scales the x
    scope.setFrameCode("n = 16");
    scope.setPointCode("x = i*2 - 1; y = 0.5");
    scope.setLuaMode(true);

    const auto points = runScope(scope);
    CAPTURE(scope.lastScriptError());
    REQUIRE(points.size() == 16);  // the frame script has overwritten n
    CHECK(points.front().x == doctest::Approx(-1.0f));
    CHECK(points.back().x == doctest::Approx(1.0f).epsilon(0.01));
    for (const auto& pt : points)
    {
        // S46 finding A: the script y lives in AVS space (y+ = down) — the module
        // border translates to GL (y+ = up): script 0.5 -> point -0.5
        CHECK(pt.y == doctest::Approx(-0.5f).epsilon(0.01));
    }
    CHECK(scope.lastScriptError().empty());
}

TEST_CASE("Superscope Lua: script colors override the gradient")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPointCount(8);
    scope.setPointCode("x = i; y = 0; red = 1; green = 0; blue = 0");
    scope.setLuaMode(true);

    const auto points = runScope(scope);
    CAPTURE(scope.lastScriptError());
    REQUIRE_FALSE(points.empty());
    CHECK(points.front().r == doctest::Approx(1.0f));
    CHECK(points.front().g == doctest::Approx(0.0f));
    CHECK(points.front().b == doctest::Approx(0.0f));
}

TEST_CASE("Superscope Lua: v carries audio and variables persist across frames")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPointCount(8);
    scope.setInitCode("frames = 0");
    scope.setFrameCode("frames = frames + 1");
    scope.setPointCode("x = 0; y = v");
    scope.setLuaMode(true);

    runScope(scope, 0.75f);
    const auto points = runScope(scope, 0.75f);
    CAPTURE(scope.lastScriptError());
    REQUIRE_FALSE(points.empty());
    // S46 finding A: y=v ends up at -v via the AVS->GL border (script y+ = down)
    CHECK(points.front().y == doctest::Approx(-0.75f).epsilon(0.01));
    CHECK(scope.getVariable("frames") == doctest::Approx(2.0));
}

TEST_CASE("Superscope Lua: without a Point script the preset path takes over")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPreset(lumi::modules::SuperscopePreset::HorizontalScope);
    scope.setLuaMode(true);  // Lua on, but the preset code comes from loadPresetCode

    const auto points = runScope(scope, 0.5f);
    REQUIRE_FALSE(points.empty());
    // No dead screen: the points follow some geometry (not all 0)
    bool anyNonZero = false;
    for (const auto& pt : points)
    {
        if (std::fabs(pt.x) > 0.001f || std::fabs(pt.y) > 0.001f) anyNonZero = true;
    }
    CHECK(anyNonZero);
}

TEST_CASE("Superscope Lua: runtime error in the Point script -> fallback instead of a crash")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPointCount(8);
    scope.setPointCode("kaputt()");  // unknown function -> runtime error
    scope.setLuaMode(true);

    const auto points = runScope(scope);
    REQUIRE_FALSE(points.empty());  // Fallback geometry
    CHECK(scope.lastScriptError().find("kaputt") != std::string::npos);
}

TEST_CASE("Superscope Lua: builtin preset runs as an EEL script and t belongs to the script")
{
    // Regression (Session 32): the host must never overwrite `t` — the
    // preset strings accumulate it themselves (Spiral: Frame "t=t+0.015").
    lumi::modules::SuperscopeModule scope;
    scope.setPreset(lumi::modules::SuperscopePreset::Spiral);
    scope.setLuaMode(true);

    runScope(scope);
    runScope(scope);
    CAPTURE(scope.lastScriptError());
    CHECK(scope.lastScriptError().empty());
    // 2 frames x 0.015 — if t were clobbered by the host time, this would be ~2.0
    CHECK(scope.getVariable("t") == doctest::Approx(0.03));
}

TEST_CASE("Superscope Lua: preset variables do not collide with host names")
{
    // Regression (Session 32b): Lissajous used `b` (= host beat variable,
    // clobbered every frame) and Hypocycloid `R`+`r` (EEL/Lua are
    // case-insensitive -> the same variable, R-r=0 -> point collapse).

    // Lissajous: y must vary over i (fb frequency), not be constant
    {
        lumi::modules::SuperscopeModule scope;
        scope.setPreset(lumi::modules::SuperscopePreset::Lissajous);
        scope.setLuaMode(true);
        const auto points = runScope(scope, 0.0f);  // v=0 -> pure curve shape
        CAPTURE(scope.lastScriptError());
        REQUIRE_FALSE(points.empty());
        double minY = points.front().y;
        double maxY = points.front().y;
        for (const auto& pt : points)
        {
            minY = std::min(minY, pt.y);
            maxY = std::max(maxY, pt.y);
        }
        CHECK(maxY - minY > 0.5f);  // cos span ±0.8 — ~0 before the fix
        CHECK(scope.lastScriptError().empty());
    }

    // Hypocycloid: the points must not all lie on one spot
    {
        lumi::modules::SuperscopeModule scope;
        scope.setPreset(lumi::modules::SuperscopePreset::Hypocycloid);
        scope.setLuaMode(true);
        const auto points = runScope(scope, 0.0f);
        CAPTURE(scope.lastScriptError());
        REQUIRE_FALSE(points.empty());
        double minX = points.front().x;
        double maxX = points.front().x;
        for (const auto& pt : points)
        {
            minX = std::min(minX, pt.x);
            maxX = std::max(maxX, pt.x);
        }
        CHECK(maxX - minX > 0.1f);  // before the fix: a single point
        CHECK(scope.lastScriptError().empty());
    }
}

TEST_CASE("Superscope Lua: DNA has empty slots and falls back to C++")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPreset(lumi::modules::SuperscopePreset::DNA);
    scope.setLuaMode(true);

    const auto points = runScope(scope, 0.5f);
    CHECK(scope.lastScriptError().empty());
    REQUIRE_FALSE(points.empty());  // the native DNA geometry renders
}

TEST_CASE("Superscope Lua: param interface script.lua switches the mode")
{
    lumi::modules::SuperscopeModule scope;
    lumi::modules::ParamValue value;

    REQUIRE(scope.getParam("script.lua", value));
    CHECK(std::get<bool>(value) == false);

    REQUIRE(scope.setParam("script.lua", true));
    REQUIRE(scope.getParam("script.lua", value));
    CHECK(std::get<bool>(value) == true);
    CHECK(scope.luaMode());
}

// =============================================================================
// Performance (promise of the analysis: 1000 points × 60 fps << frame budget)
// =============================================================================

TEST_CASE("Superscope Lua: performance — 1000 points spiral script")
{
    lumi::modules::SuperscopeModule scope;
    scope.setPointCount(1000);
    scope.setPointCode(
        "r = 0.1 + i*0.7 + v*0.15; a = i*pi*8 + t*0.015; x = sin(a)*r; y = cos(a)*r");
    scope.setLuaMode(true);

    runScope(scope);  // Warm-up incl. compile/init

    constexpr int kFrames = 300;
    const auto start = std::chrono::steady_clock::now();
    for (int f = 0; f < kFrames; ++f)
    {
        runScope(scope);
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    const double msPerFrame =
        std::chrono::duration<double, std::milli>(elapsed).count() / kFrames;

    CAPTURE(scope.lastScriptError());
    MESSAGE("Superscope Lua: 1000 points -> " << msPerFrame << " ms/Frame");
    // The 60 fps budget is 16.7 ms; the analysis expects <1 ms — 5 ms as a robust bound
    CHECK(msPerFrame < 5.0);
}
