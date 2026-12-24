/**
 * @file Deluxe.hpp
 * @brief Loop: welche Instrumente *Deluxe* sind (docs/audio/Spielweisen_Konzept.md UF16 a, Stufe 31h-2)
 *
 * *Deluxe* ist nur eine Marke: sie sagt, dass ein Instrument viel rechnet und warum. Sie wird aus dem abgeleitet, was
 * die Datei rechnet — kein Feld der `.lvinst`, auf jedem Rechner gleich. Freeze, Vorabrechnung und Klang haengen nicht
 * an ihr.
 *
 * Die Verfahren stehen an **einer** Stelle, in `deluxeVerfahren()`: ein Verfahren ist ein Kern, dessen Schicht einen
 * Koerper traegt. Kommt eines dazu, bekommt es dort eine Zeile — sonst nirgends.
 *
 * Kein Qt-Widget, kein Ton.
 */
#pragma once

#include "loop/Instrument.hpp"

#include <QString>

#include <vector>

namespace lumi::loop
{

/// Ein Verfahren, das ein Instrument *Deluxe* macht: der Kern einer Schicht, die einen Koerper traegt.
struct DeluxeMethod
{
    QString core;  ///< der Name des Kerns (`Schicht::kernName`)
    QString was;   ///< was es rechnet, fuer den Hinweis (ein englischer Satz ohne Punkt)
    QString time;  ///< warum es mehr Zeit braucht (ebenso)
};

/// Die Verfahren, die zaehlen — die eine Liste (UF16 a: die Hammer-Saite mit Koerper; DX1 a: dazu die gezupfte Saite mit Koerper).
[[nodiscard]] const std::vector<DeluxeMethod>& deluxeMethods();

/// Das Verfahren der ersten eingeschalteten Schicht, das zaehlt; `nullptr` = das Instrument ist nicht *Deluxe*.
[[nodiscard]] const DeluxeMethod* deluxeOf(const Instrument& instrument);

/// Wie die Marke heisst: „Deluxe“.
[[nodiscard]] QString deluxeTitle();
/// Der Hinweis zur Marke: was das Verfahren rechnet und warum es mehr Zeit braucht.
[[nodiscard]] QString deluxeHint(const DeluxeMethod& method);

}  // namespace lumi::loop
