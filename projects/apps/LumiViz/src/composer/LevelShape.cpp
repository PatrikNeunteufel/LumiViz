/**
 * @file LevelShape.cpp
 * @brief Composer: shape of a fade or a middle segment, space of the parts in
 *        the clip (stage C4 part 2)
 */

#include "composer/LevelShape.hpp"

#include <QJsonArray>

#include <algorithm>
#include <cmath>
#include <numeric>

namespace lumi::composer
{

namespace
{

/// A part during distribution: its request and, after computing, its slot.
struct Part
{
    std::int64_t from = 0;
    std::int64_t to = 0;
    std::int64_t request = 0;
    double order = 0.0;  ///< order within a group
    int group = -1;
    Area* target = nullptr;
};

}  // namespace

double curveValue(CurveShape shape, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    switch (shape)
    {
        case CurveShape::SCurve: return t * t * (3.0 - 2.0 * t);
        case CurveShape::EaseIn: return t * t;
        case CurveShape::EaseOut: return 1.0 - (1.0 - t) * (1.0 - t);
        case CurveShape::Exponential: return t * t * t;
        case CurveShape::Hold: return t >= 1.0 ? 1.0 : 0.0;
        case CurveShape::Bezier: break;  // without handles: linear
        case CurveShape::Linear: break;
    }
    return t;
}

double bezierValue(const BezierHandles& grips, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    const double x1 = std::clamp(grips[0], 0.0, 1.0);
    const double y1 = std::clamp(grips[1], 0.0, 1.0);
    const double x2 = std::clamp(grips[2], 0.0, 1.0);
    const double y2 = std::clamp(grips[3], 0.0, 1.0);
    // The curve is (x(s), y(s)); wanted is y at the position x = t. With handles
    // in 0…1, x(s) rises steadily — bisection is sufficient.
    const auto axis = [](double a, double b, double s) {
        const double u = 1.0 - s;
        return 3.0 * u * u * s * a + 3.0 * u * s * s * b + s * s * s;
    };
    double from = 0.0;
    double to = 1.0;
    for (int i = 0; i < 40; ++i)
    {
        const double center = 0.5 * (from + to);
        if (axis(x1, x2, center) < t)
            from = center;
        else
            to = center;
    }
    return std::clamp(axis(y1, y2, 0.5 * (from + to)), 0.0, 1.0);
}

double curveValue(const ShapePoint& point, double t)
{
    return point.shape == CurveShape::Bezier ? bezierValue(point.bezier, t) : curveValue(point.shape, t);
}

bool simple(const LevelShape& shape)
{
    return shape.points.size() == 2;
}

double LevelShape::value(double x) const
{
    if (points.empty()) return kind == ShapeKind::Fade ? std::clamp(x, 0.0, 1.0) : 1.0;
    if (x <= points.front().x) return std::clamp(points.front().y, 0.0, 1.0);
    if (x >= points.back().x) return std::clamp(points.back().y, 0.0, 1.0);
    for (std::size_t i = 0; i + 1 < points.size(); ++i)
    {
        const ShapePoint& a = points[i];
        const ShapePoint& b = points[i + 1];
        if (x >= b.x) continue;
        const double span = b.x - a.x;
        const double t = span > 0.0 ? (x - a.x) / span : 1.0;
        return std::clamp(a.y + (b.y - a.y) * curveValue(a, t), 0.0, 1.0);
    }
    return std::clamp(points.back().y, 0.0, 1.0);
}

void LevelShape::sanitize()
{
    for (ShapePoint& p : points)
    {
        p.x = std::clamp(p.x, 0.0, 1.0);
        p.y = std::clamp(p.y, 0.0, 1.0);
        for (double& g : p.bezier) g = std::clamp(g, 0.0, 1.0);
    }
    std::stable_sort(points.begin(), points.end(),
                     [](const ShapePoint& a, const ShapePoint& b) { return a.x < b.x; });

    const bool fade = kind == ShapeKind::Fade;
    if (points.empty() || points.front().x > 0.0)
        points.insert(points.begin(), ShapePoint{0.0, fade ? 0.0 : 1.0});
    // the last point at x = 1 — a single point at 0 does not count as the end
    if (points.size() < 2 || points.back().x < 1.0) points.push_back(ShapePoint{1.0, 1.0});
    if (fade)
    {
        points.front().y = 0.0;
        points.back().y = 1.0;
    }
}

LevelShape simpleFade(CurveShape shape, const BezierHandles& bezier)
{
    LevelShape f;
    f.kind = ShapeKind::Fade;
    f.points = {ShapePoint{0.0, 0.0, shape, bezier}, ShapePoint{1.0, 1.0}};
    return f;
}

LevelShape dip()
{
    LevelShape f;
    f.kind = ShapeKind::Piece;
    f.points = {ShapePoint{0.0, 1.0, CurveShape::SCurve}, ShapePoint{0.5, 0.0, CurveShape::SCurve},
                ShapePoint{1.0, 1.0}};
    return f;
}

double fadeLevel(const LevelShape& shape, double x, bool atEnd)
{
    x = std::clamp(x, 0.0, 1.0);
    return shape.value(atEnd ? 1.0 - x : x);
}

double segmentLevel(const LevelShape& shape, double x, bool flipped)
{
    const double level = shape.value(std::clamp(x, 0.0, 1.0));
    return flipped ? 1.0 - level : level;
}

bool same(const LevelShape& a, const LevelShape& b)
{
    return shapeAsJson(a) == shapeAsJson(b);
}

QJsonObject shapeAsJson(const LevelShape& shape)
{
    QJsonArray points;
    for (const ShapePoint& p : shape.points)
    {
        QJsonObject po;
        po.insert(QStringLiteral("x"), p.x);
        po.insert(QStringLiteral("y"), p.y);
        po.insert(QStringLiteral("curve"), static_cast<int>(p.shape));
        if (p.shape == CurveShape::Bezier)
            po.insert(QStringLiteral("bezier"),
                      QJsonArray{p.bezier[0], p.bezier[1], p.bezier[2], p.bezier[3]});
        points.append(po);
    }
    QJsonObject o;
    o.insert(QStringLiteral("kind"), shape.kind == ShapeKind::Piece ? QStringLiteral("shape")
                                                                 : QStringLiteral("fade"));
    o.insert(QStringLiteral("points"), points);
    return o;
}

bool shapeFromJson(const QJsonObject& object, LevelShape& shape)
{
    if (!object.value(QStringLiteral("points")).isArray()) return false;
    LevelShape fresh;
    fresh.kind = object.value(QStringLiteral("kind")).toString() == QLatin1String("shape")
                  ? ShapeKind::Piece
                  : ShapeKind::Fade;
    const QJsonArray points = object.value(QStringLiteral("points")).toArray();
    for (const QJsonValue& pv : points)
    {
        const QJsonObject po = pv.toObject();
        ShapePoint p;
        p.x = po.value(QStringLiteral("x")).toDouble();
        p.y = po.value(QStringLiteral("y")).toDouble();
        p.shape = static_cast<CurveShape>(
            std::clamp(po.value(QStringLiteral("curve")).toInt(), 0, kCurveShapes - 1));
        const QJsonArray grips = po.value(QStringLiteral("bezier")).toArray();
        if (grips.size() == 4)
            for (int i = 0; i < 4; ++i) p.bezier[static_cast<std::size_t>(i)] = grips.at(i).toDouble();
        fresh.points.push_back(p);
    }
    fresh.sanitize();
    shape = std::move(fresh);
    return true;
}

Distribution distribute(std::int64_t durationMs, std::int64_t fadeInMs, std::int64_t fadeOutMs,
                    const std::vector<SegmentPlacement>& pieces)
{
    const std::int64_t duration = std::max<std::int64_t>(0, durationMs);
    Distribution v;
    v.pieces.resize(pieces.size());
    v.out.fromMs = v.out.toMs = duration;

    // The requests: each part where it would lie without the others.
    std::vector<Part> parts;
    parts.reserve(pieces.size() + 2);
    if (fadeInMs > 0) parts.push_back({0, fadeInMs, fadeInMs, -1.0, -1, &v.in});
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const double placement = std::clamp(pieces[i].placement, 0.0, 1.0);
        const auto center = static_cast<std::int64_t>(std::llround(placement * static_cast<double>(duration)));
        const std::int64_t extent = std::max<std::int64_t>(0, pieces[i].extentMs);
        // if it extends beyond an edge, it moves inside
        const std::int64_t from =
            extent >= duration ? 0 : std::clamp<std::int64_t>(center - extent / 2, 0, duration - extent);
        v.pieces[i].fromMs = v.pieces[i].toMs = from;
        if (extent > 0) parts.push_back({from, from + extent, extent, placement, -1, &v.pieces[i]});
    }
    if (fadeOutMs > 0) parts.push_back({duration - fadeOutMs, duration, fadeOutMs, 2.0, -1, &v.out});

    // Groups: what overlaps belongs together (mere touching does not).
    const int n = static_cast<int>(parts.size());
    std::vector<int> group(static_cast<std::size_t>(n));
    std::iota(group.begin(), group.end(), 0);
    const auto root = [&group](int i) {
        while (group[static_cast<std::size_t>(i)] != i) i = group[static_cast<std::size_t>(i)];
        return i;
    };
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
        {
            const Part& a = parts[static_cast<std::size_t>(i)];
            const Part& b = parts[static_cast<std::size_t>(j)];
            if (a.from < b.to && b.from < a.to) group[static_cast<std::size_t>(root(j))] = root(i);
        }
    for (int i = 0; i < n; ++i) parts[static_cast<std::size_t>(i)].group = root(i);

    // Per group: the space it occupies together, in the ratio of the requests.
    std::stable_sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) {
        return a.group != b.group ? a.group < b.group : a.order < b.order;
    });
    for (std::size_t start = 0; start < parts.size();)
    {
        std::size_t end = start;
        std::int64_t from = parts[start].from;
        std::int64_t to = parts[start].to;
        std::int64_t sum = 0;
        for (; end < parts.size() && parts[end].group == parts[start].group; ++end)
        {
            from = std::min(from, parts[end].from);
            to = std::max(to, parts[end].to);
            sum += parts[end].request;
        }
        from = std::clamp<std::int64_t>(from, 0, duration);
        to = std::clamp<std::int64_t>(to, from, duration);
        const std::int64_t slot = to - from;
        std::int64_t soFar = 0;
        std::int64_t place = from;
        for (std::size_t i = start; i < end; ++i)
        {
            soFar += parts[i].request;
            // the last part of the group ends flush
            const std::int64_t next =
                i + 1 == end ? to
                              : from + static_cast<std::int64_t>(std::llround(
                                          static_cast<double>(slot) * static_cast<double>(soFar) /
                                          static_cast<double>(sum)));
            Area& b = *parts[i].target;
            b.fromMs = place;
            b.toMs = std::max(place, next);
            b.compressed = b.extentMs() < parts[i].request;
            place = b.toMs;
        }
        start = end;
    }
    return v;
}

}  // namespace lumi::composer
