/**
 ****************************************************************************************
 * @file   MilkdropVisualizer.cpp
 * @brief  MD1 MilkDrop render core (Import-Phase Roadmap 6, M3)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * All render math is a 1:1 port of the MilkDrop3 reference (BSD, Nullsoft):
 * warp mesh ComputeGridAlphaValues (milkdropfs.cpp:1681-1857), basic waveform
 * DrawWave (:2682-3298) incl. SmoothWave (:2466), MD1 composite
 * ShowToUser_NoShaders (:3967-4287), borders/darken-center DrawSprites
 * (:3300-3405). Deliberate deviations are marked "PORT:" inline.
 *
 * Y convention: ONE internal math space (reference formulas verbatim, no
 * per-draw flips) — the single vertical flip happens in the composite pass.
 ****************************************************************************************
 */

#include "visualizers/MilkdropVisualizer.hpp"

#include "visualizers/milkdrop/MilkdropBlur.hpp"
#include "visualizers/milkdrop/MilkdropSerializer.hpp"
#include "visualizers/milkdrop/MilkdropSamplerName.hpp"
#include "visualizers/milkdrop/MilkdropRandom.hpp"
#include "visualizers/milkdrop/MilkdropTextureResolve.hpp"
#include "visualizers/milkdrop/MilkdropTrace.hpp"

#include <HlslTranspiler.hpp>

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFunctions>
#include <QRegularExpression>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>

// Die Kaltstart-Saat teilen sich App und MilkdropRef (S75) — nur so koennen
// beide Seiten eines Referenzvergleichs im selben Startzustand beginnen.
#include "visualizers/ColdStartSeed.hpp"

#ifdef Q_OS_WIN
// Diagnose S106: Zyklen und Kern des Render-Threads. Bewusst OHNE <windows.h> —
// dessen Makros (rad2, near, far ...) treffen Namen in dieser Datei.
extern "C"
{
__declspec(dllimport) void* __stdcall GetCurrentThread(void);
__declspec(dllimport) int __stdcall QueryThreadCycleTime(void* thread,
                                                         unsigned long long* cycles);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessorNumber(void);
}
#endif

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <utility>

using lumi::modules::ModuleParamDesc;
using lumi::modules::ParamType;
using lumi::modules::ParamValue;
using lumi::modules::PipelineStage;
using lumi::modules::SuperscopePoint;
using lumi::modules::SuperscopeRenderMode;
using lumi::scripting::ScriptContext;
using lumi::scripting::ScriptSlotHost;
using Slot = lumi::scripting::LuaScriptEngine::Slot;
namespace trace = lumi::milkdrop::trace;

namespace
{

// Diagnose (S106, "MilkDrop-Presets stocken manchmal"): was drawCustomShapes im
// laufenden Bild gebraucht hat — onRender liest es fuer die Zeile "langesBild".
// Je Render-Thread, weil mehrere Instanzen (Kanaele des Composers) nacheinander
// im selben Thread rechnen.
struct ShapeMeasurement
{
    double scriptMs = 0.0;    ///< Variablen setzen, Skript, Werte lesen
    double drawMs = 0.0;  ///< Puffer fuellen und GL-Aufrufe
    double area = 0.0;     ///< bedeckte Flaeche in Bildschirmen (Summe)
    double radMax = 0.0;      ///< groesster Radius einer Instanz
    int instances = 0;
};
thread_local ShapeMeasurement g_shapeMeasurement;

/// Prozessorzyklen, die der laufende Thread bisher verbraucht hat (nur Windows,
/// sonst 0). Zaehlt nur, solange der Thread wirklich rechnet: wenige Zyklen bei
/// langer Dauer heissen "hat gewartet", viele heissen "hat gerechnet".
std::uint64_t threadCycles()
{
#ifdef Q_OS_WIN
    unsigned long long cycles = 0;
    if (QueryThreadCycleTime(GetCurrentThread(), &cycles)) return cycles;
#endif
    return 0;
}

/// Nummer des logischen Prozessors, auf dem der Thread gerade laeuft (-1: unbekannt)
int threadCore()
{
#ifdef Q_OS_WIN
    return static_cast<int>(GetCurrentProcessorNumber());
#else
    return -1;
#endif
}

// -----------------------------------------------------------------------------------------
// Shaders (GLSL 330 core, matching the project's other visualizers)
// -----------------------------------------------------------------------------------------

const char* kTexVertexShader = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTex;
out vec2 vTex;
out vec2 vScr;
void main()
{
    vTex = aTex;
    vScr = aPos * 0.5 + 0.5;  // screen 0..1 (independent of echo-zoomed UVs)
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

// warp pass: previous frame sampled at the mesh UVs, dimmed by decay; uDecaySub
// is the file-default warp shader's `ret -= k` (baked, usually 0)
const char* kWarpFragmentShader = R"(#version 330 core
uniform sampler2D uTex;
uniform float uDecay;
uniform float uDecaySub;
uniform float uTruncate;
in vec2 vTex;
out vec4 frag;
void main()
{
    vec3 c = texture(uTex, vTex).rgb * uDecay - vec3(uDecaySub);
    // D3D9-UNORM8-Trunkierung (S64, R211): abschneiden statt runden, sonst
    // stallt der Decay bei v*(1-d) < 0,5/255 (Grauboden statt Schwarz).
    // uTruncate = Regelwerk-Schalter (Strang R): Modern rundet wie GL.
    if (uTruncate > 0.5) c = floor(c * 255.0 + 0.0001) / 255.0;
    frag = vec4(c, 1.0);
}
)";

// blur pass 1: long horizontal kernel + progressive range compression
// (GLSL port of blur1_ps.fx; constants come from MilkdropBlur.hpp)
const char* kBlurHFragmentShader = R"(#version 330 core
uniform sampler2D uTex;
uniform vec4 uTexSize;    // w, h, 1/w, 1/h of the SOURCE
uniform vec4 uW;          // w1..w4
uniform vec4 uD;          // d1..d4
uniform vec4 uScaleBias;  // fscale, fbias, wDiv, 0
in vec2 vTex;
out vec4 frag;
void main()
{
    vec2 uv2 = vTex + uTexSize.zw;      // + moves blur up/left by 1 px (reference)
    vec3 blur =
        (texture(uTex, uv2 + vec2( uD.x * uTexSize.z, 0.0)).rgb
       + texture(uTex, uv2 + vec2(-uD.x * uTexSize.z, 0.0)).rgb) * uW.x +
        (texture(uTex, uv2 + vec2( uD.y * uTexSize.z, 0.0)).rgb
       + texture(uTex, uv2 + vec2(-uD.y * uTexSize.z, 0.0)).rgb) * uW.y +
        (texture(uTex, uv2 + vec2( uD.z * uTexSize.z, 0.0)).rgb
       + texture(uTex, uv2 + vec2(-uD.z * uTexSize.z, 0.0)).rgb) * uW.z +
        (texture(uTex, uv2 + vec2( uD.w * uTexSize.z, 0.0)).rgb
       + texture(uTex, uv2 + vec2(-uD.w * uTexSize.z, 0.0)).rgb) * uW.w;
    blur *= uScaleBias.z;
    blur = blur * uScaleBias.x + vec3(uScaleBias.y);
    frag = vec4(blur, 1.0);
}
)";

// blur pass 2: short vertical kernel + edge darkening (blur2_ps.fx port)
const char* kBlurVFragmentShader = R"(#version 330 core
uniform sampler2D uTex;
uniform vec4 uTexSize;    // w, h, 1/w, 1/h of the SOURCE
uniform vec4 uWD;         // w1, w2, d1, d2
uniform vec4 uEdge;       // wDiv, edge_c1, edge_c2, edge_c3
in vec2 vTex;
out vec4 frag;
void main()
{
    vec2 uv2 = vTex + vec2(uTexSize.z, 0.0);
    vec3 blur =
        (texture(uTex, uv2 + vec2(0.0,  uWD.z * uTexSize.w)).rgb
       + texture(uTex, uv2 + vec2(0.0, -uWD.z * uTexSize.w)).rgb) * uWD.x +
        (texture(uTex, uv2 + vec2(0.0,  uWD.w * uTexSize.w)).rgb
       + texture(uTex, uv2 + vec2(0.0, -uWD.w * uTexSize.w)).rgb) * uWD.y;
    blur *= uEdge.x;
    float t = min(min(vTex.x, vTex.y), 1.0 - max(vTex.x, vTex.y));
    t = sqrt(t);
    t = uEdge.y + uEdge.z * clamp(t * uEdge.w, 0.0, 1.0);
    frag = vec4(blur * t, 1.0);
}
)";

// composite blur term: coeff*GetBlurN(uv) = tex*(coeff*(max-min)) + coeff*min,
// drawn additively over the base layers (stage B blur mixes)
const char* kBlurLayerFragmentShader = R"(#version 330 core
uniform sampler2D uTex;
uniform float uScale;
uniform float uBias;
in vec2 vTex;
out vec4 frag;
void main() { frag = vec4(texture(uTex, vTex).rgb * uScale + vec3(uBias), 1.0); }
)";

// vertex shader of the transpiled custom shaders (C1): uv from the mesh/quad,
// uv_orig from the (undistorted) position for the warp pass
const char* kCustomVertexShader = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTex;
out vec2 vTex;
out vec2 vUvOrig;
uniform bool uOrigFromPos;
void main()
{
    vTex = aTex;
    vUvOrig = uOrigFromPos ? (aPos * 0.5 + 0.5) : aTex;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

// include.fx-Gegenstueck (C1): every uniform/macro the transpiled preset code
// may reference. Inactive sampler uniforms are optimised away by the linker,
// so declaring the full set costs nothing.
//
// `referenzRaum` (S130, Entscheide WP1/WP2): der Shader rechnet im Raum der
// Referenz (y nach unten); unsere Texturen — Puffer, Blur, geladene Bilder —
// liegen in GL-Lage (y nach oben). Jedes Lesen geht deshalb ueber `lv_koord`,
// die EINE Umrechnung. Aus = `lv_koord` reicht durch (der Look bis S129).
[[nodiscard]] std::string milkCustomPreamble(bool referenceSpace)
{
    std::string s = R"(#version 330 core
in vec2 vTex;
in vec2 vUvOrig;
out vec4 fragOut;
uniform sampler2D sampler_main;
uniform sampler2D sampler_fc_main;
uniform sampler2D sampler_pc_main;
uniform sampler2D sampler_fw_main;
uniform sampler2D sampler_pw_main;
uniform sampler2D sampler_blur1;
uniform sampler2D sampler_blur2;
uniform sampler2D sampler_blur3;
uniform vec4 texsize;
uniform vec4 aspect;
uniform float time;
uniform float fps;
uniform float frame;
uniform float progress;
uniform float bass;
uniform float mid;
uniform float treb;
uniform float vol;
uniform float bass_att;
uniform float mid_att;
uniform float treb_att;
uniform float vol_att;
uniform vec4 rand_preset;
uniform vec4 rand_frame;
uniform vec4 roam_cos;
uniform vec4 roam_sin;
uniform vec4 slow_roam_cos;
uniform vec4 slow_roam_sin;
uniform float blur1_min;
uniform float blur1_max;
uniform float blur2_min;
uniform float blur2_max;
uniform float blur3_min;
uniform float blur3_max;
uniform vec4 _blur_scale;
uniform vec2 _blur_sb3;
uniform vec3 _hue0 = vec3(1.0);
uniform vec3 _hue1 = vec3(1.0);
uniform vec3 _hue2 = vec3(1.0);
uniform vec3 _hue3 = vec3(1.0);
const float M_PI = 3.14159265359;
const float M_PI_2 = 6.28318530718;         // include.fx: 2*pi (NICHT pi/2)
const float M_INV_PI_2 = 0.159154943091895; // 1/(2*pi)
)";
    s += referenceSpace ? "vec2 lv_koord(vec2 p) { return vec2(p.x, 1.0 - p.y); }  // Referenz (y nach unten) -> GL\n"
                      : "vec2 lv_koord(vec2 p) { return p; }  // bisher: der Shader rechnet in GL-Lage\n";
    s += R"(vec4 lv_tex2D(sampler2D s, vec2 p) { return texture(s, lv_koord(p)); }
vec4 lv_tex2Dlod(sampler2D s, vec2 p, float l) { return textureLod(s, lv_koord(p), l); }
vec3 GetMain(vec2 p) { return texture(sampler_main, lv_koord(p)).rgb; }
vec3 GetPixel(vec2 p) { return texture(sampler_main, lv_koord(p)).rgb; }
vec3 GetBlur1(vec2 p) { return texture(sampler_blur1, lv_koord(p)).rgb * _blur_scale.x + _blur_scale.y; }
vec3 GetBlur2(vec2 p) { return texture(sampler_blur2, lv_koord(p)).rgb * _blur_scale.z + _blur_scale.w; }
vec3 GetBlur3(vec2 p) { return texture(sampler_blur3, lv_koord(p)).rgb * _blur_sb3.x + _blur_sb3.y; })";
    s += R"(
float lum(vec3 v) { return dot(v, vec3(0.32, 0.49, 0.29)); }
// D3D9-Divisionsvertrag (Transpiler emittiert _div): Legacy-Float kennt kein
// NaN aus 0/0 (0*rcp(0)=0) und rcp(0) bleibt endlich — IEEE-NaN wuerde jede
// Summe vergiften (S64, Rainbow Attack NEON: Vollschwarz).
float _div(float a, float b) { return (b == 0.0) ? (sign(a) * 1.0e30) : (a / b); }
vec2 _div(vec2 a, vec2 b) { return vec2(_div(a.x, b.x), _div(a.y, b.y)); }
vec3 _div(vec3 a, vec3 b) { return vec3(_div(a.x, b.x), _div(a.y, b.y), _div(a.z, b.z)); }
vec4 _div(vec4 a, vec4 b) { return vec4(_div(a.x, b.x), _div(a.y, b.y), _div(a.z, b.z), _div(a.w, b.w)); }
)";
    // q1..q32 + noise samplers (base + fc/pc/fw/pw prefixes) + texsize_noise_*
    for (int i = 1; i <= 32; ++i) s += "uniform float q" + std::to_string(i) + ";\n";
    // Rohe q-Baenke (include.fx: _qa.._qh = je 4 q-Werte; manche Presets
    // lesen sie direkt, C3/S43)
    for (char bank = 'a'; bank <= 'h'; ++bank)
        s += std::string("uniform vec4 _q") + bank + ";\n";
    for (const char* base : {"noise_lq", "noise_lq_lite", "noise_mq", "noise_hq"})
    {
        s += std::string("uniform sampler2D sampler_") + base + ";\n";
        for (const char* prefix : {"fc_", "pc_", "fw_", "pw_"})
            s += std::string("uniform sampler2D sampler_") + prefix + base + ";\n";
        s += std::string("uniform vec4 texsize_") + base + ";\n";
    }
    // 24 Rotationsmatrizen (S52). HLSL float4x3 = GLSL mat3x4; die Presets
    // benutzen sie als mul(float4(...), rot_xx) -> float3.
    for (const char* group : {"s", "d", "f", "vf", "uf", "rand"})
        for (int i = 1; i <= 4; ++i)
            s += std::string("uniform mat3x4 rot_") + group + std::to_string(i) + ";\n";
    // Volumen-Noise (C3, S43): 3D-Sampler + texsize wie die 2D-Varianten
    for (const char* base : {"noisevol_lq", "noisevol_hq"})
    {
        s += std::string("uniform sampler3D sampler_") + base + ";\n";
        for (const char* prefix : {"fc_", "pc_", "fw_", "pw_"})
            s += std::string("uniform sampler3D sampler_") + prefix + base + ";\n";
        s += std::string("uniform vec4 texsize_") + base + ";\n";
    }
    return s;
}

using lumi::milkdrop::parseSamplerName;
using lumi::milkdrop::SamplerName;

/// Sampler names the preamble already declares (user re-declarations skip these)
[[nodiscard]] bool preambleDeclares(const std::string& name)
{
    if (name.rfind("texsize_", 0) == 0)
    {
        const std::string base = name.substr(8);
        return base == "noise_lq" || base == "noise_lq_lite" || base == "noise_mq" ||
               base == "noise_hq" || base == "noisevol_lq" || base == "noisevol_hq";
    }
    const std::string base = parseSamplerName(name).root;
    return base == "main" || base == "blur1" || base == "blur2" || base == "blur3" ||
           base == "noise_lq" || base == "noise_lq_lite" || base == "noise_mq" ||
           base == "noise_hq" || base == "noisevol_lq" || base == "noisevol_hq";
}

/// Full fragment source from a transpile result (preamble + globals + main).
/// `warp`: der Warp-Pass (uv und uv_orig kommen aus dem Mesh in GL-Lage);
/// `referenzRaum` (S130, WP1/WP2): der Shader sieht uv/uv_orig wie die Referenz
/// (y nach unten) und liest ueber `lv_koord` — der Comp bekommt uv schon so
/// vom Praesentations-Quad (S75), der Warp wird hier umgerechnet.
/// Seit S131 (Entscheid Patrik S1 a) gehoeren auch `rad`/`ang` dazu: wie die
/// Vertex-Attribute der Referenz, im Warp aus dem Mesh (plugin.cpp:2289/2293:
/// x/y in -1..1, y nach oben, rad an den Ecken 1,25 bei 4:3), im Comp aus
/// `UvToMathSpace` (milkdropfs.cpp:3779: rad an den Ecken 1, ang in 0..2pi).
/// Aus = die Formel bis S130 (halbes rad, ang mit y in der Lage des Shaders).
[[nodiscard]] std::string assembleCustomFragment(const lumi::hlsl::HlslResult& r, bool warp,
                                                 bool truncateUnorm, bool referenceSpace)
{
    std::string s = milkCustomPreamble(referenceSpace);
    for (const std::string& name : r.customSamplers)
    {
        if (!preambleDeclares(name)) s += "uniform sampler2D " + name + ";\n";
    }
    for (const std::string& name : r.customTexsizes)
    {
        if (!preambleDeclares(name)) s += "uniform vec4 " + name + ";\n";
    }
    s += r.glslGlobals;
    s += "void main()\n{\n";
    s += warp && referenceSpace ? "    vec2 uv = vec2(vTex.x, 1.0 - vTex.y);  // GL -> Referenz (y nach unten)\n"
                                "    vec2 uv_orig = vec2(vUvOrig.x, 1.0 - vUvOrig.y);\n"
                              : "    vec2 uv = vTex;\n"
                                "    vec2 uv_orig = vUvOrig;\n";
    if (!referenceSpace)
    {
        s += R"(    float rad = length((uv_orig - 0.5) * aspect.xy);
    float ang = atan((uv_orig.y - 0.5) * aspect.y, (uv_orig.x - 0.5) * aspect.x);
)";
    }
    else if (warp)
    {
        // Mesh der Referenz in GL-Lage (y nach oben) = vUvOrig; die Mitte hat ang 0
        s += R"(    vec2 lv_xy = (vUvOrig * 2.0 - 1.0) * aspect.xy;
    float rad = length(lv_xy);
    float ang = (lv_xy.x == 0.0 && lv_xy.y == 0.0) ? 0.0 : atan(lv_xy.y, lv_xy.x);
)";
    }
    else
    {
        // UvToMathSpace: u/v des Comp-Gitters (y nach unten) = uv_orig
        s += R"(    vec2 lv_xy = (uv_orig * 2.0 - 1.0) * aspect.xy;
    float rad = length(lv_xy) / length(aspect.xy);
    float ang = (lv_xy.x == 0.0 && lv_xy.y == 0.0) ? 0.0 : atan(lv_xy.y, lv_xy.x);
    if (ang < 0.0) ang += 6.2831853071796;
)";
    }
    s += R"(    // fShader colour-wash: raw corner hues, bilinear like the comp-grid Diffuse
    // (milkdropfs.cpp:4341-4357; the shader text mixes in its own fShader share)
    vec3 hue_shader = _hue0 * (uv_orig.x * uv_orig.y) +
                      _hue1 * ((1.0 - uv_orig.x) * uv_orig.y) +
                      _hue2 * (uv_orig.x * (1.0 - uv_orig.y)) +
                      _hue3 * ((1.0 - uv_orig.x) * (1.0 - uv_orig.y));
    vec3 ret = vec3(0.0);
)";
    s += r.glslBody;
    if (truncateUnorm)
    {
        // D3D9-UNORM8-Trunkierung (S64, R211): D3D9 schneidet beim 8-bit-
        // Write AB, GL rundet zur naechsten Stufe — multiplikativer Decay
        // stallt sonst bei v*(1-d) < 0,5/255 (Grauboden exakt 16/255 bei
        // decay 0,97). Nur der Feedback-Pfad (Warp) braucht das; der Comp
        // schreibt auf den Bildschirm, ohne Rueckkopplung.
        s += "    fragOut = vec4(floor(ret * 255.0 + 0.0001) / 255.0, 1.0);\n}\n";
    }
    else
    {
        s += "    fragOut = vec4(ret, 1.0);\n}\n";
    }
    return s;
}

// composite pass: texture x uniform colour (gamma/echo passes drive uColor).
// uHue0..3 = fShader colour-wash corners (milkdropfs.cpp:4033-4062), defaults
// stay neutral for every other user of this program; interpolation matches the
// shader-path bilinear weights (:4350-4357), y=1 = top.
const char* kTexFragmentShader = R"(#version 330 core
uniform sampler2D uTex;
uniform vec4 uColor;
uniform vec3 uHue0 = vec3(1.0);
uniform vec3 uHue1 = vec3(1.0);
uniform vec3 uHue2 = vec3(1.0);
uniform vec3 uHue3 = vec3(1.0);
in vec2 vTex;
in vec2 vScr;
out vec4 frag;
void main()
{
    vec3 hue = uHue0 * (vScr.x * vScr.y) + uHue1 * ((1.0 - vScr.x) * vScr.y) +
               uHue2 * (vScr.x * (1.0 - vScr.y)) +
               uHue3 * ((1.0 - vScr.x) * (1.0 - vScr.y));
    frag = vec4(texture(uTex, vTex).rgb * uColor.rgb * hue, uColor.a);
}
)";

/// fShader-Farbwash: 4 Ecken-Farben (milkdropfs.cpp:4044-4059). amount = 1.0
/// liefert die Roh-Farben (Shader-Pfad reicht sie unvermischt durch), sonst
/// den MD1-Mix gegen Weiss: shade*amount + (1-amount).
void computeHueCorners(double timeSec, const std::array<float, 4>& randStart,
                       float amount, float out[4][3])
{
    const float t = static_cast<float>(timeSec) * 30.0f;
    for (int i = 0; i < 4; ++i)
    {
        const float fi = static_cast<float>(i);
        float s[3];
        s[0] = 0.6f + 0.3f * std::sin(t * 0.0143f + 3.0f + fi * 21.0f + randStart[3]);
        s[1] = 0.6f + 0.3f * std::sin(t * 0.0107f + 1.0f + fi * 13.0f + randStart[1]);
        s[2] = 0.6f + 0.3f * std::sin(t * 0.0129f + 6.0f + fi * 9.0f + randStart[2]);
        const float mx = std::max(s[0], std::max(s[1], s[2]));
        for (int k = 0; k < 3; ++k)
        {
            out[i][k] = (0.5f + 0.5f * (s[k] / mx)) * amount + (1.0f - amount);
        }
    }
}

// textured custom shapes: pos + uv + per-vertex colour (centre/edge gradient)
const char* kShapeVertexShader = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTex;
layout(location = 2) in vec4 aColor;
out vec2 vTex;
out vec4 vColor;
void main() { vTex = aTex; vColor = aColor; gl_Position = vec4(aPos, 0.0, 1.0); }
)";

const char* kShapeFragmentShader = R"(#version 330 core
uniform sampler2D uTex;
in vec2 vTex;
in vec4 vColor;
out vec4 frag;
void main() { frag = vec4(texture(uTex, vTex).rgb * vColor.rgb, vColor.a); }
)";

// untextured geometry: borders, darken-center, post filters
const char* kColorVertexShader = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
out vec4 vColor;
void main() { vColor = aColor; gl_Position = vec4(aPos, 0.0, 1.0); }
)";

const char* kColorFragmentShader = R"(#version 330 core
in vec4 vColor;
out vec4 frag;
void main() { frag = vColor; }
)";

[[nodiscard]] double clampd(double v, double lo, double hi)
{
    return std::max(lo, std::min(hi, v));
}

/// texture-size dependent alpha buckets used by wave modes 2/3/5 (DrawWave)
[[nodiscard]] double sizeBucketAlpha(int width, double a256, double a512, double a1024,
                                     double a2048)
{
    if (width < 384) return a256;
    if (width < 768) return a512;
    if (width < 1536) return a1024;
    return a2048;
}

/// SmoothWave (milkdropfs.cpp:2466-2494): doubles the vertex count with a
/// 4-tap smoothed in-between point; segments (nBreak) are smoothed separately.
void smoothWaveSegment(const std::vector<SuperscopePoint>& in, int start, int count,
                       std::vector<SuperscopePoint>& out)
{
    constexpr float c1 = -0.15f;
    constexpr float c2 = 1.15f;
    constexpr float c3 = 1.15f;
    constexpr float c4 = -0.15f;
    constexpr float invSum = 1.0f / (c1 + c2 + c3 + c4);

    for (int i = 0; i < count; ++i)
    {
        const int iBelow = start + std::max(0, i - 1);
        const int iAbove = start + std::min(count - 1, i + 1);
        const int iAbove2 = start + std::min(count - 1, i + 2);

        out.push_back(in[static_cast<std::size_t>(start + i)]);
        SuperscopePoint mid = in[static_cast<std::size_t>(start + i)];
        mid.x = (c1 * in[static_cast<std::size_t>(iBelow)].x +
                 c2 * in[static_cast<std::size_t>(start + i)].x +
                 c3 * in[static_cast<std::size_t>(iAbove)].x +
                 c4 * in[static_cast<std::size_t>(iAbove2)].x) *
                invSum;
        mid.y = (c1 * in[static_cast<std::size_t>(iBelow)].y +
                 c2 * in[static_cast<std::size_t>(start + i)].y +
                 c3 * in[static_cast<std::size_t>(iAbove)].y +
                 c4 * in[static_cast<std::size_t>(iAbove2)].y) *
                invSum;
        mid.skip = false;
        out.push_back(mid);
    }
}

/// Liang-Barsky style clip of a segment endpoint pair against |x|,|y| <= 1.1
/// (DrawWave modes 6/7/8 clip their line ends, milkdropfs.cpp:3062-3112)
void clipEdgeToRect(float& x0, float& y0, float& x1, float& y1)
{
    constexpr float kLim = 1.1f;
    float t0 = 0.0f;
    float t1 = 1.0f;
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float p[4] = {-dx, dx, -dy, dy};
    const float q[4] = {x0 + kLim, kLim - x0, y0 + kLim, kLim - y0};
    for (int i = 0; i < 4; ++i)
    {
        if (std::fabs(p[i]) < 1e-12f)
        {
            if (q[i] < 0.0f) return;  // fully outside, keep as-is (degenerate)
            continue;
        }
        const float r = q[i] / p[i];
        if (p[i] < 0.0f)
        {
            t0 = std::max(t0, r);
        }
        else
        {
            t1 = std::min(t1, r);
        }
    }
    if (t0 > t1) return;
    const float nx0 = x0 + dx * t0;
    const float ny0 = y0 + dy * t0;
    x1 = x0 + dx * t1;
    y1 = y0 + dy * t1;
    x0 = nx0;
    y0 = ny0;
}

// -----------------------------------------------------------------------------------------
// Preset-Sprites (Port DrawUserSprites, milkdropfs.cpp:3432-3777): Textur × Farbe;
// uUseTexAlpha nur im Colorkey-Modus 4 (Referenz: ALPHAOP MODULATE statt DIFFUSE)
// -----------------------------------------------------------------------------------------
constexpr char kSpriteVertexShader[] = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
out vec2 vUv;
void main()
{
    vUv = aUv;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

constexpr char kSpriteFragmentShader[] = R"(#version 330 core
in vec2 vUv;
out vec4 fragColor;
uniform sampler2D uTex;
uniform vec4 uColor;
uniform bool uUseTexAlpha;
void main()
{
    vec4 t = texture(uTex, vUv);
    float a = uUseTexAlpha ? t.a * uColor.a : uColor.a;
    fragColor = vec4(t.rgb * uColor.rgb, a);
}
)";

/// Trace-Hilfe (Session 41): ShaderClass lesbar machen
const char* traceShaderClassName(lumi::milk::ShaderClass c)
{
    switch (c)
    {
    case lumi::milk::ShaderClass::None: return "None(MD1)";
    case lumi::milk::ShaderClass::Md1Default: return "Md1Default(baked)";
    case lumi::milk::ShaderClass::Md1Plus: return "Md1Plus(baked)";
    case lumi::milk::ShaderClass::Custom: return "Custom(C1)";
    }
    return "?";
}

} // namespace

// =============================================================================================
// Construction / preset loading
// =============================================================================================

MilkdropVisualizer::MilkdropVisualizer()
    : VisualizerBase(QStringLiteral("milkdrop"), QStringLiteral("Milkdrop"),
                     QStringLiteral("MilkDrop preset host (MD1 core, import target)"))
{
    // Build-Stempel dieser Uebersetzungseinheit → beweist, WELCHER Code-Stand
    // im laufenden Binary steckt (Session-40-Verdacht "veraltetes Binary")
    trace::log(QStringLiteral("MilkdropVisualizer erstellt (Uebersetzt: %1 %2)")
                   .arg(QLatin1String(__DATE__))
                   .arg(QLatin1String(__TIME__)));
}

std::string MilkdropVisualizer::debugAssembleFragment(const std::string& hlslText,
                                                      bool isWarp, bool referenceSpace)
{
    lumi::hlsl::TranspileOptions opts;
    opts.referenceSpace = referenceSpace;              // S130
    opts.squareMatrixRowWise = referenceSpace;  // S131, S2 a: derselbe Schalter
    const lumi::hlsl::HlslResult r = lumi::hlsl::transpile(
        hlslText, isWarp ? lumi::hlsl::ShaderKind::Warp : lumi::hlsl::ShaderKind::Comp, opts);
    if (!r.ok) return "// TRANSPILE-FEHLER: " + r.error;
    return assembleCustomFragment(r, isWarp, isWarp, opts.referenceSpace);
}

const char* MilkdropVisualizer::debugCustomVertexShader()
{
    return kCustomVertexShader;
}

bool MilkdropVisualizer::loadMilkFile(const QString& path, QStringList* report)
{
    trace::log(QStringLiteral("loadMilkFile: %1").arg(path));
    const lumi::milk::ParseResult parsed =
        lumi::milk::parseFile(std::filesystem::path(path.toStdWString()));
    if (!parsed.ok)
    {
        trace::log(QStringLiteral("loadMilkFile: PARSER-FEHLER: %1")
                       .arg(QString::fromStdString(parsed.error)));
        if (report != nullptr)
        {
            report->append(QStringLiteral("Parser: %1")
                               .arg(QString::fromStdString(parsed.error)));
        }
        return false;
    }
    if (report != nullptr)
    {
        for (const std::string& w : parsed.warnings)
        {
            report->append(QStringLiteral("Parser: %1").arg(QString::fromStdString(w)));
        }
        if (!parsed.sprites.empty())
        {
            report->append(QStringLiteral("ℹ %1 Sprite(s) — werden gerendert "
                                          "(Bild-Status folgt unten)")
                               .arg(parsed.sprites.size()));
        }
    }

    lumi::milkdrop::PresetState state = lumi::milkdrop::translate(parsed);
    state.name = QFileInfo(path).completeBaseName().toStdString();
    m_presetDir = QFileInfo(path).absolutePath();
    applyState(std::move(state), report);
    return true;
}

bool MilkdropVisualizer::loadPresetDocument(const QString& path, QStringList* report)
{
    trace::log(QStringLiteral("loadPresetDocument: %1").arg(path));
    lumi::milkdrop::PresetState state;
    if (!lumi::milkdrop::loadPresetFromFile(path, state, report))
    {
        trace::log(QStringLiteral("loadPresetDocument: Laden fehlgeschlagen"));
        return false;
    }
    if (state.name.empty())
    {
        state.name = QFileInfo(path).completeBaseName().toStdString();
    }
    m_presetDir = QFileInfo(path).absolutePath();
    applyState(std::move(state), report);
    return true;
}

bool MilkdropVisualizer::savePresetDocument(const QString& path) const
{
    return lumi::milkdrop::savePresetToFile(m_state, path);
}

void MilkdropVisualizer::applyPresetState(lumi::milkdrop::PresetState state,
                                          const QString& presetDir, QStringList* report)
{
    trace::log(QStringLiteral("applyPresetState: '%1' (Meganode, dir='%2')")
                   .arg(QString::fromStdString(state.name))
                   .arg(presetDir));
    m_presetDir = presetDir;
    applyState(std::move(state), report);
}

void MilkdropVisualizer::applyState(lumi::milkdrop::PresetState state, QStringList* report)
{
    m_state = std::move(state);
    trace::log(QStringLiteral("applyState: '%1' | PS%2 | warp=%3 (%4 Zeichen) | "
                              "comp=%5 (%6 Zeichen)")
                   .arg(QString::fromStdString(m_state.name))
                   .arg(m_state.psVersion)
                   .arg(QLatin1String(traceShaderClassName(m_state.warpInfo.shaderClass)))
                   .arg(m_state.warpShaderText.size())
                   .arg(QLatin1String(traceShaderClassName(m_state.compInfo.shaderClass)))
                   .arg(m_state.compShaderText.size()));

    // Diagnose-Override (Prüfstand, Strang R): LUMIVIZ_MILKDROP_REGELWERK=
    // modern|legacy erzwingt die Betriebsart unabhängig vom Dokument — reiner
    // Werkzeug-Schalter wie NOSEED/DUMP_WARP, kein App-Zustand (wird nicht
    // persistiert; m_state ist eine Kopie des Node-Zustands).
    // Diagnose-Override (Prüfstand S80): LUMIVIZ_MILKDROP_HALBTEXEL=1 setzt die
    // Gestaltung auf „Weicher Sog ↖" = den Stand vor S80 — fuer Vorher/Nachher-
    // Messungen an .milk-Dateien, die selbst kein Gestaltungsfeld tragen.
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_HALBTEXEL"))
    {
        m_state.layoutLinOn = true;
        m_state.layoutLinStrength = 0.7071;
        m_state.layoutLinDirection = 135.0;
        m_state.layoutSmoothOn = true;
        m_state.layoutSmooth = 1.0;
    }
    // Diagnose (S80): LUMIVIZ_MILKDROP_AUDIO=original|bisher erzwingt die Audio-
    // Werte der Custom-Waves fuer .milk-Messungen (Feld audioOriginal)
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_AUDIO"))
        m_state.audioOriginal = qgetenv("LUMIVIZ_MILKDROP_AUDIO") == "original";
    // Diagnose (S81): LUMIVIZ_MILKDROP_ASPEKT=original|bisher erzwingt das
    // Seitenverhaeltnis der Custom-Waves (Feld aspektOriginal)
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_ASPEKT"))
        m_state.aspectOriginal = qgetenv("LUMIVIZ_MILKDROP_ASPEKT") == "original";
    // Diagnose (S130): LUMIVIZ_MILKDROP_WARP_Y / LUMIVIZ_MILKDROP_COMP_Y =
    // original|bisher erzwingen die Y-Richtung der Shader (Felder warpYOriginal,
    // compYOriginal) — fuer Vergleichslaeufe vorher/nachher
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_WARP_Y"))
        m_state.warpYOriginal = qgetenv("LUMIVIZ_MILKDROP_WARP_Y") == "original";
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_COMP_Y"))
        m_state.compYOriginal = qgetenv("LUMIVIZ_MILKDROP_COMP_Y") == "original";
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_REGELWERK"))
    {
        const QByteArray v = qgetenv("LUMIVIZ_MILKDROP_REGELWERK").toLower();
        if (v == "modern")
            m_state.ruleset = lumi::milkdrop::Ruleset::Modern;
        else if (v == "legacy")
            m_state.ruleset = lumi::milkdrop::Ruleset::Legacy;
        trace::log(QStringLiteral("applyState: Regelwerk-Override aktiv (%1)")
                       .arg(QString::fromLatin1(v)));
    }

    // Regelwerk (Strang R): MD1erzwingen verwirft die WIRKUNG der Shader-Texte
    // je Stufe (Klassifikation → None, der exakte MD1-Pfad rendert — die
    // S64-Strip-Bisektion als App-Feature). Die Texte selbst bleiben im State
    // (Panel/Persistenz); Auto/PS2/PS3 ändern am Renderweg nichts, die
    // GLSL-330-Emission ist für beide PS-Stufen identisch.
    {
        using lumi::milkdrop::PsOverride;
        const auto forceMd1 = [&report](lumi::milk::ShaderInfo& info, const char* which) {
            if (info.shaderClass == lumi::milk::ShaderClass::None) return;
            info = lumi::milk::ShaderInfo{};
            trace::log(QStringLiteral("applyState: %1-Shader per Regelwerk auf MD1 "
                                      "erzwungen (Custom-Text bleibt erhalten)")
                           .arg(QLatin1String(which)));
            if (report != nullptr)
            {
                report->append(QStringLiteral("ℹ %1-Shader: MD1 erzwungen (Regelwerk) — "
                                              "Shader-Text wird ignoriert")
                                   .arg(QLatin1String(which)));
            }
        };
        if (m_state.psWarp == PsOverride::ForceMD1) forceMd1(m_state.warpInfo, "Warp");
        if (m_state.psComp == PsOverride::ForceMD1) forceMd1(m_state.compInfo, "Comp");
    }

    if (report != nullptr)
    {
        // stage-B classification (M5): default-family shaders are exact, custom
        // shaders fall back to the MD1 path with a feature summary
        using lumi::milk::ShaderClass;
        const auto featureSummary = [](const lumi::milk::ShaderInfo& info) {
            QStringList features;
            if (info.usesBlur[0] || info.usesBlur[1] || info.usesBlur[2])
                features << QStringLiteral("Blur");
            if (info.usesNoise) features << QStringLiteral("Noise");
            if (info.usesTexture) features << QStringLiteral("Texturen");
            if (info.usesRand) features << QStringLiteral("Zufall");
            return features.isEmpty() ? QStringLiteral("einfach") : features.join(QStringLiteral("/"));
        };
        const auto describe = [&](const char* which, const lumi::milk::ShaderInfo& info) {
            switch (info.shaderClass)
            {
            case ShaderClass::None:
                break;
            // "ℹ "-Praefix = reine Bestaetigung (MainWindow zeigt dafuer KEINEN
            // Hinweis-Dialog — nur echte Warnungen poppen auf)
            case ShaderClass::Md1Default:
                report->append(QStringLiteral("ℹ %1-Shader = generierter MD1-Default → exakt "
                                              "(eingebackene Konstanten)")
                                   .arg(QLatin1String(which)));
                break;
            case ShaderClass::Md1Plus:
                report->append(QStringLiteral("ℹ %1-Shader = MD1-Default + Blur-/Gain-Mix → "
                                              "exakt übersetzt (Stufe B)")
                                   .arg(QLatin1String(which)));
                break;
            case ShaderClass::Custom:
                // Ergebnis (C1-uebersetzt oder MD1-Fallback) meldet
                // prepareCustomShaders direkt im Anschluss
                report->append(QStringLiteral("ℹ Custom-%1-Shader (PS%2, %3 Zeilen, %4)")
                                   .arg(QLatin1String(which))
                                   .arg(m_state.psVersion)
                                   .arg(info.codeLines)
                                   .arg(featureSummary(info)));
                break;
            }
        };
        describe("Warp", m_state.warpInfo);
        describe("Comp", m_state.compInfo);
        if (m_state.compInfo.hueMix > 0.001)
        {
            report->append(QStringLiteral(
                "ℹ Comp-Shader nutzt hue_shader (fShader-Farbwash, Anteil %1)")
                               .arg(m_state.compInfo.hueMix));
        }
    }

    prepareCustomShaders(report);
    rebuildScripts(report);
    rebuildSprites(report);
    // fShader-Farbwash: Zufalls-Phasen je Preset-Ladung — Port von
    // m_fRandStart (plugin.cpp:6623-6626, dieselben Modulo-Spannen)
    {
        unsigned int hs = m_randSeed ^ 0x5bd1e995u;
        const auto r01 = [](unsigned int& s) {
            s = s * 1664525u + 1013904223u;
            return static_cast<float>(s >> 8) / 16777216.0f;
        };
        m_hueRandStart = {r01(hs) * 648.41f, r01(hs) * 537.51f,
                          r01(hs) * 426.61f, r01(hs) * 315.71f};
    }
    m_time = 0.0;
    m_frame = 0;
    m_monitor = 0.0;
    m_initRan = false;
    m_traceLoadFrames = 5;  // Lade-Diagnose (S66): Audio-Futter der ersten Frames
}

void MilkdropVisualizer::rebuildScripts(QStringList* report)
{
    m_context = std::make_shared<ScriptContext>();
    // Skript-Zufall (S80, Entscheid Patrik a): Preset-Schalter eelRandOriginal
    // schaltet rand() auf den ns-eel2-Generator (MT19937, Kommazahl —
    // NseelZufall.hpp). LUMIVIZ_MILKDROP_EEL_RAND=original erzwingt es fuer
    // Messlaeufe an .milk-Dateien (die den Schalter nicht tragen).
    if (m_state.eelRandOriginal || qgetenv("LUMIVIZ_MILKDROP_EEL_RAND") == "original")
    {
        m_context->setMilkdropRand(true);
        // Messhilfe: k Zuege vorab verbrauchen (Stromversatz zur Referenz suchen)
        const int skip = qEnvironmentVariableIntValue("LUMIVIZ_MILKDROP_EEL_RAND_SKIP");
        for (int i = 0; i < skip; ++i) (void)m_context->nextMilkRand(1.0);
    }
    m_script = std::make_unique<ScriptSlotHost>("milkdrop", m_context,
                                                ScriptSlotHost::Dialect::Milkdrop);
    m_script->setSource(Slot::Init, m_state.perFrameInit);
    m_script->setSource(Slot::Frame, m_state.perFrame);
    m_script->setSource(Slot::Point, m_state.perPixel);
    if (!m_script->compileAll() && report != nullptr)
    {
        report->append(QStringLiteral("Skript: %1")
                           .arg(QString::fromStdString(m_script->lastError())));
    }

    // custom waves/shapes: one host each (own engine env, SHARED preset context)
    m_waveRt.clear();
    for (const lumi::milkdrop::WaveState& ws : m_state.waves)
    {
        if (!ws.enabled) continue;
        WaveRuntime rt;
        rt.def = ws;
        rt.script = std::make_unique<ScriptSlotHost>(
            "milkwave" + std::to_string(ws.index), m_context,
            ScriptSlotHost::Dialect::Milkdrop);
        rt.script->setSource(Slot::Init, ws.initCode);
        rt.script->setSource(Slot::Frame, ws.frameCode);
        rt.script->setSource(Slot::Point, ws.pointCode);
        if (!rt.script->compileAll() && report != nullptr)
        {
            report->append(QStringLiteral("Wave %1: %2")
                               .arg(ws.index)
                               .arg(QString::fromStdString(rt.script->lastError())));
        }
        m_waveRt.push_back(std::move(rt));
    }
    m_shapeRt.clear();
    for (const lumi::milkdrop::ShapeState& ss : m_state.shapes)
    {
        if (!ss.enabled) continue;
        ShapeRuntime rt;
        rt.def = ss;
        rt.script = std::make_unique<ScriptSlotHost>(
            "milkshape" + std::to_string(ss.index), m_context,
            ScriptSlotHost::Dialect::Milkdrop);
        rt.script->setSource(Slot::Init, ss.initCode);
        rt.script->setSource(Slot::Frame, ss.frameCode);
        if (!rt.script->compileAll() && report != nullptr)
        {
            report->append(QStringLiteral("Shape %1: %2")
                               .arg(ss.index)
                               .arg(QString::fromStdString(rt.script->lastError())));
        }
        m_shapeRt.push_back(std::move(rt));
    }
}

// =============================================================================================
// Audio / per-frame script plumbing
// =============================================================================================

void MilkdropVisualizer::updateAudio(float deltaTime)
{
    m_time += deltaTime;
    if (deltaTime > 1e-4f)
    {
        m_fps = m_fps * 0.95 + (1.0 / deltaTime) * 0.05;
        m_fps = clampd(m_fps, 1.0, 240.0);
    }

    // --- band loudness (MilkLoudness, M2): equal-octave thirds 200..11025 Hz --------------
    // S43-Fix („Rock The House schwarz"): ueber die KANAL-Getter lesen, nicht
    // getSpectrum() — der Chain-Node-Pfad fuettert nur updateAudioStereo()
    // (m_spectrumL/R), der Mono-Puffer bleibt dort leer (bass war konstant 1.0,
    // Guard). Die Getter fallen bei Mono-Zufuhr selbst auf m_spectrum zurueck;
    // L/R werden gemischt wie in der Referenz-Sound-Analyse.
    const std::vector<float> specL = getSpectrumChannel(0);
    const std::vector<float> specR = getSpectrumChannel(1);
    std::vector<float> spec = specL;
    if (spec.size() == specR.size())
    {
        for (std::size_t i = 0; i < spec.size(); ++i)
            spec[i] = 0.5f * (spec[i] + specR[i]);
    }
    double imm[3] = {0.0, 0.0, 0.0};
    if (m_state.audioOriginal)
    {
        // Audio wie MilkDrop 2 (S80): die Aufbereitung des Kerns je Frame —
        // 8-bit-Welle, Spektrum, Ausrichtung, Bandenergien (MilkdropAudio.hpp)
        std::array<std::array<float, 576>, 2> raw{};
        for (int ch = 0; ch < 2; ++ch)
        {
            const std::vector<float> w = getWaveformChannel(ch);
            const int n = static_cast<int>(w.size());
            for (int i = 0; i < 576 && n >= 2; ++i)
            {
                const double pos = static_cast<double>(i) * (n - 1) / 575.0;
                const int i0 = static_cast<int>(pos);
                const int i1 = std::min(i0 + 1, n - 1);
                const double frac = pos - i0;
                raw[static_cast<std::size_t>(ch)][static_cast<std::size_t>(i)] =
                    static_cast<float>(w[static_cast<std::size_t>(i0)] * (1.0 - frac) +
                                       w[static_cast<std::size_t>(i1)] * frac);
            }
        }
        m_milkAudio.frame(raw[0].data(), raw[1].data());
        for (int i = 0; i < 3; ++i)
            imm[i] = m_milkAudio.imm()[static_cast<std::size_t>(i)];
    }
    else if (!spec.empty())
    {
        // PORT: bin mapping assumes the spectrum spans 0..22050 Hz linearly;
        // only the ratios matter for the relative loudness model.
        const double edges[4] = {200.0, 761.2, 2897.1, 11025.0};
        const int n = static_cast<int>(spec.size());
        for (int band = 0; band < 3; ++band)
        {
            int start = static_cast<int>(edges[band] / 22050.0 * n);
            int end = static_cast<int>(edges[band + 1] / 22050.0 * n);
            start = std::clamp(start, 0, n - 1);
            end = std::clamp(end, start + 1, n);
            double sum = 0.0;
            for (int i = start; i < end; ++i) sum += spec[static_cast<std::size_t>(i)];
            imm[band] = sum / (end - start);
        }
    }
    m_loudness.update(imm[0], imm[1], imm[2], m_fps);

    // Lade-Diagnose (S66, „Ast kippt trotz Komplett-Kaltstart"): die ersten
    // fuenf Frames nach jedem applyState zeigen das komplette Audio-Futter —
    // trennt hart, ob die Divergenz aus dem Audio-Stack kommt (Werte
    // unterscheiden sich) oder aus dem Renderpfad (Werte identisch).
    if (m_traceLoadFrames > 0)
    {
        double specSum = 0.0;
        for (float v : spec) specSum += v;
        trace::log(QStringLiteral("loadDiag f%1: dt=%2 fps=%3 imm=%4/%5/%6 "
                                  "specSum=%7 n=%8 bass=%9 mid=%10 treb=%11 att=%12")
                       .arg(6 - m_traceLoadFrames)
                       .arg(deltaTime, 0, 'f', 5)
                       .arg(m_fps, 0, 'f', 2)
                       .arg(imm[0], 0, 'g', 6)
                       .arg(imm[1], 0, 'g', 6)
                       .arg(imm[2], 0, 'g', 6)
                       .arg(specSum, 0, 'g', 6)
                       .arg(spec.size())
                       .arg(m_loudness.bass(), 0, 'f', 4)
                       .arg(m_loudness.mid(), 0, 'f', 4)
                       .arg(m_loudness.treb(), 0, 'f', 4)
                       .arg(m_loudness.bassAtt(), 0, 'f', 4));
        --m_traceLoadFrames;
    }

    // Loudness-Diagnose (S43, Befund „Rock The House schwarz"): eine
    // Trace-Zeile ~alle 5 s mit der bass-DYNAMIK seit der letzten Zeile —
    // beantwortet in-app, ob bass/mid/treb ankommen und wie stark sie
    // schwanken (Original: ~1.0 leise, Beats 1.3+). Kein Per-Frame-Spam.
    m_traceBassMin = std::min(m_traceBassMin, m_loudness.bass());
    m_traceBassMax = std::max(m_traceBassMax, m_loudness.bass());
    if (++m_traceFrames >= (m_traceFirst ? 60 : 300))
    {
        m_traceFirst = false;
        trace::log(QStringLiteral("loudness: bass=%1 (min %2 / max %3 der letzten %4 Frames) "
                                  "mid=%5 treb=%6 | spec=%7 Bins, immBass=%8")
                       .arg(m_loudness.bass(), 0, 'f', 3)
                       .arg(m_traceBassMin, 0, 'f', 3)
                       .arg(m_traceBassMax, 0, 'f', 3)
                       .arg(m_traceFrames)
                       .arg(m_loudness.mid(), 0, 'f', 3)
                       .arg(m_loudness.treb(), 0, 'f', 3)
                       .arg(spec.size())
                       .arg(imm[0], 0, 'g', 4));
        m_traceFrames = 0;
        m_traceBassMin = m_loudness.bass();
        m_traceBassMax = m_loudness.bass();
    }

    // --- waveform: resample both channels to 576 (raw) + smoothed copy (spec §0) -----------
    for (int ch = 0; ch < 2; ++ch)
    {
        const std::vector<float> raw = getWaveformChannel(ch);
        std::array<float, kWaveBuffer>& rawDst = (ch == 0) ? m_waveRawL : m_waveRawR;
        std::array<float, kWaveBuffer>& dst = (ch == 0) ? m_waveL : m_waveR;
        if (raw.size() < 2)
        {
            rawDst.fill(0.0f);
            dst.fill(0.0f);
            continue;
        }
        const int n = static_cast<int>(raw.size());
        for (int i = 0; i < kWaveBuffer; ++i)
        {
            const double pos = static_cast<double>(i) * (n - 1) / (kWaveBuffer - 1);
            const int i0 = static_cast<int>(pos);
            const int i1 = std::min(i0 + 1, n - 1);
            const double frac = pos - i0;
            rawDst[static_cast<std::size_t>(i)] = static_cast<float>(
                raw[static_cast<std::size_t>(i0)] * (1.0 - frac) +
                raw[static_cast<std::size_t>(i1)] * frac);
        }
        // basic wave gets the §0-smoothed copy; custom waves filter the RAW data
        // themselves (own smoothing coefficients, spec 1.4).
        // PORT: our samples are already +-1 (reference: +-128, scale=fWaveScale/128)
        const double mix2 = clampd(m_state.waveSmoothing, 0.0, 0.98);
        const double mix1 = m_state.waveScale * (1.0 - mix2);
        dst[0] = static_cast<float>(rawDst[0] * m_state.waveScale);
        for (int i = 1; i < kWaveBuffer; ++i)
        {
            dst[static_cast<std::size_t>(i)] = static_cast<float>(
                rawDst[static_cast<std::size_t>(i)] * mix1 +
                dst[static_cast<std::size_t>(i - 1)] * mix2);
        }
    }

    // spectrum frame copies for spectrum-sourced custom waves
    m_spectrumL = getSpectrumChannel(0);
    m_spectrumR = getSpectrumChannel(1);
}

void MilkdropVisualizer::pushCommonInputs(lumi::scripting::LuaScriptEngine& e)
{
    // the shared read-only input block every milk slot sees (waves/shapes too)
    e.setNumber("time", m_time);
    e.setNumber("fps", m_fps);
    e.setNumber("frame", static_cast<double>(m_frame));
    e.setNumber("progress", m_progressOverride >= 0.0
                                ? m_progressOverride
                                : std::fmod(m_time, 60.0) / 60.0);
    e.setNumber("bass", m_loudness.bass());
    e.setNumber("mid", m_loudness.mid());
    e.setNumber("treb", m_loudness.treb());
    e.setNumber("treble", m_loudness.treb());  // E1 alias
    e.setNumber("bass_att", m_loudness.bassAtt());
    e.setNumber("mid_att", m_loudness.midAtt());
    e.setNumber("treb_att", m_loudness.trebAtt());
    e.setNumber("vol", (m_loudness.bass() + m_loudness.mid() + m_loudness.treb()) / 3.0);
    e.setNumber("meshx", static_cast<double>(m_meshX));
    e.setNumber("meshy", static_cast<double>(m_meshY));
    e.setNumber("pixelsx", static_cast<double>(width()));
    e.setNumber("pixelsy", static_cast<double>(height()));
    e.setNumber("aspectx", 1.0 / m_aspectX);
    e.setNumber("aspecty", 1.0 / m_aspectY);
}

void MilkdropVisualizer::pushFrameInputs()
{
    if (m_script == nullptr) return;
    auto& e = m_script->engine();
    const lumi::milkdrop::PresetState& s = m_state;

    // motion (pixel-affecting, LoadPerFrameEvallibVars:470-479)
    e.setNumber("zoom", s.zoom);
    e.setNumber("zoomexp", s.zoomExponent);
    e.setNumber("rot", s.rot);
    e.setNumber("warp", s.warp);
    e.setNumber("cx", s.cx);
    e.setNumber("cy", s.cy);
    e.setNumber("dx", s.dx);
    e.setNumber("dy", s.dy);
    e.setNumber("sx", s.sx);
    e.setNumber("sy", s.sy);

    // read-only inputs (:481-494; PORT: progress cycles over 60 s, no playlist)
    pushCommonInputs(e);
    e.setNumber("monitor", m_monitor);

    // non-motion state (:497-553)
    e.setNumber("decay", s.decay);
    e.setNumber("gamma", s.gammaAdj);
    e.setNumber("echo_zoom", s.videoEchoZoom);
    e.setNumber("echo_alpha", s.videoEchoAlpha);
    e.setNumber("echo_orient", static_cast<double>(s.videoEchoOrientation));
    e.setNumber("wave_a", s.waveAlpha);
    e.setNumber("wave_r", s.waveR);
    e.setNumber("wave_g", s.waveG);
    e.setNumber("wave_b", s.waveB);
    e.setNumber("wave_x", s.waveX);
    e.setNumber("wave_y", s.waveY);
    e.setNumber("wave_mystery", s.waveMystery);
    e.setNumber("wave_mode", static_cast<double>(s.waveMode));
    e.setNumber("wave_usedots", s.waveDots ? 1.0 : 0.0);
    e.setNumber("wave_thick", s.waveThick ? 1.0 : 0.0);
    e.setNumber("wave_additive", s.additiveWaves ? 1.0 : 0.0);
    e.setNumber("wave_brighten", s.maximizeWaveColor ? 1.0 : 0.0);
    e.setNumber("darken_center", s.darkenCenter ? 1.0 : 0.0);
    e.setNumber("wrap", s.texWrap ? 1.0 : 0.0);
    e.setNumber("invert", s.invert ? 1.0 : 0.0);
    e.setNumber("brighten", s.brighten ? 1.0 : 0.0);
    e.setNumber("darken", s.darken ? 1.0 : 0.0);
    e.setNumber("solarize", s.solarize ? 1.0 : 0.0);
    e.setNumber("ob_size", s.obSize);
    e.setNumber("ob_r", s.obR);
    e.setNumber("ob_g", s.obG);
    e.setNumber("ob_b", s.obB);
    e.setNumber("ob_a", s.obA);
    e.setNumber("ib_size", s.ibSize);
    e.setNumber("ib_r", s.ibR);
    e.setNumber("ib_g", s.ibG);
    e.setNumber("ib_b", s.ibB);
    e.setNumber("ib_a", s.ibA);
    e.setNumber("mv_x", s.mvX);
    e.setNumber("mv_y", s.mvY);
    e.setNumber("mv_dx", s.mvDX);
    e.setNumber("mv_dy", s.mvDY);
    e.setNumber("mv_l", s.mvL);
    e.setNumber("mv_r", s.mvR);
    e.setNumber("mv_g", s.mvG);
    e.setNumber("mv_b", s.mvB);
    e.setNumber("mv_a", s.mvA);
    // blur pyramid controls (M5): preset values in, per_frame may re-write them
    e.setNumber("blur1_min", s.blur1Min);
    e.setNumber("blur2_min", s.blur2Min);
    e.setNumber("blur3_min", s.blur3Min);
    e.setNumber("blur1_max", s.blur1Max);
    e.setNumber("blur2_max", s.blur2Max);
    e.setNumber("blur3_max", s.blur3Max);
    e.setNumber("blur1_edge_darken", s.blur1EdgeDarken);
    // Gestaltung (S80, LumiViz-Erweiterung): Panel in Grad, Skript in Bogenmass
    constexpr double kDegrees = 3.14159265358979323846 / 180.0;
    e.setNumber("drift_lin", s.layoutLinStrength);
    e.setNumber("drift_dir", s.layoutLinDirection * kDegrees);
    e.setNumber("drift_rad", s.layoutRadStrength);
    e.setNumber("drift_ang", s.layoutRadAngle * kDegrees);
    e.setNumber("drift_cx", s.layoutRadCx);
    e.setNumber("drift_cy", s.layoutRadCy);
    e.setNumber("weich", s.layoutSmooth);
}

void MilkdropVisualizer::pullFrameOutputs(FrameVars& fv)
{
    // defaults straight from the preset (also the no-script path)
    const lumi::milkdrop::PresetState& s = m_state;
    constexpr double kDegrees = 3.14159265358979323846 / 180.0;
    fv.linStrength = s.layoutLinStrength;
    fv.linDirection = s.layoutLinDirection * kDegrees;
    fv.radStrength = s.layoutRadStrength;
    fv.radAngle = s.layoutRadAngle * kDegrees;
    fv.radCx = s.layoutRadCx;
    fv.radCy = s.layoutRadCy;
    fv.soft = s.layoutSmooth;
    fv.zoom = s.zoom;
    fv.zoomExp = s.zoomExponent;
    fv.rot = s.rot;
    fv.warp = s.warp;
    fv.cx = s.cx;
    fv.cy = s.cy;
    fv.dx = s.dx;
    fv.dy = s.dy;
    fv.sx = s.sx;
    fv.sy = s.sy;
    fv.decay = s.decay;
    fv.gamma = s.gammaAdj;
    fv.echoZoom = s.videoEchoZoom;
    fv.echoAlpha = s.videoEchoAlpha;
    fv.echoOrient = s.videoEchoOrientation;
    fv.waveA = s.waveAlpha;
    fv.waveR = s.waveR;
    fv.waveG = s.waveG;
    fv.waveB = s.waveB;
    fv.waveX = s.waveX;
    fv.waveY = s.waveY;
    fv.waveMystery = s.waveMystery;
    fv.waveMode = s.waveMode;
    fv.waveDots = s.waveDots;
    fv.waveThick = s.waveThick;
    fv.waveAdditive = s.additiveWaves;
    fv.waveBrighten = s.maximizeWaveColor;
    fv.darkenCenter = s.darkenCenter;
    fv.wrap = s.texWrap;
    fv.invert = s.invert;
    fv.brighten = s.brighten;
    fv.darken = s.darken;
    fv.solarize = s.solarize;
    fv.obSize = s.obSize;
    fv.obR = s.obR;
    fv.obG = s.obG;
    fv.obB = s.obB;
    fv.obA = s.obA;
    fv.ibSize = s.ibSize;
    fv.ibR = s.ibR;
    fv.ibG = s.ibG;
    fv.ibB = s.ibB;
    fv.ibA = s.ibA;
    fv.mvX = s.mvX;
    fv.mvY = s.mvY;
    fv.mvDX = s.mvDX;
    fv.mvDY = s.mvDY;
    fv.mvL = s.mvL;
    fv.mvR = s.mvR;
    fv.mvG = s.mvG;
    fv.mvB = s.mvB;
    fv.mvA = s.mvA;
    fv.blurMin = {s.blur1Min, s.blur2Min, s.blur3Min};
    fv.blurMax = {s.blur1Max, s.blur2Max, s.blur3Max};
    fv.blurEdgeDarken = s.blur1EdgeDarken;

    if (m_script == nullptr || !m_script->has(Slot::Frame)) return;

    auto& e = m_script->engine();
    fv.zoom = e.number("zoom");
    fv.zoomExp = e.number("zoomexp");
    fv.rot = e.number("rot");
    fv.warp = e.number("warp");
    fv.cx = e.number("cx");
    fv.cy = e.number("cy");
    fv.dx = e.number("dx");
    fv.dy = e.number("dy");
    fv.sx = e.number("sx");
    fv.sy = e.number("sy");
    fv.decay = e.number("decay");
    // range checks after per_frame (milkdropfs.cpp:677-678) — the ONLY clamps
    fv.gamma = clampd(e.number("gamma"), 0.0, 8.0);
    fv.echoZoom = clampd(e.number("echo_zoom"), 0.001, 1000.0);
    fv.echoAlpha = e.number("echo_alpha");
    fv.echoOrient = static_cast<int>(e.number("echo_orient"));
    fv.waveA = e.number("wave_a");
    fv.waveR = e.number("wave_r");
    fv.waveG = e.number("wave_g");
    fv.waveB = e.number("wave_b");
    fv.waveX = e.number("wave_x");
    fv.waveY = e.number("wave_y");
    fv.waveMystery = e.number("wave_mystery");
    fv.waveMode = static_cast<int>(e.number("wave_mode"));
    fv.waveDots = e.number("wave_usedots") > 0.5;
    fv.waveThick = e.number("wave_thick") > 0.5;
    fv.waveAdditive = e.number("wave_additive") > 0.5;
    fv.waveBrighten = e.number("wave_brighten") > 0.5;
    fv.darkenCenter = e.number("darken_center") > 0.5;
    fv.wrap = e.number("wrap") > 0.5;
    fv.invert = e.number("invert") > 0.5;
    fv.brighten = e.number("brighten") > 0.5;
    fv.darken = e.number("darken") > 0.5;
    fv.solarize = e.number("solarize") > 0.5;
    fv.obSize = e.number("ob_size");
    fv.obR = e.number("ob_r");
    fv.obG = e.number("ob_g");
    fv.obB = e.number("ob_b");
    fv.obA = e.number("ob_a");
    fv.ibSize = e.number("ib_size");
    fv.ibR = e.number("ib_r");
    fv.ibG = e.number("ib_g");
    fv.ibB = e.number("ib_b");
    fv.ibA = e.number("ib_a");
    fv.mvX = e.number("mv_x");
    fv.mvY = e.number("mv_y");
    fv.mvDX = e.number("mv_dx");
    fv.mvDY = e.number("mv_dy");
    fv.mvL = e.number("mv_l");
    fv.mvR = e.number("mv_r");
    fv.mvG = e.number("mv_g");
    fv.mvB = e.number("mv_b");
    fv.mvA = e.number("mv_a");
    fv.blurMin = {e.number("blur1_min"), e.number("blur2_min"), e.number("blur3_min")};
    fv.blurMax = {e.number("blur1_max"), e.number("blur2_max"), e.number("blur3_max")};
    fv.blurEdgeDarken = e.number("blur1_edge_darken");
    // Gestaltung (S80): Skript darf aendern — Staerken geklemmt (negativ =
    // Gegenrichtung), Winkel frei (Bogenmass), weich 0..1
    fv.linStrength = clampd(e.number("drift_lin"), -8.0, 8.0);
    fv.linDirection = e.number("drift_dir");
    fv.radStrength = clampd(e.number("drift_rad"), -8.0, 8.0);
    fv.radAngle = e.number("drift_ang");
    fv.radCx = e.number("drift_cx");
    fv.radCy = e.number("drift_cy");
    fv.soft = clampd(e.number("weich"), 0.0, 1.0);
    if (!m_warpCustomSrc.empty() || !m_compCustomSrc.empty())
    {
        for (int i = 0; i < 32; ++i)
        {
            fv.qVals[static_cast<std::size_t>(i)] =
                e.number(("q" + std::to_string(i + 1)).c_str());
        }
    }
    m_monitor = e.number("monitor");
}

void MilkdropVisualizer::runPerFrameInit()
{
    m_initRan = true;
    if (m_script == nullptr || m_context == nullptr) return;
    pushFrameInputs();
    if (m_script->has(Slot::Init))
    {
        m_script->run(Slot::Init);
        m_monitor = m_script->engine().number("monitor");
    }
    else
    {
        // OHNE per_frame_init bleibt q_values_after_init_code in der Referenz
        // UNINITIALISIERTER Heap (state.cpp:440 — nie beschrieben): winzige
        // Garbage-Werte statt exakt 0. Die R-Serie (2077) teilt durch diese
        // q's — mit exakt 0 werden die Ketten INF/NaN und der Feedback-Puffer
        // stirbt (S64-Befund), mit winzig-endlichen Werten bleiben sie endlich
        // (Sonde: Referenz-xx ~ 6e5 statt INF). Deterministisches Epsilon je
        // Index, deutlich UNTER der EEL-Vergleichstoleranz (closefact 1e-5):
        // ==0-Checks bleiben wahr, nur Divisionen werden endlich. Presets MIT
        // Init behalten exakt 0 fuer ungesetzte q's (ns-eel-VM-Startwert).
        // Direkt in den KONTEXT schreiben — der Init-Snapshot friert m_q ein,
        // nicht die Lua-Globals. Regelwerk-Schalter (Strang R): Modern startet
        // mit exakt 0 (ns-eel-VM-Startwert ohne Heap-Nachbau).
        if (lumi::milkdrop::effectiveSwitches(m_state).qGarbageEpsilon)
        {
            for (int i = 1; i <= 32; ++i)
            {
                m_context->setQ(i, 1e-6 * (1.0 + 0.1 * i));
            }
        }
    }
    // freeze q_values_after_init_code (M2 contract, state.cpp:1689)
    m_context->captureInitSnapshot();

    // wave/shape init codes run ONCE with the post-init q; their t1-t8 are
    // frozen as t_values_after_init_code (state.cpp:1755/1826). Their q writes
    // must NOT leak into each other (own VM copies in the original).
    const auto runInit = [&](ScriptSlotHost& script, std::array<double, 8>& tInit) {
        auto& e = script.engine();
        pushCommonInputs(e);
        for (int k = 0; k < 8; ++k)
        {
            e.setNumber(("t" + std::to_string(k + 1)).c_str(), 0.0);
        }
        if (script.has(Slot::Init)) script.run(Slot::Init);
        for (int k = 0; k < 8; ++k)
        {
            tInit[static_cast<std::size_t>(k)] =
                e.number(("t" + std::to_string(k + 1)).c_str());
        }
        m_context->restoreInitSnapshot();  // q-Pollution des Inits zuruecksetzen
    };
    for (WaveRuntime& rt : m_waveRt) runInit(*rt.script, rt.tInit);
    for (ShapeRuntime& rt : m_shapeRt) runInit(*rt.script, rt.tInit);
}

// =============================================================================================
// GL lifecycle
// =============================================================================================

void MilkdropVisualizer::onInitialize()
{
    m_lastContext = QOpenGLContext::currentContext();
}

void MilkdropVisualizer::onResize(const QSize& size)
{
    Q_UNUSED(size)
    // FeedbackBuffer::ensure handles resize (blit-preserve) on the next frame.
}

void MilkdropVisualizer::onCleanup()
{
    releaseGlResources();
}

void MilkdropVisualizer::releaseGlResources()
{
    m_feedback.destroy();
    m_scope.destroy();
    releaseBlurTargets();
    releaseCustomGl();
    m_warpProgram.reset();
    m_textureProgram.reset();
    m_colorProgram.reset();
    m_shapeProgram.reset();
    m_blurHProgram.reset();
    m_blurVProgram.reset();
    m_blurLayerProgram.reset();
    m_spriteProgram.reset();
    m_meshVao.reset();
    m_meshVbo.reset();
    m_quadVao.reset();
    m_quadVbo.reset();
    m_shapeVao.reset();
    m_shapeVbo.reset();
}

bool MilkdropVisualizer::ensureGlResources()
{
    if (m_warpProgram != nullptr) return true;

    const auto makeProgram = [](const char* vs, const char* fs) {
        auto program = std::make_unique<QOpenGLShaderProgram>();
        if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, vs) ||
            !program->addShaderFromSourceCode(QOpenGLShader::Fragment, fs) ||
            !program->link())
        {
            return std::unique_ptr<QOpenGLShaderProgram>();
        }
        return program;
    };

    m_warpProgram = makeProgram(kTexVertexShader, kWarpFragmentShader);
    m_textureProgram = makeProgram(kTexVertexShader, kTexFragmentShader);
    m_colorProgram = makeProgram(kColorVertexShader, kColorFragmentShader);
    m_shapeProgram = makeProgram(kShapeVertexShader, kShapeFragmentShader);
    m_blurHProgram = makeProgram(kTexVertexShader, kBlurHFragmentShader);
    m_blurVProgram = makeProgram(kTexVertexShader, kBlurVFragmentShader);
    m_blurLayerProgram = makeProgram(kTexVertexShader, kBlurLayerFragmentShader);
    m_spriteProgram = makeProgram(kSpriteVertexShader, kSpriteFragmentShader);
    if (m_warpProgram == nullptr || m_textureProgram == nullptr ||
        m_colorProgram == nullptr || m_shapeProgram == nullptr ||
        m_blurHProgram == nullptr || m_blurVProgram == nullptr ||
        m_blurLayerProgram == nullptr || m_spriteProgram == nullptr)
    {
        releaseGlResources();
        return false;
    }

    // pos2+uv2 buffer (warp mesh AND composite quads — re-uploaded per draw)
    m_meshVao = std::make_unique<QOpenGLVertexArrayObject>();
    m_meshVao->create();
    m_meshVbo = std::make_unique<QOpenGLBuffer>(QOpenGLBuffer::VertexBuffer);
    m_meshVbo->create();
    m_meshVbo->setUsagePattern(QOpenGLBuffer::DynamicDraw);
    {
        QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
        m_meshVao->bind();
        m_meshVbo->bind();
        f->glEnableVertexAttribArray(0);
        f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        f->glEnableVertexAttribArray(1);
        f->glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                                 reinterpret_cast<void*>(2 * sizeof(float)));
        m_meshVao->release();
        m_meshVbo->release();
    }

    // pos2+uv2+rgba4 buffer (textured custom shapes)
    m_shapeVao = std::make_unique<QOpenGLVertexArrayObject>();
    m_shapeVao->create();
    m_shapeVbo = std::make_unique<QOpenGLBuffer>(QOpenGLBuffer::VertexBuffer);
    m_shapeVbo->create();
    m_shapeVbo->setUsagePattern(QOpenGLBuffer::DynamicDraw);
    {
        QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
        m_shapeVao->bind();
        m_shapeVbo->bind();
        f->glEnableVertexAttribArray(0);
        f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), nullptr);
        f->glEnableVertexAttribArray(1);
        f->glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                 reinterpret_cast<void*>(2 * sizeof(float)));
        f->glEnableVertexAttribArray(2);
        f->glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float),
                                 reinterpret_cast<void*>(4 * sizeof(float)));
        m_shapeVao->release();
        m_shapeVbo->release();
    }

    // pos2+rgba4 buffer (borders, darken center, post filters)
    m_quadVao = std::make_unique<QOpenGLVertexArrayObject>();
    m_quadVao->create();
    m_quadVbo = std::make_unique<QOpenGLBuffer>(QOpenGLBuffer::VertexBuffer);
    m_quadVbo->create();
    m_quadVbo->setUsagePattern(QOpenGLBuffer::DynamicDraw);
    {
        QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
        m_quadVao->bind();
        m_quadVbo->bind();
        f->glEnableVertexAttribArray(0);
        f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), nullptr);
        f->glEnableVertexAttribArray(1);
        f->glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float),
                                 reinterpret_cast<void*>(2 * sizeof(float)));
        m_quadVao->release();
        m_quadVbo->release();
    }

    return m_scope.ensure();
}

// =============================================================================================
// Blur pyramid (BlurPasses port, milkdropfs.cpp:1501-1679 — M5)
// =============================================================================================

int MilkdropVisualizer::activeBlurLevels() const
{
    // stage B: baked composite blur mixes; stage C1: transpiled custom shaders
    // that sample blurN (usesBlur flags from the classifier feature scan)
    int levels = 0;
    const lumi::milk::ShaderInfo& ci = m_state.compInfo;
    if (ci.shaderClass == lumi::milk::ShaderClass::Md1Plus) levels = ci.highestBlurLevel();
    const auto usageLevel = [](const lumi::milk::ShaderInfo& info) {
        for (int n = 3; n >= 1; --n)
        {
            if (info.usesBlur[static_cast<std::size_t>(n - 1)]) return n;
        }
        return 0;
    };
    if (m_compCustomProgram != nullptr) levels = std::max(levels, usageLevel(ci));
    if (m_warpCustomProgram != nullptr)
        levels = std::max(levels, usageLevel(m_state.warpInfo));
    return levels;
}

bool MilkdropVisualizer::ensureBlurTargets(int sourceW, int sourceH)
{
    if (m_blurTex[0] != 0 && sourceW == m_blurSrcW && sourceH == m_blurSrcH) return true;
    releaseBlurTargets();

    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    m_blurSizes = lumi::milkdrop::blurTextureSizes(sourceW, sourceH);
    f->glGenTextures(lumi::milkdrop::kBlurTexCount, m_blurTex.data());
    f->glGenFramebuffers(lumi::milkdrop::kBlurTexCount, m_blurFbo.data());
    for (int i = 0; i < lumi::milkdrop::kBlurTexCount; ++i)
    {
        const auto idx = static_cast<std::size_t>(i);
        f->glBindTexture(GL_TEXTURE_2D, m_blurTex[idx]);
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_blurSizes[idx][0], m_blurSizes[idx][1],
                        0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        f->glBindFramebuffer(GL_FRAMEBUFFER, m_blurFbo[idx]);
        f->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                  m_blurTex[idx], 0);
        if (f->glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            f->glBindFramebuffer(GL_FRAMEBUFFER, 0);
            releaseBlurTargets();
            return false;
        }
    }
    f->glBindFramebuffer(GL_FRAMEBUFFER, 0);
    f->glBindTexture(GL_TEXTURE_2D, 0);
    m_blurSrcW = sourceW;
    m_blurSrcH = sourceH;
    return true;
}

void MilkdropVisualizer::releaseBlurTargets()
{
    if (m_blurTex[0] == 0 && m_blurFbo[0] == 0) return;
    QOpenGLContext* ctx = QOpenGLContext::currentContext();
    if (ctx != nullptr)
    {
        QOpenGLFunctions* f = ctx->functions();
        f->glDeleteFramebuffers(lumi::milkdrop::kBlurTexCount, m_blurFbo.data());
        f->glDeleteTextures(lumi::milkdrop::kBlurTexCount, m_blurTex.data());
    }
    m_blurTex.fill(0);
    m_blurFbo.fill(0);
    m_blurSrcW = 0;
    m_blurSrcH = 0;
}

std::vector<unsigned char> MilkdropVisualizer::coldStartBase(int w, int h,
                                                              bool seedOn)
{
    // Die Formel liegt seit S75 in `projects/exec/common/KaltstartSaat.hpp` —
    // MilkdropRef bindet denselben Kopf ein, damit im Referenzvergleich BEIDE
    // Seiten im selben Startzustand beginnen koennen (`--saat`). Vorher hatte
    // nur unsere Seite eine Saat, und Presets, die Startenergie brauchen,
    // zuendeten deshalb nur bei uns.
    //
    // Unter NOSEED ist die Kaltstart-Basis SCHWARZ (Referenz mit genulltem
    // WDDM-VRAM) — Puffer-Wechsel "Loeschen" bleibt damit auch im Prüfstand
    // definiert, statt stumm das Erbe zu behalten.
    // Bestandsschalter NOSEED (S64) = Seed aus. Zusaetzlich waehlt
    // LUMIVIZ_MILKDROP_SEED einen anderen Startwert — fuer Messreihen ueber
    // mehrere Seeds, die zeigen, wie stark ein Preset am Startzustand haengt.
    // Preset-Schalter kaltstartSaat (S76, Grundstein der S75-Idee): aus =
    // schwarze Basis, gleicher Vertrag wie NOSEED — Saat, Loeschen und Fading
    // bleiben bit-konsistent, weil die Basis den Schalter traegt.
    unsigned int seed = seedOn ? lumi::seed::kSeed : lumi::seed::kSeedOff;
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_NOSEED"))
    {
        seed = lumi::seed::kSeedOff;
    }
    else if (seedOn && qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_SEED"))
    {
        bool ok = false;
        const unsigned int selected =
            qEnvironmentVariable("LUMIVIZ_MILKDROP_SEED").toUInt(&ok, 0);
        if (ok) seed = selected;
    }
    return lumi::seed::basis(w, h, seed);
}

void MilkdropVisualizer::seedFeedbackNoise(int w, int h)
{
    if (!m_feedback.ready()) return;
    // Prüfstand-Schalter (S64): Kaltstart ohne Saat — wie die Referenz mit
    // genulltem WDDM-VRAM. Misst, welche Presets die Saat NOCH brauchen und
    // welche sie in den Weiß-Ast kippt (riding-the-wave-Familie).
    if (qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_NOSEED"))
    {
        trace::log(QStringLiteral("seedFeedbackNoise: uebersprungen "
                                  "(LUMIVIZ_MILKDROP_NOSEED)"));
        return;
    }
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();

    const std::vector<unsigned char> noise =
        coldStartBase(w, h, m_state.coldStartSeed);
    for (const unsigned int tex : {m_feedback.previousTexture(), m_feedback.currentTexture()})
    {
        f->glBindTexture(GL_TEXTURE_2D, tex);
        f->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE,
                           noise.data());
    }
    f->glBindTexture(GL_TEXTURE_2D, 0);
    trace::log(QStringLiteral("seedFeedbackNoise: %1x%2 (Kaltstart-Saat, Seed fix)")
                   .arg(w).arg(h));
    if (m_viewFadeOn) m_viewFadeRemaining = kViewFadeSec;
}

void MilkdropVisualizer::setViewFade(bool an)
{
    m_viewFadeOn = an;
    if (!an) m_viewFadeRemaining = 0.0;
}

void MilkdropVisualizer::requestInheritedFeedback(double keep)
{
    const double k = std::clamp(keep, 0.0, 1.0);
    if (k >= 1.0) return;  // Behalten = Original-Semantik, kein Eingriff
    // Mehrere Wechsel ohne Frame dazwischen: die staerkste Loeschung gewinnt
    // (ein uebersprungener Zwischen-Wechsel haette den Puffer ja auch geleert)
    m_pendingInheritedFeedback =
        m_pendingInheritedFeedback < 0.0 ? k : std::min(m_pendingInheritedFeedback, k);
    // Loeschen (keep=0): zusaetzlich den rand_preset-PRNG auf den Kaltstart-
    // Wert setzen (ein Zug je Ladung: rot_*-Matrizen, hue-Phasen) — laeuft im
    // Host-Render-Thread VOR applyPresetState, das Apply wuerfelt damit wie
    // eine frische Instanz. Die LOUDNESS wird bewusst NICHT zurueckgesetzt
    // (S66-Diagnose loadDiag): ein Reset laesst laufende Musik auf die leere
    // Warmup-Rampe treffen — bass explodierte auf ~17 und trat das Preset
    // unnatuerlich in den naechsten Ast. Eingeschwungen (~1.0-relativ) ist
    // sowohl Original-Semantik (Sound-Analyse global) als auch der ruhigere
    // Start; der App-Kaltstart wirkt nur deshalb anders, wenn dort noch
    // keine Musik laeuft (Stille-Guard) — das ist Futter, kein Erbe.
    if (k <= 0.0)
    {
        m_randSeed = kRandSeedInit;
        trace::log(QStringLiteral("requestFeedbackErbe: rand_preset-Seed-Kaltstart"));
    }
    trace::log(QStringLiteral("requestFeedbackErbe: keep=%1").arg(k));
}

void MilkdropVisualizer::requestFeedbackFadeOut(double seconds)
{
    const double s = std::clamp(seconds, 0.0, 60.0);
    if (s <= 0.0) return;
    // Mehrere Wechsel ohne Frame dazwischen: die Ausblendung beginnt neu —
    // das juengste Erbe soll ueber die volle Dauer sterben.
    m_inheritedFadeOutRemaining = s;
    m_inheritedFadeOutDuration = s;
    trace::log(QStringLiteral("requestFeedbackAusblenden: %1 s").arg(s));
}

void MilkdropVisualizer::applyInheritedFeedback(int w, int h, double keep)
{
    if (!m_feedback.ready()) return;
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    const std::vector<unsigned char> basis =
        coldStartBase(w, h, m_state.coldStartSeed);

    if (keep <= 0.0)
    {
        // Loeschen = exakt der Kaltstart (bit-identisch zur Saat; unter
        // NOSEED schwarz — die Basis traegt den Schalter bereits)
        for (const unsigned int tex :
             {m_feedback.previousTexture(), m_feedback.currentTexture()})
        {
            f->glBindTexture(GL_TEXTURE_2D, tex);
            f->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA,
                               GL_UNSIGNED_BYTE, basis.data());
        }
        f->glBindTexture(GL_TEXTURE_2D, 0);
        trace::log(QStringLiteral("applyFeedbackErbe: %1x%2 geloescht (keep=0)")
                       .arg(w).arg(h));
        if (m_viewFadeOn) m_viewFadeRemaining = kViewFadeSec;
        return;
    }

    // Fading: das Erbe EINMALIG gegen die Kaltstart-Basis mischen. Readback +
    // CPU-Mix — laeuft genau einmal je Preset-Wechsel, nie im Frame-Takt.
    GLint boundFbo = 0;
    f->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
    const double k = std::clamp(keep, 0.0, 1.0);
    std::vector<unsigned char> inherited(basis.size());
    const std::pair<unsigned int, unsigned int> buffer[] = {
        {m_feedback.previousFboHandle(), m_feedback.previousTexture()},
        {m_feedback.currentFboHandle(), m_feedback.currentTexture()},
    };
    for (const auto& [fbo, tex] : buffer)
    {
        f->glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, inherited.data());
        for (std::size_t i = 0; i < inherited.size(); ++i)
        {
            inherited[i] = static_cast<unsigned char>(
                static_cast<double>(inherited[i]) * k +
                static_cast<double>(basis[i]) * (1.0 - k) + 0.5);
        }
        f->glBindTexture(GL_TEXTURE_2D, tex);
        f->glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA,
                           GL_UNSIGNED_BYTE, inherited.data());
    }
    f->glBindFramebuffer(GL_FRAMEBUFFER, static_cast<unsigned int>(boundFbo));
    f->glBindTexture(GL_TEXTURE_2D, 0);
    trace::log(QStringLiteral("applyFeedbackErbe: %1x%2 gemischt (keep=%3)")
                   .arg(w).arg(h).arg(k));
    if (m_viewFadeOn) m_viewFadeRemaining = kViewFadeSec;
}

void MilkdropVisualizer::runBlurPasses(const FrameVars& fv)
{
    const int levels = activeBlurLevels();
    if (levels <= 0) return;

    const int w = std::max(16, width());
    const int h = std::max(16, height());
    if (!ensureBlurTargets(w, h)) return;

    using namespace lumi::milkdrop;
    const BlurRanges ranges = computeSafeBlurRanges(
        {static_cast<float>(fv.blurMin[0]), static_cast<float>(fv.blurMin[1]),
         static_cast<float>(fv.blurMin[2])},
        {static_cast<float>(fv.blurMax[0]), static_cast<float>(fv.blurMax[1]),
         static_cast<float>(fv.blurMax[2])});
    const BlurPassScales scales = computeBlurPassScales(ranges);
    const BlurKernelH kh = blurKernelH();
    const BlurKernelV kv = blurKernelV();

    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    f->glDisable(GL_BLEND);
    f->glDisable(GL_DEPTH_TEST);

    // fullscreen quad, identity UVs (source and target share the orientation)
    const float quad[6][4] = {{-1.0f, -1.0f, 0.0f, 0.0f}, {1.0f, -1.0f, 1.0f, 0.0f},
                              {-1.0f, 1.0f, 0.0f, 1.0f},  {1.0f, -1.0f, 1.0f, 0.0f},
                              {1.0f, 1.0f, 1.0f, 1.0f},   {-1.0f, 1.0f, 0.0f, 1.0f}};

    const int passes = 2 * levels;
    for (int i = 0; i < passes; ++i)
    {
        const auto idx = static_cast<std::size_t>(i);
        f->glBindFramebuffer(GL_FRAMEBUFFER, m_blurFbo[idx]);
        f->glViewport(0, 0, m_blurSizes[idx][0], m_blurSizes[idx][1]);

        const int srcW = (i == 0) ? w : m_blurSizes[idx - 1][0];
        const int srcH = (i == 0) ? h : m_blurSizes[idx - 1][1];
        const unsigned int srcTex =
            (i == 0) ? m_feedback.previousTexture() : m_blurTex[idx - 1];
        f->glActiveTexture(GL_TEXTURE0);
        f->glBindTexture(GL_TEXTURE_2D, srcTex);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        QOpenGLShaderProgram& program = ((i % 2) == 0) ? *m_blurHProgram : *m_blurVProgram;
        program.bind();
        program.setUniformValue("uTex", 0);
        program.setUniformValue("uTexSize",
                                QVector4D(static_cast<float>(srcW), static_cast<float>(srcH),
                                          1.0f / static_cast<float>(srcW),
                                          1.0f / static_cast<float>(srcH)));
        if ((i % 2) == 0)
        {
            program.setUniformValue("uW", QVector4D(kh.w1, kh.w2, kh.w3, kh.w4));
            program.setUniformValue("uD", QVector4D(kh.d1, kh.d2, kh.d3, kh.d4));
            const auto level = static_cast<std::size_t>(i / 2);
            program.setUniformValue(
                "uScaleBias", QVector4D(scales.scale[level], scales.bias[level], kh.wDiv, 0.0f));
        }
        else
        {
            program.setUniformValue("uWD", QVector4D(kv.w1, kv.w2, kv.d1, kv.d2));
            // edge darkening only on the FIRST vertical pass (reference :1656)
            const float edge = static_cast<float>(fv.blurEdgeDarken);
            const QVector4D edgeVec = (i == 1)
                                          ? QVector4D(kv.wDiv, 1.0f - edge, edge, 5.0f)
                                          : QVector4D(kv.wDiv, 1.0f, 0.0f, 5.0f);
            program.setUniformValue("uEdge", edgeVec);
        }

        m_meshVao->bind();
        m_meshVbo->bind();
        m_meshVbo->allocate(quad, sizeof(quad));
        f->glDrawArrays(GL_TRIANGLES, 0, 6);
        m_meshVbo->release();
        m_meshVao->release();
        program.release();
    }
    f->glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// =============================================================================================
// Stufe C1: transpiled custom shaders (HLSL -> GLSL, MilkDrop_Import_Konzept §6b)
// =============================================================================================

void MilkdropVisualizer::prepareCustomShaders(QStringList* report)
{
    // GL-Fehler des vorigen Laufs sichtbar machen: beim NAECHSTEN Laden (auch
    // Doppelklick auf dasselbe Preset) erscheint er als echte Warnung im Dialog
    if (!m_customGlError.empty())
    {
        trace::log(QStringLiteral("prepareCustomShaders: GL-Fehler des VORIGEN Laufs: %1")
                       .arg(QString::fromStdString(m_customGlError).left(300)));
        if (report != nullptr)
        {
            report->append(QStringLiteral("GL-Kompilierfehler beim vorigen Preset: %1")
                               .arg(QString::fromStdString(m_customGlError).left(500)));
        }
    }
    m_warpCustomSrc.clear();
    m_compCustomSrc.clear();
    m_customGlError.clear();
    ++m_customRev;

    std::vector<std::string> samplerNames;
    const auto tryTranspile = [&](const std::string& text, lumi::hlsl::ShaderKind kind,
                                  const lumi::milk::ShaderInfo& info, std::string& outSrc,
                                  const char* which) {
        if (info.shaderClass != lumi::milk::ShaderClass::Custom || text.empty())
        {
            trace::log(QStringLiteral("prepareCustomShaders: %1 uebersprungen "
                                      "(Klasse=%2, %3 Zeichen) → kein Custom-Pfad")
                           .arg(QLatin1String(which))
                           .arg(QLatin1String(traceShaderClassName(info.shaderClass)))
                           .arg(text.size()));
            return;
        }
        // Regelwerk (Strang R): Divisionsvertrag und UNORM-Trunkierung folgen
        // den wirksamen Schaltern des Nodes (Legacy = S64-Verhalten)
        const auto switchControl = lumi::milkdrop::effectiveSwitches(m_state);
        lumi::hlsl::TranspileOptions opts;
        opts.d3d9Div = switchControl.divContractD3d9;
        // S130 (Entscheide WP1/WP2): je Pass ein Schalter, Original = Raum der Referenz;
        // S131 (S2 a): derselbe Schalter baut quadratische Matrizen zeilenweise wie HLSL
        const bool warp = kind == lumi::hlsl::ShaderKind::Warp;
        opts.referenceSpace = warp ? m_state.warpYOriginal : m_state.compYOriginal;
        opts.squareMatrixRowWise = opts.referenceSpace;
        const lumi::hlsl::HlslResult r = lumi::hlsl::transpile(text, kind, opts);
        if (r.ok)
        {
            outSrc = assembleCustomFragment(r, warp, warp && switchControl.unormTruncation, opts.referenceSpace);
            trace::log(QStringLiteral("prepareCustomShaders: %1 → GLSL ok "
                                      "(%2 Zeichen, %3 Custom-Sampler)")
                           .arg(QLatin1String(which))
                           .arg(outSrc.size())
                           .arg(r.customSamplers.size()));
            for (const std::string& n : r.customSamplers)
            {
                if (!preambleDeclares(n)) samplerNames.push_back(n);
            }
            if (report != nullptr)
            {
                QString note = QStringLiteral(
                                   "ℹ %1-Shader → GLSL übersetzt (Stufe C1, GL-Kompilierung "
                                   "zur Laufzeit)")
                                   .arg(QLatin1String(which));
                if (!r.customSamplers.empty())
                {
                    note += QStringLiteral(" — %1 Custom-Textur(en); fehlende "
                                           "Dateien fallen auf den Platzhalter")
                                .arg(r.customSamplers.size());
                }
                report->append(note);
            }
        }
        else
        {
            trace::log(QStringLiteral("prepareCustomShaders: %1 nicht uebersetzbar "
                                      "(%2) → MD1-Fallback")
                           .arg(QLatin1String(which))
                           .arg(QString::fromStdString(r.error)));
            if (report != nullptr)
            {
                report->append(
                    QStringLiteral("%1-Shader nicht uebersetzbar (%2) → MD1-Fallback")
                        .arg(QLatin1String(which))
                        .arg(QString::fromStdString(r.error)));
            }
        }
    };
    // Session-41-Fix: diese beiden Aufrufe gingen beim C2-Umbau (Commit 2ba48a3)
    // verloren — ohne sie blieben m_warp/compCustomSrc IMMER leer und jedes
    // Preset lief still im MD1-Fallback (der c1-Sichttest-Befund).
    tryTranspile(m_state.warpShaderText, lumi::hlsl::ShaderKind::Warp, m_state.warpInfo,
                 m_warpCustomSrc, "Warp");
    tryTranspile(m_state.compShaderText, lumi::hlsl::ShaderKind::Comp, m_state.compInfo,
                 m_compCustomSrc, "Comp");
    trace::log(QStringLiteral("prepareCustomShaders: fertig — rev=%1, warpSrc=%2, "
                              "compSrc=%3 Zeichen")
                   .arg(m_customRev)
                   .arg(m_warpCustomSrc.size())
                   .arg(m_compCustomSrc.size()));

    // rand_preset: einmal je Preset-Ladung (engine-lokaler PRNG, Entscheid §10)
    m_randSeed = m_randSeed * 1664525u + 1013904223u;
    {
        const auto rp = lumi::randomness::randPreset(m_randSeed);
        // Abgleich mit MilkdropRef --zufall-lumiviz (S80): dieselben vier Zahlen
        // muessen dort im Log stehen
        trace::log(QStringLiteral("Zufall: Ladungs-Seed 0x%1, rand_preset %2 %3 %4 %5")
                       .arg(m_randSeed, 8, 16, QLatin1Char('0'))
                       .arg(rp[0], 0, 'f', 6).arg(rp[1], 0, 'f', 6)
                       .arg(rp[2], 0, 'f', 6).arg(rp[3], 0, 'f', 6));
    }

    // Rotationsmatrizen: Basiswinkel/Geschwindigkeit/Verschiebung je Preset
    // (state.cpp:RandomizePresetVars) — Formel in MilkdropZufall.hpp, geteilt
    // mit MilkdropRef (S80).
    {
        const auto values = lumi::randomness::rotationValues(m_randSeed);
        for (std::size_t k = 0; k < m_rotParams.size(); ++k)
        {
            for (int ax = 0; ax < 3; ++ax)
            {
                m_rotParams[k].xlate[ax] = values[k].xlate[ax];
                m_rotParams[k].base[ax] = values[k].base[ax];
                m_rotParams[k].speed[ax] = values[k].speed[ax];
            }
        }
    }

    loadCustomTextures(samplerNames, report);  // C2 (GUI thread, kein GL)
}

void MilkdropVisualizer::loadCustomTextures(const std::vector<std::string>& samplerNames,
                                            QStringList* report)
{
    m_customImages.clear();
    m_texSizes.clear();
    m_customSamplerNames.clear();
    m_customSamplerNames.insert(samplerNames.begin(), samplerNames.end());
    if (samplerNames.empty()) return;

    // Suchregel S43 (SSOT: MilkdropTextureResolve.hpp — auch der Serializer
    // nutzt sie fuer die .lvfx-Einbettung): Preset-Ordner aufwaerts ueber
    // textures/, sprites/ und den Ordner selbst
    const QStringList searchDirs = lumi::milkdrop::textureSearchDirs(m_presetDir);
    const QStringList kExtensions = lumi::milkdrop::textureExtensions();

    const auto findFile = [&](const QString& base) -> QString {
        return lumi::milkdrop::resolveTextureFile(m_presetDir, base);
    };
    // randNN[_mask]: zufaellige Bilddatei aus dem ersten Textur-Ordner
    unsigned int pick = m_randSeed;
    const auto findRandom = [&](const QString& mask) -> QString {
        for (const QString& dirPath : searchDirs)
        {
            QDir dir(dirPath);
            if (!dir.exists()) continue;
            QStringList filters;
            for (const QString& ext : kExtensions) filters << ("*." + ext);
            QStringList files = dir.entryList(filters, QDir::Files, QDir::Name);
            if (!mask.isEmpty())
            {
                QStringList masked;
                for (const QString& f : files)
                {
                    if (f.contains(mask, Qt::CaseInsensitive)) masked << f;
                }
                files = masked;
            }
            if (files.isEmpty()) continue;
            pick = pick * 1664525u + 1013904223u;
            return dir.absoluteFilePath(
                files[static_cast<int>(pick % static_cast<unsigned int>(files.size()))]);
        }
        return {};
    };

    static const QRegularExpression kBorder(QStringLiteral("^rand\\d\\d(_(.+))?$"));
    for (const std::string& samplerName : samplerNames)
    {
        // Basisname nach der Regel der Referenz (parseSamplerName)
        const std::string base = parseSamplerName(samplerName).root;
        const QString baseQ = QString::fromStdString(base);
        const QRegularExpressionMatch rim = kBorder.match(baseQ);
        const QString path = rim.hasMatch() ? findRandom(rim.captured(2)) : findFile(baseQ);
        QImage img;
        QString sourceLabel;
        if (!path.isEmpty())
        {
            img = QImage(path);
            sourceLabel = QFileInfo(path).fileName();
            trace::log(QStringLiteral("loadCustomTextures: '%1' → %2").arg(baseQ).arg(path));
        }
        else if (const auto emb = m_embeddedImages.find(base);
                 emb != m_embeddedImages.end() && !rim.hasMatch())
        {
            // .lvfx-Einbettung als Fallback (S43): Original-Dateibytes —
            // Dateien in den Asset-Ordnern haben Vorrang (Entscheid Patrik)
            img = QImage::fromData(
                QByteArray::fromBase64(QByteArray::fromStdString(emb->second)));
            sourceLabel = QStringLiteral("eingebettet");
            trace::log(QStringLiteral("loadCustomTextures: '%1' → eingebettet (%2 Bytes)")
                           .arg(baseQ)
                           .arg(emb->second.size()));
        }
        if (path.isEmpty() && sourceLabel.isEmpty())
        {
            trace::log(QStringLiteral("loadCustomTextures: '%1' NICHT gefunden "
                                      "(Suchbasis '%2') → Platzhalter")
                           .arg(baseQ)
                           .arg(m_presetDir));
            if (report != nullptr)
            {
                report->append(QStringLiteral("Textur '%1' nicht gefunden → Platzhalter")
                                   .arg(baseQ));
            }
            continue;
        }
        if (img.isNull())
        {
            if (report != nullptr)
            {
                report->append(QStringLiteral("Textur '%1' nicht lesbar → Platzhalter")
                                   .arg(sourceLabel));
            }
            continue;
        }
        // mirrored(): D3D-v (0=oben) vs. unsere Screen-v (0=unten) — so stehen
        // geladene Bilder aufrecht (Kalibrier-Preset c1/07 prueft das)
        img = img.convertToFormat(QImage::Format_RGBA8888).mirrored();
        m_texSizes[base] = {img.width(), img.height()};
        m_customImages[samplerName] = std::move(img);
        if (report != nullptr)
        {
            report->append(QStringLiteral("ℹ Textur '%1' geladen (%2, %3x%4)")
                               .arg(baseQ)
                               .arg(sourceLabel)
                               .arg(m_texSizes[base][0])
                               .arg(m_texSizes[base][1]));
        }
    }
}

void MilkdropVisualizer::rebuildSprites(QStringList* report)
{
    m_spriteRt.clear();
    loadSpriteImages(report);
    for (const lumi::milkdrop::SpriteState& def : m_state.sprites)
    {
        SpriteRuntime rt;
        rt.def = def;
        // privater Context je Sprite — texmgr-Modell (eigene EEL-VM je Slot,
        // kein reg/q-Sharing mit dem Preset)
        rt.context = std::make_shared<ScriptContext>();
        rt.script = std::make_unique<ScriptSlotHost>(
            "milksprite" + std::to_string(def.index), rt.context,
            ScriptSlotHost::Dialect::Milkdrop);
        rt.script->setSource(Slot::Frame, def.code);
        if (!rt.script->compileAll() && report != nullptr)
        {
            report->append(QStringLiteral("Sprite %1: %2")
                               .arg(def.index)
                               .arg(QString::fromStdString(rt.script->lastError())));
        }
        m_spriteRt.push_back(std::move(rt));
    }
    trace::log(QStringLiteral("rebuildSprites: %1 Sprite(s), %2 Bild(er) geladen")
                   .arg(m_spriteRt.size())
                   .arg(m_spriteImages.size()));
}

void MilkdropVisualizer::loadSpriteImages(QStringList* report)
{
    m_spriteImages.clear();
    if (m_state.sprites.empty()) return;

    const auto resolve = [&](const std::string& rawName) -> QString {
        // Suchregel S43 (SSOT: MilkdropTextureResolve.hpp)
        return lumi::milkdrop::resolveSpriteFile(m_presetDir,
                                                 QString::fromStdString(rawName));
    };

    for (const lumi::milkdrop::SpriteState& def : m_state.sprites)
    {
        if (def.imageName.empty() || m_spriteImages.count(def.imageName) != 0) continue;
        const QString path = resolve(def.imageName);
        QImage img;
        QString sourceLabel;
        if (!path.isEmpty())
        {
            img = QImage(path);
            sourceLabel = QFileInfo(path).fileName();
        }
        else if (const auto emb = m_embeddedImages.find(def.imageName);
                 emb != m_embeddedImages.end())
        {
            // .lvfx-Einbettung als Fallback (S43) — Dateien haben Vorrang
            img = QImage::fromData(
                QByteArray::fromBase64(QByteArray::fromStdString(emb->second)));
            sourceLabel = QStringLiteral("eingebettet");
        }
        if (path.isEmpty() && sourceLabel.isEmpty())
        {
            trace::log(QStringLiteral("loadSpriteImages: '%1' NICHT gefunden "
                                      "(Basis '%2') → Sprite inaktiv")
                           .arg(QString::fromStdString(def.imageName))
                           .arg(m_presetDir));
            if (report != nullptr)
            {
                report->append(QStringLiteral("Sprite %1: Bild '%2' nicht gefunden")
                                   .arg(def.index)
                                   .arg(QString::fromStdString(def.imageName)));
            }
            continue;
        }
        if (img.isNull())
        {
            if (report != nullptr)
            {
                report->append(QStringLiteral("Sprite %1: Bild '%2' nicht lesbar")
                                   .arg(def.index)
                                   .arg(sourceLabel));
            }
            continue;
        }
        // Colorkey → Alpha 0 (Referenz backt den Key beim LoadTex in den
        // Alphakanal; nur Blend-Modus 4 sampelt ihn). KEIN mirrored(): die
        // Sprite-Quad-Mathe rechnet im Referenzraum (y abwaerts) und negiert
        // erst am Ende — Zeile 0 = v0 = Bild oben passt dann direkt.
        img = img.convertToFormat(QImage::Format_RGBA8888);
        const QRgb key = qRgb(static_cast<int>((def.colorKey >> 16) & 0xFF),
                              static_cast<int>((def.colorKey >> 8) & 0xFF),
                              static_cast<int>(def.colorKey & 0xFF));
        for (int yy = 0; yy < img.height(); ++yy)
        {
            QRgb* line = reinterpret_cast<QRgb*>(img.scanLine(yy));
            for (int xx = 0; xx < img.width(); ++xx)
            {
                if ((line[xx] & 0x00FFFFFF) == (key & 0x00FFFFFF))
                {
                    line[xx] &= 0x00FFFFFF;  // Alpha 0, Farbe erhalten
                }
            }
        }
        m_spriteImages[def.imageName] = std::move(img);
        if (report != nullptr)
        {
            report->append(QStringLiteral("ℹ Sprite %1: '%2' geladen (%3x%4)")
                               .arg(def.index)
                               .arg(sourceLabel)
                               .arg(m_spriteImages[def.imageName].width())
                               .arg(m_spriteImages[def.imageName].height()));
        }
    }
}

void MilkdropVisualizer::ensureSpriteUploads()
{
    if (m_spriteUploadRev == m_customRev) return;
    m_spriteUploadRev = m_customRev;
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    for (const auto& [name, tex] : m_spriteTexIds) f->glDeleteTextures(1, &tex);
    m_spriteTexIds.clear();
    for (const auto& [name, img] : m_spriteImages)
    {
        unsigned int tex = 0;
        f->glGenTextures(1, &tex);
        f->glBindTexture(GL_TEXTURE_2D, tex);
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0,
                        GL_RGBA, GL_UNSIGNED_BYTE, img.constBits());
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        // REPEAT: repeatx/repeaty > 1 kachelt das Bild (Referenz-UVs)
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        m_spriteTexIds[name] = tex;
    }
}

void MilkdropVisualizer::ensureCustomTextureUploads()
{
    if (m_texUploadRev == m_customRev) return;
    m_texUploadRev = m_customRev;
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    for (const auto& [name, tex] : m_customTexIds) f->glDeleteTextures(1, &tex);
    m_customTexIds.clear();
    for (const auto& [name, img] : m_customImages)
    {
        unsigned int tex = 0;
        f->glGenTextures(1, &tex);
        f->glBindTexture(GL_TEXTURE_2D, tex);
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, img.width(), img.height(), 0, GL_RGBA,
                        GL_UNSIGNED_BYTE, img.constBits());
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        m_customTexIds[name] = tex;
    }
}

void MilkdropVisualizer::releaseCustomGl()
{
    m_warpCustomProgram.reset();
    m_compCustomProgram.reset();
    m_customBuiltRev = -1;
    QOpenGLContext* ctx = QOpenGLContext::currentContext();
    if (ctx != nullptr)
    {
        QOpenGLFunctions* f = ctx->functions();
        if (m_noiseTex[0] != 0)
            f->glDeleteTextures(static_cast<GLsizei>(m_noiseTex.size()), m_noiseTex.data());
        if (m_noiseTexGl[0] != 0)
            f->glDeleteTextures(static_cast<GLsizei>(m_noiseTexGl.size()), m_noiseTexGl.data());
        if (m_noiseVolTex[0] != 0)
            f->glDeleteTextures(static_cast<GLsizei>(m_noiseVolTex.size()),
                                m_noiseVolTex.data());
        if (m_placeholderTex != 0) f->glDeleteTextures(1, &m_placeholderTex);
        for (const auto& [name, tex] : m_customTexIds) f->glDeleteTextures(1, &tex);
        for (const auto& [name, tex] : m_spriteTexIds) f->glDeleteTextures(1, &tex);
        QOpenGLExtraFunctions* ef = ctx->extraFunctions();
        if (m_samplerObj[0] != 0)
            ef->glDeleteSamplers(static_cast<GLsizei>(m_samplerObj.size()),
                                 m_samplerObj.data());
    }
    m_noiseTex.fill(0);
    m_noiseTexGl.fill(0);
    m_placeholderTex = 0;
    m_samplerObj.fill(0);
    m_customTexIds.clear();
    m_texUploadRev = -1;
    m_spriteTexIds.clear();
    m_spriteUploadRev = -1;
}

bool MilkdropVisualizer::ensureCustomPrograms()
{
    if (m_customBuiltRev == m_customRev)
        return m_warpCustomProgram != nullptr || m_compCustomProgram != nullptr;
    m_customBuiltRev = m_customRev;
    m_warpCustomProgram.reset();
    m_compCustomProgram.reset();
    trace::log(QStringLiteral("ensureCustomPrograms: Build rev=%1 (warpSrc=%2, "
                              "compSrc=%3 Zeichen)")
                   .arg(m_customRev)
                   .arg(m_warpCustomSrc.size())
                   .arg(m_compCustomSrc.size()));

    const auto build = [&](const std::string& src, const char* which) {
        if (src.empty()) return std::unique_ptr<QOpenGLShaderProgram>();
        auto program = std::make_unique<QOpenGLShaderProgram>();
        if (!program->addShaderFromSourceCode(QOpenGLShader::Vertex, kCustomVertexShader) ||
            !program->addShaderFromSourceCode(QOpenGLShader::Fragment, src.c_str()) ||
            !program->link())
        {
            // Fallback auf MD1; Fehler fuer Diagnose merken (nie aus dem
            // Render-Thread loggen — BasicLogger ist nicht thread-safe).
            // Zusaetzlich Quelle+Log als Datei dumpen (Kalibrier-Diagnose).
            if (m_customGlError.empty()) m_customGlError = program->log().toStdString();
            trace::log(QStringLiteral("ensureCustomPrograms: %1-Programm FEHLER: %2")
                           .arg(QLatin1String(which))
                           .arg(program->log().left(300)));
            QFile dump(QDir::tempPath() + QStringLiteral("/lumiviz_glsl_error.txt"));
            if (dump.open(QIODevice::WriteOnly | QIODevice::Append))
            {
                dump.write("==== GL-Fehler ====\n");
                dump.write(program->log().toUtf8());
                dump.write("\n==== Fragment-Quelle ====\n");
                dump.write(src.c_str());
                dump.write("\n");
                dump.close();
            }
            return std::unique_ptr<QOpenGLShaderProgram>();
        }
        trace::log(QStringLiteral("ensureCustomPrograms: %1-Programm gebaut+gelinkt "
                                  "(GL-Id %2)")
                       .arg(QLatin1String(which))
                       .arg(program->programId()));
        return program;
    };
    m_warpCustomProgram = build(m_warpCustomSrc, "Warp");
    m_compCustomProgram = build(m_compCustomSrc, "Comp");
    return m_warpCustomProgram != nullptr || m_compCustomProgram != nullptr;
}

bool MilkdropVisualizer::ensureNoiseTextures()
{
    if (m_noiseTex[0] != 0) return true;
    QOpenGLContext* ctx = QOpenGLContext::currentContext();
    QOpenGLFunctions* f = ctx->functions();
    QOpenGLExtraFunctions* ef = ctx->extraFunctions();

    // Rausch-Texturen (AddNoiseTex/AddNoiseVol-Port, C2/C3): die Bytes kommen
    // aus MilkdropZufall.hpp — GETEILT mit MilkdropRef, damit dessen Host sie
    // mit --zufall-lumiviz in den Original-Kern schreiben kann (S80).
    const auto images = lumi::randomness::noiseImages();
    const auto load2D = [f](unsigned int tex, int n, const unsigned char* rgba) {
        f->glBindTexture(GL_TEXTURE_2D, tex);
        f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    };
    f->glGenTextures(static_cast<GLsizei>(m_noiseTex.size()), m_noiseTex.data());
    f->glGenTextures(static_cast<GLsizei>(m_noiseTexGl.size()), m_noiseTexGl.data());
    for (std::size_t i = 0; i < m_noiseTex.size(); ++i)
    {
        const int n = images[i].size;
        // D3D-Zeilenfolge wie der Kern (Zeile 0 bei v = 0): „bisher“
        load2D(m_noiseTex[i], n, images[i].rgba.data());
        // Zeilen gespiegelt = GL-Lage: `lv_koord` liest sie im Raum der Referenz
        // richtig (S131, Entscheid S3 a — Sonden ysonde/N_comp, N_warp)
        std::vector<unsigned char> gl(images[i].rgba.size());
        const std::size_t row = static_cast<std::size_t>(n) * 4;
        for (int y = 0; y < n; ++y)
            std::copy_n(images[i].rgba.data() + static_cast<std::size_t>(n - 1 - y) * row, row,
                        gl.data() + static_cast<std::size_t>(y) * row);
        load2D(m_noiseTexGl[i], n, gl.data());
    }
    f->glGenTextures(static_cast<GLsizei>(m_noiseVolTex.size()), m_noiseVolTex.data());
    for (std::size_t i = 0; i < m_noiseVolTex.size(); ++i)
    {
        const auto& vol = images[4 + i];
        const int n = vol.size;
        f->glBindTexture(GL_TEXTURE_3D, m_noiseVolTex[i]);
        ef->glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, n, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         vol.rgba.data());
        f->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        f->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        f->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        f->glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_REPEAT);
    }

    f->glGenTextures(1, &m_placeholderTex);
    const unsigned char grey[4] = {128, 128, 128, 255};
    f->glBindTexture(GL_TEXTURE_2D, m_placeholderTex);
    f->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, grey);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // 4 Sampler-Objekte: wrap/clamp x linear/point (fc/pc/fw/pw-Semantik)
    ef->glGenSamplers(static_cast<GLsizei>(m_samplerObj.size()), m_samplerObj.data());
    const auto setup = [&](unsigned int obj, GLint wrap, GLint filter) {
        ef->glSamplerParameteri(obj, GL_TEXTURE_WRAP_S, wrap);
        ef->glSamplerParameteri(obj, GL_TEXTURE_WRAP_T, wrap);
        ef->glSamplerParameteri(obj, GL_TEXTURE_WRAP_R, wrap);  // 3D (noisevol)
        ef->glSamplerParameteri(obj, GL_TEXTURE_MIN_FILTER, filter);
        ef->glSamplerParameteri(obj, GL_TEXTURE_MAG_FILTER, filter);
    };
    setup(m_samplerObj[0], GL_REPEAT, GL_LINEAR);
    setup(m_samplerObj[1], GL_CLAMP_TO_EDGE, GL_LINEAR);
    setup(m_samplerObj[2], GL_REPEAT, GL_NEAREST);
    setup(m_samplerObj[3], GL_CLAMP_TO_EDGE, GL_NEAREST);
    return true;
}

void MilkdropVisualizer::feedCustomUniforms(QOpenGLShaderProgram& program,
                                            const FrameVars& fv, unsigned int mainTexture,
                                            bool referenceSpace)
{
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    QOpenGLExtraFunctions* ef = QOpenGLContext::currentContext()->extraFunctions();
    const int w = std::max(16, width());
    const int h = std::max(16, height());

    // --- Sampler dynamisch auf Units verteilen (nur aktive Uniforms) ------------------
    int unit = 0;
    const auto bindSampler = [&](const char* name, unsigned int tex, unsigned int samplerObj,
                                 GLenum target = GL_TEXTURE_2D) {
        const int loc = program.uniformLocation(name);
        if (loc < 0 || tex == 0) return;
        f->glActiveTexture(GL_TEXTURE0 + static_cast<GLenum>(unit));
        f->glBindTexture(target, tex);
        ef->glBindSampler(static_cast<GLuint>(unit), samplerObj);
        program.setUniformValue(name, unit);
        ++unit;
    };
    const unsigned int wrapLin = m_samplerObj[0];
    const unsigned int clampLin = m_samplerObj[1];
    const unsigned int wrapPoint = m_samplerObj[2];
    const unsigned int clampPoint = m_samplerObj[3];

    // Die Referenz bindet `sampler_main` ohne Praefix immer mit Wrap (plugin.cpp:2962,
    // milkdropfs.cpp:3839); bTexWrap wirkt dort nur auf den erzeugten Standard-Warp
    // (plugin.cpp:8795: sampler_fc_main). Bis S130 folgte es hier bTexWrap (S131, S1 a).
    bindSampler("sampler_main", mainTexture, (referenceSpace || fv.wrap) ? wrapLin : clampLin);
    bindSampler("sampler_fc_main", mainTexture, clampLin);
    bindSampler("sampler_pc_main", mainTexture, clampPoint);
    bindSampler("sampler_fw_main", mainTexture, wrapLin);
    bindSampler("sampler_pw_main", mainTexture, wrapPoint);
    bindSampler("sampler_blur1", m_blurTex[1], clampLin);
    bindSampler("sampler_blur2", m_blurTex[3], clampLin);
    bindSampler("sampler_blur3", m_blurTex[5], clampLin);
    const std::array<const char*, 4> noiseNames = {"noise_lq", "noise_lq_lite", "noise_mq",
                                                   "noise_hq"};
    for (std::size_t i = 0; i < noiseNames.size(); ++i)
    {
        const std::string base = noiseNames[i];
        // im Raum der Referenz die GL-Lage (S3 a), sonst die D3D-Zeilenfolge (bisher)
        const unsigned int noise = referenceSpace ? m_noiseTexGl[i] : m_noiseTex[i];
        bindSampler(("sampler_" + base).c_str(), noise, wrapLin);
        bindSampler(("sampler_fc_" + base).c_str(), noise, clampLin);
        bindSampler(("sampler_pc_" + base).c_str(), noise, clampPoint);
        bindSampler(("sampler_fw_" + base).c_str(), noise, wrapLin);
        bindSampler(("sampler_pw_" + base).c_str(), noise, wrapPoint);
    }
    // Volumen-Noise (C3): 3D-Ziel, sonst identische Praefix-Semantik
    const std::array<const char*, 2> noiseVolNames = {"noisevol_lq", "noisevol_hq"};
    for (std::size_t i = 0; i < noiseVolNames.size(); ++i)
    {
        const std::string base = noiseVolNames[i];
        bindSampler(("sampler_" + base).c_str(), m_noiseVolTex[i], wrapLin, GL_TEXTURE_3D);
        bindSampler(("sampler_fc_" + base).c_str(), m_noiseVolTex[i], clampLin, GL_TEXTURE_3D);
        bindSampler(("sampler_pc_" + base).c_str(), m_noiseVolTex[i], clampPoint, GL_TEXTURE_3D);
        bindSampler(("sampler_fw_" + base).c_str(), m_noiseVolTex[i], wrapLin, GL_TEXTURE_3D);
        bindSampler(("sampler_pw_" + base).c_str(), m_noiseVolTex[i], wrapPoint, GL_TEXTURE_3D);
    }
    // Custom-Texturen (C2): geladene Bilder binden (Sampler-Objekt je Praefix),
    // fehlende auf den Platzhalter legen, damit das Programm definiert laeuft
    {
        // Filter/Wrap aus dem Namen — dieselbe Zerlegung wie beim Laden, damit
        // `FC_`, `CF_` und `sampler_fc_` denselben Zustand ergeben.
        const auto samplerForName = [&](const std::string& name) {
            const SamplerName parsed = parseSamplerName(name);
            if (parsed.bilinear) return parsed.wrap ? wrapLin : clampLin;
            return parsed.wrap ? wrapPoint : clampPoint;
        };
        GLint count = 0;
        GLuint prog = program.programId();
        ef->glGetProgramiv(prog, GL_ACTIVE_UNIFORMS, &count);
        for (GLint u = 0; u < count; ++u)
        {
            char nameBuf[128];
            GLsizei len = 0;
            GLint size = 0;
            GLenum type = 0;
            ef->glGetActiveUniform(prog, static_cast<GLuint>(u), sizeof(nameBuf), &len,
                                   &size, &type, nameBuf);
            if (type != GL_SAMPLER_2D) continue;
            const std::string name(nameBuf, static_cast<std::size_t>(len));
            // Genau die vom Preset deklarierten Sampler — frueher filterte hier
            // ein `beginnt mit "sampler_"`, was praefixlose Namen (`sampler tex`,
            // 25 Presets im Pack) ungebunden liess. Ueber die Namensmenge statt
            // ueber ein Praefix, damit der Platzhalter keine fremde Uniform trifft.
            if (m_customSamplerNames.count(name) == 0) continue;
            const auto it = m_customTexIds.find(name);
            const unsigned int tex =
                (it != m_customTexIds.end()) ? it->second : m_placeholderTex;
            bindSampler(name.c_str(), tex, samplerForName(name));
        }
        // texsize_<name>-Uniforms der geladenen Texturen (inaktive = No-op)
        for (const auto& [base, wh] : m_texSizes)
        {
            program.setUniformValue(
                ("texsize_" + base).c_str(),
                QVector4D(static_cast<float>(wh[0]), static_cast<float>(wh[1]),
                          1.0f / wh[0], 1.0f / wh[1]));
        }
    }

    // --- Skalar-/Vektor-Uniforms --------------------------------------------------------
    program.setUniformValue("uOrigFromPos", false);  // Aufrufer ueberschreibt fuer Warp
    program.setUniformValue("texsize", QVector4D(static_cast<float>(w),
                                                 static_cast<float>(h), 1.0f / w, 1.0f / h));
    program.setUniformValue(
        "aspect", QVector4D(static_cast<float>(m_aspectX), static_cast<float>(m_aspectY),
                            1.0f / static_cast<float>(m_aspectX),
                            1.0f / static_cast<float>(m_aspectY)));
    const float t = static_cast<float>(m_time);
    program.setUniformValue("time", t);
    program.setUniformValue("fps", static_cast<float>(m_fps));
    program.setUniformValue("frame", static_cast<float>(m_frame));
    program.setUniformValue(
        "progress", static_cast<float>(m_progressOverride >= 0.0
                                           ? m_progressOverride
                                           : std::fmod(m_time, 60.0) / 60.0));

    auto& engine = m_script->engine();
    program.setUniformValue("bass", static_cast<float>(engine.number("bass")));
    program.setUniformValue("mid", static_cast<float>(engine.number("mid")));
    program.setUniformValue("treb", static_cast<float>(engine.number("treb")));
    program.setUniformValue("vol", static_cast<float>(engine.number("vol")));
    program.setUniformValue("bass_att", static_cast<float>(engine.number("bass_att")));
    program.setUniformValue("mid_att", static_cast<float>(engine.number("mid_att")));
    program.setUniformValue("treb_att", static_cast<float>(engine.number("treb_att")));
    program.setUniformValue("vol_att", static_cast<float>(engine.number("vol")));

    // rand_frame je Frame, rand_preset je Ladung (LCG, deterministisch genug)
    // rand_preset: Formel in MilkdropZufall.hpp, geteilt mit MilkdropRef (S80)
    const auto rp = lumi::randomness::randPreset(m_randSeed);
    program.setUniformValue("rand_preset", QVector4D(rp[0], rp[1], rp[2], rp[3]));
    unsigned int fs = m_randSeed ^ (static_cast<unsigned int>(m_frame) * 2654435761u);
    const auto rf = lumi::randomness::fourBackward(fs);
    program.setUniformValue("rand_frame", QVector4D(rf[0], rf[1], rf[2], rf[3]));

    // --- Rotationsmatrizen rot_s/d/f/vf/uf/rand 1..4 (milkdropfs.cpp:4016-4050) ---
    // Basiswinkel, Drehgeschwindigkeit und Verschiebung sind JE PRESET zufaellig
    // (state.cpp:RandomizePresetVars) — nur die vier rot_rand* wuerfeln jeden
    // Frame neu. Aufbau: M = ((Rx * T) * Rz) * Ry in D3D-Zeilenvektor-Konvention;
    // die Presets rechnen mul(float4(...), rot_xx).
    {
        // Zeilenvektor-Matrizen als 4x3 (die vierte Spalte von D3D ist konstant
        // 0,0,0,1 und faellt bei float4x3 weg).
        const auto mul43 = [](const std::array<float, 12>& a,
                              const std::array<float, 12>& b) {
            // a,b: 4 Zeilen x 3 Spalten, implizite vierte Spalte (0,0,0,1)
            std::array<float, 12> r{};
            for (int row = 0; row < 4; ++row)
            {
                for (int col = 0; col < 3; ++col)
                {
                    float sum = 0.0f;
                    for (int k = 0; k < 3; ++k)
                    {
                        sum += a[static_cast<std::size_t>(row) * 3 + k] *
                               b[static_cast<std::size_t>(k) * 3 + col];
                    }
                    if (row == 3) sum += b[9 + col];  // implizites a[3][3] == 1
                    r[static_cast<std::size_t>(row) * 3 + col] = sum;
                }
            }
            return r;
        };
        const auto rx = [](float a) {
            const float c = std::cos(a), s2 = std::sin(a);
            return std::array<float, 12>{1, 0, 0, 0, c, s2, 0, -s2, c, 0, 0, 0};
        };
        const auto ry = [](float a) {
            const float c = std::cos(a), s2 = std::sin(a);
            return std::array<float, 12>{c, 0, -s2, 0, 1, 0, s2, 0, c, 0, 0, 0};
        };
        const auto rz = [](float a) {
            const float c = std::cos(a), s2 = std::sin(a);
            return std::array<float, 12>{c, s2, 0, -s2, c, 0, 0, 0, 1, 0, 0, 0};
        };
        const auto xlate = [](float x, float y, float z) {
            return std::array<float, 12>{1, 0, 0, 0, 1, 0, 0, 0, 1, x, y, z};
        };

        static const char* const kGroups[6] = {"s", "d", "f", "vf", "uf", "rand"};
        unsigned int frameSeed =
            m_randSeed ^ (static_cast<unsigned int>(m_frame) * 0x9e3779b9u);
        for (int idx = 0; idx < 24; ++idx)
        {
            std::array<float, 12> m{};
            if (idx < 20)
            {
                const RotParams& p = m_rotParams[static_cast<std::size_t>(idx)];
                m = mul43(rx(p.base[0] + p.speed[0] * t), xlate(p.xlate[0], p.xlate[1],
                                                                p.xlate[2]));
                m = mul43(m, rz(p.base[2] + p.speed[2] * t));
                m = mul43(m, ry(p.base[1] + p.speed[1] * t));
            }
            else
            {
                // Die letzten vier sind jeden Frame vollstaendig zufaellig.
                const float ax = lumi::randomness::rand01(frameSeed) * 6.28f;
                const float ay = lumi::randomness::rand01(frameSeed) * 6.28f;
                const float az = lumi::randomness::rand01(frameSeed) * 6.28f;
                // Einzeln ziehen (S80): als Funktionsargumente war die
                // Reihenfolge nur Compiler-Gewohnheit (MSVC-ABI: rechts nach
                // links). Festgeschrieben wie bisher: z zuerst, dann y, dann x.
                const float tz = lumi::randomness::rand01(frameSeed);
                const float ty = lumi::randomness::rand01(frameSeed);
                const float tx = lumi::randomness::rand01(frameSeed);
                m = mul43(rx(ax), xlate(tx, ty, tz));
                m = mul43(m, rz(az));
                m = mul43(m, ry(ay));
            }
            // HLSL M[Zeile][Spalte] -> GLSL mat3x4 (3 Spalten, 4 Zeilen) mit
            // denselben Elementen, damit `vec4 * mat3x4` genau
            // `mul(v, float4x3)` rechnet. QMatrix3x4::operator()(Zeile, Spalte).
            QMatrix3x4 glsl;
            for (int row = 0; row < 4; ++row)
                for (int col = 0; col < 3; ++col)
                    glsl(row, col) = m[static_cast<std::size_t>(row) * 3 + col];
            const std::string name = std::string("rot_") + kGroups[idx / 4] +
                                     std::to_string(idx % 4 + 1);
            program.setUniformValue(name.c_str(), glsl);
        }
    }

    // roam-Vektoren (plugin.cpp:3892-3911)
    const auto roam = [t](float mul, float phase, bool sine) {
        return 0.5f + 0.5f * (sine ? std::sin(t * mul + phase) : std::cos(t * mul + phase));
    };
    program.setUniformValue("roam_cos", QVector4D(roam(0.329f, 1.2f, false),
                                                  roam(1.293f, 3.9f, false),
                                                  roam(5.070f, 2.5f, false),
                                                  roam(20.051f, 5.4f, false)));
    program.setUniformValue("roam_sin", QVector4D(roam(0.329f, 1.2f, true),
                                                  roam(1.293f, 3.9f, true),
                                                  roam(5.070f, 2.5f, true),
                                                  roam(20.051f, 5.4f, true)));
    program.setUniformValue("slow_roam_cos", QVector4D(roam(0.0050f, 2.7f, false),
                                                       roam(0.0085f, 5.3f, false),
                                                       roam(0.0133f, 4.5f, false),
                                                       roam(0.0217f, 3.8f, false)));
    program.setUniformValue("slow_roam_sin", QVector4D(roam(0.0050f, 2.7f, true),
                                                       roam(0.0085f, 5.3f, true),
                                                       roam(0.0133f, 4.5f, true),
                                                       roam(0.0217f, 3.8f, true)));

    for (int i = 0; i < 32; ++i)
    {
        program.setUniformValue(("q" + std::to_string(i + 1)).c_str(),
                                static_cast<float>(fv.qVals[static_cast<std::size_t>(i)]));
    }
    for (int bank = 0; bank < 8; ++bank)  // _qa.._qh (rohe q-Baenke, C3)
    {
        const auto q = [&](int k) {
            return static_cast<float>(fv.qVals[static_cast<std::size_t>(bank * 4 + k)]);
        };
        program.setUniformValue(
            (std::string("_q") + static_cast<char>('a' + bank)).c_str(),
            QVector4D(q(0), q(1), q(2), q(3)));
    }

    // Blur-Ranges + Un-Bias-Konstanten (GetBlurN)
    const lumi::milkdrop::BlurRanges ranges = lumi::milkdrop::computeSafeBlurRanges(
        {static_cast<float>(fv.blurMin[0]), static_cast<float>(fv.blurMin[1]),
         static_cast<float>(fv.blurMin[2])},
        {static_cast<float>(fv.blurMax[0]), static_cast<float>(fv.blurMax[1]),
         static_cast<float>(fv.blurMax[2])});
    program.setUniformValue("blur1_min", ranges.min[0]);
    program.setUniformValue("blur1_max", ranges.max[0]);
    program.setUniformValue("blur2_min", ranges.min[1]);
    program.setUniformValue("blur2_max", ranges.max[1]);
    program.setUniformValue("blur3_min", ranges.min[2]);
    program.setUniformValue("blur3_max", ranges.max[2]);
    program.setUniformValue("_blur_scale",
                            QVector4D(ranges.max[0] - ranges.min[0], ranges.min[0],
                                      ranges.max[1] - ranges.min[1], ranges.min[1]));
    program.setUniformValue(
        "_blur_sb3", QVector2D(ranges.max[2] - ranges.min[2], ranges.min[2]));

    // texsize_noise_* (die _hue0..3-Ecken setzt NUR der Comp-Pfad im
    // Composite — Warp-Programme bleiben auf den weissen Uniform-Defaults,
    // wie die weisse Warp-Vertex-Diffuse der Referenz)
    const auto texsizeVec = [](int n) {
        return QVector4D(static_cast<float>(n), static_cast<float>(n), 1.0f / n, 1.0f / n);
    };
    program.setUniformValue("texsize_noise_lq", texsizeVec(256));
    program.setUniformValue("texsize_noise_lq_lite", texsizeVec(32));
    program.setUniformValue("texsize_noise_mq", texsizeVec(256));
    program.setUniformValue("texsize_noise_hq", texsizeVec(256));
    program.setUniformValue("texsize_noisevol_lq", texsizeVec(32));
    program.setUniformValue("texsize_noisevol_hq", texsizeVec(32));
    f->glActiveTexture(GL_TEXTURE0);
}

// =============================================================================================
// Frame
// =============================================================================================

void MilkdropVisualizer::onRender(float deltaTime)
{
    QOpenGLContext* ctx = QOpenGLContext::currentContext();
    if (ctx == nullptr) return;

    // Diagnose (S106, Befund "MilkDrop-Presets stocken manchmal"): dauert ein
    // Bild laenger als die Schwelle, nennt EINE Trace-Zeile die Anteile der
    // Stufen — sonst nichts. Gemessen ist die CPU-Seite: was die GPU spaeter
    // abarbeitet, faellt der Stufe zu, in der der Treiber darauf wartet.
    // LUMIVIZ_MILKDROP_LANG_MS=<ms> setzt die Schwelle (Vorgabe 50, wie der
    // Render-Thread).
    static const double kLongMs = [] {
        const double ms = qEnvironmentVariable("LUMIVIZ_MILKDROP_LANG_MS").toDouble();
        return ms > 0.0 ? ms : 50.0;
    }();
    enum Step
    {
        kPreRoll, kAudio, kPerFrame, kProgramme, kMesh, kBlur, kWarp, kVectors,
        kShapes, kWaves, kWaveBorder, kComp, kRest, kSteps
    };
    std::array<double, kSteps> stepMs{};
    QElapsedTimer frameTimer;
    frameTimer.start();
    const std::uint64_t cyclesStart = threadCycles();
    const int coreStart = threadCore();
    qint64 stepMarker = 0;
    const auto velocityLevel = [&](Step s) {
        const qint64 now = frameTimer.nsecsElapsed();
        stepMs[s] += static_cast<double>(now - stepMarker) * 1e-6;
        stepMarker = now;
    };

    {
        // Composite-Ziel VOR allen eigenen FBO-Wechseln erfassen (N1): das hier
        // gebundene Draw-FBO gehoert dem Aufrufer (Qt-Fenster ODER Chain-Buffer)
        GLint boundFbo = 0;
        ctx->functions()->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &boundFbo);
        m_targetFbo = static_cast<unsigned int>(boundFbo);
    }
    if (m_lastContext != nullptr && ctx != m_lastContext)
    {
        // context changed (undock) — old GL objects died with it; release the
        // wrappers in the new context (PulsingVisualizer pattern)
        trace::log(QStringLiteral("onRender: GL-Kontextwechsel — Ressourcen neu aufbauen"));
        releaseGlResources();
    }
    m_lastContext = ctx;
    if (!m_traceGlInfoLogged)
    {
        m_traceGlInfoLogged = true;
        QOpenGLFunctions* glf = ctx->functions();
        trace::log(QStringLiteral("onRender: erster Frame — GL '%1' | Renderer '%2' | "
                                  "Kontext %3.%4")
                       .arg(QLatin1String(reinterpret_cast<const char*>(
                           glf->glGetString(GL_VERSION))))
                       .arg(QLatin1String(reinterpret_cast<const char*>(
                           glf->glGetString(GL_RENDERER))))
                       .arg(ctx->format().majorVersion())
                       .arg(ctx->format().minorVersion()));
    }

    if (!ensureGlResources())
    {
        TraceState st;
        st.rev = m_customRev;
        st.glResFail = true;
        if (!(st == m_traceState))
        {
            m_traceState = st;
            trace::log(QStringLiteral("onRender: ensureGlResources FEHLGESCHLAGEN — "
                                      "Frames werden verworfen"));
        }
        return;
    }

    const int w = std::max(16, width());
    const int h = std::max(16, height());
    m_aspectX = (h > w) ? static_cast<double>(w) / h : 1.0;   // plugin.cpp:2035
    m_aspectY = (w > h) ? static_cast<double>(h) / w : 1.0;

    const bool wasReady = m_feedback.ready();
    if (!m_feedback.ensure(w, h)) return;
    QOpenGLFunctions* f = ctx->functions();
    if (!wasReady)
    {
        // Kaltstart-Saat (S63): NICHT schwarz nullen — Verstaerker-Presets
        // (z. B. Fractopia) haben keine eigene Energiequelle und leben vom
        // ererbten Pufferinhalt.
        //
        // KORREKTUR S75: die Begruendung "das Original startet mit undefiniertem
        // VRAM" stimmt NICHT. Der Kern nullt den Feedback-Puffer beim ersten
        // Frame ausdruecklich — `milkdropfs.cpp`, "on first frame, clear OLD VS"
        // (`m_nFramesSinceResize == 0` ⇒ `Clear(... 0x00000000 ...)`). Der
        // Kaltstart des Originals ist also SCHWARZ. Presets zuenden dort beim
        // PRESET-WECHSEL, weil der Puffer dann stehen bleibt (kein Clear).
        //
        // Diese Saat ist damit eine bewusste ABWEICHUNG vom Original, kein
        // Nachbau: sie ersetzt beim Kaltstart das, was im Original das
        // Vorgaengerbild liefert. Fuer Referenzvergleiche gehoert sie
        // abgeschaltet (`LUMIVIZ_MILKDROP_NOSEED`) oder auf beiden Seiten
        // gesetzt (`MilkdropRef --saat`, S75).
        // ...aber NICHT sofort: das Original nullt den Puffer im ersten Frame
        // (s. o.) und zeichnet erst danach hinein. Wer die Saat davor legt,
        // liegt gegenueber der Referenz um EIN Bild vorn — im Referenzlauf
        // schlaegt das auf die fruehen Marken durch (S75: `Starfield` f10
        // 0,984, f30 0,152, f120 0,002). Deshalb erst beim naechsten Frame.
        m_seedPending = true;
    }
    else if (m_seedPending)
    {
        seedFeedbackNoise(w, h);
        m_seedPending = false;
    }
    // Puffer-Wechsel (S66): angemeldetes Erbe anwenden. Nach einem frischen
    // Aufbau (Kaltstart/Resize) gibt es kein Erbe — pending verfaellt dort,
    // eine laufende Zeit-Ausblendung ebenso (nichts mehr auszublenden).
    // (Loudness-/PRNG-Kaltstart bei keep=0 passiert bereits in
    // requestFeedbackErbe — VOR dem applyPresetState des neuen Presets.)
    if (m_pendingInheritedFeedback >= 0.0)
    {
        if (wasReady) applyInheritedFeedback(w, h, m_pendingInheritedFeedback);
        m_pendingInheritedFeedback = -1.0;
    }
    if (!wasReady) m_inheritedFadeOutRemaining = 0.0;
    velocityLevel(kPreRoll);

    updateAudio(deltaTime);
    if (!m_initRan) runPerFrameInit();
    velocityLevel(kAudio);

    // --- per_frame (M2 q contract: init snapshot -> run -> frame snapshot) ----------------
    FrameVars fv;
    if (m_context != nullptr) m_context->restoreInitSnapshot();
    pushFrameInputs();
    if (m_script != nullptr && m_script->has(Slot::Frame)) m_script->run(Slot::Frame);
    // Diagnose (S67, Muster NOSEED/DUMP_WARP): LUMIVIZ_MILKDROP_TRACE_VARS=
    // "style,obj_num,..." traced die benannten Engine-Variablen nach dem
    // per_frame — die ersten 10 Frames je Ladung, danach jeden 60. Frame.
    if (m_script != nullptr && (m_frame < 10 || m_frame % 60 == 0) &&
        qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_TRACE_VARS"))
    {
        const QStringList names =
            qEnvironmentVariable("LUMIVIZ_MILKDROP_TRACE_VARS")
                .split(QLatin1Char(','), Qt::SkipEmptyParts);
        QStringList parts;
        auto& e = m_script->engine();
        for (const QString& n : names)
        {
            parts << QStringLiteral("%1=%2")
                         .arg(n.trimmed())
                         .arg(e.number(n.trimmed().toUtf8().constData()));
        }
        trace::log(QStringLiteral("traceVars f%1: %2")
                       .arg(m_frame)
                       .arg(parts.join(QStringLiteral(" "))));
    }
    pullFrameOutputs(fv);
    if (m_context != nullptr) m_context->captureFrameSnapshot();
    velocityLevel(kPerFrame);

    // --- warp + drawing into the current buffer -------------------------------------------
    // order per RenderFrame (milkdropfs.cpp:1054-1057): shapes first ("better
    // for feedback if the waves draw over them"), then custom waves, then the
    // basic wave. PORT: motion vectors are drawn after the warp instead of
    // into the previous image (one frame later into the feedback loop).
    // Stufe C1/C2: transpilierte Programme + Noise-/Custom-Texturen (lazy)
    // IMMER aufrufen (S67): der Rev-Vergleich steckt im ensure selbst. Hinter
    // dem Quellen-Gate blieben beim In-Place-Wechsel auf ein Preset OHNE
    // Custom-Quellen (Md1Default/None) die PROGRAMME DES VORGAENGERS gebaut —
    // dessen Warp/Comp renderten das neue Preset weiter ("RTH erbt Farbe",
    // Beweis: Standalone --ab, Spotlight->RTH_2024 vs Beauty->RTH_2024).
    ensureCustomPrograms();
    if (!m_warpCustomSrc.empty() || !m_compCustomSrc.empty())
    {
        ensureNoiseTextures();
        ensureCustomTextureUploads();
    }

    // Diagnose (Session 41): Render-Zustand loggen, sobald er sich aendert —
    // beantwortet die Pruefreihenfolge des Befunds (Quellen gefuellt? Programme
    // gebaut? welcher Branch greift?) ohne Per-Frame-Spam
    {
        TraceState st;
        st.rev = m_customRev;
        st.warpSrc = !m_warpCustomSrc.empty();
        st.compSrc = !m_compCustomSrc.empty();
        st.warpProg = m_warpCustomProgram != nullptr;
        st.compProg = m_compCustomProgram != nullptr;
        st.glError = !m_customGlError.empty();
        if (!(st == m_traceState))
        {
            m_traceState = st;
            const auto branch = [](bool prog, bool src) {
                return prog ? "CUSTOM" : (src ? "MD1-FALLBACK(!)" : "MD1");
            };
            trace::log(
                QStringLiteral("onRender: Frame %1 (%2x%3) rev=%4 | warpSrc=%5 "
                               "compSrc=%6 | Branch warp=%7 comp=%8%9")
                    .arg(m_frame)
                    .arg(w)
                    .arg(h)
                    .arg(m_customRev)
                    .arg(st.warpSrc ? QStringLiteral("ja") : QStringLiteral("nein"))
                    .arg(st.compSrc ? QStringLiteral("ja") : QStringLiteral("nein"))
                    .arg(QLatin1String(branch(st.warpProg, st.warpSrc)))
                    .arg(QLatin1String(branch(st.compProg, st.compSrc)))
                    .arg(st.glError ? QStringLiteral(" | GL-FEHLER gemerkt")
                                    : QString()));
        }
    }

    velocityLevel(kProgramme);
    computeWarpMesh(fv);
    velocityLevel(kMesh);
    runBlurPasses(fv);  // sources the previous frame; own FBOs (before beginFrame)
    velocityLevel(kBlur);
    m_feedback.beginFrame();
    f->glViewport(0, 0, w, h);
    f->glDisable(GL_DEPTH_TEST);
    if (m_frame < 6 && qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_DUMP_WARP"))
    {
        // Warp-EINGABE: previous-Textur via Wegwerf-FBO lesen (glGetTexImage
        // ist ueber Qt nicht gelinkt); danach current wieder binden
        std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
        GLuint tmpFbo = 0;
        f->glGenFramebuffers(1, &tmpFbo);
        f->glBindFramebuffer(GL_FRAMEBUFFER, tmpFbo);
        f->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                  GL_TEXTURE_2D, m_feedback.previousTexture(), 0);
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        f->glDeleteFramebuffers(1, &tmpFbo);
        m_feedback.beginFrame();
        QImage img(px.data(), w, h, w * 4, QImage::Format_RGBA8888);
        const QString dir = qEnvironmentVariable("LUMIVIZ_MILKDROP_DUMP_WARP");
        img.mirrored().save(
            QStringLiteral("%1/warpin_f%2.png").arg(dir).arg(m_frame));
        trace::log(QStringLiteral("dumpWarp f%1: decay=%2 warpKlasse=%3")
                       .arg(m_frame)
                       .arg(fv.decay)
                       .arg(static_cast<int>(m_state.warpInfo.shaderClass)));
    }
    drawWarpPass(fv);
    // Diagnose-Dump (S64, R211-Trail-Verlust): Pufferinhalt DIREKT nach dem
    // Warp — zeigt, was der Warp aus dem Vorframe truegt. Nur per Env-Schalter.
    if (m_frame < 6 && qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_DUMP_WARP"))
    {
        std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        QImage img(px.data(), w, h, w * 4, QImage::Format_RGBA8888);
        const QString dir =
            qEnvironmentVariable("LUMIVIZ_MILKDROP_DUMP_WARP");
        img.mirrored().save(QStringLiteral("%1/warpout_f%2.png").arg(dir).arg(m_frame));
    }
    // Puffer-Wechsel "Ausblenden" (S66): waehrend der Restzeit stirbt das ERBE
    // weg — das Echo wird direkt nach dem Warp multiplikativ gedaempft
    // (exponentiell; nach Ablauf der Dauer < 1/256 = unter 8-bit-Sicht).
    // Alles, was das neue Preset AB HIER frisch zeichnet (Motion Vectors,
    // Shapes, Waves, Borders), bleibt ungedaempft und traegt sich selbst.
    if (m_inheritedFadeOutRemaining > 0.0 && deltaTime > 0.0f)
    {
        const double dt = std::min(static_cast<double>(deltaTime), 0.1);
        const double dim =
            std::exp(std::log(1.0 / 256.0) * dt /
                     std::max(m_inheritedFadeOutDuration, 1e-3));
        const float d = static_cast<float>(std::clamp(dim, 0.0, 1.0));
        const float quad[] = {
            -1.0f, -1.0f, d, d, d, 1.0f,  1.0f, -1.0f, d, d, d, 1.0f,
             1.0f,  1.0f, d, d, d, 1.0f, -1.0f, -1.0f, d, d, d, 1.0f,
             1.0f,  1.0f, d, d, d, 1.0f, -1.0f,  1.0f, d, d, d, 1.0f};
        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_ZERO, GL_SRC_COLOR);  // dst *= src: reine Daempfung
        drawColorQuads(quad, 6, GL_TRIANGLES);
        f->glDisable(GL_BLEND);
        m_inheritedFadeOutRemaining -= dt;
        if (m_inheritedFadeOutRemaining <= 0.0)
        {
            m_inheritedFadeOutRemaining = 0.0;
            trace::log(QStringLiteral("feedbackAusblenden: abgeschlossen"));
        }
    }
    velocityLevel(kWarp);
    drawMotionVectors(fv);
    velocityLevel(kVectors);
    drawCustomShapes();
    velocityLevel(kShapes);
    drawCustomWaves();
    velocityLevel(kWaves);
    if (m_state.basicWaveEnabled) drawBasicWave(fv);
    drawBorders(fv);
    if (fv.darkenCenter) drawDarkenCenter();
    velocityLevel(kWaveBorder);
    if (m_frame < 6 && qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_DUMP_WARP"))
    {
        std::vector<unsigned char> px(static_cast<std::size_t>(w) * h * 4);
        f->glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        QImage img(px.data(), w, h, w * 4, QImage::Format_RGBA8888);
        const QString dir = qEnvironmentVariable("LUMIVIZ_MILKDROP_DUMP_WARP");
        img.mirrored().save(
            QStringLiteral("%1/postwave_f%2.png").arg(dir).arg(m_frame));
    }

    // --- present (single vertical flip lives here) -----------------------------------------
    compositeToScreen(fv);
    velocityLevel(kComp);
    // Sprites NACH dem Composite (Referenz: DrawUserSprites auf den Backbuffer,
    // plugin.cpp:1131); burn-in zeichnet zusaetzlich in den Feedback-Buffer
    drawUserSprites();
    if (m_debugGrid) drawDebugGrid();
    // Analyse-Overlay (S76): Flussfeld erzwungen sichtbar, NACH dem Composite
    // — geht wie das Kalibrier-Raster nicht in den Feedback-Loop ein.
    if (m_debugMv) drawMotionVectors(fv, /*erzwungen=*/true);
    // Sicht-Blende (S67): waehrend der Restzeit blendet das ZIEL von Schwarz
    // ein (dst *= Rampe) — versteckt die Rausch-Saat, ohne die Puffer-Dynamik
    // anzufassen (der Feedback-Loop laeuft ungedimmt weiter).
    if (m_viewFadeRemaining > 0.0 && deltaTime > 0.0f)
    {
        const double dt = std::min(static_cast<double>(deltaTime), 0.1);
        // Ease-in (quadratisch): die Saat liegt in der Blendenmitte nochmal
        // deutlich dunkler als bei einer linearen Rampe
        const double ramp =
            std::clamp(1.0 - m_viewFadeRemaining / kViewFadeSec, 0.0, 1.0);
        const float fadeUp = static_cast<float>(ramp * ramp);
        const float quad[] = {
            -1.0f, -1.0f, fadeUp, fadeUp, fadeUp, 1.0f,  1.0f, -1.0f, fadeUp, fadeUp, fadeUp, 1.0f,
             1.0f,  1.0f, fadeUp, fadeUp, fadeUp, 1.0f, -1.0f, -1.0f, fadeUp, fadeUp, fadeUp, 1.0f,
             1.0f,  1.0f, fadeUp, fadeUp, fadeUp, 1.0f, -1.0f,  1.0f, fadeUp, fadeUp, fadeUp, 1.0f};
        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_ZERO, GL_SRC_COLOR);  // dst *= src: reine Daempfung
        drawColorQuads(quad, 6, GL_TRIANGLES);
        f->glDisable(GL_BLEND);
        m_viewFadeRemaining -= dt;
        if (m_viewFadeRemaining <= 0.0)
        {
            m_viewFadeRemaining = 0.0;
            trace::log(QStringLiteral("sichtBlende: abgeschlossen"));
        }
    }
    m_feedback.swapOnly();

    // Stromabgleich (S80): wie MilkdropRef „EEL-rand: Frame f zog n" — nur mit
    // LUMIVIZ_MILKDROP_EEL_RAND_LOG, die ersten fuenf Frames je Ladung
    static const bool kRandLog = qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_EEL_RAND_LOG");
    if (kRandLog && m_context != nullptr && m_context->milkdropRand())
    {
        const std::uint64_t status = m_context->milkRandDraws();
        if (m_frame < 5)
            std::printf("[LumiViz] EEL-rand: Frame %d zog %llu (Stand %llu)\n",
                        static_cast<int>(m_frame),
                        static_cast<unsigned long long>(status - m_randLogState),
                        static_cast<unsigned long long>(status));
        m_randLogState = status;
    }

    velocityLevel(kRest);
    const double frameMs = static_cast<double>(frameTimer.nsecsElapsed()) * 1e-6;
    if (frameMs > kLongMs)
    {
        static const char* const kNames[kSteps] = {
            "vorlauf", "audio", "per_frame", "programme", "mesh", "blur", "warp",
            "vektoren", "shapes", "waves", "welle+rand", "comp", "rest"};
        QStringList parts;
        for (int i = 0; i < kSteps; ++i)
        {
            const double ms = stepMs[static_cast<std::size_t>(i)];
            if (ms >= 0.5)
                parts << QStringLiteral("%1 %2").arg(QLatin1String(kNames[i])).arg(ms, 0, 'f', 1);
        }
        const ShapeMeasurement& sm = g_shapeMeasurement;
        trace::log(QStringLiteral("langesBild f%1 '%2': %3 ms (dt=%4 fps=%5 %6x%7) | %8 || "
                                  "shapes: %9 Instanzen, Skript %10 ms, Zeichnen %11 ms, "
                                  "Flaeche %12 Bildschirme, rad max %13 || Thread: "
                                  "%14 Mio Zyklen, Kern %15 -> %16")
                       .arg(m_frame)
                       .arg(QString::fromStdString(m_state.name))
                       .arg(frameMs, 0, 'f', 1)
                       .arg(deltaTime, 0, 'f', 4)
                       .arg(m_fps, 0, 'f', 1)
                       .arg(w)
                       .arg(h)
                       .arg(parts.join(QStringLiteral(" | ")))
                       .arg(sm.instances)
                       .arg(sm.scriptMs, 0, 'f', 1)
                       .arg(sm.drawMs, 0, 'f', 1)
                       .arg(sm.area, 0, 'f', 1)
                       .arg(sm.radMax, 0, 'f', 3)
                       .arg(static_cast<double>(threadCycles() - cyclesStart) * 1e-6, 0, 'f', 1)
                       .arg(coreStart)
                       .arg(threadCore()));
    }

    ++m_frame;
}

// =============================================================================================
// Warp mesh (ComputeGridAlphaValues port, milkdropfs.cpp:1698-1857)
// =============================================================================================

void MilkdropVisualizer::computeWarpMesh(const FrameVars& fv)
{
    const int gx = m_meshX;
    const int gy = m_meshY;
    const int vertsX = gx + 1;
    const int vertsY = gy + 1;

    const double warpTime = m_time * m_state.warpAnimSpeed;
    const double warpScaleInv = 1.0 / std::max(0.001, m_state.warpScale);
    const double f0 = 11.68 + 4.0 * std::cos(warpTime * 1.413 + 10.0);
    const double f1 = 8.77 + 3.0 * std::cos(warpTime * 1.113 + 7.0);
    const double f2 = 10.54 + 3.0 * std::cos(warpTime * 1.233 + 3.0);
    const double f3 = 11.49 + 4.0 * std::cos(warpTime * 0.933 + 5.0);

    m_vertexUv.assign(static_cast<std::size_t>(vertsX * vertsY) * 2, 0.0);

    const bool perVertex = m_script != nullptr && m_script->has(Slot::Point);
    lumi::scripting::LuaScriptEngine* eng =
        (m_script != nullptr) ? &m_script->engine() : nullptr;
    // Regelwerk-Schalter (Strang R): einmal je Mesh-Lauf ableiten
    const bool uvSanitize = lumi::milkdrop::effectiveSwitches(m_state).uvSanitize;

    // Gestaltung (S80): Linear-Drift + Weichzeichnen — ein Versatz fuer den
    // ganzen Mesh, einmal je Frame fortgeschrieben; Radial-Drift je Vertex
    // (MilkdropGestaltung.hpp). Alle Schalter aus = kein Versatz = original-treu.
    const double totalWidth = static_cast<double>(std::max(1, width()));
    const double totalHeight = static_cast<double>(std::max(1, height()));
    const auto lin = m_state.layoutLinOn
                         ? lumi::milkdrop::polar(fv.linStrength, fv.linDirection)
                         : lumi::milkdrop::LayoutOffset{};
    const auto layout = lumi::milkdrop::nextOffset(
        m_layoutRun, lin.u, lin.v, m_state.layoutSmoothOn ? fv.soft : 0.0);
    const double layoutU = layout.u / totalWidth;
    const double layoutV = layout.v / totalHeight;
    const bool radial = m_state.layoutRadOn && fv.radStrength != 0.0;
    const double centerX = fv.radCx * totalWidth;
    const double centerY = fv.radCy * totalHeight;

    int n = 0;
    for (int iy = 0; iy < vertsY; ++iy)
    {
        for (int ix = 0; ix < vertsX; ++ix, ++n)
        {
            const double vx = static_cast<double>(ix) / gx * 2.0 - 1.0;
            const double vy = static_cast<double>(iy) / gy * 2.0 - 1.0;
            const double rad = std::sqrt(vx * vx * m_aspectX * m_aspectX +
                                         vy * vy * m_aspectY * m_aspectY);
            const double ang = (ix == gx / 2 && iy == gy / 2)
                                   ? 0.0
                                   : std::atan2(vy * m_aspectY, vx * m_aspectX);

            double zoom = fv.zoom;
            double zoomExp = fv.zoomExp;
            double rot = fv.rot;
            double warpAmt = fv.warp;
            double cx = fv.cx;
            double cy = fv.cy;
            double dx = fv.dx;
            double dy = fv.dy;
            double sx = fv.sx;
            double sy = fv.sy;

            if (perVertex)
            {
                eng->setNumber("x", vx * 0.5 * m_aspectX + 0.5);
                eng->setNumber("y", vy * -0.5 * m_aspectY + 0.5);
                eng->setNumber("rad", rad);
                eng->setNumber("ang", ang);
                eng->setNumber("zoom", zoom);
                eng->setNumber("zoomexp", zoomExp);
                eng->setNumber("rot", rot);
                eng->setNumber("warp", warpAmt);
                eng->setNumber("cx", cx);
                eng->setNumber("cy", cy);
                eng->setNumber("dx", dx);
                eng->setNumber("dy", dy);
                eng->setNumber("sx", sx);
                eng->setNumber("sy", sy);
                m_script->run(Slot::Point);
                zoom = eng->number("zoom");
                zoomExp = eng->number("zoomexp");
                rot = eng->number("rot");
                warpAmt = eng->number("warp");
                cx = eng->number("cx");
                cy = eng->number("cy");
                dx = eng->number("dx");
                dy = eng->number("dy");
                sx = eng->number("sx");
                sy = eng->number("sy");
            }

            const double zoom2 = std::pow(zoom, std::pow(zoomExp, rad * 2.0 - 1.0));
            const double zoom2Inv = 1.0 / ((std::fabs(zoom2) < 1e-9) ? 1e-9 : zoom2);

            double u = vx * m_aspectX * 0.5 * zoom2Inv + 0.5;
            double v = -vy * m_aspectY * 0.5 * zoom2Inv + 0.5;

            // stretch
            u = (u - cx) / ((std::fabs(sx) < 1e-9) ? 1e-9 : sx) + cx;
            v = (v - cy) / ((std::fabs(sy) < 1e-9) ? 1e-9 : sy) + cy;

            // warp ripple (4 terms, constants verbatim)
            u += warpAmt * 0.0035 * std::sin(warpTime * 0.333 + warpScaleInv * (vx * f0 - vy * f3));
            v += warpAmt * 0.0035 * std::cos(warpTime * 0.375 - warpScaleInv * (vx * f2 + vy * f1));
            u += warpAmt * 0.0035 * std::cos(warpTime * 0.753 - warpScaleInv * (vx * f1 - vy * f2));
            v += warpAmt * 0.0035 * std::sin(warpTime * 0.825 + warpScaleInv * (vx * f0 + vy * f3));

            // rotation about (cx, cy)
            const double u2 = u - cx;
            const double v2 = v - cy;
            const double cosRot = std::cos(rot);
            const double sinRot = std::sin(rot);
            u = u2 * cosRot - v2 * sinRot + cx;
            v = u2 * sinRot + v2 * cosRot + cy;

            // translation + aspect undo. KEIN Halbtexel-Versatz (S80): das
            // Original addiert `texel_offset` (milkdropfs.cpp:1836), weil D3D9
            // Pixelmitten auf ganze Koordinaten legt — dort verschiebt er
            // nichts. Unter GL liegen die Pixelmitten schon auf +0,5; derselbe
            // Versatz schob das Bild je Frame ein halbes Pixel nach oben links
            // und zeichnete es weich (Sonde `drift/`: Referenz steht 120 Frames
            // still, wir wanderten 60 px und verloren 29 % Energie).
            u -= dx;
            v -= dy;
            u = (u - 0.5) / m_aspectX + 0.5;
            v = (v - 0.5) / m_aspectY + 0.5;
            u += layoutU;
            v += layoutV;
            if (radial)
            {
                // Lage des Vertex auf dem Schirm (Pixel, y nach oben) aus seinem
                // unverzerrten Abgriff (u0 nach rechts, v0 nach unten)
                const double u0 = vx * 0.5 + 0.5;
                const double v0 = -vy * 0.5 + 0.5;
                const auto r = lumi::milkdrop::radialOffset(
                    u0 * totalWidth, (1.0 - v0) * totalHeight, centerX, centerY, fv.radStrength,
                    fv.radAngle);
                u += r.u / totalWidth;
                v += r.v / totalHeight;
            }

            // UV-Sanitize (S64, R211-Klasse — q-lose per_pixel-Divisionen):
            // nicht-endlich → 0 (D3D9-Konvertierungsregel NaN→0). Riesen-UVs
            // aus /q-Epsilon-Ketten wrappen wir IN DOUBLE in die Kachel: die
            // D3D9-Fixpunkt-Konvertierung behaelt niederwertige Bits (gestreute
            // Zuordnung, der organische 2077-Look), waehrend float-fract auf
            // >2^24 exakt 0 wird (Konstantbild). Schwelle weit ausserhalb
            // jedes regulaeren Presets. Regelwerk-Schalter (Strang R): Modern
            // reicht die IEEE-Werte roh durch (NaN inklusive).
            const auto fitUv = [&](double c) {
                if (!uvSanitize) return c;
                if (!std::isfinite(c)) return 0.0;
                if (std::fabs(c) > 1e4)
                    return fv.wrap ? c - std::floor(c) : clampd(c, 0.0, 1.0);
                return c;
            };
            u = fitUv(u);
            v = fitUv(v);
            m_vertexUv[static_cast<std::size_t>(n) * 2] = u;
            m_vertexUv[static_cast<std::size_t>(n) * 2 + 1] = v;
        }
    }

    if (m_frame < 3 && qEnvironmentVariableIsSet("LUMIVIZ_MILKDROP_DUMP_WARP"))
    {
        double uMin = 1e9, uMax = -1e9, vMin = 1e9, vMax = -1e9;
        for (std::size_t i = 0; i + 1 < m_vertexUv.size(); i += 2)
        {
            uMin = std::min(uMin, m_vertexUv[i]);
            uMax = std::max(uMax, m_vertexUv[i]);
            vMin = std::min(vMin, m_vertexUv[i + 1]);
            vMax = std::max(vMax, m_vertexUv[i + 1]);
        }
        trace::log(QStringLiteral("meshUv f%1: u=[%2..%3] v=[%4..%5] n=%6")
                       .arg(m_frame)
                       .arg(uMin).arg(uMax).arg(vMin).arg(vMax)
                       .arg(m_vertexUv.size() / 2));
        trace::log(QStringLiteral("meshFv f%1: zoom=%2 zoomExp=%3 rot=%4 warp=%5 "
                                  "cx=%6 cy=%7 dx=%8 dy=%9 sx=%10 sy=%11 uv0=(%12,%13)")
                       .arg(m_frame)
                       .arg(fv.zoom).arg(fv.zoomExp).arg(fv.rot).arg(fv.warp)
                       .arg(fv.cx).arg(fv.cy).arg(fv.dx).arg(fv.dy)
                       .arg(fv.sx).arg(fv.sy)
                       .arg(m_vertexUv.empty() ? 0.0 : m_vertexUv[0])
                       .arg(m_vertexUv.size() < 2 ? 0.0 : m_vertexUv[1]));
    }
    // triangulate: pos = grid NDC, uv = (u, 1-v) — reference v is D3D-style (0 = top)
    m_meshData.clear();
    m_meshData.reserve(static_cast<std::size_t>(gx * gy) * 6 * 4);
    // NB: nicht "emit" nennen — Qt-Makro (Merkregel Session 38)
    const auto pushVertex = [&](int ix, int iy) {
        const int idx = iy * vertsX + ix;
        m_meshData.push_back(static_cast<float>(static_cast<double>(ix) / gx * 2.0 - 1.0));
        m_meshData.push_back(static_cast<float>(static_cast<double>(iy) / gy * 2.0 - 1.0));
        m_meshData.push_back(static_cast<float>(m_vertexUv[static_cast<std::size_t>(idx) * 2]));
        m_meshData.push_back(
            static_cast<float>(1.0 - m_vertexUv[static_cast<std::size_t>(idx) * 2 + 1]));
    };
    for (int iy = 0; iy < gy; ++iy)
    {
        for (int ix = 0; ix < gx; ++ix)
        {
            pushVertex(ix, iy);
            pushVertex(ix + 1, iy);
            pushVertex(ix, iy + 1);
            pushVertex(ix + 1, iy);
            pushVertex(ix + 1, iy + 1);
            pushVertex(ix, iy + 1);
        }
    }
}

void MilkdropVisualizer::drawWarpPass(const FrameVars& fv)
{
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    f->glDisable(GL_BLEND);

    // Stufe C1: transpilierter Warp-Shader ersetzt den MD1-Decay-Blit komplett
    // (Decay/Effekte stecken im Shader-Text; uv kommt weiter aus dem per_pixel-Mesh)
    if (m_warpCustomProgram != nullptr)
    {
        if (m_traceWarpDrawRev != m_customRev)
        {
            m_traceWarpDrawRev = m_customRev;
            trace::log(QStringLiteral("drawWarpPass: CUSTOM-Branch aktiv (rev=%1)")
                           .arg(m_customRev));
        }
        m_warpCustomProgram->bind();
        feedCustomUniforms(*m_warpCustomProgram, fv, m_feedback.previousTexture(),
                           m_state.warpYOriginal);
        m_warpCustomProgram->setUniformValue("uOrigFromPos", true);
        m_meshVao->bind();
        m_meshVbo->bind();
        m_meshVbo->allocate(m_meshData.data(),
                            static_cast<int>(m_meshData.size() * sizeof(float)));
        f->glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_meshData.size() / 4));
        m_meshVbo->release();
        m_meshVao->release();
        m_warpCustomProgram->release();
        return;
    }

    // MD2 semantics: with a recognized warp shader the decay constants are BAKED
    // into the shader text (per_frame `decay` has no effect); MD1/custom use the
    // live value (custom = fallback, report said so)
    double decayMul = clampd(fv.decay, 0.0, 1.0);
    double decaySub = 0.0;
    bool wrap = fv.wrap;
    if (m_state.warpInfo.shaderClass == lumi::milk::ShaderClass::Md1Default)
    {
        decayMul = (m_state.warpInfo.decayMul >= 0.0) ? m_state.warpInfo.decayMul : 1.0;
        decaySub = m_state.warpInfo.decaySub;
        wrap = m_state.warpInfo.wrapSampler;
    }

    m_warpProgram->bind();
    f->glActiveTexture(GL_TEXTURE0);
    f->glBindTexture(GL_TEXTURE_2D, m_feedback.previousTexture());
    const GLint wrapMode = wrap ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_warpProgram->setUniformValue("uTex", 0);
    m_warpProgram->setUniformValue("uDecay", static_cast<float>(decayMul));
    m_warpProgram->setUniformValue("uDecaySub", static_cast<float>(decaySub));
    m_warpProgram->setUniformValue(
        "uTruncate",
        lumi::milkdrop::effectiveSwitches(m_state).unormTruncation ? 1.0f : 0.0f);

    m_meshVao->bind();
    m_meshVbo->bind();
    m_meshVbo->allocate(m_meshData.data(),
                        static_cast<int>(m_meshData.size() * sizeof(float)));
    f->glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(m_meshData.size() / 4));
    m_meshVbo->release();
    m_meshVao->release();
    m_warpProgram->release();
}

// =============================================================================================
// Motion vectors (DrawMotionVectors port, milkdropfs.cpp:1156-1308)
// =============================================================================================

bool MilkdropVisualizer::reversePropagate(double fx, double fy, double& outX,
                                          double& outY) const
{
    // bilinear lookup in the warp-mesh UVs (ReversePropagatePoint, :1431)
    const int gx = m_meshX;
    const int gy = m_meshY;
    if (m_vertexUv.size() < static_cast<std::size_t>((gx + 1) * (gy + 1)) * 2) return false;

    const double gxPos = fx * gx;
    const double gyPos = fy * gy;
    const int x0 = static_cast<int>(gxPos);
    const int y0 = static_cast<int>(gyPos);
    const double dx = gxPos - x0;
    const double dy = gyPos - y0;
    const int x1 = x0 + 1;
    const int y1 = y0 + 1;
    if (x0 < 0 || y0 < 0 || x1 > gx || y1 > gy) return false;

    const auto uv = [&](int ix, int iy, int comp) {
        return m_vertexUv[static_cast<std::size_t>(iy * (gx + 1) + ix) * 2 +
                          static_cast<std::size_t>(comp)];
    };
    const double tu = uv(x0, y0, 0) * (1 - dx) * (1 - dy) + uv(x1, y0, 0) * dx * (1 - dy) +
                      uv(x0, y1, 0) * (1 - dx) * dy + uv(x1, y1, 0) * dx * dy;
    const double tv = uv(x0, y0, 1) * (1 - dx) * (1 - dy) + uv(x1, y0, 1) * dx * (1 - dy) +
                      uv(x0, y1, 1) * (1 - dx) * dy + uv(x1, y1, 1) * dx * dy;
    outX = tu;
    outY = 1.0 - tv;  // reference flips v on return
    return true;
}

void MilkdropVisualizer::drawMotionVectors(const FrameVars& fv, bool forced)
{
    if (!forced && fv.mvA < 0.001) return;

    int nX = static_cast<int>(fv.mvX);
    int nY = static_cast<int>(fv.mvY);
    double fracX = fv.mvX - nX;
    double fracY = fv.mvY - nY;
    if (nX > 64) { nX = 64; fracX = 0.0; }
    if (nY > 48) { nY = 48; fracY = 0.0; }
    if (nX <= 0 || nY <= 0) return;
    fracX = clampd(fracX, 0.0, 1.0);
    fracY = clampd(fracY, 0.0, 1.0);

    const double minLen = 1.0 / std::max(1, width());

    std::vector<SuperscopePoint> pts;
    pts.reserve(static_cast<std::size_t>(nX * nY) * 3);
    const auto pushSegment = [&](double x0, double y0, double x1, double y1) {
        // Harter Trenner zwischen den Segmenten (LINELIST-Semantik der
        // Referenz): breakStrip, denn ein skip-Punkt bliebe seit S58 ANKER
        // und zoege ein Geister-Segment aus seiner (0,0)-Position zu jedem
        // Vektor (Befund S64: infinity-2-Weissflut)
        if (!pts.empty())
        {
            SuperscopePoint separator;
            separator.skip = true;
            separator.breakStrip = true;
            pts.push_back(separator);
        }
        SuperscopePoint a;
        a.x = static_cast<float>(x0);
        a.y = static_cast<float>(y0);
        SuperscopePoint b;
        b.x = static_cast<float>(x1);
        b.y = static_cast<float>(y1);
        pts.push_back(a);
        pts.push_back(b);
    };

    for (int y = 0; y < nY; ++y)
    {
        double fy = (y + 0.25) / (nY + fracY + 0.25 - 1.0);
        fy -= fv.mvDY;
        if (fy <= 0.0001 || fy >= 0.9999) continue;
        for (int x = 0; x < nX; ++x)
        {
            double fx = (x + 0.25) / (nX + fracX + 0.25 - 1.0);
            fx += fv.mvDX;
            if (fx <= 0.0001 || fx >= 0.9999) continue;

            double fx2 = fx;
            double fy2 = fy;
            if (!reversePropagate(fx, fy, fx2, fy2)) continue;

            // enforce minimum trail lengths (:1256-1282)
            double dx = (fx2 - fx) * fv.mvL;
            double dy = (fy2 - fy) * fv.mvL;
            const double len = std::sqrt(dx * dx + dy * dy);
            if (len <= minLen)
            {
                if (len > 1e-8)
                {
                    const double scale = minLen / len;
                    dx *= scale;
                    dy *= scale;
                }
                else
                {
                    dx = minLen;
                    dy = minLen;
                }
            }
            pushSegment(fx * 2.0 - 1.0, fy * 2.0 - 1.0, (fx + dx) * 2.0 - 1.0,
                        (fy + dy) * 2.0 - 1.0);
        }
    }
    if (pts.empty()) return;

    for (SuperscopePoint& pt : pts)
    {
        if (pt.skip) continue;
        pt.r = static_cast<float>(clampd(fv.mvR, 0.0, 1.0));
        pt.g = static_cast<float>(clampd(fv.mvG, 0.0, 1.0));
        pt.b = static_cast<float>(clampd(fv.mvB, 0.0, 1.0));
        pt.a = forced ? 1.0f : static_cast<float>(clampd(fv.mvA, 0.0, 1.0));
    }

    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    lumi::render::ScopeRenderer::Params params;
    params.mode = SuperscopeRenderMode::Lines;
    m_scope.draw(pts, params);
    f->glDisable(GL_BLEND);
}

// =============================================================================================
// Custom shapes (DrawCustomShapes port, milkdropfs.cpp:2215-2397)
// =============================================================================================

void MilkdropVisualizer::drawCustomShapes()
{
    g_shapeMeasurement = {};
    if (m_shapeRt.empty() || m_context == nullptr) return;
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    QElapsedTimer measurementTimer;
    measurementTimer.start();

    // Sammeln (S106): aufeinanderfolgende Instanzen OHNE Textur und OHNE Rand
    // gehen als eine Dreiecksliste in EINEN Zeichenaufruf statt in je einen —
    // bei Presets mit Hunderten Instanzen war das die Haelfte der Stufe. Die
    // Reihenfolge bleibt: eine Instanz mit Textur oder Rand, oder ein Wechsel
    // der Mischart, zeichnet zuerst alles bis dahin Gesammelte.
    std::vector<float> collection;  // pos2+col4 je Eckpunkt, drei Eckpunkte je Dreieck
    bool batchAdditive = false;
    const auto drawBatch = [&] {
        if (collection.empty()) return;
        const qint64 start = measurementTimer.nsecsElapsed();
        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_SRC_ALPHA, batchAdditive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        drawColorQuads(collection.data(), static_cast<int>(collection.size() / 6), GL_TRIANGLES);
        f->glDisable(GL_BLEND);
        collection.clear();
        g_shapeMeasurement.drawMs +=
            static_cast<double>(measurementTimer.nsecsElapsed() - start) * 1e-6;
    };
    // je Bild einmal angelegt statt je Instanz
    std::vector<float> fan;
    std::vector<std::pair<double, double>> ring;
    std::vector<SuperscopePoint> outline;

    for (ShapeRuntime& rt : m_shapeRt)
    {
        const int instances = std::clamp(rt.def.instances, 1, 1024);
        for (int inst = 0; inst < instances; ++inst)
        {
            const qint64 measurementStart = measurementTimer.nsecsElapsed();
            // q = post-per_frame values; t1-t8 = post-init (NOT persistent)
            m_context->restoreFrameSnapshot();
            auto& e = rt.script->engine();
            pushCommonInputs(e);
            for (int k = 0; k < 8; ++k)
            {
                e.setNumber(("t" + std::to_string(k + 1)).c_str(),
                            rt.tInit[static_cast<std::size_t>(k)]);
            }
            const lumi::milkdrop::ShapeState& d = rt.def;
            e.setNumber("x", d.x);
            e.setNumber("y", d.y);
            e.setNumber("rad", d.rad);
            e.setNumber("ang", d.ang);
            e.setNumber("tex_zoom", d.texZoom);
            e.setNumber("tex_ang", d.texAng);
            e.setNumber("sides", static_cast<double>(d.sides));
            e.setNumber("additive", d.additive ? 1.0 : 0.0);
            e.setNumber("textured", d.textured ? 1.0 : 0.0);
            e.setNumber("num_inst", static_cast<double>(instances));
            e.setNumber("instance", static_cast<double>(inst));
            e.setNumber("thick", d.thickOutline ? 1.0 : 0.0);
            e.setNumber("r", d.r);
            e.setNumber("g", d.g);
            e.setNumber("b", d.b);
            e.setNumber("a", d.a);
            e.setNumber("r2", d.r2);
            e.setNumber("g2", d.g2);
            e.setNumber("b2", d.b2);
            e.setNumber("a2", d.a2);
            e.setNumber("border_r", d.borderR);
            e.setNumber("border_g", d.borderG);
            e.setNumber("border_b", d.borderB);
            e.setNumber("border_a", d.borderA);

            if (rt.script->has(Slot::Frame)) rt.script->run(Slot::Frame);

            const int sides = std::clamp(static_cast<int>(e.number("sides")), 3, 100);
            const double cxN = e.number("x") * 2.0 - 1.0;
            // Y-FLIP (S75): die Referenz rechnet `y*-2+1` (D3D-NDC, +1 = oben).
            // Unsere Feedback-Textur haelt das Bild aber KOPFUEBER — der
            // Warp-Mesh legt Gitterzeile 0 (im Original oben) bewusst auf NDC
            // -1, und `compositeToScreen` dreht beim Praesentieren zurueck.
            // Wer hier die Referenzformel woertlich uebernimmt, zeichnet die
            // Shape deshalb spiegelverkehrt in die Textur. Belegt an
            // `Dancing Hearts`: Herz und Knoten standen auf dem Kopf.
            const double cyN = e.number("y") * 2.0 - 1.0;
            const double rad = e.number("rad");
            const double ang = e.number("ang");
            const double texZoom = std::max(0.001, e.number("tex_zoom"));
            const double texAng = e.number("tex_ang");
            const bool textured = e.number("textured") > 0.5;
            const bool additive = e.number("additive") > 0.5;
            const bool thick = e.number("thick") > 0.5;
            const float cr = static_cast<float>(clampd(e.number("r"), 0.0, 1.0));
            const float cg = static_cast<float>(clampd(e.number("g"), 0.0, 1.0));
            const float cb = static_cast<float>(clampd(e.number("b"), 0.0, 1.0));
            const float ca = static_cast<float>(clampd(e.number("a"), 0.0, 1.0));
            const float er = static_cast<float>(clampd(e.number("r2"), 0.0, 1.0));
            const float eg = static_cast<float>(clampd(e.number("g2"), 0.0, 1.0));
            const float eb = static_cast<float>(clampd(e.number("b2"), 0.0, 1.0));
            const float ea = static_cast<float>(clampd(e.number("a2"), 0.0, 1.0));

            // Diagnose (S106): Skript gegen Zeichnen, dazu die bedeckte Flaeche
            // in Bildschirmen (NDC-Flaeche 4; je Instanz hoechstens einer)
            const qint64 measurementScript = measurementTimer.nsecsElapsed();
            g_shapeMeasurement.scriptMs += static_cast<double>(measurementScript - measurementStart) * 1e-6;
            g_shapeMeasurement.instances += 1;
            g_shapeMeasurement.radMax = std::max(g_shapeMeasurement.radMax, std::abs(rad));
            g_shapeMeasurement.area += std::min(
                1.0, 0.5 * sides * std::sin(6.283185307 / sides) * rad * rad * m_aspectY / 4.0);

            // Der Rand entscheidet mit, ob die Instanz gesammelt werden darf —
            // deshalb hier gelesen und nicht erst nach dem Zeichnen der Flaeche.
            const float borderAlpha =
                static_cast<float>(clampd(e.number("border_a"), 0.0, 1.0));
            const bool withBorder = borderAlpha > 0.001f;
            const bool batchable = !textured && !withBorder;

            // triangle fan: center (rgba) -> ring (r2g2b2a2); ring angle base +45°
            fan.clear();  // textured: pos2+uv2+col4; untextured: pos2+col4
            const int stride = textured ? 8 : 6;
            fan.reserve(static_cast<std::size_t>((sides + 2) * stride));
            const auto pushVert = [&](double px, double py, double tu, double tv, float r,
                                      float g, float b, float a) {
                fan.push_back(static_cast<float>(px));
                fan.push_back(static_cast<float>(py));
                if (textured)
                {
                    fan.push_back(static_cast<float>(tu));
                    fan.push_back(static_cast<float>(1.0 - tv));  // D3D v -> GL v
                }
                fan.push_back(r);
                fan.push_back(g);
                fan.push_back(b);
                fan.push_back(a);
            };
            pushVert(cxN, cyN, 0.5, 0.5, cr, cg, cb, ca);
            ring.resize(static_cast<std::size_t>(sides + 1));
            for (int j = 0; j <= sides; ++j)
            {
                const double t = static_cast<double>(j % sides) / sides;
                const double theta = t * 6.283185307 + ang + 0.785398163;  // +pi/4
                const double px = cxN + rad * std::cos(theta) * m_aspectY;
                // Minus: dieselbe Y-Spiegelung wie bei cyN (s. o.) — sonst
                // waere nur der Mittelpunkt versetzt und der Ring gedreht.
                const double py = cyN - rad * std::sin(theta);
                ring[static_cast<std::size_t>(j)] = {px, py};
                const double tu =
                    0.5 + 0.5 * std::cos(t * 6.283185307 + texAng + 0.785398163) / texZoom *
                              m_aspectY;
                const double tv =
                    0.5 + 0.5 * std::sin(t * 6.283185307 + texAng + 0.785398163) / texZoom;
                pushVert(px, py, tu, tv, er, eg, eb, ea);
            }

            if (batchable)
            {
                // dieselben Dreiecke wie der Faecher, in derselben Reihenfolge:
                // (Mitte, Ring j, Ring j+1) — nur als Liste statt als Faecher
                if (!collection.empty() && batchAdditive != additive) drawBatch();
                batchAdditive = additive;
                const float* v = fan.data();
                for (int j = 0; j < sides; ++j)
                {
                    collection.insert(collection.end(), v, v + 6);
                    collection.insert(collection.end(), v + (1 + j) * 6, v + (3 + j) * 6);
                }
                g_shapeMeasurement.drawMs +=
                    static_cast<double>(measurementTimer.nsecsElapsed() - measurementScript) * 1e-6;
                continue;
            }

            // Textur oder Rand: einzeln zeichnen, und alles Gesammelte VORHER —
            // sonst aenderte sich, was was ueberdeckt
            drawBatch();
            f->glEnable(GL_BLEND);
            f->glBlendFunc(GL_SRC_ALPHA, additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);

            if (textured)
            {
                m_shapeProgram->bind();
                f->glActiveTexture(GL_TEXTURE0);
                f->glBindTexture(GL_TEXTURE_2D, m_feedback.previousTexture());
                // PORT: samples the PREVIOUS frame (original: current source
                // surface) — one frame older, visually equivalent in feedback
                f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                m_shapeProgram->setUniformValue("uTex", 0);
                m_shapeVao->bind();
                m_shapeVbo->bind();
                m_shapeVbo->allocate(fan.data(),
                                     static_cast<int>(fan.size() * sizeof(float)));
                f->glDrawArrays(GL_TRIANGLE_FAN, 0, sides + 2);
                m_shapeVbo->release();
                m_shapeVao->release();
                m_shapeProgram->release();
            }
            else
            {
                drawColorQuads(fan.data(), sides + 2, GL_TRIANGLE_FAN);
            }

            // border outline (line strip around the ring, thickOutline = 4x)
            if (withBorder)
            {
                // Farbe einmal je Instanz lesen, nicht je Eckpunkt (S106)
                const float borderR = static_cast<float>(clampd(e.number("border_r"), 0.0, 1.0));
                const float borderG = static_cast<float>(clampd(e.number("border_g"), 0.0, 1.0));
                const float borderB = static_cast<float>(clampd(e.number("border_b"), 0.0, 1.0));
                outline.assign(ring.size(), SuperscopePoint{});
                for (std::size_t j = 0; j < ring.size(); ++j)
                {
                    outline[j].x = static_cast<float>(ring[j].first);
                    outline[j].y = static_cast<float>(ring[j].second);
                    outline[j].r = borderR;
                    outline[j].g = borderG;
                    outline[j].b = borderB;
                    outline[j].a = borderAlpha;
                }
                lumi::render::ScopeRenderer::Params params;
                params.mode = SuperscopeRenderMode::Lines;
                const int its = thick ? 4 : 1;
                const float xInc = 2.0f / std::max(1, width());
                const float yInc = 2.0f / std::max(1, height());
                for (int it = 0; it < its; ++it)
                {
                    for (SuperscopePoint& pt : outline)
                    {
                        if (it == 1) pt.x += xInc;
                        if (it == 2) pt.y += yInc;
                        if (it == 3) pt.x -= xInc;
                    }
                    m_scope.draw(outline, params);
                }
            }
            f->glDisable(GL_BLEND);
            g_shapeMeasurement.drawMs +=
                static_cast<double>(measurementTimer.nsecsElapsed() - measurementScript) * 1e-6;
        }
    }
    drawBatch();
}

// =============================================================================================
// Custom waves (DrawCustomWaves port, milkdropfs.cpp:2496-2680)
// =============================================================================================

void MilkdropVisualizer::drawCustomWaves()
{
    if (m_waveRt.empty() || m_context == nullptr) return;
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    const int w = std::max(16, width());
    const int h = std::max(16, height());

    // PORT scale factors: reference waveform is +-128 (ours +-1) and its
    // spectrum magnitudes are unnormalised FFT sums (ours 0..~1) — both are
    // Sichttest calibration points.
    // Kalibrier-Runde 1 (Session 39, Presets m4/02+03): Wave 128 -> 192
    // (nach Aspect-Fix ~±0.16 statt ±0.25), Spektrum 32 -> 8 (Bass lief oben raus)
    constexpr double kWavePortScale = 192.0;
    constexpr double kSpecPortScale = 8.0;

    for (WaveRuntime& rt : m_waveRt)
    {
        const lumi::milkdrop::WaveState& d = rt.def;

        m_context->restoreFrameSnapshot();
        auto& e = rt.script->engine();
        pushCommonInputs(e);
        for (int k = 0; k < 8; ++k)
        {
            e.setNumber(("t" + std::to_string(k + 1)).c_str(),
                        rt.tInit[static_cast<std::size_t>(k)]);
        }
        e.setNumber("r", d.r);
        e.setNumber("g", d.g);
        e.setNumber("b", d.b);
        e.setNumber("a", d.a);
        e.setNumber("samples", static_cast<double>(d.samples));

        if (rt.script->has(Slot::Frame)) rt.script->run(Slot::Frame);

        const int maxSamples = d.spectrum ? 512 : kWaveSamples;
        const int sep = std::clamp(d.sep, 0, maxSamples - 2);
        int nSamples = std::clamp(static_cast<int>(e.number("samples")), 1, 512);
        nSamples = std::min(nSamples, maxSamples - sep);
        const bool dots = d.useDots;
        if (nSamples < 2 && !(dots && nSamples >= 1)) continue;

        const double frameR = e.number("r");
        const double frameG = e.number("g");
        const double frameB = e.number("b");
        const double frameA = e.number("a");

        // --- sample data (spec 1.4): source, sep shift, forward+backward IIR ---------
        // Audio wie MilkDrop 2 (S80): Faktoren des Originals (milkdropfs.cpp:2555)
        // auf eigenem FFT bzw. 8-bit-Wellenform — ohne die geschaetzten
        // Port-Faktoren aus S39
        const bool original = m_state.audioOriginal;
        const double mult = (d.spectrum ? 0.15 * (original ? 1.0 : kSpecPortScale)
                                        : 0.004 * (original ? 1.0 : kWavePortScale)) *
                            d.scaling * m_state.waveScale;
        const double mix1 = std::sqrt(clampd(d.smoothing, 0.0, 1.0) * 0.98);
        const double mix2 = 1.0 - mix1;

        std::array<std::array<double, 512>, 2> data{};
        const int specN0 = static_cast<int>(m_spectrumL.size());
        const int specN1 = static_cast<int>(m_spectrumR.size());
        const auto sourceSample = [&](int channel, int refIndex) -> double {
            if (original)
            {
                if (d.spectrum)
                    return m_milkAudio.spectrum(channel)[static_cast<std::size_t>(
                        std::clamp(refIndex, 0, 511))];
                // ausgerichtete Welle (nach AlignWaves), wie fWaveform im Original
                return m_milkAudio.waveform(channel)[static_cast<std::size_t>(
                    std::clamp(refIndex, 0, 575))];
            }
            if (d.spectrum)
            {
                const int n = (channel == 0) ? specN0 : specN1;
                if (n < 1) return 0.0;
                // PORT: Referenz-Spektrum deckt nur ~0..11 kHz ab, unseres
                // 0..22 kHz — auf die UNTERE Haelfte mappen, sonst zeigt die
                // rechte Bildhaelfte 11-22 kHz und der oberste Bin spikt
                // (Sichttest-Befund Session 39, Preset m4/03)
                const int idx = std::clamp(refIndex * (n / 2) / 512, 0, n - 1);
                const std::vector<float>& spec = (channel == 0) ? m_spectrumL : m_spectrumR;
                return spec[static_cast<std::size_t>(idx)];
            }
            const std::array<float, kWaveBuffer>& wave =
                (channel == 0) ? m_waveRawL : m_waveRawR;
            return wave[static_cast<std::size_t>(std::clamp(refIndex, 0, kWaveBuffer - 1))];
        };

        int j0 = 0;
        int j1 = 0;
        double step = 1.0;
        if (d.spectrum)
        {
            step = static_cast<double>(maxSamples - sep) / nSamples;
        }
        else
        {
            j0 = (maxSamples - nSamples) / 2 - sep / 2;
            j1 = (maxSamples - nSamples) / 2 + sep / 2;
        }
        data[0][0] = sourceSample(0, j0);
        data[1][0] = sourceSample(1, j1);
        for (int j = 1; j < nSamples; ++j)
        {
            data[0][static_cast<std::size_t>(j)] =
                sourceSample(0, static_cast<int>(j * step) + j0) * mix2 +
                data[0][static_cast<std::size_t>(j - 1)] * mix1;
            data[1][static_cast<std::size_t>(j)] =
                sourceSample(1, static_cast<int>(j * step) + j1) * mix2 +
                data[1][static_cast<std::size_t>(j - 1)] * mix1;
        }
        for (int j = nSamples - 2; j >= 0; --j)
        {
            data[0][static_cast<std::size_t>(j)] =
                data[0][static_cast<std::size_t>(j)] * mix2 +
                data[0][static_cast<std::size_t>(j + 1)] * mix1;
            data[1][static_cast<std::size_t>(j)] =
                data[1][static_cast<std::size_t>(j)] * mix2 +
                data[1][static_cast<std::size_t>(j + 1)] * mix1;
        }
        for (int j = 0; j < nSamples; ++j)
        {
            data[0][static_cast<std::size_t>(j)] *= mult;
            data[1][static_cast<std::size_t>(j)] *= mult;
        }

        // --- per_point loop (spec 1.5) --------------------------------------------------
        const bool hasPoint = rt.script->has(Slot::Point);
        const double jMult = (nSamples > 1) ? 1.0 / (nSamples - 1) : 0.0;
        std::vector<SuperscopePoint> pts(static_cast<std::size_t>(nSamples));
        for (int j = 0; j < nSamples; ++j)
        {
            const double value1 = data[0][static_cast<std::size_t>(j)];
            const double value2 = data[1][static_cast<std::size_t>(j)];
            double px = 0.5 + value1;
            double py = 0.5 + value2;
            double pr = frameR;
            double pg = frameG;
            double pb = frameB;
            double pa = frameA;
            if (hasPoint)
            {
                e.setNumber("sample", j * jMult);
                e.setNumber("value1", value1);
                e.setNumber("value2", value2);
                e.setNumber("x", px);
                e.setNumber("y", py);
                e.setNumber("r", pr);
                e.setNumber("g", pg);
                e.setNumber("b", pb);
                e.setNumber("a", pa);
                rt.script->run(Slot::Point);
                px = e.number("x");
                py = e.number("y");
                pr = e.number("r");
                pg = e.number("g");
                pb = e.number("b");
                pa = e.number("a");
            }
            SuperscopePoint& pt = pts[static_cast<std::size_t>(j)];
            // Seitenverhaeltnis (S81, PresetState::aspektOriginal): das Original
            // streckt um 1/aspect (milkdropfs.cpp:2612, m_fInvAspectX/Y) — sein
            // Puffer ist fenstergross wie unserer, bei 4:3 wandert y = 0.1 also
            // unter den Rand. Die Streckung, die der Sichttest S39 als Fehler
            // sah (1.73x bei 16:9), IST das Original. „Bisher" = Skript-x/y als
            // Bildschirm-Anteile 0..1 (Stand S39–S80).
            const double sx = m_state.aspectOriginal ? 1.0 / m_aspectX : 1.0;
            const double sy = m_state.aspectOriginal ? 1.0 / m_aspectY : 1.0;
            pt.x = static_cast<float>((px * 2.0 - 1.0) * sx);
            pt.y = static_cast<float>((py * 2.0 - 1.0) * sy);  // Y-FLIP S75, s. cyN
            pt.r = static_cast<float>(clampd(pr, 0.0, 1.0));
            pt.g = static_cast<float>(clampd(pg, 0.0, 1.0));
            pt.b = static_cast<float>(clampd(pb, 0.0, 1.0));
            // PORT: clamp statt Original-Byte-Wrap (&0xFF) — Wrap waere ein Artefakt
            pt.a = static_cast<float>(clampd(pa, 0.0, 1.0));
        }

        // one smoothing pass unless dots (same coefficients as the basic wave)
        std::vector<SuperscopePoint> drawPts;
        if (!dots && pts.size() >= 2)
        {
            drawPts.reserve(pts.size() * 2);
            smoothWaveSegment(pts, 0, static_cast<int>(pts.size()), drawPts);
        }
        else
        {
            drawPts = pts;
        }

        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_SRC_ALPHA, d.additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        lumi::render::ScopeRenderer::Params params;
        params.mode = dots ? SuperscopeRenderMode::Dots : SuperscopeRenderMode::Lines;
        params.dotSize =
            static_cast<float>((w >= 1024 ? 2 : 1) + (d.drawThick ? 1 : 0));
        const int its = (d.drawThick && !dots) ? 4 : 1;
        const float xInc = 2.0f / w;
        const float yInc = 2.0f / h;
        for (int it = 0; it < its; ++it)
        {
            for (SuperscopePoint& pt : drawPts)
            {
                if (it == 1) pt.x += xInc;
                if (it == 2) pt.y += yInc;
                if (it == 3) pt.x -= xInc;
            }
            m_scope.draw(drawPts, params);
        }
        f->glDisable(GL_BLEND);
    }
}

// =============================================================================================
// Basic waveform (DrawWave port, milkdropfs.cpp:2682-3298)
// =============================================================================================

void MilkdropVisualizer::drawBasicWave(const FrameVars& fv)
{
    const int w = std::max(16, width());
    const int h = std::max(16, height());
    const float* fL = m_waveL.data();
    const float* fR = m_waveR.data();

    // colour (clamped; wave_brighten normalises to full brightness)
    double cr = clampd(fv.waveR, 0.0, 1.0);
    double cg = clampd(fv.waveG, 0.0, 1.0);
    double cb = clampd(fv.waveB, 0.0, 1.0);
    if (fv.waveBrighten)
    {
        const double maxc = std::max(cr, std::max(cg, cb));
        if (maxc > 0.01)
        {
            cr /= maxc;
            cg /= maxc;
            cb /= maxc;
        }
    }

    const double wavePosX = fv.waveX * 2.0 - 1.0;
    const double wavePosY = fv.waveY * 2.0 - 1.0;
    const int mode = ((fv.waveMode % 8) + 8) % 8;

    // fWaveParam2 folding (modes 0/1/4, :2786-2794)
    double waveParam2 = fv.waveMystery;
    if ((mode == 0 || mode == 1 || mode == 4) &&
        (waveParam2 < -1.0 || waveParam2 > 1.0))
    {
        double p = waveParam2 * 0.5 + 0.5;
        p -= std::floor(p);
        p = std::fabs(p);
        waveParam2 = p * 2.0 - 1.0;
    }

    double alpha = fv.waveA;
    const auto modAlphaByVolume = [&]() {
        if (m_state.modWaveAlphaByVolume)
        {
            const double vol =
                (m_loudness.bass() + m_loudness.mid() + m_loudness.treb()) * 0.333;
            const double den = m_state.modWaveAlphaEnd - m_state.modWaveAlphaStart;
            alpha *= (vol - m_state.modWaveAlphaStart) / ((std::fabs(den) < 1e-9) ? 1e-9 : den);
        }
        alpha = clampd(alpha, 0.0, 1.0);
    };

    std::vector<SuperscopePoint> pts;
    int nBreak = -1;

    switch (mode)
    {
        case 0:  // circular wave
        {
            const int nVerts = kWaveSamples / 2;
            const int off = (kWaveSamples - nVerts) / 2;
            const double inv = 1.0 / (nVerts - 1);
            modAlphaByVolume();
            pts.resize(static_cast<std::size_t>(nVerts));
            for (int i = 0; i < nVerts; ++i)
            {
                double rad = 0.5 + 0.4 * fR[i + off] + waveParam2;
                const double ang = i * inv * 6.28 + m_time * 0.2;
                if (i < nVerts / 10)
                {
                    double mix = i / (nVerts * 0.1);
                    mix = 0.5 - 0.5 * std::cos(mix * 3.1416);
                    const double rad2 = 0.5 + 0.4 * fR[i + nVerts + off] + waveParam2;
                    rad = rad2 * (1.0 - mix) + rad * mix;
                }
                pts[static_cast<std::size_t>(i)].x =
                    static_cast<float>(rad * std::cos(ang) * m_aspectY + wavePosX);
                pts[static_cast<std::size_t>(i)].y =
                    static_cast<float>(rad * std::sin(ang) * m_aspectX + wavePosY);
            }
            pts.push_back(pts.front());  // close the circle (non-blending path)
            break;
        }
        case 1:  // x-y osc that goes around in a spiral, in time
        {
            alpha *= 1.25;
            modAlphaByVolume();
            const int nVerts = kWaveSamples / 2;
            pts.resize(static_cast<std::size_t>(nVerts));
            for (int i = 0; i < nVerts; ++i)
            {
                const double rad = 0.53 + 0.43 * fR[i] + waveParam2;
                const double ang = fL[i + 32] * 1.57 + m_time * 2.3;
                pts[static_cast<std::size_t>(i)].x =
                    static_cast<float>(rad * std::cos(ang) * m_aspectY + wavePosX);
                pts[static_cast<std::size_t>(i)].y =
                    static_cast<float>(rad * std::sin(ang) * m_aspectX + wavePosY);
            }
            break;
        }
        case 2:  // centered spiro (alpha constant)
        case 3:  // centered spiro (alpha tied to volume)
        {
            if (mode == 2)
            {
                alpha *= sizeBucketAlpha(w, 0.07, 0.09, 0.11, 0.13);
            }
            else
            {
                alpha = sizeBucketAlpha(w, 0.075, 0.150, 0.220, 0.330);
                alpha *= 1.3;
                alpha *= m_loudness.treb() * m_loudness.treb();
            }
            modAlphaByVolume();
            pts.resize(static_cast<std::size_t>(kWaveSamples));
            for (int i = 0; i < kWaveSamples; ++i)
            {
                pts[static_cast<std::size_t>(i)].x =
                    static_cast<float>(fR[i] * m_aspectY + wavePosX);
                pts[static_cast<std::size_t>(i)].y =
                    static_cast<float>(fL[i + 32] * m_aspectX + wavePosY);
            }
            break;
        }
        case 4:  // horizontal "script", left channel
        {
            modAlphaByVolume();
            const int nVerts = std::min(kWaveSamples, w / 3);
            const int off = (kWaveSamples - nVerts) / 2;
            const double w1 = 0.45 + 0.5 * (waveParam2 * 0.5 + 0.5);
            const double w2 = 1.0 - w1;
            const double inv = 1.0 / nVerts;
            pts.resize(static_cast<std::size_t>(nVerts));
            for (int i = 0; i < nVerts; ++i)
            {
                double x = -1.0 + 2.0 * (i * inv) + wavePosX;
                double y = fL[i + off] * 0.47 + wavePosY;
                x += fR[i + 25 + off] * 0.44;
                if (i > 1)
                {
                    x = x * w2 + w1 * (pts[static_cast<std::size_t>(i - 1)].x * 2.0 -
                                       pts[static_cast<std::size_t>(i - 2)].x);
                    y = y * w2 + w1 * (pts[static_cast<std::size_t>(i - 1)].y * 2.0 -
                                       pts[static_cast<std::size_t>(i - 2)].y);
                }
                pts[static_cast<std::size_t>(i)].x = static_cast<float>(x);
                pts[static_cast<std::size_t>(i)].y = static_cast<float>(y);
            }
            break;
        }
        case 5:  // explosive complex thing, rotating
        {
            alpha *= sizeBucketAlpha(w, 0.07, 0.09, 0.11, 0.13);
            modAlphaByVolume();
            const double cs = std::cos(m_time * 0.3);
            const double sn = std::sin(m_time * 0.3);
            pts.resize(static_cast<std::size_t>(kWaveSamples));
            for (int i = 0; i < kWaveSamples; ++i)
            {
                const double x0 = fR[i] * fL[i + 32] + fL[i] * fR[i + 32];
                const double y0 = fR[i] * fR[i] - fL[i + 32] * fL[i + 32];
                pts[static_cast<std::size_t>(i)].x =
                    static_cast<float>((x0 * cs - y0 * sn) * m_aspectY + wavePosX);
                pts[static_cast<std::size_t>(i)].y =
                    static_cast<float>((x0 * sn + y0 * cs) * m_aspectX + wavePosY);
            }
            break;
        }
        default:  // 6 / 7: angle-adjustable line(s)
        {
            modAlphaByVolume();
            int nVerts = std::min(kWaveSamples / 2, w / 3);
            const int off = (kWaveSamples - nVerts) / 2;
            const double ang = 1.57 * waveParam2;
            double dxDir = std::cos(ang);
            double dyDir = std::sin(ang);
            float ex0 = static_cast<float>(wavePosX * std::cos(ang + 1.57) - dxDir * 3.0);
            float ey0 = static_cast<float>(wavePosX * std::sin(ang + 1.57) - dyDir * 3.0);
            float ex1 = static_cast<float>(wavePosX * std::cos(ang + 1.57) + dxDir * 3.0);
            float ey1 = static_cast<float>(wavePosX * std::sin(ang + 1.57) + dyDir * 3.0);
            clipEdgeToRect(ex0, ey0, ex1, ey1);
            const double stepX = (ex1 - ex0) / nVerts;
            const double stepY = (ey1 - ey0) / nVerts;
            const double ang2 = std::atan2(stepY, stepX);
            const double perpX = std::cos(ang2 + 1.57);
            const double perpY = std::sin(ang2 + 1.57);

            if (mode == 6)
            {
                pts.resize(static_cast<std::size_t>(nVerts));
                for (int i = 0; i < nVerts; ++i)
                {
                    pts[static_cast<std::size_t>(i)].x = static_cast<float>(
                        ex0 + stepX * i + perpX * 0.25 * fL[i + off]);
                    pts[static_cast<std::size_t>(i)].y = static_cast<float>(
                        ey0 + stepY * i + perpY * 0.25 * fL[i + off]);
                }
            }
            else  // mode 7: two lines (stereo) with separation
            {
                const double sep = std::pow(wavePosY * 0.5 + 0.5, 2.0);
                pts.resize(static_cast<std::size_t>(nVerts) * 2);
                for (int i = 0; i < nVerts; ++i)
                {
                    pts[static_cast<std::size_t>(i)].x = static_cast<float>(
                        ex0 + stepX * i + perpX * (0.25 * fL[i + off] + sep));
                    pts[static_cast<std::size_t>(i)].y = static_cast<float>(
                        ey0 + stepY * i + perpY * (0.25 * fL[i + off] + sep));
                    pts[static_cast<std::size_t>(i + nVerts)].x = static_cast<float>(
                        ex0 + stepX * i + perpX * (0.25 * fR[i + off] - sep));
                    pts[static_cast<std::size_t>(i + nVerts)].y = static_cast<float>(
                        ey0 + stepY * i + perpY * (0.25 * fR[i + off] - sep));
                }
                nBreak = nVerts;
            }
            break;
        }
    }

    // Y-FLIP (S75) — EINE Stelle fuer ALLE Wellenform-Modi, nach dem
    // Modus-Block und vor dem Glaetten. Die Modi rechnen woertlich wie die
    // Referenz (D3D-NDC, +1 = oben); unsere Feedback-Textur haelt das Bild
    // aber kopfueber (der Warp-Mesh legt Gitterzeile 0 auf NDC -1,
    // `compositeToScreen` dreht beim Praesentieren zurueck). Hier zu spiegeln
    // statt in jedem Modus haelt die Formeln oben deckungsgleich zum Original
    // — und `wavePosY` bleibt unangetastet, weil Modus 7 es NICHT additiv,
    // sondern in der Stereo-Trennung `sep = (wavePosY*0.5+0.5)^2` benutzt.
    for (auto& p : pts) p.y = -p.y;

    if (alpha < 0.004 || pts.size() < 2) return;

    // one smoothing pass (SmoothWave), segment-aware
    std::vector<SuperscopePoint> smoothed;
    smoothed.reserve(pts.size() * 2);
    if (nBreak < 0)
    {
        smoothWaveSegment(pts, 0, static_cast<int>(pts.size()), smoothed);
    }
    else
    {
        smoothWaveSegment(pts, 0, nBreak, smoothed);
        // Harter Trenner zwischen Stereo-Linie A und B: breakStrip — ein
        // skip-Punkt bliebe seit S58 Anker und zoege eine Geisterlinie aus
        // der Bildmitte zum ersten Sample von Linie B (Befund S64)
        SuperscopePoint separator;
        separator.skip = true;
        separator.breakStrip = true;
        smoothed.push_back(separator);
        smoothWaveSegment(pts, nBreak, static_cast<int>(pts.size()) - nBreak, smoothed);
    }

    for (SuperscopePoint& pt : smoothed)
    {
        pt.r = static_cast<float>(cr);
        pt.g = static_cast<float>(cg);
        pt.b = static_cast<float>(cb);
        pt.a = static_cast<float>(alpha);
    }

    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, fv.waveAdditive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);

    lumi::render::ScopeRenderer::Params params;
    params.mode = fv.waveDots ? SuperscopeRenderMode::Dots : SuperscopeRenderMode::Lines;
    params.dotSize = 1.0f;

    // thick/dots: 4 draws shifted by one texel (:3254-3294)
    const int drawIts = ((fv.waveThick || fv.waveDots) && w >= 512) ? 4 : 1;
    const float xInc = 2.0f / w;
    const float yInc = 2.0f / h;
    for (int it = 0; it < drawIts; ++it)
    {
        for (SuperscopePoint& pt : smoothed)
        {
            if (it == 1) pt.x += xInc;
            if (it == 2) pt.y += yInc;
            if (it == 3) pt.x -= xInc;
        }
        m_scope.draw(smoothed, params);
    }

    f->glDisable(GL_BLEND);
}

// =============================================================================================
// Borders + darken center (DrawSprites port, milkdropfs.cpp:3300-3405)
// =============================================================================================

void MilkdropVisualizer::drawColorQuads(const float* vertexData, int vertexCount,
                                        unsigned int glMode)
{
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    m_colorProgram->bind();
    m_quadVao->bind();
    m_quadVbo->bind();
    m_quadVbo->allocate(vertexData, vertexCount * 6 * static_cast<int>(sizeof(float)));
    f->glDrawArrays(static_cast<GLenum>(glMode), 0, vertexCount);
    m_quadVbo->release();
    m_quadVao->release();
    m_colorProgram->release();
}

void MilkdropVisualizer::drawBorders(const FrameVars& fv)
{
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();

    const auto ring = [&](double outerRad, double innerRad, double r, double g, double b,
                          double a) {
        if (a <= 0.001) return;
        const float o = static_cast<float>(outerRad);
        const float in = static_cast<float>(innerRad);
        const float cr = static_cast<float>(r);
        const float cg = static_cast<float>(g);
        const float cb = static_cast<float>(b);
        const float ca = static_cast<float>(a);
        // four rectangles (top/bottom strips full width, left/right between)
        const float quads[4][4] = {
            {-o, in, o, o},    // top
            {-o, -o, o, -in},  // bottom
            {-o, -in, -in, in},
            {in, -in, o, in},
        };
        std::vector<float> data;
        data.reserve(4 * 6 * 6);
        for (const auto& q : quads)
        {
            const float x0 = q[0];
            const float y0 = q[1];
            const float x1 = q[2];
            const float y1 = q[3];
            const float corners[6][2] = {{x0, y0}, {x1, y0}, {x0, y1},
                                         {x1, y0}, {x1, y1}, {x0, y1}};
            for (const auto& c : corners)
            {
                data.insert(data.end(), {c[0], c[1], cr, cg, cb, ca});
            }
        }
        drawColorQuads(data.data(), static_cast<int>(data.size() / 6), GL_TRIANGLES);
    };

    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    ring(1.0, 1.0 - fv.obSize, fv.obR, fv.obG, fv.obB, fv.obA);
    ring(1.0 - fv.obSize, 1.0 - fv.obSize - fv.ibSize, fv.ibR, fv.ibG, fv.ibB, fv.ibA);
    f->glDisable(GL_BLEND);
}

void MilkdropVisualizer::drawDarkenCenter()
{
    // small alpha-gradient diamond in the middle (:3310-3347)
    constexpr float kHalfSize = 0.05f;
    const float ax = kHalfSize * static_cast<float>(m_aspectY);
    const float centerAlpha = 3.0f / 32.0f;
    const float fan[4][2] = {{0.0f, -kHalfSize}, {ax, 0.0f}, {0.0f, kHalfSize}, {-ax, 0.0f}};
    std::vector<float> data;
    for (int tri = 0; tri < 4; ++tri)
    {
        const float(&p1)[2] = fan[tri];
        const float(&p2)[2] = fan[(tri + 1) % 4];
        data.insert(data.end(), {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, centerAlpha});
        data.insert(data.end(), {p1[0], p1[1], 0.0f, 0.0f, 0.0f, 0.0f});
        data.insert(data.end(), {p2[0], p2[1], 0.0f, 0.0f, 0.0f, 0.0f});
    }
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    drawColorQuads(data.data(), static_cast<int>(data.size() / 6), GL_TRIANGLES);
    f->glDisable(GL_BLEND);
}

// =============================================================================================
// MD1 composite (ShowToUser_NoShaders port, milkdropfs.cpp:3967-4287)
// =============================================================================================

void MilkdropVisualizer::compositeToScreen(const FrameVars& fv)
{
    QOpenGLContext* ctx = QOpenGLContext::currentContext();
    QOpenGLFunctions* f = ctx->functions();

    // Ziel = das beim Frame-Start gebundene FBO (Standalone: Qt-Default-FBO,
    // Meganode: Chain-Buffer des MultiEffect-Hosts) — N1, Entscheid E1
    f->glBindFramebuffer(GL_FRAMEBUFFER, m_targetFbo);
    f->glViewport(0, 0, std::max(1, width()), std::max(1, height()));

    // Stufe C1: transpilierter Comp-Shader ersetzt den gesamten MD1-Composite
    if (m_compCustomProgram != nullptr)
    {
        if (m_traceCompDrawRev != m_customRev)
        {
            m_traceCompDrawRev = m_customRev;
            trace::log(QStringLiteral("compositeToScreen: CUSTOM-Branch aktiv (rev=%1)")
                           .arg(m_customRev));
        }
        f->glDisable(GL_BLEND);
        m_compCustomProgram->bind();
        feedCustomUniforms(*m_compCustomProgram, fv, m_feedback.currentTexture(),
                           m_state.compYOriginal);
        // fShader-Farbwash: Roh-Eckfarben wie die comp-Grid-Diffuse der
        // Referenz (der Shader-Text mischt seinen fShader-Anteil selbst)
        {
            float hue[4][3];
            computeHueCorners(m_time, m_hueRandStart, 1.0f, hue);
            const auto hv = [&](int i) {
                return QVector3D(hue[i][0], hue[i][1], hue[i][2]);
            };
            m_compCustomProgram->setUniformValue("_hue0", hv(0));
            m_compCustomProgram->setUniformValue("_hue1", hv(1));
            m_compCustomProgram->setUniformValue("_hue2", hv(2));
            m_compCustomProgram->setUniformValue("_hue3", hv(3));
        }
        // Praesentations-Quad wie der MD1-Basis-Layer — INKLUSIVE des einen
        // vertikalen Flips (Kopfkommentar: "the single vertical flip happens
        // in the composite pass"). Der MD1-Zweig unten setzt ihn ueber
        // `vRef = (py < 0) ? hi : lo`; dieser Zweig hatte ihn NICHT, und damit
        // sah jeder Custom-Comp-Shader `uv.y` verkehrt herum:
        // Referenz (D3D) hat uv.y = 0 OBEN, wir hatten 0 unten.
        //
        // Belegt S75 mit einer Sonde (`ret = float3(uv.y,0,0)`), Rotwert
        // oben/unten: Referenz 0,125/0,875 gegen LumiViz 0,875/0,125 — exakt
        // gespiegelt. Sichtbar wurde es an `Dancing Hearts`, dessen Herz bei
        // uns auf dem Kopf stand (Befund Patrik).
        const float quad[6][4] = {{-1.0f, -1.0f, 0.0f, 1.0f}, {1.0f, -1.0f, 1.0f, 1.0f},
                                  {-1.0f, 1.0f, 0.0f, 0.0f},  {1.0f, -1.0f, 1.0f, 1.0f},
                                  {1.0f, 1.0f, 1.0f, 0.0f},   {-1.0f, 1.0f, 0.0f, 0.0f}};
        m_meshVao->bind();
        m_meshVbo->bind();
        m_meshVbo->allocate(quad, sizeof(quad));
        f->glDrawArrays(GL_TRIANGLES, 0, 6);
        m_meshVbo->release();
        m_meshVao->release();
        m_compCustomProgram->release();
        return;
    }

    m_textureProgram->bind();
    f->glActiveTexture(GL_TEXTURE0);
    f->glBindTexture(GL_TEXTURE_2D, m_feedback.currentTexture());
    const GLint wrapMode = fv.wrap ? GL_REPEAT : GL_CLAMP_TO_EDGE;
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapMode);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapMode);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    f->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_textureProgram->setUniformValue("uTex", 0);

    // fullscreen quad with per-layer UVs; the SINGLE vertical flip lives in vGl
    const auto drawLayer = [&](double zoomAmount, bool echoFlips, int orient, double colorMul) {
        const double lo = 0.5 - 0.5 / zoomAmount;
        const double hi = 0.5 + 0.5 / zoomAmount;
        float quad[6][4];
        const float pos[6][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f},
                                 {1.0f, -1.0f},  {1.0f, 1.0f}, {-1.0f, 1.0f}};
        for (int i = 0; i < 6; ++i)
        {
            const double px = pos[i][0];
            const double py = pos[i][1];
            double u = (px < 0.0) ? lo : hi;
            double vRef = (py < 0.0) ? hi : lo;  // presentation flip (math space -> screen)
            if (echoFlips)
            {
                if ((orient & 1) != 0) u = 1.0 - u;
                if (orient >= 2) vRef = 1.0 - vRef;
            }
            quad[i][0] = pos[i][0];
            quad[i][1] = pos[i][1];
            quad[i][2] = static_cast<float>(u);
            quad[i][3] = static_cast<float>(1.0 - vRef);  // D3D v -> GL v
        }
        m_textureProgram->setUniformValue(
            "uColor", QVector4D(static_cast<float>(colorMul), static_cast<float>(colorMul),
                                static_cast<float>(colorMul), 1.0f));
        m_meshVao->bind();
        m_meshVbo->bind();
        m_meshVbo->allocate(quad, sizeof(quad));
        f->glDrawArrays(GL_TRIANGLES, 0, 6);
        m_meshVbo->release();
        m_meshVao->release();
    };

    f->glDisable(GL_BLEND);

    // stage B (M5): recognized comp shaders render with their BAKED constants —
    // in MD2 the composite constants live in the shader text, so per_frame
    // animation of gamma/echo has no effect there; MD1 presets stay live
    const lumi::milk::ShaderInfo& ci = m_state.compInfo;
    const bool baked = ci.shaderClass == lumi::milk::ShaderClass::Md1Default ||
                       ci.shaderClass == lumi::milk::ShaderClass::Md1Plus;
    const double echoAlpha = baked ? ci.echoAlpha : fv.echoAlpha;
    const double echoZoom = baked ? ci.echoZoom : fv.echoZoom;
    const int echoOrient = baked ? ci.echoOrient : fv.echoOrient;
    const double gamma = baked ? ci.gain : fv.gamma;
    const bool brighten = baked ? ci.brighten : fv.brighten;
    const bool darken = baked ? ci.darken : fv.darken;
    const bool solarize = baked ? ci.solarize : fv.solarize;
    const bool invert = baked ? ci.invert : fv.invert;

    // fShader-Farbwash (hue_shader): live = Preset-Wert, baked = der im
    // Shader-Text eingebackene Anteil (GenCompPShaderText: ret *= (1-h)+h*hue).
    // amount 0 -> computeHueCorners liefert Weiss = neutral.
    {
        const double hueAmount = baked ? ci.hueMix : m_state.shader;
        float hue[4][3];
        computeHueCorners(m_time, m_hueRandStart,
                          static_cast<float>(std::clamp(hueAmount, 0.0, 1.0)),
                          hue);
        const auto hv = [&](int i) {
            return QVector3D(hue[i][0], hue[i][1], hue[i][2]);
        };
        m_textureProgram->setUniformValue("uHue0", hv(0));
        m_textureProgram->setUniformValue("uHue1", hv(1));
        m_textureProgram->setUniformValue("uHue2", hv(2));
        m_textureProgram->setUniformValue("uHue3", hv(3));
    }

    const bool echo = echoAlpha > 0.001;
    if (echo)
    {
        // two layers: base (1-alpha) + zoomed/flipped echo (alpha); gamma via redraws
        for (int layer = 0; layer < 2; ++layer)
        {
            const double zoomAmount = (layer == 0) ? 1.0 : echoZoom;
            const double mix = (layer == 1) ? echoAlpha : 1.0 - echoAlpha;
            drawLayer(zoomAmount, layer == 1, echoOrient % 4, mix);
            if (layer == 0)
            {
                f->glEnable(GL_BLEND);
                f->glBlendFunc(GL_ONE, GL_ONE);
            }
            const int nRedraws = static_cast<int>(gamma - 0.0001);
            for (int r = 0; r < nRedraws; ++r)
            {
                const double g = (r == nRedraws - 1)
                                     ? gamma - static_cast<int>(gamma - 0.0001)
                                     : 1.0;
                drawLayer(zoomAmount, layer == 1, echoOrient % 4, g * mix);
            }
        }
    }
    else
    {
        const int nPasses = static_cast<int>(gamma - 0.001) + 1;
        for (int pass = 0; pass < nPasses; ++pass)
        {
            const double g = (pass == nPasses - 1) ? gamma - pass : 1.0;
            drawLayer(1.0, false, 0, g);
            if (pass == 0)
            {
                f->glEnable(GL_BLEND);
                f->glBlendFunc(GL_ONE, GL_ONE);
            }
        }
    }
    // uHue neutralisieren — m_textureProgram wird auch ausserhalb des
    // Composite genutzt und Uniform-Werte persistieren im Programm
    {
        const QVector3D white(1.0f, 1.0f, 1.0f);
        m_textureProgram->setUniformValue("uHue0", white);
        m_textureProgram->setUniformValue("uHue1", white);
        m_textureProgram->setUniformValue("uHue2", white);
        m_textureProgram->setUniformValue("uHue3", white);
    }
    m_textureProgram->release();

    // stage B blur terms: coeff*GetBlurN added over the base (before the filters,
    // matching the generated statement order); GetBlurN un-biases the range
    // compression with (max-min)/min of THIS frame's safe ranges
    const int blurLevels = activeBlurLevels();
    if (blurLevels > 0 && m_blurTex[0] != 0)
    {
        const lumi::milkdrop::BlurRanges ranges = lumi::milkdrop::computeSafeBlurRanges(
            {static_cast<float>(fv.blurMin[0]), static_cast<float>(fv.blurMin[1]),
             static_cast<float>(fv.blurMin[2])},
            {static_cast<float>(fv.blurMax[0]), static_cast<float>(fv.blurMax[1]),
             static_cast<float>(fv.blurMax[2])});
        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_ONE, GL_ONE);
        m_blurLayerProgram->bind();
        m_blurLayerProgram->setUniformValue("uTex", 0);
        const float quad[6][4] = {{-1.0f, -1.0f, 0.0f, 0.0f}, {1.0f, -1.0f, 1.0f, 0.0f},
                                  {-1.0f, 1.0f, 0.0f, 1.0f},  {1.0f, -1.0f, 1.0f, 0.0f},
                                  {1.0f, 1.0f, 1.0f, 1.0f},   {-1.0f, 1.0f, 0.0f, 1.0f}};
        for (int n = 0; n < 3; ++n)
        {
            const auto idx = static_cast<std::size_t>(n);
            const double coeff = ci.blurAdd[idx];
            if (coeff <= 1e-9) continue;
            f->glActiveTexture(GL_TEXTURE0);
            f->glBindTexture(GL_TEXTURE_2D, m_blurTex[static_cast<std::size_t>(n * 2 + 1)]);
            m_blurLayerProgram->setUniformValue(
                "uScale", static_cast<float>(coeff * (ranges.max[idx] - ranges.min[idx])));
            m_blurLayerProgram->setUniformValue(
                "uBias", static_cast<float>(coeff * ranges.min[idx]));
            m_meshVao->bind();
            m_meshVbo->bind();
            m_meshVbo->allocate(quad, sizeof(quad));
            f->glDrawArrays(GL_TRIANGLES, 0, 6);
            m_meshVbo->release();
            m_meshVao->release();
        }
        m_blurLayerProgram->release();
    }

    // post filters: fullscreen white quads with destination-blend tricks (:4185-4283)
    const bool anyFilter = brighten || darken || solarize || invert;
    if (anyFilter)
    {
        std::vector<float> quad;
        const float pos[6][2] = {{-1.0f, -1.0f}, {1.0f, -1.0f}, {-1.0f, 1.0f},
                                 {1.0f, -1.0f},  {1.0f, 1.0f}, {-1.0f, 1.0f}};
        for (const auto& p : pos) quad.insert(quad.end(), {p[0], p[1], 1.0f, 1.0f, 1.0f, 1.0f});

        f->glEnable(GL_BLEND);
        const auto pass = [&](GLenum src, GLenum dst) {
            f->glBlendFunc(src, dst);
            drawColorQuads(quad.data(), 6, GL_TRIANGLES);
        };
        if (brighten)  // ~sqrt(colour): invert, square, invert
        {
            pass(GL_ONE_MINUS_DST_COLOR, GL_ZERO);
            pass(GL_ZERO, GL_DST_COLOR);
            pass(GL_ONE_MINUS_DST_COLOR, GL_ZERO);
        }
        if (darken) pass(GL_ZERO, GL_DST_COLOR);  // colour^2
        if (solarize)
        {
            pass(GL_ZERO, GL_ONE_MINUS_DST_COLOR);
            pass(GL_DST_COLOR, GL_ONE);
        }
        if (invert) pass(GL_ONE_MINUS_DST_COLOR, GL_ZERO);
    }
    f->glDisable(GL_BLEND);
}

// =============================================================================================
// Preset-Sprites (DrawUserSprites-Port, milkdropfs.cpp:3432-3777; MilkDrop2077-
// [SPRITEn]-Sektionen als Definitionsquelle statt milk_img.ini)
// =============================================================================================

void MilkdropVisualizer::drawUserSprites()
{
    if (m_spriteRt.empty() || m_spriteProgram == nullptr) return;
    ensureSpriteUploads();

    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    const int w = std::max(1, width());
    const int h = std::max(1, height());

    for (SpriteRuntime& rt : m_spriteRt)
    {
        if (rt.dead || !rt.def.enabled) continue;
        const auto texIt = m_spriteTexIds.find(rt.def.imageName);
        if (texIt == m_spriteTexIds.end()) continue;  // Bild fehlt → inaktiv
        const QImage& img = m_spriteImages[rt.def.imageName];

        auto& e = rt.script->engine();
        if (!rt.varsSeeded)
        {
            // Startwerte = Sprite*-Keys (2077-Format hat kein init_N — die
            // Keys ERSETZEN den Init-Code; Variablen persistieren danach)
            rt.varsSeeded = true;
            e.setNumber("x", rt.def.x);
            e.setNumber("y", rt.def.y);
            e.setNumber("sx", rt.def.sx);
            e.setNumber("sy", rt.def.sy);
            e.setNumber("rot", rt.def.rot);
            e.setNumber("flipx", 0.0);
            e.setNumber("flipy", 0.0);
            e.setNumber("repeatx", rt.def.repeatX);
            e.setNumber("repeaty", rt.def.repeatY);
            e.setNumber("blendmode", rt.def.blendMode);
            e.setNumber("r", 1.0);
            e.setNumber("g", 1.0);
            e.setNumber("b", 1.0);
            e.setNumber("a", rt.def.alpha);
            e.setNumber("done", 0.0);
            e.setNumber("burn", rt.def.burn);
        }
        pushCommonInputs(e);
        // sprite-lokale Zeit: Preset-Ladung = Start; PORT: SpriteSpeed skaliert
        // (2077 ohne Quell-Referenz — Annahme, Sichttest-Stellschraube)
        e.setNumber("time", m_time * rt.def.speed);
        e.setNumber("frame", static_cast<double>(m_frame));
        if (rt.script->has(Slot::Frame))
        {
            rt.script->run(Slot::Frame);
        }

        // Ausgaben mit den Referenz-Klemmen (milkdropfs.cpp:3542-3556)
        const double px = clampd(e.number("x") * 2.0 - 1.0, -1000.0, 1000.0);
        const double py = clampd(e.number("y") * 2.0 - 1.0, -1000.0, 1000.0);
        const double sx = clampd(e.number("sx"), -1000.0, 1000.0);
        const double sy = clampd(e.number("sy"), -1000.0, 1000.0);
        const double rot = e.number("rot");
        const int flipx = (e.number("flipx") == 0.0) ? 0 : 1;
        const int flipy = (e.number("flipy") == 0.0) ? 0 : 1;
        const double repeatx = clampd(e.number("repeatx"), 0.01, 100.0);
        const double repeaty = clampd(e.number("repeaty"), 0.01, 100.0);
        const int blendmode =
            std::clamp(static_cast<int>(e.number("blendmode")), 0, 4);
        const float r = static_cast<float>(clampd(e.number("r"), 0.0, 1.0));
        const float g = static_cast<float>(clampd(e.number("g"), 0.0, 1.0));
        const float b = static_cast<float>(clampd(e.number("b"), 0.0, 1.0));
        const float a = static_cast<float>(clampd(e.number("a"), 0.0, 1.0));
        const bool killSprite = e.number("done") != 0.0;
        const bool burnIn = e.number("burn") != 0.0;

        // --- Vertex-Mathe 1:1 im Referenzraum (y abwaerts), Negation am Ende ---
        double vx[4];
        double vy[4];
        vx[0 + flipx] = -sx;
        vx[1 - flipx] = sx;
        vx[2 + flipx] = -sx;
        vx[3 - flipx] = sx;
        vy[0 + flipy * 2] = -sy;
        vy[1 + flipy * 2] = -sy;
        vy[2 - flipy * 2] = sy;
        vy[3 - flipy * 2] = sy;

        // 1. Bild-Seitenverhaeltnis (nicht-quadratische Bilder)
        const double imgAspect =
            static_cast<double>(img.height()) / std::max(1, img.width());
        for (int k = 0; k < 4; ++k)
        {
            if (imgAspect < 1.0) vy[k] *= imgAspect;
            else vx[k] /= imgAspect;
        }
        // 2. Rotation
        {
            const double cr = std::cos(rot);
            const double sr = std::sin(rot);
            for (int k = 0; k < 4; ++k)
            {
                const double x2 = vx[k] * cr - vy[k] * sr;
                const double y2 = vx[k] * sr + vy[k] * cr;
                vx[k] = x2;
                vy[k] = y2;
            }
        }
        // 3. Translation + Bildschirm-Normierung (auf die Breite)
        const double scrAspect = static_cast<double>(w) / h;
        for (int k = 0; k < 4; ++k)
        {
            vx[k] += px;
            vy[k] += py;
            if (scrAspect > 1.0) vy[k] *= scrAspect;
            else vx[k] /= scrAspect;
        }
        // PORT: der 4:3-Burn-Aspekt der Referenz (Zeile 3609) entfaellt — unser
        // Feedback-Buffer ist fenstergross, nicht VS1-4:3.

        // UVs: ±0.5 um die Mitte, dann repeat (Referenz 3621-3640); v0 = oben
        float quad[4][4];
        const double baseU[4] = {-0.5, 0.5, -0.5, 0.5};
        const double baseV[4] = {-0.5, -0.5, 0.5, 0.5};
        for (int k = 0; k < 4; ++k)
        {
            quad[k][0] = static_cast<float>(vx[k]);
            quad[k][1] = static_cast<float>(-vy[k]);  // Referenzraum → GL-NDC
            quad[k][2] = static_cast<float>(baseU[k] * repeatx + 0.5);
            quad[k][3] = static_cast<float>(baseV[k] * repeaty + 0.5);
        }

        // --- Blend-Modus (Referenz-Tabelle 3642-3729) --------------------------------
        m_spriteProgram->bind();
        f->glActiveTexture(GL_TEXTURE0);
        f->glBindTexture(GL_TEXTURE_2D, texIt->second);
        m_spriteProgram->setUniformValue("uTex", 0);
        bool useTexAlpha = false;
        switch (blendmode)
        {
        case 1:  // decal
            f->glDisable(GL_BLEND);
            m_spriteProgram->setUniformValue("uColor", QVector4D(r * a, g * a, b * a, 1.0f));
            break;
        case 2:  // additiv
            f->glEnable(GL_BLEND);
            f->glBlendFunc(GL_ONE, GL_ONE);
            m_spriteProgram->setUniformValue("uColor", QVector4D(r * a, g * a, b * a, 1.0f));
            break;
        case 3:  // srccolor
            f->glEnable(GL_BLEND);
            f->glBlendFunc(GL_SRC_COLOR, GL_ONE_MINUS_SRC_COLOR);
            m_spriteProgram->setUniformValue("uColor", QVector4D(1.0f, 1.0f, 1.0f, 1.0f));
            break;
        case 4:  // colorkey (Textur-Alpha moduliert)
            useTexAlpha = true;
            [[fallthrough]];
        case 0:  // alpha-blend
        default:
            f->glEnable(GL_BLEND);
            f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            m_spriteProgram->setUniformValue("uColor", QVector4D(r, g, b, a));
            break;
        }
        m_spriteProgram->setUniformValue("uUseTexAlpha", useTexAlpha);

        m_meshVao->bind();
        m_meshVbo->bind();
        m_meshVbo->allocate(quad, sizeof(quad));

        if (burnIn)
        {
            // burn-in: zusaetzlich in den AKTUELLEN Feedback-Buffer — der
            // naechste Frame warpt das Sprite mit (Referenz: Render nach VS1)
            m_feedback.beginFrame();
            f->glViewport(0, 0, w, h);
            f->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            f->glBindFramebuffer(GL_FRAMEBUFFER, m_targetFbo);
            f->glViewport(0, 0, w, h);
        }
        f->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

        m_meshVbo->release();
        m_meshVao->release();
        m_spriteProgram->release();
        f->glDisable(GL_BLEND);

        if (killSprite)
        {
            rt.dead = true;
            trace::log(QStringLiteral("drawUserSprites: Sprite %1 beendet (done)")
                           .arg(rt.def.index));
        }
    }
}

void MilkdropVisualizer::drawDebugGrid()
{
    // Reference grid for calibration (Session 40, Patrik's request): drawn on
    // the screen AFTER the composite, so it never enters the feedback loop and
    // never distorts — content moves, the grid stands still. 8x6 divisions in
    // the 0..1 preset space + a brighter centre cross.
    QOpenGLFunctions* f = QOpenGLContext::currentContext()->functions();
    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    std::vector<float> lines;
    const auto addLine = [&lines](float x0, float y0, float x1, float y1, float a) {
        const float rgba[4] = {1.0f, 1.0f, 1.0f, a};
        lines.insert(lines.end(), {x0, y0, rgba[0], rgba[1], rgba[2], rgba[3]});
        lines.insert(lines.end(), {x1, y1, rgba[0], rgba[1], rgba[2], rgba[3]});
    };

    constexpr int kCols = 8;
    constexpr int kRows = 6;
    constexpr float kMinorAlpha = 0.18f;
    constexpr float kCenterAlpha = 0.45f;
    for (int i = 0; i <= kCols; ++i)
    {
        const float x = -1.0f + 2.0f * static_cast<float>(i) / kCols;
        addLine(x, -1.0f, x, 1.0f, (i * 2 == kCols) ? kCenterAlpha : kMinorAlpha);
    }
    for (int j = 0; j <= kRows; ++j)
    {
        const float y = -1.0f + 2.0f * static_cast<float>(j) / kRows;
        addLine(-1.0f, y, 1.0f, y, (j * 2 == kRows) ? kCenterAlpha : kMinorAlpha);
    }

    drawColorQuads(lines.data(), static_cast<int>(lines.size() / 6), GL_LINES);
    f->glDisable(GL_BLEND);
}

// =============================================================================================
// Parameters
// =============================================================================================

std::vector<ModuleParamDesc> MilkdropVisualizer::paramDescs() const
{
    std::vector<ModuleParamDesc> descs;

    ModuleParamDesc meshX;
    meshX.id = "render.meshX";
    meshX.displayName = "Mesh X";
    meshX.group = "Warp Mesh";
    meshX.tooltip = "Warp-Gitter horizontal (Original-Default 32; hoeher = feinerer Warp)";
    meshX.stage = PipelineStage::Render;
    meshX.type = ParamType::Int;
    meshX.defaultValue = kDefaultMeshX;
    meshX.minValue = 8.0f;
    meshX.maxValue = static_cast<float>(kMaxMeshX);
    meshX.step = 1.0f;
    meshX.order = 0;
    descs.push_back(meshX);

    ModuleParamDesc meshY;
    meshY.id = "render.meshY";
    meshY.displayName = "Mesh Y";
    meshY.group = "Warp Mesh";
    meshY.tooltip = "Warp-Gitter vertikal (Original-Default 24)";
    meshY.stage = PipelineStage::Render;
    meshY.type = ParamType::Int;
    meshY.defaultValue = kDefaultMeshY;
    meshY.minValue = 6.0f;
    meshY.maxValue = static_cast<float>(kMaxMeshY);
    meshY.step = 1.0f;
    meshY.order = 1;
    descs.push_back(meshY);

    ModuleParamDesc grid;
    grid.id = "render.debugGrid";
    grid.displayName = "Kalibrier-Raster";
    grid.group = "Debug";
    grid.tooltip = "Referenz-Raster (8x6 + Mittelkreuz) als Overlay ueber dem Bild — "
                   "fuer Sichttests/Kalibrierung; geht NICHT in den Feedback-Loop ein";
    grid.stage = PipelineStage::Render;
    grid.type = ParamType::Bool;
    grid.defaultValue = false;
    grid.order = 2;
    descs.push_back(grid);

    ModuleParamDesc mv;
    mv.id = "render.debugMv";
    mv.displayName = "Motion-Vector-Overlay";
    mv.group = "Debug";
    mv.tooltip = "Warp-Flussfeld (mv-Raster) erzwungen mit Alpha 1 als Overlay "
                 "ueber dem Bild — fuer Analyse; geht NICHT in den "
                 "Feedback-Loop ein";
    mv.stage = PipelineStage::Render;
    mv.type = ParamType::Bool;
    mv.defaultValue = false;
    mv.order = 3;
    descs.push_back(mv);

    return descs;
}

bool MilkdropVisualizer::getParam(const std::string& id, ParamValue& out) const
{
    if (id == "render.meshX")
    {
        out = m_meshX;
        return true;
    }
    if (id == "render.meshY")
    {
        out = m_meshY;
        return true;
    }
    if (id == "render.debugGrid")
    {
        out = m_debugGrid;
        return true;
    }
    if (id == "render.debugMv")
    {
        out = m_debugMv;
        return true;
    }
    return false;
}

bool MilkdropVisualizer::setParam(const std::string& id, const ParamValue& value)
{
    if (id == "render.debugGrid")
    {
        const bool* asBool = std::get_if<bool>(&value);
        if (asBool == nullptr) return false;
        m_debugGrid = *asBool;
        return true;
    }
    if (id == "render.debugMv")
    {
        const bool* asBool = std::get_if<bool>(&value);
        if (asBool == nullptr) return false;
        m_debugMv = *asBool;
        return true;
    }
    const int* asInt = std::get_if<int>(&value);
    if (asInt == nullptr) return false;
    if (id == "render.meshX")
    {
        m_meshX = std::clamp(*asInt, 8, kMaxMeshX);
        return true;
    }
    if (id == "render.meshY")
    {
        m_meshY = std::clamp(*asInt, 6, kMaxMeshY);
        return true;
    }
    return false;
}

void MilkdropVisualizer::resetToDefaults()
{
    m_meshX = kDefaultMeshX;
    m_meshY = kDefaultMeshY;
    m_debugGrid = false;
    m_debugMv = false;
}
