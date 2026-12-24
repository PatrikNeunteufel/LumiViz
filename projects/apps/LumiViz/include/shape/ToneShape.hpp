/**
 * @file ToneShape.hpp
 * @brief Sound from a shape: a drawing prepared so that a layer can
 *        play it — one contour, or all selected ones one after another in
 *        one round trip (docs/audio/Shape_Konzept.md §5 and §9; stage 19c;
 *        decisions Patrik B2 d, S120, and T1 a, S121)
 *
 * **One contour:** placed around its centroid (no DC component in the tone) and
 * scaled so that its **farthest point has distance 1** from the center
 * (T1 a) — then the peak of the tone stays at most
 * about 1 at every angle.
 *
 * **Several contours (As one path, B2 d):** each keeps its own series and
 * its placement in the drawing; one round trip of the pen is distributed over them by
 * their length, with a short straight jump between each (`kJumpShare` of the
 * round trip). The jumps follow the order of the list (B1, the default): from the
 * first to the second where they come closest to each other; every further one is
 * entered at the point nearest to the last one; a contour is
 * left at the point where it was entered. The mean of the whole
 * way is at the origin, the farthest point has distance 1.
 * **Shortest** (B1 a, stage 20d): order and gates such that all jumps
 * together are short — an approximation (alternately gates and 2-opt), the first
 * contour of the list stays in front. **By hand** (B1 d, G2 a): the pen walks
 * the bridgings as a tree — at a bridging it leaves the contour, travels
 * the other one with everything attached to it, and comes back at the same
 * position; a contour with two bridgings is thus left on the way. What
 * no bridging reaches is added in the order of the list.
 *
 * Preparing is costly (sampling, series up to the 512th harmonic) — `toneShapeFor`
 * remembers the result per reference and contour.
 *
 * No widget, no audio engine, no Qt application.
 */
#pragma once

#include "shape/Contour.hpp"

#include <QPointF>
#include <QString>

#include <memory>
#include <utility>
#include <vector>

namespace lumi::shape
{

/// A jump between two contours takes this much of the round trip (As one path).
inline constexpr double kJumpShare = 0.003;

/// A piece of the shape as the tone needs it: one contour, once all the way
/// around — or with jumps by hand a part of it (stage 20d).
struct ToneContour
{
    Series series;          ///< with `center`: its placement in the common image
    double share = 1.0;  ///< this much of the round trip belongs to it
    double start = 0.0;   ///< it is entered here (0 … 1 on its path)
    double keyRange = 1.0;  ///< this much of the contour from `start` on; 1 = all the way around, it is left where it
                            ///< was entered
};

struct ToneShape
{
    std::vector<ToneContour> contours;
    double jump = 0.0;  ///< Share of a jump in the round trip; 0 with one contour

    [[nodiscard]] bool empty() const { return contours.empty(); }
};

/// The shape for a drawing. `contour` = 0: every contour with a check mark, in
/// the order of the list, as one path; otherwise the one with this id
/// (also without a check mark). Empty = no such contour.
[[nodiscard]] ToneShape toneShape(const Drawing& drawing, int contour);

/// The place of the pen at position `roundTrip` (0 … 1, wraps around) with
/// `harmonics` partials per contour. `highest` is the limit for a
/// contour that owns the whole round trip: one that gets only a part is
/// traversed correspondingly faster and carries proportionally fewer (at least
/// one partial).
[[nodiscard]] Point toneValue(const ToneShape& shape, double roundTrip, double harmonics, double highest = kHarmonicsMax);

/// The jumps of the pen with All, one path, as the kind of the drawing places
/// them (`Drawing::jumps`): per jump from where to where, in the coordinates
/// of the drawing (y downward) — for the image in the Edit shape window. Empty
/// with fewer than two contours with a check mark.
[[nodiscard]] std::vector<std::pair<QPointF, QPointF>> jumpLines(const Drawing& drawing);

/// May a bridging by hand connect the two contours (G2 a)? false =
/// the same contour, one does not exist, or the existing bridgings
/// already connect them (also via others) — it would close a ring.
[[nodiscard]] bool bridgingAllowed(const Drawing& drawing, int from, int to);

/// The shape that a layer refers to (`getDrawing`), prepared and remembered.
/// nullptr = not found, not readable or without the given contour — this is
/// remembered too, until `forgetToneShapes` runs.
[[nodiscard]] std::shared_ptr<const ToneShape> toneShapeFor(const QString& ref, int contour);

/// Discard what is remembered: a drawing has been written or deleted, or
/// the folder of the own ones has changed. `Contour.cpp` calls it itself.
void forgetToneShapes();

}  // namespace lumi::shape
