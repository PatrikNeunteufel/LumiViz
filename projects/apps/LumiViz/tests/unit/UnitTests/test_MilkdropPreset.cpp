/**
 ****************************************************************************************
 * @file   test_MilkdropPreset.cpp
 * @brief  Tests for the .milk->PresetState translator (import phase roadmap 6, M3):
 *         original defaults (CState::Default), key mapping, plus corpus smoke
 *         (translate + per_frame/per_pixel transpile coverage, GL-free)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "CorpusFolder.hpp"

#include <EelTranspiler.hpp>
#include <MilkParser.hpp>

#include "visualizers/MilkdropVisualizer.hpp"
#include "visualizers/milkdrop/MilkdropBlur.hpp"
#include "visualizers/milkdrop/MilkdropPresetState.hpp"

#include <QString>
#include <QStringList>

#include <cmath>
#include <filesystem>
#include <map>
#include <string>

using lumi::milk::parse;
using lumi::milk::parseFile;
using lumi::milkdrop::PresetState;
using lumi::milkdrop::translate;

namespace {

std::filesystem::path repoRoot()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 7; ++i) p = p.parent_path();
    return p;
}

} // namespace

TEST_CASE("MilkdropTranslator: an empty preset carries the original defaults")
{
    const auto r = parse("[preset00]\nfRating=3.0\n");
    REQUIRE(r.ok);
    const PresetState s = translate(r);
    // CState::Default (state.cpp:536-680)
    CHECK(s.decay == doctest::Approx(0.98));
    CHECK(s.gammaAdj == doctest::Approx(2.0));
    CHECK(s.videoEchoZoom == doctest::Approx(2.0));
    CHECK(s.texWrap);
    CHECK(s.maximizeWaveColor);
    CHECK(s.waveAlpha == doctest::Approx(0.8));
    CHECK(s.waveSmoothing == doctest::Approx(0.75));
    CHECK(s.zoom == doctest::Approx(1.0));
    CHECK(s.warp == doctest::Approx(1.0));
    CHECK(s.cx == doctest::Approx(0.5));
    CHECK(s.obSize == doctest::Approx(0.01));
    CHECK(s.ibR == doctest::Approx(0.25));
    CHECK(s.mvX == doctest::Approx(12.0));
    CHECK(s.mvL == doctest::Approx(0.9));
    CHECK(s.perFrame.empty());
    CHECK(s.generation == 1);
}

TEST_CASE("MilkdropTranslator: key mapping (file keys -> state fields)")
{
    const auto r = parse("MILKDROP_PRESET_VERSION=201\n"
                         "PSVERSION=2\n"
                         "[preset00]\n"
                         "fDecay=0.950\n"
                         "fGammaAdj=1.500\n"
                         "nVideoEchoOrientation=3\n"
                         "nWaveMode=6\n"
                         "bAdditiveWaves=1\n"
                         "bTexWrap=0\n"
                         "fWaveParam=-0.4\n"
                         "zoom=1.046\n"
                         "rot=0.020\n"
                         "warp=0.198\n"
                         "sx=0.990\n"
                         "wave_r=0.650\n"
                         "ob_size=0.005\n"
                         "ib_a=0.900\n"
                         "nMotionVectorsX=64.0\n"
                         "mv_l=0.850\n"
                         "per_frame_1=q1=bass;\n"
                         "per_pixel_1=rot=rot+0.01;\n");
    REQUIRE(r.ok);
    const PresetState s = translate(r);
    CHECK(s.decay == doctest::Approx(0.95));
    CHECK(s.gammaAdj == doctest::Approx(1.5));
    CHECK(s.videoEchoOrientation == 3);
    CHECK(s.waveMode == 6);
    CHECK(s.additiveWaves);
    CHECK_FALSE(s.texWrap);
    CHECK(s.waveMystery == doctest::Approx(-0.4));
    CHECK(s.zoom == doctest::Approx(1.046));
    CHECK(s.rot == doctest::Approx(0.02));
    CHECK(s.warp == doctest::Approx(0.198));
    CHECK(s.sx == doctest::Approx(0.99));
    CHECK(s.waveR == doctest::Approx(0.65));
    CHECK(s.obSize == doctest::Approx(0.005));
    CHECK(s.ibA == doctest::Approx(0.9));
    CHECK(s.mvX == doctest::Approx(64.0));
    CHECK(s.mvL == doctest::Approx(0.85));
    CHECK(s.perFrame == "q1=bass;");
    CHECK(s.perPixel == "rot=rot+0.01;");
    CHECK(s.generation == 2);
    CHECK(s.psVersion == 2);
}

TEST_CASE("MilkdropTranslator: Waves/Shapes with original defaults (M4)")
{
    const auto r = parse("[preset00]\n"
                         "wavecode_1_enabled=1\n"
                         "wavecode_1_samples=256\n"
                         "wavecode_1_bSpectrum=1\n"
                         "wavecode_1_scaling=2.5\n"
                         "wave_1_per_point1=x=sample;\n"
                         "shapecode_2_enabled=1\n"
                         "shapecode_2_sides=32\n"
                         "shapecode_2_num_inst=5\n"
                         "shapecode_2_textured=1\n"
                         "shape_2_init1=t1=3;\n");
    REQUIRE(r.ok);
    const PresetState s = translate(r);

    REQUIRE(s.waves.size() == 1);
    const auto& w = s.waves[0];
    CHECK(w.index == 1);
    CHECK(w.enabled);
    CHECK(w.samples == 256);
    CHECK(w.spectrum);
    CHECK(w.scaling == doctest::Approx(2.5));
    CHECK(w.smoothing == doctest::Approx(0.5));  // Default (state.cpp:599)
    CHECK(w.pointCode == "x=sample;");

    REQUIRE(s.shapes.size() == 1);
    const auto& sh = s.shapes[0];
    CHECK(sh.index == 2);
    CHECK(sh.sides == 32);
    CHECK(sh.instances == 5);
    CHECK(sh.textured);
    CHECK(sh.rad == doctest::Approx(0.1));       // Default (state.cpp:621)
    CHECK(sh.borderA == doctest::Approx(0.1));   // Default (state.cpp:634)
    CHECK(sh.initCode == "t1=3;");
}

// =============================================================================
// Corpus smoke: translate + transpile coverage (fails without the folders, see CorpusFolder.hpp)
// =============================================================================

TEST_CASE("MilkdropTranslator: corpus translated + Milk code transpiled")
{
    struct Corpus
    {
        const char* label;
        std::filesystem::path dir;
        int minFiles;
    };
    const Corpus corpora[3] = {
        // Calibration presets are committed — they MUST always run cleanly
        {"calibration", repoRoot() / "asset" / "calibration" / "milkdrop", 18},
        {"Milkdrop3", repoRoot() / "asset" / "Milkdrop3" / "presets", 352},
        {"winamp", repoRoot().parent_path() / "ref-2026-08-07" / "winamp_orig" / "Src" / "resources" /
                       "data" / "Milkdrop2" / "presets", 558},
    };

    for (const Corpus& corpus : corpora)
    {
        if (!testcorpus::available(corpus.label, corpus.dir, ".milk")) continue;
        int files = 0;
        int withFrameCode = 0;
        int frameOk = 0;
        int withPixelCode = 0;
        int pixelOk = 0;
        std::string firstError;
        std::map<std::string, int> errorKinds;
        for (const auto& entry : std::filesystem::recursive_directory_iterator(corpus.dir))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".milk") continue;
            CAPTURE(entry.path().filename().string());
            const auto parsed = parseFile(entry.path());
            REQUIRE(parsed.ok);
            const PresetState s = translate(parsed);
            ++files;
            // Plausibility: finite + not absurd (the corpus contains legitimate
            // extreme values such as fDecay=0 and zoom=100!)
            CHECK(std::isfinite(s.decay));
            CHECK(s.decay >= 0.0);
            CHECK(std::isfinite(s.zoom));
            CHECK(std::fabs(s.zoom) <= 1000.0);

            if (!s.perFrame.empty())
            {
                ++withFrameCode;
                const auto t = lumi::eel::transpile(s.perFrame, lumi::eel::Dialect::Milkdrop);
                if (t.ok)
                {
                    ++frameOk;
                }
                else
                {
                    if (firstError.empty())
                    {
                        firstError = entry.path().filename().string() + ": " + t.error;
                    }
                    // Bundle the kind of error without its position (cut off "Line N: ")
                    std::string kind = t.error;
                    if (const auto pos = kind.find(": "); pos != std::string::npos)
                    {
                        kind = kind.substr(pos + 2);
                    }
                    ++errorKinds[kind];
                }
            }
            if (!s.perPixel.empty())
            {
                ++withPixelCode;
                const auto t = lumi::eel::transpile(s.perPixel, lumi::eel::Dialect::Milkdrop);
                if (t.ok) ++pixelOk;
            }
        }
        std::string kinds;
        for (const auto& [kind, count] : errorKinds)
        {
            kinds += " | " + kind + " x" + std::to_string(count);
        }
        MESSAGE(std::string(corpus.label), ": ", files, " presets translated; per_frame ",
                frameOk, "/", withFrameCode, " transpile ok, per_pixel ", pixelOk, "/",
                withPixelCode,
                (firstError.empty() ? std::string() : "; 1st error: " + firstError), kinds);
        CHECK(files >= corpus.minFiles);
        // Regression guard: the Milk dialect coverage must not collapse;
        // the committed calibration set must run to 100 %
        if (std::string(corpus.label) == "calibration")
        {
            CHECK(frameOk == withFrameCode);
            CHECK(pixelOk == withPixelCode);
        }
        else
        {
            if (withFrameCode > 0) CHECK(frameOk >= withFrameCode * 90 / 100);
            if (withPixelCode > 0) CHECK(pixelOk >= withPixelCode * 90 / 100);
        }
    }
}

// =============================================================================
// M5: blur control keys + blur pyramid mathematics (MilkdropBlur.hpp)
// =============================================================================

TEST_CASE("MilkdropTranslator: blur keys b1n/b1x/../b1ed with original defaults")
{
    const auto defaults = parse("[preset00]\nfRating=3.0\n");
    REQUIRE(defaults.ok);
    const PresetState d = translate(defaults);
    CHECK(d.blur1Min == doctest::Approx(0.0));
    CHECK(d.blur1Max == doctest::Approx(1.0));
    CHECK(d.blur3Max == doctest::Approx(1.0));
    CHECK(d.blur1EdgeDarken == doctest::Approx(0.25));

    const auto r = parse("[preset00]\n"
                         "b1n=0.100\nb2n=0.200\nb3n=0.300\n"
                         "b1x=0.900\nb2x=0.800\nb3x=0.700\n"
                         "b1ed=0.500\n");
    REQUIRE(r.ok);
    const PresetState s = translate(r);
    CHECK(s.blur1Min == doctest::Approx(0.1));
    CHECK(s.blur2Min == doctest::Approx(0.2));
    CHECK(s.blur3Min == doctest::Approx(0.3));
    CHECK(s.blur1Max == doctest::Approx(0.9));
    CHECK(s.blur2Max == doctest::Approx(0.8));
    CHECK(s.blur3Max == doctest::Approx(0.7));
    CHECK(s.blur1EdgeDarken == doctest::Approx(0.5));
}

TEST_CASE("MilkdropTranslator: shader classification hangs on the PresetState")
{
    const auto r = parse("[preset00]\n"
                         "warp_1=`shader_body\n"
                         "warp_2=`{\n"
                         "warp_3=`ret = tex2D( sampler_main, uv ).xyz;\n"
                         "warp_4=`ret *= 0.97; //or try: ret -= 0.004;\n"
                         "warp_5=`}\n"
                         "comp_1=`shader_body\n"
                         "comp_2=`{\n"
                         "comp_3=`ret = tex2D(sampler_main, uv).xyz;\n"
                         "comp_4=`ret *= 1.50; //gamma\n"
                         "comp_5=`ret += GetBlur1(uv);\n"
                         "comp_6=`}\n");
    REQUIRE(r.ok);
    const PresetState s = translate(r);
    CHECK(s.warpInfo.shaderClass == lumi::milk::ShaderClass::Md1Default);
    CHECK(s.warpInfo.decayMul == doctest::Approx(0.97));
    CHECK(s.compInfo.shaderClass == lumi::milk::ShaderClass::Md1Plus);
    CHECK(s.compInfo.gain == doctest::Approx(1.5));
    CHECK(s.compInfo.blurAdd[0] == doctest::Approx(1.0));
    CHECK(s.compInfo.highestBlurLevel() == 1);
}

TEST_CASE("MilkdropBlur: kernel constants from the fixed weights w[8]")
{
    const auto kh = lumi::milkdrop::blurKernelH();
    CHECK(kh.w1 == doctest::Approx(7.8f));
    CHECK(kh.w2 == doctest::Approx(6.4f));
    CHECK(kh.w3 == doctest::Approx(3.1f));
    CHECK(kh.w4 == doctest::Approx(1.0f));
    CHECK(kh.d1 == doctest::Approx(2.0f * 3.8f / 7.8f));
    CHECK(kh.d4 == doctest::Approx(6.0f + 2.0f * 0.3f / 1.0f));
    CHECK(kh.wDiv == doctest::Approx(0.5f / (7.8f + 6.4f + 3.1f + 1.0f)));

    const auto kv = lumi::milkdrop::blurKernelV();
    CHECK(kv.w1 == doctest::Approx(14.2f));
    CHECK(kv.w2 == doctest::Approx(4.1f));
    CHECK(kv.d1 == doctest::Approx(2.0f * 6.4f / 14.2f));
    CHECK(kv.d2 == doctest::Approx(2.0f + 2.0f * 1.0f / 4.1f));
    CHECK(kv.wDiv == doctest::Approx(1.0f / ((14.2f + 4.1f) * 2.0f)));
}

TEST_CASE("MilkdropBlur: safe ranges — monotony and collapse of narrow gaps")
{
    using lumi::milkdrop::computeSafeBlurRanges;

    // Default 0..1 stays untouched, the following levels clamp into their predecessor
    const auto r = computeSafeBlurRanges({0.0f, -0.5f, 0.2f}, {1.0f, 2.0f, 0.9f});
    CHECK(r.min[0] == doctest::Approx(0.0f));
    CHECK(r.max[0] == doctest::Approx(1.0f));
    CHECK(r.min[1] == doctest::Approx(0.0f));   // -0.5 -> max(min0, ...)
    CHECK(r.max[1] == doctest::Approx(1.0f));   // 2.0 -> min(max0, ...)
    CHECK(r.min[2] == doctest::Approx(0.2f));
    CHECK(r.max[2] == doctest::Approx(0.9f));

    // a narrow gap collapses to one point (reference behavior, PORT note)
    const auto c = computeSafeBlurRanges({0.5f, 0.0f, 0.0f}, {0.55f, 1.0f, 1.0f});
    CHECK(c.min[0] == doctest::Approx(0.475f));
    CHECK(c.max[0] == doctest::Approx(0.475f));

    // the guard turns that into a finite extreme contrast instead of inf/NaN
    const auto s = lumi::milkdrop::computeBlurPassScales(c);
    CHECK(s.scale[0] == doctest::Approx(1024.0f));
    CHECK(std::isfinite(s.bias[0]));
}

TEST_CASE("MilkdropBlur: chain of texture sizes (reference example 1024)")
{
    const auto sizes = lumi::milkdrop::blurTextureSizes(1024, 768);
    // main 1024 -> 512, 256 (blur1), 128, 128 (blur2), 64, 64 (blur3)
    CHECK(sizes[0][0] == 512);
    CHECK(sizes[0][1] == 384);
    CHECK(sizes[1][0] == 256);
    CHECK(sizes[1][1] == 192);
    CHECK(sizes[2][0] == 128);
    CHECK(sizes[3][0] == 128);
    CHECK(sizes[4][0] == 64);
    CHECK(sizes[5][0] == 64);
    CHECK(sizes[5][1] == 48);

    // Minimum size 16 + rounding (width /16, height /4)
    const auto tiny = lumi::milkdrop::blurTextureSizes(40, 40);
    CHECK(tiny[5][0] >= 16);
    CHECK(tiny[5][0] % 16 == 0);
    CHECK(tiny[5][1] % 4 == 0);
}

TEST_CASE("MilkdropTranslator: sprite sections (MilkDrop2077) → SpriteState")
{
    const auto r = parse("[preset00]\n"
                         "fDecay=0.96\n"
                         "[SPRITE2_BEGIN]\n"
                         "SpriteName=sprites\\Jello1.png\n"
                         "SpriteColorKey=0x102030\n"
                         "SpriteLayer=1\n"
                         "SpriteBlend=7\n"
                         "SpriteAlpha=0.5\n"
                         "SpriteBurn=1\n"
                         "SpriteX=0.25\n"
                         "SpriteY=0.75\n"
                         "SpriteSX=-0.8\n"
                         "SpriteSY=0.8\n"
                         "SpriteRot=1.5\n"
                         "SpriteSpeed=2.0\n"
                         "SpriteRepeatX=3.0\n"
                         "SpriteRepeatY=4.0\n"
                         "code_1=x=0.5+0.1*sin(time);\n"
                         "code_2=a=1.0;\n"
                         "[SPRITE2_END]\n"
                         "[SPRITE1_BEGIN]\n"
                         "SpriteName=b.png\n"
                         "SpriteLayer=0\n"
                         "[SPRITE1_END]\n");
    REQUIRE(r.ok);
    REQUIRE(r.sprites.size() == 2);
    const PresetState s = translate(r);
    REQUIRE(s.sprites.size() == 2);

    // Layer sorting: layer 0 (sprite 1, later in the file) draws first
    CHECK(s.sprites[0].index == 1);
    CHECK(s.sprites[0].layer == 0);
    CHECK(s.sprites[0].imageName == "b.png");

    const auto& sp = s.sprites[1];
    CHECK(sp.index == 2);
    CHECK(sp.imageName == "sprites\\Jello1.png");
    CHECK(sp.colorKey == 0x102030u);
    CHECK(sp.layer == 1);
    CHECK(sp.blendMode == 4);  // The reference clamps to 0..4 (milkdropfs.cpp:3552)
    CHECK(sp.alpha == doctest::Approx(0.5));
    CHECK(sp.burn == doctest::Approx(1.0));
    CHECK(sp.x == doctest::Approx(0.25));
    CHECK(sp.y == doctest::Approx(0.75));
    CHECK(sp.sx == doctest::Approx(-0.8));
    CHECK(sp.sy == doctest::Approx(0.8));
    CHECK(sp.rot == doctest::Approx(1.5));
    CHECK(sp.speed == doctest::Approx(2.0));
    CHECK(sp.repeatX == doctest::Approx(3.0));
    CHECK(sp.repeatY == doctest::Approx(4.0));
    CHECK(sp.code.find("sin(time)") != std::string::npos);
    CHECK(sp.code.find("a=1.0") != std::string::npos);
}

// Session 41 regression: in the C2 rebuild the tryTranspile CALLS in
// prepareCustomShaders were lost — the custom GLSL sources stayed empty and
// every preset silently ran in the MD1 fallback. This gate checks the LOADING PATH
// (loadMilkFile → applyState → prepareCustomShaders), not the transpiler.
TEST_CASE("MilkdropVisualizer: c1 calibration presets fill the custom GLSL sources")
{
    const std::filesystem::path dir =
        repoRoot() / "asset" / "calibration" / "milkdrop" / "c1";
    REQUIRE(std::filesystem::exists(dir));

    int customShaders = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir))
    {
        if (!entry.is_regular_file() || entry.path().extension() != ".milk") continue;
        MilkdropVisualizer viz;
        QStringList report;
        REQUIRE_MESSAGE(
            viz.loadMilkFile(QString::fromStdWString(entry.path().wstring()), &report),
            entry.path().filename().string());

        const std::string name = entry.path().filename().string();
        const auto& s = viz.presetState();
        if (s.warpInfo.shaderClass == lumi::milk::ShaderClass::Custom)
        {
            ++customShaders;
            CHECK_MESSAGE(!viz.warpCustomSource().empty(),
                          name, ": warp classified as Custom but the GLSL source is empty");
        }
        if (s.compInfo.shaderClass == lumi::milk::ShaderClass::Custom)
        {
            ++customShaders;
            CHECK_MESSAGE(!viz.compCustomSource().empty(),
                          name, ": comp classified as Custom but the GLSL source is empty");
        }
    }
    // c1 set: 8 custom shaders (gate identical to the GL smoke test)
    CHECK(customShaders == 8);
}

// Track R (S65): operating mode → effective switches. Renderer/transpiler read
// ONLY effectiveSwitches() — Legacy/Modern ignore the raw fields completely.
TEST_CASE("MilkdropRuleset: derivation operating mode -> effective switches")
{
    using lumi::milkdrop::effectiveSwitches;
    using lumi::milkdrop::Ruleset;

    PresetState s;

    SUBCASE("import default is Legacy: all four emulations ON")
    {
        CHECK(s.ruleset == Ruleset::Legacy);
        const auto e = effectiveSwitches(s);
        CHECK(e.divContractD3d9);
        CHECK(e.unormTruncation);
        CHECK(e.qGarbageEpsilon);
        CHECK(e.uvSanitize);
    }
    SUBCASE("Legacy overrides deviating raw fields")
    {
        s.ruleset = Ruleset::Legacy;
        s.divContractD3d9 = false;
        s.uvSanitize = false;
        const auto e = effectiveSwitches(s);
        CHECK(e.divContractD3d9);
        CHECK(e.uvSanitize);
    }
    SUBCASE("Modern switches all four emulations OFF")
    {
        s.ruleset = Ruleset::Modern;
        s.divContractD3d9 = true;  // The raw field must not show through
        const auto e = effectiveSwitches(s);
        CHECK_FALSE(e.divContractD3d9);
        CHECK_FALSE(e.unormTruncation);
        CHECK_FALSE(e.qGarbageEpsilon);
        CHECK_FALSE(e.uvSanitize);
    }
    SUBCASE("Custom passes the raw fields through")
    {
        s.ruleset = Ruleset::Custom;
        s.divContractD3d9 = false;
        s.unormTruncation = true;
        s.qGarbageEpsilon = false;
        s.uvSanitize = true;
        const auto e = effectiveSwitches(s);
        CHECK_FALSE(e.divContractD3d9);
        CHECK(e.unormTruncation);
        CHECK_FALSE(e.qGarbageEpsilon);
        CHECK(e.uvSanitize);
    }
}

TEST_CASE("MilkdropRuleset: a translated import starts with Legacy + Auto")
{
    const auto r = parse("[preset00]\nfDecay=0.96\n");
    REQUIRE(r.ok);
    const PresetState s = translate(r);
    CHECK(s.ruleset == lumi::milkdrop::Ruleset::Legacy);
    CHECK(s.psWarp == lumi::milkdrop::PsOverride::Auto);
    CHECK(s.psComp == lumi::milkdrop::PsOverride::Auto);
}
