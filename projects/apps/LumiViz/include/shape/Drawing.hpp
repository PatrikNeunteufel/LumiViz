/**
 * @file Drawing.hpp
 * @brief Sound from a shape: what the tools Pen and Move point in the
 *        Edit shape window do with a path (docs/audio/Shape_Konzept.md §8, §8a;
 *        stage 20a; decision Patrik Z1 a, S122)
 *
 * **Pen:** a freehand stroke is smoothed, simplified to a few anchor
 * points and appended as curves through these points; a click appends
 * a straight line segment. Both can be mixed in one path.
 *
 * **Move point:** the anchor points of a path are the ends of its line segments
 * and curves; if one is moved, the handles of the curves beside it move along, so
 * that the curve keeps its form.
 *
 * No widget, no Qt application: everything in the coordinates of the drawing.
 */
#pragma once

#include <QPainterPath>
#include <QPointF>

#include <vector>

namespace lumi::shape
{

/// Append a freehand stroke. If `path` is empty, it starts at the first point
/// of the stroke; otherwise a straight line segment leads from the last point to the start of the
/// stroke. The stroke is smoothed and simplified so that no point deviates by more than
/// `tolerance` from what was drawn; curves run through the remaining points.
/// Returns how many anchor points were added.
int appendFreehand(QPainterPath& path, const std::vector<QPointF>& tension, double tolerance);

/// Append a straight line segment to `point` (a click with Pen); an empty
/// path starts there. If the point lies on the last one, nothing happens.
/// Returns true = an anchor point was added.
bool appendCorner(QPainterPath& path, QPointF point);

/// The anchor points of a path, in its order — for a
/// closed path without the last one, which lies on the first.
[[nodiscard]] std::vector<QPointF> anchorPoints(const QPainterPath& path);

/// Can a contour be closed from it: at least three anchor points,
/// or two with a curve in between?
[[nodiscard]] bool canBeClosed(const QPainterPath& path);

/// The anchor point nearest to `point`, if not farther away than
/// `radius`; -1 = none.
[[nodiscard]] int nearestAnchor(const QPainterPath& path, QPointF point, double radius);

/// Move the anchor point `anchor` (counted as in `anchorPoints`) to `target`; the
/// handles of the curves attached to it move along by the same amount. In
/// a closed path the start moves with the end. false = the point does
/// not exist; `path` stays.
bool moveAnchor(QPainterPath& path, int anchor, QPointF target);

}  // namespace lumi::shape
