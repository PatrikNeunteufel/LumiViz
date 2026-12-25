/**
 * @file Tempo.hpp
 * @brief Loop: the tempo lane and the tempo map step <-> time
 *        (docs/audio/Spielweisen_Konzept.md, sub-plan "Spuren und Tempo", SPT-3;
 *        decisions Patrik TP1 a, SV2 a, TP1-1 a, TP1-2 a)
 *
 * The tempo lane is on the loop, over the bar ruler of the whole arrangement (TP1 a):
 * points with a position in steps, a tempo in BPM and the curvature q of the ramp that starts
 * at this point. Two points at the same position are a jump (SV2 a). Up
 * to the first point the tempo of the loop applies (`Loop::bpm`, the default of the lane, SV1 a),
 * after the last one its tempo.
 *
 * A ramp follows Friberg & Sundberg 1999, Eq. (2) (TP1-1 a):
 *     v(x) = [1 + (w^q - 1) x]^(1/q),
 * x the position in the ramp 0 … 1 in steps, v relative to the start tempo, w the
 * end tempo relative to it. q = 1 is uniform over the steps, q = 2 uniform
 * in time, q = 3 (default) the mean measured curvature.
 *
 * From this the **tempo map** computes the time of a position (integrated in closed form) and,
 * conversely, the position of a time. Without points it computes at every position exactly the
 * expression that the loop used up to version 19 — bit for bit: a rounding in the
 * last bit could flip the milliseconds in the name of a tone.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include <QJsonArray>

#include <utility>
#include <vector>

namespace lumi::loop
{

/// The curvature of a ramp (TP1-1 a): 1, 2, 3 can be chosen; default 3.
inline constexpr int kTempoQMin = 1;
inline constexpr int kTempoQMax = 3;
inline constexpr int kDefaultTempoQ = 3;

/// A point of the tempo lane: at the position (in steps of the arrangement, with
/// fraction) the tempo in BPM; `q` applies to the ramp from here to the next point.
struct TempoPoint
{
    double position = 0.0;
    double bpm = 120.0;
    int q = kDefaultTempoQ;

    [[nodiscard]] bool operator==(const TempoPoint&) const = default;
};

/// Sanitize the tempo lane: positions from 0, BPM in `[bpmMin, bpmMax]`, q in 1 … 3, sorted by
/// position (stable), at most two points per position (the first and the
/// last; equal values become one), at most `kTimeLanePointsMax`. Returns
/// whether anything has changed.
bool sanitizeTempo(std::vector<TempoPoint>& points, double bpmMin, double bpmMax);

/// The tempo lane as JSON (`[{ "position", "bpm", "q" }]`, always every field) and back.
[[nodiscard]] QJsonArray tempoAsJson(const std::vector<TempoPoint>& points);
[[nodiscard]] std::vector<TempoPoint> tempoFromJson(const QJsonArray& list);

/// The tempo map of a loop: position in steps <-> time. The position counts from the
/// start of the arrangement; the time in milliseconds from there (frames: times rate / 1000).
class TempoMap
{
public:
    /// `bpm` the tempo before the first point (the default), `stepsPerBeat` the grid;
    /// `points` sanitized (`sanitizeTempo`). Invalid values (bpm <= 0, grid <= 0) give
    /// a map on which every time is 0 (`valid()` false).
    TempoMap(double bpm, int stepsPerBeat, std::vector<TempoPoint> points = {});

    [[nodiscard]] bool valid() const { return m_valid; }
    /// Without points: the fixed tempo of the loop, as up to version 19.
    [[nodiscard]] bool fixed() const { return m_pieces.empty(); }
    [[nodiscard]] double defaultBpm() const { return m_bpm; }

    /// The tempo at the position; at a jump the new one (right).
    [[nodiscard]] double bpmAt(double step) const;
    /// The time from step 0 to `step`. Fixed: `step * (60000 / bpm / stepsPerBeat)`.
    [[nodiscard]] double msAt(double step) const;
    /// The duration from `step` to `step + duration`. Fixed: `duration * 60000 / bpm / stepsPerBeat`.
    [[nodiscard]] double durationMs(double step, double duration) const;
    /// The length of a step at the position (the derivative of time; at a jump on the right).
    /// Fixed: `60000 / bpm / stepsPerBeat`.
    [[nodiscard]] double stepMsAt(double step) const;
    /// The position at the time `ms` (inverse of `msAt`). Fixed: `ms / (60000 / bpm / stepsPerBeat)`.
    [[nodiscard]] double stepAtMs(double ms) const;

    /// Frames from the start at the rate `rate`. Fixed: `step * (rate * 60 / bpm / stepsPerBeat)`.
    [[nodiscard]] double frameAt(double step, int rate) const;
    /// Frames of a step at the position. Fixed: `rate * 60 / bpm / stepsPerBeat`.
    [[nodiscard]] double stepFramesAt(double step, int rate) const;

private:
    /// A piece of the map from `from` (steps), `ms` the time there; up to `to` a ramp from
    /// `startBpm` to `endBpm` with `q`; the last piece extends without end (constant).
    struct Piece
    {
        double from = 0.0;
        double to = 0.0;  ///< only for a ramp; constant: equal to `from`
        double ms = 0.0;
        double startBpm = 0.0;
        double endBpm = 0.0;
        int q = kDefaultTempoQ;
    };

    [[nodiscard]] const Piece* segmentAt(double step) const;
    [[nodiscard]] double msInPiece(const Piece& s, double step) const;

    double m_bpm = 0.0;
    int m_stepsPerBeat = 0;
    double m_stepMs = 0.0;
    bool m_valid = false;
    /// empty = fixed; otherwise the first piece from step 0 with the default
    std::vector<Piece> m_pieces;
};

/// A piece of the tempo lane, shifted to its start (TP1-4 a, *Play pattern*): `bpm`
/// the tempo at the start (the new default), `points` the lane from there.
struct TempoExcerpt
{
    double bpm = 0.0;
    std::vector<TempoPoint> points;

    [[nodiscard]] bool operator==(const TempoExcerpt&) const = default;
};

/// The lane `points` (sanitized) with the default `bpm` from `from` to `to` (steps): points
/// in between shifted; if a ramp is running at the start, a point at 0 with the tempo there;
/// if one is running at the end, a point at the end with the tempo there — a ramp by Eq. (2) stays
/// the same curve with the same q when cut. Without points: `{bpm, {}}`. From `to` the
/// tempo there applies.
[[nodiscard]] TempoExcerpt tempoExcerpt(const std::vector<TempoPoint>& points, double bpm, int stepsPerBeat,
                                              double from, double to);

/// The lane for `times` passes in a row (export, TP1-6 a): every pass plays the
/// lane from the beginning — the excerpt `[0, pass]`, at every seam a jump from the tempo at the end
/// back to the one at the start. Empty without points.
[[nodiscard]] std::vector<TempoPoint> tempoForPasses(const std::vector<TempoPoint>& points, double bpm,
                                                           int stepsPerBeat, double pass, int times);

/// The time in a clip: positions count from the start of the clip (steps, repeats
/// included), the map from the start of the arrangement. This is how the pedal, string and
/// lane plans compute the milliseconds of a tone at its position (TP1-5 a). Without a tempo lane every
/// quantity is exactly the expression used up to version 19, independent of the start of the clip.
class TimeInClip
{
public:
    TimeInClip(TempoMap tempoMap, double clipStep) : m_tempoMap(std::move(tempoMap)), m_clip(clipStep) {}

    [[nodiscard]] const TempoMap& tempoMap() const { return m_tempoMap; }
    [[nodiscard]] bool valid() const { return m_tempoMap.valid(); }
    /// Milliseconds from `from` to `to`. Fixed: `(to - from) * (60000 / bpm / stepsPerBeat)`.
    [[nodiscard]] double ms(double from, double to) const;
    /// Milliseconds of a duration from `ab`. Fixed: `duration * 60000 / bpm / stepsPerBeat`.
    [[nodiscard]] double durationMs(double from, double duration) const;
    /// The position `ms` milliseconds after `from`. Fixed: `from + ms / (60000 / bpm / stepsPerBeat)`.
    [[nodiscard]] double stepAfter(double from, double ms) const;
    /// The length of a step at the position. Fixed: `60000 / bpm / stepsPerBeat`.
    [[nodiscard]] double stepMsAt(double position) const { return m_tempoMap.stepMsAt(m_clip + position); }

private:
    TempoMap m_tempoMap;
    double m_clip = 0.0;
};

}  // namespace lumi::loop
