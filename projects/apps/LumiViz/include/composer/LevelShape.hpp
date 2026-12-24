/**
 * @file LevelShape.hpp
 * @brief Composer: the shape of a fade or a middle segment of the level curve,
 *        without time — and how the parts of a clip find their space
 *        (docs/ui/Composer_Konzept.md §9, stage C4 part 2)
 *
 * A `LevelShape` is a curve in shares: x = 0…1 across its extent, y = level
 * 0…1. Duration, extent and placement do not belong to it — they are parameters
 * on the clip (specified by Patrik S96). So the same shape fits any length and
 * can be kept as a preset.
 *
 * Two kinds:
 * - **Fade** — runs from (0,0) to (1,1). As a fade-out it is mirrored at the
 *   y axis (backward in time).
 * - **Segment** — a part in the middle of the clip. Mirrored at the x axis, top
 *   and bottom swap: a dip becomes a bump (level → 1 − level).
 *
 * `distribute` places fade-in, fade-out and segments into a clip: each part keeps
 * its configured extent until parts touch; those that touch are compressed
 * evenly. The configured values remain untouched (decision Patrik S96) —
 * `distribute` only computes.
 *
 * Pure model: no widget, no GL.
 *
 * Removal (concept §12): part of `include/composer` / `src/composer`.
 */
#pragma once

#include <QJsonObject>

#include <array>
#include <cstdint>
#include <vector>

namespace lumi::composer
{

/// How the level runs from one point to the next. The shapes are those of the
/// host group's crossfade, plus "Hold" (jump at the next point).
enum class CurveShape : int
{
    Linear = 0,
    SCurve = 1,
    EaseIn = 2,
    EaseOut = 3,
    Exponential = 4,
    Hold = 5,
    Bezier = 6,  ///< cubic Bézier curve with two handles (C4, request Patrik S95)
};

inline constexpr int kCurveShapes = 7;

/// The two handles of a Bézier curve: x1, y1, x2, y2 — 0…1 each, x = share of
/// the time, y = share of the way (like `cubic-bezier` in CSS). The curve runs
/// from (0,0) to (1,1).
using BezierHandles = std::array<double, 4>;
/// The default: a soft S-curve.
inline constexpr BezierHandles kDefaultBezier = {0.4, 0.0, 0.6, 1.0};

/// Share 0…1 of the way after the share `t` 0…1 of the time. `Bezier` needs its
/// handles — without them (this version) the shape runs linearly.
[[nodiscard]] double curveValue(CurveShape shape, double t);
/// The way of a Bézier curve with these handles after the share `t` of the time.
[[nodiscard]] double bezierValue(const BezierHandles& grips, double t);

struct ShapePoint
{
    double x = 0.0;  ///< share of the extent, 0…1
    double y = 0.0;  ///< level, 0…1
    CurveShape shape = CurveShape::Linear;  ///< shape of the section UP TO the next point
    BezierHandles bezier = kDefaultBezier;  ///< only with `form == Bezier`
};

/// Share of the way in the section that starts at `point` — with its handles.
[[nodiscard]] double curveValue(const ShapePoint& point, double t);

enum class ShapeKind : int
{
    Fade = 0,  ///< from (0,0) to (1,1)
    Piece = 1,  ///< in the middle of the clip; starts at x = 0 and ends at x = 1
};

struct LevelShape
{
    ShapeKind kind = ShapeKind::Fade;
    /// Sorted by x, at least two points (after `sanitize`).
    std::vector<ShapePoint> points;

    /// Level at the position `x` (0…1) — as the shape is drawn.
    [[nodiscard]] double value(double x) const;
    /// Sort, clamp, set the ends: a fade starts at (0,0) and ends at (1,1); a
    /// segment has one point each at x = 0 and x = 1 (if one is missing, a point
    /// with full level is added).
    void sanitize();
};

/// A fade with one section in this shape — what C4 part 1 knew.
[[nodiscard]] LevelShape simpleFade(CurveShape shape = CurveShape::Linear,
                                       const BezierHandles& bezier = kDefaultBezier);
/// The default for a segment: a soft dip from full to zero and back.
[[nodiscard]] LevelShape dip();
/// Does the shape have only one section (two points)? Then its first point
/// carries curve shape and handles — what the handles of the timeline show.
[[nodiscard]] bool simple(const LevelShape& shape);

/// Level of a fade at the share `x` of its duration. `atEnd` = as a fade-out:
/// mirrored at the y axis, it runs from 1 to 0.
[[nodiscard]] double fadeLevel(const LevelShape& shape, double x, bool atEnd);
/// Level of a segment at the share `x` of its extent. `flipped` = mirrored at the
/// x axis: top and bottom swapped.
[[nodiscard]] double segmentLevel(const LevelShape& shape, double x, bool flipped);

[[nodiscard]] bool same(const LevelShape& a, const LevelShape& b);

[[nodiscard]] QJsonObject shapeAsJson(const LevelShape& shape);
/// false = not an object with points; the shape comes back sanitized.
bool shapeFromJson(const QJsonObject& object, LevelShape& shape);

// --- Space in the clip --------------------------------------------------------

/// A segment on the clip as it is configured.
struct SegmentPlacement
{
    double placement = 0.5;           ///< center of the segment as a share of the clip length, from the start of the clip
    std::int64_t extentMs = 0;    ///< configured extent
};

/// Where a part lies in the clip, in milliseconds from the start of the clip.
struct Area
{
    std::int64_t fromMs = 0;
    std::int64_t toMs = 0;
    bool compressed = false;  ///< narrower than configured

    [[nodiscard]] std::int64_t extentMs() const { return toMs - fromMs; }
};

struct Distribution
{
    Area in;
    Area out;
    std::vector<Area> pieces;  ///< in the order of the input
};

/**
 * Place the parts into a clip of length `durationMs`. The fade-in is attached to
 * the start, the fade-out to the end, each segment with its center at the share
 * `placement` (if it extends beyond an edge, it moves inside). If parts overlap,
 * they share the space they occupy together in the ratio of their configured
 * extents — the fade-in foremost, the fade-out last, the segments according to
 * their placement.
 */
[[nodiscard]] Distribution distribute(std::int64_t durationMs, std::int64_t fadeInMs, std::int64_t fadeOutMs,
                                  const std::vector<SegmentPlacement>& pieces = {});

}  // namespace lumi::composer
