/**
 ****************************************************************************************
 * @file   test_ShaderContract.cpp
 * @brief  Tests for the shader import/export front end (S71) and the
 *         origin header of the export (licence obligation, S72)
 *
 * The S71 front end (`ShaderContract` SSOT, naming scheme, contract check,
 * free file name) was UNTESTED until S72 — it is pure logic and can be checked
 * without a GUI. This file closes the gap and records the
 * three guarantees on which the front end depends:
 *   1. A foreign shader in the wrong field is DETECTED and named.
 *   2. The export name stays `<preset>[.<slot>].<contract>.<extension>`.
 *   3. The origin header NEVER looks like an ISF file.
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/panels/EelScriptEditing.hpp"

#include <QString>

namespace se = lumi::scriptedit;

TEST_CASE("ShaderContract: the SSOT knows every contract exactly once")
{
    const auto& all = se::shaderContracts();
    REQUIRE(!all.isEmpty());
    for (const auto& v : all)
    {
        CHECK(!v.key.isEmpty());
        CHECK(!v.function.isEmpty());
        CHECK(!v.signature.isEmpty());
        // The signature must really name the entry point — otherwise the
        // warning on import points to a function that does not exist that way.
        CHECK(v.signature.contains(v.function));
        // The extension says what the file REALLY is: Milkdrop = HLSL (S71),
        // ISF = `.fs` (the convention of the library, S72).
        CHECK((v.extension == QStringLiteral("glsl") || v.extension == QStringLiteral("hlsl") ||
               v.extension == QStringLiteral("fs")));
        // Looking it up returns the same entry.
        const se::ShaderContract* found = se::shaderContract(v.key);
        REQUIRE(found != nullptr);
        CHECK(found->function == v.function);
    }
    CHECK(se::shaderContract(QStringLiteral("gibtsnicht")) == nullptr);
    // The S70 finding as a guard: `filter` is RESERVED in GLSL, that is why the
    // pixelFilter contract is called `color`.
    const se::ShaderContract* pf = se::shaderContract(QStringLiteral("pixelfilter"));
    REQUIRE(pf != nullptr);
    CHECK(pf->function == QStringLiteral("farbe"));

    // ISF has a node of its OWN (decision Patrik S72) — the style filter
    // stays what it was. Only there does `*.fs` belong in the preselection of the
    // file dialog; elsewhere it would be a false promise. (Without the
    // entry the dialog showed only `*.<contract>.<extension>`, so a freshly
    // downloaded ISF file was invisible — finding S72, question by
    // Patrik "how can I import them now?".)
    CHECK(pf->importExtra.isEmpty());
    const se::ShaderContract* isf = se::shaderContract(QStringLiteral("isffilter"));
    REQUIRE(isf != nullptr);
    CHECK(isf->importExtra.contains(QStringLiteral("*.fs")));
    CHECK(isf->extension == QStringLiteral("fs"));
    CHECK(se::shaderContract(QStringLiteral("shadertoy"))->importExtra.isEmpty());
    CHECK(se::shaderContract(QStringLiteral("milkdrop"))->importExtra.isEmpty());
}

TEST_CASE("ShaderContract: import detects the foreign contract and names it")
{
    // A Shadertoy shader loaded into a pixelFilter field: without a
    // check that would only give a cryptic compiler error from the wrapper.
    const QString shadertoy =
        QStringLiteral("void mainImage(out vec4 fragColor, in vec2 fragCoord)\n"
                       "{ fragColor = vec4(1.0); }\n");
    const QString warning =
        se::checkShaderContract(shadertoy, QStringLiteral("pixelfilter"));
    CHECK(!warning.isEmpty());
    CHECK(warning.contains(QStringLiteral("Shadertoy")));

    // The same content in the RIGHT field: no warning.
    CHECK(se::checkShaderContract(shadertoy, QStringLiteral("shadertoy")).isEmpty());

    // A matching pixelFilter does not give one either.
    const QString filter =
        QStringLiteral("vec4 farbe(vec2 uv, vec4 src) { return 1.0 - src; }\n");
    CHECK(se::checkShaderContract(filter, QStringLiteral("pixelfilter")).isEmpty());

    // Fragments/helper functions stay allowed (decision Patrik S71): nothing
    // known detected => no warning, and certainly no ban.
    CHECK(se::checkShaderContract(QStringLiteral("float helfer(float x){return x;}"),
                                  QStringLiteral("pixelfilter"))
              .isEmpty());

    // ISF is detected by its JSON header and called by its name.
    const QString isf = QStringLiteral(
        "/*{\n  \"DESCRIPTION\": \"test\",\n  \"CATEGORIES\": [\"FX\"]\n}*/\n"
        "void main() { gl_FragColor = vec4(0.0); }\n");
    const QString isfWarning =
        se::checkShaderContract(isf, QStringLiteral("pixelfilter"));
    CHECK(!isfWarning.isEmpty());
    CHECK(isfWarning.contains(QStringLiteral("ISF")));
}

TEST_CASE("ShaderContract: export name stays <preset>[.<slot>].<contract>.<extension>")
{
    // Classification from RIGHT to LEFT, ever more specific (decision S71).
    CHECK(se::shaderExportName(QStringLiteral("Mein Preset"),
                               QStringLiteral("shadertoy"),
                               QStringLiteral("image")) ==
          QStringLiteral("Mein_Preset.image.shadertoy.glsl"));
    CHECK(se::shaderExportName(QStringLiteral("Take-On-Me"),
                               QStringLiteral("pixelfilter")) ==
          QStringLiteral("Take-On-Me.pixelfilter.glsl"));
    // Milkdrop fields ARE HLSL — the extension tells the truth (decision S71).
    CHECK(se::shaderExportName(QStringLiteral("RTH"), QStringLiteral("milkdrop"),
                               QStringLiteral("warp")) ==
          QStringLiteral("RTH.warp.milkdrop.hlsl"));
    // Characters dangerous in paths are thrown out, empty input gets a substitute name.
    CHECK(se::shaderExportName(QStringLiteral("a/b:c*d"),
                               QStringLiteral("pixelfilter")) ==
          QStringLiteral("abcd.pixelfilter.glsl"));
    CHECK(se::shaderExportName(QStringLiteral("   "),
                               QStringLiteral("pixelfilter")) ==
          QStringLiteral("preset.pixelfilter.glsl"));
}

TEST_CASE("Origin: the export header carries author and license")
{
    // FINDING S71: the export wrote only the code — when passed on, the
    // origin was lost. The header closes that gap (licence obligation S72).
    const QString header = se::originHeader(
        QStringLiteral("Seascape"), QStringLiteral("TDM"),
        QStringLiteral("https://www.shadertoy.com/view/Ms2SD1"),
        QStringLiteral("CC BY-NC-SA 3.0"));
    CHECK(header.contains(QStringLiteral("Seascape")));
    CHECK(header.contains(QStringLiteral("TDM")));
    CHECK(header.contains(QStringLiteral("shadertoy.com/view/Ms2SD1")));
    CHECK(header.contains(QStringLiteral("CC BY-NC-SA 3.0")));

    // GUARD: the header must NEVER look like an ISF header — `/*{` is the
    // format detection there, and an export is not an ISF file.
    CHECK_FALSE(header.startsWith(QStringLiteral("/*{")));
    CHECK(se::checkShaderContract(header + QStringLiteral("vec4 farbe(vec2 uv, vec4 s)"
                                                        "{ return s; }"),
                                  QStringLiteral("pixelfilter"))
              .isEmpty());

    // The block must close itself — a `* /` INSIDE the value would otherwise end
    // it early and turn the rest of the shader into a comment.
    const QString malicious =
        se::originHeader(QStringLiteral("x */ int hack;"), {}, {}, {});
    CHECK_FALSE(malicious.contains(QStringLiteral("*/ int hack")));
    CHECK(malicious.endsWith(QStringLiteral("*/\n")));

    // Nothing known => no header at all (no empty comment block in the export).
    CHECK(se::originHeader({}, {}, {}, {}).isEmpty());
}
