/**
 * @file StringPlan.hpp
 * @brief Loop: which string a note plays and when the next one on
 *        the same string damps it (docs/audio/Saiten_Konzept.md, stage
 *        23b; decisions Patrik S132: S-M2 a, S-M2b, S-M3 a, S-A1 a)
 *
 * Two steps:
 *
 * - `gripNotes` selects the string for each note of a pattern — by the rule of the
 *   pattern (*Per chord* or *Follow hand*), unless the note carries a
 *   reachable one. This depends only on the pattern and the strings.
 * - `tonesInChannel` turns this into a tone (`ToneSpec`) per **occurrence** of a note in a
 *   channel: with string and the end at which the next note
 *   on the same string starts — across the repeats of a clip, across
 *   clips of the same pattern in the channel and across the end of the pass
 *   (the loop repeats).
 *
 * `Loop::soundNames` and `plane` both compute with this; that way the names
 * of the sounds and the beats match. No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/Info.hpp"  // InstrumentLookup (HT5 a); brings in StringSets.hpp

#include <vector>

namespace lumi::loop
{

/// A tone damped by the next note on the same string fades out for this
/// long — it is silent when that note is struck (S-M3 a; the number chosen by
/// Claude).
inline constexpr int kDampOutMs = 5;

/// How a note is gripped.
struct Handle
{
    int stringIndex = -1;         ///< the position in `StringSet::empty`
    int fret = 0;           ///< from the capo; only with `playable` in 0 … `kFretsMax`
    /// false: not reachable on any free string (too low, too high, more notes
    /// at once than strings). The note sounds anyway, on the next best
    /// string — it damps no other note and is damped by none.
    bool playable = false;
    /// A flageolet (stage 24b, S-W7 a): the partial that sounds; 1 = none.
    /// For a natural one `fret` is 0 (the hand does not fret), for an
    /// artificial one it is the fretted fret.
    int partial = 1;
    /// Stage 25b (S-L1 a): with *Legato* or *Slide* the note it comes from —
    /// its slot in the pattern; −1 = none. It lies on the same string.
    int previous = -1;
    /// The note carries *Legato* or *Slide* but has no previous note on a
    /// string on which both are playable — it is struck normally (shown with "!").
    bool connectionMissing = false;

    [[nodiscard]] bool operator==(const Handle&) const = default;
};

/// A chain of connected notes on one string (stage 25b, S-L1 a): the first
/// is struck, the others come by legato or slide from the respective
/// previous one. Slots in the pattern, in the order of the chain.
struct Chain
{
    std::size_t header = 0;
    std::vector<std::size_t> members;  ///< without the head; empty = a single note

    [[nodiscard]] bool operator==(const Chain&) const = default;
};
/// The chains of a pattern from its grips: one chain (even of a single note) for each note that
/// does not come from another one, in the order of the heads.
[[nodiscard]] std::vector<Chain> chainsInPattern(const Pattern& pattern, const std::vector<Handle>& grips);
/// Turn the tone of the head into the chain (stage 25b, S-L1 a, S-L2 a): `contour` per
/// link (ms from the onset of the head, the pitch, slide or legato),
/// `bend` from the bends of all notes of the chain, `durationMs` up to the end of the
/// last link. The times as in planning: steps times step length,
/// with swing. For a single note only its bend. With the tempo lane (SPT-3) at the position
/// of repeat `round` of a clip from `startBar`; without a lane neither has any effect.
void setChain(ToneSpec& tone, const Loop& loop, const Pattern& pattern, const Chain& chain, int startBar = 0,
                int round = 0);

/// For each note of the pattern (in its order) the grip. Without strings: only
/// empty grips. The pattern must be sanitized (`Loop::sanitize`).
///
/// The notes are grouped by their onset. Notes struck on the same step
/// get different strings; strings of notes that are still
/// held are occupied. Among the possibilities, what counts first is how
/// many are reachable; then for notes with *Harmonic* the flageolet (a
/// natural one before an artificial one, the smaller n first — S-W7 a); then
/// the smallest distance of the fretted frets (open strings and natural
/// flageolets do not count); with *Per chord* after that the lowest placement, with
/// *Follow hand* after that the proximity to the placement of the previous stroke, then the
/// lowest. A note with *Harmonic* that cannot be formed as a flageolet
/// anywhere is not reachable and sounds as an ordinary tone.
[[nodiscard]] std::vector<Handle> gripNotes(const Pattern& pattern, const StringSet& strings);

/// How a note is struck (stage 24b, S-W2 a to S-W4 a, S-W10 a).
struct StrokePlan
{
    Direction direction = Direction::Down;
    /// How much later than its step it is struck, in ms: with Down the
    /// first string of the chord in the order on the instrument comes first, with Up
    /// the last; later by *Spread* for each string in between (S-W12 a: the
    /// interval between two neighboring strings).
    double offsetMs = 0.0;

    [[nodiscard]] bool operator==(const StrokePlan&) const = default;
};
/// For each note of the pattern (in its order) the stroke — from the
/// deviation of its chord (`Pattern::strokes`) or from Strum of the pattern
/// (Spread, pattern of the hand at its position). *Together*: no offset,
/// direction Down. Without strings: only Down without offset.
[[nodiscard]] std::vector<StrokePlan> planStrokes(const Pattern& pattern, const StringSet& strings,
                                                  const std::vector<Handle>& grips, int beatsPerBar,
                                                  int stepsPerBeat);

/// A tone as planning sets it: the spec (`ToneSpec`, it makes the
/// sound and its name) and how long after its step it is struck.
struct PlannedTone : ToneSpec
{
    double offsetMs = 0.0;  ///< Strum (stage 24b) — not in the name
    /// Stage 25c (S-L12 a): for the head of a chain the tone of the string across the whole
    /// chain (`TonePart::Following`, with contour and bend: the string and every layer with
    /// *Follow string*, since 25c-4) — it is struck with the head; the tone above then
    /// plays only the layers with *Own note*. Empty = none.
    std::vector<ToneSpec> extra{};
};

/// The tones of a clip: `[repeat][note]`.
using ClipTones = std::vector<std::vector<PlannedTone>>;

/// For each clip of the channel (in its order) the tones — empty for a clip
/// whose pattern does not play an instrument with strings or is missing. Without `strings`
/// (empty function) all empty. Since stage 24b with direction, offset and the
/// articulations; a note with *Let ring* is held until the next one on
/// its string damps it.
[[nodiscard]] std::vector<ClipTones> tonesInChannel(const Loop& loop, std::size_t channel, const InstrumentLookup& strings);

}  // namespace lumi::loop
