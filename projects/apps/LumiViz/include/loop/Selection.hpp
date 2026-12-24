/**
 * @file Selection.hpp
 * @brief Loop: several steps or notes of a pattern at once — copy,
 *        insert, clear, shift (docs/audio/Loop_Konzept.md §4i, stage 13)
 *
 * Pure functions on the model, without a window: the drum editor and the
 * instrument editor call them from their gestures, the tests directly.
 *
 * Patrik's decisions S113:
 * - **V1 a:** inserting in the drum editor **replaces** — where the copy has a
 *   step, there is one afterwards; where it is empty, it is empty afterwards.
 *   Besides that there is adding, which leaves alone what is already set.
 * - **V2 a:** exactly the marked steps count, with their placement relative to
 *   each other. What lies between scattered steps stays untouched.
 * - **V3 a:** if one of the parts hits an edge while shifting, nothing moves.
 *
 * What reaches beyond the end of the pattern when inserting is cut off —
 * and counted, so that the editor can say so.
 */
#pragma once

#include "loop/Loop.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace lumi::loop
{

// --- Steps of a drum kit pattern ---------------------------------------------

/// One step of a track.
struct StepPlace
{
    int lane = 0;
    int step = 0;

    [[nodiscard]] bool operator==(const StepPlace&) const = default;
};

/// Copied steps: each with its placement relative to the first one (smallest track,
/// smallest step of the selection) and its volume — 0 = an empty step that was
/// copied along.
struct StepCopy
{
    struct Part
    {
        int lane = 0;     ///< tracks below the topmost one of the selection
        int step = 0;  ///< steps after the first one of the selection
        double value = 0.0;

        [[nodiscard]] bool operator==(const Part&) const = default;
    };
    std::vector<Part> parts;
    int lanes = 0;    ///< the number of tracks the copy spans
    int steps = 0;  ///< and the number of steps

    [[nodiscard]] bool empty() const { return parts.empty(); }
    [[nodiscard]] bool operator==(const StepCopy&) const = default;
};

/// The topmost track and the first step of the selection — the position where it
/// "starts". Without a selection {0, 0}.
[[nodiscard]] StepPlace startOf(const std::vector<StepPlace>& places);
/// Copy the given steps. Places that do not exist in the pattern do not count.
[[nodiscard]] StepCopy copySteps(const Pattern& pattern, const std::vector<StepPlace>& places);
/// Insert the copy so that its first part lies on `target`. `replace` true
/// (V1 a): every position of the copy is written, the empty ones too;
/// false: only set steps, and only where the target is empty. Returns how many
/// **set** steps of the copy had no room (beyond the end of the pattern or below
/// the last track). `inserted` names the positions the copy occupies at the target.
int insertSteps(Pattern& pattern, const StepCopy& copy, StepPlace target, bool replace,
                     std::vector<StepPlace>* inserted = nullptr);
/// Switch off the given steps. false = none was set.
bool clearSteps(Pattern& pattern, const std::vector<StepPlace>& places);
/// Shift the given steps by tracks and steps: they are taken out and written at
/// the new position (what was there is replaced). If one hits an edge, nothing
/// happens (V3 a). true = shifted, `places` names the new positions.
bool shiftSteps(Pattern& pattern, std::vector<StepPlace>& places, int trackOffset, int stepOffset);
/// Shift the given steps in time **in a circle** (Patrik's request S113, as an
/// operation of its own next to V3 a): what goes beyond the end of the pattern at
/// the back comes in again at the front. `stepsInPattern` is the length of the
/// pattern. true = rotated, `places` names the new positions.
bool rotateSteps(Pattern& pattern, std::vector<StepPlace>& places, int stepOffset, int stepsInPattern);

// --- Notes of an instrument pattern ------------------------------------------

/// A note, identified by step and pitch — unique per pattern.
struct NotePlace
{
    int step = 0;
    int height = 60;

    [[nodiscard]] bool operator==(const NotePlace&) const = default;
};

/// Copied notes: the step of each note counts from the first one of the selection,
/// the pitch stays as it was.
struct NoteCopy
{
    std::vector<Note> notes;
    int steps = 0;  ///< from the first onset to the last end
    /// The deviations of the chords at whose step a copied note starts (stage 24a,
    /// S-W4 a) — steps as for `notes`, from the start of the copy.
    std::vector<Stroke> strokes;

    [[nodiscard]] bool empty() const { return notes.empty(); }
    [[nodiscard]] bool operator==(const NoteCopy&) const = default;
};

/// What did not quite fit when inserting notes.
struct NoteRemainder
{
    int path = 0;       ///< notes that would have started after the end of the pattern
    int shortened = 0;  ///< notes that were cut off at the end of the pattern
};

/// The index of the note in the pattern; -1 = it does not exist.
[[nodiscard]] int findNote(const Pattern& pattern, NotePlace place);
/// Without `timeSpan` the copy reaches from the first note to the end of the
/// last one. With `timeSpan` (from, to in steps — the frame, decision Patrik
/// B3 a, S124) it starts at `from` and reaches to `to`, even if no note lies
/// there; a note that starts before `from` or reaches beyond `to` widens the copy.
[[nodiscard]] NoteCopy copyNotes(const Pattern& pattern, const std::vector<NotePlace>& places,
                                      std::optional<std::pair<int, int>> timeSpan = std::nullopt);
/// Insert the copy from `step`, at its pitches. A note of the pattern on the
/// same step and the same pitch is replaced, all others stay.
/// `stepsInPattern` is the length of the pattern.
NoteRemainder insertNotes(Pattern& pattern, const NoteCopy& copy, int step, int stepsInPattern,
                        std::vector<NotePlace>* inserted = nullptr);
bool deleteNotes(Pattern& pattern, const std::vector<NotePlace>& places);
/// Shift the given notes in time and pitch. If one hits an edge — start or end of
/// the pattern, `kPitchMin`, `kPitchMax` —, nothing happens (V3 a). An unmarked
/// note on the same step and the same pitch is replaced.
bool shiftNotes(Pattern& pattern, std::vector<NotePlace>& places, int stepOffset, int pitchOffset,
                   int stepsInPattern);
/// Shift the given notes in time in a circle, like `rotateSteps`. A note that
/// would then reach beyond the end of the pattern is shortened there (a note ends
/// with its pattern at the latest); `shortened` counts them. true = rotated.
bool rotateNotes(Pattern& pattern, std::vector<NotePlace>& places, int stepOffset, int stepsInPattern,
                int* shortened = nullptr);
/// The deviations of the chords (`Pattern::strokes`, S-W4 a) follow moved
/// notes: `moves` names, per moved note, its place in `previous` and its new
/// step. An entry stays at its step as long as a note that was not moved starts
/// there; the entry of the old step goes along to the new one and replaces one
/// that was there. Then `sanitizeStrokes`.
/// Shifting and rotating do this themselves; the editor calls it when a single
/// note is dragged.
void carryStrokesAlong(Pattern& pattern, const Pattern& previous, const std::vector<std::pair<NotePlace, int>>& moves);

}  // namespace lumi::loop
