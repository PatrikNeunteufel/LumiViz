/**
 ****************************************************************************************
 * @file   test_LoopKoerperLoch.cpp
 * @brief  Stufe 34k-5: Loecher in der Platte des Instrumentkoerpers
 *         (docs/audio/Instrumente_IC_Konzept.md §6, Entscheid Patrik S195: KQ7 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung.
 *
 * - Bauplan: Flaeche und Masse ohne die Loecher, die Pruefung (Loch ausserhalb, zwei Loecher
 *   beruehren sich, Stegpunkt im Loch), die Datei (Fassung 4, `holes` immer geschrieben,
 *   Fassung 3 ohne die Liste lesbar), der Abdruck.
 * - Netz, gegen die Schnittstelle (`netzgeber()`): im Loch kein Dreieck, die Flaeche stimmt,
 *   der Rand jedes Lochs als `lochkanten`, Leisten enden am Lochrand, zwei Laeufe gleich;
 *   ohne Loecher bleibt `lochkanten` leer.
 * - Platte: der Kreisring, aussen eingespannt, innen frei, gegen die geschlossene Loesung nach
 *   Kirchhoff (Bessel-Funktionen, Determinante 4×4 je Knotendurchmesserzahl n) — die Loesung
 *   selbst geprueft am Grenzfall der vollen Scheibe (λ² = 10,2158 / 21,26 / 34,88). Gegenprobe:
 *   mit gehaltenem Lochrand liegt die erste Mode weit hoeher.
 * - Abstrahlung: der Ring-Kolben auf der Achse gegen die geschlossene Loesung (Scheibe aussen
 *   minus Scheibe innen) — das Loch strahlt nicht.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/MeshCdt.hpp"
#include "InstrumentBody/Plate.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "loop/Body.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <Eigen/Dense>

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <set>
#include <vector>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

std::vector<kp::Point2> polygon(kp::Point2 center, double radius, int corners)
{
    std::vector<kp::Point2> p;
    for (int i = 0; i < corners; ++i)
    {
        const double w = 2.0 * std::numbers::pi * i / corners;
        p.push_back({center.x + radius * std::cos(w), center.y + radius * std::sin(w)});
    }
    return p;
}

kp::Material aluminium()
{
    kp::Material m;
    m.name = "aluminium";
    m.art = kp::MaterialArt::Isotropic;
    m.density = 2700.0;
    m.ex = 70.0e9;
    m.nuxy = 0.3;
    return m;
}

kp::BuildPlan holePlan()
{
    kp::BuildPlan plan;
    plan.title = "Platte mit Loch";
    plan.materials = {aluminium()};
    plan.plate.material = "aluminium";
    plan.plate.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 0.5}, {0.0, 0.5}};
    plan.plate.thickness = 0.004;
    plan.plate.holes = {{{0.2, 0.1}, {0.4, 0.1}, {0.4, 0.3}, {0.2, 0.3}}};
    return plan;
}

/// Die kleinsten Eigenfrequenzen in Hz (dicht; nur fuer kleine Systeme).
std::vector<double> frequencies(const kp::PlateSystem& s, int howMany)
{
    const int n = s.k.n;
    Eigen::MatrixXd k = Eigen::MatrixXd::Zero(n, n), m = Eigen::MatrixXd::Zero(n, n);
    for (int i = 0; i < n; ++i)
    {
        for (std::int64_t e = s.k.start[i]; e < s.k.start[i + 1]; ++e)
        {
            const int j = s.k.columns[static_cast<std::size_t>(e)];
            k(i, j) = k(j, i) = s.k.values[static_cast<std::size_t>(e)];
            m(i, j) = m(j, i) = s.m.values[static_cast<std::size_t>(e)];
        }
    }
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> solver(k, m, Eigen::EigenvaluesOnly);
    std::vector<double> f;
    for (int i = 0; i < std::min(howMany, n); ++i) f.push_back(std::sqrt(std::max(0.0, solver.eigenvalues()(i))) / (2.0 * std::numbers::pi));
    return f;
}

// --- der Kreisring nach Kirchhoff ---------------------------------------------------
//
// W(r) cos nθ mit W = A J_n(kr) + B Y_n(kr) + C I_n(kr) + D K_n(kr), Aussenradius 1, Innenradius β.
// Aussen eingespannt: W = 0, W' = 0. Innen frei: M_r = 0, V_r = 0 mit
//   M_r ∝ W'' + ν (W'/r − n² W/r²)
//   V_r ∝ (∇²W)' − (1 − ν) n² (W'/r² − W/r³)          (Leissa, Vibration of Plates, Gl. 1.11–1.13)
// ∇²f = s k² f mit s = −1 fuer J, Y und s = +1 fuer I, K; f'' aus der Bessel-Gleichung.

struct Bessel
{
    double f = 0.0, f1 = 0.0, f2 = 0.0;  ///< Wert, erste und zweite Ableitung nach x
    double s = 0.0;
};

Bessel bessel(int art, int n, double x)
{
    Bessel b;
    const double nx = n / x;
    switch (art)
    {
        case 0:
            b.f = std::cyl_bessel_j(static_cast<double>(n), x);
            b.f1 = nx * b.f - std::cyl_bessel_j(n + 1.0, x);
            b.s = -1.0;
            break;
        case 1:
            b.f = std::cyl_neumann(static_cast<double>(n), x);
            b.f1 = nx * b.f - std::cyl_neumann(n + 1.0, x);
            b.s = -1.0;
            break;
        case 2:
            b.f = std::cyl_bessel_i(static_cast<double>(n), x);
            b.f1 = nx * b.f + std::cyl_bessel_i(n + 1.0, x);
            b.s = 1.0;
            break;
        default:
            b.f = std::cyl_bessel_k(static_cast<double>(n), x);
            b.f1 = nx * b.f - std::cyl_bessel_k(n + 1.0, x);
            b.s = 1.0;
            break;
    }
    b.f2 = -b.f1 / x + (static_cast<double>(n) * n / (x * x) + b.s) * b.f;
    return b;
}

double ringDeterminant(int n, double lambda, double beta, double nu)
{
    Eigen::Matrix4d m;
    const double n2 = static_cast<double>(n) * n;
    for (int art = 0; art < 4; ++art)
    {
        const Bessel a = bessel(art, n, lambda);
        const double x = lambda * beta;
        const Bessel i = bessel(art, n, x);
        m(0, art) = a.f;
        m(1, art) = a.f1;
        m(2, art) = i.f2 + nu * (i.f1 / x - n2 * i.f / (x * x));
        m(3, art) = i.s * i.f1 - (1.0 - nu) * n2 * (i.f1 / (x * x) - i.f / (x * x * x));
    }
    // die Spalten laufen weit auseinander (I waechst, K faellt): je Spalte normieren
    for (int art = 0; art < 4; ++art) m.col(art).normalize();
    return m.determinant();
}

/// Die kleinste Wurzel λ = k·a der Determinante oberhalb von `ab`.
double ringLambda(int n, double beta, double nu, double ab = 0.5)
{
    const double step = 0.005;
    double x0 = ab, d0 = ringDeterminant(n, x0, beta, nu);
    for (double x1 = ab + step; x1 < 20.0; x1 += step)
    {
        const double d1 = ringDeterminant(n, x1, beta, nu);
        if ((d0 < 0.0) != (d1 < 0.0))
        {
            double lo = x0, hi = x1, dlo = d0;
            for (int i = 0; i < 80; ++i)
            {
                const double center = (lo + hi) / 2.0, dm = ringDeterminant(n, center, beta, nu);
                if ((dm < 0.0) == (dlo < 0.0))
                {
                    lo = center;
                    dlo = dm;
                }
                else hi = center;
            }
            return (lo + hi) / 2.0;
        }
        x0 = x1;
        d0 = d1;
    }
    return 0.0;
}

}  // namespace

TEST_CASE("Loop body 34k-5 hole build plan")
{
    const kp::BuildPlan plan = holePlan();
    CHECK(kp::check(plan).empty());
    CHECK(kp::area(plan.plate) == doctest::Approx(0.5 - 0.04));
    CHECK(kp::inHole(plan.plate.holes, {0.3, 0.2}));
    CHECK_FALSE(kp::inHole(plan.plate.holes, {0.6, 0.2}));
    // die Masse ohne das Loch
    kp::BuildPlan without = plan;
    without.plate.holes.clear();
    CHECK(kp::mass(without) == doctest::Approx(0.5 * 0.004 * 2700.0).epsilon(1e-9));
    CHECK(kp::mass(plan) == doctest::Approx((0.5 - 0.04) * 0.004 * 2700.0).epsilon(1e-9));

    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& b : kp::check(p))
            if (b.find(piece) != std::string::npos) return true;
        return false;
    };
    {
        kp::BuildPlan p = plan;  // ragt ueber den Umriss
        p.plate.holes = {{{0.9, 0.1}, {1.1, 0.1}, {1.1, 0.3}, {0.9, 0.3}}};
        CHECK(findingWith(p, "inside the outline"));
    }
    {
        kp::BuildPlan p = plan;  // alle Ecken innen, aber eine Kante kreuzt den Umriss (einspringende Ecke)
        p.plate.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 0.5}, {0.5, 0.2}, {0.0, 0.5}};
        p.plate.holes = {{{0.3, 0.1}, {0.7, 0.1}, {0.7, 0.3}, {0.3, 0.3}}};
        CHECK(findingWith(p, "inside the outline"));
    }
    {
        kp::BuildPlan p = plan;  // zwei Loecher uebereinander
        p.plate.holes.push_back({{0.3, 0.2}, {0.6, 0.2}, {0.6, 0.4}, {0.3, 0.4}});
        CHECK(findingWith(p, "touches hole"));
    }
    {
        kp::BuildPlan p = plan;  // ein Loch ganz im anderen
        p.plate.holes.push_back({{0.25, 0.15}, {0.35, 0.15}, {0.35, 0.25}, {0.25, 0.25}});
        CHECK(findingWith(p, "touches hole"));
    }
    {
        kp::BuildPlan p = plan;
        p.plate.holes = {{{0.2, 0.1}, {0.4, 0.1}}};
        CHECK(findingWith(p, "three points"));
    }
    {
        kp::BuildPlan p = plan;
        p.bridgePoints = {{60, {0.3, 0.2}, "Test"}};
        CHECK(findingWith(p, "lies in a hole"));
    }
    {
        kp::BuildPlan p = plan;  // zwei getrennte Loecher sind in Ordnung
        p.plate.holes.push_back(polygon({0.7, 0.25}, 0.1, 24));
        CHECK(kp::check(p).empty());
    }
}

TEST_CASE("Loop body 34k-5 hole file")
{
    const kp::BuildPlan plan = holePlan();
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);  // `holes` seit Fassung 4
    const QJsonObject plate = json.value(QStringLiteral("plate")).toObject();
    REQUIRE(plate.value(QStringLiteral("holes")).toArray().size() == 1);
    CHECK(plate.value(QStringLiteral("holes")).toArray()[0].toArray().size() == 4);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);

    // immer geschrieben, auch leer
    kp::BuildPlan without = plan;
    without.plate.holes.clear();
    const QJsonObject jsonWithout = alsJson(without);
    CHECK(jsonWithout.value(QStringLiteral("plate")).toObject().contains(QStringLiteral("holes")));
    CHECK(jsonWithout.value(QStringLiteral("plate")).toObject().value(QStringLiteral("holes")).toArray().isEmpty());

    // Fassung 3 kennt die Liste nicht: lesbar, ohne Loecher
    QJsonObject three = jsonWithout;
    QJsonObject plateThree = three.value(QStringLiteral("plate")).toObject();
    plateThree.remove(QStringLiteral("holes"));
    three[QStringLiteral("plate")] = plateThree;
    three[QStringLiteral("version")] = 3;
    kp::BuildPlan old;
    REQUIRE(fromJson(three, old));
    CHECK(old == without);

    // ein kaputter Punkt in einem Loch
    QJsonObject broken = json;
    QJsonObject brokenPlate = plate;
    // mit append gebaut: geschachtelte Klammern liest MSVC als Kopie, clang als Liste in der Liste
    QJsonArray brokenPoint, brokenHole, brokenHoles;
    brokenPoint.append(0.0);
    brokenHole.append(brokenPoint);
    brokenHoles.append(brokenHole);
    brokenPlate[QStringLiteral("holes")] = brokenHoles;
    broken[QStringLiteral("plate")] = brokenPlate;
    kp::BuildPlan stays;
    CHECK_FALSE(fromJson(broken, stays));

    // ein Loch aendert den Abdruck
    CHECK(buildPlanFingerprint(plan) != buildPlanFingerprint(without));
}

TEST_CASE("Loop body 34k-5 hole mesh")
{
    kp::BuildPlan plan = holePlan();
    plan.plate.holes.push_back(polygon({0.7, 0.25}, 0.1, 24));
    // eine Rippe quer durch beide Loecher, mit Punkten in den Loechern
    plan.ribs.push_back({"rib", "aluminium", {{0.05, 0.2}, {0.3, 0.2}, {0.55, 0.2}, {0.7, 0.2}, {0.95, 0.2}},
                           {0.01, 0.01, 0.01, 0.01, 0.01}, {0.02, 0.02, 0.02, 0.02, 0.02}});
    REQUIRE(kp::check(plan).empty());
    kp::MeshJob a = kp::meshJob(plan, 2000.0);
    a.edge = 0.04;
    REQUIRE(a.holes.size() == 2);
    // keine Zwangslinie hat einen Punkt in einem Loch (auf dem Rand darf er liegen)
    for (const auto& line : a.constraintLines)
        for (std::size_t k = 0; k + 1 < line.size(); ++k)
            CHECK_FALSE(kp::inHole(a.holes, {(line[k].x + line[k + 1].x) / 2.0, (line[k].y + line[k + 1].y) / 2.0}));
    CHECK(a.constraintLines.size() == 6);  // je Rand der Rippe drei Stuecke

    const double target = kp::area(plan.plate);
    for (const auto& provider : kp::meshProviders())
    {
        CAPTURE(provider->name());
        const kp::Mesh n = provider->createMesh(a);
        REQUIRE_MESSAGE(n.errorText.empty(), n.errorText);
        CHECK(kp::area(n) == doctest::Approx(target).epsilon(1e-12));
        int inHole = 0, reversedCount = 0;
        for (const auto& d : n.triangles)
        {
            if (kp::area(n, d) <= 0.0) ++reversedCount;
            const kp::Point2 m{(n.nodes[d[0]].x + n.nodes[d[1]].x + n.nodes[d[2]].x) / 3.0,
                               (n.nodes[d[0]].y + n.nodes[d[1]].y + n.nodes[d[2]].y) / 3.0};
            if (kp::inHole(a.holes, m)) ++inHole;
        }
        CHECK(inHole == 0);
        CHECK(reversedCount == 0);
        // der Rand jedes Lochs liegt ganz auf Zwangskanten, und die Lochkanten fuellen ihn genau
        double keyRange = 0.0;
        for (const auto& hole : a.holes)
        {
            for (std::size_t k = 0; k < hole.size(); ++k)
            {
                const kp::Point2 p = hole[k], q = hole[(k + 1) % hole.size()];
                CHECK(kp::onConstraintEdges(n, p, q, 1e-7));
                keyRange += std::hypot(q.x - p.x, q.y - p.y);
            }
        }
        double holeLength = 0.0;
        std::set<std::array<int, 2>> constraints(n.constraintEdges.begin(), n.constraintEdges.end());
        for (const auto& k : n.holeEdges)
        {
            holeLength += std::hypot(n.nodes[k[1]].x - n.nodes[k[0]].x, n.nodes[k[1]].y - n.nodes[k[0]].y);
            CHECK(constraints.count(k) == 1);
        }
        CHECK(holeLength == doctest::Approx(keyRange).epsilon(1e-9));
        CHECK(std::is_sorted(n.holeEdges.begin(), n.holeEdges.end()));
        MESSAGE(provider->name(), ": ", n.nodes.size(), " nodes, ", n.triangles.size(), " triangles, ", n.holeEdges.size(), " hole edges");
        CHECK(provider->createMesh(a) == n);

        // ohne Loecher: keine Lochkanten, die volle Flaeche
        kp::MeshJob full = a;
        full.holes.clear();
        const kp::Mesh nv = provider->createMesh(full);
        REQUIRE(nv.errorText.empty());
        CHECK(nv.holeEdges.empty());
        CHECK(kp::area(nv) == doctest::Approx(0.5).epsilon(1e-12));

        // ein Loch mit zwei Punkten gibt es nicht
        kp::MeshJob broken = a;
        broken.holes = {{{0.2, 0.2}, {0.3, 0.2}}};
        CHECK_FALSE(provider->createMesh(broken).errorText.empty());
    }
}

TEST_CASE("Loop body 34k-5 hole annulus against Kirchhoff")
{
    const double nu = 0.3;
    // die geschlossene Loesung am Grenzfall: fast kein Loch = die eingespannte volle Scheibe
    // (Leissa Tab. 2.1: λ² = 10,2158; 21,26; 34,88 fuer n = 0, 1, 2)
    CHECK(std::pow(ringLambda(0, 1e-4, nu), 2) == doctest::Approx(10.2158).epsilon(2e-4));
    CHECK(std::pow(ringLambda(1, 1e-4, nu), 2) == doctest::Approx(21.26).epsilon(1e-3));
    CHECK(std::pow(ringLambda(2, 1e-4, nu), 2) == doctest::Approx(34.88).epsilon(1e-3));

    const kp::Material mat = aluminium();
    const double h = 0.003;
    const std::vector<kp::Point2> outer = polygon({0.0, 0.0}, 0.2, 32), inner = polygon({0.0, 0.0}, 0.06, 16);
    const double ra = std::sqrt(kp::area(outer) / std::numbers::pi), ri = std::sqrt(kp::area(inner) / std::numbers::pi);  // flaechengleich
    const double beta = ri / ra;
    const double d = mat.ex * h * h * h / (12.0 * (1.0 - nu * nu));
    std::vector<double> target;
    for (const int n : {0, 1, 2})
    {
        const double lambda = ringLambda(n, beta, nu);
        REQUIRE(lambda > 0.0);
        const double f = lambda * lambda / (2.0 * std::numbers::pi * ra * ra) * std::sqrt(d / (mat.density * h));
        MESSAGE("Kreisring beta = ", beta, ", n = ", n, ": lambda^2 = ", lambda * lambda, ", f = ", f, " Hz");
        target.push_back(f);
        if (n > 0) target.push_back(f);  // cos und sin
    }
    std::sort(target.begin(), target.end());

    kp::MeshJob a;
    a.outline = outer;
    a.holes = {inner};
    a.edge = 0.04;
    const auto stiffness = [&](kp::Point2) {
        kp::Stiffness s = kp::rotated(mat, 0.0);
        s.h = h;
        return s;
    };
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(a);
    REQUIRE_MESSAGE(mesh.errorText.empty(), mesh.errorText);
    REQUIRE_FALSE(mesh.holeEdges.empty());
    const kp::PlateSystem s = kp::buildSystem(mesh, kp::LagrangeTriangle(3), stiffness, kp::SupportType::Clamped);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    CHECK(s.mass == doctest::Approx((kp::area(outer) - kp::area(inner)) * h * mat.density).epsilon(1e-9));
    const std::vector<double> f = frequencies(s, 5);
    REQUIRE(f.size() == target.size());
    for (std::size_t i = 0; i < target.size(); ++i)
    {
        CAPTURE(i);
        MESSAGE("Mode ", i + 1, ": computed ", f[i], " Hz, Kirchhoff ", target[i], " Hz, distance ", (f[i] / target[i] - 1.0) * 100.0, " %");
        CHECK(f[i] == doctest::Approx(target[i]).epsilon(0.005));  // gemessen S196: bis 0,09 %
    }

    // Gegenprobe: der Lochrand gehalten (wie jeder Rand vor KQ7 a) — die erste Mode liegt weit hoeher
    kp::Mesh held = mesh;
    held.holeEdges.clear();
    const kp::PlateSystem sg = kp::buildSystem(held, kp::LagrangeTriangle(3), stiffness, kp::SupportType::Clamped);
    CHECK(sg.k.n < s.k.n);
    const std::vector<double> fg = frequencies(sg, 1);
    MESSAGE("Hole rim held: first mode ", fg[0], " Hz against ", f[0], " Hz");
    CHECK(fg[0] > 2.0 * f[0]);
}

TEST_CASE("Loop body 34k-5 hole ring piston")
{
    // ein Ring, der sich ganz mit w = 1 bewegt: auf der Achse die Scheibe aussen minus die Scheibe innen,
    // je ∫ e^{−ikR}/R dS = 2π (e^{−ik√(z²+a²)} − e^{−ikz}) / (−ik)
    const std::vector<kp::Point2> outer = polygon({0.0, 0.0}, 0.1, 256), inner = polygon({0.0, 0.0}, 0.04, 128);
    const double ra = std::sqrt(kp::area(outer) / std::numbers::pi), ri = std::sqrt(kp::area(inner) / std::numbers::pi);
    kp::MeshJob a;
    a.outline = outer;
    a.holes = {inner};
    a.edge = 0.015;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(a);
    REQUIRE_MESSAGE(mesh.errorText.empty(), mesh.errorText);
    const kp::Material mat = aluminium();
    const int k = 2;
    const kp::PlateSystem s = kp::buildSystem(mesh, kp::LagrangeTriangle(k),
                                               [&](kp::Point2) {
                                                   kp::Stiffness st = kp::rotated(mat, 0.0);
                                                   st.h = 0.003;
                                                   return st;
                                               },
                                               kp::SupportType::Free);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    const kp::Air air;
    std::vector<kp::ListeningPoint> places;
    for (const double z : {0.05, 0.2, 1.0}) places.push_back({"z" + std::to_string(z), {0.0, 0.0}, z, "Achse"});
    const kp::Evaluation evaluation(s, kp::LagrangeTriangle(k), {}, places, air);
    kp::Mode mode;
    mode.form.assign(static_cast<std::size_t>(s.k.n), 0.0);
    for (std::size_t q = 0; q < s.nodes.size(); ++q)
        if (const int g = s.free[3 * q]; g >= 0) mode.form[static_cast<std::size_t>(g)] = 1.0;
    const std::complex<double> i(0.0, 1.0);
    for (const double f : {200.0, 2000.0, 8000.0})
    {
        mode.frequencyHz = f;
        const kp::ModeInBody m = evaluation.values(mode);
        REQUIRE(m.radiation.size() == places.size());
        const double wz = 2.0 * std::numbers::pi * f / air.speedOfSound;
        for (std::size_t o = 0; o < places.size(); ++o)
        {
            const double z = places[o].height;
            const auto disc = [&](double r) {
                return 2.0 * std::numbers::pi * (std::exp(-i * wz * std::sqrt(z * z + r * r)) - std::exp(-i * wz * z)) / (-i * wz);
            };
            const std::complex<double> target = air.density / (2.0 * std::numbers::pi) * (disc(ra) - disc(ri));
            CAPTURE(f);
            CAPTURE(z);
            CHECK(std::abs(m.radiation[o] - target) < 3e-3 * std::abs(target));
        }
    }
}
