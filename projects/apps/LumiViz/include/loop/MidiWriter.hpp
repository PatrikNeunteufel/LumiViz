/**
 * @file MidiWriter.hpp
 * @brief Loop: write a standard MIDI file (docs/audio/Loop_Konzept.md §4r, stage 35f; ME2 a, ME3 a, Patrik S302)
 *
 * The inverse of `readMidi` (MidiFile.hpp): turns a `MidiFile` into the bytes of a file in **format 1**. Nothing is
 * interpreted — what goes where in the loop is decided by the export (MidiExport.hpp).
 *
 * - **Track 0** carries the title (Meta 0x03), tempo (0x51) and time signature (0x58); track `n` carries the voices with
 *   `lane == n`, with the name and the texts (0x01) of their first voice (the texts of all voices of the track, each once).
 * - Controllers, pitch bend and programs of a channel are in the track of its first voice, otherwise in track 0 — that way
 *   `readMidi` reads them back in the same order.
 * - At one time: meta, tempo and time signature, note-off, program, controllers, pitch bend, note-on; within a kind in the
 *   order of the lists.
 *
 * For a `MidiFile` as delivered by `readMidi` (format 1, whole ticks per quarter, notes by start and pitch, no two
 * notes of a key overlapping such that the later one ends first), `readMidi(writeMidi(d)) == d` holds.
 *
 * Pure C++ without Qt and without third-party packages.
 */
#pragma once

#include "loop/MidiFile.hpp"

#include <string>

namespace lumi::loop::midi
{

/// The bytes of the file (format 1, `ticksPerQuarter` rounded to 1 … 32767).
[[nodiscard]] std::string writeMidi(const MidiFile& file);

}  // namespace lumi::loop::midi
