/**
 ****************************************************************************************
 * @file   test_LoopKoerperNetz.cpp
 * @brief  Loop, Stufe 31c-2: das Netz des Instrumentkoerpers (docs/audio/Spielweisen_Konzept.md
 *         §4.1, Entscheid Patrik S147: BM4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. **Die Faelle pruefen die Schnittstelle**
 * (`lumi::koerper::Netzgeber`), nicht CDT: `netzgeber()` liefert jede Umsetzung, die es
 * gibt — kommt ein eigener Generator dazu, laufen dieselben Faelle fuer ihn (BM4 a, Zusatz).
 *
 * - Die Elementgroesse nach MAESSTRO Gl. 1.
 * - Ein Quadrat mit zwei sich kreuzenden Zwangslinien: Flaeche erhalten, jede Zwangslinie als
 *   Kantenfolge, kleinster Winkel und groesste Flaeche eingehalten, alle Dreiecke gegen den
 *   Uhrzeiger und im Umriss, zwei Laeufe gleich.
 * - Ein Auftrag, den es nicht gibt: ein Fehlertext statt eines Netzes.
 * - Der Steinway D bis 5 kHz (vom Arbeitsordner aus): dieselben Pruefungen; spitze Winkel nur
 *   dort, wo zwei Zwangskanten sie einschliessen (eine Ecke der Eingabe). Die Groessen des
 *   Netzes stehen in `werte/netz_steinway.txt` — der Bezug fuer den Vergleich alt gegen neu;
 *   `LUMIVIZ_NETZ_WERTE_SCHREIBEN=1` schreibt sie neu.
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

/// Jede Umsetzung der Schnittstelle — ein eigener Generator kommt in `Umsetzungen.hpp` dazu.
using kp::meshProviders;

std::set<std::pair<int, int>> zwangskantenMenge(const kp::Mesh& n)
{
    std::set<std::pair<int, int>> m;
    for (const auto& k : n.constraintEdges) m.insert({k[0], k[1]});
    return m;
}

/// Liegt der kleinste Winkel des Dreiecks zwischen zwei Zwangskanten? Dann kommt er aus
/// der Eingabe und laesst sich nicht verfeinern.
bool eckeDerEingabe(const kp::Mesh& n, const std::array<int, 3>& d, const std::set<std::pair<int, int>>& zwang)
{
    int spitz = 0;
    double kleinster = 1e9;
    for (int k = 0; k < 3; ++k)
    {
        const kp::Point2 p = n.nodes[d[k]], a = n.nodes[d[(k + 1) % 3]], b = n.nodes[d[(k + 2) % 3]];
        const double w = std::atan2(std::abs((a.x - p.x) * (b.y - p.y) - (a.y - p.y) * (b.x - p.x)),
                                    (a.x - p.x) * (b.x - p.x) + (a.y - p.y) * (b.y - p.y));
        if (w < kleinster)
        {
            kleinster = w;
            spitz = k;
        }
    }
    const auto hat = [&](int u, int v) { return zwang.count({std::min(u, v), std::max(u, v)}) > 0; };
    return hat(d[spitz], d[(spitz + 1) % 3]) && hat(d[spitz], d[(spitz + 2) % 3]);
}

struct Befund
{
    double flaeche = 0.0;
    double kleinsterWinkel = 180.0;      ///< ohne die Ecken der Eingabe
    double groessteFlaeche = 0.0;
    int eckenDerEingabe = 0;
    int zuSpitz = 0;                     ///< spitzer als verlangt und keine Ecke der Eingabe
    int falschHerum = 0;
    int draussen = 0;
    int fehlendeZwangsstuecke = 0;
};

Befund pruefe(const kp::Mesh& n, const kp::MeshJob& a)
{
    Befund b;
    const auto zwang = zwangskantenMenge(n);
    for (const auto& d : n.triangles)
    {
        const double f = kp::area(n, d);
        b.flaeche += f;
        if (f <= 0.0) ++b.falschHerum;
        b.groessteFlaeche = std::max(b.groessteFlaeche, f);
        const kp::Point2 m{(n.nodes[d[0]].x + n.nodes[d[1]].x + n.nodes[d[2]].x) / 3.0,
                           (n.nodes[d[0]].y + n.nodes[d[1]].y + n.nodes[d[2]].y) / 3.0};
        if (!kp::inner(a.outline, m)) ++b.draussen;
        const double w = kp::smallestAngleDegrees(n, d);
        if (eckeDerEingabe(n, d, zwang))
        {
            ++b.eckenDerEingabe;
            continue;
        }
        b.kleinsterWinkel = std::min(b.kleinsterWinkel, w);
        if (w < a.smallestAngleDegrees - 1e-6) ++b.zuSpitz;
    }
    for (const auto& linie : a.constraintLines)
        for (std::size_t k = 0; k + 1 < linie.size(); ++k)
            if (!kp::onConstraintEdges(n, linie[k], linie[k + 1], 1e-7)) ++b.fehlendeZwangsstuecke;
    for (std::size_t k = 0; k < a.outline.size(); ++k)
        if (!kp::onConstraintEdges(n, a.outline[k], a.outline[(k + 1) % a.outline.size()], 1e-7)) ++b.fehlendeZwangsstuecke;
    return b;
}

QString werteDatei()
{
    return testpfade::qOrdner().filePath(QStringLiteral("werte/netz_steinway.txt"));
}

}  // namespace

TEST_CASE("Loop Koerper 31c-2 Elementgroesse")
{
    kp::Material fichte;
    fichte.density = 380.0;
    fichte.ex = 11.0e9;
    fichte.ey = 0.65e9;
    fichte.gxy = 0.66e9;
    fichte.gxz = 1.2e9;
    fichte.gyz = 0.042e9;
    fichte.nuxy = 0.26;
    // λ = √(2π/f)·(D/(ρh))^¼, D = E_y h³/12 — 8 mm bei 5 kHz, von Hand gerechnet
    CHECK(kp::shortestBendingWave(fichte, 0.008, 5000.0) == doctest::Approx(0.0616080).epsilon(1e-5));
    // λ ∝ 1/√f und ∝ √h
    CHECK(kp::shortestBendingWave(fichte, 0.008, 20000.0) == doctest::Approx(0.0616080 / 2.0).epsilon(1e-5));
    CHECK(kp::shortestBendingWave(fichte, 0.032, 5000.0) == doctest::Approx(0.0616080 * 2.0).epsilon(1e-5));

    kp::BuildPlan plan;
    plan.materials = {fichte};
    plan.materials[0].name = "spruce";
    plan.plate.material = "spruce";
    plan.plate.thickness = 0.008;
    plan.plate.thicknessGrid.nx = 1;
    plan.plate.thicknessGrid.ny = 1;
    plan.plate.thicknessGrid.step = 0.1;
    plan.plate.thicknessGrid.values = {0.006};  // die duennste Stelle zaehlt
    CHECK(kp::elementEdge(plan, 5000.0) == doctest::Approx(kp::shortestBendingWave(fichte, 0.006, 5000.0) / 4.0));
    CHECK(kp::elementEdge(plan, 0.0) == 0.0);
}

TEST_CASE("Loop Koerper 31c-2 Netz Quadrat")
{
    kp::MeshJob a;
    a.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}};
    a.constraintLines = {{{0.1, 0.1}, {0.5, 0.45}, {0.9, 0.9}}, {{0.1, 0.9}, {0.9, 0.1}}};
    a.edge = 0.1;
    for (const auto& geber : meshProviders())
    {
        CAPTURE(geber->name());
        const kp::Mesh n = geber->createMesh(a);
        REQUIRE_MESSAGE(n.errorText.empty(), n.errorText);
        const Befund b = pruefe(n, a);
        CHECK(b.flaeche == doctest::Approx(1.0).epsilon(1e-12));
        CHECK(b.falschHerum == 0);
        CHECK(b.draussen == 0);
        CHECK(b.fehlendeZwangsstuecke == 0);
        CHECK(b.zuSpitz == 0);
        CHECK(b.groessteFlaeche <= kp::largestArea(a.edge) * (1.0 + 1e-9));
        CHECK(n.triangles.size() >= static_cast<std::size_t>(1.0 / kp::largestArea(a.edge)));
        MESSAGE(geber->name(), ": ", n.nodes.size(), " Knoten, ", n.triangles.size(), " Dreiecke, kleinster Winkel ",
                b.kleinsterWinkel, " Grad, Ecken der Eingabe ", b.eckenDerEingabe);
        // zwei Laeufe, dasselbe Netz
        CHECK(geber->createMesh(a) == n);
    }
}

TEST_CASE("Loop Koerper 31c-2 Netz Fehler")
{
    for (const auto& geber : meshProviders())
    {
        CAPTURE(geber->name());
        kp::MeshJob a;
        a.outline = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}};
        a.edge = 0.0;
        const kp::Mesh n = geber->createMesh(a);
        CHECK_FALSE(n.errorText.empty());
        CHECK(n.triangles.empty());
    }
}

TEST_CASE("Loop Koerper 31c-2 Netz Steinway D")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "die Test-Exe aus dem Projekt-Root starten");
    const kp::MeshJob a = kp::meshJob(plan, 5000.0);
    CHECK(a.edge == doctest::Approx(kp::elementEdge(plan, 5000.0)));
    // 16 Rippen und ein Steg, je zwei Raender — eine Rippe kann am Umriss in Stuecke fallen
    CHECK(a.constraintLines.size() >= 34);

    for (const auto& geber : meshProviders())
    {
        CAPTURE(geber->name());
        const auto start = std::chrono::steady_clock::now();
        const kp::Mesh n = geber->createMesh(a);
        const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        REQUIRE_MESSAGE(n.errorText.empty(), n.errorText);
        const Befund b = pruefe(n, a);
        MESSAGE(geber->name(), ": Kante ", a.edge * 1e3, " mm, ", n.nodes.size(), " Knoten, ", n.triangles.size(),
                " Dreiecke, kleinster Winkel ", b.kleinsterWinkel, " Grad, Ecken der Eingabe ", b.eckenDerEingabe,
                ", unverfeinert ", n.unrefined, ", ", sekunden, " s");
        CHECK(b.flaeche == doctest::Approx(kp::area(plan.plate.outline)).epsilon(1e-9));
        CHECK(b.falschHerum == 0);
        CHECK(b.draussen == 0);
        CHECK(b.fehlendeZwangsstuecke == 0);
        CHECK(b.zuSpitz == 0);
        CHECK(b.groessteFlaeche <= kp::largestArea(a.edge) * (1.0 + 1e-9));

        // der Bezug fuer den Vergleich alt gegen neu (BM4 a): die Groessen des Netzes von CDT
        if (geber->name().rfind("CDT", 0) != 0) continue;
        if (qEnvironmentVariableIntValue("LUMIVIZ_NETZ_WERTE_SCHREIBEN") == 1)
        {
            QFile datei(werteDatei());
            REQUIRE(datei.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text));
            QTextStream aus(&datei);
            aus.setRealNumberPrecision(12);  // sonst nur sechs Stellen
            aus << "# Netz des Steinway D bis 5 kHz (" << QString::fromStdString(geber->name())
                << ") - geschrieben von test_LoopKoerperNetz.cpp (LUMIVIZ_NETZ_WERTE_SCHREIBEN=1)\n";
            aus << "kante " << a.edge << "\nknoten " << n.nodes.size() << "\ndreiecke " << n.triangles.size()
                << "\nkleinster_winkel " << b.kleinsterWinkel << "\necken_der_eingabe " << b.eckenDerEingabe << "\n";
            MESSAGE("netz_steinway.txt neu geschrieben");
            continue;
        }
        QFile datei(werteDatei());
        REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly | QIODevice::Text), "werte/netz_steinway.txt fehlt — mit LUMIVIZ_NETZ_WERTE_SCHREIBEN=1 schreiben");
        std::map<QString, double> bezug;
        while (!datei.atEnd())
        {
            const QString zeile = QString::fromUtf8(datei.readLine()).trimmed();
            if (zeile.startsWith(QLatin1Char('#')) || zeile.isEmpty()) continue;
            const QStringList teile = zeile.split(QLatin1Char(' '));
            if (teile.size() == 2) bezug[teile[0]] = teile[1].toDouble();
        }
        // ein anderer Compiler darf um wenige Prozent abweichen (Rundung in der Verfeinerung)
        CHECK(a.edge == doctest::Approx(bezug["kante"]).epsilon(1e-9));
        CHECK(static_cast<double>(n.nodes.size()) == doctest::Approx(bezug["knoten"]).epsilon(0.02));
        CHECK(static_cast<double>(n.triangles.size()) == doctest::Approx(bezug["dreiecke"]).epsilon(0.02));
        CHECK(b.kleinsterWinkel >= bezug["kleinster_winkel"] - 1.0);
    }
}
