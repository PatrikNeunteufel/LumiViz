/**
 ****************************************************************************************
 * @file   test_LoopKoerperPlatte.cpp
 * @brief  Loop, Stufe 31c-3: die Platte des Instrumentkoerpers — Reissner-Mindlin,
 *         orthotrop, Lagrange-Dreiecke der Ordnung k (docs/audio/Spielweisen_Konzept.md §4.1,
 *         Entscheide Patrik S147: BM1 a, EL1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung. Die Frequenzen der Pruefplatten rechnet hier
 * der dichte Loeser von Eigen — nur im Test, als Werkzeug; der Eigenloeser der Bibliothek
 * kommt mit 31c-4.
 *
 * - Ansatzfunktionen: Zerlegung der Eins, Kronecker an den Knoten, k = 1 … 4.
 * - Integration auf dem Dreieck: Monome genau bis zum Grad 2n − 2.
 * - Werkstoff gedreht: 0°, 90°, isotrop unveraendert.
 * - Navier: frei aufliegende orthotrope Rechteckplatte nach Mindlin, die ersten sechs Moden;
 *   Konvergenz mit k; eine duenne Pruefplatte (Locking, EL1 a: Kipppunkt bei rund 1 %).
 * - Gedreht: dieselbe Platte und dieselbe Faser um 30° gedreht gibt dieselben Frequenzen.
 * - Der Steinway D (grob, bis 1 kHz): K und M lassen sich bauen, die Masse stimmt mit dem
 *   Bauplan. `LUMIVIZ_PLATTE_MESSUNG=1` baut ihn bis 5 kHz mit k = 3 und meldet Groesse und Zeit.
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

/// Navier, Mindlin, frei aufliegend, Faser laengs x: die kleinste Frequenz je (m, n), sortiert.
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
        // Kronecker an den Knoten
        for (std::size_t j = 0; j < placement.size(); ++j)
        {
            e.basis(placement[j][0], placement[j][1], n, dxi, deta);
            for (std::size_t i = 0; i < n.size(); ++i) CHECK(n[i] == doctest::Approx(i == j ? 1.0 : 0.0).epsilon(1e-12));
        }
        // Zerlegung der Eins an einem Punkt im Inneren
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
    // ∫_Dreieck x^a y^b = a! b! / (a + b + 2)!
    const auto fak = [](int z) {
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
                CHECK_MESSAGE(s == doctest::Approx(fak(a) * fak(b) / fak(a + b + 2)).epsilon(1e-12), "n ", n, " x^", a, " y^", b);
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
    // um 90° gedreht: die Achsen tauschen
    const kp::Stiffness s90 = kp::rotated(m, 90.0);
    CHECK(s90.q[0] == doctest::Approx(s0.q[3]));
    CHECK(s90.q[3] == doctest::Approx(s0.q[0]));
    CHECK(s90.q[1] == doctest::Approx(s0.q[1]));
    CHECK(s90.g[0] == doctest::Approx(m.gyz));
    CHECK(s90.g[2] == doctest::Approx(m.gxz));
    CHECK(std::abs(s90.q[2]) < 1e-3 * s0.q[0]);
    // isotrop: jede Drehung gleich
    kp::Material glass;
    glass.art = kp::MaterialArt::Isotropic;
    glass.density = 2500.0;
    glass.ex = 70.0e9;
    glass.nuxy = 0.22;
    const kp::Stiffness g0 = kp::rotated(glass, 0.0), g37 = kp::rotated(glass, 37.0);
    for (int i = 0; i < 6; ++i) CHECK(g37.q[i] == doctest::Approx(g0.q[i]).epsilon(1e-9).scale(g0.q[0]));
    CHECK(g0.q[5] == doctest::Approx(70.0e9 / (2.0 * 1.22)));
}

/// Eine frei aufliegende Pruefplatte a × b, Dicke h, die ersten `moden` Moden; das Netz nach der
/// Regel von MAESSTRO Gl. 1 (Kante = ein Viertel der Biegewelle quer zur Faser bei der hoechsten
/// dieser Moden). Zurueck je Ordnung k = 1 … 3 der groesste Fehler gegen Navier.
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
    // 8 mm Fichte, die ersten vier Moden: der Fehler faellt mit der Ordnung, k = 3 trifft auf 0,5 %
    const auto errorText = testPlate(0.3, 0.2, 0.008, 4);
    CHECK(errorText[1] < errorText[0]);
    CHECK(errorText[2] < errorText[1]);
    CHECK(errorText[2] < 0.005);
}

TEST_CASE("Loop Koerper 31c-3 Locking")
{
    // EL1 a: an einer duennen Pruefplatte darf k = 3 nicht mehr als rund 1 % zu hoch liegen
    for (const double h : {0.002, 0.001})
    {
        CAPTURE(h);
        const auto errorText = testPlate(0.2, 0.15, h, 3);
        CHECK(errorText[2] < 0.01);
    }
}

TEST_CASE("Loop body 31c-3 rotation")
{
    // dieselbe eingespannte Platte, Netz und Faser um 30° gedreht: dieselben Frequenzen
    const kp::Mesh mesh = rectangleMesh(0.5, 0.3, 0.1);
    REQUIRE(mesh.errorText.empty());
    kp::Mesh rotated = mesh;
    const double w = 30.0 * std::numbers::pi / 180.0;
    for (auto& p : rotated.nodes) p = {p.x * std::cos(w) - p.y * std::sin(w), p.x * std::sin(w) + p.y * std::cos(w)};
    const auto f0 = frequencies(uniformPlate(mesh, 2, 0.008, 0.0, kp::SupportType::Clamped), 8);
    const auto f30 = frequencies(uniformPlate(rotated, 2, 0.008, 30.0, kp::SupportType::Clamped), 8);
    for (std::size_t i = 0; i < f0.size(); ++i) CHECK(f30[i] == doctest::Approx(f0[i]).epsilon(1e-8));
    // und mit anders gedrehter Faser nicht
    const auto f60 = frequencies(uniformPlate(mesh, 2, 0.008, 60.0, kp::SupportType::Clamped), 8);
    CHECK(std::abs(f60[0] / f0[0] - 1.0) > 0.01);
}

namespace
{

/// Lévy, Kirchhoff, orthotrop (Faser laengs x): Rechteck a × b, alle Raender in w gehalten, an x = 0 und x = a
/// eine Drehfeder kd (N) gegen die Neigung quer zum Rand, die Raender y = 0 und y = b gelenkig. Die tiefste
/// Mode (symmetrisch in x, eine Halbwelle in y): W = A cosh αx + C cos βx um die Mitte, am Rand W = 0 und
/// D11 W'' = −kd W'. Gesucht ist β zwischen gelenkig (π / a) und 2π / a.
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

/// Lévy: Platte a × b, an x = 0 und an beiden y-Raendern gelenkig, die Kante x = a frei (KQ20 a). Erste Mode
/// (eine Halbwelle in y): W = A sinh αx + B sin βx; an x = a kein Moment und keine Ersatzquerkraft.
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
    const double start = d22 * k2 * k2 / m;  // der Streifen laengs y: darueber liegt die Mode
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
    // Gauss auf der Strecke: Gewichte 1, Monome genau bis zum Grad 2n − 1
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

    // ohne Feder und mit Feder 0: der gestuetzte Rand, unveraendert
    const double supported = frequencies(plate(mesh, 0.0, kp::SupportType::Supported, {}), 1)[0];
    CHECK(frequencies(plate(mesh, 0.0, kp::SupportType::Supported, atXEdges(0.0)), 1)[0] == supported);
    CHECK(supported == doctest::Approx(levyWithTorsionSpring(mat, a, b, h, 0.0)).epsilon(0.01));
    // am eingespannten Rand wirkt sie nicht (die Drehungen sind dort gehalten)
    const double clamped = frequencies(plate(mesh, 0.0, kp::SupportType::Clamped, {}), 1)[0];
    CHECK(frequencies(plate(mesh, 0.0, kp::SupportType::Clamped, [](kp::Point2) { return 1.0e4; }), 1)[0] == clamped);

    // gegen Lévy: zwei Federn zwischen gelenkig und eingespannt, und die Frequenz steigt mit der Feder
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
    // eine sehr harte Feder am ganzen Rand naehert sich dem eingespannten Rand
    const double hard = frequencies(plate(mesh, 0.0, kp::SupportType::Supported, [&](kp::Point2) { return 1.0e6 * d11 / a; }), 1)[0];
    CHECK(hard == doctest::Approx(clamped).epsilon(0.01));
    CHECK(hard <= clamped * (1.0 + 1e-9));

    // die Feder haengt an der Randnormalen: Netz und Faser um 30° gedreht geben dieselben Frequenzen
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

    // die Vorgabe: eingespannt, wie bis Fassung 5
    CHECK_FALSE(plan.rim.isElastic());
    const double clamped = frequencies(kp::buildSystem(mesh, element, stiffness, kp::SupportType::Clamped), 1)[0];
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] == clamped);
    // elastisch ohne Feder: gestuetzt; mit Feder: derselbe Wert am ganzen Rand
    plan.rim.support = kp::Rim::Support::Elastic;
    const double supported = frequencies(kp::buildSystem(mesh, element, stiffness, kp::SupportType::Supported), 1)[0];
    CHECK(frequencies(kp::buildSystem(mesh, element, plan), 1)[0] == supported);
    plan.rim.torsionSpring = 40.0;
    plan.rim.source = "Test";
    const double withSpring = frequencies(kp::buildSystem(mesh, element, plan), 1)[0];
    CHECK(withSpring == frequencies(kp::buildSystem(mesh, element, stiffness, kp::SupportType::Supported, [](kp::Point2) { return 40.0; }), 1)[0]);
    CHECK(withSpring > supported * 1.05);
    CHECK(withSpring < clamped * 0.95);

    // die Datei: `rim` immer geschrieben (Fassung 6), Hin- und Rueckweg; Fassung 5 ohne den Block: eingespannt
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject r = json.value(QStringLiteral("rim")).toObject();
    for (const char* field : {"support", "rotationalStiffness", "source"}) CHECK_MESSAGE(r.contains(QLatin1String(field)), field);
    CHECK(r.value(QStringLiteral("support")).toString() == QStringLiteral("elastic"));
    CHECK(r.value(QStringLiteral("rotationalStiffness")).toDouble() == 40.0);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    CHECK(alsJson(kp::BuildPlan{}).value(QStringLiteral("rim")).toObject().value(QStringLiteral("support")).toString() ==
          QStringLiteral("clamped"));
    QJsonObject five = json;
    five.remove(QStringLiteral("rim"));
    five[QStringLiteral("version")] = 5;
    kp::BuildPlan old;
    REQUIRE(fromJson(five, old));
    CHECK(old.rim == kp::Rim{});
    // ein unbekannter Halt wird nicht geraten
    QJsonObject foreign = json;
    QJsonObject rForeign = r;
    rForeign[QStringLiteral("support")] = QStringLiteral("hinged");
    foreign[QStringLiteral("rim")] = rForeign;
    CHECK_FALSE(fromJson(foreign, old));
    // der Abdruck haengt am Rand
    kp::BuildPlan harder = plan;
    harder.rim.torsionSpring = 41.0;
    CHECK(buildPlanFingerprint(harder) != buildPlanFingerprint(plan));

    // die Pruefung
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

    // ein Abschnitt, der keine Kante trifft: nichts aendert sich
    CHECK(frequencies(plate(kp::SupportType::Supported, [](kp::Point2) -> std::optional<kp::RimSprings> { return std::nullopt; }), 1)[0] ==
          supported);
    // die Kante x = a frei: gegen Lévy auf 1 %
    const double free = frequencies(plate(kp::SupportType::Supported, edgeRight(0.0, 0.0)), 1)[0];
    CHECK(free == doctest::Approx(levyOneEdgeFree(mat, a, b, h)).epsilon(0.01));
    CHECK(free < supported * 0.8);
    // die Frequenz steigt mit der Wegfeder; eine sehr harte naehert sich dem gestuetzten Rand von unten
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
    // harte Weg- und Drehfeder am Abschnitt eines eingespannten Rands: der eingespannte Rand
    const double hardBoth = frequencies(plate(kp::SupportType::Clamped, edgeRight(1.0e12, 1.0e6 * d11 / a)), 1)[0];
    CHECK(hardBoth == doctest::Approx(clamped).epsilon(0.01));
    CHECK(hardBoth <= clamped * (1.0 + 1e-9));
    // die Drehfeder des Abschnitts wirkt: mit harter Wegfeder wie die Drehfeder an dieser Kante (KQ18 a)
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

    // im Bauplan: die Kante 1 des Umrisses ((a,0) → (a,b)) als Abschnitt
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

    // die Datei: `rim.sections` immer geschrieben (Fassung 7), Hin- und Rueckweg; Fassung 6 ohne die Liste
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    CHECK(kp::kBuildPlanVersion >= 7);
    const QJsonObject r = json.value(QStringLiteral("rim")).toObject();
    REQUIRE(r.value(QStringLiteral("sections")).toArray().size() == 1);
    const QJsonObject ab = r.value(QStringLiteral("sections")).toArray().at(0).toObject();
    for (const char* field : {"name", "edges", "translationalStiffness", "rotationalStiffness", "source"})
        CHECK_MESSAGE(ab.contains(QLatin1String(field)), field);
    CHECK(ab.value(QStringLiteral("translationalStiffness")).toDouble() == 1.0e4);
    kp::BuildPlan back;
    REQUIRE(fromJson(json, back));
    CHECK(back == plan);
    CHECK(alsJson(kp::BuildPlan{}).value(QStringLiteral("rim")).toObject().contains(QStringLiteral("sections")));
    QJsonObject six = json;
    QJsonObject rSix = r;
    rSix.remove(QStringLiteral("sections"));
    six[QStringLiteral("rim")] = rSix;
    six[QStringLiteral("version")] = 6;
    kp::BuildPlan old;
    REQUIRE(fromJson(six, old));
    CHECK(old.rim.sections.empty());
    CHECK(old.rim.isElastic());
    // ein Abschnitt ohne zwei Kanten wird nicht geraten
    QJsonObject broken = json;
    QJsonObject rBroken = r;
    QJsonObject abBroken = ab;
    QJsonArray one;
    one.append(1);
    abBroken[QStringLiteral("edges")] = one;
    QJsonArray list;
    list.append(abBroken);
    rBroken[QStringLiteral("sections")] = list;
    broken[QStringLiteral("rim")] = rBroken;
    CHECK_FALSE(fromJson(broken, old));
    // der Abdruck haengt an den Abschnitten
    kp::BuildPlan softer = plan;
    softer.rim.sections[0].translationSpring = 0.9e4;
    CHECK(buildPlanFingerprint(softer) != buildPlanFingerprint(plan));

    // die Pruefung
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
    const bool measurement = qEnvironmentVariableIntValue("LUMIVIZ_PLATTE_MESSUNG") == 1;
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
    // die Masse der Platte nach den Zonen gegen die des Bauplans (Platte, Rippen, Steg je fuer sich):
    // unter dem Steg rechnet die Zone Buche statt Fichte fuer die Plattendicke — wenige Prozent
    CHECK(s.mass == doctest::Approx(kp::mass(plan)).epsilon(0.03));
    // Diagonalen positiv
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
    // Deckleiste (Steg, 5 mm hoch, 20 mm breit) und Zugleiste (Rippe, 20 mm hoch, 40 mm breit) auf derselben Linie
    const std::vector<kp::Point2> line = {{0.15, 0.05}, {0.15, 0.35}};
    plan.bridges = {{"cover bar", "beech", line, {0.005, 0.005}, {0.02, 0.02}}};
    plan.ribs = {{"straining bar", "beech", line, {0.02, 0.02}, {0.04, 0.04}}};
    REQUIRE(kp::check(plan).empty());
    const kp::Point2 center{0.15, 0.2}, beside{0.165, 0.2}, free{0.05, 0.2};

    // die Vorgabe: nur die erste zaehlt (der Steg geht vor) — wie bis Fassung 7
    CHECK(plan.ribStacking == kp::RibStacking::OnlyFirst);
    CHECK(kp::stiffnessAt(plan, center).h == doctest::Approx(h + 0.005).epsilon(1e-12));
    CHECK(kp::stiffnessAt(plan, beside).h == doctest::Approx(h + 0.02).epsilon(1e-12));
    CHECK(kp::stiffnessAt(plan, free).h == h);
    CHECK(kp::stiffnessAt(plan, center).material == 1);

    // addieren: die Hoehen zaehlen zusammen, Werkstoff und Richtung der ersten; daneben und frei wie vorher
    kp::BuildPlan sum = plan;
    sum.ribStacking = kp::RibStacking::Add;
    CHECK(kp::stiffnessAt(sum, center).h == doctest::Approx(h + 0.025).epsilon(1e-12));
    CHECK(kp::stiffnessAt(sum, center).material == 1);
    CHECK(kp::stiffnessAt(sum, center).q == kp::stiffnessAt(plan, center).q);
    CHECK(kp::stiffnessAt(sum, beside).h == kp::stiffnessAt(plan, beside).h);
    CHECK(kp::stiffnessAt(sum, free).h == h);
    // ohne Ueberdeckung aendert das Feld nichts
    kp::BuildPlan single = plan;
    single.ribs.clear();
    kp::BuildPlan singleSum = single;
    singleSum.ribStacking = kp::RibStacking::Add;
    for (const kp::Point2 p : {center, beside, free}) CHECK(kp::stiffnessAt(singleSum, p).h == kp::stiffnessAt(single, p).h);

    // die Rechnung: mit „addieren“ dieselbe Platte wie ein Bauplan, dessen Deckleiste die Summe traegt
    // (so die Probe der S205); schwerer und steifer als mit „nur die erste“
    const kp::Mesh mesh = rectangleMesh(a, b, 0.04);  // grob: die dichte Eigenwertaufgabe bleibt klein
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

    // die Meldung: was liegt uebereinander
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
    // eine dritte Leiste unter den beiden zaehlt gegen die erste, nicht gegen die zweite
    kp::BuildPlan three = plan;
    three.ribs.push_back({"third", "beech", line, {0.01, 0.01}, {0.01, 0.01}});
    const auto pairsThree = kp::overlays(three);
    REQUIRE(pairsThree.size() == 2);
    CHECK(pairsThree[1].top == "cover bar");
    CHECK(pairsThree[1].bottom == "third");
    three.ribStacking = kp::RibStacking::Add;
    CHECK(kp::stiffnessAt(three, center).h == doctest::Approx(h + 0.035).epsilon(1e-12));

    // die Datei: `barOverlap` immer geschrieben (Fassung 8), Hin- und Rueckweg; Fassung 7 ohne das Feld
    CHECK(kp::kBuildPlanVersion >= 8);
    CHECK(alsJson(plan).value(QStringLiteral("barOverlap")).toString() == QStringLiteral("first"));
    const QJsonObject json = alsJson(sum);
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
    // eine unbekannte Art wird nicht geraten
    QJsonObject foreign = json;
    foreign[QStringLiteral("barOverlap")] = QStringLiteral("max");
    CHECK_FALSE(fromJson(foreign, old));
    // der Abdruck haengt am Feld
    CHECK(buildPlanFingerprint(sum) != buildPlanFingerprint(plan));
}

namespace
{

/// K und M dicht, und alle Eigenpaare (Formen bezueglich M normiert, aufsteigend).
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

/// Navier, Mindlin, frei aufliegend, Faser laengs x: je (m, n) bis `bis` alle drei Aeste als (λ, φ(p)²) — φ der Wert
/// der bezueglich der Masse normierten Form am Punkt `p`.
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
            // vᵀ M v = 1 je Flaeche; ueber die Platte integriert sin² · sin² = a b / 4
            for (int ast = 0; ast < 3; ++ast)
                out.push_back({l.eigenvalues()(ast), l.eigenvectors()(0, ast) * l.eigenvectors()(0, ast) * place * place * 4.0 / (a * b)});
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

/// Die Eigenwerte λ mit einer Feder `steife` am Punkt: die Nullstellen von 1 + k Σ φ_r² / (λ_r − λ), je eine
/// zwischen zwei Polen; die ersten `wieviele`.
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
            (g(center) < 0.0 ? bottom : top) = center;  // g steigt von −∞ nach +∞ zwischen zwei Polen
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
    const kp::Point2 place{0.37 * a, 0.41 * b};  // kein Knoten einer Mode, kein Knoten des Netzes
    const auto stiffness = [&](kp::Point2) {
        kp::Stiffness s = kp::rotated(mat, 0.0);
        s.h = h;
        s.material = 0;
        return s;
    };
    const kp::LagrangeTriangle element(3);
    const auto hz = [](double lambda) { return std::sqrt(std::max(0.0, lambda)) / (2.0 * std::numbers::pi); };

    // --- gegen die Reihe nach Navier: frei aufliegende Platte, eine Feder am Punkt ---------------------
    const auto series = navierAtPoint(mat, a, b, h, place, 40);
    const double f1 = hz(series[0][0]);
    // eine Feder, die die erste Mode deutlich hebt: k φ₁² ≈ 0,5 λ₁
    const double spring = 0.5 * series[0][0] / series[0][1];
    const auto target = withSpringFromSeries(series, spring, 2);
    CHECK(hz(target[0]) > 1.1 * f1);
    // die Reihe haengt kaum an ihrer Laenge (die Punktnachgiebigkeit der schubweichen Platte waechst nur langsam)
    const auto expectedShort = withSpringFromSeries(navierAtPoint(mat, a, b, h, place, 20), spring, 2);
    CHECK(expectedShort[0] == doctest::Approx(target[0]).epsilon(0.005));

    const kp::Mesh mesh = rectangleMesh(a, b, 0.07);  // grob: die dichten Eigenwertaufgaben bleiben klein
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
    // M bleibt, K waechst nur um die Feder: die Spur von K steigt um k Σ N²
    const kp::Sampling ab = kp::sampling(without, element, place);
    REQUIRE(ab.inMesh);
    double n2 = 0.0;
    for (const double gw : ab.weights) n2 += gw * gw;
    double traceWithout = 0.0, traceWith = 0.0;
    for (int i = 0; i < without.k.n; ++i)
    {
        traceWithout += without.k.value(i, i);
        traceWith += with.k.value(i, i);
    }
    CHECK(traceWith - traceWithout == doctest::Approx(spring * n2).epsilon(1e-6));
    CHECK(with.m.values == without.m.values);

    // --- gegen die Rechnung im Modenraum (wie `harfe_saiten.py`): K = diag(λ) + k φ φᵀ ---------------
    // mit allen Moden des Netzes dasselbe System; mit den ersten 60 nahe daran
    for (const int count : {static_cast<int>(mo.lambda.size()), 60})
    {
        Eigen::VectorXd phi(count);
        for (int r = 0; r < count; ++r)
        {
            const Eigen::VectorXd column = mo.shapes.col(r);
            phi(r) = kp::valueAt(ab, std::vector<double>(column.data(), column.data() + column.size()));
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

    // --- am feineren Netz: die Feder wird nur wenig weicher ----------------------------------------
    {
        const kp::Mesh fine = rectangleMesh(a, b, 0.045);
        REQUIRE(fine.errorText.empty());
        kp::PlateSystem sf = kp::buildSystem(fine, element, stiffness, kp::SupportType::HingedAxisParallel);
        kp::setPointSprings(sf, element, {{place, spring, 0.0, "test"}});
        const double fineHz = frequencies(sf, 1)[0];
        MESSAGE("KQ46 mesh 7 cm (" << without.k.n << " unknowns) " << hz(mm.lambda(0)) << " Hz, 4.5 cm (" << sf.k.n << ") " << fineHz << " Hz");
        CHECK(fineHz == doctest::Approx(hz(mm.lambda(0))).epsilon(0.005));
    }

    // --- die Daempfung (KQ49 a): die Energie in der Feder traegt deren Verlustfaktor ----------------
    {
        const kp::DeformationEnergy energy(with, element, stiffness, 1);
        kp::Damping law;
        law.c = 3.0;
        kp::Mode mode;
        mode.frequencyHz = hz(mm.lambda(0));
        const Eigen::VectorXd column = mm.shapes.col(0);
        mode.form.assign(column.data(), column.data() + column.size());
        const double w = kp::valueAt(ab, mode.form);
        const double share = spring * w * w / mm.lambda(0);  // U_F / U bei einer bezueglich M normierten Form
        CHECK(share > 0.1);
        CHECK(share < 0.6);
        const double etaLaw = law.lossFactor(mode.frequencyHz);

        kp::Evaluation out(with, element, {}, {}, {}, law, &energy, {0.0});
        // ohne Federn in der Auswertung: wie bisher das Gesetz
        CHECK(out.values(mode).lossFactor == etaLaw);
        CHECK(out.values(mode).springShare == 0.0);
        out.setPointSprings(with, element, {{place, spring, 0.0, "test"}});
        const kp::ModeInBody withoutLoss = out.values(mode);
        CHECK(withoutLoss.springShare == doctest::Approx(share).epsilon(1e-6));
        CHECK(withoutLoss.lossFactor == doctest::Approx((1.0 - share) * etaLaw).epsilon(1e-6));
        REQUIRE(withoutLoss.materialShare.size() == 1);
        CHECK(withoutLoss.materialShare[0] == doctest::Approx(1.0).epsilon(1e-12));  // auf die Werkstoffe normiert
        out.setPointSprings(with, element, {{place, spring, 0.5, "test"}});
        CHECK(out.values(mode).lossFactor == doctest::Approx((1.0 - share) * etaLaw + share * 0.5).epsilon(1e-6));
        // eine Feder mit dem Verlust des Gesetzes aendert nichts
        out.setPointSprings(with, element, {{place, spring, etaLaw, "test"}});
        CHECK(out.values(mode).lossFactor == doctest::Approx(etaLaw).epsilon(1e-9));
        // ohne die Verformungsenergie: derselbe Anteil aus ½ (2πf)²
        kp::Evaluation simple(with, element, {}, {}, {}, law);
        simple.setPointSprings(with, element, {{place, spring, 0.0, "test"}});
        CHECK(simple.values(mode).springShare == doctest::Approx(share).epsilon(1e-6));
    }

    // --- der Bauplan: `baueSystem` setzt seine Federn ------------------------------------------------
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
    // ohne Federn Bit fuer Bit die Platte wie bisher; `baueSystemOhnePunktfedern` laesst sie weg
    CHECK(kp::buildSystemWithoutPointSprings(mesh, element, springMounted).k.values == planWithout.k.values);
    kp::PlateSystem byHand = planWithout;
    kp::setPointSprings(byHand, element, springMounted.pointSprings);
    CHECK(planWith.k.values == byHand.k.values);
    CHECK(planWith.m.values == planWithout.m.values);
    CHECK(planWith.mass == planWithout.mass);  // eine Feder wiegt nichts
    CHECK(frequencies(planWith, 1)[0] > 1.05 * frequencies(planWithout, 1)[0]);

    // was `pruefe` abweist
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
        p.plate.holes = {{{0.16, 0.14}, {0.21, 0.14}, {0.21, 0.19}, {0.16, 0.19}}};  // um die erste Feder
        CHECK_FALSE(kp::check(p).empty());
    }

    // die Datei: `pointSprings` immer geschrieben (Fassung 9), Hin- und Rueckweg; Fassung 8 ohne das Feld
    CHECK(kp::kBuildPlanVersion >= 9);
    REQUIRE(alsJson(plan).contains(QStringLiteral("pointSprings")));
    CHECK(alsJson(plan).value(QStringLiteral("pointSprings")).toArray().isEmpty());
    const QJsonObject json = alsJson(springMounted);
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
    // der Abdruck haengt an den Federn
    CHECK(buildPlanFingerprint(springMounted) != buildPlanFingerprint(plan));
}
