/**
 ****************************************************************************************
 * @file   MeshWarpWrapper.hpp
 * @brief  GLSL vertex wrapper + grid creation for the mesh warp node
 *         (strand G1, Regelwerk_und_Neue_Module_Plan §G — Session 69)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * The mesh warp node is the GPU answer to the Movement class: instead of
 * per-pixel tables (CPU) a USER GLSL function computes per GRID VERTEX
 * in the vertex shader where the source image is sampled — stateless and parallel
 * (modern ruleset; legacy imports stay on the CPU, §7 note on GPU vertex modules).
 *
 * Contract of the user code: it defines
 *     vec2 warp(vec2 uv)   // uv 0..1 (y up), return value = SOURCE UV
 * and may read the uniforms uTime, uDelta, uFrame, uResolution as well as bass, mid,
 * treb, vol, beat. The prelude ends with `#line 1` — GL compile errors
 * carry the line numbers of the user code (Shadertoy pattern).
 *
 * Contract boundary like ShadertoyWrapper: text → text or pure number fields,
 * no GL, no Qt — fully unit-testable (including the grid creation).
 ****************************************************************************************
 */

#pragma once

#include <string>
#include <vector>

namespace lumi::meshwarp {

/// Grid limits (plan §G1: "free up to 256×192 — the GPU scales")
inline constexpr int kMinGrid = 2;
inline constexpr int kMaxGridX = 256;
inline constexpr int kMaxGridY = 192;

/**
 * @brief Prelude before the user code (ends with `#line 1`)
 *
 * Own names carry the prefix `_lumi` (reserved space of the wrapper).
 * `aPos` is the grid position 0..1; it is output unchanged as the screen
 * position — the user warp shifts the SAMPLING coordinate
 * (MilkDrop warp semantics: the grid stays, the source moves).
 */
[[nodiscard]] inline const char* vertexPrelude()
{
    return R"(#version 330 core
layout(location = 0) in vec2 _lumiPos;
out vec2 _lumiUv;
out vec2 _lumiScreenUv;
uniform vec2 uResolution;
uniform float uTime;
uniform float uDelta;
uniform int uFrame;
uniform float bass;
uniform float mid;
uniform float treb;
uniform float vol;
uniform float beat;
#line 1
)";
}

/// Epilogue: main() calls warp() — `#line 100000` = wrapper lines in the driver log
[[nodiscard]] inline const char* vertexEpilog()
{
    return R"(
#line 100000
void main()
{
    _lumiScreenUv = _lumiPos;
    _lumiUv = warp(_lumiPos);
    gl_Position = vec4(_lumiPos * 2.0 - 1.0, 0.0, 1.0);
}
)";
}

/// Complete vertex program from a warp() source text (empty = identity)
[[nodiscard]] inline std::string wrapVertex(const std::string& userCode)
{
    std::string s = vertexPrelude();
    if (userCode.empty())
    {
        s += "vec2 warp(vec2 uv) { return uv; }\n";
    }
    else
    {
        s += userCode;
        if (userCode.back() != '\n') s += '\n';
    }
    s += vertexEpilog();
    return s;
}

/**
 * @brief Fragment program: sample the source image at the warped UV.
 *
 * `uWrap` selects the edge handling in the SHADER (fract vs. clamp) — the
 * texture wrap states of the shared chain surface stay untouched.
 * `uMixAmount` mixes against the UNWARPED sampling (1 = replace) —
 * the same texture, a second coordinate, no second pass needed.
 */
[[nodiscard]] inline const char* fragmentShader()
{
    return R"(#version 330 core
in vec2 _lumiUv;
in vec2 _lumiScreenUv;
uniform sampler2D uTex;
uniform float uMixAmount;
uniform int uWrap;
out vec4 _lumiFrag;
void main()
{
    vec2 uv = (uWrap == 1) ? fract(_lumiUv) : clamp(_lumiUv, 0.0, 1.0);
    vec3 warped = texture(uTex, uv).rgb;
    vec3 quelle = texture(uTex, _lumiScreenUv).rgb;
    _lumiFrag = vec4(mix(quelle, warped, clamp(uMixAmount, 0.0, 1.0)), 1.0);
}
)";
}

/// Starter warp (visible from the first frame on, audio-reactive): bass swirl
/// around the image center + slight breathing. Like the Shadertoy starter deliberately
/// harmless — the zoom factor < 1 does not necessarily prevent feedback build-up,
/// but mixAmount/decay of the chain limit it.
[[nodiscard]] inline const char* starterWarp()
{
    return R"(// Mesh-Warp: vec2 warp(vec2 uv) liefert die QUELL-UV je Gitterpunkt.
// Uniforms: uTime, uDelta, uFrame, uResolution, bass, mid, treb, vol, beat
vec2 warp(vec2 uv)
{
    vec2 d = uv - 0.5;
    float winkel = 0.30 * sin(uTime * 0.4) + 1.2 * bass * exp(-6.0 * dot(d, d));
    float s = sin(winkel);
    float c = cos(winkel);
    float zoom = 1.0 + 0.03 * sin(uTime * 0.9) + 0.05 * treb;
    return 0.5 + mat2(c, -s, s, c) * d / zoom;
}
)";
}

/**
 * @brief Grid vertices (x, y ∈ 0..1), row by row — (gx+1)·(gy+1) points.
 * @param gx Quads in X (>= 1), @param gy Quads in Y (>= 1)
 */
[[nodiscard]] inline std::vector<float> buildGridVertices(int gx, int gy)
{
    std::vector<float> v;
    if (gx < 1 || gy < 1) return v;
    v.reserve(static_cast<std::size_t>(gx + 1) * static_cast<std::size_t>(gy + 1) * 2);
    for (int y = 0; y <= gy; ++y)
    {
        for (int x = 0; x <= gx; ++x)
        {
            v.push_back(static_cast<float>(x) / static_cast<float>(gx));
            v.push_back(static_cast<float>(y) / static_cast<float>(gy));
        }
    }
    return v;
}

/// Triangle indices for the vertex field above — 6 per quad, gx·gy quads.
[[nodiscard]] inline std::vector<unsigned int> buildGridIndices(int gx, int gy)
{
    std::vector<unsigned int> idx;
    if (gx < 1 || gy < 1) return idx;
    idx.reserve(static_cast<std::size_t>(gx) * static_cast<std::size_t>(gy) * 6);
    const auto at = [gx](int x, int y) {
        return static_cast<unsigned int>(y * (gx + 1) + x);
    };
    for (int y = 0; y < gy; ++y)
    {
        for (int x = 0; x < gx; ++x)
        {
            idx.push_back(at(x, y));
            idx.push_back(at(x + 1, y));
            idx.push_back(at(x, y + 1));
            idx.push_back(at(x + 1, y));
            idx.push_back(at(x + 1, y + 1));
            idx.push_back(at(x, y + 1));
        }
    }
    return idx;
}

} // namespace lumi::meshwarp
