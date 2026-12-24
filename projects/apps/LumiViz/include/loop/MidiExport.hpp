/**
 * @file MidiExport.hpp
 * @brief Loop: a loop or a channel as a MIDI file (docs/audio/Loop_Konzept.md §4r, stage 35f;
 *        decisions ME2 a to ME4 a, Patrik S302)
 *
 * The inverse of the import (MidiLoop.hpp): turns the loop into a `MidiFile`, which `writeMidi` (MidiWriter.hpp) puts into
 * bytes.
 *
 * - **Format 1** (ME2 a): track 0 carries title, tempo and time signature; one track per channel of the loop with its name.
 *   A channel with notes gets a MIDI channel of its own (10 skipped; with more than 15 some are shared — reported), its
 *   drum patterns play on channel 10, the roles on the keys according to General MIDI. Channels that are switched off are
 *   left out.
 * - **Time** (ME2 a, ME3 a): 960 ticks per quarter, a beat of the loop is a quarter. The clips with all repeats, every note
 *   with swing and offset at the time at which the compute core plays it; a ramp of the tempo lane is written per step as a
 *   level with the mean tempo of the step — that way the times are right at every step.
 * - **Strength** v = round(127 · √loud), 1 … 127 (the inverse of 40 · lg(v / 127) dB); the volume of the pattern and, on
 *   drum clips, the Expression curve of the clip are included.
 * - **Contours** (ME3 a): sustain 64, sostenuto 66, una corda 67, expression 11 (lane of the pattern times curve of the
 *   clip), pitch bend with RPN 0 = *Pitch range* of the instrument; the fader as 7, the pan of the pattern as 10, the
 *   program (ME4 a). A line is sampled every eighth of a beat — that way the import reads it as a line again.
 * - **Texts** (ME4 a): per track `lumiviz:instrument=<Ref>` or `lumiviz:kit=<Ref>`.
 *
 * What MIDI does not carry is dropped and counted (`MidiExportMessages`). Without Qt widgets, without audio engine; it
 * reads the instruments via `holeInstrument` (for *Pitch range*, kind and program).
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/MidiFile.hpp"

#include <QString>
#include <QStringList>

#include <optional>

namespace lumi::loop::midi
{

/// Ticks per quarter of the written file (ME3 a).
inline constexpr int kExportTicksPerQuarter = 960;

/// What the export leaves out (ME3 a). 0 = none of it.
struct MidiExportMessages
{
    int waveClips = 0;          ///< wave clips: MIDI carries no audio
    int effects = 0;            ///< clips with active effects: without them
    int articulations = 0;     ///< notes with articulations (strum direction, palm mute, harmonic …): without them
    int stringBend = 0;         ///< notes with the bend of a string (`Note::bend`): without it
    int otherLanes = 0;       ///< patterns with lanes that MIDI does not carry (vibrato, further switches, lines, breath)
    int sharedChannels = 0;    ///< channels above 15 with notes: they share a MIDI channel with another one

    [[nodiscard]] bool operator==(const MidiExportMessages&) const = default;
};

struct MidiExport
{
    MidiFile file;
    MidiExportMessages messages;
};

/// The loop as a MIDI file; with `onlyChannel` only this channel (it is not left out even if it is switched off). `title`
/// applies if the tags carry none.
[[nodiscard]] MidiExport alsMidi(const Loop& loop, const QString& title = {}, std::optional<int> onlyChannel = std::nullopt);

/// The program according to General MIDI for an instrument (ME4 a): the first in the table `instrumentForProgram` that
/// leads to it; otherwise by its kind (`Instrument::art`); otherwise 0.
[[nodiscard]] int programFor(const QString& instrument);

/// The messages as sentences for the dialog (English, like the interface).
[[nodiscard]] QStringList exportTexts(const MidiExportMessages& messages);

}  // namespace lumi::loop::midi
