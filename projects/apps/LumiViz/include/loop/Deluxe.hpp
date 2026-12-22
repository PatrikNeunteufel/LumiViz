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
struct DeluxeVerfahren
{
    QString kern;  ///< der Name des Kerns (`Schicht::kernName`)
    QString was;   ///< was es rechnet, fuer den Hinweis (ein englischer Satz ohne Punkt)
    QString zeit;  ///< warum es mehr Zeit braucht (ebenso)
};

/// Die Verfahren, die zaehlen — die eine Liste (UF16 a: die Hammer-Saite mit Koerper; DX1 a: dazu die gezupfte Saite mit Koerper).
[[nodiscard]] const std::vector<DeluxeVerfahren>& deluxeVerfahren();

/// Das Verfahren der ersten eingeschalteten Schicht, das zaehlt; `nullptr` = das Instrument ist nicht *Deluxe*.
[[nodiscard]] const DeluxeVerfahren* deluxeVon(const Instrument& instrument);

/// Wie die Marke heisst: „Deluxe“.
[[nodiscard]] QString deluxeTitel();
/// Der Hinweis zur Marke: was das Verfahren rechnet und warum es mehr Zeit braucht.
[[nodiscard]] QString deluxeHinweis(const DeluxeVerfahren& verfahren);

}  // namespace lumi::loop
