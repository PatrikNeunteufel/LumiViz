/**
 ****************************************************************************************
 * @file   test_ScriptFormatter.cpp
 * @brief  Unit tests for the Beautify cores (Offene_Punkte §7, Session 69):
 *         EEL statement breaking with indentation by bracket depth, GLSL/HLSL brace
 *         re-indent, format options (indent width, operator spacing,
 *         blank line clamp) and token preservation (whitespace-only contract)
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/ScriptFormatter.hpp"

#include <algorithm>
#include <cctype>
#include <string>

using lumi::scripting::beautifyEel;
using lumi::scripting::beautifyGlsl;
using lumi::scripting::FormatOptions;

namespace
{

/// Whitespace-only contract: input and output must be byte-identical without
/// whitespace — Beautify must never change tokens.
std::string stripWs(const std::string& s)
{
    std::string out;
    for (const char c : s)
        if (std::isspace(static_cast<unsigned char>(c)) == 0) out += c;
    return out;
}

} // namespace

// =============================================================================
// EEL
// =============================================================================

TEST_CASE("EEL: one statement per line")
{
    const std::string in = "x=1; y=2;z=x+y;";
    CHECK(beautifyEel(in) == "x = 1;\ny = 2;\nz = x + y;");
}

TEST_CASE("EEL: indent by bracket depth (loop with statement list)")
{
    const std::string in = "loop(8, x=x+1; megabuf(x)=0; );";
    const FormatOptions opt{2, true, 2};
    CHECK(beautifyEel(in, opt) ==
          "loop(8, x = x + 1;\n"
          "  megabuf(x) = 0;\n"
          ");");
}

TEST_CASE("EEL: nested blocks indent by several levels")
{
    const std::string in = "if(above(a,0), exec2(b=1;c=2;), d=3);";
    const FormatOptions opt{2, true, 2};
    CHECK(beautifyEel(in, opt) ==
          "if(above(a, 0), exec2(b = 1;\n"
          "    c = 2;\n"
          "  ), d = 3);");
}

TEST_CASE("EEL: operator spacing can be switched off (compact)")
{
    const FormatOptions compact{4, false, 2};
    CHECK(beautifyEel("x = 1 + 2;", compact) == "x=1+2;");
    CHECK(beautifyEel("a>=b; c&&d;", compact) == "a>=b;\nc&&d;");
}

TEST_CASE("EEL: unary minus sticks to the operand")
{
    CHECK(beautifyEel("x=-1; y=a-b; z=(-c);") ==
          "x = -1;\ny = a - b;\nz = (-c);");
    CHECK(beautifyEel("w=rand(100)*-0.5;") == "w = rand(100) * -0.5;");
}

TEST_CASE("EEL: numbers with an exponent stay one token")
{
    CHECK(beautifyEel("x=1e-5; y=2E+3;") == "x = 1e-5;\ny = 2E+3;");
}

TEST_CASE("EEL: a line comment stays with its statement")
{
    const std::string in = "n=5; // fuenf Punkte\nx=0;";
    CHECK(beautifyEel(in) == "n = 5;  // fuenf Punkte\nx = 0;");
}

TEST_CASE("EEL: a standalone comment keeps its line")
{
    const std::string in = "// Setup\nn=5;";
    CHECK(beautifyEel(in) == "// Setup\nn = 5;");
}

TEST_CASE("EEL: a block comment is kept inline")
{
    CHECK(beautifyEel("x=/*alt*/5;") == "x = /*alt*/ 5;");
}

TEST_CASE("EEL: blank lines between statements are clamped")
{
    const std::string in = "a=1;\n\n\n\n\nb=2;";
    const FormatOptions opt{4, true, 2};
    CHECK(beautifyEel(in, opt) == "a = 1;\n\n\nb = 2;");
    const FormatOptions none{4, true, 0};
    CHECK(beautifyEel(in, none) == "a = 1;\nb = 2;");
}

TEST_CASE("EEL: a one-line preset jumble becomes readable (Milkdrop style)")
{
    const std::string in =
        "q1=bass_att*0.5;q2=q1+treb;wave_r=0.5+0.5*sin(q1);";
    CHECK(beautifyEel(in) ==
          "q1 = bass_att * 0.5;\n"
          "q2 = q1 + treb;\n"
          "wave_r = 0.5 + 0.5 * sin(q1);");
}

TEST_CASE("EEL: a multi-line statement is pulled together")
{
    CHECK(beautifyEel("x =\n  1 +\n  2;") == "x = 1 + 2;");
}

TEST_CASE("EEL: whitespace-only contract (tokens byte-identical)")
{
    const std::string in =
        "// kopf\nn=800;t=0; loop(4, megabuf(t)=t*1e-3; t=t+1;);\n"
        "x=if(above(a,b),-1,$PI); /*mitte*/ y=0x1F+2h;";
    for (const bool spaces : {true, false})
    {
        const FormatOptions opt{3, spaces, 1};
        CHECK(stripWs(beautifyEel(in, opt)) == stripWs(in));
    }
}

TEST_CASE("EEL: beautify is idempotent")
{
    const std::string in = "loop(8, x=x+1; y=y-2;);\n\nz=sin(x)*-1;";
    const std::string once = beautifyEel(in);
    CHECK(beautifyEel(once) == once);
}

TEST_CASE("EEL: empty and whitespace")
{
    CHECK(beautifyEel("").empty());
    CHECK(beautifyEel("   \n\n\t ").empty());
}

// =============================================================================
// GLSL / HLSL
// =============================================================================

TEST_CASE("GLSL: brace re-indent")
{
    const std::string in =
        "void mainImage(out vec4 o, in vec2 f) {\n"
        "vec2 uv = f / iResolution.xy;\n"
        "if (uv.x > 0.5) {\n"
        "o = vec4(1.0);\n"
        "} else {\n"
        "o = vec4(0.0);\n"
        "}\n"
        "}";
    const FormatOptions opt{4, true, 2};
    CHECK(beautifyGlsl(in, opt) ==
          "void mainImage(out vec4 o, in vec2 f) {\n"
          "    vec2 uv = f / iResolution.xy;\n"
          "    if (uv.x > 0.5) {\n"
          "        o = vec4(1.0);\n"
          "    } else {\n"
          "        o = vec4(0.0);\n"
          "    }\n"
          "}");
}

TEST_CASE("GLSL: line content stays untouched (indent only)")
{
    const std::string in = "  float a=1.0+2.0;   ";
    CHECK(beautifyGlsl(in) == "float a=1.0+2.0;");
}

TEST_CASE("GLSL: preprocessor at column 0")
{
    const std::string in =
        "void f() {\n"
        "#ifdef FOO\n"
        "int x = 1;\n"
        "#endif\n"
        "}";
    CHECK(beautifyGlsl(in) ==
          "void f() {\n"
          "#ifdef FOO\n"
          "    int x = 1;\n"
          "#endif\n"
          "}");
}

TEST_CASE("GLSL: braces in comments do not count")
{
    const std::string in =
        "void f() {\n"
        "// kommentar mit { und }\n"
        "int x = 1; // noch eine {\n"
        "}";
    CHECK(beautifyGlsl(in) ==
          "void f() {\n"
          "    // kommentar mit { und }\n"
          "    int x = 1; // noch eine {\n"
          "}");
}

TEST_CASE("GLSL: the inside of a block comment stays raw")
{
    const std::string in =
        "void f() {\n"
        "/* skizze:\n"
        "     { so bleibt es }\n"
        "*/\n"
        "int x = 1;\n"
        "}";
    CHECK(beautifyGlsl(in) ==
          "void f() {\n"
          "    /* skizze:\n"
          "     { so bleibt es }\n"
          "*/\n"
          "    int x = 1;\n"
          "}");
}

TEST_CASE("GLSL: blank lines are clamped")
{
    const std::string in = "int a;\n\n\n\n\nint b;";
    const FormatOptions opt{4, true, 1};
    CHECK(beautifyGlsl(in, opt) == "int a;\n\nint b;");
}

TEST_CASE("GLSL: one-line blocks and multiple closers")
{
    const std::string in =
        "void f() {\n"
        "if (a) { b(); }\n"
        "for (;;) {\n"
        "g();\n"
        "}}";
    CHECK(beautifyGlsl(in) ==
          "void f() {\n"
          "    if (a) { b(); }\n"
          "    for (;;) {\n"
          "        g();\n"
          "    }}");
}

TEST_CASE("GLSL: indent width is adjustable")
{
    const std::string in = "void f() {\nint x;\n}";
    const FormatOptions two{2, true, 2};
    CHECK(beautifyGlsl(in, two) == "void f() {\n  int x;\n}");
}

TEST_CASE("GLSL: beautify is idempotent")
{
    const std::string in =
        "void f() {\nif (a) {\nb();\n}\n\n\nc();\n}";
    const std::string once = beautifyGlsl(in);
    CHECK(beautifyGlsl(once) == once);
}

TEST_CASE("GLSL: whitespace-only contract")
{
    const std::string in =
        "#define K 3\nvoid f() {\n/* block { */\nint x=K; // { \n}";
    CHECK(stripWs(beautifyGlsl(in)) == stripWs(in));
}

TEST_CASE("GLSL: empty")
{
    CHECK(beautifyGlsl("").empty());
    CHECK(beautifyGlsl("\n\n\n").empty());
}
