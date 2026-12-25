/**
 * @file TimeLane.hpp
 * @brief Loop: the lanes over time — pedals, Expression, Vibrato, Pitch
 *        and the switches of the sound articulations (docs/audio/Spielweisen_Konzept.md,
 *        stage 28a; decisions Patrik S139/S140: SF5 d, SK1 a to SK8 a)
 *
 * An instrument pattern carries five **control lanes** (SF3 a, SF5 d) and the
 * **switches** of its sound articulations (SF8 a) — the controls of a keyboard
 * over time, in steps of the pattern. A clip additionally carries an
 * **Expression** contour in bars from its start (SK8 a), multiplied by the lane of the
 * pattern.
 *
 * An empty lane is the default of the instrument: no pedal, Expression 1,
 * Vibrato and Pitch from the layer. Only the model is here — how it sounds
 * is computed by stages 28b and 28c. No Qt widget, no audio engine.
 *
 * `Lane` is already the name of the track of a drum kit in the loop; hence `TimeLane`.
 */
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1String>
#include <QString>

#include <array>
#include <cmath>
#include <vector>

namespace lumi::loop
{

/// A point of a lane: a value at a position. In the pattern the position counts
/// in steps, on the clip in bars, each with a fraction.
struct LanePoint
{
    double position = 0.0;
    double value = 0.0;

    [[nodiscard]] bool operator==(const LanePoint&) const = default;
};

/// A lane carries at most this many points (chosen by Claude: a limit
/// for the file — a pattern of 64 bars with 16 points per bar needs 1024).
inline constexpr int kTimeLanePointsMax = 4096;

/// The five control articulations (SF3 a), in the order of the lanes in the editor
/// (sketch §1a).
enum class ControlLane : int
{
    Sustain = 0,    ///< Pedal: notes keep sounding until it is released
    Sostenuto = 1,  ///< Pedal: only the notes sounding when it is pressed are held
    Expression = 2, ///< Strength over time, 0 … 1 (SK4 a)
    Vibrato = 3,    ///< Depth over time, in cents (SF4 a)
    Pitch = 4,      ///< Pitch over time, in semitones (SK3 a)
};
inline constexpr int kControlLanes = 5;
inline constexpr std::array<ControlLane, kControlLanes> kAllControlLanes{
    ControlLane::Sustain, ControlLane::Sostenuto, ControlLane::Expression, ControlLane::Vibrato, ControlLane::Pitch};

/// The limits of the values: pedals and Expression 0 … 1, Vibrato in cents like
/// `vibratoDepth` of a layer, Pitch as far as the largest *Pitch range*
/// reaches (SK3 a: the limit of the instrument applies only when computing).
inline constexpr double kVibratoCentMax = 100.0;
inline constexpr double kPitchSemitonesMax = 24.0;
[[nodiscard]] double laneMin(ControlLane lane);
[[nodiscard]] double laneMax(ControlLane lane);
/// The depth of the vibrato "as the layer": the default of the Vibrato lane (SV1 a). The lane
/// itself never carries this value; in the contour of a tone (`TonePoint::cent`) it stands where the
/// lane has no point yet — the layer uses its own depth there.
inline constexpr double kVibratoOfLayer = -1.0;
/// The default of a control lane (SV1 a): it applies up to the first point — pedals 0 (up),
/// Expression 1, Pitch 0, Vibrato the depth of the layer (`kVibratoOfLayer`).
[[nodiscard]] double laneDefault(ControlLane lane);
/// What the lane is called in a file: `sustain`, `sostenuto`, `expression`,
/// `vibrato`, `pitch`.
[[nodiscard]] QLatin1String controlLaneName(ControlLane lane);
/// The level of an expression `e` in dB (SK9 a: e², that is 40 · lg e); at 0 −∞.
[[nodiscard]] inline double expressionDb(double e)
{
    return 40.0 * std::log10(e);
}

/// The limits of a switch in the file (SR2 a, S273): a safeguard, not a range — it is rounded and clamped when read
/// according to the range of the core (`CoreSwitch::from`, `to`, `integer`); until S273 integer from −1 to 1 (GS-5-3,
/// GS12 a).
inline constexpr double kSwitchMin = -16.0;
inline constexpr double kSwitchMax = 16.0;

/// A switch of a sound articulation over time (SF8 a), such as *Una corda*:
/// on (1) or off (0) from each position; since GS-5-3 (GS12 a) also −1 — the pedals
/// of the harp are at ♭ (−1), ♮ (0) or ♯ (1). Identified by name; which ones
/// exist is determined by the instrument designs (from the hammer string on); what a switch takes from it
/// is stated by the core (`CoreSwitch`).
struct SwitchLane
{
    QString kind;  ///< the name in the file, such as `unaCorda`
    std::vector<LanePoint> points;

    [[nodiscard]] bool operator==(const SwitchLane&) const = default;
};

/// The limits of a line of the core in the file (34m-10e, AT3-1 a): a safeguard as for the switches — it is clamped
/// when read according to the range of the core (`CoreLineSpec::from`, `to`).
inline constexpr double kLineMin = -100000.0;
inline constexpr double kLineMax = 100000.0;

/// Since version 21 (34m-10e, AT3-1 a): a line read by the core of an instrument, such as *Breath* (`breath`) and *Lip*
/// (`lip`) for brass — by name like a switch, but linear between the points like the control lanes (SV1 a, SV2 a);
/// what it means and which range it has is stated by the core (`CoreLineSpec`).
struct LineLane
{
    QString name;  ///< the name in the file, such as `breath`
    std::vector<LanePoint> points;

    [[nodiscard]] bool operator==(const LineLane&) const = default;
};

/// Since version 22 (34m-10f-2, AZ1 a): a breath mark lasts this long if nothing else is set — the shortest
/// inhalation pause after Fuks 1998 (reed; report lippe-rohr/recherche/2026-12-17_S281 §4).
inline constexpr double kDefaultBreathDurationS = 0.3;
/// The limits of the duration of a breath mark (chosen by Claude, S281: from a snatched to a long breath).
inline constexpr double kBreathDurationMinS = 0.05;
inline constexpr double kBreathDurationMaxS = 5.0;
/// The shortest a note before a breath mark becomes (chosen by Claude, S281): if it is shorter than the breath, its
/// onset stays audible.
inline constexpr int kBreathNoteMinMs = 30;
/// 34m-10f-8 (EA1 a): the least a mark breathes in (chosen by Claude, S284: 5 % of the air supply — below that it is
/// no longer a breath).
inline constexpr double kBreathAmountMin = 0.05;

/// Since version 22 (34m-10f-2, AZ1 a), with an amount since version 23 (34m-10f-8, EA1 a): a breath mark. In the file
/// a triple `[step, duration, amount]`, always written; a pair (version 22) breathes in fully.
struct BreathMark
{
    double position = 0.0;                ///< in steps of the pattern
    double duration = kDefaultBreathDurationS;  ///< Seconds: the note before the mark ends this long before it, the
                                                ///< player fills up for this long
    double amount = 1.0;                 ///< the share of the air supply (*Lungs*) that the player breathes in
                                         ///< (`kBreathAmountMin` … 1)

    [[nodiscard]] bool operator==(const BreathMark&) const = default;
};
/// 34m-10f-8: the breath marks sanitized — in the pattern from 0 to before the end `steps` (without an end: any
/// position), duration and amount within their limits, ordered by position, one per position (the later one applies).
void sanitizeBreath(std::vector<BreathMark>& breath, double steps);

/// The lanes of an instrument pattern.
struct TimeLanes
{
    std::array<std::vector<LanePoint>, kControlLanes> controller{};
    std::vector<SwitchLane> switchControl;
    std::vector<LineLane> lines;  ///< since version 21, ordered by name
    /// Since version 22 (34m-10f-2, AZ1 a): the breath marks (`BreathMark`). Every note that is struck before the mark
    /// and sounds into the breath ends before the mark by the duration (the note itself stays, `breathMs` in
    /// PedalPlan.hpp). A mark at the start of the pattern applies at the end of the previous repeat (and at the end of
    /// the clip). One per position; in the file `breaths` in `lanes`, always written
    std::vector<BreathMark> breath;

    [[nodiscard]] std::vector<LanePoint>& from(ControlLane lane) { return controller[static_cast<std::size_t>(lane)]; }
    [[nodiscard]] const std::vector<LanePoint>& from(ControlLane lane) const
    {
        return controller[static_cast<std::size_t>(lane)];
    }
    /// Does no lane carry a point?
    [[nodiscard]] bool empty() const;

    [[nodiscard]] bool operator==(const TimeLanes&) const = default;
};

/// How a lane runs between its points (SV2 a, SPT1-1 a).
enum class LaneKind
{
    Line,  ///< linear between the points; two points at one position are a jump (control lanes, clip, tempo)
    Step,  ///< a point applies until the next one (switches: they have no values in between)
};

/// Clamp points to their limits: values to `min` … `max`; sorted by position;
/// at most `kTimeLanePointsMax`. Per position: as a line at most two points — the
/// first and the last, a jump (SV2 a; equal values become one) —, as a step
/// one (the later one applies). With `end` > 0 (in the pattern) the positions lie in
/// 0 … `end`, points from the end on are removed, like notes. On the clip (`end` = 0) points
/// before the start and after the end stay (SK8 a) — they are just not
/// audible.
void sanitizePoints(std::vector<LanePoint>& points, double min, double max, double end = 0.0, LaneKind kind = LaneKind::Line);
/// Sanitize all lanes of a pattern of `steps` steps (control lanes and lines
/// of the core as a line, switches as a step); switches and lines without a name are removed, the first
/// one per name stays, sorted by name (as in the file).
void sanitizeTimeLanes(TimeLanes& lanes, double steps);

/// The value of a step lane (switch) at `position`: that of the last point before it
/// (or at it); before the first `previous`. Without points `previous`.
[[nodiscard]] double levelAt(const std::vector<LanePoint>& points, double position, double previous = 0.0);
/// The value of a line at `position` (SV1 a, SV2 a): before the first point the `defaultValue`,
/// linear between the points, after the last one its value; at a jump (two
/// points at one position) exactly there the value of the second. Without points `defaultValue`.
[[nodiscard]] double curveAt(const std::vector<LanePoint>& points, double position, double defaultValue);

/// Reads a line from a file before version 19 (SV1 a): if its first point is after
/// the start, it gets a point there with that value — up to version 18, before
/// the first point its value applied, not the default. This way an old file sounds the same.
void completeStart(std::vector<LanePoint>& points);
/// Reads a pedal from a file before version 19 (SV2 a): until then a value applied until
/// the next point; now the lane runs as a line — before every point whose value
/// differs from the one before, the same place is given the old value (a jump).
void stepToLine(std::vector<LanePoint>& points, double previous = 0.0);
/// All control lanes of a pattern from a file before version 19: pedals as a line,
/// Expression, Vibrato and Pitch with the point at the start. Switches stay steps.
void timeLanesBeforeVersion19(TimeLanes& lanes);

/// In a file `[position, value]` per point. Values are read unsanitized — the
/// reader sanitizes.
[[nodiscard]] QJsonArray pointsToJson(const std::vector<LanePoint>& points);
[[nodiscard]] std::vector<LanePoint> pointsFromJson(const QJsonArray& values);
/// The lanes of a pattern in the `.lvloop` (since version 12, always written):
/// per control lane its name, plus `switches` with the name of each switch, since version 21
/// `lines` with the name of each line of the core.
[[nodiscard]] QJsonObject timeLanesToJson(const TimeLanes& lanes);
[[nodiscard]] TimeLanes timeLanesFromJson(const QJsonObject& o);

}  // namespace lumi::loop
