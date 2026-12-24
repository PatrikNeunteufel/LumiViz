/**
 ****************************************************************************************
 * @file   ShadertoyWrapper.hpp
 * @brief  GLSL-ES→GLSL-330 wrapper for the Shadertoy node (strand S, S1)
 *
 * @author LumiPulse Team
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * Embeds a shader in Shadertoy convention (`mainImage(out vec4, in vec2)`)
 * into a GLSL 330 core fragment program: prelude with the full
 * Shadertoy uniform set (iResolution, iTime, iTimeDelta, iFrame, iFrameRate,
 * iMouse, iDate, iSampleRate, iChannelTime[4], iChannelResolution[4],
 * iChannel0–3) PLUS the LumiViz audio uniforms (bass, mid, treb, vol, beat —
 * so that shaders that are not audio-reactive can be retrofitted too, plan §S2), then
 * `#line 1` (GL compile errors carry the LINE NUMBER OF THE USER CODE),
 * then the user code, then a main() with a blend epilogue (_lumiBlend:
 * 0 replace · 1 additive · 2 50/50 against _lumiPrev = current chain image).
 *
 * Contract boundary like EelTranspiler/HlslTranspiler: text → text, no GL,
 * no Qt — fully unit-testable. Desktop GLSL 3.30 accepts the usual
 * GLSL-ES leftovers (precision qualifiers) as no-ops; what the driver rejects
 * the host reports as a compile error with the user line (import report style).
 ****************************************************************************************
 */

#pragma once

#include <string>

namespace lumi::shadertoy {

/// Values of the wrapper's blend epilogue (uniform _lumiBlend)
enum class Blend
{
    Replace = 0,
    Additive = 1,
    Mix5050 = 2,
};

/**
 * @brief Prelude before the user code (ends with `#line 1`)
 *
 * Own names carry the prefix `_lumi` — they lie in the reserved space
 * of the wrapper and do not collide with usual Shadertoy code.
 */
[[nodiscard]] inline const char* fragmentPrelude()
{
    return R"(#version 330 core
uniform vec3 iResolution;
uniform float iTime;
uniform float iTimeDelta;
uniform int iFrame;
uniform float iFrameRate;
uniform vec4 iMouse;
uniform vec4 iDate;
uniform float iSampleRate;
uniform float iChannelTime[4];
uniform vec3 iChannelResolution[4];
uniform sampler2D iChannel0;
uniform sampler2D iChannel1;
uniform sampler2D iChannel2;
uniform sampler2D iChannel3;
uniform float bass;
uniform float mid;
uniform float treb;
uniform float vol;
uniform float beat;
uniform sampler2D _lumiPrev;
uniform int _lumiBlend;
out vec4 _lumiFrag;
#line 1
)";
}

/**
 * @brief Epilogue after the user code: main() calls mainImage and blends
 *
 * `#line 100000` marks wrapper lines unmistakably in driver logs
 * (an error there is a wrapper bug, not one of the user code).
 */
[[nodiscard]] inline const char* fragmentEpilog()
{
    return R"(
#line 100000
void main()
{
    vec4 _lumiColor = vec4(0.0);
    mainImage(_lumiColor, gl_FragCoord.xy);
    vec3 _lumiPrevRgb = texture(_lumiPrev, gl_FragCoord.xy / iResolution.xy).rgb;
    vec3 _lumiOut = (_lumiBlend == 1) ? clamp(_lumiPrevRgb + _lumiColor.rgb, 0.0, 1.0)
                  : (_lumiBlend == 2) ? 0.5 * (_lumiPrevRgb + _lumiColor.rgb)
                  : _lumiColor.rgb;
    _lumiFrag = vec4(_lumiOut, 1.0);
}
)";
}

/// Complete fragment program from a mainImage source text
[[nodiscard]] inline std::string wrapFragment(const std::string& userCode)
{
    std::string s = fragmentPrelude();
    s += userCode;
    if (!userCode.empty() && userCode.back() != '\n') s += '\n';
    s += fragmentEpilog();
    return s;
}

/**
 * @brief Epilogue of a BUFFER pass (S4): raw vec4, NO blend/clamp —
 *        buffers are state (RGBA32F, sign/alpha are preserved)
 */
[[nodiscard]] inline const char* bufferEpilog()
{
    return R"(
#line 100000
void main()
{
    vec4 _lumiColor = vec4(0.0);
    mainImage(_lumiColor, gl_FragCoord.xy);
    _lumiFrag = _lumiColor;
}
)";
}

/// Fragment program of a buffer pass (same prelude, raw epilogue)
[[nodiscard]] inline std::string wrapBufferFragment(const std::string& userCode)
{
    std::string s = fragmentPrelude();
    s += userCode;
    if (!userCode.empty() && userCode.back() != '\n') s += '\n';
    s += bufferEpilog();
    return s;
}

/**
 * @brief Own starter shader for new nodes (NOT Shadertoy content —
 *        license caveat plan §S3): audio-reactive color rings
 */
[[nodiscard]] inline const char* starterShader()
{
    return R"(// LumiViz-Starter: audioreaktive Ringe (bass/mid/treb als Uniforms,
// iChannel0 = 512x2-Audio: Zeile 0 Spektrum, Zeile 1 Waveform)
void mainImage(out vec4 fragColor, in vec2 fragCoord)
{
    vec2 uv = (2.0 * fragCoord - iResolution.xy) / iResolution.y;
    float d = length(uv);
    float wave = texture(iChannel0, vec2(fract(d), 0.75)).x - 0.5;
    float ring = smoothstep(0.06, 0.0, abs(d - 0.5 - 0.35 * bass - 0.4 * wave));
    vec3 col = ring * (0.5 + 0.5 * cos(iTime + d * 6.0 + vec3(0.0, 2.1, 4.2)));
    col += 0.15 * treb * (1.0 - d);
    fragColor = vec4(col, 1.0);
}
)";
}

} // namespace lumi::shadertoy
