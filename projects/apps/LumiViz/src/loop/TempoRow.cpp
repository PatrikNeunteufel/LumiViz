/**
 * @file TempoRow.cpp
 * @brief Loop: the tempo row without a widget (Loop_Konzept §4q, SPT-5, TP1-3 a)
 */
#include "loop/TempoRow.hpp"

#include "loop/Loop.hpp"      // kBpmMin, kBpmMax
#include "loop/TimeLane.hpp"  // kTimeLanePointsMax

#include <algorithm>
#include <iterator>

namespace lumi::loop
{

TempoRange tempoRange(double bpm, const std::vector<TempoPoint>& points)
{
    double tiny = bpm;
    double large = bpm;
    for (const TempoPoint& p : points)
    {
        tiny = std::min(tiny, p.bpm);
        large = std::max(large, p.bpm);
    }
    const double rim = kTempoMarginShare * (large - tiny);
    TempoRange range;
    range.bottom = std::clamp(std::min(tiny - rim, bpm - kTempoMarginMinBpm), kBpmMin, kBpmMax);
    range.top = std::clamp(std::max(large + rim, bpm + kTempoMarginMinBpm), kBpmMin, kBpmMax);
    return range;
}

bool inTempoJump(const std::vector<TempoPoint>& points, std::size_t i)
{
    if (i >= points.size()) return false;
    return (i > 0 && points[i - 1].position == points[i].position) ||
           (i + 1 < points.size() && points[i + 1].position == points[i].position);
}

bool beginsTempoRamp(const std::vector<TempoPoint>& points, std::size_t i)
{
    return i + 1 < points.size() && points[i + 1].position != points[i].position && points[i + 1].bpm != points[i].bpm;
}

int placeTempoPoint(std::vector<TempoPoint>& points, TempoPoint point)
{
    if (point.position < 0.0) return -1;
    // at a position with a point: that point takes the tempo — at a jump the second one
    const auto place =
        std::find_if(points.rbegin(), points.rend(), [&](const TempoPoint& p) { return p.position == point.position; });
    if (place != points.rend())
    {
        place->bpm = point.bpm;
        return static_cast<int>(std::prev(place.base()) - points.begin());
    }
    if (static_cast<int>(points.size()) >= kTimeLanePointsMax) return -1;
    const auto after = std::upper_bound(points.begin(), points.end(), point,
                                         [](const TempoPoint& a, const TempoPoint& b) { return a.position < b.position; });
    // in the middle of a ramp: both parts keep their shape (TP1-1 a)
    if (after != points.begin() && after != points.end()) point.q = std::prev(after)->q;
    const auto fresh = points.insert(after, point);
    return static_cast<int>(fresh - points.begin());
}

int placeTempoJump(std::vector<TempoPoint>& points, int index)
{
    if (index < 0 || index >= static_cast<int>(points.size())) return -1;
    if (inTempoJump(points, static_cast<std::size_t>(index)) || static_cast<int>(points.size()) >= kTimeLanePointsMax)
        return -1;
    points.insert(points.begin() + index + 1, points[static_cast<std::size_t>(index)]);
    return index + 1;
}

}  // namespace lumi::loop
