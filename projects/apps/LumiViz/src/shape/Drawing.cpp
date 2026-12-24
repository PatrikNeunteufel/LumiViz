/**
 * @file Zeichnen.cpp
 * @brief Klang aus einer Form: Pen und Move point am Pfad (Stufe 20a)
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

/// Naeher als das liegen zwei Punkte aufeinander.
constexpr double kSame = 1e-9;

bool same(QPointF a, QPointF b)
{
    return std::abs(a.x() - b.x()) < kSame && std::abs(a.y() - b.y()) < kSame;
}

/// Wo ein Ankerpunkt im Pfad steht: das Element seines Orts, und ob er das
/// Ende einer Kurve ist (dann steht ihr zweiter Griff gleich davor).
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

/// Ist der Zug geschlossen — liegt der letzte Ankerpunkt auf dem ersten?
bool closed(const QPainterPath& path, const std::vector<Anchor>& anchors)
{
    return anchors.size() > 2 && same(place(path, anchors.front().element), place(path, anchors.back().element));
}

/// Ein Element um `schritt` verschieben.
void move(QPainterPath& path, int element, QPointF step)
{
    const QPointF old = place(path, element);
    path.setElementPositionAt(element, old.x() + step.x(), old.y() + step.y());
}

/// Douglas-Peucker: welche Punkte zwischen `von` und `bis` bleiben muessen.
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
    std::size_t wo = from;
    for (std::size_t i = from + 1; i < to; ++i)
    {
        const QPointF p = points[i];
        // Abstand zur Geraden durch a und b; liegen a und b aufeinander (ein Zug zurueck zum Anfang), zu a
        const double distance = length > kSame ? std::abs(dy * (p.x() - a.x()) - dx * (p.y() - a.y())) / length
                                                : std::hypot(p.x() - a.x(), p.y() - a.y());
        if (distance > farthest)
        {
            farthest = distance;
            wo = i;
        }
    }
    if (farthest <= tolerance) return;
    stays[wo] = true;
    simplify(points, from, wo, tolerance, stays);
    simplify(points, wo, to, tolerance, stays);
}

}  // namespace

int appendFreehand(QPainterPath& path, const std::vector<QPointF>& tension, double tolerance)
{
    // doppelte Punkte (die Maus stand) heraus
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

    // glaetten: gleitendes Mittel ueber fuenf Punkte, die Enden bleiben, wo sie sind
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

    // vereinfachen: nur die Punkte, ohne die der Zug weiter als `toleranz` abwiche
    std::vector<bool> stays(smooth.size(), false);
    stays.front() = true;
    stays.back() = true;
    simplify(smooth, 0, smooth.size() - 1, std::max(tolerance, 0.0), stays);
    std::vector<QPointF> anchors;
    for (std::size_t i = 0; i < smooth.size(); ++i)
        if (stays[i]) anchors.push_back(smooth[i]);

    // Kurven durch die Ankerpunkte (Catmull-Rom als kubische Bezier-Stuecke);
    // an den Enden zeigt die Tangente zum Nachbarn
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
    // zwei Punkte mit einer Kurve dazwischen umschliessen eine Flaeche; zwei mit einer Strecke nicht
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
    const bool zu = closed(path, all);
    const int number = static_cast<int>(all.size()) - (zu ? 1 : 0);
    if (anchors < 0 || anchors >= number) return false;

    const auto slide = [&path](const Anchor& a, QPointF step) {
        move(path, a.element, step);
        // der zweite Griff der Kurve, die hier endet
        if (a.curveEnd) move(path, a.element - 1, step);
        // der erste Griff der Kurve, die hier beginnt
        if (a.element + 1 < path.elementCount() && path.elementAt(a.element + 1).type == QPainterPath::CurveToElement)
            move(path, a.element + 1, step);
    };
    const Anchor& a = all[static_cast<std::size_t>(anchors)];
    const QPointF step = target - place(path, a.element);
    slide(a, step);
    // im geschlossenen Zug liegt das Ende auf dem Anfang: es geht mit
    if (zu && anchors == 0) slide(all.back(), step);
    return true;
}

}  // namespace lumi::shape
