/**
 ****************************************************************************************
 * @file   IsfFilterWrapper.hpp
 * @brief  The ISF language as a GLSL 330 prelude — vertex and fragment for the
 *         `isfFilter` node (S72)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * The `isfFilter` node executes ISF shaders **unchanged**. This wrapper makes
 * that possible: it provides the ISF language instead of translating it into ours
 * (decision Patrik S72 — this removed all
 * rejections and every rewrite from the importer, see `IsfImport.hpp`).
 *
 * ### The trick: `#define main isf_main`
 *
 * An ISF shader brings its own `main()` — so we cannot put a
 * second one next to it, but we need one for blend and mix. The prelude
 * renames the user's `main` with the preprocessor, the epilogue lifts the `#define`
 * and defines the real `main()`.
 *
 * Why not replace it in the text: a `#define` **does not shift any line**. The
 * `#line 1` contract stays exact, driver errors keep pointing to the line
 * that the user sees in the editor. `mainImage` or `domain` are tokens of their
 * own and stay untouched — the preprocessor works on tokens, not
 * on character strings.
 *
 * ### What else the prelude provides
 *
 * | ISF | here |
 * |---|---|
 * | `gl_FragColor` | `#define` to the 330 output variable (which no longer exists in core) |
 * | `texture2D()` | `#define` to `texture()` (GLSL 1.2 legacy of many files) |
 * | `IMG_THIS_PIXEL` · `IMG_THIS_NORM_PIXEL` · `IMG_NORM_PIXEL` · `IMG_PIXEL` · `IMG_SIZE` | macros over the image samplers |
 * | `RENDERSIZE` (vec2) · `TIME` · `TIMEDELTA` · `FRAMEINDEX` · `DATE` | uniforms |
 * | `isf_FragNormCoord` · `vv_FragNormCoord` | varying from the vertex stage |
 * | `isf_vertShaderInit()` | macro in the vertex prelude |
 * | every `INPUTS` control | a uniform of its type |
 *
 * **The controls are real uniforms, not a `const` block:** a drag on the slider
 * only sets a uniform value and does not cost a recompile of the shader.
 *
 * ### Geometry
 *
 * Three designs (decision Patrik S72), attribute `_lumiPos` as a
 * **clip coordinate −1..1** — the same convention as `aPos` of the shared
 * quad VAO, so that the default case works without a buffer of its own:
 * **quad** (faithful to ISF, default) · **one oversized triangle** (no diagonal
 * ⇒ no kinked varying interpolation) · **grid** (real deformation).
 * The design only determines what is drawn — the shader text is
 * the same.
 *
 * Contract boundary like `PixelFilterWrapper`: text → text, no GL, no GUI —
 * fully unit-testable.
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <string>
#include <vector>

namespace lumi::isffilter {

/// Name of the output uniform under which the host sets the controls: the
/// `key` of the `ParamValue` IS the uniform name (that is what it is called in the shader).
/// The wrapper's own names carry the prefix `_lumi` — reserved space.

/// All `IMG_*` macros and ISF quantities. Present in BOTH stages, because
/// ISF vertex shaders use the same quantities (`RENDERSIZE`,
/// `isf_FragNormCoord`).
[[nodiscard]] inline std::string isfCommon()
{
    return R"(uniform vec2 RENDERSIZE;
uniform int PASSINDEX;
uniform float TIME;
uniform float TIMEDELTA;
uniform int FRAMEINDEX;
uniform vec4 DATE;
uniform float bass;
uniform float mid;
uniform float treb;
uniform float vol;
uniform float beat;
// AVS-Vokabular auch im Shader (Wunsch Patrik S72): dieselben Namen und
// dieselbe Bedeutung wie in den EEL-/Lua-Skripten, damit niemand umlernen
// muss, nur weil der Effekt auf der GPU laeuft. Die Texturen liegen IMMER
// an — anders als die ISF-Audio-Eingaenge, die ein Shader erst deklarieren
// muesste.
// `band` 0..1 · `width` 0..1 (Fenster, ueber das gemittelt wird).
// `channel` gibt es der AVS-Signatur wegen; unsere Analyse ist heute MONO,
// der Wert wird also nicht ausgewertet.
uniform sampler2D _lumiAudioWave;
uniform sampler2D _lumiAudioFft;
float _lumiAudioMittel(sampler2D _tex, float band, float width)
{
    float h = max(width, 0.0) * 0.5;
    float s = 0.0;
    for (int i = 0; i < 8; ++i)
    {
        float t = clamp(band - h + 2.0 * h * (float(i) / 7.0), 0.0, 1.0);
        s += texture(_tex, vec2(t, 0.5)).r;
    }
    return s / 8.0;
}
float getosc(float band, float width, float channel)
{
    // Waveform liegt als 0.5 + 0.5*x in der Textur — zurueck auf -1..1.
    return _lumiAudioMittel(_lumiAudioWave, band, width) * 2.0 - 1.0;
}
float getspec(float band, float width, float channel)
{
    return _lumiAudioMittel(_lumiAudioFft, band, width);
}
#define vv_FragNormCoord isf_FragNormCoord
#define texture2D texture
// IMG_SIZE muss die Groesse DES SAMPLERS liefern, nicht die Bildgroesse:
// ein Shader bestimmt damit z. B. die Sample-Anzahl seines Audio-Eingangs
// (Befund S72 — pauschal RENDERSIZE gab dort die Bildbreite zurueck).
// `textureSize` kann GLSL 330 und ist fuer JEDEN Sampler exakt.
#define IMG_SIZE(_img) vec2(textureSize(_img, 0))
#define IMG_NORM_PIXEL(_img, _uv) texture(_img, _uv)
#define IMG_PIXEL(_img, _px) texture(_img, (_px) / RENDERSIZE)
#define IMG_THIS_PIXEL(_img) texture(_img, isf_FragNormCoord)
#define IMG_THIS_NORM_PIXEL(_img) texture(_img, isf_FragNormCoord)
)";
}

/**
 * @brief Does `name` collide with a name that the prelude itself assigns?
 *
 * The project's import collision rule (`ScriptBaseKeys.hpp`, decision D2):
 * "reserved" works **relative to the source format**. A name with a builtin
 * meaning in the source format is never renamed — it binds to the builtin, and that
 * IS the original semantics. Only what has NO meaning there is renamed.
 *
 * Applied to ISF: `TIME`, `RENDERSIZE`, `PASSINDEX`, `isf_FragNormCoord`
 * are **ISF builtins** and stay. `bass`/`mid`/`treb`/`vol`/`beat` are,
 * according to `kInjectedKeys`, builtins of **MilkDrop** or (for `beat`) **AVS** —
 * in ISF they have no meaning, so an `INPUT` of the same name is
 * an ordinary user name there and gives way. `getosc`/`getspec` are
 * AVS function names that we additionally pull into the shader; for ISF the same
 * applies.
 *
 * @todo (S72, objection by Patrik) This list is a SECOND SOURCE next to
 * `ScriptBaseKeys::kInjectedKeys`. It would be right to extend the table there by the
 * origin `Isf` including the ISF builtins and to ask
 * `collidesOnIsfImport()` here — then the assignment per format is in
 * ONE place. To be observed there: the AVS rule compares
 * case-INSENSITIVELY (EEL), GLSL is case-SENSITIVE — `time` and `TIME` are
 * two different names here.
 *
 * In the Vidvox corpus a collision occurs **not a single time** (as of S72)
 * — the rule only takes effect with the first file that has one.
 */
[[nodiscard]] inline bool isPreludeName(const std::string& name)
{
    static const char* kOurs[] = {"bass",   "mid",     "treb",
                                    "vol",    "beat",    "getosc",
                                    "getspec"};
    for (const char* n : kOurs)
    {
        if (name == n) return true;
    }
    // Everything with our prefix belongs to the wrapper anyway.
    return name.rfind("_lumi", 0) == 0;
}

/// Name under which a control/sampler is really declared. On a
/// collision it gets a prefix — the user code still sees it
/// under its own name (a `#define` redirects it, see `renaming`).
[[nodiscard]] inline std::string realName(const std::string& key)
{
    return isPreludeName(key) ? "_lumiIn_" + key : key;
}

/// The `#define` line that redirects the user name to the real one (empty
/// if there is no collision). This way the ISF code stays UNCHANGED: it
/// keeps writing `bass`, and its own control is meant — exactly the
/// semantics that the author of the file had in mind.
[[nodiscard]] inline std::string renaming(const std::string& key)
{
    if (!isPreludeName(key)) return {};
    return "#define " + key + " _lumiIn_" + key + "\n";
}

/// Uniform declarations of the controls — the `key` is the name in the shader.
/// Only the root values: GLSL has no namespace for subgroups.
[[nodiscard]] inline std::string uniformDeclarations(
    const lumi::multieffect::ParamGroup& g)
{
    using lumi::multieffect::ParamType;
    std::string s;
    for (const auto& w : g.values)
    {
        if (w.key.empty()) continue;
        const std::string n = realName(w.key);
        switch (w.type)
        {
            case ParamType::Bool: s += "uniform bool " + n + ";\n"; break;
            case ParamType::Integer:
            case ParamType::Selection: s += "uniform int " + n + ";\n"; break;
            case ParamType::Point2D: s += "uniform vec2 " + n + ";\n"; break;
            case ParamType::Color: s += "uniform vec4 " + n + ";\n"; break;
            case ParamType::Text: continue;  // GLSL knows no character strings
            default: s += "uniform float " + n + ";\n"; break;
        }
        s += renaming(w.key);
    }
    return s;
}

/// Sampler declarations of the image sources — the name is the one from the shader
/// (`inputImage`, `startImage`, …). A source without a name is skipped.
[[nodiscard]] inline std::string samplerDeclarations(
    const std::vector<lumi::multieffect::IsfImageSource>& sources)
{
    std::string s;
    for (const auto& q : sources)
    {
        if (q.name.empty()) continue;
        const std::string n = realName(q.name);
        s += "uniform sampler2D " + n + ";\n";
        s += renaming(q.name);
        // Accompanying quantities of the ISF host contract (finding S72 from the
        // GL smoke test: `_inputImage_imgRect` was an "undeclared identifier"). In
        // VDMX a texture can be an EXCERPT of a larger atlas —
        // hence rectangle, size and flip flag. Here every texture is
        // independent, upright and complete, so the values are
        // constant. As a `#define`, so that they are right without host wiring
        // and the driver optimizes them away.
        s += "#define _" + q.name + "_imgRect vec4(0.0, 0.0, 1.0, 1.0)\n";
        s += "#define _" + q.name + "_imgSize vec2(textureSize(" + n + ", 0))\n";
        s += "#define _" + q.name + "_flip false\n";
    }
    return s;
}

/**
 * @brief Complete fragment program around an ISF `.fs` body
 *
 * Structure: 330 header · varying · ISF language · samplers · control uniforms ·
 * blend uniforms · `#define main isf_main` · `#line 1` · USER CODE ·
 * epilogue with the real `main()`.
 */
[[nodiscard]] inline std::string wrapFragment(
    const std::string& userCode,
    const std::vector<lumi::multieffect::IsfImageSource>& sources,
    const lumi::multieffect::ParamGroup& parameter,
    const std::vector<lumi::multieffect::IsfPassTarget>& passes = {})
{
    std::string s = R"(#version 330 core
in vec2 isf_FragNormCoord;
out vec4 _lumiFrag;
)";
    s += isfCommon();
    s += samplerDeclarations(sources);
    // The TARGET names of the passes are ordinary samplers in the shader —
    // before the multipass extension 76 of the 327 Vidvox files failed
    // because of exactly this ("undefined variable bufferPassA").
    {
        std::vector<lumi::multieffect::IsfImageSource> targets;
        for (const auto& z : passes)
        {
            if (z.target.empty()) continue;
            targets.push_back({z.target, 0});
        }
        s += samplerDeclarations(targets);
    }
    s += uniformDeclarations(parameter);
    s += R"(uniform sampler2D _lumiPrev;
uniform int _lumiBlend;
uniform float _lumiMixAmount;
vec4 _lumiIsfOut;
// `gl_FragColor` gibt es in 330 Core nicht mehr — der Nutzer-Code schreibt
// in eine gewoehnliche Variable, die der Epilog ausliest.
#define gl_FragColor _lumiIsfOut
// Das Nutzer-main() wird umbenannt, damit der Epilog das echte stellen kann.
// Ein #define verschiebt KEINE Zeile: der #line-1-Vertrag bleibt exakt.
#define main isf_main
#line 1
)";
    if (userCode.empty())
    {
        // Empty = pass through. Without `main` there would be no program to link.
        s += "void main() { gl_FragColor = IMG_THIS_PIXEL(_lumiPrev); }\n";
    }
    else
    {
        s += userCode;
        if (userCode.back() != '\n') s += '\n';
    }
    s += R"(
#line 100000
#undef main
void main()
{
    _lumiIsfOut = vec4(0.0);
    isf_main();
    vec4 _lumiAlt = texture(_lumiPrev, isf_FragNormCoord);
    vec3 _lumiNeu = mix(_lumiAlt.rgb, _lumiIsfOut.rgb,
                        clamp(_lumiMixAmount, 0.0, 1.0));
    if (_lumiBlend == 1)       _lumiNeu = min(_lumiAlt.rgb + _lumiNeu, vec3(1.0));
    else if (_lumiBlend == 2)  _lumiNeu = 0.5 * (_lumiAlt.rgb + _lumiNeu);
    _lumiFrag = vec4(_lumiNeu, 1.0);
}
)";
    return s;
}

/**
 * @brief Complete vertex program around an ISF `.vs` body (may be empty)
 *
 * `_lumiPos` comes in as a clip coordinate −1..1 (convention of the shared
 * quad VAO) — from it `isf_vertShaderInit()` makes `gl_Position` and the
 * 0..1 varying. The epilogue ALWAYS calls the initialization, even if the
 * user forgets it; it is idempotent, so a second call in the user code
 * does no harm.
 */
[[nodiscard]] inline std::string wrapVertex(
    const std::string& userCode,
    const lumi::multieffect::ParamGroup& parameter)
{
    std::string s = R"(#version 330 core
layout(location = 0) in vec2 _lumiPos;
out vec2 isf_FragNormCoord;
)";
    s += isfCommon();
    s += uniformDeclarations(parameter);
    s += R"(#define isf_vertShaderInit() { isf_FragNormCoord = _lumiPos * 0.5 + 0.5; gl_Position = vec4(_lumiPos, 0.0, 1.0); }
#define vv_vertShaderInit isf_vertShaderInit
#define main isf_main
#line 1
)";
    if (!userCode.empty())
    {
        s += userCode;
        if (userCode.back() != '\n') s += '\n';
    }
    else
    {
        // No vertex code of its own: only the standard initialization.
        s += "void main() { isf_vertShaderInit(); }\n";
    }
    s += R"(
#line 100000
#undef main
void main()
{
    isf_vertShaderInit();
    isf_main();
}
)";
    return s;
}

/// Starter shader of a freshly inserted node: a valid
/// ISF filter that does something visible from the first frame on and
/// demonstrates the contract.
[[nodiscard]] inline const char* starterFragment()
{
    return R"(// ISF-Filter: der Code laeuft unveraendert, so wie auf isf.video.
// Bildquellen holst du dir ueber IMG_THIS_PIXEL(<Name aus der Quellen-Liste>).
// Groessen: RENDERSIZE, TIME, TIMEDELTA, FRAMEINDEX
// LumiViz-Extras: bass, mid, treb, vol, beat
void main()
{
    vec4 quelle = IMG_THIS_PIXEL(inputImage);
    float welle = 0.5 + 0.5 * sin(TIME + isf_FragNormCoord.y * 12.0);
    gl_FragColor = vec4(quelle.rgb * (0.6 + 0.4 * welle) + bass * 0.2, 1.0);
}
)";
}

}  // namespace lumi::isffilter
