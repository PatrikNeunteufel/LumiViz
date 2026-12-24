/**
 ****************************************************************************************
 * @file   test_EigeneUniforms.cpp
 * @brief  Welche Uniforms deklariert ein GLSL-Modul selbst? (Block E, S79)
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/OwnUniforms.hpp"

using lumi::multieffect::OwnUniform;
using lumi::multieffect::ownUniforms;

TEST_CASE("EigeneUniforms: Zahltypen werden erkannt, andere nicht")
{
    const auto u = ownUniforms(
        "uniform float wobble;\n"
        "uniform int steps;\n"
        "uniform bool flip;\n"
        "uniform vec3 tint;\n"
        "uniform sampler2D tex;\n"
        "uniform mat4 m;\n"
        "uniform float arr[4];\n");
    REQUIRE(u.size() == 4);
    CHECK(u[0].name == "wobble");
    CHECK(u[0].type == OwnUniform::Type::Float);
    CHECK(u[1].type == OwnUniform::Type::Int);
    CHECK(u[2].type == OwnUniform::Type::Bool);
    CHECK(u[3].name == "tint");
    CHECK(u[3].type == OwnUniform::Type::Vec);
    CHECK(u[3].components == 3);
}

TEST_CASE("EigeneUniforms: Listen, Praezision, Initialisierer, Doppelte")
{
    const auto u = ownUniforms(
        "uniform highp float a, b;\n"
        "uniform float c = 1.0;\n"
        "uniform float a;\n");
    REQUIRE(u.size() == 3);
    CHECK(u[0].name == "a");
    CHECK(u[1].name == "b");
    CHECK(u[2].name == "c");
}

TEST_CASE("EigeneUniforms: Kommentare belegen keinen Namen")
{
    const auto u = ownUniforms(
        "// uniform float alt;\n"
        "/* uniform float auch;\n uniform float nicht; */\n"
        "uniform float echt; // uniform float dahinter;\n"
        "float myuniform = 1.0;\n");
    REQUIRE(u.size() == 1);
    CHECK(u[0].name == "echt");
}
