/**
 ****************************************************************************************
 * @file   test_LoopBodyPlate.cpp
 * @brief  Loop, stage 31c-3: the plate of the instrument body — Reissner-Mindlin,
 *         orthotropic, Lagrange triangles of order k (docs/audio/Spielweisen_Konzept.md §4.1,
 *         decisions Patrik S147: BM1 a, EL1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application. The frequencies of the test plates are computed here by
 * the dense solver of Eigen — only in the test, as a tool; the eigensolver of the library
 * comes with 31c-4.
 *
 * - Shape functions: partition of unity, Kronecker at the nodes, k = 1 … 4.
 * - Integration on the triangle: monomials exact up to degree 2n − 2.
 * - Material rotated: 0°, 90°, isotropic unchanged.
 * - Navier: simply supported orthotropic rectangular plate after Mindlin, the first six modes;
 *   convergence with k; a thin test plate (locking, EL1 a: tipping point at about 1 %).
 * - Rotated: the same plate and the same grain rotated by 30° gives the same frequencies.
 * - The Steinway D (coarse, up to 1 kHz): K and M can be built, the mass agrees with the
 *   build plan. `LUMIVIZ_PLATE_MEASUREMENT=1` builds it up to 5 kHz with k = 3 and reports size and time.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/MeshCdt.hpp"
#include "InstrumentBody/Plate.hpp"
#include "InstrumentBody/StrainEnergy.hpp"
#include "loop/Body.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <Eigen/Dense>

#include <QJsonArray>
#include <QJsonObject>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>

using namespace lumi::loop;
namespace kp = lumi::body;

namespace
{

kp::Material spruce()
{
    kp::Material m;
    m.name = "spruce";
    m.density = 380.0;
    m.ex = 11.0e9;
    m.ey = 0.65e9;
    m.gxy = 0.66e9;
    m.gxz = 1.2e9;
    m.gyz = 0.042e9;
    m.nuxy = 0.26;
    return m;
}

kp::Mesh rectangleMesh(double a, double b, double edge)
{
    kp::MeshJob job;
    job.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    job.edge = edge;
    return kp::MeshProviderCdt().createMesh(job);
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

/// Navier, Mindlin, simply supported, grain along x: the smallest frequency per (m, n), sorted.
std::vector<double> navier(const kp::Material& mat, double a, double b, double h, int howMany)
{
    const kp::Stiffness s = kp::rotated(mat, 0.0);
    const double h3 = h * h * h / 12.0;
    const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d22 = h3 * s.q[3], d66 = h3 * s.q[5];
    const double sx = kp::kShearCorrection * h * s.g[0], sy = kp::kShearCorrection * h * s.g[2];
    std::vector<double> f;
    for (int mm = 1; mm <= 10; ++mm)
    {
        for (int nn = 1; nn <= 10; ++nn)
        {
            const double al = mm * std::numbers::pi / a, be = nn * std::numbers::pi / b;
            Eigen::Matrix3d k, m = Eigen::Matrix3d::Zero();
            k << sx * al * al + sy * be * be, -sx * al, -sy * be,  //
                -sx * al, d11 * al * al + d66 * be * be + sx, (d12 + d66) * al * be,  //
                -sy * be, (d12 + d66) * al * be, d66 * al * al + d22 * be * be + sy;
            m(0, 0) = s.rho * h;
            m(1, 1) = m(2, 2) = s.rho * h3;
            Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::Matrix3d> l(k, m, Eigen::EigenvaluesOnly);
            f.push_back(std::sqrt(l.eigenvalues()(0)) / (2.0 * std::numbers::pi));
        }
    }
    std::sort(f.begin(), f.end());
    f.resize(static_cast<std::size_t>(howMany));
    return f;
}

double largestError(const std::vector<double>& fe, const std::vector<double>& target)
{
    double e = 0.0;
    for (std::size_t i = 0; i < target.size(); ++i) e = std::max(e, std::abs(fe[i] / target[i] - 1.0));
    return e;
}

kp::PlateSystem uniformPlate(const kp::Mesh& mesh, int k, double h, double grainDegrees, kp::SupportType supportType)
{
    const kp::Material mat = spruce();
    return kp::buildSystem(mesh, kp::LagrangeTriangle(k),
                          [&](kp::Point2) {
                              kp::Stiffness s = kp::rotated(mat, grainDegrees);
                              s.h = h;
                              return s;
                          },
                          supportType);
}

}  // namespace

TEST_CASE("Loop body 31c-3 shape functions")
{
    for (int k = 1; k <= 4; ++k)
    {
        CAPTURE(k);
        const kp::LagrangeTriangle e(k);
        const auto placement = e.placement();
        REQUIRE(static_cast<int>(placement.size()) == e.nodes());
        CHECK(e.nodes() == (k + 1) * (k + 2) / 2);
        std::vector<double> n, dxi, deta;
        // Kronecker at the nodes
        for (std::size_t j = 0; j < placement.size(); ++j)
        {
            e.basis(placement[j][0], placement[j][1], n, dxi, deta);
            for (std::size_t i = 0; i < n.size(); ++i) CHECK(n[i] == doctest::Approx(i == j ? 1.0 : 0.0).epsilon(1e-12));
        }
        // Partition of unity at a point in the interior
        e.basis(0.21, 0.37, n, dxi, deta);
        double s = 0.0, sx = 0.0, sy = 0.0;
        for (std::size_t i = 0; i < n.size(); ++i)
        {
            s += n[i];
            sx += dxi[i];
            sy += deta[i];
        }
        CHECK(s == doctest::Approx(1.0).epsilon(1e-12));
        CHECK(std::abs(sx) < 1e-10);
        CHECK(std::abs(sy) < 1e-10);
    }
}

TEST_CASE("Loop body 31c-3 integration")
{
    // ∫_triangle x^a y^b = a! b! / (a + b + 2)!
    const auto factorial = [](int z) {
        double f = 1.0;
        for (int i = 2; i <= z; ++i) f *= i;
        return f;
    };
    for (int n = 1; n <= 6; ++n)
    {
        const auto points = kp::trianglePoints(n);
        for (int a = 0; a <= 2 * n - 2; ++a)
        {
            for (int b = 0; a + b <= 2 * n - 2; ++b)
            {
                double s = 0.0;
                for (const auto& [x, y, w] : points) s += w * std::pow(x, a) * std::pow(y, b);
                CHECK_MESSAGE(s == doctest::Approx(factorial(a) * factorial(b) / factorial(a + b + 2)).epsilon(1e-12), "n ", n, " x^", a, " y^", b);
            }
        }
    }
}

TEST_CASE("Loop body 31c-3 material")
{
    const kp::Material m = spruce();
    const double nu21 = m.nuxy * m.ey / m.ex, denominator = 1.0 - m.nuxy * nu21;
    const kp::Stiffness s0 = kp::rotated(m, 0.0);
    CHECK(s0.q[0] == doctest::Approx(m.ex / denominator));
    CHECK(s0.q[3] == doctest::Approx(m.ey / denominator));
    CHECK(s0.q[1] == doctest::Approx(m.nuxy * m.ey / denominator));
    CHECK(s0.q[5] == doctest::Approx(m.gxy));
    CHECK(std::abs(s0.q[2]) < 1e-3);
    CHECK(s0.g[0] == doctest::Approx(m.gxz));
    CHECK(s0.g[2] == doctest::Approx(m.gyz));
    // rotated by 90°: the axes swap
    const kp::Stiffness s90 = kp::rotated(m, 90.0);
    CHECK(s90.q[0] == doctest::Approx(s0.q[3]));
    CHECK(s90.q[3] == doctest::Approx(s0.q[0]));
    CHECK(s90.q[1] == doctest::Approx(s0.q[1]));
    CHECK(s90.g[0] == doctest::Approx(m.gyz));
    CHECK(s90.g[2] == doctest::Approx(m.gxz));
    CHECK(std::abs(s90.q[2]) < 1e-3 * s0.q[0]);
    // isotropic: every rotation the same
    kp::Material glass;
    glass.kind = kp::MaterialKind::Isotropic;
    glass.density = 2500.0;
    glass.ex = 70.0e9;
    glass.nuxy = 0.22;
    const kp::Stiffness g0 = kp::rotated(glass, 0.0), g37 = kp::rotated(glass, 37.0);
    for (int i = 0; i < 6; ++i) CHECK(g37.q[i] == doctest::Approx(g0.q[i]).epsilon(1e-9).scale(g0.q[0]));
    CHECK(g0.q[5] == doctest::Approx(70.0e9 / (2.0 * 1.22)));
}

/// A simply supported test plate a × b, thickness h, the first `modes` modes; the mesh after the
/// rule of MAESSTRO Eq. 1 (edge = a quarter of the bending wave across the grain at the highest
/// of these modes). Returns per order k = 1 … 3 the largest error against Navier.
std::vector<double> testPlate(double a, double b, double h, int modes)
{
    const auto target = navier(spruce(), a, b, h, modes);
    const double edge = kp::shortestBendingWave(spruce(), h, target.back()) / 4.0;
    const kp::Mesh mesh = rectangleMesh(a, b, edge);
    REQUIRE(mesh.errorText.empty());
    std::vector<double> errorText;
    for (int k = 1; k <= 3; ++k)
    {
        const kp::PlateSystem s = uniformPlate(mesh, k, h, 0.0, kp::SupportType::HingedAxisParallel);
        REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
        CHECK(s.mass == doctest::Approx(380.0 * h * a * b).epsilon(1e-9));
        const auto f = frequencies(s, modes);
        errorText.push_back(largestError(f, target));
        MESSAGE(a, " x ", b, " m, h = ", h * 1e3, " mm, edge ", edge * 1e3, " mm (thickness/edge ", h / edge, "), k = ", k, ": ",
                s.k.n, " unknowns, f1 ", f[0], " Hz (Navier ", target[0], "), f", modes, " ", f.back(), " Hz (", target.back(),
                "), largest error ", errorText.back() * 100.0, " %");
    }
    return errorText;
}

TEST_CASE("Loop Koerper 31c-3 Navier")
{
    // 8 mm spruce, the first four modes: the error falls with the order, k = 3 hits to 0.5 %
    const auto errorText = testPlate(0.3, 0.2, 0.008, 4);
    CHECK(errorText[1] < errorText[0]);
    CHECK(errorText[2] < errorText[1]);
    CHECK(errorText[2] < 0.005);
}

TEST_CASE("Loop Koerper 31c-3 Locking")
{
    // EL1 a: on a thin test plate k = 3 must not lie more than about 1 % too high
    for (const double h : {0.002, 0.001})
    {
        CAPTURE(h);
        const auto errorText = testPlate(0.2, 0.15, h, 3);
        CHECK(errorText[2] < 0.01);
    }
}

TEST_CASE("Loop body 31c-3 rotation")
{
    // the same clamped plate, mesh and grain rotated by 30°: the same frequencies
    const kp::Mesh mesh = rectangleMesh(0.5, 0.3, 0.1);
    REQUIRE(mesh.errorText.empty());
    kp::Mesh rotated = mesh;
    const double w = 30.0 * std::numbers::pi / 180.0;
    for (auto& p : rotated.nodes) p = {p.x * std::cos(w) - p.y * std::sin(w), p.x * std::sin(w) + p.y * std::cos(w)};
    const auto f0 = frequencies(uniformPlate(mesh, 2, 0.008, 0.0, kp::SupportType::Clamped), 8);
    const auto f30 = frequencies(uniformPlate(rotated, 2, 0.008, 30.0, kp::SupportType::Clamped), 8);
    for (std::size_t i = 0; i < f0.size(); ++i) CHECK(f30[i] == doctest::Approx(f0[i]).epsilon(1e-8));
    // and with the grain rotated differently, not
    const auto f60 = frequencies(uniformPlate(mesh, 2, 0.008, 60.0, kp::SupportType::Clamped), 8);
    CHECK(std::abs(f60[0] / f0[0] - 1.0) > 0.01);
}

namespace
{

/// Lévy, Kirchhoff, orthotropic (grain along x): rectangle a × b, all edges held in w, at x = 0 and x = a
/// a torsion spring kd (N) against the slope transverse to the edge, the edges y = 0 and y = b hinged. The lowest
/// mode (symmetric in x, one half-wave in y): W = A cosh αx + C cos βx around the middle, at the edge W = 0 and
/// D11 W'' = −kd W'. Sought is β between hinged (π / a) and 2π / a.
double levyWithTorsionSpring(const kp::Material& mat, double a, double b, double h, double kd)
{
    const kp::Stiffness s = kp::rotated(mat, 0.0);
    const double h3 = h * h * h / 12.0;
    const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d22 = h3 * s.q[3], d66 = h3 * s.q[5];
    const double hh = d12 + 2.0 * d66, ny = std::numbers::pi / b;
    const auto f = [&](double beta) {
        const double alpha = std::sqrt(2.0 * hh * ny * ny / d11 + beta * beta);
        const double c = std::cos(beta * a / 2.0), si = std::sin(beta * a / 2.0);
        return d11 * c * (alpha * alpha + beta * beta) + kd * (c * alpha * std::tanh(alpha * a / 2.0) + beta * si);
    };
    double bottom = std::numbers::pi / a, top = 2.0 * std::numbers::pi / a;
    if (kd <= 0.0) top = bottom;
    for (int i = 0; i < 200 && kd > 0.0; ++i)
    {
        const double center = 0.5 * (bottom + top);
        (f(center) > 0.0 ? bottom : top) = center;
    }
    const double beta = 0.5 * (bottom + top);
    const double omega2 = (d11 * std::pow(beta, 4) + 2.0 * hh * ny * ny * beta * beta + d22 * std::pow(ny, 4)) / (s.rho * h);
    return std::sqrt(omega2) / (2.0 * std::numbers::pi);
}

/// Lévy: plate a × b, hinged at x = 0 and at both y edges, the edge x = a free (KQ20 a). First mode
/// (one half-wave in y): W = A sinh αx + B sin βx; at x = a no moment and no effective shear force.
double levyOneEdgeFree(const kp::Material& mat, double a, double b, double h)
{
    const kp::Stiffness s = kp::rotated(mat, 0.0);
    const double h3 = h * h * h / 12.0;
    const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d22 = h3 * s.q[3], d66 = h3 * s.q[5];
    const double hh = d12 + 2.0 * d66, k2 = std::pow(std::numbers::pi / b, 2), m = s.rho * h;
    const auto f = [&](double omega2) {
        const double root = std::sqrt(hh * hh * k2 * k2 + d11 * (m * omega2 - d22 * k2 * k2));
        const double alpha = std::sqrt((hh * k2 + root) / d11), beta = std::sqrt((root - hh * k2) / d11);
        const double ms = (d11 * alpha * alpha - d12 * k2) * std::sinh(alpha * a);
        const double vs = alpha * (d11 * alpha * alpha - (d12 + 4.0 * d66) * k2) * std::cosh(alpha * a);
        const double mn = -(d11 * beta * beta + d12 * k2) * std::sin(beta * a);
        const double vn = -beta * (d11 * beta * beta + (d12 + 4.0 * d66) * k2) * std::cos(beta * a);
        return ms * vn - mn * vs;
    };
    const double start = d22 * k2 * k2 / m;  // the strip along y: the mode lies above it
    double bottom = start * (1.0 + 1e-9), top = bottom;
    const double sign = f(bottom);
    for (int i = 0; i < 100000; ++i)
    {
        top = bottom * 1.0005;
        if (f(top) * sign < 0.0) break;
        bottom = top;
    }
    for (int i = 0; i < 100; ++i)
    {
        const double center = 0.5 * (bottom + top);
        (f(center) * sign > 0.0 ? bottom : top) = center;
    }
    return std::sqrt(0.5 * (bottom + top)) / (2.0 * std::numbers::pi);
}

}  // namespace

TEST_CASE("Loop body KQ18 torsion spring at the rim")
{
    // Gauss on the segment: weights 1, monomials exact up to degree 2n − 1
    for (const int n : {2, 5})
    {
        const auto points = kp::gaussOnStretch(n);
        REQUIRE(points.size() == static_cast<std::size_t>(n));
        for (int degree = 0; degree <= 2 * n - 1; ++degree)
        {
            double sum = 0.0;
            for (const auto& p : points) sum += p[1] * std::pow(p[0], degree);
            CHECK(sum == doctest::Approx(1.0 / (degree + 1.0)).epsilon(1e-12));
        }
    }

    const double a = 0.3, b = 0.4, h = 0.003;
    const kp::Material mat = spruce();
    const kp::Mesh mesh = rectangleMesh(a, b, 0.04);
    REQUIRE(mesh.errorText.empty());
    const double d11 = h * h * h / 12.0 * kp::rotated(mat, 0.0).q[0];
    const auto plate = [&](const kp::Mesh& n, double grainDegrees, kp::SupportType supportType, const std::function<double(kp::Point2)>& spring) {
        return kp::buildSystem(n, kp::LagrangeTriangle(3),
                              [&, grainDegrees](kp::Point2) {
                                  kp::Stiffness s = kp::rotated(mat, grainDegrees);
                                  s.h = h;
                                  return s;
                              },
                              supportType, spring);
    };
    const auto atXEdges = [&](double kd) {
        return [=](kp::Point2 p) { return (p.x < 1e-9 || p.x > a - 1e-9) ? kd : 0.0; };
    };

    // without a spring and with spring 0: the supported rim, unchanged
    const double supported = frequencies(plate(mesh, 0.0, kp::SupportType::Supported, {}), 1)[0];
    CHECK(frequencies(plate(mesh, 0.0, kp::SupportType::Supported, atXEdges(0.0)), 1)[0] == supported);
    CHECK(supported == doctest::Approx(levyWithTorsionSpring(mat, a, b, h, 0.0)).epsilon(0.01));
    // at the clamped rim it has no effect (the rotations are held there)
    const double clamped = frequencies(plate(mesh, 0.0, kp::SupportType::Clamped, {}), 1)[0];
    CHECK(frequencies(plate(mesh, 0.0, kp::SupportType::Clamped, [](kp::Point2) { return 1.0e4; }), 1)[0] == clamped);

    // against Lévy: two springs between hinged and clamped, and the frequency rises with the spring
    double previous = supported;
    for (const double factor : {1.0, 10.0, 100.0})
    {
        CAPTURE(factor);
        const double kd = factor * d11 / a;
        const double fe = frequencies(plate(mesh, 0.0, kp::SupportType::Supported, atXEdges(kd)), 1)[0];
        const double target = levyWithTorsionSpring(mat, a, b, h, kd);
        CHECK(fe == doctest::Approx(target).epsilon(0.01));
        CHECK(fe > previous * 1.02);
        previous = fe;
    }
    // a very hard spring along the whole rim approaches the clamped rim
    const double hard = frequencies(plate(mesh, 0.0, kp::SupportType::Supported, [&](kp::Point2) { return 1.0e6 * d11 / a; }), 1)[0];
    CHECK(hard == doctest::Approx(clamped).epsilon(0.01));
    CHECK(hard <= clamped * (1.0 + 1e-9));

    // the spring depends on the normal of the rim: mesh and grain rotated by 30° give the same frequencies
    kp::Mesh rotated = mesh;
    const double w = 30.0 * std::numbers::pi / 180.0;
    for (auto& p : rotated.nodes) p = {p.x * std::cos(w) - p.y * std::sin(w), p.x * std::sin(w) + p.y * std::cos(w)};
    const auto same = [&](kp::Point2) { return 3.0 * d11 / a; };
    const auto f0 = frequencies(plate(mesh, 0.0, kp::SupportType::Supported, same), 6);
    const auto f30 = frequencies(plate(rotated, 30.0, kp::SupportType::Supported, same), 6);
    for (std::size_t i = 0; i < f0.size(); ++i) CHECK(f30[i] == doctest::Approx(f0[i]).epsilon(1e-8));
}

TEST_CASE("Loop body KQ18 rim in the build plan")
{
    const double a = 0.3, b = 0.4, h = 0.003;
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {spruce()};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    const kp::Mesh mesh = rectangleMesh(a, b, 0.04);
    REQUIRE(mesh.errorText.empty());
    const kp::LagrangeTriangle element(3);
    const auto stiffness = [&](kp::Point2 p) { return kp::stiffnessAt(plan, p); };

    // the default: clamped, as up to version 5
    CHECK_FALSE(plan.rim.isElastic());
    const double clamped = frequencies(kp::buildSystem(mesh, element, stiffness, kp::SupportType::Clamped), 1)[0];
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] == clamped);
    // elastic without a spring: supported; with a spring: the same value along the whole rim
    plan.rim.support = kp::Rim::Support::Elastic;
    const double supported = frequencies(kp::buildSystem(mesh, element, stiffness, kp::SupportType::Supported), 1)[0];
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] == supported);
    plan.rim.torsionSpring = 40.0;
    plan.rim.source = "Test";
    const double withSpring = frequencies(kp::buildSystem(mesh, element, plan), 1)[0];
    CHECK(withSpring == frequencies(kp::buildSystem(mesh, element, stiffness, kp::SupportType::Supported, [](kp::Point2) { return 40.0; }), 1)[0]);
    CHECK(withSpring > supported * 1.05);
    CHECK(withSpring < clamped * 0.95);

    // the file: `rim` always written (version 6), round trip; version 5 without the block: clamped
    const QJsonObject json = asJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject r = json.value(QStringLiteral("rim")).toObject();
    for (const char* field : {"support", "rotationalStiffness", "source"}) CHECK_MESSAGE(r.contains(QLatin1String(field)), field);
    CHECK(r.value(QStringLiteral("support")).toString() == QStringLiteral("elastic"));
    CHECK(r.value(QStringLiteral("rotationalStiffness")).toDouble() == 40.0);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    CHECK(asJson(kp::BuildPlan{}).value(QStringLiteral("rim")).toObject().value(QStringLiteral("support")).toString() ==
          QStringLiteral("clamped"));
    QJsonObject five = json;
    five.remove(QStringLiteral("rim"));
    five[QStringLiteral("version")] = 5;
    kp::BuildPlan old;
    REQUIRE(fromJson(five, old));
    CHECK(old.rim == kp::Rim{});
    // an unknown support is not guessed
    QJsonObject foreign = json;
    QJsonObject rForeign = r;
    rForeign[QStringLiteral("support")] = QStringLiteral("hinged");
    foreign[QStringLiteral("rim")] = rForeign;
    CHECK_FALSE(fromJson(foreign, old));
    // the fingerprint depends on the rim
    kp::BuildPlan harder = plan;
    harder.rim.torsionSpring = 41.0;
    CHECK(buildPlanFingerprint(harder) != buildPlanFingerprint(plan));

    // the check
    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& bf : kp::check(p))
            if (bf.find(piece) != std::string::npos) return true;
        return false;
    };
    CHECK_FALSE(findingWith(plan, "rim:"));
    kp::BuildPlan wrongButton = plan;
    wrongButton.rim.torsionSpring = -1.0;
    CHECK(findingWith(wrongButton, "rim: rotational stiffness must not"));
    wrongButton = plan;
    wrongButton.rim.support = kp::Rim::Support::Clamped;
    CHECK(findingWith(wrongButton, "rim: a rotational stiffness needs"));
}

TEST_CASE("Loop body KQ20 rim sections")
{
    const double a = 0.3, b = 0.4, h = 0.003;
    const kp::Material mat = spruce();
    const kp::Mesh mesh = rectangleMesh(a, b, 0.04);
    REQUIRE(mesh.errorText.empty());
    const double d11 = h * h * h / 12.0 * kp::rotated(mat, 0.0).q[0];
    const auto plate = [&](kp::SupportType supportType, const std::function<std::optional<kp::RimSprings>(kp::Point2)>& section) {
        return kp::buildSystem(mesh, kp::LagrangeTriangle(3),
                              [&](kp::Point2) {
                                  kp::Stiffness s = kp::rotated(mat, 0.0);
                                  s.h = h;
                                  return s;
                              },
                              supportType, {}, section);
    };
    const auto edgeRight = [&](double displacement, double rotation) {
        return [=](kp::Point2 center) -> std::optional<kp::RimSprings> {
            if (center.x > a - 1e-9) return kp::RimSprings{displacement, rotation};
            return std::nullopt;
        };
    };
    const double supported = frequencies(plate(kp::SupportType::Supported, {}), 1)[0];
    const double clamped = frequencies(plate(kp::SupportType::Clamped, {}), 1)[0];

    // a section that hits no edge: nothing changes
    CHECK(frequencies(plate(kp::SupportType::Supported, [](kp::Point2) -> std::optional<kp::RimSprings> { return std::nullopt; }), 1)[0] ==
          supported);
    // the edge x = a free: against Lévy to 1 %
    const double free = frequencies(plate(kp::SupportType::Supported, edgeRight(0.0, 0.0)), 1)[0];
    CHECK(free == doctest::Approx(levyOneEdgeFree(mat, a, b, h)).epsilon(0.01));
    CHECK(free < supported * 0.8);
    // the frequency rises with the translation spring; a very hard one approaches the supported rim from below
    double previous = free;
    for (const double displacement : {1.0e3, 1.0e4, 1.0e5})
    {
        CAPTURE(displacement);
        const double f = frequencies(plate(kp::SupportType::Supported, edgeRight(displacement, 0.0)), 1)[0];
        CHECK(f > previous * 1.01);
        CHECK(f < supported);
        previous = f;
    }
    const double hard = frequencies(plate(kp::SupportType::Supported, edgeRight(1.0e12, 0.0)), 1)[0];
    CHECK(hard == doctest::Approx(supported).epsilon(1e-3));
    CHECK(hard <= supported * (1.0 + 1e-9));
    // hard translation and torsion spring on the section of a clamped rim: the clamped rim
    const double hardBoth = frequencies(plate(kp::SupportType::Clamped, edgeRight(1.0e12, 1.0e6 * d11 / a)), 1)[0];
    CHECK(hardBoth == doctest::Approx(clamped).epsilon(0.01));
    CHECK(hardBoth <= clamped * (1.0 + 1e-9));
    // the torsion spring of the section has an effect: with a hard translation spring like the torsion spring at this
    // edge (KQ18 a)
    const double kd = 10.0 * d11 / a;
    const double withTorsion = frequencies(plate(kp::SupportType::Supported, edgeRight(1.0e12, kd)), 1)[0];
    const double reference = frequencies(kp::buildSystem(mesh, kp::LagrangeTriangle(3),
                                                   [&](kp::Point2) {
                                                       kp::Stiffness s = kp::rotated(mat, 0.0);
                                                       s.h = h;
                                                       return s;
                                                   },
                                                   kp::SupportType::Supported, [&](kp::Point2 p) { return p.x > a - 1e-9 ? kd : 0.0; }),
                                    1)[0];
    CHECK(withTorsion == doctest::Approx(reference).epsilon(1e-3));
    CHECK(withTorsion > supported * 1.01);

    // in the build plan: edge 1 of the outline ((a,0) → (a,b)) as a section
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {mat};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    plan.rim.support = kp::Rim::Support::Elastic;
    const kp::LagrangeTriangle element(3);
    CHECK(kp::nearestOutlineEdge(plan.plate.outline, {a, 0.1}) == 1);
    CHECK(kp::nearestOutlineEdge(plan.plate.outline, {0.1, b}) == 2);
    CHECK(kp::nearestOutlineEdge({}, {0.0, 0.0}) == -1);
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] == supported);
    plan.rim.sections = {{"right edge", 1, 1, 0.0, 0.0, "Test"}};
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] == free);
    plan.rim.sections[0].translationSpring = 1.0e4;
    plan.rim.sections[0].torsionSpring = 2.0;
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] ==
          frequencies(plate(kp::SupportType::Supported, edgeRight(1.0e4, 2.0)), 1)[0]);
    CHECK(kp::check(plan).empty());

    // the file: `rim.sections` always written (version 7), round trip; version 6 without the list
    const QJsonObject json = asJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    CHECK(kp::kBuildPlanVersion >= 7);
    const QJsonObject r = json.value(QStringLiteral("rim")).toObject();
    REQUIRE(r.value(QStringLiteral("sections")).toArray().size() == 1);
    const QJsonObject from = r.value(QStringLiteral("sections")).toArray().at(0).toObject();
    for (const char* field : {"name", "edges", "translationalStiffness", "rotationalStiffness", "source"})
        CHECK_MESSAGE(from.contains(QLatin1String(field)), field);
    CHECK(from.value(QStringLiteral("translationalStiffness")).toDouble() == 1.0e4);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    CHECK(asJson(kp::BuildPlan{}).value(QStringLiteral("rim")).toObject().contains(QStringLiteral("sections")));
    QJsonObject six = json;
    QJsonObject rSix = r;
    rSix.remove(QStringLiteral("sections"));
    six[QStringLiteral("rim")] = rSix;
    six[QStringLiteral("version")] = 6;
    kp::BuildPlan old;
    REQUIRE(fromJson(six, old));
    CHECK(old.rim.sections.empty());
    CHECK(old.rim.isElastic());
    // a section without two edges is not guessed
    QJsonObject broken = json;
    QJsonObject rBroken = r;
    QJsonObject fromBroken = from;
    QJsonArray one;
    one.append(1);
    fromBroken[QStringLiteral("edges")] = one;
    QJsonArray list;
    list.append(fromBroken);
    rBroken[QStringLiteral("sections")] = list;
    broken[QStringLiteral("rim")] = rBroken;
    CHECK_FALSE(fromJson(broken, old));
    // the fingerprint depends on the sections
    kp::BuildPlan softer = plan;
    softer.rim.sections[0].translationSpring = 0.9e4;
    CHECK(buildPlanFingerprint(softer) != buildPlanFingerprint(plan));

    // the check
    const auto findingWith = [](const kp::BuildPlan& p, const char* piece) {
        for (const std::string& bf : kp::check(p))
            if (bf.find(piece) != std::string::npos) return true;
        return false;
    };
    kp::BuildPlan wrongButton = plan;
    wrongButton.rim.sections[0].translationSpring = -1.0;
    CHECK(findingWith(wrongButton, "stiffness must not be negative"));
    wrongButton = plan;
    wrongButton.rim.sections[0].edgeTo = 4;
    CHECK(findingWith(wrongButton, "edges outside the outline"));
    wrongButton = plan;
    wrongButton.rim.sections.push_back({"again", 1, 2, 0.0, 0.0, ""});
    CHECK(findingWith(wrongButton, "overlaps another section"));
    wrongButton = plan;
    wrongButton.rim.sections[0].edgeFrom = 0;
    wrongButton.rim.sections[0].edgeTo = 3;
    CHECK(findingWith(wrongButton, "must leave a part of the rim held"));
}

TEST_CASE("Loop Koerper 31c-3 Steinway D")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "start the test exe from the project root");
    const bool measurement = qEnvironmentVariableIntValue("LUMIVIZ_PLATE_MEASUREMENT") == 1;
    const double fmax = measurement ? 5000.0 : 1000.0;
    const int k = measurement ? 3 : 2;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(kp::meshJob(plan, fmax));
    REQUIRE(mesh.errorText.empty());
    const auto start = std::chrono::steady_clock::now();
    const kp::PlateSystem s =
        kp::buildSystem(mesh, kp::LagrangeTriangle(k), plan);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    MESSAGE("Steinway D up to ", fmax, " Hz, k = ", k, ": ", mesh.triangles.size(), " triangles, ", s.nodes.size(), " nodes, ", s.k.n,
            " free unknowns, ", s.k.entries(), " entries per matrix (upper triangle), mass ", s.mass, " kg, ", seconds, " s");
    CHECK(s.k.n > 0);
    // the mass of the plate by zones against that of the build plan (plate, ribs, bridge each on their own):
    // under the bridge the zone computes beech instead of spruce for the plate thickness — a few percent
    CHECK(s.mass == doctest::Approx(kp::mass(plan)).epsilon(0.03));
    // diagonals positive
    int notPositive = 0;
    for (int i = 0; i < s.k.n; ++i)
        if (s.k.value(i, i) <= 0.0 || s.m.value(i, i) <= 0.0) ++notPositive;
    CHECK(notPositive == 0);
}

TEST_CASE("Loop body KQ31-1 ribs on top of each other")
{
    const double a = 0.3, b = 0.4, h = 0.003;
    kp::Material beech = spruce();
    beech.name = "beech";
    beech.density = 700.0;
    beech.ex = 14.0e9;
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {spruce(), beech};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    // cover strip (bridge, 5 mm high, 20 mm wide) and string rib (rib, 20 mm high, 40 mm wide) on the same line
    const std::vector<kp::Point2> line = {{0.15, 0.05}, {0.15, 0.35}};
    plan.bridges = {{"cover bar", "beech", line, {0.005, 0.005}, {0.02, 0.02}}};
    plan.ribs = {{"straining bar", "beech", line, {0.02, 0.02}, {0.04, 0.04}}};
    REQUIRE(kp::check(plan).empty());
    const kp::Point2 center{0.15, 0.2}, beside{0.165, 0.2}, free{0.05, 0.2};

    // the default: only the first counts (the bridge takes precedence) — as up to version 7
    CHECK(plan.ribStacking == kp::RibStacking::OnlyFirst);
    CHECK(kp::stiffnessAt(plan, center).h == doctest::Approx(h + 0.005).epsilon(1e-12));
    CHECK(kp::stiffnessAt(plan, beside).h == doctest::Approx(h + 0.02).epsilon(1e-12));
    CHECK(kp::stiffnessAt(plan, free).h == h);
    CHECK(kp::stiffnessAt(plan, center).material == 1);

    // add: the heights add up, material and direction of the first; beside it and free as before
    kp::BuildPlan sum = plan;
    sum.ribStacking = kp::RibStacking::Add;
    CHECK(kp::stiffnessAt(sum, center).h == doctest::Approx(h + 0.025).epsilon(1e-12));
    CHECK(kp::stiffnessAt(sum, center).material == 1);
    CHECK(kp::stiffnessAt(sum, center).q == kp::stiffnessAt(plan, center).q);
    CHECK(kp::stiffnessAt(sum, beside).h == kp::stiffnessAt(plan, beside).h);
    CHECK(kp::stiffnessAt(sum, free).h == h);
    // without overlap the field changes nothing
    kp::BuildPlan single = plan;
    single.ribs.clear();
    kp::BuildPlan singleSum = single;
    singleSum.ribStacking = kp::RibStacking::Add;
    for (const kp::Point2 p : {center, beside, free}) CHECK(kp::stiffnessAt(singleSum, p).h == kp::stiffnessAt(single, p).h);

    // the calculation: with "add" the same plate as a build plan whose cover strip carries the sum
    // (so the probe of S205); heavier and stiffer than with "only the first"
    const kp::Mesh mesh = rectangleMesh(a, b, 0.04);  // coarse: the dense eigenvalue problem stays small
    REQUIRE(mesh.errorText.empty());
    const kp::LagrangeTriangle element(3);
    kp::BuildPlan byHand = plan;
    byHand.bridges[0].height = {0.025, 0.025};
    const kp::PlateSystem sFirst = kp::buildSystem(mesh, element, plan);
    const kp::PlateSystem sSum = kp::buildSystem(mesh, element, sum);
    const kp::PlateSystem sHand = kp::buildSystem(mesh, element, byHand);
    CHECK(sSum.mass == doctest::Approx(sHand.mass).epsilon(1e-12));
    CHECK(sSum.mass > sFirst.mass);
    const auto fFirst = frequencies(sFirst, 3), fSum = frequencies(sSum, 3), fHand = frequencies(sHand, 3);
    for (std::size_t i = 0; i < fSum.size(); ++i) CHECK(fSum[i] == doctest::Approx(fHand[i]).epsilon(1e-9));
    CHECK(std::abs(fSum[0] - fFirst[0]) > 0.01 * fFirst[0]);

    // the message: what lies on top of each other
    const auto pairs = kp::overlays(plan);
    REQUIRE(pairs.size() == 1);
    CHECK(pairs[0].top == "cover bar");
    CHECK(pairs[0].bottom == "straining bar");
    CHECK(pairs[0].sameMaterial);
    CHECK(pairs[0].area == doctest::Approx(0.3 * 0.02).epsilon(0.02));
    CHECK(pairs[0].volumeM3 == doctest::Approx(0.3 * 0.02 * 0.02).epsilon(0.02));
    CHECK(kp::overlays(single).empty());
    kp::BuildPlan mixed = plan;
    mixed.ribs[0].material = "spruce";
    CHECK_FALSE(kp::overlays(mixed).at(0).sameMaterial);
    // a third rib under the two counts against the first, not against the second
    kp::BuildPlan three = plan;
    three.ribs.push_back({"third", "beech", line, {0.01, 0.01}, {0.01, 0.01}});
    const auto pairsThree = kp::overlays(three);
    REQUIRE(pairsThree.size() == 2);
    CHECK(pairsThree[1].top == "cover bar");
    CHECK(pairsThree[1].bottom == "third");
    three.ribStacking = kp::RibStacking::Add;
    CHECK(kp::stiffnessAt(three, center).h == doctest::Approx(h + 0.035).epsilon(1e-12));

    // the file: `barOverlap` always written (version 8), round trip; version 7 without the field
    CHECK(kp::kBuildPlanVersion >= 8);
    CHECK(asJson(plan).value(QStringLiteral("barOverlap")).toString() == QStringLiteral("first"));
    const QJsonObject json = asJson(sum);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    CHECK(json.value(QStringLiteral("barOverlap")).toString() == QStringLiteral("add"));
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == sum);
    QJsonObject seven = json;
    seven.remove(QStringLiteral("barOverlap"));
    seven[QStringLiteral("version")] = 7;
    kp::BuildPlan old;
    REQUIRE(fromJson(seven, old));
    CHECK(old.ribStacking == kp::RibStacking::OnlyFirst);
    // an unknown kind is not guessed
    QJsonObject foreign = json;
    foreign[QStringLiteral("barOverlap")] = QStringLiteral("max");
    CHECK_FALSE(fromJson(foreign, old));
    // the fingerprint depends on the field
    CHECK(buildPlanFingerprint(sum) != buildPlanFingerprint(plan));
}

namespace
{

/// K and M dense, and all eigenpairs (shapes normalized with respect to M, ascending).
struct DensityModes
{
    Eigen::VectorXd lambda;
    Eigen::MatrixXd shapes;
};

DensityModes densityModes(const kp::PlateSystem& s)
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
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> solver(k, m);
    return {solver.eigenvalues(), solver.eigenvectors()};
}

/// Navier, Mindlin, simply supported, grain along x: per (m, n) up to `to` all three branches as (λ, φ(p)²) — φ the value
/// of the shape, normalized with respect to the mass, at the point `p`.
std::vector<std::array<double, 2>> navierAtPoint(const kp::Material& mat, double a, double b, double h, kp::Point2 p, int to)
{
    const kp::Stiffness s = kp::rotated(mat, 0.0);
    const double h3 = h * h * h / 12.0;
    const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d22 = h3 * s.q[3], d66 = h3 * s.q[5];
    const double sx = kp::kShearCorrection * h * s.g[0], sy = kp::kShearCorrection * h * s.g[2];
    std::vector<std::array<double, 2>> out;
    for (int mm = 1; mm <= to; ++mm)
    {
        for (int nn = 1; nn <= to; ++nn)
        {
            const double al = mm * std::numbers::pi / a, be = nn * std::numbers::pi / b;
            Eigen::Matrix3d k, m = Eigen::Matrix3d::Zero();
            k << sx * al * al + sy * be * be, -sx * al, -sy * be,  //
                -sx * al, d11 * al * al + d66 * be * be + sx, (d12 + d66) * al * be,  //
                -sy * be, (d12 + d66) * al * be, d66 * al * al + d22 * be * be + sy;
            m(0, 0) = s.rho * h;
            m(1, 1) = m(2, 2) = s.rho * h3;
            Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::Matrix3d> l(k, m);
            const double place = std::sin(al * p.x) * std::sin(be * p.y);
            // vᵀ M v = 1 per area; integrated over the plate sin² · sin² = a b / 4
            for (int branch = 0; branch < 3; ++branch)
                out.push_back({l.eigenvalues()(branch), l.eigenvectors()(0, branch) * l.eigenvectors()(0, branch) * place * place * 4.0 / (a * b)});
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

/// The eigenvalues λ with a spring `stiffness` at the point: the zeros of 1 + k Σ φ_r² / (λ_r − λ), one each
/// between two poles; the first `howMany`.
std::vector<double> withSpringFromSeries(const std::vector<std::array<double, 2>>& series, double stiffness, int howMany)
{
    const auto g = [&](double lambda) {
        double sum = 0.0;
        for (const auto& [l, phi2] : series) sum += phi2 / (l - lambda);
        return 1.0 + stiffness * sum;
    };
    std::vector<double> out;
    for (int r = 0; r < howMany; ++r)
    {
        double bottom = series[static_cast<std::size_t>(r)][0], top = series[static_cast<std::size_t>(r) + 1][0];
        const double span = top - bottom;
        bottom += 1e-12 * span;
        top -= 1e-12 * span;
        for (int step = 0; step < 200; ++step)
        {
            const double center = 0.5 * (bottom + top);
            (g(center) < 0.0 ? bottom : top) = center;  // g rises from −∞ to +∞ between two poles
        }
        out.push_back(0.5 * (bottom + top));
    }
    return out;
}

}  // namespace

TEST_CASE("Loop body KQ46 point springs")
{
    const double a = 0.5, b = 0.4, h = 0.003;
    const kp::Material mat = spruce();
    const kp::Point2 place{0.37 * a, 0.41 * b};  // not a node of a mode, not a node of the mesh
    const auto stiffness = [&](kp::Point2) {
        kp::Stiffness s = kp::rotated(mat, 0.0);
        s.h = h;
        s.material = 0;
        return s;
    };
    const kp::LagrangeTriangle element(3);
    const auto hz = [](double lambda) { return std::sqrt(std::max(0.0, lambda)) / (2.0 * std::numbers::pi); };

    // --- against the series after Navier: simply supported plate, one spring at the point ---------------------
    const auto series = navierAtPoint(mat, a, b, h, place, 40);
    const double f1 = hz(series[0][0]);
    // a spring that raises the first mode clearly: k φ₁² ≈ 0.5 λ₁
    const double spring = 0.5 * series[0][0] / series[0][1];
    const auto target = withSpringFromSeries(series, spring, 2);
    CHECK(hz(target[0]) > 1.1 * f1);
    // the series hardly depends on its length (the point compliance of the shear-flexible plate grows only slowly)
    const auto expectedShort = withSpringFromSeries(navierAtPoint(mat, a, b, h, place, 20), spring, 2);
    CHECK(expectedShort[0] == doctest::Approx(target[0]).epsilon(0.005));

    const kp::Mesh mesh = rectangleMesh(a, b, 0.07);  // coarse: the dense eigenvalue problems stay small
    REQUIRE(mesh.errorText.empty());
    const kp::PlateSystem without = kp::buildSystem(mesh, element, stiffness, kp::SupportType::HingedAxisParallel);
    REQUIRE(without.errorText.empty());
    kp::PlateSystem with = without;
    kp::setPointSprings(with, element, {{place, spring, 0.0, "test"}});
    const DensityModes mo = densityModes(without), mm = densityModes(with);
    MESSAGE("KQ46: f1 without spring " << hz(mo.lambda(0)) << " Hz (Navier " << f1 << "), with spring " << hz(mm.lambda(0)) << " / "
                                   << hz(mm.lambda(1)) << " Hz, series " << hz(target[0]) << " / " << hz(target[1]) << " Hz");
    CHECK(hz(mo.lambda(0)) == doctest::Approx(f1).epsilon(0.01));
    CHECK(hz(mm.lambda(0)) == doctest::Approx(hz(target[0])).epsilon(0.01));
    CHECK(hz(mm.lambda(1)) == doctest::Approx(hz(target[1])).epsilon(0.01));
    // M stays, K grows only by the spring: the trace of K rises by k Σ N²
    const kp::Sampling from = kp::sampling(without, element, place);
    REQUIRE(from.inMesh);
    double n2 = 0.0;
    for (const double gw : from.weights) n2 += gw * gw;
    double traceWithout = 0.0, traceWith = 0.0;
    for (int i = 0; i < without.k.n; ++i)
    {
        traceWithout += without.k.value(i, i);
        traceWith += with.k.value(i, i);
    }
    CHECK(traceWith - traceWithout == doctest::Approx(spring * n2).epsilon(1e-6));
    CHECK(with.m.values == without.m.values);

    // --- against the calculation in modal space (like `harfe_saiten.py`): K = diag(λ) + k φ φᵀ ---------------
    // with all modes of the mesh the same system; with the first 60 close to it
    for (const int count : {static_cast<int>(mo.lambda.size()), 60})
    {
        Eigen::VectorXd phi(count);
        for (int r = 0; r < count; ++r)
        {
            const Eigen::VectorXd column = mo.shapes.col(r);
            phi(r) = kp::valueAt(from, std::vector<double>(column.data(), column.data() + column.size()));
        }
        Eigen::MatrixXd km = spring * phi * phi.transpose();
        for (int r = 0; r < count; ++r) km(r, r) += mo.lambda(r);
        const Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> l(km, Eigen::EigenvaluesOnly);
        CAPTURE(count);
        MESSAGE("KQ46 mode space with " << count << " modes: " << hz(l.eigenvalues()(0)) << " / " << hz(l.eigenvalues()(1)) << " Hz");
        const double limit = count == static_cast<int>(mo.lambda.size()) ? 1e-6 : 0.005;
        CHECK(hz(l.eigenvalues()(0)) == doctest::Approx(hz(mm.lambda(0))).epsilon(limit));
        CHECK(hz(l.eigenvalues()(1)) == doctest::Approx(hz(mm.lambda(1))).epsilon(limit));
    }

    // --- on the finer mesh: the spring becomes only slightly softer ----------------------------------------
    {
        const kp::Mesh fine = rectangleMesh(a, b, 0.045);
        REQUIRE(fine.errorText.empty());
        kp::PlateSystem sf = kp::buildSystem(fine, element, stiffness, kp::SupportType::HingedAxisParallel);
        kp::setPointSprings(sf, element, {{place, spring, 0.0, "test"}});
        const double fineHz = frequencies(sf, 1)[0];
        MESSAGE("KQ46 mesh 7 cm (" << without.k.n << " unknowns) " << hz(mm.lambda(0)) << " Hz, 4.5 cm (" << sf.k.n << ") " << fineHz << " Hz");
        CHECK(fineHz == doctest::Approx(hz(mm.lambda(0))).epsilon(0.005));
    }

    // --- the damping (KQ49 a): the energy in the spring carries its loss factor ----------------
    {
        const kp::DeformationEnergy energy(with, element, stiffness, 1);
        kp::Damping law;
        law.c = 3.0;
        kp::Mode mode;
        mode.frequencyHz = hz(mm.lambda(0));
        const Eigen::VectorXd column = mm.shapes.col(0);
        mode.shape.assign(column.data(), column.data() + column.size());
        const double w = kp::valueAt(from, mode.shape);
        const double share = spring * w * w / mm.lambda(0);  // U_F / U for a shape normalized with respect to M
        CHECK(share > 0.1);
        CHECK(share < 0.6);
        const double etaLaw = law.lossFactor(mode.frequencyHz);

        kp::Evaluation out(with, element, {}, {}, {}, law, &energy, {0.0});
        // without springs in the evaluation: the law as before
        CHECK(out.values(mode).lossFactor == etaLaw);
        CHECK(out.values(mode).springShare == 0.0);
        out.setPointSprings(with, element, {{place, spring, 0.0, "test"}});
        const kp::ModeInBody withoutLoss = out.values(mode);
        CHECK(withoutLoss.springShare == doctest::Approx(share).epsilon(1e-6));
        CHECK(withoutLoss.lossFactor == doctest::Approx((1.0 - share) * etaLaw).epsilon(1e-6));
        REQUIRE(withoutLoss.materialShare.size() == 1);
        CHECK(withoutLoss.materialShare[0] == doctest::Approx(1.0).epsilon(1e-12));  // normalized to the materials
        out.setPointSprings(with, element, {{place, spring, 0.5, "test"}});
        CHECK(out.values(mode).lossFactor == doctest::Approx((1.0 - share) * etaLaw + share * 0.5).epsilon(1e-6));
        // a spring with the loss of the law changes nothing
        out.setPointSprings(with, element, {{place, spring, etaLaw, "test"}});
        CHECK(out.values(mode).lossFactor == doctest::Approx(etaLaw).epsilon(1e-9));
        // without the strain energy: the same share from ½ (2πf)²
        kp::Evaluation simple(with, element, {}, {}, {}, law);
        simple.setPointSprings(with, element, {{place, spring, 0.0, "test"}});
        CHECK(simple.values(mode).springShare == doctest::Approx(share).epsilon(1e-6));
    }

    // --- the build plan: `buildSystem` sets its springs ------------------------------------------------
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {mat};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    REQUIRE(kp::check(plan).empty());
    const kp::PlateSystem planWithout = kp::buildSystem(mesh, element, plan);
    kp::BuildPlan springMounted = plan;
    springMounted.pointSprings = {{place, spring, 0.0, "test"}, {{0.1, 0.1}, 0.25 * spring, 0.01, "test"}, {{0.2, 0.3}, 0.0, 0.0, "off"}};
    REQUIRE(kp::check(springMounted).empty());
    const kp::PlateSystem planWith = kp::buildSystem(mesh, element, springMounted);
    REQUIRE(planWith.errorText.empty());
    // without springs bit for bit the plate as before; `buildSystemWithoutPointSprings` leaves them out
    CHECK(kp::buildSystemWithoutPointSprings(mesh, element, springMounted).k.values == planWithout.k.values);
    kp::PlateSystem byHand = planWithout;
    kp::setPointSprings(byHand, element, springMounted.pointSprings);
    CHECK(planWith.k.values == byHand.k.values);
    CHECK(planWith.m.values == planWithout.m.values);
    CHECK(planWith.mass == planWithout.mass);  // a spring weighs nothing
    CHECK(frequencies(planWith, 1)[0] > 1.05 * frequencies(planWithout, 1)[0]);

    // what `check` rejects
    {
        kp::BuildPlan p = springMounted;
        p.pointSprings[0].stiffness = -1.0;
        CHECK_FALSE(kp::check(p).empty());
        p = springMounted;
        p.pointSprings[0].lossFactor = -0.1;
        CHECK_FALSE(kp::check(p).empty());
        p = springMounted;
        p.pointSprings[0].place = {a + 0.1, 0.1};
        CHECK_FALSE(kp::check(p).empty());
        p = springMounted;
        p.plate.holes = {{{0.16, 0.14}, {0.21, 0.14}, {0.21, 0.19}, {0.16, 0.19}}};  // around the first spring
        CHECK_FALSE(kp::check(p).empty());
    }

    // the file: `pointSprings` always written (version 9), round trip; version 8 without the field
    CHECK(kp::kBuildPlanVersion >= 9);
    REQUIRE(asJson(plan).contains(QStringLiteral("pointSprings")));
    CHECK(asJson(plan).value(QStringLiteral("pointSprings")).toArray().isEmpty());
    const QJsonObject json = asJson(springMounted);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonArray list = json.value(QStringLiteral("pointSprings")).toArray();
    REQUIRE(list.size() == 3);
    for (const char* field : {"x", "y", "stiffness", "lossFactor", "source"}) CHECK(list.at(1).toObject().contains(QLatin1String(field)));
    CHECK(list.at(1).toObject().value(QStringLiteral("lossFactor")).toDouble() == 0.01);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == springMounted);
    QJsonObject acht = json;
    acht.remove(QStringLiteral("pointSprings"));
    acht[QStringLiteral("version")] = 8;
    kp::BuildPlan old;
    REQUIRE(fromJson(acht, old));
    CHECK(old.pointSprings.empty());
    CHECK(old == plan);
    // the fingerprint depends on the springs
    CHECK(buildPlanFingerprint(springMounted) != buildPlanFingerprint(plan));
}
