/**
 * @file TempoRow.hpp
 * @brief Loop: what the tempo row of the Loop panel does with the tempo lane, without a widget
 *        (docs/audio/Loop_Konzept.md §4q; docs/audio/Spielweisen_Konzept.md, SPT-5;
 *        decisions Patrik SK-T1 a, SV2 a, TP1-1 a, TP1-3 a)
 *
 * The value range of the row follows the loop (TP1-3 a): smallest to largest number from
 * the BPM field and the points, 15 % of the span as margin, at least ±20 BPM around the
 * field, within `kBpmMin` … `kBpmMax`. When dragging beyond the margin it grows along,
 * because the dragged point counts too.
 *
 * The operation (§4q) is that of the lanes in the instrument editor (SV2 a): a point on the
 * line sets a new one with the tempo there, two points at one position are a
 * jump. The curvature q of a ramp belongs to the point where it starts (TP1-1 a);
 * a point set in the middle of a ramp divides it, both parts keep their q.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Tempo.hpp"

#include <cstddef>
#include <vector>

namespace lumi::loop
{

/// TP1-3 a: the margin above and below the values, as a fraction of the span …
inline constexpr double kTempoMarginShare = 0.15;
/// … and at least this far around the BPM field.
inline constexpr double kTempoMarginMinBpm = 20.0;

/// The value range of the tempo row in BPM.
struct TempoRange
{
    double bottom = 0.0;
    double top = 0.0;
    [[nodiscard]] bool operator==(const TempoRange&) const = default;
};

/// The value range by TP1-3 a for the field `bpm` and the points `points`.
[[nodiscard]] TempoRange tempoRange(double bpm, const std::vector<TempoPoint>& points);

/// Does the point `i` belong to a jump (a second point at the same position)?
[[nodiscard]] bool inTempoJump(const std::vector<TempoPoint>& points, std::size_t i);

/// Does a ramp start at the point `i` (the next one is at another position, with
/// another tempo)? Only then does its q have an effect.
[[nodiscard]] bool beginsTempoRamp(const std::vector<TempoPoint>& points, std::size_t i);

/// Place a point (the points sanitized): if there is already one at the position, it takes
/// the tempo — at a jump the second one (SV2 a); otherwise it is added, with the q of the
/// ramp in which it lies (otherwise the default). Its slot; -1 = not possible (position
/// before 0, lane full).
int placeTempoPoint(std::vector<TempoPoint>& points, TempoPoint point);

/// Turn the point `index` into a jump: a second one at the same position (SV2 a).
/// The slot of the second; -1 = not possible (already a jump, lane full).
int placeTempoJump(std::vector<TempoPoint>& points, int index);

}  // namespace lumi::loop
