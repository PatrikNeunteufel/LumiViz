/**
 ****************************************************************************************
 * @file   test_ShaderVertrag.cpp
 * @brief  Tests fuer den Shader-Import/-Export-Vorbau (S71) und den
 *         Herkunfts-Kopf des Exports (Lizenz-Pflicht, S72)
 *
 * Der S71-Vorbau (`ShaderVertrag`-SSOT, Namensschema, Vertragspruefung,
 * freier Dateiname) war bis S72 UNGETESTET — er ist reine Logik und laesst
 * sich ohne GUI pruefen. Diese Datei schliesst die Luecke und haelt dabei die
 * drei Zusagen fest, an denen der Vorbau haengt:
 *   1. Ein fremder Shader im falschen Feld wird ERKANNT und benannt.
 *   2. Der Export-Name bleibt `<preset>[.<slot>].<vertrag>.<endung>`.
 *   3. Der Herkunfts-Kopf sieht NIE aus wie eine ISF-Datei.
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
        // Die Signatur muss den Einstieg auch wirklich nennen — sonst zeigt die
        // Warnung beim Import auf eine Funktion, die es so nicht gibt.
        CHECK(v.signature.contains(v.function));
        // Die Endung sagt, was die Datei WIRKLICH ist: Milkdrop = HLSL (S71),
        // ISF = `.fs` (die Konvention der Bibliothek, S72).
        CHECK((v.extension == QStringLiteral("glsl") || v.extension == QStringLiteral("hlsl") ||
               v.extension == QStringLiteral("fs")));
        // Nachschlagen liefert denselben Eintrag zurueck.
        const se::ShaderContract* found = se::shaderContract(v.key);
        REQUIRE(found != nullptr);
        CHECK(found->function == v.function);
    }
    CHECK(se::shaderContract(QStringLiteral("gibtsnicht")) == nullptr);
    // Der S70-Befund als Waechter: `filter` ist in GLSL RESERVIERT, der
    // pixelFilter-Vertrag heisst deshalb `farbe`.
    const se::ShaderContract* pf = se::shaderContract(QStringLiteral("pixelfilter"));
    REQUIRE(pf != nullptr);
    CHECK(pf->function == QStringLiteral("farbe"));

    // ISF hat einen EIGENEN Knoten (Entscheid Patrik S72) — der Stilfilter
    // bleibt, was er war. Nur dort gehoert `*.fs` in die Vorauswahl des
    // Dateidialogs; anderswo waere es ein falsches Versprechen. (Ohne den
    // Eintrag stand im Dialog nur `*.<vertrag>.<endung>`, eine frisch
    // heruntergeladene ISF-Datei war also unsichtbar — Befund S72, Frage
    // Patrik „wie kann ich die nun importieren?".)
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
    // Ein Shadertoy-Shader, der in ein pixelFilter-Feld geladen wird: ohne
    // Pruefung gaebe das nur einen kryptischen Compilerfehler aus dem Wrapper.
    const QString shadertoy =
        QStringLiteral("void mainImage(out vec4 fragColor, in vec2 fragCoord)\n"
                       "{ fragColor = vec4(1.0); }\n");
    const QString warning =
        se::checkShaderContract(shadertoy, QStringLiteral("pixelfilter"));
    CHECK(!warning.isEmpty());
    CHECK(warning.contains(QStringLiteral("Shadertoy")));

    // Derselbe Inhalt im RICHTIGEN Feld: keine Warnung.
    CHECK(se::checkShaderContract(shadertoy, QStringLiteral("shadertoy")).isEmpty());

    // Ein passender pixelFilter ebenfalls nicht.
    const QString filter =
        QStringLiteral("vec4 farbe(vec2 uv, vec4 src) { return 1.0 - src; }\n");
    CHECK(se::checkShaderContract(filter, QStringLiteral("pixelfilter")).isEmpty());

    // Fragmente/Hilfsfunktionen bleiben erlaubt (Entscheid Patrik S71): nichts
    // Bekanntes erkannt => keine Warnung, nicht etwa ein Verbot.
    CHECK(se::checkShaderContract(QStringLiteral("float helfer(float x){return x;}"),
                                  QStringLiteral("pixelfilter"))
              .isEmpty());

    // ISF wird am JSON-Kopf erkannt und beim Namen genannt.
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
    // Klassifikation von RECHTS nach LINKS immer spezifischer (Entscheid S71).
    CHECK(se::shaderExportName(QStringLiteral("Mein Preset"),
                               QStringLiteral("shadertoy"),
                               QStringLiteral("image")) ==
          QStringLiteral("Mein_Preset.image.shadertoy.glsl"));
    CHECK(se::shaderExportName(QStringLiteral("Take-On-Me"),
                               QStringLiteral("pixelfilter")) ==
          QStringLiteral("Take-On-Me.pixelfilter.glsl"));
    // Milkdrop-Felder SIND HLSL — die Endung sagt die Wahrheit (Entscheid S71).
    CHECK(se::shaderExportName(QStringLiteral("RTH"), QStringLiteral("milkdrop"),
                               QStringLiteral("warp")) ==
          QStringLiteral("RTH.warp.milkdrop.hlsl"));
    // Pfadgefaehrliche Zeichen fliegen raus, Leeres bekommt einen Ersatznamen.
    CHECK(se::shaderExportName(QStringLiteral("a/b:c*d"),
                               QStringLiteral("pixelfilter")) ==
          QStringLiteral("abcd.pixelfilter.glsl"));
    CHECK(se::shaderExportName(QStringLiteral("   "),
                               QStringLiteral("pixelfilter")) ==
          QStringLiteral("preset.pixelfilter.glsl"));
}

TEST_CASE("Origin: the export header carries author and license")
{
    // BEFUND S71: der Export schrieb nur den Code — beim Weitergeben ging die
    // Herkunft verloren. Der Kopf schliesst das (Lizenz-Pflicht S72).
    const QString header = se::originHeader(
        QStringLiteral("Seascape"), QStringLiteral("TDM"),
        QStringLiteral("https://www.shadertoy.com/view/Ms2SD1"),
        QStringLiteral("CC BY-NC-SA 3.0"));
    CHECK(header.contains(QStringLiteral("Seascape")));
    CHECK(header.contains(QStringLiteral("TDM")));
    CHECK(header.contains(QStringLiteral("shadertoy.com/view/Ms2SD1")));
    CHECK(header.contains(QStringLiteral("CC BY-NC-SA 3.0")));

    // WAECHTER: der Kopf darf NIE wie ein ISF-Kopf aussehen — `/*{` ist dort
    // die Formaterkennung, und ein Export ist keine ISF-Datei.
    CHECK_FALSE(header.startsWith(QStringLiteral("/*{")));
    CHECK(se::checkShaderContract(header + QStringLiteral("vec4 farbe(vec2 uv, vec4 s)"
                                                        "{ return s; }"),
                                  QStringLiteral("pixelfilter"))
              .isEmpty());

    // Der Block muss sich schliessen — ein `*/` IM Wert wuerde ihn sonst
    // vorzeitig beenden und den Rest des Shaders zu Kommentar machen.
    const QString malicious =
        se::originHeader(QStringLiteral("x */ int hack;"), {}, {}, {});
    CHECK_FALSE(malicious.contains(QStringLiteral("*/ int hack")));
    CHECK(malicious.endsWith(QStringLiteral("*/\n")));

    // Nichts bekannt => gar kein Kopf (kein leerer Kommentarblock im Export).
    CHECK(se::originHeader({}, {}, {}, {}).isEmpty());
}
