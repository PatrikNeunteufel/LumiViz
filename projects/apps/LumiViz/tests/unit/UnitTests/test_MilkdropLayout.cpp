/**
 ****************************************************************************************
 * @file   test_MilkdropLayout.cpp
 * @brief  Layout controls of the Milkdrop node (S80): linear/radial drift and
 *         softening per frame — calculation rule and storage
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * Proven on the image (probe `asset/calibration/milkdrop/drift/`): "Weicher Sog ↖"
 * reproduces the images from before the S80 fix bit-identically. This records the rule
 * behind it.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/milkdrop/MilkdropLayout.hpp"
#include "visualizers/milkdrop/MilkdropPresetState.hpp"
#include "visualizers/milkdrop/MilkdropSerializer.hpp"

#include <cmath>

using lumi::milkdrop::LayoutRun;
using lumi::milkdrop::nextOffset;
using lumi::milkdrop::polar;
using lumi::milkdrop::radialOffset;

namespace
{
constexpr double kPi = 3.14159265358979323846;
}

TEST_CASE("Layout: off = no offset in any frame")
{
    LayoutRun run;
    for (int i = 0; i < 20; ++i)
    {
        const auto v = nextOffset(run, 0.0, 0.0, 0.0);
        CHECK(v.u == 0.0);
        CHECK(v.v == 0.0);
    }
}

TEST_CASE("Layout: soft pull (0.7071 px at 135° + Soft 1) = +0.5 px per frame")
{
    // Before S80 the mesh added u += 0.5/w, v += 0.5/h — frame by frame. The
    // panel strength has four decimal places; polar() must nevertheless return exactly
    // −0.5/+0.5, otherwise the account tips over and the look is not bit-identical.
    const auto lin = polar(0.7071, 135.0 * kPi / 180.0);
    CHECK(lin.u == -0.5);
    CHECK(lin.v == 0.5);
    LayoutRun run;
    for (int i = 0; i < 50; ++i)
    {
        const auto v = nextOffset(run, lin.u, lin.v, 1.0);
        CHECK(v.u == doctest::Approx(0.5));
        CHECK(v.v == doctest::Approx(0.5));
    }
}

TEST_CASE("Layout: linear drift alone is sharp — only whole pixels and the sum is right")
{
    LayoutRun run;
    double sumU = 0.0;
    double sumV = 0.0;
    for (int i = 0; i < 40; ++i)
    {
        const auto v = nextOffset(run, 0.3, -1.25, 0.0);
        CHECK(v.u == std::floor(v.u));  // integer: no GL_LINEAR mixing
        CHECK(v.v == std::floor(v.v));
        sumU += v.u;
        sumV += v.v;
    }
    // Image to the right = tap u −; image down (−1.25) = tap v −
    CHECK(sumU == doctest::Approx(-0.3 * 40).epsilon(0.05));
    CHECK(sumV == doctest::Approx(-1.25 * 40).epsilon(0.05));
}

TEST_CASE("Layout: direction — 0° right; 90° up")
{
    const auto right = polar(1.0, 0.0);
    CHECK(right.u == doctest::Approx(1.0));
    CHECK(right.v == doctest::Approx(0.0));
    const auto top = polar(1.0, kPi / 2.0);
    CHECK(top.u == doctest::Approx(0.0));
    CHECK(top.v == doctest::Approx(1.0));
}

TEST_CASE("Layout: softening alone shifts nothing on average")
{
    LayoutRun run;
    double sum = 0.0;
    for (int i = 0; i < 10; ++i)
    {
        const auto v = nextOffset(run, 0.0, 0.0, 0.6);
        CHECK(std::abs(v.u) == doctest::Approx(0.3));
        sum += v.u;
    }
    CHECK(sum == doctest::Approx(0.0));
}

TEST_CASE("Layout: radial drift — outward; swirl; inward; the center rests")
{
    // Point to the right of the center (x right, y up). Tap: image to the right = u −.
    const auto outer = radialOffset(110.0, 50.0, 50.0, 50.0, 2.0, 0.0);
    CHECK(outer.u == doctest::Approx(-2.0));  // The image moves to the right (away)
    CHECK(outer.v == doctest::Approx(0.0));
    const auto vortex = radialOffset(110.0, 50.0, 50.0, 50.0, 2.0, kPi / 2.0);
    CHECK(vortex.u == doctest::Approx(0.0));
    CHECK(vortex.v == doctest::Approx(2.0));   // ↺: to the right of the center it goes up
    const auto inner = radialOffset(110.0, 50.0, 50.0, 50.0, 2.0, kPi);
    CHECK(inner.u == doctest::Approx(2.0));    // Suction: back to the center
    // Same speed regardless of the distance (unlike zoom)
    const auto nearest = radialOffset(52.0, 50.0, 50.0, 50.0, 2.0, 0.0);
    CHECK(nearest.u == doctest::Approx(-2.0));
    const auto center = radialOffset(50.0, 50.0, 50.0, 50.0, 2.0, 0.0);
    CHECK(center.u == 0.0);
    CHECK(center.v == 0.0);
}

TEST_CASE("Layout: save/load; missing fields = off; strengths clamped")
{
    lumi::milkdrop::PresetState a;
    a.layoutLinOn = true;
    a.layoutLinStrength = 0.7071;
    a.layoutLinDirection = 135.0;
    a.layoutRadOn = true;
    a.layoutRadStrength = 1.5;
    a.layoutRadAngle = 90.0;
    a.layoutRadCx = 0.25;
    a.layoutRadCy = 0.75;
    a.layoutSmoothOn = true;
    a.layoutSmooth = 0.75;
    const auto b = lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(a), nullptr);
    CHECK(b.layoutLinOn);
    CHECK(b.layoutLinStrength == doctest::Approx(0.7071));
    CHECK(b.layoutLinDirection == doctest::Approx(135.0));
    CHECK(b.layoutRadOn);
    CHECK(b.layoutRadStrength == doctest::Approx(1.5));
    CHECK(b.layoutRadAngle == doctest::Approx(90.0));
    CHECK(b.layoutRadCx == doctest::Approx(0.25));
    CHECK(b.layoutRadCy == doctest::Approx(0.75));
    CHECK(b.layoutSmoothOn);
    CHECK(b.layoutSmooth == doctest::Approx(0.75));

    // Legacy without the fields: true to the original (everything off)
    const auto old =
        lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson({}), nullptr);
    CHECK_FALSE(old.layoutLinOn);
    CHECK_FALSE(old.layoutRadOn);
    CHECK_FALSE(old.layoutSmoothOn);

    lumi::milkdrop::PresetState excessive;
    excessive.layoutLinStrength = 9.0;
    CHECK(lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(excessive), nullptr)
              .layoutLinStrength == doctest::Approx(4.0));
}
