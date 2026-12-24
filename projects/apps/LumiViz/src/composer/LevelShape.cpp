/**
 * @file Pegelform.cpp
 * @brief Composer: Form einer Blende oder eines Mittelstuecks, Platz der Teile
 *        im Clip (Stufe C4 Teil 2)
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

/// Ein Teil beim Verteilen: sein Wunsch und, nach dem Rechnen, sein Platz.
struct Part
{
    std::int64_t from = 0;
    std::int64_t to = 0;
    std::int64_t request = 0;
    double order = 0.0;  ///< Reihenfolge in einer Gruppe
    int group = -1;
    Area* target = nullptr;
};

}  // namespace

double curveValue(CurveShape form, double t)
{
    t = std::clamp(t, 0.0, 1.0);
    switch (form)
    {
        case CurveShape::SCurve: return t * t * (3.0 - 2.0 * t);
        case CurveShape::EaseIn: return t * t;
        case CurveShape::EaseOut: return 1.0 - (1.0 - t) * (1.0 - t);
        case CurveShape::Exponential: return t * t * t;
        case CurveShape::Hold: return t >= 1.0 ? 1.0 : 0.0;
        case CurveShape::Bezier: break;  // ohne Anfasser: linear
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
    // Die Kurve ist (x(s), y(s)); gesucht ist y an der Stelle x = t. Mit
    // Anfassern in 0…1 steigt x(s) stetig — Halbieren genuegt.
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
    return point.form == CurveShape::Bezier ? bezierValue(point.bezier, t) : curveValue(point.form, t);
}

bool simple(const LevelShape& form)
{
    return form.points.size() == 2;
}

double LevelShape::value(double x) const
{
    if (points.empty()) return art == FormArt::Fade ? std::clamp(x, 0.0, 1.0) : 1.0;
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

    const bool fade = art == FormArt::Fade;
    if (points.empty() || points.front().x > 0.0)
        points.insert(points.begin(), ShapePoint{0.0, fade ? 0.0 : 1.0});
    // der letzte Punkt bei x = 1 — ein einzelner Punkt bei 0 zaehlt nicht als Ende
    if (points.size() < 2 || points.back().x < 1.0) points.push_back(ShapePoint{1.0, 1.0});
    if (fade)
    {
        points.front().y = 0.0;
        points.back().y = 1.0;
    }
}

LevelShape simpleFade(CurveShape form, const BezierHandles& bezier)
{
    LevelShape f;
    f.art = FormArt::Fade;
    f.points = {ShapePoint{0.0, 0.0, form, bezier}, ShapePoint{1.0, 1.0}};
    return f;
}

LevelShape dip()
{
    LevelShape f;
    f.art = FormArt::Piece;
    f.points = {ShapePoint{0.0, 1.0, CurveShape::SCurve}, ShapePoint{0.5, 0.0, CurveShape::SCurve},
                ShapePoint{1.0, 1.0}};
    return f;
}

double fadeLevel(const LevelShape& form, double x, bool atEnd)
{
    x = std::clamp(x, 0.0, 1.0);
    return form.value(atEnd ? 1.0 - x : x);
}

double segmentLevel(const LevelShape& form, double x, bool flipped)
{
    const double level = form.value(std::clamp(x, 0.0, 1.0));
    return flipped ? 1.0 - level : level;
}

bool same(const LevelShape& a, const LevelShape& b)
{
    return formAlsJson(a) == formAlsJson(b);
}

QJsonObject formAlsJson(const LevelShape& form)
{
    QJsonArray points;
    for (const ShapePoint& p : form.points)
    {
        QJsonObject po;
        po.insert(QStringLiteral("x"), p.x);
        po.insert(QStringLiteral("y"), p.y);
        po.insert(QStringLiteral("curve"), static_cast<int>(p.form));
        if (p.form == CurveShape::Bezier)
            po.insert(QStringLiteral("bezier"),
                      QJsonArray{p.bezier[0], p.bezier[1], p.bezier[2], p.bezier[3]});
        points.append(po);
    }
    QJsonObject o;
    o.insert(QStringLiteral("kind"), form.art == FormArt::Piece ? QStringLiteral("shape")
                                                                 : QStringLiteral("fade"));
    o.insert(QStringLiteral("points"), points);
    return o;
}

bool shapeFromJson(const QJsonObject& object, LevelShape& form)
{
    if (!object.value(QStringLiteral("points")).isArray()) return false;
    LevelShape fresh;
    fresh.art = object.value(QStringLiteral("kind")).toString() == QLatin1String("shape")
                  ? FormArt::Piece
                  : FormArt::Fade;
    const QJsonArray points = object.value(QStringLiteral("points")).toArray();
    for (const QJsonValue& pv : points)
    {
        const QJsonObject po = pv.toObject();
        ShapePoint p;
        p.x = po.value(QStringLiteral("x")).toDouble();
        p.y = po.value(QStringLiteral("y")).toDouble();
        p.form = static_cast<CurveShape>(
            std::clamp(po.value(QStringLiteral("curve")).toInt(), 0, kCurveShapes - 1));
        const QJsonArray grips = po.value(QStringLiteral("bezier")).toArray();
        if (grips.size() == 4)
            for (int i = 0; i < 4; ++i) p.bezier[static_cast<std::size_t>(i)] = grips.at(i).toDouble();
        fresh.points.push_back(p);
    }
    fresh.sanitize();
    form = std::move(fresh);
    return true;
}

Distribution distribute(std::int64_t durationMs, std::int64_t fadeInMs, std::int64_t fadeOutMs,
                    const std::vector<SegmentPlacement>& pieces)
{
    const std::int64_t duration = std::max<std::int64_t>(0, durationMs);
    Distribution v;
    v.pieces.resize(pieces.size());
    v.out.fromMs = v.out.toMs = duration;

    // Die Wuensche: jedes Teil dort, wo es ohne die anderen laege.
    std::vector<Part> parts;
    parts.reserve(pieces.size() + 2);
    if (fadeInMs > 0) parts.push_back({0, fadeInMs, fadeInMs, -1.0, -1, &v.in});
    for (std::size_t i = 0; i < pieces.size(); ++i)
    {
        const double placement = std::clamp(pieces[i].placement, 0.0, 1.0);
        const auto center = static_cast<std::int64_t>(std::llround(placement * static_cast<double>(duration)));
        const std::int64_t extent = std::max<std::int64_t>(0, pieces[i].extentMs);
        // ragt es ueber eine Kante, rueckt es hinein
        const std::int64_t from =
            extent >= duration ? 0 : std::clamp<std::int64_t>(center - extent / 2, 0, duration - extent);
        v.pieces[i].fromMs = v.pieces[i].toMs = from;
        if (extent > 0) parts.push_back({from, from + extent, extent, placement, -1, &v.pieces[i]});
    }
    if (fadeOutMs > 0) parts.push_back({duration - fadeOutMs, duration, fadeOutMs, 2.0, -1, &v.out});

    // Gruppen: was sich ueberdeckt, gehoert zusammen (blosses Beruehren nicht).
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

    // Je Gruppe: der Platz, den sie zusammen belegt, im Verhaeltnis der Wuensche.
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
            // das letzte Teil der Gruppe schliesst buendig ab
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
