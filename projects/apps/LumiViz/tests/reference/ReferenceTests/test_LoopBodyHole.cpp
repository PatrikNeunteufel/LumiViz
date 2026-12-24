/**
 ****************************************************************************************
 * @file   test_LoopBodyHole.cpp
 * @brief  Stage 34k-5: holes in the plate of the instrument body
 *         (docs/audio/Instrumente_IC_Konzept.md §6, decision Patrik S195: KQ7 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application.
 *
 * - Build plan: area and mass without the holes, the check (hole outside, two holes
 *   touch, bridge point in the hole), the file (version 4, `holes` always written,
 *   version 3 readable without the list), the fingerprint.
 * - Mesh, against the interface (`meshProvider()`): no triangle in the hole, the area is right,
 *   the rim of every hole as `holeEdges`, ribs end at the rim of the hole, two runs equal;
 *   without holes `holeEdges` stays empty.
 * - Plate: the annulus, clamped outside, free inside, against the closed-form solution after
 *   Kirchhoff (Bessel functions, 4×4 determinant per number of nodal diameters n) — the solution
 *   itself checked at the limiting case of the full disk (λ² = 10.2158 / 21.26 / 34.88). Cross-check:
 *   with the rim of the hole held the first mode lies far higher.
 * - Radiation: the ring piston on the axis against the closed-form solution (outer disk
 *   minus inner disk) — the hole does not radiate.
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
    m.kind = kp::MaterialKind::Isotropic;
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

/// The smallest natural frequencies in Hz (dense; only for small systems).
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

// --- the annulus after Kirchhoff ---------------------------------------------------
//
// W(r) cos nθ with W = A J_n(kr) + B Y_n(kr) + C I_n(kr) + D K_n(kr), outer radius 1, inner radius β.
// Clamped outside: W = 0, W' = 0. Free inside: M_r = 0, V_r = 0 with
//   M_r ∝ W'' + ν (W'/r − n² W/r²)
//   V_r ∝ (∇²W)' − (1 − ν) n² (W'/r² − W/r³)          (Leissa, Vibration of Plates, Eq. 1.11–1.13)
// ∇²f = s k² f with s = −1 for J, Y and s = +1 for I, K; f'' from the Bessel equation.

struct Bessel
{
    double f = 0.0, f1 = 0.0, f2 = 0.0;  ///< Value, first and second derivative with respect to x
    double s = 0.0;
};

Bessel bessel(int kind, int n, double x)
{
    Bessel b;
    const double nx = n / x;
    switch (kind)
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
    for (int kind = 0; kind < 4; ++kind)
    {
        const Bessel a = bessel(kind, n, lambda);
        const double x = lambda * beta;
        const Bessel i = bessel(kind, n, x);
        m(0, kind) = a.f;
        m(1, kind) = a.f1;
        m(2, kind) = i.f2 + nu * (i.f1 / x - n2 * i.f / (x * x));
        m(3, kind) = i.s * i.f1 - (1.0 - nu) * n2 * (i.f1 / (x * x) - i.f / (x * x * x));
    }
    // the columns run far apart (I grows, K falls): normalize per column
    for (int kind = 0; kind < 4; ++kind) m.col(kind).normalize();
    return m.determinant();
}

/// The smallest root λ = k·a of the determinant above `ab`.
double ringLambda(int n, double beta, double nu, double from = 0.5)
{
    const double step = 0.005;
    double x0 = from, d0 = ringDeterminant(n, x0, beta, nu);
    for (double x1 = from + step; x1 < 20.0; x1 += step)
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
    // the mass without the hole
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
        kp::BuildPlan p = plan;  // sticks out over the outline
        p.plate.holes = {{{0.9, 0.1}, {1.1, 0.1}, {1.1, 0.3}, {0.9, 0.3}}};
        CHECK(findingWith(p, "inside the outline"));
    }
    {
        kp::BuildPlan p = plan;  // all corners inside, but one edge crosses the outline (reentrant corner)
        p.plate.outline = {{0.0, 0.0}, {1.0, 0.0}, {1.0, 0.5}, {0.5, 0.2}, {0.0, 0.5}};
        p.plate.holes = {{{0.3, 0.1}, {0.7, 0.1}, {0.7, 0.3}, {0.3, 0.3}}};
        CHECK(findingWith(p, "inside the outline"));
    }
    {
        kp::BuildPlan p = plan;  // two holes on top of each other
        p.plate.holes.push_back({{0.3, 0.2}, {0.6, 0.2}, {0.6, 0.4}, {0.3, 0.4}});
        CHECK(findingWith(p, "touches hole"));
    }
    {
        kp::BuildPlan p = plan;  // one hole entirely inside the other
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
        kp::BuildPlan p = plan;  // two separate holes are fine
        p.plate.holes.push_back(polygon({0.7, 0.25}, 0.1, 24));
        CHECK(kp::check(p).empty());
    }
}

TEST_CASE("Loop body 34k-5 hole file")
{
    const kp::BuildPlan plan = holePlan();
    const QJsonObject json = asJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);  // `holes` since version 4
    const QJsonObject plate = json.value(QStringLiteral("plate")).toObject();
    REQUIRE(plate.value(QStringLiteral("holes")).toArray().size() == 1);
    CHECK(plate.value(QStringLiteral("holes")).toArray()[0].toArray().size() == 4);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);

    // always written, even when empty
    kp::BuildPlan without = plan;
    without.plate.holes.clear();
    const QJsonObject jsonWithout = asJson(without);
    CHECK(jsonWithout.value(QStringLiteral("plate")).toObject().contains(QStringLiteral("holes")));
    CHECK(jsonWithout.value(QStringLiteral("plate")).toObject().value(QStringLiteral("holes")).toArray().isEmpty());

    // version 3 does not know the list: readable, without holes
    QJsonObject three = jsonWithout;
    QJsonObject plateThree = three.value(QStringLiteral("plate")).toObject();
    plateThree.remove(QStringLiteral("holes"));
    three[QStringLiteral("plate")] = plateThree;
    three[QStringLiteral("version")] = 3;
    kp::BuildPlan old;
    REQUIRE(fromJson(three, old));
    CHECK(old == without);

    // a broken point in a hole
    QJsonObject broken = json;
    QJsonObject brokenPlate = plate;
    // built with append: MSVC reads nested braces as a copy, clang as a list within the list
    QJsonArray brokenPoint, brokenHole, brokenHoles;
    brokenPoint.append(0.0);
    brokenHole.append(brokenPoint);
    brokenHoles.append(brokenHole);
    brokenPlate[QStringLiteral("holes")] = brokenHoles;
    broken[QStringLiteral("plate")] = brokenPlate;
    kp::BuildPlan stays;
    CHECK_FALSE(fromJson(broken, stays));

    // a hole changes the fingerprint
    CHECK(buildPlanFingerprint(plan) != buildPlanFingerprint(without));
}

TEST_CASE("Loop body 34k-5 hole mesh")
{
    kp::BuildPlan plan = holePlan();
    plan.plate.holes.push_back(polygon({0.7, 0.25}, 0.1, 24));
    // a rib across both holes, with points in the holes
    plan.ribs.push_back({"rib", "aluminium", {{0.05, 0.2}, {0.3, 0.2}, {0.55, 0.2}, {0.7, 0.2}, {0.95, 0.2}},
                           {0.01, 0.01, 0.01, 0.01, 0.01}, {0.02, 0.02, 0.02, 0.02, 0.02}});
    REQUIRE(kp::check(plan).empty());
    kp::MeshJob a = kp::meshJob(plan, 2000.0);
    a.edge = 0.04;
    REQUIRE(a.holes.size() == 2);
    // no constraint line has a point in a hole (it may lie on the rim)
    for (const auto& line : a.constraintLines)
        for (std::size_t k = 0; k + 1 < line.size(); ++k)
            CHECK_FALSE(kp::inHole(a.holes, {(line[k].x + line[k + 1].x) / 2.0, (line[k].y + line[k + 1].y) / 2.0}));
    CHECK(a.constraintLines.size() == 6);  // three pieces per edge of the rib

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
        // the rim of every hole lies entirely on constraint edges, and the hole edges fill it exactly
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

        // without holes: no hole edges, the full area
        kp::MeshJob full = a;
        full.holes.clear();
        const kp::Mesh nv = provider->createMesh(full);
        REQUIRE(nv.errorText.empty());
        CHECK(nv.holeEdges.empty());
        CHECK(kp::area(nv) == doctest::Approx(0.5).epsilon(1e-12));

        // there is no hole with two points
        kp::MeshJob broken = a;
        broken.holes = {{{0.2, 0.2}, {0.3, 0.2}}};
        CHECK_FALSE(provider->createMesh(broken).errorText.empty());
    }
}

TEST_CASE("Loop body 34k-5 hole annulus against Kirchhoff")
{
    const double nu = 0.3;
    // the closed-form solution at the limiting case: almost no hole = the clamped full disk
    // (Leissa Tab. 2.1: λ² = 10.2158; 21.26; 34.88 for n = 0, 1, 2)
    CHECK(std::pow(ringLambda(0, 1e-4, nu), 2) == doctest::Approx(10.2158).epsilon(2e-4));
    CHECK(std::pow(ringLambda(1, 1e-4, nu), 2) == doctest::Approx(21.26).epsilon(1e-3));
    CHECK(std::pow(ringLambda(2, 1e-4, nu), 2) == doctest::Approx(34.88).epsilon(1e-3));

    const kp::Material mat = aluminium();
    const double h = 0.003;
    const std::vector<kp::Point2> outer = polygon({0.0, 0.0}, 0.2, 32), inner = polygon({0.0, 0.0}, 0.06, 16);
    const double ra = std::sqrt(kp::area(outer) / std::numbers::pi), ri = std::sqrt(kp::area(inner) / std::numbers::pi);  // equal in area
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
        if (n > 0) target.push_back(f);  // cos and sin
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
        CHECK(f[i] == doctest::Approx(target[i]).epsilon(0.005));  // measured S196: up to 0.09 %
    }

    // Cross-check: the rim of the hole held (like every rim before KQ7 a) — the first mode lies far higher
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
    // a ring that moves as a whole with w = 1: on the axis the outer disk minus the inner disk,
    // each ∫ e^{−ikR}/R dS = 2π (e^{−ik√(z²+a²)} − e^{−ikz}) / (−ik)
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
    mode.shape.assign(static_cast<std::size_t>(s.k.n), 0.0);
    for (std::size_t q = 0; q < s.nodes.size(); ++q)
        if (const int g = s.free[3 * q]; g >= 0) mode.shape[static_cast<std::size_t>(g)] = 1.0;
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
