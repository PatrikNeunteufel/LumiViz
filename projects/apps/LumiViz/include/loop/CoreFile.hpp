/**
 * @file KernDatei.hpp
 * @brief Loop: die Werte eines Kerns in der Datei — `coreParams` einer Schicht, allgemein nach der Tafel
 *        (Instrumente_IC_Konzept.md IK2-4 a, IK2-11 a; Stufe 34d)
 *
 * Kein Code je Kern: was eine Tafel nennt, wird so geschrieben und gelesen —
 * - Zahl → Zahl, Ganzzahl → ganze Zahl, Schalter → `true`/`false`, Wahl → Text;
 * - Kurve → `{"points": [[note, wert], …], "overrides": [[note, wert], …], "evidence": "measured" | "source" |
 *   "computed" | "open", "source": "<Herkunft>"}` (bis Fassung 20 ohne `evidence` und `source` im Block
 *   `hammerString`);
 * - Liste → `[{…}, …]` je Eintrag mit den Feldern seiner Angabe.
 * Alle Werte werden immer geschrieben, in der Reihenfolge der Tafel. Die Abdruecke gestimmter Werte stehen daneben
 * unter `tuned` (`{"<name>": "<sha256>"}`), nur wenn es welche gibt.
 *
 * Seit Fassung 23 (QM1 a, S180) steht neben `coreParams` der Block `coreSources`: je Wert ohne Kurve die Schluessel
 * seiner Quellen im Register (`{"<name>": ["<schluessel>", …]}`), immer geschrieben, in der Reihenfolge der Tafel, auch
 * leer; eine Kurve traegt ihre in `sources`.
 *
 * Gelesen wird ungerichtet: was die Datei nicht als die Art der Tafel traegt, fehlt danach — `richteWerte` meldet es.
 * Ein Name, den die Tafel nicht kennt, wird mitgelesen und von `richteWerte` gemeldet. Fehlt `coreSources` (bis
 * Fassung 22) oder ein Name darin, setzt `richteWerte` die Quellen der Angabe.
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"

#include <QJsonObject>
#include <QJsonValue>

namespace lumi::loop
{

/// Eine Kurve als JSON (mit Belegkraft und Herkunft) und zurueck (ungerichtet; fehlt `evidence`, gilt *Open*).
[[nodiscard]] QJsonObject curveToJson(const core_models::Curve& curve);
[[nodiscard]] core_models::Curve curveFromJson(const QJsonValue& value);

/// Die Werte nach der Tafel als `coreParams`; `tuned` dazu, wenn ein gestimmter Wert einen Abdruck hat.
[[nodiscard]] QJsonObject valuesToJson(const core_models::ParameterTable& table, const core_models::Values& values);
/// `coreParams` nach der Tafel lesen (ungerichtet, danach `kern::richteWerte`).
[[nodiscard]] core_models::Values valuesFromJson(const core_models::ParameterTable& table, const QJsonObject& o);

/// QM1 a: die Quellen der Werte ohne Kurve als `coreSources` (jeder Wert der Tafel, auch ohne Quellen: `[]`).
[[nodiscard]] QJsonObject sourcesToJson(const core_models::ParameterTable& table, const core_models::Values& values);
/// `coreSources` in die Werte lesen (je Name der Tafel ohne Kurve, der in `o` steht; ungerichtet).
void sourcesFromJson(const core_models::ParameterTable& table, const QJsonObject& o, core_models::Values& values);

}  // namespace lumi::loop
