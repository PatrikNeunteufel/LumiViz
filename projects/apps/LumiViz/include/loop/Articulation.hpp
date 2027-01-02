/**
 * @file Articulation.hpp
 * @brief Loop: the articulations of a string instrument — strum and the
 *        articulations of a note (docs/audio/Saiten_Konzept.md, stage 24a;
 *        decisions Patrik S134: S-W2 a, S-W3 a, S-W4 a, S-W6 a)
 *
 * **Strum** (S-W2 a) is a default on the pattern: the offset of the strings
 * (*Spread*) and the pattern of the hand (*Hand*, S-W3 a) — for each position of a bar
 * a stroke down or up. A new pattern gets the default of the
 * instrument (`StringSet::strum`). A chord — the notes struck on the same
 * step — can deviate: a `Stroke` in the list of the pattern
 * (S-W4 a).
 *
 * The **articulations** belong to the note (S-W4 a: what concerns a string
 * is on the note; what concerns the hand is on the point in time).
 *
 * Only the model is here — how it sounds and when it is struck is computed
 * only in stages 24b and 24c. No Qt widget, no audio engine.
 */
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1String>
#include <QString>

#include <optional>

#include <vector>

namespace lumi::loop
{

/// The direction of a stroke of the hand.
enum class Direction : int
{
    Down = 0,   ///< Down: the low string first
    Up = 1,  ///< Up: the high string first
};

/// The grid of the hand (S-W3 a): how densely the positions of a bar at which it
/// moves down and up are spaced.
enum class HandGrid : int
{
    Strike = 0,        ///< *Beat*
    HalfBeat = 1,  ///< *1/2 beat* — the default (chosen by Claude: eighths in 4/4)
    Step = 2,       ///< *Step*
};

/// Spread: the interval between two neighboring strings in a stroke, in ms
/// (S-W12 a) — the default from Freire 2018 (SMC, Table 6, p. 547:
/// strummed on six strings 8–11 ms per string, "adagio"), the limit chosen by
/// Claude (a slowly arpeggiated chord).
inline constexpr double kDefaultSpreadMs = 8.0;
inline constexpr double kSpreadMaxMs = 100.0;
/// The pattern of the hand carries at most this many positions: one bar in the
/// finest grid (`kGridMax` beats with `kGridMax` steps each).
inline constexpr int kHandPositionsMax = 256;

/// Strum: the default of a pattern — and of an instrument for new patterns.
struct Strum
{
    double spreadMs = kDefaultSpreadMs;  ///< Spread: from one string to the next, 0 … `kSpreadMaxMs`
    HandGrid grid = HandGrid::HalfBeat;
    /// For each position of a bar the direction; a position beyond the end alternates
    /// (even positions Down, odd ones Up). Empty = *Alternate*. When sanitized, this holds
    /// nothing that alternates anyway (`sanitizeStrum`).
    std::vector<Direction> hand;

    [[nodiscard]] bool operator==(const Strum&) const = default;
};

/// The direction at a position of the hand: the one set or the alternating one.
[[nodiscard]] inline Direction directionAtPosition(const Strum& strum, int position)
{
    if (position >= 0 && position < static_cast<int>(strum.hand.size())) return strum.hand[static_cast<std::size_t>(position)];
    return position % 2 == 0 ? Direction::Down : Direction::Up;
}
/// The number of positions a bar has in the grid of the hand.
[[nodiscard]] int handPositions(HandGrid grid, int beatsPerBar, int stepsPerBeat);
/// The position of the hand on which a step of the pattern is struck — if it lies
/// between two positions, the previous one (chosen by Claude, S-W3 a).
[[nodiscard]] int handPositionOf(HandGrid grid, int step, int beatsPerBar, int stepsPerBeat);
/// Clamps the values to their limits; the pattern of the hand at most `positions` long, and
/// what alternates anyway is dropped from the end.
void sanitizeStrum(Strum& strum, int positions = kHandPositionsMax);

/// How the grid is written in a file: `beat`, `halfBeat`, `step`.
[[nodiscard]] QLatin1String handGridName(HandGrid grid);
/// If missing or unknown: `halfBeat`.
[[nodiscard]] HandGrid handGridFromName(const QString& name);
/// The pattern of the hand as text, `D` or `U` per position; and back — any
/// other character counts as the alternating direction at that position.
[[nodiscard]] QString handAsText(const std::vector<Direction>& hand);
[[nodiscard]] std::vector<Direction> handFromText(const QString& text);
/// Strum in a file (`.lvloop` on the pattern, `.lvinst` under `strings`):
/// `spread` in ms, `hand` the grid, `pattern` the pattern of the hand (only if
/// there is one). Values are read unsanitized — the reader sanitizes.
[[nodiscard]] QJsonObject strumAsJson(const Strum& strum);
[[nodiscard]] Strum strumFromJson(const QJsonObject& o);

/// How a chord that deviates from the pattern is struck (S-W4 a).
enum class StrokeKind : int
{
    Hand = 0,      ///< *Follow hand*: the direction of the position — then only the offset deviates
    Down = 1,        ///< *Down*
    Up = 2,       ///< *Up*
    Together = 3,  ///< *Together*: all strings at once
};

/// The deviation of a chord: at the step on which its notes are struck.
struct Stroke
{
    int step = 0;
    StrokeKind kind = StrokeKind::Hand;
    double spreadMs = -1.0;  ///< −1 = like the pattern, otherwise 0 … `kSpreadMaxMs`

    /// Does it deviate at all? An entry that is "like the pattern" in both is dropped.
    [[nodiscard]] bool deviates() const { return kind != StrokeKind::Hand || spreadMs >= 0.0; }
    [[nodiscard]] bool operator==(const Stroke&) const = default;
};

/// How the kind is written in a file: `hand`, `down`, `up`, `together`.
[[nodiscard]] QLatin1String strokeKindName(StrokeKind kind);
/// Unknown: `hand`.
[[nodiscard]] StrokeKind strokeKindFromName(const QString& name);

/// The articulations of a note (S-W1 a, first stage) as bits of
/// `Note::articulations`; freely combinable (chosen by Claude).
enum Articulation : int
{
    kPalmMute = 1,  ///< *Palm mute*: the heel of the hand damps at the bridge
    kLetRing = 2,   ///< *Let ring*: sounds until the next note on the same string
    kTapping = 4,   ///< *Tapping*: struck at the fret
    kHarmonic = 8,  ///< *Harmonic*: a flageolet (S-W7 a)
    // --- second stage (stage 25a, S-L1 a): on the target note, which comes from the previous
    // note on the same string and is not struck
    kLegato = 16,  ///< *Legato*: hammer-on (higher) or pull-off (lower) — named by the direction
    kSlide = 32,   ///< *Slide*: glides from the previous note on the same string
    // --- Stage 34m-8 (BW1 a, BW2 a): blown notes, on a core with `blownArticulation`
    kFall = 64,    ///< *Fall*: at the end the lip glides downward
    kDoit = 128,   ///< *Doit*: at the end the lip glides upward
    kGrowl = 256,  ///< *Growl*: sung into the tone
    // --- Stage 34m-10h-3 (BH1 a): like Legato and Slide on the target note, but only on a blown instrument
    kSoft = 512,  ///< *Soft tongue*: slurred with a soft attack of the tongue
    // --- S304 (31g, RG2 a): only on an instrument with two manuals (`hasManuals`)
    kUpperManual = 1024,  ///< *Manual: Upper*: the note is on the upper manual; without the bit on the lower one
    // --- stage 36-8e (BO26 a, BO27 a): only on a bowed instrument (`InstrumentInfo::bow`). *Bowing*: at most one of
    // the four, without one *Arco*; *Stroke*: at most one of the two, without one the strokes alternate
    kSpiccato = 2048,
    kTremolo = 4096,
    kColLegno = 8192,
    kPizzicato = 16384,
    kDownBow = 32768,
    kUpBow = 65536,
    // --- stage 37-8e (RO24 a): only where the core reads them (`InstrumentInfo::blownWays`), freely combinable
    kStaccato = 131072,       ///< *Staccato*: short, the tongue ends the note
    kSlap = 262144,           ///< *Slap*: the tongue pulls the reed off and lets it snap back; starts anew
    kFlutterTongue = 524288,  ///< *Flutter tongue*
    kSubtone = 1048576,       ///< *Subtone*: soft and dark
};
/// The bits of tongue and sound on a reed instrument (37-8e).
inline constexpr int kReedArticulations = kStaccato | kSlap | kFlutterTongue | kSubtone;
/// The ways of bowing and the set stroke directions (36-8e); each group is mutually exclusive.
inline constexpr int kBowStyles = kSpiccato | kTremolo | kColLegno | kPizzicato;
inline constexpr int kBowDirections = kDownBow | kUpBow;
/// All bits this program knows — others are dropped when reading.
inline constexpr int kAllArticulations =
    kPalmMute | kLetRing | kTapping | kHarmonic | kLegato | kSlide | kFall | kDoit | kGrowl | kSoft | kUpperManual | kBowStyles | kBowDirections |
    kReedArticulations;
/// The bits of a blown note (34m-8); Fall and Doit are mutually exclusive.
inline constexpr int kBlown = kFall | kDoit | kGrowl;
/// The bits that connect a note to the previous one on its string.
inline constexpr int kConnected = kLegato | kSlide;
/// … and those that slur a blown note to the previous one (34m-10h-3, BH1 a); they are mutually exclusive.
inline constexpr int kSlurred = kLegato | kSlide | kSoft;

/// A point of the curve of a bend (stage 25a, S-L2 a).
struct BendPoint
{
    double time = 0.0;       ///< Fraction of the note length, 0 … 1 — if the note gets longer, the bend stretches
    double semitones = 0.0;  ///< the bend above the fretted tone, 0 … `kBendSemitonesMax`, in quarters

    [[nodiscard]] bool operator==(const BendPoint&) const = default;
};
/// The most a bend can bend (S-L15 b: four semitones, two whole tones — previously
/// three under S-L2 a) — and in which grid (quarter tones).
inline constexpr double kBendSemitonesMax = 4.0;
inline constexpr double kBendGrid = 0.25;
/// A curve carries at most this many points (chosen by Claude: the templates
/// need four, a drawn curve rarely more than eight).
inline constexpr int kBendPointsMax = 16;

/// Clamps the values to their limits, snaps the bend to the grid, sorts by time;
/// the same time twice: the later point applies (it is the jump); at most
/// `kBendPointsMax`. If the curve bends nowhere, it is empty — no bend.
void sanitizeBend(std::vector<BendPoint>& bend);
/// The bend at time `time` (fraction of the note), linear between the points;
/// before the first the first, after the last the last; without points 0.
[[nodiscard]] double bendAt(const std::vector<BendPoint>& bend, double time);
/// The templates of a bend (stage 26d, S-L2 a, S-L3 a F): they write points —
/// the curve is saved, not the name.
enum class BendTemplate : int
{
    None = 0,       ///< None: no bend
    Bend,            ///< up and held
    BendRelease,     ///< Bend and release: up, held, back
    PreBend,         ///< Pre-bend: struck already bent, held
    PreBendRelease,  ///< Pre-bend and release: struck bent, then back
};
/// The points of a template with this height (semitones, on the grid, up to
/// `kBendSemitonesMax`). The times are chosen by Claude (S137): Bend rises in the
/// first third of the note; Bend and release rises until 0.3, holds until 0.6, is back at
/// 0.9; Pre-bend and release holds until 0.5 and is back at 0.8.
[[nodiscard]] std::vector<BendPoint> bendTemplate(BendTemplate kind, double semitones);
/// The template whose shape the curve has (whatever its height); nothing = a shape of its own.
[[nodiscard]] std::optional<BendTemplate> bendTemplateOf(const std::vector<BendPoint>& bend);
/// The highest bend of a curve; 0 = no bend.
[[nodiscard]] double bendHeight(const std::vector<BendPoint>& bend);
/// How the height of a bend is written, in whole tones as in tabs: "½" (one
/// semitone), "full" (two), "1½" (three), "2" (four); eighths and quarters in between ("¼", "¾", "1¼").
[[nodiscard]] QString bendText(double semitones);

/// The bend in the `.lvloop` (since version 10): per point `[time, semitones]`.
/// Values are read unsanitized — the reader sanitizes.
[[nodiscard]] QJsonArray bendAsJson(const std::vector<BendPoint>& bend);
[[nodiscard]] std::vector<BendPoint> bendFromJson(const QJsonArray& values);

}  // namespace lumi::loop
