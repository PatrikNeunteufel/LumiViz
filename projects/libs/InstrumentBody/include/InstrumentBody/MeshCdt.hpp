/**
 * @file NetzCdt.hpp
 * @brief Der Netzgeber mit CDT (artem-ogre/CDT 2.0.1, MPL-2.0): Delaunay mit
 *        Zwangskanten und Ruppert-Verfeinerung (Entscheid Patrik S147: BM4 a)
 *
 * **Die einzige Datei, die CDT einbindet.** Wer sie einbindet, braucht das
 * External `CDT` (nur Unit-Tests und `InstrumentBodyTool`, nicht die App).
 *
 * Ablauf: alle Punkte (Umriss und Zwangslinien, doppelte zusammengelegt) und
 * Kanten einfuegen, sich kreuzende Zwangskanten aufloesen lassen; die Dreiecke
 * ausserhalb des Umrisses und in den Loechern (KQ7 a) sammeln; nach groesster Flaeche, dann nach kleinstem
 * Winkel verfeinern (zweimal, bis nichts mehr kommt); die aeusseren entfernen.
 * Knoten in der Reihenfolge, wie sie kommen (`AsProvided`) — zwei Laeufe geben
 * dasselbe Netz. Fehler von CDT kommen als Text in `Netz::fehler` zurueck.
 */
#pragma once

#include "InstrumentBody/Mesh.hpp"

#include <CDT.h>

#include <algorithm>
#include <map>
#include <utility>

namespace lumi::body
{

class MeshProviderCdt final : public MeshProvider
{
public:
    [[nodiscard]] std::string name() const override { return "CDT 2.0.1"; }

    [[nodiscard]] Mesh createMesh(const MeshJob& job) const override
    {
        Mesh mesh;
        if (job.outline.size() < 3 || job.edge <= 0.0)
        {
            mesh.errorText = "outline needs three points and the edge length must be positive";
            return mesh;
        }
        try
        {
            // Punkte: gleiche Lage = ein Knoten
            std::vector<CDT::V2d<double>> points;
            std::map<std::pair<double, double>, CDT::VertInd> seen;
            const auto nodes = [&](Point2 p) {
                const auto [it, fresh] = seen.try_emplace({p.x, p.y}, static_cast<CDT::VertInd>(points.size()));
                if (fresh) points.emplace_back(p.x, p.y);
                return it->second;
            };
            std::vector<CDT::Edge> edges;
            const auto addPolyline = [&](const std::vector<Point2>& line, bool closed) {
                const std::size_t n = line.size();
                for (std::size_t k = 0; k + (closed ? 0 : 1) < n; ++k)
                {
                    const CDT::VertInd a = nodes(line[k]), b = nodes(line[(k + 1) % n]);
                    if (a != b) edges.emplace_back(a, b);
                }
            };
            addPolyline(job.outline, true);
            for (const auto& hole : job.holes)
            {
                if (hole.size() < 3)
                {
                    mesh.errorText = "a hole needs three points";
                    return mesh;
                }
                addPolyline(hole, true);
            }
            for (const auto& line : job.constraintLines) addPolyline(line, false);

            CDT::Triangulation<double> cdt(CDT::VertexInsertionOrder::AsProvided,
                                           CDT::IntersectingConstraintEdges::TryResolve, job.edge * 1e-6);
            cdt.insertVertices(points);
            cdt.insertEdges(edges);
            CDT::TriIndUSet outer = cdt.collectOuterTriangles();
            // Loecher (KQ7 a): ihr Rand ist Zwangskante, ein Dreieck liegt also ganz drin oder ganz
            // draussen — der Schwerpunkt entscheidet. Sie zaehlen wie die aeusseren: nicht verfeinert,
            // am Ende entfernt.
            if (!job.holes.empty())
            {
                for (CDT::TriInd t = 0; t < static_cast<CDT::TriInd>(cdt.triangles.size()); ++t)
                {
                    if (outer.count(t) > 0) continue;
                    const auto& v = cdt.triangles[t].vertices;
                    const Point2 center{(cdt.vertices[v[0]].x + cdt.vertices[v[1]].x + cdt.vertices[v[2]].x) / 3.0,
                                       (cdt.vertices[v[0]].y + cdt.vertices[v[1]].y + cdt.vertices[v[2]].y) / 3.0};
                    if (inHole(job.holes, center)) outer.insert(t);
                }
            }
            const auto budget = static_cast<CDT::VertInd>(20.0 * areaOfOutline(job) / largestArea(job.edge) + 10000);
            const double shortLength = job.edge * 1e-3;
            for (int round = 0; round < 2; ++round)
            {
                cdt.refineTriangles(budget, CDT::RefinementCriterion::LargestArea, largestArea(job.edge), &outer, shortLength);
                const CDT::Unrefined u = cdt.refineTriangles(budget, CDT::RefinementCriterion::SmallestAngle,
                                                             CDT::degToRad(job.smallestAngleDegrees), &outer, shortLength);
                mesh.unrefined = u.shortEdgeTriangles + u.circumcenterOutside + u.circumcenterOnVertex + u.sharpFixedCorner +
                                    u.shortEdges + u.splitVertexInvalid;
            }
            cdt.finalizeTriangulation(outer);

            for (const auto& v : cdt.vertices) mesh.nodes.push_back({v.x, v.y});
            for (const auto& t : cdt.triangles)
            {
                std::array<int, 3> d{static_cast<int>(t.vertices[0]), static_cast<int>(t.vertices[1]), static_cast<int>(t.vertices[2])};
                if (area(mesh, d) < 0.0) std::swap(d[1], d[2]);
                mesh.triangles.push_back(d);
            }
            for (const auto& e : cdt.fixedEdges)
                mesh.constraintEdges.push_back({static_cast<int>(std::min(e.v1(), e.v2())), static_cast<int>(std::max(e.v1(), e.v2()))});
            std::sort(mesh.constraintEdges.begin(), mesh.constraintEdges.end());
            mesh.holeEdges = holeEdgesOf(mesh, job.holes, job.edge * 1e-6);
        }
        catch (const std::exception& e)
        {
            mesh = Mesh{};
            mesh.errorText = std::string("CDT: ") + e.what();
        }
        return mesh;
    }

private:
    static double areaOfOutline(const MeshJob& a) { return area(a.outline); }
};

}  // namespace lumi::koerper
