/**
 ****************************************************************************************
 * @file   CurveDistance.hpp
 * @brief  Stage 31d-7 B, 7.5.3: the distance between the curves of a partial in the model and in
 *         *Salamander* (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S154/S155:
 *         SM4 a, K2 a, K3 a, K5 a, K6 a, K6-1 a)
 *
 * @details
 * Pure C++ without Qt (IK1). Both sides are given as `PartialCurves` (`GrandPianoMeasurement.hpp`):
 * the Schroeder curve up to the end of its own range and the autocovariance of the residual.
 *
 * - *Common range* (K5 a, K6 a): from the later first point to the earlier end of both
 *   curves. The curve that reaches further is truncated to the common end — from L alone:
 *   10^(L/10) is the remaining integral relative to the start, hence I(t) − I(T) for the shorter T.
 *   Both are re-referenced to the common first point.
 * - *Compared* up to 1 s before the common end (K6-1 a).
 * - *Decay part* (K3 a (1)): RMS of the difference in dB over the compared points.
 * - *Beating part* (K3 a (2)): root of the RMS difference of the autocovariances over the
 *   common lags, in dB.
 * - *Weight* (K3 a): the fall of the *Salamander* curve over the compared points divided by 60 dB,
 *   at most 1 — the file does not carry the floor; the fall up to 1 s before the end of a range that ends
 *   10 dB above the floor stands for the range above the floor (fixed during the build, S155).
 * - *If the model lacks the curve* (RV1 a): it counts as having fallen to the lower limit (−100 dB) at once.
 * - *Per key* (K2 a): d² = decay² + beating² per curve (1 : 1), weighted mean over
 *   layers and partials, and the root of it.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace lumi::measure
{

/// The distance of one curve.
struct CurveDistance
{
    bool valid = false;
    double decayDb = 0.0;  ///< K3 a (1)
    double beatingDb = 0.0;  ///< K3 a (2)
    double weight = 0.0;
    std::size_t points = 0;    ///< compared points of the Schroeder curve
    double endShare = 0.0;   ///< share of the last 20 % of the points in the sum of squares (tipping point K6-1 a)
    std::size_t fromPoint = 0;  ///< absolute (point · grid = time after the onset)
    std::size_t endPoint = 0; ///< common end, absolute
};

/// The lowest a re-referenced curve can reach (`detail::rereferenced`: 10^(−10)), in dB below its start.
inline constexpr double kCurveLowerLimitDb = 100.0;

namespace detail
{

/// L of a curve on [from, end) (absolute points) re-referenced: truncated to `end`, 0 dB at `from`.
std::vector<double> rereferenced(const DecayCurve& k, std::size_t from, std::size_t end);

}  // namespace detail

/// The distance of a curve of the model `m` to the curve of *Salamander* `s` (K3 a, K6 a, K6-1 a). Both on the grid
/// of K5 a. `marginS` as in K6-1 a.
CurveDistance curveDistance(const PartialCurves& m, const PartialCurves& s, double marginS = 1.0);

/// The distance of a key: d² = decay² + beating² per curve, weighted mean, and the root (K2 a, K3 a).
/// Curves that are not valid do not count; without a valid curve there is no value.
std::optional<double> keyDistance(const std::vector<CurveDistance>& curves);

}  // namespace lumi::measure
