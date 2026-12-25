/**
 ****************************************************************************************
 * @file   test_IsfFilterWrapper.cpp
 * @brief  Tests for the ISF prelude of the isfFilter node (S72)
 *
 * The wrapper is the place where ISF becomes a language — it replaces the
 * translation in the importer that used to be necessary. What is checked is therefore exactly what
 * the unchanged user code relies on: the vocabulary, the
 * `#line 1` contract and the `#define main` trick.
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/multieffect/IsfFilterWrapper.hpp"

#include <string>

using lumi::multieffect::IsfImageSource;
using lumi::multieffect::ParamGroup;
using lumi::multieffect::ParamType;
using lumi::multieffect::ParamValue;

namespace {

[[nodiscard]] bool has(const std::string& hay, const std::string& needle)
{
    return hay.find(needle) != std::string::npos;
}

[[nodiscard]] ParamValue value(const char* key, ParamType type)
{
    ParamValue w;
    w.key = key;
    w.type = type;
    return w;
}

}  // namespace

TEST_CASE("IsfFilterWrapper: the prelude provides the ISF vocabulary")
{
    const std::string frag = lumi::isffilter::wrapFragment(
        "void main() { gl_FragColor = IMG_THIS_PIXEL(inputImage); }\n",
        {{"inputImage", -1}}, {});

    CHECK(frag.rfind("#version 330 core", 0) == 0);

    // The ISF quantities and macros on which EVERY imported file builds.
    for (const char* v :
         {"uniform vec2 RENDERSIZE", "uniform float TIME", "uniform float TIMEDELTA",
          "uniform int FRAMEINDEX", "uniform vec4 DATE", "in vec2 isf_FragNormCoord",
          "#define vv_FragNormCoord isf_FragNormCoord", "#define texture2D texture",
          "#define IMG_SIZE", "#define IMG_NORM_PIXEL", "#define IMG_PIXEL",
          "#define IMG_THIS_PIXEL", "#define IMG_THIS_NORM_PIXEL"})
    {
        CHECK_MESSAGE(has(frag, v), v);
    }
    // LumiViz extras (the same as in the other GPU nodes).
    for (const char* v : {"uniform float bass", "uniform float mid",
                          "uniform float treb", "uniform float vol",
                          "uniform float beat"})
    {
        CHECK_MESSAGE(has(frag, v), v);
    }
    // The image source becomes a sampler under ITS name.
    CHECK(has(frag, "uniform sampler2D inputImage;"));

    // `gl_FragColor` does not exist in 330 Core — it is a #define, NOT an
    // output variable. If it were one, the shader could not be linked.
    CHECK(has(frag, "#define gl_FragColor"));
    CHECK_FALSE(has(frag, "out vec4 gl_FragColor"));

    // GUARD S70: `filter` is a RESERVED word in GLSL — the wrapper
    // must never carry it as an identifier (otherwise AMD rejects the shader).
    CHECK_FALSE(has(frag, " filter "));
    CHECK_FALSE(has(frag, "float filter"));
}

TEST_CASE("IsfFilterWrapper: the AVS audio vocabulary is available in the shader")
{
    // Request Patrik S72: the same names as in the EEL/Lua scripts —
    // nobody should have to relearn just because the effect runs on the GPU.
    const std::string frag = lumi::isffilter::wrapFragment("void main(){}", {}, {});
    CHECK(has(frag, "float getosc(float band, float width, float channel)"));
    CHECK(has(frag, "float getspec(float band, float width, float channel)"));
    // They need their textures — and those are ALWAYS attached, unlike the
    // ISF audio inputs, which a shader would first have to declare.
    CHECK(has(frag, "uniform sampler2D _lumiAudioWave;"));
    CHECK(has(frag, "uniform sampler2D _lumiAudioFft;"));
    // In the vertex stage too: ISF vertex shaders may be audio-reactive
    // just the same (the corpus has such ones).
    const std::string vert = lumi::isffilter::wrapVertex("void main(){}", {});
    CHECK(has(vert, "float getspec("));

    // The waveform lies in the texture as 0.5 + 0.5*x — getosc must
    // convert back to -1..1, otherwise a silent signal would be 0.5 instead of 0.
    CHECK(has(frag, "* 2.0 - 1.0"));

    // IMG_SIZE must return the SAMPLER size, not the image size:
    // a shader uses it to determine the number of samples of its audio input
    // (finding S72 — a blanket RENDERSIZE gave the image width there).
    CHECK(has(frag, "#define IMG_SIZE(_img) vec2(textureSize(_img, 0))"));
}

TEST_CASE("IsfFilterWrapper: the #define main trick keeps the #line contract")
{
    const std::string userCode = "void main() { gl_FragColor = vec4(1.0); }\n";
    const std::string frag = lumi::isffilter::wrapFragment(userCode, {}, {});

    // The user main is renamed by the preprocessor …
    CHECK(has(frag, "#define main isf_main"));
    // … the epilogue undoes that and sets up the real main().
    CHECK(has(frag, "#undef main"));
    CHECK(frag.find("#undef main") > frag.find("#define main isf_main"));
    CHECK(has(frag, "isf_main();"));

    // #line 1 stands DIRECTLY before the user code: driver errors report the
    // line numbers that the user sees in the editor. Exactly that would have been
    // lost by rewriting the text.
    const std::size_t line1 = frag.find("#line 1\n");
    REQUIRE(line1 != std::string::npos);
    CHECK(frag.compare(line1 + 8, userCode.size(), userCode) == 0);
    // Wrapper lines are marked unmistakably.
    CHECK(has(frag, "#line 100000"));

    // Blend and mix run in the epilogue — the user code knows nothing of it.
    CHECK(has(frag, "_lumiPrev"));
    CHECK(has(frag, "_lumiBlend"));
    CHECK(has(frag, "_lumiMixAmount"));
}

TEST_CASE("IsfFilterWrapper: empty code still yields a linkable program")
{
    // A freshly inserted node has no shader yet. Without `main()`
    // nothing could be linked at all — the node then passes through.
    const std::string frag = lumi::isffilter::wrapFragment("", {}, {});
    CHECK(has(frag, "void main()"));
    const std::string vert = lumi::isffilter::wrapVertex("", {});
    CHECK(has(vert, "void main()"));
}

TEST_CASE("IsfFilterWrapper: every control type becomes a uniform of its type")
{
    // The controls are REAL uniforms, not a const block: a drag of the slider
    // sets a value and costs no recompilation.
    ParamGroup g;
    g.values.push_back(value("zahl", ParamType::Number));
    g.values.push_back(value("ganz", ParamType::Integer));
    g.values.push_back(value("wahl", ParamType::Selection));
    g.values.push_back(value("ja", ParamType::Bool));
    g.values.push_back(value("punkt", ParamType::Point2D));
    g.values.push_back(value("farbe", ParamType::Color));
    g.values.push_back(value("wort", ParamType::Text));

    const std::string frag = lumi::isffilter::wrapFragment("void main(){}", {}, g);
    CHECK(has(frag, "uniform float zahl;"));
    CHECK(has(frag, "uniform int ganz;"));
    CHECK(has(frag, "uniform int wahl;"));  // a choice carries the VALUE, not the index
    CHECK(has(frag, "uniform bool ja;"));
    CHECK(has(frag, "uniform vec2 punkt;"));
    CHECK(has(frag, "uniform vec4 farbe;"));
    // Text has no equivalent in GLSL — it is left out, not
    // declared as some makeshift.
    CHECK_FALSE(has(frag, "wort;"));

    // The same controls are also in the vertex stage: ISF vertex shaders
    // read them (the edge filters compute their offsets with them).
    const std::string vert = lumi::isffilter::wrapVertex("void main(){}", g);
    CHECK(has(vert, "uniform float zahl;"));
    CHECK(has(vert, "uniform vec2 punkt;"));
}

TEST_CASE("IsfFilterWrapper: name collision by the import rule of the project")
{
    // ScriptBaseKeys.hpp (decision D2): "reserved" acts RELATIVE to the
    // source format. `bass`/`getspec` are OUR addition and without
    // meaning in ISF — an INPUT of the same name is an ordinary user name
    // and is renamed. Without that the declaration would be there twice and the
    // whole shader would break.
    ParamGroup g;
    g.values.push_back(value("bass", ParamType::Number));
    g.values.push_back(value("hell", ParamType::Number));
    const std::string frag = lumi::isffilter::wrapFragment("void main(){}", {}, g);

    // Our `bass` stays declared exactly ONCE …
    CHECK(has(frag, "uniform float bass;"));
    CHECK(frag.find("uniform float bass;") == frag.rfind("uniform float bass;"));
    // … the control gets a name of its own …
    CHECK(has(frag, "uniform float _lumiIn_bass;"));
    // … and the ISF code stays UNCHANGED: it still writes `bass` and
    // means its control by it — exactly the semantics of the file's author.
    CHECK(has(frag, "#define bass _lumiIn_bass"));

    // A name without a collision is NOT touched.
    CHECK(has(frag, "uniform float hell;"));
    CHECK_FALSE(has(frag, "_lumiIn_hell"));

    // ISF BUILTINS are never renamed — `TIME` is called `TIME` in ISF.
    CHECK_FALSE(lumi::isffilter::isPreludeName("TIME"));
    CHECK_FALSE(lumi::isffilter::isPreludeName("RENDERSIZE"));
    CHECK(lumi::isffilter::isPreludeName("bass"));
    CHECK(lumi::isffilter::isPreludeName("getspec"));
    // Our own reserved space likewise.
    CHECK(lumi::isffilter::isPreludeName("_lumiPrev"));

    // Sampler names too: an image input named `beat` must not
    // wreck the prelude.
    const std::string s =
        lumi::isffilter::wrapFragment("void main(){}", {{"beat", -1}}, {});
    CHECK(has(s, "uniform sampler2D _lumiIn_beat;"));
    CHECK(has(s, "#define beat _lumiIn_beat"));
}

TEST_CASE("IsfFilterWrapper: several image sources become several samplers")
{
    // A transition has two — and no special case in the wrapper.
    const std::vector<IsfImageSource> q = {{"startImage", -1}, {"endImage", 2}};
    const std::string frag = lumi::isffilter::wrapFragment("void main(){}", q, {});
    CHECK(has(frag, "uniform sampler2D startImage;"));
    CHECK(has(frag, "uniform sampler2D endImage;"));

    // A generator has none — then there is no sampler either.
    const std::string gen = lumi::isffilter::wrapFragment("void main(){}", {}, {});
    CHECK_FALSE(has(gen, "uniform sampler2D inputImage;"));

    // A nameless line is left out instead of producing `uniform sampler2D ;` —
    // that would be a syntax error in the whole shader.
    const std::string empty =
        lumi::isffilter::wrapFragment("void main(){}", {{"", -1}}, {});
    CHECK_FALSE(has(empty, "sampler2D ;"));
}

TEST_CASE("IsfFilterWrapper: the vertex stage provides isf_vertShaderInit()")
{
    const std::string vert = lumi::isffilter::wrapVertex(
        "void main() { isf_vertShaderInit(); }\n", {});
    CHECK(has(vert, "layout(location = 0) in vec2 _lumiPos;"));
    CHECK(has(vert, "out vec2 isf_FragNormCoord;"));
    CHECK(has(vert, "#define isf_vertShaderInit()"));
    CHECK(has(vert, "#define vv_vertShaderInit isf_vertShaderInit"));
    CHECK(has(vert, "gl_Position"));
    // The epilogue ALWAYS calls the initialization — even a shader that forgets
    // it gets a valid position and a filled varying.
    const std::size_t epilogue = vert.find("#undef main");
    REQUIRE(epilogue != std::string::npos);
    CHECK(vert.find("isf_vertShaderInit();", epilogue) != std::string::npos);

    // Here too: #line 1 directly before the user code.
    CHECK(has(vert, "#line 1\nvoid main() { isf_vertShaderInit(); }"));
}

TEST_CASE("IsfFilterWrapper: starter shader fulfills the contract")
{
    const std::string starter = lumi::isffilter::starterFragment();
    CHECK(has(starter, "void main"));
    CHECK(has(starter, "gl_FragColor"));
    CHECK(has(starter, "IMG_THIS_PIXEL"));
    CHECK(has(starter, "bass"));  // audio-reactive from the first frame
    // It runs through the wrapper without anything missing.
    const std::string frag =
        lumi::isffilter::wrapFragment(starter, {{"inputImage", -1}}, {});
    CHECK(has(frag, "uniform sampler2D inputImage;"));
    CHECK(has(frag, "#undef main"));
}
