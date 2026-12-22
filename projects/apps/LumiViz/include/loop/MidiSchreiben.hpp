/**
 * @file MidiSchreiben.hpp
 * @brief Loop: eine Standard-MIDI-Datei schreiben (docs/audio/Loop_Konzept.md §4r, Stufe 35f; ME2 a, ME3 a, Patrik S302)
 *
 * Die Umkehrung von `liesMidi` (MidiDatei.hpp): aus einer `MidiDatei` die Bytes einer Datei im **Format 1**. Gedeutet wird
 * nichts — was im Loop wohin gehoert, entscheidet der Export (MidiExport.hpp).
 *
 * - **Spur 0** traegt den Titel (Meta 0x03), Tempo (0x51) und Taktart (0x58); die Spur `n` die Stimmen mit `spur == n`,
 *   mit dem Namen und den Texten (0x01) ihrer ersten Stimme (die Texte aller Stimmen der Spur, jeder einmal).
 * - Regler, Pitch Bend und Programme eines Kanals stehen in der Spur seiner ersten Stimme, sonst in Spur 0 — so liest
 *   `liesMidi` sie in derselben Folge zurueck.
 * - Zu einer Zeit: Meta, Tempo und Taktart, Note-Off, Programm, Regler, Pitch Bend, Note-On; innerhalb einer Art in der
 *   Folge der Listen.
 *
 * Fuer eine `MidiDatei`, wie `liesMidi` sie liefert (Format 1, ganze Ticks je Viertel, Noten nach Anfang und Hoehe, keine
 * zwei Noten einer Taste, die sich so ueberlappen, dass die spaetere zuerst endet), gilt `liesMidi(schreibeMidi(d)) == d`.
 *
 * Reines C++ ohne Qt und ohne fremdes Paket.
 */
#pragma once

#include "loop/MidiDatei.hpp"

#include <string>

namespace lumi::loop::midi
{

/// Die Bytes der Datei (Format 1, `ticksJeViertel` gerundet auf 1 … 32767).
[[nodiscard]] std::string schreibeMidi(const MidiDatei& datei);

}  // namespace lumi::loop::midi
