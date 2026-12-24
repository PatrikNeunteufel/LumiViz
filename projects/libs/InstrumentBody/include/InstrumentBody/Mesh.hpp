/**
 * @file Netz.hpp
 * @brief Das Netz des Instrumentkoerpers: die Schnittstelle des Netzgebers, die
 *        Pruefgroessen eines Netzes und was aus einem Bauplan vernetzt wird
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheid Patrik S147: BM4 a, Stufe 31c-2)
 *
 * **Schnittstelle (BM4 a, Muster BM5-1 a):** ein `Netzgeber` bekommt Umriss,
 * Zwangslinien und Elementgroesse und gibt Knoten und Dreiecke zurueck. Kein Typ
 * einer fremden Bibliothek geht ueber sie hinaus — die erste Umsetzung mit CDT
 * steht allein in `NetzCdt.hpp`; ein eigener Generator wird eine zweite
 * Umsetzung derselben Schnittstelle und mit denselben Pruefungen verglichen.
 *
 * **Zwangslinien** sind die Raender jeder Rippe und jedes Stegs (Mittellinie ±
 * halbe Breite): dort springt die Dicke, also sollen dort Kanten liegen. Sie
 * werden am Umriss abgeschnitten.
 *
 * **Elementgroesse** nach MAESSTRO (Elie, Cotte & Boutillon 2022, Gl. 1): ein
 * Viertel der kuerzesten Biegewelle quer zur Faser bei der hoechsten Frequenz,
 * λ = √(2π / f) · (D / (ρ h))^¼ mit D = E_y h³ / 12 — hier an der duennsten
 * Stelle der Platte.
 *
 * Reines C++ ohne Qt und ohne fremde Bibliothek.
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

/// Was ein Netzgeber vernetzen soll.
struct MeshJob
{
    std::vector<Point2> outline;                    ///< geschlossen, der erste Punkt nicht wiederholt
    std::vector<std::vector<Point2>> constraintLines;  ///< offene Linienzuege im Umriss; sie duerfen sich kreuzen
    /// Loecher (KQ7 a): je Loch ein geschlossener Innenumriss, ganz im Umriss; im Loch entsteht kein Dreieck
    std::vector<std::vector<Point2>> holes;
    double edge = 0.0;                            ///< m: Kantenlaenge der Elemente (gleichseitig gedacht)
    double smallestAngleDegrees = 25.0;             ///< kein Dreieck spitzer — ausser an Ecken der Eingabe
};

/// Ein Netz aus Dreiecken. Die Knoten jedes Dreiecks gegen den Uhrzeiger.
struct Mesh
{
    std::vector<Point2> nodes;
    std::vector<std::array<int, 3>> triangles;
    /// Kanten auf dem Umriss oder einer Zwangslinie (Knotenpaare, kleinerer zuerst, sortiert)
    std::vector<std::array<int, 2>> constraintEdges;
    /// Kanten auf dem Rand eines Lochs (Knotenpaare, kleinerer zuerst, sortiert): Rand der Platte, aber
    /// frei — kein Auflager haelt sie (KQ7 a). Ohne Loecher leer.
    std::vector<std::array<int, 2>> holeEdges;
    std::string errorText;  ///< leer = in Ordnung
    /// Was der Netzgeber nicht verfeinern konnte (Dreiecke oder Kanten); nur zur Auskunft
    std::size_t unrefined = 0;

    [[nodiscard]] bool operator==(const Mesh&) const = default;
};

/// Die Schnittstelle (BM4 a). Eine Umsetzung ist zustandslos: zwei Aufrufe mit
/// demselben Auftrag geben dasselbe Netz.
class MeshProvider
{
public:
    virtual ~MeshProvider() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual Mesh createMesh(const MeshJob& job) const = 0;
};

// --- Pruefgroessen ---------------------------------------------------------------

/// Die Flaeche eines Dreiecks, mit Vorzeichen (positiv = gegen den Uhrzeiger).
[[nodiscard]] inline double area(const Mesh& n, const std::array<int, 3>& d)
{
    const Point2 a = n.nodes[d[0]], b = n.nodes[d[1]], c = n.nodes[d[2]];
    return ((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) / 2.0;
}

/// Die Summe der Dreiecksflaechen.
[[nodiscard]] inline double area(const Mesh& n)
{
    double s = 0.0;
    for (const auto& d : n.triangles) s += area(n, d);
    return s;
}

/// Der kleinste Innenwinkel eines Dreiecks in Grad.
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

/// Die laengste Kante eines Dreiecks in m.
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

/// Die groesste Flaeche, die ein Dreieck bei der Kante `kante` haben soll: die eines
/// gleichseitigen Dreiecks dieser Kante.
[[nodiscard]] inline double largestArea(double edge)
{
    return std::sqrt(3.0) / 4.0 * edge * edge;
}

/// Liegt die Strecke a–b ganz auf Zwangskanten des Netzes? (Die Kanten duerfen sie in
/// Stuecke teilen; geprueft wird, dass ihre Laengen auf der Strecke die Strecke fuellen.)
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

// --- was aus dem Bauplan vernetzt wird ------------------------------------------

/// Die kuerzeste Biegewelle in m einer orthotropen Platte der Dicke `h` bei `f` Hz,
/// quer zur Faser (MAESSTRO Gl. 1).
[[nodiscard]] inline double shortestBendingWave(const Material& m, double h, double f)
{
    const Material v = completed(m);
    const double d = v.ey * h * h * h / 12.0;
    return std::sqrt(2.0 * std::numbers::pi / f) * std::pow(d / (v.density * h), 0.25);
}

/// Die Kantenlaenge fuer Moden bis `fmax` Hz: ein Viertel der kuerzesten Biegewelle
/// an der duennsten Stelle der Platte (MAESSTRO: l_c ≤ λ_min / 4). 0 = kein Material.
[[nodiscard]] inline double elementEdge(const BuildPlan& plan, double fmax)
{
    const Material* m = findMaterial(plan, plan.plate.material);
    if (!m || fmax <= 0.0) return 0.0;
    double h = plan.plate.thickness;
    for (const double v : plan.plate.thicknessGrid.values)
        if (!std::isnan(v)) h = std::min(h, v);
    return shortestBendingWave(*m, h, fmax) / 4.0;
}

/// Ein Linienzug um `abstand` m nach links (positiv) oder rechts verschoben; je Punkt
/// die Normale aus den anliegenden Stuecken gemittelt.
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

/// Die Randkanten eines Netzes (Kanten mit nur einem Dreieck), deren Mitte auf dem Rand eines der
/// Loecher liegt — Knotenpaare, kleinerer zuerst, sortiert. `toleranz` in m.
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

/// Ein Linienzug am Umriss abgeschnitten: zurueck die Stuecke, die innen liegen — mit
/// `aussenBleibt` die Stuecke, die aussen liegen (so endet eine Leiste am Rand eines Lochs).
[[nodiscard]] inline std::vector<std::vector<Point2>> insideOutline(const std::vector<Point2>& line, const std::vector<Point2>& outline,
                                                               bool keepOuter = false)
{
    std::vector<std::vector<Point2>> pieces;
    std::vector<Point2> current;
    const auto intersection = [&](Point2 a, Point2 b) {
        // der erste Schnittpunkt von a nach b mit dem Umriss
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

/// Der Auftrag fuer einen Bauplan: der Umriss der Platte und die beiden Raender jeder
/// Rippe und jedes Stegs, am Umriss abgeschnitten; Kanten fuer Moden bis `fmax` Hz.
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
                // an jedem Loch noch einmal: was im Loch liegt, faellt weg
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

}  // namespace lumi::koerper
