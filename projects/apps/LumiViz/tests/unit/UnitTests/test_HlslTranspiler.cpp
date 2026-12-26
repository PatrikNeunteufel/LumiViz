/**
 ****************************************************************************************
 * @file   test_HlslTranspiler.cpp
 * @brief  Tests for the HLSL→GLSL transpiler (stage C1): expressions, swizzles,
 *         intrinsics, type promotions, if/ternary, global declarations,
 *         C3 limits (loops/tex3D/arrays) + corpus measurement over both packs
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "CorpusFolder.hpp"

#include <HlslTranspiler.hpp>
#include <MilkParser.hpp>

#include <filesystem>
#include <map>
#include <string>

using lumi::hlsl::HlslResult;
using lumi::hlsl::ShaderKind;
using lumi::hlsl::transpile;

namespace {

std::filesystem::path repoRoot()
{
    std::filesystem::path p(__FILE__);
    for (int i = 0; i < 7; ++i) p = p.parent_path();
    return p;
}

/// shader_body wrapper for compact fixtures
std::string body(const std::string& code)
{
    return "shader_body\n{\n" + code + "\n}\n";
}

[[nodiscard]] bool contains(const std::string& hay, const std::string& needle)
{
    return hay.find(needle) != std::string::npos;
}

} // namespace

// =============================================================================
// Basics
// =============================================================================

TEST_CASE("HlslTranspiler: basic assignment with tex2D -> texture")
{
    const HlslResult r = transpile(body("ret = tex2D(sampler_main, uv).xyz;"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "ret = texture(sampler_main, uv).xyz;"));
}

TEST_CASE("HlslTranspiler: scalar->vector promotion in assignment and declaration")
{
    const HlslResult r = transpile(body("float3 c = 0;\n"
                                        "ret = 0.5;\n"
                                        "c = ret * 2;"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "vec3 c = vec3(0.0);"));
    CHECK(contains(r.glslBody, "ret = vec3(0.5);"));
    CHECK(contains(r.glslBody, "c = (ret * 2.0);"));
}

TEST_CASE("HlslTranspiler: integer literals get a decimal point")
{
    const HlslResult r = transpile(body("ret = ret * 2 + float3(1, 2, 3);"),
                                   ShaderKind::Warp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "2.0"));
    CHECK(contains(r.glslBody, "vec3(1.0, 2.0, 3.0)"));
}

TEST_CASE("HlslTranspiler: intrinsic mapping lerp/frac/saturate/atan2/fmod/rsqrt")
{
    const HlslResult r = transpile(
        body("float a = frac(atan2(uv.y, uv.x));\n"
             "float b = fmod(a, 0.5) + rsqrt(a + 1);\n"
             "ret = saturate(lerp(ret, GetBlur1(uv), b));"),
        ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "fract(atan(uv.y, uv.x))"));
    CHECK(contains(r.glslBody, "mod(a, 0.5)"));
    CHECK(contains(r.glslBody, "inversesqrt("));
    CHECK(contains(r.glslBody, "clamp(mix(ret, GetBlur1(uv), b), 0.0, 1.0)"));
}

TEST_CASE("HlslTranspiler: pow promotes a scalar exponent to a vector")
{
    const HlslResult r = transpile(body("ret = pow(ret, 2);"), ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "pow(ret, vec3(2.0))"));
}

TEST_CASE("HlslTranspiler: implicit HLSL narrowing in compound assignment (S43)")
{
    // GreatWho visual test finding: with += -= *= fxc silently truncates wider RHS vectors
    // to the LHS width — GLSL rejects that (compile error
    // -> silent MD1 fallback). Pattern from 'In The Spotlight V1/V2'.
    const HlslResult r = transpile(
        body("ret.xy *= 1 - GetBlur1(uv * sin(bass));\n"
             "ret -= tex2D(sampler_main, uv);"),
        ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, ").xy;"));   // vec3 RHS truncated to vec2
    CHECK(contains(r.glslBody, ").xyz;"));  // vec4 RHS (tex2D) truncated to vec3
}

TEST_CASE("HlslTranspiler: log10 -> log(x) * 1/ln(10)")
{
    // GreatWho - Addicted log10: GLSL 330 has no log10 (component-wise)
    const HlslResult r = transpile(body("ret = log10(ret + 1);"), ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "log("));
    CHECK(contains(r.glslBody, "0.43429448190325176"));
}

TEST_CASE("HlslTranspiler: division -> _div (D3D9 legacy float; S64)")
{
    // Rainbow Attack NEON: `3*q22/cross` with q22=cross=0 — D3D9 returns 0
    // (0*rcp=0), IEEE GLSL NaN, and `ret += NaN` blackens the full screen.
    // Denominators that cannot be proven run through the _div of the host scaffold;
    // literal denominators stay a raw division.
    const HlslResult r = transpile(body("float a = ret.x / q22;\n"
                                        "float b = ret.x / 2;\n"
                                        "ret = ret / uv.x;\n"
                                        "ret /= (q23 * q24);"),
                                   ShaderKind::Comp);
    INFO(r.error);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "_div(ret.x, q22)"));
    CHECK(contains(r.glslBody, "(ret.x / 2.0)"));
    CHECK(contains(r.glslBody, "_div(ret, vec3(uv.x))"));
    CHECK(contains(r.glslBody, "ret = _div(ret, vec3((q23 * q24)))"));
}

TEST_CASE("HlslTranspiler: d3d9Div=false emits raw division (strand R; S65)")
{
    // Modern rule set: the same fixture code as above, but WITHOUT the
    // division contract — not a single _div in the emission (pure IEEE).
    lumi::hlsl::TranspileOptions opts;
    opts.d3d9Div = false;
    const HlslResult r = transpile(body("float a = ret.x / q22;\n"
                                        "float b = ret.x / 2;\n"
                                        "ret = ret / uv.x;\n"
                                        "ret /= (q23 * q24);"),
                                   ShaderKind::Comp, opts);
    INFO(r.error);
    REQUIRE(r.ok);
    CHECK_FALSE(contains(r.glslBody, "_div("));
    CHECK(contains(r.glslBody, "(ret.x / q22)"));
    CHECK(contains(r.glslBody, "(ret.x / 2.0)"));
    CHECK(contains(r.glslBody, "ret /= "));

    // Default options == legacy behavior (existing callers unchanged)
    CHECK(lumi::hlsl::TranspileOptions{}.d3d9Div);
}

TEST_CASE("HlslTranspiler: referenceSpace reads through the helper functions of the host (LumiViz S130; WP1/WP2)")
{
    const std::string code = body("ret = tex2D(sampler_main, uv).xyz;\n"
                                  "ret += tex2Dlod(sampler_blur1, float4(uv, 0, 0)).xyz;");
    // off (default): unchanged texture / textureLod — the goldens stay valid
    CHECK_FALSE(lumi::hlsl::TranspileOptions{}.referenceSpace);
    const HlslResult soFar = transpile(code, ShaderKind::Warp);
    INFO(soFar.error);
    REQUIRE(soFar.ok);
    CHECK(contains(soFar.glslBody, "texture(sampler_main, uv)"));
    CHECK(contains(soFar.glslBody, "textureLod(sampler_blur1"));
    CHECK_FALSE(contains(soFar.glslBody, "lv_tex2D"));
    // on: lv_tex2D / lv_tex2Dlod, no direct texture any more
    lumi::hlsl::TranspileOptions opts;
    opts.referenceSpace = true;
    const HlslResult fresh = transpile(code, ShaderKind::Warp, opts);
    INFO(fresh.error);
    REQUIRE(fresh.ok);
    CHECK(contains(fresh.glslBody, "lv_tex2D(sampler_main, uv)"));
    CHECK(contains(fresh.glslBody, "lv_tex2Dlod(sampler_blur1"));
    CHECK_FALSE(contains(fresh.glslBody, "texture("));
    CHECK_FALSE(contains(fresh.glslBody, "textureLod("));
}

TEST_CASE("HlslTranspiler C3: while loop with int counter and n++ (S43)")
{
    // Pattern from 'martin + Stahlregen - martin in da mash 12b'
    const HlslResult r = transpile(
        std::string("float3 ret1, neu;\n") +
            body("int anz = 7;\n"
                 "int n = 0;\n"
                 "while (n <= anz) {\n"
                 "  neu = tex2D(sampler_main, uv);\n"
                 "  ret1 = max(ret1, neu - .0);\n"
                 "  n++;\n"
                 "}\n"
                 "ret = ret1;"),
        ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "while ("));
    CHECK(contains(r.glslBody, "(n++)"));
}

TEST_CASE("HlslTranspiler C3: for loop with init declaration + break")
{
    const HlslResult r = transpile(
        body("float sum = 0;\n"
             "for (int i = 0; i < 8; i++) {\n"
             "  sum += tex2D(sampler_main, uv + i * 0.01).x;\n"
             "  if (sum > 3) break;\n"
             "}\n"
             "ret = sum;"),
        ShaderKind::Warp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "for (; "));
    CHECK(contains(r.glslBody, "break;"));
}

TEST_CASE("HlslTranspiler C3: tex3D on noisevol (also redeclared as 'sampler')")
{
    const HlslResult r = transpile(
        std::string("sampler sampler_noisevol_hq;\n") +
            body("ret = tex3D(sampler_noisevol_hq, float3(uv, time * 0.1)).xyz;"),
        ShaderKind::Warp);
    REQUIRE(r.ok);
    CHECK(r.usesTex3d);
    CHECK(contains(r.glslBody, "texture(sampler_noisevol_hq, "));
    CHECK(r.customSamplers.empty());  // builtin — not a custom sampler
}

TEST_CASE("HlslTranspiler C3: include.fx constants + alias #define to a function")
{
    // 'chaos layered tokamak' (M_INV_PI_2) + 'glassworks 3' (#define sat saturate)
    const HlslResult r = transpile(
        std::string("#define sat saturate\n") +
            body("float a = ang * M_INV_PI_2;\n"
                 "ret = sat(a + M_PI - M_PI_2);"),
        ShaderKind::Comp);
    INFO(r.error);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "M_INV_PI_2"));
    CHECK(contains(r.glslBody, "clamp("));
}

TEST_CASE("HlslTranspiler: lerp with mixed a/b types promotes to a vector")
{
    const HlslResult r = transpile(body("ret = lerp(0, GetPixel(uv), 0.3);"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "mix(vec3(0.0), GetPixel(uv), 0.3)"));
}

TEST_CASE("HlslTranspiler: numeric conditions are boolified")
{
    const HlslResult r = transpile(body("float k = q1;\n"
                                        "if (k) { ret = 0; }\n"
                                        "ret = ret * (k > 0.5 ? 2.0 : 1.0);"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "if (((k) != 0.0))"));
    CHECK(contains(r.glslBody, "((k > 0.5) ? 2.0 : 1.0)"));
}

TEST_CASE("HlslTranspiler: float4 -> float3 assignment truncates by swizzle")
{
    const HlslResult r = transpile(body("ret = tex2D(sampler_main, uv);"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "(texture(sampler_main, uv)).xyz"));
}

TEST_CASE("HlslTranspiler: splat swizzle on a scalar (q1.xxx) becomes a constructor")
{
    const HlslResult r = transpile(body("ret = q1.xxx;"), ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "ret = vec3(q1);"));
}

TEST_CASE("HlslTranspiler: mul() becomes * (for matrices as well)")
{
    const HlslResult r = transpile(
        body("float2x2 m = float2x2(0.8, -0.6, 0.6, 0.8);\n"
             "float2 p = mul(uv - 0.5, m) + 0.5;\n"
             "ret = tex2D(sampler_main, p).xyz;"),
        ShaderKind::Warp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "mat2 m = mat2("));
    CHECK(contains(r.glslBody, "((uv - 0.5) * m)"));  // vec2 - float is valid in GLSL
}

TEST_CASE("HlslTranspiler: square matrices by row as in HLSL (LumiViz S131; S2 a)")
{
    // HLSL fills float2x2(a,b,c,d) row by row, GLSL mat2(a,b,c,d) column by column:
    // without reordering the matrix is transposed (probes M_comp_* against the reference)
    const std::string code = body("float2x2 m = float2x2(0.1, 0.2, 0.3, 0.4);\n"
                                  "float2x2 z = float2x2(float2(0.1, 0.2), float2(0.3, 0.4));\n"
                                  "float3x3 d = float3x3(0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9);\n"
                                  "float2x2 k = float2x2(m);\n"
                                  "ret = float3(mul(uv, m) + mul(z, uv), mul(float3(uv, 1), d).x);");
    // off (default): unchanged — the look up to S129
    CHECK_FALSE(lumi::hlsl::TranspileOptions{}.squareMatrixRowWise);
    const HlslResult soFar = transpile(code, ShaderKind::Comp);
    INFO(soFar.error);
    REQUIRE(soFar.ok);
    CHECK(contains(soFar.glslBody, "mat2(0.1, 0.2, 0.3, 0.4)"));
    // on: column by column from the HLSL rows
    lumi::hlsl::TranspileOptions opts;
    opts.squareMatrixRowWise = true;
    const HlslResult fresh = transpile(code, ShaderKind::Comp, opts);
    INFO(fresh.error);
    REQUIRE(fresh.ok);
    CHECK(contains(fresh.glslBody, "mat2(0.1, 0.3, 0.2, 0.4)"));
    CHECK(contains(fresh.glslBody, "mat3(0.1, 0.4, 0.7, 0.2, 0.5, 0.8, 0.3, 0.6, 0.9)"));
    // from row vectors: the components column by column
    CHECK(contains(fresh.glslBody, "mat2((vec2(0.1, 0.2)).x, (vec2(0.3, 0.4)).x, (vec2(0.1, 0.2)).y, (vec2(0.3, 0.4)).y)"));
    // a conversion from ONE argument stays
    CHECK(contains(fresh.glslBody, "mat2(m)"));
}

TEST_CASE("HlslTranspiler: global sampler/texsize declarations -> features")
{
    const HlslResult r = transpile("sampler sampler_fw_clouds;\n"
                                   "float4 texsize_clouds;\n" +
                                       body("ret = tex2D(sampler_fw_clouds, uv).xyz;"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    REQUIRE(r.customSamplers.size() == 1);
    CHECK(r.customSamplers[0] == "sampler_fw_clouds");
    REQUIRE(r.customTexsizes.size() == 1);
    CHECK(r.customTexsizes[0] == "texsize_clouds");
}

TEST_CASE("HlslTranspiler: global variables — declaration global and init at the start of main")
{
    // GLSL global initializers must be constant (q1 & co. are uniforms)
    // → declaration with zero init globally, assignment as the first body statement
    const HlslResult r = transpile("float scale = 3.5;\nfloat2 d, e;\n" +
                                       body("ret = ret * scale + d.x + e.y;"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslGlobals, "float scale = float(0.0);"));
    CHECK(contains(r.glslGlobals, "vec2 d = vec2(0.0);"));
    CHECK(contains(r.glslBody, "scale = 3.5;"));
}

TEST_CASE("HlslTranspiler: #define macros (object + function form) and semantics")
{
    const HlslResult r = transpile(
        "#define TWO_PI 6.2831853\n"
        "#define rot2(a) float2x2(cos(a), -sin(a), sin(a), cos(a))\n"
        "float2 spin(float2 p : TEXCOORD0) : COLOR0 { return mul(p, rot2(TWO_PI*0.25)); }\n" +
            body("ret = tex2D(sampler_main, spin(uv - 0.5) + 0.5).xyz;"),
        ShaderKind::Warp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslGlobals, "vec2 spin(vec2 p)"));
    CHECK(contains(r.glslGlobals, "6.2831853"));
    CHECK(contains(r.glslBody, "spin("));
}

TEST_CASE("HlslTranspiler: comma operator and initializer list")
{
    const HlslResult r = transpile(body("float3 c = {1, 0.5, 0};\n"
                                        "float a = (1.0, 2.0);\n"
                                        "ret = c * a;"),
                                   ShaderKind::Comp);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "vec3 c = vec3(1.0, 0.5, 0.0);"));
    CHECK(contains(r.glslBody, "(1.0, 2.0)"));
}

// =============================================================================
// C3 limits: a clean error instead of a wrong translation
// =============================================================================

TEST_CASE("HlslTranspiler C3 rest: arrays; do/while; #if; q shadow copy")
{
    const HlslResult arr = transpile(
        body("float w[4];\n"
             "for (int i = 0; i < 4; i++) w[i] = i * 0.25;\n"
             "ret = w[1] + w[3];"),
        ShaderKind::Comp);
    INFO(arr.error);
    REQUIRE(arr.ok);
    CHECK(contains(arr.glslBody, "float w[4];"));
    CHECK(contains(arr.glslBody, "w[int("));

    const HlslResult dw = transpile(
        body("int n = 0;\ndo { n++; } while (n < 4);\nret = n;"), ShaderKind::Comp);
    INFO(dw.error);
    REQUIRE(dw.ok);
    CHECK(contains(dw.glslBody, "} while ("));

    const HlslResult pp = transpile(
        body("#if 1\nret = 1;\n#else\nret = 0;\n#endif"), ShaderKind::Comp);
    INFO(pp.error);
    REQUIRE(pp.ok);
    CHECK(contains(pp.glslBody, "ret = vec3(1.0)"));
    CHECK_FALSE(contains(pp.glslBody, "ret = vec3(0.0)"));

    // The preset writes a q uniform -> local shadow copy in the prologue
    const HlslResult qs = transpile(body("q5 = q5 * 2;\nret = q5;"), ShaderKind::Comp);
    INFO(qs.error);
    REQUIRE(qs.ok);
    CHECK(contains(qs.glslBody, "float q5 = q5;"));
}

TEST_CASE("HlslTranspiler C3 rest: float2x3 + mul forms (glassworks pattern)")
{
    const HlslResult r = transpile(
        std::string("static const float3 t = float3(1,0,0), s = float3(0,1,0);\n") +
            body("float3 screen = float3(uv, 1);\n"
                 "float z = 0.08 / mul(cross(t, s), screen);\n"
                 "ret = float3(mul(float2x3(t, s), screen) * z, -z);"),
        ShaderKind::Comp);
    INFO(r.error);
    REQUIRE(r.ok);
    CHECK(contains(r.glslBody, "mat3x2("));  // HLSL float2x3 = GLSL mat3x2
    CHECK(contains(r.glslBody, "dot("));     // mul(vec, vec) = dot product
}

TEST_CASE("HlslTranspiler C3 rest: bool arithmetic + out parameters")
{
    // `x * (a > b)` — popular gate pattern (fxc: bool implicitly numeric)
    const HlslResult ba = transpile(
        body("float2 dz = uv;\n"
             "dz *= GetBlur1(uv).x > 0.06;\n"
             "ret = float3(dz * (rad > 0.5), 0);"),
        ShaderKind::Comp);
    INFO(ba.error);
    REQUIRE(ba.ok);
    CHECK(contains(ba.glslBody, "? 1.0 : 0.0"));

    const HlslResult op = transpile(
        std::string("void split(float x, out float ip, out float fp) {\n"
                    "  ip = floor(x); fp = x - ip; }\n") +
            body("float a; float b;\nsplit(rad * 4, a, b);\nret = a + b;"),
        ShaderKind::Comp);
    INFO(op.error);
    REQUIRE(op.ok);
    CHECK(contains(op.glslGlobals, "out float ip"));
}

TEST_CASE("HlslTranspiler: unknown identifier -> error with line")
{
    const HlslResult r = transpile(body("ret = nixda * 2;"), ShaderKind::Comp);
    CHECK_FALSE(r.ok);
    CHECK(contains(r.error, "nixda"));
    CHECK(contains(r.error, "Line"));
}

// =============================================================================
// Rotation matrices (S52): 24 builtins of type float4x3
// =============================================================================

TEST_CASE("HlslTranspiler: rot_* matrices are known")
{
    // The finding from the error log: "unknown identifier 'rot_f3'" — the
    // 24 matrices (plugin.cpp:3241-3264) were not declared at all, which is why the
    // whole preset fell back to MD1.
    for (const char* group : {"s", "d", "f", "vf", "uf", "rand"})
    {
        for (int i = 1; i <= 4; ++i)
        {
            const std::string name =
                std::string("rot_") + group + std::to_string(i);
            CAPTURE(name);
            const HlslResult r =
                transpile(body("ret = mul(float4(uv,0,1), " + name + ");"),
                          ShaderKind::Comp);
            CHECK_MESSAGE(r.ok, r.error);
            // HLSL float4x3 -> GLSL mat3x4; mul(row vector, M) becomes `v * M`
            CHECK(contains(r.glslBody, name));
        }
    }
}

TEST_CASE("HlslTranspiler: M[i] is the HLSL ROW and not the GLSL column")
{
    // This is how all nine rot_* presets of the pack use the matrices — none
    // via mul(). Without this branch it stayed at "index on a non-array".
    const HlslResult r =
        transpile(body("float3 v = rot_f3[0] * .1;\nret = v;"), ShaderKind::Warp);
    REQUIRE_MESSAGE(r.ok, r.error);
    // Our GLSL matrix is the transposed HLSL matrix — without transpose()
    // there would be a column (vec4) here instead of the row (vec3).
    CHECK(contains(r.glslBody, "transpose(rot_f3)"));

    // Row width = number of columns of the HLSL matrix: float4x3 -> float3
    const HlslResult bad =
        transpile(body("float4 v = rot_f3[0];\nret = v.xyz;"), ShaderKind::Warp);
    CHECK_FALSE(bad.ok);

    // Square ones likewise (float3x3 -> float3), and with a running index
    const HlslResult sq = transpile(
        body("float3x3 m;\nfloat3 v = m[1];\nret = v;"), ShaderKind::Warp);
    CHECK_MESSAGE(sq.ok, sq.error);
    const HlslResult dyn = transpile(
        body("float s = 0;\nfor (int i=0;i<3;i++) s += rot_s1[i].x;\nret = s;"),
        ShaderKind::Warp);
    CHECK_MESSAGE(dyn.ok, dyn.error);
}

TEST_CASE("HlslTranspiler: float4x3 is mat3x4 and yields float3")
{
    // GLSL names matCOLUMNSxROWS, HLSL floatROWSxCOLUMNS — mixing them
    // up would be a silent compile error only at runtime.
    const HlslResult r = transpile(
        body("float3 p = mul(float4(uv,0,1), rot_s1);\nret = p;"), ShaderKind::Comp);
    REQUIRE_MESSAGE(r.ok, r.error);
    CHECK(contains(r.glslBody, "vec3 p"));

    // Result width: mul(float4, float4x3) is float3, not float4 —
    // an assignment to float4 must be noticed.
    const HlslResult bad =
        transpile(body("float4 p = mul(float4(uv,0,1), rot_s1);\nret = p.xyz;"),
                  ShaderKind::Comp);
    CHECK_FALSE(bad.ok);
}

// =============================================================================
// Calibration set c1: MUST be free of parser warnings and transpile completely
// (Patrik does visual tests only with dialog-free presets — Session 40 agreement)
// =============================================================================

TEST_CASE("HlslTranspiler: calibration set c1 — without warnings + 100% compiled")
{
    const std::filesystem::path dir =
        repoRoot() / "asset" / "calibration" / "milkdrop" / "c1";
    REQUIRE(std::filesystem::exists(dir));  // committed mandatory corpus
    int files = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir))
    {
        if (!entry.is_regular_file() || entry.path().extension() != ".milk") continue;
        ++files;
        const lumi::milk::ParseResult parsed = lumi::milk::parseFile(entry.path());
        REQUIRE(parsed.ok);
        CHECK_MESSAGE(parsed.warnings.empty(), entry.path().filename().string());
        if (!parsed.warpShader.empty())
        {
            const HlslResult r = transpile(parsed.warpShader, ShaderKind::Warp);
            CHECK_MESSAGE(r.ok, entry.path().filename().string(), ": ", r.error);
        }
        if (!parsed.compShader.empty())
        {
            const HlslResult r = transpile(parsed.compShader, ShaderKind::Comp);
            CHECK_MESSAGE(r.ok, entry.path().filename().string(), ": ", r.error);
        }
    }
    CHECK(files == 8);
}

// =============================================================================
// Corpus measurement (fails without the folders, see CorpusFolder.hpp) — C1 coverage over both packs
// =============================================================================

TEST_CASE("HlslTranspiler: corpus coverage warp/comp (statistics gate C1)")
{
    const std::filesystem::path md3 = repoRoot() / "asset" / "Milkdrop3" / "presets";
    const std::filesystem::path winamp = repoRoot().parent_path() / "ref-2026-08-07" / "winamp_orig" /
                                         "Src" / "resources" / "data" / "Milkdrop2" /
                                         "presets";
    const bool hasMd3 = testcorpus::available("Milkdrop3", md3, ".milk");
    const bool hasWinamp = testcorpus::available("winamp", winamp, ".milk");
    if (!hasMd3 || !hasWinamp) return;

    int warpTotal = 0;
    int warpOk = 0;
    int compTotal = 0;
    int compOk = 0;
    std::map<std::string, int> errorKinds;
    std::string firstError;
    std::vector<std::string> samples;  // Diagnosis: first failure snippets

    const auto run = [&](const std::filesystem::path& dir) {
        for (const auto& entry : std::filesystem::recursive_directory_iterator(dir))
        {
            if (!entry.is_regular_file() || entry.path().extension() != ".milk") continue;
            const lumi::milk::ParseResult parsed = lumi::milk::parseFile(entry.path());
            if (!parsed.ok) continue;
            const auto measure = [&](const std::string& text, ShaderKind kind, int& total,
                                     int& okCount) {
                if (text.empty()) return;
                ++total;
                const HlslResult r = transpile(text, kind);
                if (r.ok)
                {
                    ++okCount;
                    return;
                }
                std::string kind2 = r.error;
                if (const auto pos = kind2.find(": "); pos != std::string::npos)
                    kind2 = kind2.substr(pos + 2);
                const bool firstOfKind = errorKinds[kind2] == 0;
                ++errorKinds[kind2];
                if (firstOfKind && samples.size() < 8)
                {
                    samples.push_back(kind2 + "\n--- " +
                                      entry.path().filename().string() + " ---\n" +
                                      text.substr(0, 500));
                }
                if (firstError.empty())
                    firstError = entry.path().filename().string() + ": " + r.error;
            };
            measure(parsed.warpShader, ShaderKind::Warp, warpTotal, warpOk);
            measure(parsed.compShader, ShaderKind::Comp, compTotal, compOk);
        }
    };
    run(md3);
    run(winamp);

    std::string kinds;
    int shown = 0;
    for (const auto& [kind, count] : errorKinds)
    {
        if (++shown > 12) break;
        kinds += " | " + kind + " x" + std::to_string(count);
    }
    MESSAGE("HLSL corpus: warp ", warpOk, "/", warpTotal, " ok, comp ", compOk, "/",
            compTotal, " ok",
            (firstError.empty() ? std::string() : "; 1st error: " + firstError), kinds);
    for (const std::string& s : samples) MESSAGE("SAMPLE >>> ", s);

    // Measured values Session 40 (C1): warp 462/574 (80 %), comp 409/598 (68 %) —
    // the rest is mostly stage C3 (loops/tex3D/arrays/#if) + long tail.
    CHECK(warpTotal >= 570);
    CHECK(compTotal >= 590);
    CHECK(warpOk >= 460);
    CHECK(compOk >= 405);
}
