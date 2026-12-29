/**
 * @file BowPlan.hpp
 * @brief Loop: what bow and left hand do in a pattern of a bowed instrument — strings, strokes, double stops, broken
 *        chords (docs/audio/Instrumente_IC_Konzept.md stage 36-8e; decisions Patrik S321: BO26 a to BO28 a)
 *
 * An instrument whose core bows its strings (`InstrumentInfo::bow`) has strings, but no frets: no tabs, no strum, no
 * chord diagrams. It is planned per occurrence like brass (`tonesInClip`), and this plan adds what a player decides:
 *
 * - **String**: the one set at the note (`Note::stringIndex`) if it plays the note, otherwise the highest free one, as
 *   the core chooses it; an open string gives way to a stopped one when the note shakes. A slurred chain lies on one
 *   string.
 * - **Stroke** (BO27 a): every new onset is a stroke; down and up alternate from the start of the pattern, a direction
 *   set at the note (`kDownBow`, `kUpBow`) applies and the alternation goes on from there. *Pizzicato* takes none. A long
 *   note in which the bow turns ends in the other direction, and the next stroke goes on from that (36-8f).
 * - **Double stops** (BO28 a): one bow holds two neighbouring strings. Three or four new notes at once are broken: first
 *   the low ones, then the two high ones, which are held.
 * - **Section** (BO40 a): from two players on the notes of a chord are shared among them. Every note lies on the string it
 *   would have alone, nothing is broken and nothing is out of reach; two notes may lie on the same string.
 * - What does not work that way sounds anyway and carries its reason (`BowObstacle`), which the editor shows as "!".
 *
 * The next note on the same string ends the ring of the one before it, within the clip.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Info.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"  // SlurObstacle

#include <cstddef>
#include <vector>

namespace lumi::loop
{

/// How long after the low notes of a broken chord the two high ones start, in ms (set by Claude, no source — *Open*); at
/// most half of the shortest note of the chord.
inline constexpr double kBowBreakMs = 120.0;

/// Why a note does not sound the way it is written (BO28 a).
enum class BowObstacle : int
{
    Nothing = 0,
    Range,       ///< no string plays this pitch — it stays silent
    NoString,    ///< every string that plays it is taken by another note — it sounds beside them
    Reach,       ///< the bow would have to hold more than two strings, or two that are not neighbours
    SlurStyle,   ///< it wants to slur, but it or the note before it is not *Arco*
    SlurString,  ///< it wants to slur, but no string plays the whole chain
    SlurBroken,  ///< it wants to slur, but the note before it is a low one of a broken chord: the bow has left it
};

/// The plan of one note.
struct BowNote
{
    int stringIndex = -1;                       ///< the string (`BowInfo::strings`); −1 = none, the core chooses
    bool stroke = false;                        ///< a stroke of the bow starts here
    Direction direction = Direction::Down;      ///< of its stroke; for a slurred note that of the chain
    SlurObstacle slur = SlurObstacle::Nothing;  ///< why it does not slur, from the pattern (like brass)
    BowObstacle obstacle = BowObstacle::Nothing;
    bool cut = false;         ///< a low note of a broken chord: it is left when the high ones start
    bool late = false;        ///< a high note of a broken chord
    double breakMost = 0.0;   ///< in a broken chord: the longest delay of the high notes in steps
    int next = -1;            ///< the note that starts next on the same string in the pattern
    std::vector<int> turnsMs;  ///< where the bow turns within the stroke that starts here, ms from its start (`bowedClip`)

    [[nodiscard]] bool operator==(const BowNote&) const = default;
};

struct BowPlan
{
    std::vector<BowNote> notes;      ///< per note of the pattern
    std::vector<int> previous;       ///< per note the one it is slurred to, otherwise −1 (`slursInPattern`)
    std::vector<int> successors;     ///< the inverse
    std::vector<int> firstOnString;  ///< per string its first note in the pattern, otherwise −1

    [[nodiscard]] bool operator==(const BowPlan&) const = default;
};

/// The way of bowing of a note as a bit of `kBowStyles`; 0 = *Arco*.
[[nodiscard]] inline int bowStyleOf(const Note& note)
{
    return note.articulations & kBowStyles;
}

/// The plan of a (sanitized) pattern; empty lists without a bow. Without a tempo it knows no turns: `bowedClip` adds them.
[[nodiscard]] BowPlan planBow(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info);

/// A clip as the bow plays it: the plan, and the pattern with the times of the broken chords and without pedals.
struct BowedClip
{
    BowPlan plan;
    std::vector<Pattern> rounds;  ///< one for all repeats, or one per repeat if the tempo changes a broken chord

    [[nodiscard]] bool on() const { return !rounds.empty(); }
    /// The pattern of a repeat; `written` without a bow.
    [[nodiscard]] const Pattern& at(const Pattern& written, int round) const
    {
        if (rounds.empty()) return written;
        return rounds[rounds.size() == 1 ? 0 : static_cast<std::size_t>(round)];
    }
    /// For `tonesInClip`; null without a bow.
    [[nodiscard]] const BowPlan* planned() const { return on() ? &plan : nullptr; }
};
/// `clip` as in `tonesInClip`: its expression moves the turns. They are those of the first repeat.
[[nodiscard]] BowedClip bowedClip(const Loop& loop, const Pattern& pattern, int repeats, int startBar, const InstrumentInfo& info,
                                  const LoopClip* clip = nullptr);

}  // namespace lumi::loop
