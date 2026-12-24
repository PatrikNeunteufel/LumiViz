/**
 ****************************************************************************************
 * @file   test_LoopBodyMesh.cpp
 * @brief  Loop, stage 31c-2: the mesh of the instrument body (docs/audio/Spielweisen_Konzept.md
 *         §4.1, decision by Patrik S147: BM4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without a Qt application. **The cases check the interface**
 * (`lumi::body::MeshProvider`), not CDT: `meshProvider()` returns every implementation that
 * exists — if our own generator is added, the same cases run for it (BM4 a, addendum).
 *
 * - The element size after MAESSTRO Eq. 1.
 * - A square with two crossing constraint lines: area preserved, every constraint line as a
 *   sequence of edges, smallest angle and largest area respected, all triangles
 *   counterclockwise and inside the outline, two runs equal.
 * - A job that does not exist: an error text instead of a mesh.
 * - The Steinway D up to 5 kHz (from the working folder): the same checks; acute angles only
 *   where two constraint edges enclose them (a corner of the input). The sizes of the
 *   mesh are in `werte/netz_steinway.txt` — the reference for the comparison old against new;
 *   `LUMIVIZ_NETZ_WERTE_SCHREIBEN=1` writes them anew.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentBody/Mesh.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>
#include <QTextStream>
#include <QtGlobal>

#include <chrono>
#include <map>
#include <memory>
#include <set>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

/// Every implementation of the interface — our own generator is added in `Conversions.hpp`.
using kp::meshProviders;

std::set<std::pair<int, int>> constraintEdgeSet(const kp::Mesh& n)
{
    std::set<std::pair<int, int>> m;
    for (const auto& k : n.constraintEdges) m.insert({k[0], k[1]});
    return m;
}

/// Does the smallest angle of the triangle lie between two constraint edges? Then it comes from
/// the input and cannot be refined.
bool isInputCorner(const kp::Mesh& n, const std::array<int, 3>& d, const std::set<std::pair<int, int>>& constraints)
{
    int pointed = 0;
    double smallest = 1e9;
    for (int k = 0; k < 3; ++k)
    {
        const kp::Point2 p = n.nodes[d[k]], a = n.nodes[d[(k + 1) % 3]], b = n.nodes[d[(k + 2) % 3]];
        const double w = std::atan2(std::abs((a.x - p.x) * (b.y - p.y) - (a.y - p.y) * (b.x - p.x)),
                                    (a.x - p.x) * (b.x - p.x) + (a.y - p.y) * (b.y - p.y));
        if (w < smallest)
        {
            smallest = w;
            pointed = k;
        }
    }
    const auto has = [&](int u, int v) { return constraints.count({std::min(u, v), std::max(u, v)}) > 0; };
    return has(d[pointed], d[(pointed + 1) % 3]) && has(d[pointed], d[(pointed + 2) % 3]);
}

struct Finding
{
    double area = 0.0;
    double smallestAngle = 180.0;      ///< without the corners of the input
    double largestArea = 0.0;
    int inputCorners = 0;
    int tooAcute = 0;                     ///< more acute than requested and not a corner of the input
    int reversedCount = 0;
    int outside = 0;
    int missingConstraintPieces = 0;
};

Finding check(const kp::Mesh& n, const kp::MeshJob& a)
{
    Finding b;
    const auto constraints = constraintEdgeSet(n);
    for (const auto& d : n.triangles)
    {
        const double f = kp::area(n, d);
        b.area += f;
        if (f <= 0.0) ++b.reversedCount;
        b.largestArea = std::max(b.largestArea, f);
        const kp::Point2 m{(n.nodes[d[0]].x + n.nodes[d[1]].x + n.nodes[d[2]].x) / 3.0,
                           (n.nodes[d[0]].y + n.nodes[d[1]].y + n.nodes[d[2]].y) / 3.0};
        if (!kp::inner(a.outline, m)) ++b.outside;
        const double w = kp::smallestAngleDegrees(n, d);
        if (isInputCorner(n, d, constraints))
        {
            ++b.inputCorners;
            continue;
        }
        b.smallestAngle = std::min(b.smallestAngle, w);
        if (w < a.smallestAngleDegrees - 1e-6) ++b.tooAcute;
    }
    for (const auto& line : a.constraintLines)
        for (std::size_t k = 0; k + 1 < line.size(); ++k)
            if (!kp::onConstraintEdges(n, line[k], line[k + 1], 1e-7)) ++b.missingConstraintPieces;
    for (std::size_t k = 0; k < a.outline.size(); ++k)
        if (!kp::onConstraintEdges(n, a.outline[k], a.outline[(k + 1) % a.outline.size()], 1e-7)) ++b.missingConstraintPieces;
    return b;
}

QString valuesFile()
{
    return testpaths::qFolder().filePath(QStringLiteral("werte/netz_steinway.txt"));
}

}  // namespace

TEST_CASE("Loop body 31c-2 Element size")
{
    kp::Material spruce;
    spruce.density = 380.0;
    spruce.ex = 11.0e9;
    spruce.ey = 0.65e9;
    spruce.gxy = 0.66e9;
    spruce.gxz = 1.2e9;
    spruce.gyz = 0.042e9;
    spruce.nuxy = 0.26;
    // λ = √(2π/f)·(D/(ρh))^¼, D = E_y h³/12 — 8 mm at 5 kHz, computed by hand
    CHECK(kp::shortestBendingWave(spruce, 0.008, 5000.0) == doctest::Approx(0.0616080).epsilon(1e-5));
    // λ ∝ 1/√f and ∝ √h
    CHECK(kp::shortestBendingWave(spruce, 0.008, 20000.0) == doctest::Approx(0.0616080 / 2.0).epsilon(1e-5));
    CHECK(kp::shortestBendingWave(spruce, 0.032, 5000.0) == doctest::Approx(0.0616080 * 2.0).epsilon(1e-5));

    kp::BuildPlan plan;
    plan.materials = {spruce};
    plan.materials[0].name = "spruce";
    plan.plate.material = "spruce";
    plan.plate.thickness = 0.008;
    plan.plate.thicknessGrid.nx = 1;
    plan.plate.thicknessGrid.ny = 1;
    plan.plate.thicknessGrid.step = 0.1;
    plan.plate.thicknessGrid.values = {0.006};  // the thinnest spot counts
    CHECK(kp::elementEdge(plan, 5000.0) == doctest::Approx(kp::shortestBendingWave(spruce, 0.006, 5000.0) / 4.0));
    CHECK(kp::elementEdge(plan, 0.0) == 0.0);
}

TEST_CASE("Loop body 31c-2 Mesh square")
{
    kp::MeshJob a;
    a.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}};
    a.constraintLines = {{{0.1, 0.1}, {0.5, 0.45}, {0.9, 0.9}}, {{0.1, 0.9}, {0.9, 0.1}}};
    a.edge = 0.1;
    for (const auto& provider : meshProviders())
    {
        CAPTURE(provider->name());
        const kp::Mesh n = provider->createMesh(a);
        REQUIRE_MESSAGE(n.errorText.empty(), n.errorText);
        const Finding b = check(n, a);
        CHECK(b.area == doctest::Approx(1.0).epsilon(1e-12));
        CHECK(b.reversedCount == 0);
        CHECK(b.outside == 0);
        CHECK(b.missingConstraintPieces == 0);
        CHECK(b.tooAcute == 0);
        CHECK(b.largestArea <= kp::largestArea(a.edge) * (1.0 + 1e-9));
        CHECK(n.triangles.size() >= static_cast<std::size_t>(1.0 / kp::largestArea(a.edge)));
        MESSAGE(provider->name(), ": ", n.nodes.size(), " nodes, ", n.triangles.size(), " triangles, smallest angle ",
                b.smallestAngle, " degrees, corners of the input ", b.inputCorners);
        // two runs, the same mesh
        CHECK(provider->createMesh(a) == n);
    }
}

TEST_CASE("Loop body 31c-2 Mesh error")
{
    for (const auto& provider : meshProviders())
    {
        CAPTURE(provider->name());
        kp::MeshJob a;
        a.outline = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}};
        a.edge = 0.0;
        const kp::Mesh n = provider->createMesh(a);
        CHECK_FALSE(n.errorText.empty());
        CHECK(n.triangles.empty());
    }
}

TEST_CASE("Loop body 31c-2 Mesh Steinway D")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "start the test exe from the project root");
    const kp::MeshJob a = kp::meshJob(plan, 5000.0);
    CHECK(a.edge == doctest::Approx(kp::elementEdge(plan, 5000.0)));
    // 16 ribs and one bridge, two rims each — at the outline a rib can fall into pieces
    CHECK(a.constraintLines.size() >= 34);

    for (const auto& provider : meshProviders())
    {
        CAPTURE(provider->name());
        const auto start = std::chrono::steady_clock::now();
        const kp::Mesh n = provider->createMesh(a);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        REQUIRE_MESSAGE(n.errorText.empty(), n.errorText);
        const Finding b = check(n, a);
        MESSAGE(provider->name(), ": edge ", a.edge * 1e3, " mm, ", n.nodes.size(), " nodes, ", n.triangles.size(),
                " triangles, smallest angle ", b.smallestAngle, " degrees, corners of the input ", b.inputCorners,
                ", unrefined ", n.unrefined, ", ", seconds, " s");
        CHECK(b.area == doctest::Approx(kp::area(plan.plate.outline)).epsilon(1e-9));
        CHECK(b.reversedCount == 0);
        CHECK(b.outside == 0);
        CHECK(b.missingConstraintPieces == 0);
        CHECK(b.tooAcute == 0);
        CHECK(b.largestArea <= kp::largestArea(a.edge) * (1.0 + 1e-9));

        // the reference for the comparison old against new (BM4 a): the sizes of the mesh from CDT
        if (provider->name().rfind("CDT", 0) != 0) continue;
        if (qEnvironmentVariableIntValue("LUMIVIZ_NETZ_WERTE_SCHREIBEN") == 1)
        {
            QFile file(valuesFile());
            REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
            QTextStream out(&file);
            out.setRealNumberPrecision(12);  // otherwise only six digits
            out << "# Netz des Steinway D bis 5 kHz (" << QString::fromStdString(provider->name())
                << ") - geschrieben von test_LoopKoerperNetz.cpp (LUMIVIZ_NETZ_WERTE_SCHREIBEN=1)\n";
            out << "kante " << a.edge << "\nknoten " << n.nodes.size() << "\ndreiecke " << n.triangles.size()
                << "\nkleinster_winkel " << b.smallestAngle << "\necken_der_eingabe " << b.inputCorners << "\n";
            MESSAGE("netz_steinway.txt written anew");
            continue;
        }
        QFile file(valuesFile());
        REQUIRE_MESSAGE(file.open(QIODevice::ReadOnly | QIODevice::Text), "werte/netz_steinway.txt missing — write it with LUMIVIZ_NETZ_WERTE_SCHREIBEN=1");
        std::map<QString, double> reference;
        while (!file.atEnd())
        {
            const QString row = QString::fromUtf8(file.readLine()).trimmed();
            if (row.startsWith(QLatin1Char('#')) || row.isEmpty()) continue;
            const QStringList parts = row.split(QLatin1Char(' '));
            if (parts.size() == 2) reference[parts[0]] = parts[1].toDouble();
        }
        // another compiler may deviate by a few percent (rounding in the refinement)
        CHECK(a.edge == doctest::Approx(reference["kante"]).epsilon(1e-9));
        CHECK(static_cast<double>(n.nodes.size()) == doctest::Approx(reference["knoten"]).epsilon(0.02));
        CHECK(static_cast<double>(n.triangles.size()) == doctest::Approx(reference["dreiecke"]).epsilon(0.02));
        CHECK(b.smallestAngle >= reference["kleinster_winkel"] - 1.0);
    }
}
