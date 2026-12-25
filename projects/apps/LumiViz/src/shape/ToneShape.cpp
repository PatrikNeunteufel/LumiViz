/**
 * @file ToneShape.cpp
 * @brief Sound from a shape: a drawing prepared for the tone (see header)
 */

#include "shape/ToneShape.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <mutex>
#include <utility>

namespace lumi::shape
{

namespace
{

/// The length of a closed path.
double length(const std::vector<Point>& points)
{
    double sum = 0.0;
    for (std::size_t i = 0; i < points.size(); ++i) sum += std::abs(points[(i + 1) % points.size()] - points[i]);
    return sum;
}

Point centroid(const std::vector<Point>& points)
{
    Point sum{0.0, 0.0};
    for (const Point& p : points) sum += p;
    return points.empty() ? sum : sum / static_cast<double>(points.size());
}

/// The point of `points` that is nearest to `target`.
std::size_t next(const std::vector<Point>& points, const Point& target)
{
    std::size_t best = 0;
    double distance = std::norm(points[0] - target);
    for (std::size_t i = 1; i < points.size(); ++i)
        if (const double d = std::norm(points[i] - target); d < distance)
        {
            distance = d;
            best = i;
        }
    return best;
}

/// Where two paths come closest to each other: first coarsely (every 16th point against
/// every 16th), then alternately exactly — every point of the one against the
/// one found on the other, until nothing moves any more.
std::pair<std::size_t, std::size_t> nearestPair(const std::vector<Point>& a, const std::vector<Point>& b)
{
    constexpr std::size_t kCoarse = 16;
    std::size_t ia = 0;
    std::size_t ib = 0;
    double distance = std::norm(a[0] - b[0]);
    for (std::size_t i = 0; i < a.size(); i += kCoarse)
        for (std::size_t j = 0; j < b.size(); j += kCoarse)
            if (const double d = std::norm(a[i] - b[j]); d < distance)
            {
                distance = d;
                ia = i;
                ib = j;
            }
    for (int round = 0; round < 8; ++round)
    {
        const std::size_t newB = next(b, a[ia]);
        const std::size_t newA = next(a, b[newB]);
        if (newA == ia && newB == ib) break;
        ia = newA;
        ib = newB;
    }
    return {ia, ib};
}

struct Key
{
    QString ref;
    int contour = 0;
    [[nodiscard]] bool operator<(const Key& o) const
    {
        return contour != o.contour ? contour < o.contour : ref < o.ref;
    }
};

std::mutex& mutex()
{
    static std::mutex one;
    return one;
}

std::map<Key, std::shared_ptr<const ToneShape>>& rememberedShapes()
{
    static std::map<Key, std::shared_ptr<const ToneShape>> one;
    return one;
}

/// A piece of the way: this much of a contour starting at `from` (0 … 1 on its path).
struct Piece
{
    std::size_t tension = 0;
    double from = 0.0;
    double keyRange = 1.0;  ///< 1 = once all the way around
};

/// The way of the pen: the contours meant (y upward, in the dimensions of the
/// drawing) and the pieces in the order in which it travels them;
/// between two pieces (and from the last to the first) it jumps.
struct Path
{
    std::vector<std::vector<Point>> polylines;
    std::vector<int> ids;
    std::vector<Piece> pieces;
};

std::size_t slotAt(const std::vector<Point>& tension, double position)
{
    const double n = static_cast<double>(tension.size());
    return static_cast<std::size_t>(std::llround((position - std::floor(position)) * n)) % tension.size();
}

double positionOf(const std::vector<Point>& tension, std::size_t slot)
{
    return static_cast<double>(slot) / static_cast<double>(tension.size());
}

/// How far it is from `position` forward to `target`, on a round trip (0 … 1).
double forward(double position, double target)
{
    const double d = target - position;
    return d - std::floor(d);
}

/// Shortest (B1 a): every contour is traveled once completely and left
/// where it was entered; sought are the order and the gates with which all
/// jumps together are short. An approximation: alternately the gates for the
/// order (per gate the point that is nearest to its two neighbors
/// together) and the order for the gates (2-opt; the first contour
/// of the list stays in front).
void shortest(const std::vector<std::vector<Point>>& polylines, std::vector<std::size_t>& sequence, std::vector<std::size_t>& gate)
{
    const std::size_t n = polylines.size();
    const auto place = [&](std::size_t slotInSequence) {
        const std::size_t z = sequence[slotInSequence % n];
        return polylines[z][gate[z]];
    };
    const auto cost = [&](std::size_t a, std::size_t b) { return std::abs(place(a) - place(b)); };
    for (int round = 0; round < 6; ++round)
    {
        // the gates for the order
        for (std::size_t k = 0; k < n; ++k)
        {
            const Point previous = place(k + n - 1);
            const Point after = place(k + 1);
            const std::vector<Point>& tension = polylines[sequence[k]];
            std::size_t best = gate[sequence[k]];
            double shortestDistance = std::abs(tension[best] - previous) + std::abs(tension[best] - after);
            for (std::size_t i = 0; i < tension.size(); ++i)
                if (const double d = std::abs(tension[i] - previous) + std::abs(tension[i] - after); d < shortestDistance)
                {
                    shortestDistance = d;
                    best = i;
                }
            gate[sequence[k]] = best;
        }
        // the order for the gates (2-opt), the first one stays in front
        bool better = true;
        for (int steps = 0; better && steps < 64; ++steps)
        {
            better = false;
            for (std::size_t a = 1; a + 1 < n; ++a)
                for (std::size_t b = a + 1; b < n; ++b)
                {
                    const double old = cost(a - 1, a) + cost(b, b + 1);
                    const double fresh = std::abs(place(a - 1) - place(b)) + std::abs(place(a) - place(b + 1));
                    if (fresh + 1e-12 < old)
                    {
                        std::reverse(sequence.begin() + static_cast<std::ptrdiff_t>(a), sequence.begin() + static_cast<std::ptrdiff_t>(b) + 1);
                        better = true;
                    }
                }
        }
    }
}

/// The way for a drawing (see `toneShape`).
Path plane(const Drawing& drawing, int contour)
{
    Path path;
    for (const Contour& k : drawing.contours)
    {
        if (contour == 0 ? !k.selected : k.id != contour) continue;
        std::vector<Point> points = sample(k.path);
        if (points.empty()) continue;
        path.polylines.push_back(std::move(points));
        path.ids.push_back(k.id);
    }
    const std::size_t number = path.polylines.size();
    if (number == 0) return path;
    if (number == 1)
    {
        path.pieces.push_back({0, 0.0, 1.0});
        return path;
    }

    // In the order of the list (B1 b, the default): from the first to the second where they come closest to
    // each other; every further one at the point nearest to the last gate — also the start for Shortest
    std::vector<std::size_t> gate(number, 0);
    {
        const auto [first, second] = nearestPair(path.polylines[0], path.polylines[1]);
        gate[0] = first;
        gate[1] = second;
        for (std::size_t i = 2; i < number; ++i) gate[i] = next(path.polylines[i], path.polylines[i - 1][gate[i - 1]]);
    }
    std::vector<std::size_t> sequence(number);
    for (std::size_t i = 0; i < number; ++i) sequence[i] = i;

    if (drawing.jumps == Jumps::ByHand)
    {
        // By hand (B1 d, G2 a): the bridgings between the contours meant, without a ring (one that would close
        // a ring is left out). The pen walks every tree: at a bridging it leaves the contour,
        // travels the other one (with everything attached to it) and comes back at the same position. What no
        // bridging reaches is added in the order of the list, entered at the point nearest to the last one.
        struct Edge
        {
            std::size_t a = 0;
            std::size_t b = 0;
            double positionA = 0.0;
            double positionB = 0.0;
        };
        std::vector<Edge> edges;
        std::vector<std::size_t> group(number);
        for (std::size_t i = 0; i < number; ++i) group[i] = i;
        const auto root = [&group](std::size_t i) {
            while (group[i] != i) i = group[i] = group[group[i]];
            return i;
        };
        const auto slotOf = [&path](int id) {
            const auto it = std::find(path.ids.begin(), path.ids.end(), id);
            return it == path.ids.end() ? path.ids.size() : static_cast<std::size_t>(it - path.ids.begin());
        };
        for (const Bridging& br : drawing.bridgings)
        {
            const std::size_t a = slotOf(br.from);
            const std::size_t b = slotOf(br.to);
            if (a >= number || b >= number || a == b || root(a) == root(b)) continue;
            group[root(a)] = root(b);
            edges.push_back({a, b, positionOf(path.polylines[a], next(path.polylines[a], Point{br.fromPoint.x(), -br.fromPoint.y()})),
                              positionOf(path.polylines[b], next(path.polylines[b], Point{br.toPoint.x(), -br.toPoint.y()}))});
        }
        std::vector<bool> visited(number, false);
        constexpr double kNothing = 1e-9;
        const std::function<void(std::size_t, double, std::size_t)> traverse = [&](std::size_t z, double entry, std::size_t fromEdge) {
            visited[z] = true;
            // the bridgings on this contour, in travel direction from the entry
            std::vector<std::pair<double, std::size_t>> branches;
            for (std::size_t k = 0; k < edges.size(); ++k)
            {
                if (k == fromEdge) continue;
                if (edges[k].a == z && !visited[edges[k].b]) branches.emplace_back(edges[k].positionA, k);
                if (edges[k].b == z && !visited[edges[k].a]) branches.emplace_back(edges[k].positionB, k);
            }
            std::stable_sort(branches.begin(), branches.end(), [entry](const auto& x, const auto& y) {
                return forward(entry, x.first) < forward(entry, y.first);
            });
            double now = entry;
            double traveled = 0.0;
            for (const auto& [position, k] : branches)
            {
                const std::size_t otherEnd = edges[k].a == z ? edges[k].b : edges[k].a;
                if (visited[otherEnd]) continue;
                const double piece = forward(now, position);
                if (piece > kNothing) path.pieces.push_back({z, now, piece});
                traveled += piece;
                now = position;
                traverse(otherEnd, edges[k].a == z ? edges[k].positionB : edges[k].positionA, k);
            }
            const double rest = branches.empty() ? 1.0 : 1.0 - traveled;
            if (rest > kNothing) path.pieces.push_back({z, now, rest});
        };
        std::size_t last = 0;
        double lastPosition = 0.0;
        for (std::size_t z = 0; z < number; ++z)
        {
            if (visited[z]) continue;
            double entry = 0.0;
            if (path.pieces.empty())
            {
                // the start: at the first bridging of this contour, otherwise at its start
                for (const Edge& k : edges)
                    if (k.a == z || k.b == z)
                    {
                        entry = k.a == z ? k.positionA : k.positionB;
                        break;
                    }
            }
            else
            {
                entry = positionOf(path.polylines[z], next(path.polylines[z], path.polylines[last][slotAt(path.polylines[last], lastPosition)]));
            }
            traverse(z, entry, edges.size());
            last = z;
            lastPosition = entry;
        }
        return path;
    }

    if (drawing.jumps == Jumps::Shortest && number > 2) shortest(path.polylines, sequence, gate);
    for (const std::size_t z : sequence) path.pieces.push_back({z, positionOf(path.polylines[z], gate[z]), 1.0});
    return path;
}

/// Where a piece starts and ends, on its path.
Point startOf(const Path& path, const Piece& s)
{
    return path.polylines[s.tension][slotAt(path.polylines[s.tension], s.from)];
}

Point endOf(const Path& path, const Piece& s)
{
    return path.polylines[s.tension][slotAt(path.polylines[s.tension], s.keyRange >= 1.0 ? s.from : s.from + s.keyRange)];
}

/// The mean of the points of a piece.
Point centerOf(const Path& path, const Piece& s)
{
    const std::vector<Point>& tension = path.polylines[s.tension];
    if (s.keyRange >= 1.0) return centroid(tension);
    const std::size_t start = slotAt(tension, s.from);
    const std::size_t number = std::max<std::size_t>(1, static_cast<std::size_t>(std::llround(s.keyRange * static_cast<double>(tension.size()))));
    Point sum{0.0, 0.0};
    for (std::size_t i = 0; i < number; ++i) sum += tension[(start + i) % tension.size()];
    return sum / static_cast<double>(number);
}

}  // namespace

ToneShape toneShape(const Drawing& drawing, int contour)
{
    Path path = plane(drawing, contour);
    ToneShape shape;
    if (path.pieces.empty()) return shape;

    if (path.polylines.size() == 1)
    {
        // one contour: around its centroid, the farthest point at distance 1 (T1 a)
        std::vector<Point>& points = path.polylines.front();
        const Point center = centroid(points);
        double farthest = 0.0;
        for (const Point& p : points) farthest = std::max(farthest, std::abs(p - center));
        const double mass = farthest > 0.0 ? 1.0 / farthest : 1.0;
        for (Point& p : points) p = (p - center) * mass;
        ToneContour one;
        one.series = series(points);
        one.series.center = Point{0.0, 0.0};  // zero anyway, apart from rounding
        shape.contours.push_back(std::move(one));
        return shape;
    }

    // --- the round trip: every piece according to its length, a jump in between (and back to the first)
    const std::size_t number = path.pieces.size();
    shape.jump = kJumpShare;
    std::vector<double> segmentLengths(path.polylines.size(), 0.0);
    for (std::size_t z = 0; z < path.polylines.size(); ++z) segmentLengths[z] = length(path.polylines[z]);
    double total = 0.0;
    for (const Piece& s : path.pieces) total += segmentLengths[s.tension] * s.keyRange;
    const double forContours = 1.0 - shape.jump * static_cast<double>(number);
    // --- the mean of the whole way to the origin, the farthest point to 1
    Point mean{0.0, 0.0};
    std::vector<double> share(number, 0.0);
    for (std::size_t i = 0; i < number; ++i)
    {
        const Piece& s = path.pieces[i];
        share[i] = total > 0.0 ? forContours * segmentLengths[s.tension] * s.keyRange / total : forContours / static_cast<double>(number);
        mean += share[i] * centerOf(path, s);
        const Point from = endOf(path, s);
        const Point to = startOf(path, path.pieces[(i + 1) % number]);
        mean += shape.jump * 0.5 * (from + to);
    }
    double farthest = 0.0;
    for (const std::vector<Point>& tension : path.polylines)
        for (const Point& p : tension) farthest = std::max(farthest, std::abs(p - mean));
    const double mass = farthest > 0.0 ? 1.0 / farthest : 1.0;
    std::vector<Series> allSeries;
    allSeries.reserve(path.polylines.size());
    for (std::vector<Point>& tension : path.polylines)
    {
        for (Point& p : tension) p = (p - mean) * mass;
        allSeries.push_back(series(tension));
    }
    for (std::size_t i = 0; i < number; ++i)
    {
        const Piece& s = path.pieces[i];
        ToneContour one;
        one.series = allSeries[s.tension];
        one.share = share[i];
        one.start = s.from;
        one.keyRange = s.keyRange;
        shape.contours.push_back(std::move(one));
    }
    return shape;
}

std::vector<std::pair<QPointF, QPointF>> jumpLines(const Drawing& drawing)
{
    std::vector<std::pair<QPointF, QPointF>> lines;
    const Path path = plane(drawing, 0);
    if (path.pieces.size() < 2) return lines;
    for (std::size_t i = 0; i < path.pieces.size(); ++i)
    {
        const Point from = endOf(path, path.pieces[i]);
        const Point to = startOf(path, path.pieces[(i + 1) % path.pieces.size()]);
        lines.emplace_back(QPointF(from.real(), -from.imag()), QPointF(to.real(), -to.imag()));  // y downward again
    }
    return lines;
}

bool bridgingAllowed(const Drawing& drawing, int from, int to)
{
    if (from == to || drawing.find(from) == nullptr || drawing.find(to) == nullptr) return false;
    // do the existing bridgings already connect the two (also via others)? Then this one would close a ring
    std::map<int, int> group;
    const std::function<int(int)> root = [&group, &root](int k) {
        const auto it = group.find(k);
        if (it == group.end() || it->second == k) return k;
        return it->second = root(it->second);
    };
    for (const Bridging& br : drawing.bridgings)
    {
        const int a = root(br.from);
        const int b = root(br.to);
        if (a != b) group[a] = b;
    }
    return root(from) != root(to);
}

Point toneValue(const ToneShape& shape, double roundTrip, double harmonics, double highest)
{
    if (shape.contours.empty()) return Point{0.0, 0.0};
    if (shape.contours.size() == 1) return value(shape.contours.front().series, roundTrip, std::min(harmonics, std::max(1.0, highest)));

    double u = roundTrip - std::floor(roundTrip);
    const std::size_t number = shape.contours.size();
    // a piece that owns a part of the round trip is traversed correspondingly faster and carries proportionally
    // fewer; with a part of the contour (extent < 1) correspondingly more
    const auto partials = [&](const ToneContour& k) { return std::min(harmonics, std::max(1.0, highest * k.share / k.keyRange)); };
    const auto end = [](const ToneContour& k) { return k.keyRange >= 1.0 ? k.start : k.start + k.keyRange; };
    for (std::size_t i = 0; i < number; ++i)
    {
        const ToneContour& k = shape.contours[i];
        if (u < k.share) return value(k.series, k.start + u / k.share * k.keyRange, partials(k), /*withCenter=*/true);
        u -= k.share;
        if (u < shape.jump)
        {
            // the jump: straight from where this piece ends to where the next one starts
            const ToneContour& n = shape.contours[(i + 1) % number];
            const Point from = value(k.series, end(k), partials(k), true);
            const Point to = value(n.series, n.start, partials(n), true);
            return from + (to - from) * (u / shape.jump);
        }
        u -= shape.jump;
    }
    // rounding at the end of the round trip: the start of the first one
    const ToneContour& first = shape.contours.front();
    return value(first.series, first.start, partials(first), true);
}

std::shared_ptr<const ToneShape> toneShapeFor(const QString& ref, int contour)
{
    const Key key{ref, contour};
    {
        const std::lock_guard<std::mutex> support(mutex());
        if (const auto matches = rememberedShapes().find(key); matches != rememberedShapes().end()) return matches->second;
    }
    // compute outside the lock: it takes time, and two equal results do no harm
    std::shared_ptr<const ToneShape> fresh;
    Drawing drawing;
    if (!ref.isEmpty() && getDrawing(ref, drawing))
    {
        ToneShape shape = toneShape(drawing, contour);
        if (!shape.empty()) fresh = std::make_shared<const ToneShape>(std::move(shape));
    }
    const std::lock_guard<std::mutex> support(mutex());
    return rememberedShapes().emplace(key, std::move(fresh)).first->second;
}

void forgetToneShapes()
{
    const std::lock_guard<std::mutex> support(mutex());
    rememberedShapes().clear();
}

}  // namespace lumi::shape
