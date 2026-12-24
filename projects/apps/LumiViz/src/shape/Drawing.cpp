/**
 * @file Drawing.cpp
 * @brief Sound from a shape: Pen and Move point on the path (stage 20a)
 */

#include "shape/Drawing.hpp"

#include <QLineF>

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace lumi::shape
{

namespace
{

/// Two points closer than this coincide.
constexpr double kSame = 1e-9;

bool same(QPointF a, QPointF b)
{
    return std::abs(a.x() - b.x()) < kSame && std::abs(a.y() - b.y()) < kSame;
}

/// Where an anchor point is in the path: the element of its place, and whether it is the
/// end of a curve (then its second handle is directly before it).
struct Anchor
{
    int element = 0;
    bool curveEnd = false;
};

std::vector<Anchor> allAnchors(const QPainterPath& path)
{
    std::vector<Anchor> anchors;
    for (int i = 0; i < path.elementCount(); ++i)
    {
        const QPainterPath::Element e = path.elementAt(i);
        if (e.type == QPainterPath::CurveToElement && i + 2 < path.elementCount())
        {
            anchors.push_back({i + 2, true});
            i += 2;
            continue;
        }
        if (e.type == QPainterPath::MoveToElement || e.type == QPainterPath::LineToElement) anchors.push_back({i, false});
    }
    return anchors;
}

QPointF place(const QPainterPath& path, int element)
{
    const QPainterPath::Element e = path.elementAt(element);
    return {e.x, e.y};
}

/// Is the path closed — does the last anchor point lie on the first?
bool closed(const QPainterPath& path, const std::vector<Anchor>& anchors)
{
    return anchors.size() > 2 && same(place(path, anchors.front().element), place(path, anchors.back().element));
}

/// Move an element by `step`.
void move(QPainterPath& path, int element, QPointF step)
{
    const QPointF old = place(path, element);
    path.setElementPositionAt(element, old.x() + step.x(), old.y() + step.y());
}

/// Douglas-Peucker: which points between `from` and `to` must stay.
void simplify(const std::vector<QPointF>& points, std::size_t from, std::size_t to, double tolerance,
                 std::vector<bool>& stays)
{
    if (to <= from + 1) return;
    const QPointF a = points[from];
    const QPointF b = points[to];
    const double dx = b.x() - a.x();
    const double dy = b.y() - a.y();
    const double length = std::hypot(dx, dy);
    double farthest = -1.0;
    std::size_t where = from;
    for (std::size_t i = from + 1; i < to; ++i)
    {
        const QPointF p = points[i];
        // Distance to the straight line through a and b; if a and b coincide (a stroke back to the start), to a
        const double distance = length > kSame ? std::abs(dy * (p.x() - a.x()) - dx * (p.y() - a.y())) / length
                                                : std::hypot(p.x() - a.x(), p.y() - a.y());
        if (distance > farthest)
        {
            farthest = distance;
            where = i;
        }
    }
    if (farthest <= tolerance) return;
    stays[where] = true;
    simplify(points, from, where, tolerance, stays);
    simplify(points, where, to, tolerance, stays);
}

}  // namespace

int appendFreehand(QPainterPath& path, const std::vector<QPointF>& tension, double tolerance)
{
    // remove duplicate points (the mouse stood still)
    std::vector<QPointF> points;
    points.reserve(tension.size());
    for (const QPointF& p : tension)
        if (points.empty() || !same(points.back(), p)) points.push_back(p);
    if (points.empty()) return 0;

    int added = 0;
    if (path.elementCount() == 0)
    {
        path.moveTo(points.front());
        ++added;
    }
    else if (!same(path.currentPosition(), points.front()))
    {
        path.lineTo(points.front());
        ++added;
    }
    if (points.size() < 2) return added;

    // smooth: moving average over five points, the ends stay where they are
    std::vector<QPointF> smooth = points;
    constexpr std::size_t kWidth = 2;
    for (std::size_t i = 1; i + 1 < points.size(); ++i)
    {
        const std::size_t from = i >= kWidth ? i - kWidth : 0;
        const std::size_t to = std::min(points.size() - 1, i + kWidth);
        QPointF sum;
        for (std::size_t j = from; j <= to; ++j) sum += points[j];
        smooth[i] = sum / static_cast<double>(to - from + 1);
    }

    // simplify: only the points without which the stroke would deviate by more than `tolerance`
    std::vector<bool> stays(smooth.size(), false);
    stays.front() = true;
    stays.back() = true;
    simplify(smooth, 0, smooth.size() - 1, std::max(tolerance, 0.0), stays);
    std::vector<QPointF> anchors;
    for (std::size_t i = 0; i < smooth.size(); ++i)
        if (stays[i]) anchors.push_back(smooth[i]);

    // Curves through the anchor points (Catmull-Rom as cubic Bezier pieces);
    // at the ends the tangent points to the neighbor
    for (std::size_t i = 0; i + 1 < anchors.size(); ++i)
    {
        const QPointF p0 = anchors[i == 0 ? 0 : i - 1];
        const QPointF p1 = anchors[i];
        const QPointF p2 = anchors[i + 1];
        const QPointF p3 = anchors[std::min(i + 2, anchors.size() - 1)];
        path.cubicTo(p1 + (p2 - p0) / 6.0, p2 - (p3 - p1) / 6.0, p2);
        ++added;
    }
    return added;
}

bool appendCorner(QPainterPath& path, QPointF point)
{
    if (path.elementCount() == 0)
    {
        path.moveTo(point);
        return true;
    }
    if (same(path.currentPosition(), point)) return false;
    path.lineTo(point);
    return true;
}

std::vector<QPointF> anchorPoints(const QPainterPath& path)
{
    std::vector<Anchor> anchors = allAnchors(path);
    if (closed(path, anchors)) anchors.pop_back();
    std::vector<QPointF> points;
    points.reserve(anchors.size());
    for (const Anchor& a : anchors) points.push_back(place(path, a.element));
    return points;
}

bool canBeClosed(const QPainterPath& path)
{
    const std::vector<QPointF> points = anchorPoints(path);
    if (points.size() >= 3) return true;
    if (points.size() < 2) return false;
    // two points with a curve in between enclose an area; two with a line segment do not
    for (int i = 0; i < path.elementCount(); ++i)
        if (path.elementAt(i).type == QPainterPath::CurveToElement) return true;
    return false;
}

int nearestAnchor(const QPainterPath& path, QPointF point, double radius)
{
    const std::vector<QPointF> points = anchorPoints(path);
    int best = -1;
    double nearest = radius;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const double distance = QLineF(points[i], point).length();
        if (distance <= nearest)
        {
            nearest = distance;
            best = static_cast<int>(i);
        }
    }
    return best;
}

bool moveAnchor(QPainterPath& path, int anchors, QPointF target)
{
    const std::vector<Anchor> all = allAnchors(path);
    const bool isClosed = closed(path, all);
    const int number = static_cast<int>(all.size()) - (isClosed ? 1 : 0);
    if (anchors < 0 || anchors >= number) return false;

    const auto slide = [&path](const Anchor& a, QPointF step) {
        move(path, a.element, step);
        // the second handle of the curve that ends here
        if (a.curveEnd) move(path, a.element - 1, step);
        // the first handle of the curve that starts here
        if (a.element + 1 < path.elementCount() && path.elementAt(a.element + 1).type == QPainterPath::CurveToElement)
            move(path, a.element + 1, step);
    };
    const Anchor& a = all[static_cast<std::size_t>(anchors)];
    const QPointF step = target - place(path, a.element);
    slide(a, step);
    // in the closed path the end lies on the start: it moves along
    if (isClosed && anchors == 0) slide(all.back(), step);
    return true;
}

}  // namespace lumi::shape
