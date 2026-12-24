/**
 ****************************************************************************************
 * @file   test_ParamScript.cpp
 * @brief  Der Strang-D-Vertrag: Wert rein, Slot laufen lassen, Wert wieder raus
 *
 * @author Patrik Neunteufel
 * @date   Juli 2026
 *
 * @details
 * `MultiEffectVisualizer::runParamScript` macht fuer 47 Renderer immer dasselbe:
 * Frame-Kopie in die Engine (`setNumber`), Init/Frame/Beat laufen lassen, Wert
 * zurueckholen (`number`). Die Feld-Sonden aus Strang E (S54) zeigten, dass am
 * Ende NICHTS ankommt — bei sechs von sechs geprueften Knotentypen.
 *
 * Dieser Test baut genau diese Sequenz GL-frei nach. Er trennt damit die zwei
 * moeglichen Ursachen:
 * | Test rot  | die Schnittstelle Engine/Transpiler traegt den Wert nicht |
 * | Test gruen| dann liegt es am Renderpfad, nicht am Skript-Fundament |
 ****************************************************************************************
 */

#include <doctest.h>

#include "scripting/ScriptSlotHost.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QJsonObject>
#include <QStringList>

using lumi::scripting::ScriptSlotHost;
using Slot = ScriptSlotHost::Slot;

TEST_CASE("Strand D: the Frame slot writes a preset variable back")
{
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "quality = 3");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());
    REQUIRE(host.has(Slot::Frame));

    // Genau die Reihenfolge aus runParamScript: erst vorbelegen, dann laufen.
    host.engine().setNumber("quality", 1.0);
    CHECK(host.run(Slot::Frame));
    CHECK_MESSAGE(host.engine().number("quality") == doctest::Approx(3.0),
                  "slot ran but the value did not come back — "
                      << host.lastError());
}

TEST_CASE("Strand D: the slot READS the preset value")
{
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "quality = quality * 2");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());

    host.engine().setNumber("quality", 5.0);
    CHECK(host.run(Slot::Frame));
    CHECK(host.engine().number("quality") == doctest::Approx(10.0));
}

TEST_CASE("Strand D: the Init slot sets a start value that the frames carry on")
{
    // Entscheid Patrik S54. Nachgebaut wird die Reihenfolge aus
    // runParamScript INKLUSIVE der Fortschreibung: Vorbelegung nur beim
    // ersten Frame aus den Params, danach aus dem gehaltenen Stand.
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Init, "quality = 10");
    host.setSource(Slot::Frame, "quality = quality + 1");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());

    const double fromParams = 50.0;  // der Reglerwert
    double status = fromParams;

    for (int frame = 0; frame < 3; ++frame)
    {
        host.engine().setNumber("quality", status);
        if (frame == 0) CHECK(host.run(Slot::Init));
        CHECK(host.run(Slot::Frame));
        status = host.engine().number("quality");
    }

    // Init 50 -> 10, dann drei Frames +1. Ohne Fortschreibung stuende hier 51:
    // jeder Frame faenge wieder bei 50 an und Init waere wirkungslos.
    CHECK(status == doctest::Approx(13.0));
}

TEST_CASE("Import fidelity: a preset may define `pi` itself")
{
    // Befund Patrik S54: `$PI` kam in AVS erst spaeter — aeltere Presets
    // setzen `pi` von Hand. Im Korpus (…\VisualsPresets, 3586 .avs) tun das
    // 629 Presets, mehr als die 469, die `$PI` benutzen. Die Werte gehen
    // auseinander (3.14159 · 3.1415 · 3.141592654), und 20 Presets meinen mit
    // `pi` gar keine Kreiszahl (`pi=2`, `pi=22`).
    //
    // Unsere Prelude belegt `pi` vor. Ueberschreibt das Preset sie NICHT,
    // rechnen alle 629 mit einer anderen Zahl als ihr Autor wollte — und die
    // 20 mit `pi=2` rechnen voellig falsch.
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "pi = 3.14159; x = pi * 2");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());
    REQUIRE(host.run(Slot::Frame));

    CHECK_MESSAGE(host.engine().number("pi") == doctest::Approx(3.14159),
                  "the prelude constant cannot be overridden");
    CHECK(host.engine().number("x") == doctest::Approx(6.28318));
}

TEST_CASE("Import fidelity: without an own assignment `pi` stays the circle constant")
{
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "x = pi");
    REQUIRE_MESSAGE(host.compileAll(), "compileAll: " << host.lastError());
    REQUIRE(host.run(Slot::Frame));
    CHECK(host.engine().number("x") == doctest::Approx(3.14159265358979));
}

TEST_CASE("Strand D: a broken script reports an error")
{
    // Die Sonde mit absichtlichem Unsinn blieb im Betrieb still (S54). Ein
    // Fehler MUSS abfragbar sein, sonst faellt so etwas nie auf.
    ScriptSlotHost host("test", {}, ScriptSlotHost::Dialect::Avs);
    host.setSource(Slot::Frame, "!!! kein gueltiges EEL !!!");
    const bool ok = host.compileAll();
    CHECK_FALSE(ok);
    CHECK_FALSE(host.lastError().empty());
}

TEST_CASE("Old name: `bilinear` in an existing .lvfx is still read")
{
    // `bilinear` hiess bis S54 so und war deshalb als einziges der sechs
    // subpixel-Felder nicht verdrahtet. Beim Umbenennen duerfen vorhandene
    // Dateien nicht brechen — und die Vorgabe folgt jetzt dem Original:
    // Distance Modifier AUS (r_ddm.cpp:210), Dynamic Shift AN (r_shift.cpp:127).
    using namespace lumi::multieffect;
    QStringList report;

    QJsonObject old;
    old["type"] = "dynamicDistanceModifier";
    old["bilinear"] = true;          // Altname, Wert abweichend von der Vorgabe
    const ChainNode a = nodeFromJson(old, &report);
    CHECK(std::get<DynamicDistanceModifierParams>(a.params).subpixel);

    QJsonObject without;
    without["type"] = "dynamicDistanceModifier";
    const ChainNode b = nodeFromJson(without, &report);
    CHECK_FALSE(std::get<DynamicDistanceModifierParams>(b.params).subpixel);

    QJsonObject shift;
    shift["type"] = "dynamicShift";
    const ChainNode c = nodeFromJson(shift, &report);
    CHECK(std::get<DynamicShiftParams>(c.params).subpixel);

    // Neu geschrieben wird ausschliesslich der Originalname.
    const QJsonObject outputJson = nodeToJson(b);
    CHECK(outputJson.contains("subpixel"));
    CHECK_FALSE(outputJson.contains("bilinear"));
}

TEST_CASE("Set Render Mode: adjustAlpha and script survive saving")
{
    // Bis S79 schrieb der Serializer `adjustAlpha` nicht — der Leser kannte den
    // Schluessel, ein gespeicherter Wert fiel still auf 128 zurueck. Mit der
    // Vorgabe 128 faellt das in keinem Roundtrip auf, deshalb ein Nicht-Vorgabewert.
    using namespace lumi::multieffect;
    ChainNode n;
    SetRenderModeParams p;
    p.adjustAlpha = 37;
    p.frameCode = "linewidth = 1 + bass*4";
    n.params = p;

    QStringList report;
    const ChainNode back = nodeFromJson(nodeToJson(n), &report);
    const auto& q = std::get<SetRenderModeParams>(back.params);
    CHECK(q.adjustAlpha == 37);
    CHECK(q.frameCode == "linewidth = 1 + bass*4");
}
