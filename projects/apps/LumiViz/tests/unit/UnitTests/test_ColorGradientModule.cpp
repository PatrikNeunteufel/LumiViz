/**
 ****************************************************************************************
 * @file   test_ColorGradientModule.cpp
 * @brief  Unit tests for the ColorGradientModule (safety net for phase 4:
 *         gradient behavior and serialization must stay stable across the
 *         rebuild of the config pipeline)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/modules/ColorGradientModule.hpp"

#include <QTemporaryDir>

using namespace lumi::modules;
using doctest::Approx;

namespace
{

Color4f red()  { return Color4f{1.0f, 0.0f, 0.0f, 1.0f}; }
Color4f blue() { return Color4f{0.0f, 0.0f, 1.0f, 1.0f}; }

} // namespace

// =============================================================================
// Solid & Sampling
// =============================================================================

TEST_CASE("ColorGradientModule: Solid mode returns the solid color for every t")
{
    ColorGradientModule g;
    g.setMode(GradientMode::Solid);
    g.setSolidColor(0.2f, 0.4f, 0.6f, 0.8f);

    for (float t : {0.0f, 0.3f, 1.0f})
    {
        auto c = g.sample(t);
        CHECK(c[0] == Approx(0.2f));
        CHECK(c[1] == Approx(0.4f));
        CHECK(c[2] == Approx(0.6f));
        CHECK(c[3] == Approx(0.8f));
    }
}

TEST_CASE("ColorGradientModule: clearStops holds the minimum stops invariant (>= 2)")
{
    ColorGradientModule g;
    g.clearStops();
    // ensureMinimumStops(): a gradient never has fewer than 2 stops
    CHECK(g.stopCount() == 2);
}

TEST_CASE("ColorGradientModule: linear gradient interpolates between the stops")
{
    ColorGradientModule g;
    g.setMode(GradientMode::Linear);
    g.clearStops(); // leaves 2 default stops -> replace via updateStop
    g.updateStop(0, 0.0f, red());
    g.updateStop(1, 1.0f, blue());
    REQUIRE(g.stopCount() == 2);

    auto start = g.sample(0.0f);
    CHECK(start[0] == Approx(1.0f));
    CHECK(start[2] == Approx(0.0f));

    auto end = g.sample(1.0f);
    CHECK(end[0] == Approx(0.0f));
    CHECK(end[2] == Approx(1.0f));

    auto mid = g.sample(0.5f); // default midpoint 0.5 -> linear middle
    CHECK(mid[0] == Approx(0.5f).epsilon(0.05));
    CHECK(mid[2] == Approx(0.5f).epsilon(0.05));
}

TEST_CASE("ColorGradientModule: stops are kept sorted by position")
{
    ColorGradientModule g;
    g.clearStops(); // 2 default stops at 0.0 and 1.0
    g.addStop(0.5f, Color4f{0.0f, 1.0f, 0.0f, 1.0f});

    const auto& stops = g.stops();
    REQUIRE(stops.size() == 3);
    CHECK(stops[0].position == Approx(0.0f));
    CHECK(stops[1].position == Approx(0.5f));
    CHECK(stops[2].position == Approx(1.0f));
}

TEST_CASE("ColorGradientModule: midpoint round trip (set/get)")
{
    ColorGradientModule g;
    g.clearStops();
    g.updateStop(0, 0.0f, red());
    g.updateStop(1, 1.0f, blue());

    g.setMidpoint(0, 0.25f);
    CHECK(g.midpoint(0) == Approx(0.25f));
}

// =============================================================================
// Serialization — the centerpiece for phase 4
// =============================================================================

TEST_CASE("ColorGradientModule: toJson/fromJson round trip keeps the configuration")
{
    ColorGradientModule original;
    original.setMode(GradientMode::Linear);
    original.setAngle(42.5f);
    original.clearStops();
    original.updateStop(0, 0.0f, red());
    original.updateStop(1, 1.0f, blue());
    original.addStop(0.7f, Color4f{0.1f, 0.9f, 0.3f, 0.5f});
    original.setMidpoint(0, 0.3f);

    const std::string json = original.toJson();
    REQUIRE_FALSE(json.empty());

    ColorGradientModule restored;
    REQUIRE(restored.fromJson(json));

    CHECK(restored.mode() == GradientMode::Linear);
    CHECK(restored.angle() == Approx(42.5f));
    REQUIRE(restored.stopCount() == 3);
    CHECK(restored.stops()[1].position == Approx(0.7f));
    CHECK(restored.stops()[1].color[1] == Approx(0.9f));
    CHECK(restored.stops()[1].color[3] == Approx(0.5f));
    CHECK(restored.midpoint(0) == Approx(0.3f));

    // Semantics check: identical sampling
    for (float t : {0.0f, 0.35f, 0.7f, 1.0f})
    {
        auto a = original.sample(t);
        auto b = restored.sample(t);
        for (int i = 0; i < 4; ++i)
            CHECK(a[i] == Approx(b[i]));
    }
}

TEST_CASE("ColorGradientModule: getParam returns a value for every declared parameter")
{
    ColorGradientModule g;

    for (const auto& desc : g.paramDescs())
    {
        ParamValue v;
        CAPTURE(desc.id);
        CHECK(g.getParam(desc.id, v));
        // Round trip: setting the same value must be accepted
        CHECK(g.setParam(desc.id, v));
    }
}

// =============================================================================
// Presets (user preset directory redirected to temp!)
// =============================================================================

TEST_CASE("ColorGradientModule: save/load/delete a user preset")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    ColorGradientModule::setUserPresetsDirectory(tmp.path().toStdString());

    ColorGradientModule g;
    g.setMode(GradientMode::Radial);
    g.clearStops();
    g.updateStop(0, 0.0f, red());
    g.updateStop(1, 1.0f, blue());
    g.savePreset("UnitTestPreset");

    auto names = g.presetNames();
    CHECK(std::find(names.begin(), names.end(), "UnitTestPreset") != names.end());

    ColorGradientModule other;
    other.loadPreset("UnitTestPreset");
    CHECK(other.mode() == GradientMode::Radial);
    CHECK(other.stopCount() == 2);

    CHECK(g.deletePreset("UnitTestPreset"));
    auto after = g.presetNames();
    CHECK(std::find(after.begin(), after.end(), "UnitTestPreset") == after.end());
}
