/**
 ****************************************************************************************
 * @file   test_NseelRandom.cpp
 * @brief  EEL rand() of the MilkDrop dialect (ns-eel2) against the ORIGINAL values
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * The expected values come from the original core: MilkdropRef with the measurement copy
 * `tools/MilkdropRef/patched/nseel-cfunc.c` and `MILKDROPREF_RAND_LOG`, the first
 * eight draws of a fresh process — drawn by `per_frame_init` of the preset
 * `martin - stratospheric turbulences` (arguments 100, 2, 5, 5, 6, 1, 10, 3).
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/NseelRandom.hpp"
#include "scripting/ScriptContext.hpp"
#include "visualizers/milkdrop/MilkdropPresetState.hpp"
#include "visualizers/milkdrop/MilkdropSerializer.hpp"

using lumi::scripting::NseelRandom;

TEST_CASE("NseelRandom: the first eight draws as in the original core")
{
    NseelRandom z;
    const double arg[8] = {100, 2, 5, 5, 6, 1, 10, 3};
    const double target[8] = {22.772551216, 0.681488381, 4.468258842, 4.747965192,
                            4.097453932,  0.673078214, 6.137211405, 1.572439322};
    for (int i = 0; i < 8; ++i)
    {
        CAPTURE(i);
        CHECK(z.rand(arg[i]) == doctest::Approx(target[i]).epsilon(1e-9));
    }
}

TEST_CASE("NseelRandom: decimal; rand(1) not always 0; limit floor(max(x;1))")
{
    NseelRandom z;
    int aboveHalf = 0;
    for (int i = 0; i < 1000; ++i)
    {
        const double v = z.rand(1.0);
        CHECK(v >= 0.0);
        CHECK(v <= 1.0);
        aboveHalf += v > 0.5 ? 1 : 0;
    }
    CHECK(aboveHalf > 400);  // uniformly distributed, not constant 0
    CHECK(aboveHalf < 600);
    // rand(0.3) and rand(1.9) both have the limit 1
    NseelRandom a;
    NseelRandom b;
    CHECK(a.rand(0.3) == doctest::Approx(b.rand(1.9)));
}

TEST_CASE("NseelRandom: reset = process start; stable across 624 draws")
{
    NseelRandom z;
    const double first = z.rand(100);
    for (int i = 0; i < 2000; ++i) (void)z.rand(1);  // Block change at 624
    z.reset();
    CHECK(z.rand(100) == doctest::Approx(first));
}

TEST_CASE("NseelRandom: preset switch script random — default Original; the previous way stays")
{
    lumi::milkdrop::PresetState a;
    CHECK(a.eelRandOriginal);  // Decision Patrik a (S80)
    a.eelRandOriginal = false;
    CHECK_FALSE(lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(a), nullptr)
                    .eelRandOriginal);
    // Legacy without the field: original
    QJsonObject old = lumi::milkdrop::presetToJson({});
    QJsonObject inner = old.value("preset").toObject();
    inner.remove("eelRandOriginal");
    old.insert("preset", inner);
    CHECK(lumi::milkdrop::presetFromJson(old, nullptr).eelRandOriginal);
}

TEST_CASE("NseelRandom: ScriptContext switches per context and reset() resets the stream")
{
    lumi::scripting::ScriptContext ctx;
    CHECK_FALSE(ctx.milkdropRand());
    ctx.setMilkdropRand(true);
    const double first = ctx.nextMilkRand(100);
    CHECK(first == doctest::Approx(22.772551216));
    ctx.reset();
    CHECK(ctx.nextMilkRand(100) == doctest::Approx(first));
}
