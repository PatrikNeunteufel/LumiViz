/**
 ****************************************************************************************
 * @file   test_ParamScript.cpp
 * @brief  The track D contract: value in, run the slot, value out again
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 *
 * @details
 * `MultiEffectVisualizer::runParamScript` always does the same for 47 renderers:
 * frame copy into the engine (`setNumber`), run Init/Frame/Beat, fetch the value
 * back (`number`). The field probes from track E (S54) showed that NOTHING
 * arrives in the end — for six of six checked node types.
 *
 * This test rebuilds exactly this sequence GL-free. It thereby separates the two
 * possible causes:
 * | Test red  | the engine/transpiler interface does not carry the value |
 * | Test green| then it is the render path, not the script foundation |
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/ScriptSlotHost.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QJsonObject>
#include <QStringList>

using lumi::scripting::ScriptSlotHost;
using Slot = ScriptSlotHost::Slot;

TEST_CASE("Strand D: the Frame slot writes a preset variable back")
{
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "quality = 3");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());
    REQUIRE(host.has(Slot::Frame));

    // Exactly the order from runParamScript: preset the values first, then run.
    host.engine().setNumber("quality", 1.0);
    CHECK(host.run(Slot::Frame));
    CHECK_MESSAGE(host.engine().number("quality") == doctest::Approx(3.0),
                  "slot ran but the value did not come back — "
                      << host.lastError());
}

TEST_CASE("Strand D: the slot READS the preset value")
{
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "quality = quality * 2");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());

    host.engine().setNumber("quality", 5.0);
    CHECK(host.run(Slot::Frame));
    CHECK(host.engine().number("quality") == doctest::Approx(10.0));
}

TEST_CASE("Strand D: the Init slot sets a start value that the frames carry on")
{
    // Decision Patrik S54. This rebuilds the order from
    // runParamScript INCLUDING the carrying forward: preset from the params only in the
    // first frame, after that from the held state.
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Init, "quality = 10");
    host.setSource(Slot::Frame, "quality = quality + 1");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());

    const double fromParams = 50.0;  // the control value
    double status = fromParams;

    for (int frame = 0; frame < 3; ++frame)
    {
        host.engine().setNumber("quality", status);
        if (frame == 0) CHECK(host.run(Slot::Init));
        CHECK(host.run(Slot::Frame));
        status = host.engine().number("quality");
    }

    // Init 50 -> 10, then three frames +1. Without carrying forward this would be 51:
    // every frame would start at 50 again and Init would have no effect.
    CHECK(status == doctest::Approx(13.0));
}

TEST_CASE("Import fidelity: a preset may define `pi` itself")
{
    // Finding Patrik S54: `$PI` came to AVS only later — older presets
    // set `pi` by hand. In the corpus (…\VisualsPresets, 3586 .avs) 629 presets
    // do that, more than the 469 that use `$PI`. The values
    // diverge (3.14159 · 3.1415 · 3.141592654), and 20 presets do not mean the
    // circle constant at all by `pi` (`pi=2`, `pi=22`).
    //
    // Our prelude presets `pi`. If the preset does NOT overwrite it,
    // all 629 compute with a different number than their author wanted — and the
    // 20 with `pi=2` compute completely wrong.
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "pi = 3.14159; x = pi * 2");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());
    REQUIRE(host.run(Slot::Frame));

    CHECK_MESSAGE(host.engine().number("pi") == doctest::Approx(3.14159),
                  "the prelude constant cannot be overridden");
    CHECK(host.engine().number("x") == doctest::Approx(6.28318));
}

TEST_CASE("Import fidelity: without an own assignment `pi` stays the circle constant")
{
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "x = pi");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());
    REQUIRE(host.run(Slot::Frame));
    CHECK(host.engine().number("x") == doctest::Approx(3.14159265358979));
}

TEST_CASE("Strand D: a broken script reports an error")
{
    // The probe with deliberate nonsense stayed silent in operation (S54). An
    // error MUST be queryable, otherwise such a thing is never noticed.
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "!!! kein gueltiges EEL !!!");
    const bool ok = host.compileAll();
    CHECK_FALSE(ok);
    CHECK_FALSE(host.lastError().empty());
}

TEST_CASE("Old name: `bilinear` in an existing .lvfx is still read")
{
    // `bilinear` was called that until S54 and was therefore the only one of the six
    // subpixel fields that was not wired up. Existing files must not break
    // on renaming — and the default now follows the original:
    // Distance Modifier OFF (r_ddm.cpp:210), Dynamic Shift ON (r_shift.cpp:127).
    using namespace lumi::multieffect;
    QStringList report;

    QJsonObject old;
    old["type"] = "dynamicDistanceModifier";
    old["bilinear"] = true;          // Old name, value different from the default
    const ChainNode a = nodeFromJson(old, &report);
    CHECK(std::get<DynamicDistanceModifierParams>(a.params).subpixel);

    QJsonObject without;
    without["type"] = "dynamicDistanceModifier";
    const ChainNode b = nodeFromJson(without, &report);
    CHECK_FALSE(std::get<DynamicDistanceModifierParams>(b.params).subpixel);

    QJsonObject shift;
    shift["type"] = "dynamicShift";
    const ChainNode c = nodeFromJson(shift, &report);
    CHECK(std::get<DynamicShiftParams>(c.params).subpixel);

    // Only the original name is written anew.
    const QJsonObject outputJson = nodeToJson(b);
    CHECK(outputJson.contains("subpixel"));
    CHECK_FALSE(outputJson.contains("bilinear"));
}

TEST_CASE("Set Render Mode: adjustAlpha and script survive saving")
{
    // Until S79 the serializer did not write `adjustAlpha` — the reader knew the
    // key, a saved value silently fell back to 128. With the
    // default 128 no round trip notices that, hence a non-default value.
    using namespace lumi::multieffect;
    ChainNode n;
    SetRenderModeParams p;
    p.adjustAlpha = 37;
    p.frameCode = "linewidth = 1 + bass*4";
    n.params = p;

    QStringList report;
    const ChainNode back = nodeFromJson(nodeToJson(n), &report);
    const auto& q = std::get<SetRenderModeParams>(back.params);
    CHECK(q.adjustAlpha == 37);
    CHECK(q.frameCode == "linewidth = 1 + bass*4");
}
