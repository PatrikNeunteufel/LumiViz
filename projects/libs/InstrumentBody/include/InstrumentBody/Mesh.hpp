/**
 * @file Mesh.hpp
 * @brief The mesh of the instrument body: the interface of the mesh provider, the
 *        check quantities of a mesh and what is meshed from a build plan
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decision Patrik S147: BM4 a, stage 31c-2)
 *
 * **Interface (BM4 a, pattern BM5-1 a):** a `MeshProvider` receives the outline,
 * constraint lines and element size and returns nodes and triangles. No type
 * of a third-party library passes beyond it — the first implementation with CDT
 * is confined to `MeshCdt.hpp`; an own generator will be a second
 * implementation of the same interface and compared with the same checks.
 *
 * **Constraint lines** are the borders of every rib and every bridge (center line ±
 * half the width): the thickness jumps there, so edges should lie there. They
 * are clipped at the outline.
 *
 * **Element size** after MAESSTRO (Elie, Cotte & Boutillon 2022, eq. 1): a
 * quarter of the shortest bending wave across the grain at the highest frequency,
 * λ = √(2π / f) · (D / (ρ h))^¼ with D = E_y h³ / 12 — here at the thinnest
 * spot of the plate.
 *
 * Pure C++ without Qt and without any third-party library.
 */
#pragma once

#include "InstrumentBody/BuildPlan.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

namespace lumi::body
{

/// What a mesh provider is to mesh.
struct MeshJob
{
    std::vector<Point2> outline;                    ///< closed, the first point not repeated
    std::vector<std::vector<Point2>> constraintLines;  ///< open polylines within the outline; they may cross
    /// holes (KQ7 a): one closed inner outline per hole, entirely within the outline; no triangle is created in the hole
    std::vector<std::vector<Point2>> holes;
    double edge = 0.0;                            ///< m: edge length of the elements (taken as equilateral)
    double smallestAngleDegrees = 25.0;             ///< no triangle more acute — except at corners of the input
};

/// A mesh of triangles. The nodes of every triangle counterclockwise.
struct Mesh
{
    std::vector<Point2> nodes;
    std::vector<std::array<int, 3>> triangles;
    /// edges on the outline or a constraint line (node pairs, smaller first, sorted)
    std::vector<std::array<int, 2>> constraintEdges;
    /// Edges on the rim of a hole (node pairs, smaller first, sorted): rim of the plate, but
    /// free — no support holds them (KQ7 a). Empty without holes.
    std::vector<std::array<int, 2>> holeEdges;
    std::string errorText;  ///< empty = in order
    /// what the mesh provider could not refine (triangles or edges); for information only
    std::size_t unrefined = 0;

    [[nodiscard]] bool operator==(const Mesh&) const = default;
};

/// The interface (BM4 a). An implementation is stateless: two calls with
/// the same job give the same mesh.
class MeshProvider
{
public:
    virtual ~MeshProvider() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual Mesh createMesh(const MeshJob& job) const = 0;
};

// --- check quantities ------------------------------------------------------------

/// The area of a triangle, signed (positive = counterclockwise).
[[nodiscard]] inline double area(const Mesh& n, const std::array<int, 3>& d)
{
    const Point2 a = n.nodes[d[0]], b = n.nodes[d[1]], c = n.nodes[d[2]];
    return ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) / 2.0;
}

/// The sum of the triangle areas.
[[nodiscard]] inline double area(const Mesh& n)
{
    double s = 0.0;
    for (const auto& d : n.triangles) s += area(n, d);
    return s;
}

/// The smallest interior angle of a triangle in degrees.
[[nodiscard]] inline double smallestAngleDegrees(const Mesh& n, const std::array<int, 3>& d)
{
    double smallest = 180.0;
    for (int k = 0; k < 3; ++k)
    {
        const Point2 p = n.nodes[d[k]], a = n.nodes[d[(k + 1) % 3]], b = n.nodes[d[(k + 2) % 3]];
        const double ux = a.x - p.x, uy = a.y - p.y, vx = b.x - p.x, vy = b.y - p.y;
        const double w = std::atan2(std::abs(ux * vy - uy * vx), ux * vx + uy * vy);
        smallest = std::min(smallest, w * 180.0 / std::numbers::pi);
    }
    return smallest;
}

/// The longest edge of a triangle in m.
[[nodiscard]] inline double longestEdge(const Mesh& n, const std::array<int, 3>& d)
{
    double l = 0.0;
    for (int k = 0; k < 3; ++k)
    {
        const Point2 a = n.nodes[d[k]], b = n.nodes[d[(k + 1) % 3]];
        l = std::max(l, std::hypot(b.x - a.x, b.y - a.y));
    }
    return l;
}

/// The largest area a triangle should have for the edge `edge`: that of an
/// equilateral triangle with this edge.
[[nodiscard]] inline double largestArea(double edge)
{
    return std::sqrt(3.0) / 4.0 * edge * edge;
}

/// Does the line segment a–b lie entirely on constraint edges of the mesh? (The edges may divide it into
/// pieces; the check is that their lengths on the segment fill the segment.)
[[nodiscard]] inline bool onConstraintEdges(const Mesh& n, Point2 a, Point2 b, double tolerance = 1e-9)
{
    const double lx = b.x - a.x, ly = b.y - a.y;
    const double length = std::hypot(lx, ly);
    if (length <= 0.0) return true;
    double covered = 0.0;
    for (const auto& k : n.constraintEdges)
    {
        const Point2 p = n.nodes[k[0]], q = n.nodes[k[1]];
        const auto distance = [&](Point2 r) { return std::abs((r.x - a.x) * ly - (r.y - a.y) * lx) / length; };
        if (distance(p) > tolerance * (1.0 + length) || distance(q) > tolerance * (1.0 + length)) continue;
        const double tp = ((p.x - a.x) * lx + (p.y - a.y) * ly) / (length * length);
        const double tq = ((q.x - a.x) * lx + (q.y - a.y) * ly) / (length * length);
        const double lo = std::clamp(std::min(tp, tq), 0.0, 1.0), hi = std::clamp(std::max(tp, tq), 0.0, 1.0);
        covered += (hi - lo) * length;
    }
    return std::abs(covered - length) <= 1e-6 * (1.0 + length);
}

// --- what is meshed from the build plan -----------------------------------------

/// The shortest bending wave in m of an orthotropic plate of thickness `h` at `f` Hz,
/// across the grain (MAESSTRO eq. 1).
[[nodiscard]] inline double shortestBendingWave(const Material& m, double h, double f)
{
    const Material v = completed(m);
    const double d = v.ey * h * h * h / 12.0;
    return std::sqrt(2.0 * std::numbers::pi / f) * std::pow(d / (v.density * h), 0.25);
}

/// The edge length for modes up to `fmax` Hz: a quarter of the shortest bending wave
/// at the thinnest spot of the plate (MAESSTRO: l_c ≤ λ_min / 4). 0 = no material.
[[nodiscard]] inline double elementEdge(const BuildPlan& plan, double fmax)
{
    const Material* m = findMaterial(plan, plan.plate.material);
    if (!m || fmax <= 0.0) return 0.0;
    double h = plan.plate.thickness;
    for (const double v : plan.plate.thicknessGrid.values)
        if (!std::isnan(v)) h = std::min(h, v);
    return shortestBendingWave(*m, h, fmax) / 4.0;
}

/// A polyline shifted by `distance` m to the left (positive) or right; per point
/// the normal averaged from the adjacent pieces.
[[nodiscard]] inline std::vector<Point2> shifted(const std::vector<Point2>& line, const std::vector<double>& distance)
{
    std::vector<Point2> out;
    const std::size_t n = line.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        double nx = 0.0, ny = 0.0;
        for (const std::size_t s : {k == 0 ? k : k - 1, k + 1 < n ? k : k - 1})
        {
            const double dx = line[s + 1].x - line[s].x, dy = line[s + 1].y - line[s].y;
            const double l = std::hypot(dx, dy);
            if (l > 0.0)
            {
                nx += -dy / l;
                ny += dx / l;
            }
        }
        const double l = std::hypot(nx, ny);
        out.push_back(l > 0.0 ? Point2{line[k].x + distance[k] * nx / l, line[k].y + distance[k] * ny / l} : line[k]);
    }
    return out;
}

/// The rim edges of a mesh (edges with only one triangle) whose center lies on the rim of one of the
/// holes — node pairs, smaller first, sorted. `tolerance` in m.
[[nodiscard]] inline std::vector<std::array<int, 2>> holeEdgesOf(const Mesh& n, const std::vector<std::vector<Point2>>& holes,
                                                                    double tolerance)
{
    std::vector<std::array<int, 2>> out;
    if (holes.empty()) return out;
    std::vector<std::array<int, 2>> all;
    for (const auto& d : n.triangles)
        for (int r = 0; r < 3; ++r) all.push_back({std::min(d[r], d[(r + 1) % 3]), std::max(d[r], d[(r + 1) % 3])});
    std::sort(all.begin(), all.end());
    for (std::size_t k = 0; k < all.size(); ++k)
    {
        const bool doubled = (k > 0 && all[k - 1] == all[k]) || (k + 1 < all.size() && all[k + 1] == all[k]);
        if (doubled) continue;
        const Point2 a = n.nodes[all[k][0]], b = n.nodes[all[k][1]];
        const Point2 center{(a.x + b.x) / 2.0, (a.y + b.y) / 2.0};
        for (const auto& hole : holes)
        {
            if (nearestRimPoint(hole, center).distance <= tolerance)
            {
                out.push_back(all[k]);
                break;
            }
        }
    }
    return out;
}

/// A polyline clipped at the outline: returns the pieces that lie inside — with
/// `keepOuter` the pieces that lie outside (this is how a bar ends at the rim of a hole).
[[nodiscard]] inline std::vector<std::vector<Point2>> insideOutline(const std::vector<Point2>& line, const std::vector<Point2>& outline,
                                                               bool keepOuter = false)
{
    std::vector<std::vector<Point2>> pieces;
    std::vector<Point2> current;
    const auto intersection = [&](Point2 a, Point2 b) {
        // the first intersection from a to b with the outline
        double tBest = 2.0;
        for (std::size_t k = 0; k < outline.size(); ++k)
        {
            const Point2 p = outline[k], q = outline[(k + 1) % outline.size()];
            const double rx = b.x - a.x, ry = b.y - a.y, sx = q.x - p.x, sy = q.y - p.y;
            const double denominator = rx * sy - ry * sx;
            if (std::abs(denominator) < 1e-15) continue;
            const double t = ((p.x - a.x) * sy - (p.y - a.y) * sx) / denominator;
            const double u = ((p.x - a.x) * ry - (p.y - a.y) * rx) / denominator;
            if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) tBest = std::min(tBest, t);
        }
        return Point2{a.x + tBest * (b.x - a.x), a.y + tBest * (b.y - a.y)};
    };
    for (std::size_t k = 0; k < line.size(); ++k)
    {
        const bool inside = inner(outline, line[k]) != keepOuter;
        if (k > 0)
        {
            const bool previousInside = inner(outline, line[k - 1]) != keepOuter;
            if (previousInside && !inside) current.push_back(intersection(line[k - 1], line[k]));
            if (!previousInside && inside) current.push_back(intersection(line[k], line[k - 1]));
        }
        if (inside) current.push_back(line[k]);
        else if (!current.empty())
        {
            if (current.size() >= 2) pieces.push_back(current);
            current.clear();
        }
    }
    if (current.size() >= 2) pieces.push_back(current);
    return pieces;
}

/// The job for a build plan: the outline of the plate and the two borders of every
/// rib and every bridge, clipped at the outline; edges for modes up to `fmax` Hz.
[[nodiscard]] inline MeshJob meshJob(const BuildPlan& plan, double fmax)
{
    MeshJob a;
    a.outline = plan.plate.outline;
    a.edge = elementEdge(plan, fmax);
    for (const auto* ribList : {&plan.ribs, &plan.bridges})
    {
        for (const Rib& l : *ribList)
        {
            for (const double side : {0.5, -0.5})
            {
                std::vector<double> distance;
                for (const double b : l.width) distance.push_back(side * b);
                std::vector<std::vector<Point2>> pieces = insideOutline(shifted(l.line, distance), plan.plate.outline);
                // once more at every hole: what lies in the hole is dropped
                for (const auto& hole : plan.plate.holes)
                {
                    std::vector<std::vector<Point2>> rest;
                    for (const auto& piece : pieces)
                        for (auto& part : insideOutline(piece, hole, true)) rest.push_back(std::move(part));
                    pieces = std::move(rest);
                }
                for (auto& piece : pieces) a.constraintLines.push_back(std::move(piece));
            }
        }
    }
    a.holes = plan.plate.holes;
    return a;
}

}  // namespace lumi::body
