/**
 ****************************************************************************************
 * @file   test_GpuParticlesWrapper.cpp
 * @brief  Unit tests for the GPU particle wrapper (strand G2, Session 69):
 *         shader contracts (uniform set, #line, force field injection,
 *         shared prelude of both passes), state row calculation
 *         and the serializer round trip of the new node
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/GpuParticlesWrapper.hpp"

#include <QJsonObject>

#include <string>

using namespace lumi::gpuparticles;

// =============================================================================
// Shader building blocks
// =============================================================================

TEST_CASE("GpuParticles: force field injection carries #line 1; empty = zero force")
{
    const std::string user = "vec2 kraft(vec2 pos, vec2 vel, float alter) { return vec2(0.0, bass); }";
    const std::string withUser = updateFragment(user);
    const std::size_t line1 = withUser.find("#line 1\n");
    const std::size_t userPos = withUser.find(user);
    REQUIRE(line1 != std::string::npos);
    REQUIRE(userPos != std::string::npos);
    CHECK(line1 < userPos);
    CHECK(userPos < withUser.find("#line 100000"));

    const std::string without = updateFragment("");
    CHECK(without.find("vec2 kraft(vec2 pos, vec2 vel, float alter) { return vec2(0.0); }") !=
          std::string::npos);
    CHECK(without.find("#line 1\n") == std::string::npos);  // no user code
}

TEST_CASE("GpuParticles: both passes share the prelude (age formulas)")
{
    // Update and render must see the same life cycle calculation — otherwise
    // the respawn jumps to a different point in time than the one at which the draw fades out.
    const std::string up = updateFragment("");
    const std::string rv = renderVertex();
    for (const char* effectBlock : {"_lumiHash(", "_lumiLeben(", "_lumiPhase(",
                                 "_lumiZyklus(", "_lumiAlter01(",
                                 "uniform float uLife;",
                                 "uniform float uLifeJitter;",
                                 "uniform float bass;"})
    {
        CAPTURE(effectBlock);
        CHECK(up.find(effectBlock) != std::string::npos);
        CHECK(rv.find(effectBlock) != std::string::npos);
    }
    CHECK(up.rfind("#version 330 core", 0) == 0);
    CHECK(rv.rfind("#version 330 core", 0) == 0);
}

TEST_CASE("GpuParticles: render vertex uses instance id + state fetch")
{
    const std::string rv = renderVertex();
    CHECK(rv.find("gl_InstanceID") != std::string::npos);
    CHECK(rv.find("texelFetch(uState") != std::string::npos);
    // the corner comes from the shared fullscreen quad (aPos at location 0)
    CHECK(rv.find("layout(location = 0) in vec2 aPos;") != std::string::npos);
}

TEST_CASE("GpuParticles: the starter defines kraft() and uses audio")
{
    const std::string starter = starterForce();
    CHECK(starter.find("vec2 kraft(vec2 pos, vec2 vel, float alter)") !=
          std::string::npos);
    CHECK(starter.find("bass") != std::string::npos);
}

// =============================================================================
// State layout
// =============================================================================

TEST_CASE("GpuParticles: stateRows rounds up to whole rows")
{
    CHECK(stateRows(1) == 1);
    CHECK(stateRows(kStateWidth) == 1);
    CHECK(stateRows(kStateWidth + 1) == 2);
    CHECK(stateRows(kMaxCount) == kStateWidth);
}

// =============================================================================
// Serializer-Roundtrip
// =============================================================================

TEST_CASE("GpuParticles: ChainSerializer round trip keeps all fields")
{
    using namespace lumi::multieffect;
    GpuParticlesParams p;
    p.count = 12345;
    p.spawnX = 0.25;
    p.spawnY = 0.75;
    p.spawnSpread = 0.1;
    p.speed = 0.5;
    p.direction = 45.0;
    p.fan = 90.0;
    p.gravityX = 0.1;
    p.gravityY = -0.3;
    p.drag = 1.5;
    p.lifeSeconds = 4.0;
    p.lifeJitter = 0.2;
    p.sizePx = 12.0;
    p.sizeEndFactor = 0.1;
    p.colorStart = 0x00FF8040;
    p.colorEnd = 0x00102030;
    p.additive = false;
    p.forceCode = "vec2 kraft(vec2 pos, vec2 vel, float alter) { return -pos; }";
    p.initCode = "speed=0.5;";
    p.frameCode = "dir=dir+1;";
    p.beatCode = "speed=speed*2;";

    ChainNode root;
    root.params = ListParams{};
    ChainNode child;
    child.params = p;
    root.children.push_back(child);

    const ChainNode back = nodeFromJson(nodeToJson(root), nullptr);
    REQUIRE(back.children.size() == 1);
    const auto* q = std::get_if<GpuParticlesParams>(&back.children[0].params);
    REQUIRE(q != nullptr);
    CHECK(q->count == p.count);
    CHECK(q->spawnX == doctest::Approx(p.spawnX));
    CHECK(q->spawnY == doctest::Approx(p.spawnY));
    CHECK(q->spawnSpread == doctest::Approx(p.spawnSpread));
    CHECK(q->speed == doctest::Approx(p.speed));
    CHECK(q->direction == doctest::Approx(p.direction));
    CHECK(q->fan == doctest::Approx(p.fan));
    CHECK(q->gravityX == doctest::Approx(p.gravityX));
    CHECK(q->gravityY == doctest::Approx(p.gravityY));
    CHECK(q->drag == doctest::Approx(p.drag));
    CHECK(q->lifeSeconds == doctest::Approx(p.lifeSeconds));
    CHECK(q->lifeJitter == doctest::Approx(p.lifeJitter));
    CHECK(q->sizePx == doctest::Approx(p.sizePx));
    CHECK(q->sizeEndFactor == doctest::Approx(p.sizeEndFactor));
    CHECK(q->colorStart == p.colorStart);
    CHECK(q->colorEnd == p.colorEnd);
    CHECK(q->additive == p.additive);
    CHECK(q->forceCode == p.forceCode);
    CHECK(q->initCode == p.initCode);
    CHECK(q->frameCode == p.frameCode);
    CHECK(q->beatCode == p.beatCode);
    CHECK(effectTypeKey(back.children[0].params) == "gpuParticles");
}

TEST_CASE("GpuParticles: reader clamps count and lifetime spread")
{
    using namespace lumi::multieffect;
    ChainNode root;
    root.params = ListParams{};
    ChainNode child;
    GpuParticlesParams p;
    p.count = 999999;
    p.lifeJitter = 3.0;
    child.params = p;
    root.children.push_back(child);
    const ChainNode back = nodeFromJson(nodeToJson(root), nullptr);
    const auto* q = std::get_if<GpuParticlesParams>(&back.children[0].params);
    REQUIRE(q != nullptr);
    CHECK(q->count == kMaxCount);
    CHECK(q->lifeJitter == doctest::Approx(1.0));
}
