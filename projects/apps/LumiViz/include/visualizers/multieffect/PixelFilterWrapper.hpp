/**
 ****************************************************************************************
 * @file   PixelFilterWrapper.hpp
 * @brief  GLSL fragment wrapper for the pixel filter node (style filter strand,
 *         Offene_Punkte §7 — Session 70)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * The pixel filter node is the scriptable style filter module (decision Patrik
 * S70: ONE filter module + factory presets instead of 1–3 fixed modules): a
 * USER GLSL function runs per PIXEL in the fragment shader and recolors the
 * chain image — comic/rotoscoping ("Take On Me"), posterize, halftone,
 * CRT/VHS, Kuwahara … One node = ONE pass; sampling neighbors through `uTex`
 * is allowed (edge lines!), multipass looks go through the Shadertoy node.
 *
 * Contract of the user code: it defines
 *     vec4 color(vec2 uv, vec4 src)   // uv 0..1 (y up), src = source pixel
 * (`filter` is a RESERVED word in GLSL — finding S70, AMD rejects it;
 * German name following the force() pattern of the GPU particles)
 * and may read `texture(uTex, ...)` for neighbors as well as the uniforms uTime,
 * uDelta, uFrame, uResolution, bass, mid, treb, vol, beat. The prelude
 * ends with `#line 1` — GL compile errors carry the line numbers of the
 * user code (Shadertoy pattern). `uMixAmount` mixes the result against the original
 * in the epilogue (1 = replace).
 *
 * Contract boundary like mesh warp/ShadertoyWrapper: text → text, no GL,
 * no Qt — fully unit-testable. The vertex part is the shared
 * kQuadVertexShader of the host (varying `vTex`).
 ****************************************************************************************
 */

#pragma once

#include <string>

namespace lumi::pixelfilter {

/**
 * @brief Prelude before the user code (ends with `#line 1`)
 *
 * Own names carry the prefix `_lumi` (reserved space of the wrapper);
 * `vTex` is the varying of the shared quad vertex shader.
 */
[[nodiscard]] inline const char* fragmentPrelude()
{
    return R"(#version 330 core
in vec2 vTex;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;
uniform float uDelta;
uniform int uFrame;
uniform float bass;
uniform float mid;
uniform float treb;
uniform float vol;
uniform float beat;
uniform float uMixAmount;
out vec4 _lumiFrag;
#line 1
)";
}

/// Epilogue: main() calls color() — `#line 100000` = wrapper lines in the
/// driver log. uMixAmount mixes against the original (1 = replace);
/// alpha stays 1 (the chain surfaces are opaque).
[[nodiscard]] inline const char* fragmentEpilog()
{
    return R"(
#line 100000
void main()
{
    vec4 _lumiSrc = texture(uTex, vTex);
    vec4 _lumiErg = farbe(vTex, _lumiSrc);
    _lumiFrag = vec4(mix(_lumiSrc.rgb, _lumiErg.rgb,
                         clamp(uMixAmount, 0.0, 1.0)), 1.0);
}
)";
}

/// Complete fragment program from a color() source text (empty = identity)
[[nodiscard]] inline std::string wrapFragment(const std::string& userCode)
{
    std::string s = fragmentPrelude();
    if (userCode.empty())
    {
        s += "vec4 farbe(vec2 uv, vec4 src) { return src; }\n";
    }
    else
    {
        s += userCode;
        if (userCode.back() != '\n') s += '\n';
    }
    s += fragmentEpilog();
    return s;
}

/// Starter filter (visible from the first frame on, audio-reactive): a small
/// comic foretaste — color quantization whose number of steps breathes
/// with the bass, plus a Sobel edge line. The full Take On Me version is included as a
/// factory preset.
[[nodiscard]] inline const char* starterFilter()
{
    return R"(// Pixel-Filter: vec4 farbe(vec2 uv, vec4 src) liefert die neue Farbe.
// Nachbarn abtasten: texture(uTex, uv + ...) — z. B. fuer Kantenzuege.
// Uniforms: uTime, uDelta, uFrame, uResolution, bass, mid, treb, vol, beat
vec4 farbe(vec2 uv, vec4 src)
{
    vec2 px = 1.0 / uResolution;
    float stufen = 4.0 + 3.0 * bass;                 // Toene atmen mit dem Bass
    vec3 ton = floor(src.rgb * stufen + 0.5) / stufen;
    vec3 dx = texture(uTex, uv + vec2(px.x, 0.0)).rgb
            - texture(uTex, uv - vec2(px.x, 0.0)).rgb;
    vec3 dy = texture(uTex, uv + vec2(0.0, px.y)).rgb
            - texture(uTex, uv - vec2(0.0, px.y)).rgb;
    float kante = smoothstep(0.10, 0.30,
                             length(vec2(dot(dx, vec3(0.333)),
                                         dot(dy, vec3(0.333)))));
    return vec4(ton * (1.0 - 0.85 * kante), 1.0);
}
)";
}

} // namespace lumi::pixelfilter
