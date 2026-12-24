/**
 ****************************************************************************************
 * @file   test_PixelFilterWrapper.cpp
 * @brief  Unit tests for the pixel filter wrapper (style filter track,
 *         Session 70): fragment wrapper contract (#line, identity
 *         fallback, uniform set) and the serializer round trip of the node
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/PixelFilterWrapper.hpp"

#include <QJsonObject>

#include <string>

using namespace lumi::pixelfilter;

// =============================================================================
// Fragment-Wrapper
// =============================================================================

TEST_CASE("PixelFilter: wrapper carries #line 1 before the user code")
{
    const std::string userCode =
        "vec4 farbe(vec2 uv, vec4 src) { return vec4(1.0 - src.rgb, 1.0); }";
    const std::string wrapped = wrapFragment(userCode);
    const std::size_t line1 = wrapped.find("#line 1\n");
    const std::size_t user = wrapped.find(userCode);
    REQUIRE(line1 != std::string::npos);
    REQUIRE(user != std::string::npos);
    CHECK(line1 < user);
    // User code BEFORE the wrapper main (the epilogue marks itself with #line 100000)
    CHECK(user < wrapped.find("#line 100000"));
    CHECK(wrapped.find("void main()") != std::string::npos);
    CHECK(wrapped.rfind("#version 330 core", 0) == 0);
}

TEST_CASE("PixelFilter: empty code becomes the identity")
{
    const std::string wrapped = wrapFragment("");
    CHECK(wrapped.find("vec4 farbe(vec2 uv, vec4 src) { return src; }") !=
          std::string::npos);
    // Finding S70: `filter` is RESERVED in GLSL — the wrapper itself must
    // not use the word as an identifier anywhere.
    CHECK(wrapped.find("filter(") == std::string::npos);
}

TEST_CASE("PixelFilter: uniform set in the prelude (contract of the reference page)")
{
    const std::string wrapped =
        wrapFragment("vec4 farbe(vec2 uv, vec4 src) { return src; }");
    for (const char* u :
         {"uniform sampler2D uTex", "uniform vec2 uResolution",
          "uniform float uTime", "uniform float uDelta", "uniform int uFrame",
          "uniform float bass", "uniform float mid", "uniform float treb",
          "uniform float vol", "uniform float beat", "uniform float uMixAmount"})
    {
        CAPTURE(u);
        CHECK(wrapped.find(u) != std::string::npos);
    }
}

TEST_CASE("PixelFilter: epilogue mixes against the original by uMixAmount")
{
    const std::string wrapped = wrapFragment("");
    // The mix contract lives in the epilogue — Beautify/editors may rely
    // on mixAmount NEVER having to be in the user code.
    CHECK(wrapped.find("mix(_lumiSrc.rgb, _lumiErg.rgb") != std::string::npos);
    CHECK(wrapped.find("clamp(uMixAmount, 0.0, 1.0)") != std::string::npos);
}

TEST_CASE("PixelFilter: starter defines farbe() and uses audio + neighbors")
{
    const std::string starter = starterFilter();
    CHECK(starter.find("vec4 farbe(vec2 uv, vec4 src)") != std::string::npos);
    CHECK(starter.find("bass") != std::string::npos);
    CHECK(starter.find("texture(uTex,") != std::string::npos);
}

// =============================================================================
// Serializer-Roundtrip
// =============================================================================

TEST_CASE("PixelFilter: ChainSerializer round trip keeps all fields")
{
    using namespace lumi::multieffect;
    PixelFilterParams p;
    p.code = "vec4 farbe(vec2 uv, vec4 src) { return src.gbra; }";
    p.mixAmount = 0.4;
    p.initCode = "mixamount=1;";
    p.frameCode = "mixamount=0.5+0.5*bass;";
    p.beatCode = "mixamount=1;";

    ChainNode root;
    root.params = ListParams{};
    ChainNode child;
    child.params = p;
    child.displayName = "Filter-Test";
    root.children.push_back(child);

    const QJsonObject json = nodeToJson(root);
    const ChainNode back = nodeFromJson(json, nullptr);
    REQUIRE(back.children.size() == 1);
    const auto* q = std::get_if<PixelFilterParams>(&back.children[0].params);
    REQUIRE(q != nullptr);
    CHECK(q->code == p.code);
    CHECK(q->mixAmount == doctest::Approx(p.mixAmount));
    CHECK(q->initCode == p.initCode);
    CHECK(q->frameCode == p.frameCode);
    CHECK(q->beatCode == p.beatCode);
    CHECK(effectTypeKey(back.children[0].params) == "pixelFilter");
}

TEST_CASE("PixelFilter: reader clamps the mix to 0..1")
{
    using namespace lumi::multieffect;
    ChainNode root;
    root.params = ListParams{};
    ChainNode child;
    PixelFilterParams p;
    p.mixAmount = 7.0;  // Serializing writes raw …
    child.params = p;
    root.children.push_back(child);
    const ChainNode back = nodeFromJson(nodeToJson(root), nullptr);
    const auto* q = std::get_if<PixelFilterParams>(&back.children[0].params);
    REQUIRE(q != nullptr);
    // … the reader clamps to the control range
    CHECK(q->mixAmount == doctest::Approx(1.0));
}
