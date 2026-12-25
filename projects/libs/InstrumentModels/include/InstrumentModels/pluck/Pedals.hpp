/**
 * @file Pedals.hpp
 * @brief InstrumentModels, core `pluckedString`: the pedals of the harp (K2 F-6 a; from IC, since 34k-7d-4 without the
 *        performance of algorithm version 1 — the key range comes as two keys)
 *
 * Seven pedals each tune one natural-note class (C D E F G A B) across all octaves: −1 ♭, 0 ♮, +1 ♯ (Wikipedia, report
 * only). The diagram is a passage lane with switch points; the program suggests it from the notes, the user
 * can change it (enharmonic choice); what is not playable with the diagram is marked. Glissando and bisbigliando
 * read it. The change time of a pedal is open (no source) — the suggestion puts the switch point at the start of
 * the note that needs it. The group *Pedals* of the table (34k-7d-6; PD1 a, TM2 a) carries a fixed diagram.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <array>
#include <vector>

namespace lumi::core_models::pluck
{

/// A pedal diagram: position per natural note C, D, E, F, G, A, B (index 0 … 6).
using Pedals = std::array<int, 7>;

/// A switch point of the pedal lane.
struct PedalPoint
{
    double fromS = 0.0;
    Pedals pedals{0, 0, 0, 0, 0, 0, 0};
};

/// A note of a passage: plucked from `abS` on.
struct PedalNote
{
    double fromS = 0.0;
    int note = 60;
};

/// A white key (a natural note)?
[[nodiscard]] bool isNaturalNote(int note);
/// The position of the pedal of a natural note (0 if `naturalNote` is not one).
[[nodiscard]] int pedalOf(int naturalNote, const Pedals& p);

/// The pitches of all strings of the harp (natural notes in `noteMin` … `noteMax`) under the diagram.
[[nodiscard]] std::vector<int> harpStrings(int noteMin, int noteMax, const Pedals& p);
/// The strings (as natural-note index 0 … 6) that give the pitch `note` under the diagram — two: bisbigliando possible.
[[nodiscard]] std::vector<int> stringsFor(int note, const Pedals& p);
/// Playable under the diagram?
[[nodiscard]] bool playable(int note, const Pedals& p);
/// GS-5-5 (GS14 a): the string (its natural note) that plays `note` under the diagram, on a harp with the key range
/// `noteMin` … `noteMax` (PD3 a: first ♮, then ♯, then ♭). If the note is not playable, the string of its key (KQ22 a:
/// a black key on the string below in ♯, on the lowest string in ♭). The core selects this way (`playedHarpString`),
/// and so the planning finds the end of *Let ring*.
[[nodiscard]] int playedNaturalNote(int note, const Pedals& p, int noteMin, int noteMax);
/// A glissando from `from` to `to`: the pitches of all strings in between under the diagram (in playing direction).
[[nodiscard]] std::vector<int> glissandoNotes(int noteMin, int noteMax, int from, int to, const Pedals& p);
/// A diagram under which all `notes` are playable, with the fewest pedals other than ♮ (in a tie the first one in the
/// search); `ok` false if there is none (then the best one with the most notes).
[[nodiscard]] Pedals suggestedPedals(const std::vector<int>& notes, bool* ok = nullptr);
/// The pedal lane for a passage: the suggestion runs through the notes in time and sets a switch point where a
/// note is not playable with the diagram so far (only the necessary pedal changes).
[[nodiscard]] std::vector<PedalPoint> suggestedPedalLane(const std::vector<PedalNote>& notes);

}  // namespace lumi::core_models::pluck
