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

kp::Material fichte()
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

kp::Mesh rechteckNetz(double a, double b, double kante)
{
    kp::MeshJob auftrag;
    auftrag.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    auftrag.edge = kante;
    return kp::MeshProviderCdt().createMesh(auftrag);
}

/// Die kleinsten Eigenfrequenzen in Hz (dicht; nur fuer kleine Systeme).
std::vector<double> frequenzen(const kp::PlateSystem& s, int wieviele)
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
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> loeser(k, m, Eigen::EigenvaluesOnly);
    std::vector<double> f;
    for (int i = 0; i < std::min(wieviele, n); ++i) f.push_back(std::sqrt(std::max(0.0, loeser.eigenvalues()(i))) / (2.0 * std::numbers::pi));
    return f;
}

/// Navier, Mindlin, frei aufliegend, Faser laengs x: die kleinste Frequenz je (m, n), sortiert.
std::vector<double> navier(const kp::Material& mat, double a, double b, double h, int wieviele)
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
    f.resize(static_cast<std::size_t>(wieviele));
    return f;
}

double groessterFehler(const std::vector<double>& fe, const std::vector<double>& soll)
{
    double e = 0.0;
    for (std::size_t i = 0; i < soll.size(); ++i) e = std::max(e, std::abs(fe[i] / soll[i] - 1.0));
    return e;
}

kp::PlateSystem gleichePlatte(const kp::Mesh& netz, int k, double h, double faserGrad, kp::SupportType auflager)
{
    const kp::Material mat = fichte();
    return kp::buildSystem(netz, kp::LagrangeTriangle(k),
                          [&](kp::Point2) {
                              kp::Stiffness s = kp::rotated(mat, faserGrad);
                              s.h = h;
                              return s;
                          },
                          auflager);
}

}  // namespace

TEST_CASE("Loop Koerper 31c-3 Ansatz")
{
    for (int k = 1; k <= 4; ++k)
    {
        CAPTURE(k);
        const kp::LagrangeTriangle e(k);
        const auto lage = e.placement();
        REQUIRE(static_cast<int>(lage.size()) == e.nodes());
        CHECK(e.nodes() == (k + 1) * (k + 2) / 2);
        std::vector<double> n, dxi, deta;
        // Kronecker an den Knoten
        for (std::size_t j = 0; j < lage.size(); ++j)
        {
            e.basis(lage[j][0], lage[j][1], n, dxi, deta);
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

TEST_CASE("Loop Koerper 31c-3 Integration")
{
    // ∫_Dreieck x^a y^b = a! b! / (a + b + 2)!
    const auto fak = [](int z) {
        double f = 1.0;
        for (int i = 2; i <= z; ++i) f *= i;
        return f;
    };
    for (int n = 1; n <= 6; ++n)
    {
        const auto punkte = kp::trianglePoints(n);
        for (int a = 0; a <= 2 * n - 2; ++a)
        {
            for (int b = 0; a + b <= 2 * n - 2; ++b)
            {
                double s = 0.0;
                for (const auto& [x, y, w] : punkte) s += w * std::pow(x, a) * std::pow(y, b);
                CHECK_MESSAGE(s == doctest::Approx(fak(a) * fak(b) / fak(a + b + 2)).epsilon(1e-12), "n ", n, " x^", a, " y^", b);
            }
        }
    }
}

TEST_CASE("Loop Koerper 31c-3 Werkstoff")
{
    const kp::Material m = fichte();
    const double nu21 = m.nuxy * m.ey / m.ex, nenner = 1.0 - m.nuxy * nu21;
    const kp::Stiffness s0 = kp::rotated(m, 0.0);
    CHECK(s0.q[0] == doctest::Approx(m.ex / nenner));
    CHECK(s0.q[3] == doctest::Approx(m.ey / nenner));
    CHECK(s0.q[1] == doctest::Approx(m.nuxy * m.ey / nenner));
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
    kp::Material glas;
    glas.art = kp::MaterialArt::Isotropic;
    glas.density = 2500.0;
    glas.ex = 70.0e9;
    glas.nuxy = 0.22;
    const kp::Stiffness g0 = kp::rotated(glas, 0.0), g37 = kp::rotated(glas, 37.0);
    for (int i = 0; i < 6; ++i) CHECK(g37.q[i] == doctest::Approx(g0.q[i]).epsilon(1e-9).scale(g0.q[0]));
    CHECK(g0.q[5] == doctest::Approx(70.0e9 / (2.0 * 1.22)));
}

/// Eine frei aufliegende Pruefplatte a × b, Dicke h, die ersten `moden` Moden; das Netz nach der
/// Regel von MAESSTRO Gl. 1 (Kante = ein Viertel der Biegewelle quer zur Faser bei der hoechsten
/// dieser Moden). Zurueck je Ordnung k = 1 … 3 der groesste Fehler gegen Navier.
std::vector<double> pruefplatte(double a, double b, double h, int moden)
{
    const auto soll = navier(fichte(), a, b, h, moden);
    const double kante = kp::shortestBendingWave(fichte(), h, soll.back()) / 4.0;
    const kp::Mesh netz = rechteckNetz(a, b, kante);
    REQUIRE(netz.errorText.empty());
    std::vector<double> fehler;
    for (int k = 1; k <= 3; ++k)
    {
        const kp::PlateSystem s = gleichePlatte(netz, k, h, 0.0, kp::SupportType::HingedAxisParallel);
        REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
        CHECK(s.mass == doctest::Approx(380.0 * h * a * b).epsilon(1e-9));
        const auto f = frequenzen(s, moden);
        fehler.push_back(groessterFehler(f, soll));
        MESSAGE(a, " x ", b, " m, h = ", h * 1e3, " mm, Kante ", kante * 1e3, " mm (Dicke/Kante ", h / kante, "), k = ", k, ": ",
                s.k.n, " Groessen, f1 ", f[0], " Hz (Navier ", soll[0], "), f", moden, " ", f.back(), " Hz (", soll.back(),
                "), groesster Fehler ", fehler.back() * 100.0, " %");
    }
    return fehler;
}

TEST_CASE("Loop Koerper 31c-3 Navier")
{
    // 8 mm Fichte, die ersten vier Moden: der Fehler faellt mit der Ordnung, k = 3 trifft auf 0,5 %
    const auto fehler = pruefplatte(0.3, 0.2, 0.008, 4);
    CHECK(fehler[1] < fehler[0]);
    CHECK(fehler[2] < fehler[1]);
    CHECK(fehler[2] < 0.005);
}

TEST_CASE("Loop Koerper 31c-3 Locking")
{
    // EL1 a: an einer duennen Pruefplatte darf k = 3 nicht mehr als rund 1 % zu hoch liegen
    for (const double h : {0.002, 0.001})
    {
        CAPTURE(h);
        const auto fehler = pruefplatte(0.2, 0.15, h, 3);
        CHECK(fehler[2] < 0.01);
    }
}

TEST_CASE("Loop Koerper 31c-3 Drehung")
{
    // dieselbe eingespannte Platte, Netz und Faser um 30° gedreht: dieselben Frequenzen
    const kp::Mesh netz = rechteckNetz(0.5, 0.3, 0.1);
    REQUIRE(netz.errorText.empty());
    kp::Mesh gedreht = netz;
    const double w = 30.0 * std::numbers::pi / 180.0;
    for (auto& p : gedreht.nodes) p = {p.x * std::cos(w) - p.y * std::sin(w), p.x * std::sin(w) + p.y * std::cos(w)};
    const auto f0 = frequenzen(gleichePlatte(netz, 2, 0.008, 0.0, kp::SupportType::Clamped), 8);
    const auto f30 = frequenzen(gleichePlatte(gedreht, 2, 0.008, 30.0, kp::SupportType::Clamped), 8);
    for (std::size_t i = 0; i < f0.size(); ++i) CHECK(f30[i] == doctest::Approx(f0[i]).epsilon(1e-8));
    // und mit anders gedrehter Faser nicht
    const auto f60 = frequenzen(gleichePlatte(netz, 2, 0.008, 60.0, kp::SupportType::Clamped), 8);
    CHECK(std::abs(f60[0] / f0[0] - 1.0) > 0.01);
}

namespace
{

/// Lévy, Kirchhoff, orthotrop (Faser laengs x): Rechteck a × b, alle Raender in w gehalten, an x = 0 und x = a
/// eine Drehfeder kd (N) gegen die Neigung quer zum Rand, die Raender y = 0 und y = b gelenkig. Die tiefste
/// Mode (symmetrisch in x, eine Halbwelle in y): W = A cosh αx + C cos βx um die Mitte, am Rand W = 0 und
/// D11 W'' = −kd W'. Gesucht ist β zwischen gelenkig (π / a) und 2π / a.
double levyMitDrehfeder(const kp::Material& mat, double a, double b, double h, double kd)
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
    double unten = std::numbers::pi / a, oben = 2.0 * std::numbers::pi / a;
    if (kd <= 0.0) oben = unten;
    for (int i = 0; i < 200 && kd > 0.0; ++i)
    {
        const double mitte = 0.5 * (unten + oben);
        (f(mitte) > 0.0 ? unten : oben) = mitte;
    }
    const double beta = 0.5 * (unten + oben);
    const double omega2 = (d11 * std::pow(beta, 4) + 2.0 * hh * ny * ny * beta * beta + d22 * std::pow(ny, 4)) / (s.rho * h);
    return std::sqrt(omega2) / (2.0 * std::numbers::pi);
}

/// Lévy: Platte a × b, an x = 0 und an beiden y-Raendern gelenkig, die Kante x = a frei (KQ20 a). Erste Mode
/// (eine Halbwelle in y): W = A sinh αx + B sin βx; an x = a kein Moment und keine Ersatzquerkraft.
double levyEineKanteFrei(const kp::Material& mat, double a, double b, double h)
{
    const kp::Stiffness s = kp::rotated(mat, 0.0);
    const double h3 = h * h * h / 12.0;
    const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d22 = h3 * s.q[3], d66 = h3 * s.q[5];
    const double hh = d12 + 2.0 * d66, k2 = std::pow(std::numbers::pi / b, 2), m = s.rho * h;
    const auto f = [&](double omega2) {
        const double wurzel = std::sqrt(hh * hh * k2 * k2 + d11 * (m * omega2 - d22 * k2 * k2));
        const double alpha = std::sqrt((hh * k2 + wurzel) / d11), beta = std::sqrt((wurzel - hh * k2) / d11);
        const double ms = (d11 * alpha * alpha - d12 * k2) * std::sinh(alpha * a);
        const double vs = alpha * (d11 * alpha * alpha - (d12 + 4.0 * d66) * k2) * std::cosh(alpha * a);
        const double mn = -(d11 * beta * beta + d12 * k2) * std::sin(beta * a);
        const double vn = -beta * (d11 * beta * beta + (d12 + 4.0 * d66) * k2) * std::cos(beta * a);
        return ms * vn - mn * vs;
    };
    const double start = d22 * k2 * k2 / m;  // der Streifen laengs y: darueber liegt die Mode
    double unten = start * (1.0 + 1e-9), oben = unten;
    const double vorzeichen = f(unten);
    for (int i = 0; i < 100000; ++i)
    {
        oben = unten * 1.0005;
        if (f(oben) * vorzeichen < 0.0) break;
        unten = oben;
    }
    for (int i = 0; i < 100; ++i)
    {
        const double mitte = 0.5 * (unten + oben);
        (f(mitte) * vorzeichen > 0.0 ? unten : oben) = mitte;
    }
    return std::sqrt(0.5 * (unten + oben)) / (2.0 * std::numbers::pi);
}

}  // namespace

TEST_CASE("Loop Koerper KQ18 Drehfeder am Rand")
{
    // Gauss auf der Strecke: Gewichte 1, Monome genau bis zum Grad 2n − 1
    for (const int n : {2, 5})
    {
        const auto punkte = kp::gaussOnStretch(n);
        REQUIRE(punkte.size() == static_cast<std::size_t>(n));
        for (int grad = 0; grad <= 2 * n - 1; ++grad)
        {
            double summe = 0.0;
            for (const auto& p : punkte) summe += p[1] * std::pow(p[0], grad);
            CHECK(summe == doctest::Approx(1.0 / (grad + 1.0)).epsilon(1e-12));
        }
    }

    const double a = 0.3, b = 0.4, h = 0.003;
    const kp::Material mat = fichte();
    const kp::Mesh netz = rechteckNetz(a, b, 0.04);
    REQUIRE(netz.errorText.empty());
    const double d11 = h * h * h / 12.0 * kp::rotated(mat, 0.0).q[0];
    const auto platte = [&](const kp::Mesh& n, double faserGrad, kp::SupportType auflager, const std::function<double(kp::Point2)>& feder) {
        return kp::buildSystem(n, kp::LagrangeTriangle(3),
                              [&, faserGrad](kp::Point2) {
                                  kp::Stiffness s = kp::rotated(mat, faserGrad);
                                  s.h = h;
                                  return s;
                              },
                              auflager, feder);
    };
    const auto anXRaendern = [&](double kd) {
        return [=](kp::Point2 p) { return (p.x < 1e-9 || p.x > a - 1e-9) ? kd : 0.0; };
    };

    // ohne Feder und mit Feder 0: der gestuetzte Rand, unveraendert
    const double gestuetzt = frequenzen(platte(netz, 0.0, kp::SupportType::Supported, {}), 1)[0];
    CHECK(frequenzen(platte(netz, 0.0, kp::SupportType::Supported, anXRaendern(0.0)), 1)[0] == gestuetzt);
    CHECK(gestuetzt == doctest::Approx(levyMitDrehfeder(mat, a, b, h, 0.0)).epsilon(0.01));
    // am eingespannten Rand wirkt sie nicht (die Drehungen sind dort gehalten)
    const double eingespannt = frequenzen(platte(netz, 0.0, kp::SupportType::Clamped, {}), 1)[0];
    CHECK(frequenzen(platte(netz, 0.0, kp::SupportType::Clamped, [](kp::Point2) { return 1.0e4; }), 1)[0] == eingespannt);

    // gegen Lévy: zwei Federn zwischen gelenkig und eingespannt, und die Frequenz steigt mit der Feder
    double vorher = gestuetzt;
    for (const double faktor : {1.0, 10.0, 100.0})
    {
        CAPTURE(faktor);
        const double kd = faktor * d11 / a;
        const double fe = frequenzen(platte(netz, 0.0, kp::SupportType::Supported, anXRaendern(kd)), 1)[0];
        const double soll = levyMitDrehfeder(mat, a, b, h, kd);
        CHECK(fe == doctest::Approx(soll).epsilon(0.01));
        CHECK(fe > vorher * 1.02);
        vorher = fe;
    }
    // eine sehr harte Feder am ganzen Rand naehert sich dem eingespannten Rand
    const double hart = frequenzen(platte(netz, 0.0, kp::SupportType::Supported, [&](kp::Point2) { return 1.0e6 * d11 / a; }), 1)[0];
    CHECK(hart == doctest::Approx(eingespannt).epsilon(0.01));
    CHECK(hart <= eingespannt * (1.0 + 1e-9));

    // die Feder haengt an der Randnormalen: Netz und Faser um 30° gedreht geben dieselben Frequenzen
    kp::Mesh gedreht = netz;
    const double w = 30.0 * std::numbers::pi / 180.0;
    for (auto& p : gedreht.nodes) p = {p.x * std::cos(w) - p.y * std::sin(w), p.x * std::sin(w) + p.y * std::cos(w)};
    const auto gleich = [&](kp::Point2) { return 3.0 * d11 / a; };
    const auto f0 = frequenzen(platte(netz, 0.0, kp::SupportType::Supported, gleich), 6);
    const auto f30 = frequenzen(platte(gedreht, 30.0, kp::SupportType::Supported, gleich), 6);
    for (std::size_t i = 0; i < f0.size(); ++i) CHECK(f30[i] == doctest::Approx(f0[i]).epsilon(1e-8));
}

TEST_CASE("Loop Koerper KQ18 Rand im Bauplan")
{
    const double a = 0.3, b = 0.4, h = 0.003;
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {fichte()};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    const kp::Mesh netz = rechteckNetz(a, b, 0.04);
    REQUIRE(netz.errorText.empty());
    const kp::LagrangeTriangle element(3);
    const auto steife = [&](kp::Point2 p) { return kp::stiffnessAt(plan, p); };

    // die Vorgabe: eingespannt, wie bis Fassung 5
    CHECK_FALSE(plan.rim.isElastic());
    const double eingespannt = frequenzen(kp::buildSystem(netz, element, steife, kp::SupportType::Clamped), 1)[0];
    CHECK(frequenzen(kp::buildSystem(netz, element, plan), 1)[0] == eingespannt);
    // elastisch ohne Feder: gestuetzt; mit Feder: derselbe Wert am ganzen Rand
    plan.rim.support = kp::Rim::Support::Elastic;
    const double gestuetzt = frequenzen(kp::buildSystem(netz, element, steife, kp::SupportType::Supported), 1)[0];
    CHECK(frequenzen(kp::buildSystem(netz, element, plan), 1)[0] == gestuetzt);
    plan.rim.torsionSpring = 40.0;
    plan.rim.source = "Test";
    const double mitFeder = frequenzen(kp::buildSystem(netz, element, plan), 1)[0];
    CHECK(mitFeder == frequenzen(kp::buildSystem(netz, element, steife, kp::SupportType::Supported, [](kp::Point2) { return 40.0; }), 1)[0]);
    CHECK(mitFeder > gestuetzt * 1.05);
    CHECK(mitFeder < eingespannt * 0.95);

    // die Datei: `rim` immer geschrieben (Fassung 6), Hin- und Rueckweg; Fassung 5 ohne den Block: eingespannt
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonObject r = json.value(QStringLiteral("rim")).toObject();
    for (const char* feld : {"support", "rotationalStiffness", "source"}) CHECK_MESSAGE(r.contains(QLatin1String(feld)), feld);
    CHECK(r.value(QStringLiteral("support")).toString() == QStringLiteral("elastic"));
    CHECK(r.value(QStringLiteral("rotationalStiffness")).toDouble() == 40.0);
    kp::BuildPlan zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == plan);
    CHECK(alsJson(kp::BuildPlan{}).value(QStringLiteral("rim")).toObject().value(QStringLiteral("support")).toString() ==
          QStringLiteral("clamped"));
    QJsonObject fuenf = json;
    fuenf.remove(QStringLiteral("rim"));
    fuenf[QStringLiteral("version")] = 5;
    kp::BuildPlan alt;
    REQUIRE(fromJson(fuenf, alt));
    CHECK(alt.rim == kp::Rim{});
    // ein unbekannter Halt wird nicht geraten
    QJsonObject fremd = json;
    QJsonObject rFremd = r;
    rFremd[QStringLiteral("support")] = QStringLiteral("hinged");
    fremd[QStringLiteral("rim")] = rFremd;
    CHECK_FALSE(fromJson(fremd, alt));
    // der Abdruck haengt am Rand
    kp::BuildPlan haerter = plan;
    haerter.rim.torsionSpring = 41.0;
    CHECK(buildPlanFingerprint(haerter) != buildPlanFingerprint(plan));

    // die Pruefung
    const auto befundMit = [](const kp::BuildPlan& p, const char* stueck) {
        for (const std::string& bf : kp::check(p))
            if (bf.find(stueck) != std::string::npos) return true;
        return false;
    };
    CHECK_FALSE(befundMit(plan, "rim:"));
    kp::BuildPlan falsch = plan;
    falsch.rim.torsionSpring = -1.0;
    CHECK(befundMit(falsch, "rim: rotational stiffness must not"));
    falsch = plan;
    falsch.rim.support = kp::Rim::Support::Clamped;
    CHECK(befundMit(falsch, "rim: a rotational stiffness needs"));
}

TEST_CASE("Loop Koerper KQ20 Randabschnitte")
{
    const double a = 0.3, b = 0.4, h = 0.003;
    const kp::Material mat = fichte();
    const kp::Mesh netz = rechteckNetz(a, b, 0.04);
    REQUIRE(netz.errorText.empty());
    const double d11 = h * h * h / 12.0 * kp::rotated(mat, 0.0).q[0];
    const auto platte = [&](kp::SupportType auflager, const std::function<std::optional<kp::RimSprings>(kp::Point2)>& abschnitt) {
        return kp::buildSystem(netz, kp::LagrangeTriangle(3),
                              [&](kp::Point2) {
                                  kp::Stiffness s = kp::rotated(mat, 0.0);
                                  s.h = h;
                                  return s;
                              },
                              auflager, {}, abschnitt);
    };
    const auto kanteRechts = [&](double weg, double dreh) {
        return [=](kp::Point2 mitte) -> std::optional<kp::RimSprings> {
            if (mitte.x > a - 1e-9) return kp::RimSprings{weg, dreh};
            return std::nullopt;
        };
    };
    const double gestuetzt = frequenzen(platte(kp::SupportType::Supported, {}), 1)[0];
    const double eingespannt = frequenzen(platte(kp::SupportType::Clamped, {}), 1)[0];

    // ein Abschnitt, der keine Kante trifft: nichts aendert sich
    CHECK(frequenzen(platte(kp::SupportType::Supported, [](kp::Point2) -> std::optional<kp::RimSprings> { return std::nullopt; }), 1)[0] ==
          gestuetzt);
    // die Kante x = a frei: gegen Lévy auf 1 %
    const double frei = frequenzen(platte(kp::SupportType::Supported, kanteRechts(0.0, 0.0)), 1)[0];
    CHECK(frei == doctest::Approx(levyEineKanteFrei(mat, a, b, h)).epsilon(0.01));
    CHECK(frei < gestuetzt * 0.8);
    // die Frequenz steigt mit der Wegfeder; eine sehr harte naehert sich dem gestuetzten Rand von unten
    double vorher = frei;
    for (const double weg : {1.0e3, 1.0e4, 1.0e5})
    {
        CAPTURE(weg);
        const double f = frequenzen(platte(kp::SupportType::Supported, kanteRechts(weg, 0.0)), 1)[0];
        CHECK(f > vorher * 1.01);
        CHECK(f < gestuetzt);
        vorher = f;
    }
    const double hart = frequenzen(platte(kp::SupportType::Supported, kanteRechts(1.0e12, 0.0)), 1)[0];
    CHECK(hart == doctest::Approx(gestuetzt).epsilon(1e-3));
    CHECK(hart <= gestuetzt * (1.0 + 1e-9));
    // harte Weg- und Drehfeder am Abschnitt eines eingespannten Rands: der eingespannte Rand
    const double hartBeides = frequenzen(platte(kp::SupportType::Clamped, kanteRechts(1.0e12, 1.0e6 * d11 / a)), 1)[0];
    CHECK(hartBeides == doctest::Approx(eingespannt).epsilon(0.01));
    CHECK(hartBeides <= eingespannt * (1.0 + 1e-9));
    // die Drehfeder des Abschnitts wirkt: mit harter Wegfeder wie die Drehfeder an dieser Kante (KQ18 a)
    const double kd = 10.0 * d11 / a;
    const double mitDreh = frequenzen(platte(kp::SupportType::Supported, kanteRechts(1.0e12, kd)), 1)[0];
    const double bezug = frequenzen(kp::buildSystem(netz, kp::LagrangeTriangle(3),
                                                   [&](kp::Point2) {
                                                       kp::Stiffness s = kp::rotated(mat, 0.0);
                                                       s.h = h;
                                                       return s;
                                                   },
                                                   kp::SupportType::Supported, [&](kp::Point2 p) { return p.x > a - 1e-9 ? kd : 0.0; }),
                                    1)[0];
    CHECK(mitDreh == doctest::Approx(bezug).epsilon(1e-3));
    CHECK(mitDreh > gestuetzt * 1.01);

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
    CHECK(frequenzen(kp::buildSystem(netz, element, plan), 1)[0] == gestuetzt);
    plan.rim.sections = {{"right edge", 1, 1, 0.0, 0.0, "Test"}};
    CHECK(frequenzen(kp::buildSystem(netz, element, plan), 1)[0] == frei);
    plan.rim.sections[0].translationSpring = 1.0e4;
    plan.rim.sections[0].torsionSpring = 2.0;
    CHECK(frequenzen(kp::buildSystem(netz, element, plan), 1)[0] ==
          frequenzen(platte(kp::SupportType::Supported, kanteRechts(1.0e4, 2.0)), 1)[0]);
    CHECK(kp::check(plan).empty());

    // die Datei: `rim.sections` immer geschrieben (Fassung 7), Hin- und Rueckweg; Fassung 6 ohne die Liste
    const QJsonObject json = alsJson(plan);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    CHECK(kp::kBuildPlanVersion >= 7);
    const QJsonObject r = json.value(QStringLiteral("rim")).toObject();
    REQUIRE(r.value(QStringLiteral("sections")).toArray().size() == 1);
    const QJsonObject ab = r.value(QStringLiteral("sections")).toArray().at(0).toObject();
    for (const char* feld : {"name", "edges", "translationalStiffness", "rotationalStiffness", "source"})
        CHECK_MESSAGE(ab.contains(QLatin1String(feld)), feld);
    CHECK(ab.value(QStringLiteral("translationalStiffness")).toDouble() == 1.0e4);
    kp::BuildPlan zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == plan);
    CHECK(alsJson(kp::BuildPlan{}).value(QStringLiteral("rim")).toObject().contains(QStringLiteral("sections")));
    QJsonObject sechs = json;
    QJsonObject rSechs = r;
    rSechs.remove(QStringLiteral("sections"));
    sechs[QStringLiteral("rim")] = rSechs;
    sechs[QStringLiteral("version")] = 6;
    kp::BuildPlan alt;
    REQUIRE(fromJson(sechs, alt));
    CHECK(alt.rim.sections.empty());
    CHECK(alt.rim.isElastic());
    // ein Abschnitt ohne zwei Kanten wird nicht geraten
    QJsonObject kaputt = json;
    QJsonObject rKaputt = r;
    QJsonObject abKaputt = ab;
    QJsonArray eine;
    eine.append(1);
    abKaputt[QStringLiteral("edges")] = eine;
    QJsonArray liste;
    liste.append(abKaputt);
    rKaputt[QStringLiteral("sections")] = liste;
    kaputt[QStringLiteral("rim")] = rKaputt;
    CHECK_FALSE(fromJson(kaputt, alt));
    // der Abdruck haengt an den Abschnitten
    kp::BuildPlan weicher = plan;
    weicher.rim.sections[0].translationSpring = 0.9e4;
    CHECK(buildPlanFingerprint(weicher) != buildPlanFingerprint(plan));

    // die Pruefung
    const auto befundMit = [](const kp::BuildPlan& p, const char* stueck) {
        for (const std::string& bf : kp::check(p))
            if (bf.find(stueck) != std::string::npos) return true;
        return false;
    };
    kp::BuildPlan falsch = plan;
    falsch.rim.sections[0].translationSpring = -1.0;
    CHECK(befundMit(falsch, "stiffness must not be negative"));
    falsch = plan;
    falsch.rim.sections[0].edgeTo = 4;
    CHECK(befundMit(falsch, "edges outside the outline"));
    falsch = plan;
    falsch.rim.sections.push_back({"again", 1, 2, 0.0, 0.0, ""});
    CHECK(befundMit(falsch, "overlaps another section"));
    falsch = plan;
    falsch.rim.sections[0].edgeFrom = 0;
    falsch.rim.sections[0].edgeTo = 3;
    CHECK(befundMit(falsch, "must leave a part of the rim held"));
}

TEST_CASE("Loop Koerper 31c-3 Steinway D")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "die Test-Exe aus dem Projekt-Root starten");
    const bool messung = qEnvironmentVariableIntValue("LUMIVIZ_PLATTE_MESSUNG") == 1;
    const double fmax = messung ? 5000.0 : 1000.0;
    const int k = messung ? 3 : 2;
    const kp::Mesh netz = kp::MeshProviderCdt().createMesh(kp::meshJob(plan, fmax));
    REQUIRE(netz.errorText.empty());
    const auto start = std::chrono::steady_clock::now();
    const kp::PlateSystem s =
        kp::buildSystem(netz, kp::LagrangeTriangle(k), plan);
    const double sekunden = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    MESSAGE("Steinway D bis ", fmax, " Hz, k = ", k, ": ", netz.triangles.size(), " Dreiecke, ", s.nodes.size(), " Knoten, ", s.k.n,
            " freie Groessen, ", s.k.entries(), " Eintraege je Matrix (oberes Dreieck), Masse ", s.mass, " kg, ", sekunden, " s");
    CHECK(s.k.n > 0);
    // die Masse der Platte nach den Zonen gegen die des Bauplans (Platte, Rippen, Steg je fuer sich):
    // unter dem Steg rechnet die Zone Buche statt Fichte fuer die Plattendicke — wenige Prozent
    CHECK(s.mass == doctest::Approx(kp::mass(plan)).epsilon(0.03));
    // Diagonalen positiv
    int nichtPositiv = 0;
    for (int i = 0; i < s.k.n; ++i)
        if (s.k.value(i, i) <= 0.0 || s.m.value(i, i) <= 0.0) ++nichtPositiv;
    CHECK(nichtPositiv == 0);
}

TEST_CASE("Loop Koerper KQ31-1 Leisten uebereinander")
{
    const double a = 0.3, b = 0.4, h = 0.003;
    kp::Material buche = fichte();
    buche.name = "beech";
    buche.density = 700.0;
    buche.ex = 14.0e9;
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {fichte(), buche};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    // Deckleiste (Steg, 5 mm hoch, 20 mm breit) und Zugleiste (Rippe, 20 mm hoch, 40 mm breit) auf derselben Linie
    const std::vector<kp::Point2> linie = {{0.15, 0.05}, {0.15, 0.35}};
    plan.bridges = {{"cover bar", "beech", linie, {0.005, 0.005}, {0.02, 0.02}}};
    plan.ribs = {{"straining bar", "beech", linie, {0.02, 0.02}, {0.04, 0.04}}};
    REQUIRE(kp::check(plan).empty());
    const kp::Point2 mitte{0.15, 0.2}, daneben{0.165, 0.2}, frei{0.05, 0.2};

    // die Vorgabe: nur die erste zaehlt (der Steg geht vor) — wie bis Fassung 7
    CHECK(plan.ribStacking == kp::RibStacking::OnlyFirst);
    CHECK(kp::stiffnessAt(plan, mitte).h == doctest::Approx(h + 0.005).epsilon(1e-12));
    CHECK(kp::stiffnessAt(plan, daneben).h == doctest::Approx(h + 0.02).epsilon(1e-12));
    CHECK(kp::stiffnessAt(plan, frei).h == h);
    CHECK(kp::stiffnessAt(plan, mitte).material == 1);

    // addieren: die Hoehen zaehlen zusammen, Werkstoff und Richtung der ersten; daneben und frei wie vorher
    kp::BuildPlan summe = plan;
    summe.ribStacking = kp::RibStacking::Add;
    CHECK(kp::stiffnessAt(summe, mitte).h == doctest::Approx(h + 0.025).epsilon(1e-12));
    CHECK(kp::stiffnessAt(summe, mitte).material == 1);
    CHECK(kp::stiffnessAt(summe, mitte).q == kp::stiffnessAt(plan, mitte).q);
    CHECK(kp::stiffnessAt(summe, daneben).h == kp::stiffnessAt(plan, daneben).h);
    CHECK(kp::stiffnessAt(summe, frei).h == h);
    // ohne Ueberdeckung aendert das Feld nichts
    kp::BuildPlan einzeln = plan;
    einzeln.ribs.clear();
    kp::BuildPlan einzelnSumme = einzeln;
    einzelnSumme.ribStacking = kp::RibStacking::Add;
    for (const kp::Point2 p : {mitte, daneben, frei}) CHECK(kp::stiffnessAt(einzelnSumme, p).h == kp::stiffnessAt(einzeln, p).h);

    // die Rechnung: mit „addieren“ dieselbe Platte wie ein Bauplan, dessen Deckleiste die Summe traegt
    // (so die Probe der S205); schwerer und steifer als mit „nur die erste“
    const kp::Mesh netz = rechteckNetz(a, b, 0.04);  // grob: die dichte Eigenwertaufgabe bleibt klein
    REQUIRE(netz.errorText.empty());
    const kp::LagrangeTriangle element(3);
    kp::BuildPlan vonHand = plan;
    vonHand.bridges[0].height = {0.025, 0.025};
    const kp::PlateSystem sErste = kp::buildSystem(netz, element, plan);
    const kp::PlateSystem sSumme = kp::buildSystem(netz, element, summe);
    const kp::PlateSystem sHand = kp::buildSystem(netz, element, vonHand);
    CHECK(sSumme.mass == doctest::Approx(sHand.mass).epsilon(1e-12));
    CHECK(sSumme.mass > sErste.mass);
    const auto fErste = frequenzen(sErste, 3), fSumme = frequenzen(sSumme, 3), fHand = frequenzen(sHand, 3);
    for (std::size_t i = 0; i < fSumme.size(); ++i) CHECK(fSumme[i] == doctest::Approx(fHand[i]).epsilon(1e-9));
    CHECK(std::abs(fSumme[0] - fErste[0]) > 0.01 * fErste[0]);

    // die Meldung: was liegt uebereinander
    const auto paare = kp::overlays(plan);
    REQUIRE(paare.size() == 1);
    CHECK(paare[0].top == "cover bar");
    CHECK(paare[0].bottom == "straining bar");
    CHECK(paare[0].sameMaterial);
    CHECK(paare[0].area == doctest::Approx(0.3 * 0.02).epsilon(0.02));
    CHECK(paare[0].volumeM3 == doctest::Approx(0.3 * 0.02 * 0.02).epsilon(0.02));
    CHECK(kp::overlays(einzeln).empty());
    kp::BuildPlan gemischt = plan;
    gemischt.ribs[0].material = "spruce";
    CHECK_FALSE(kp::overlays(gemischt).at(0).sameMaterial);
    // eine dritte Leiste unter den beiden zaehlt gegen die erste, nicht gegen die zweite
    kp::BuildPlan drei = plan;
    drei.ribs.push_back({"third", "beech", linie, {0.01, 0.01}, {0.01, 0.01}});
    const auto paareDrei = kp::overlays(drei);
    REQUIRE(paareDrei.size() == 2);
    CHECK(paareDrei[1].top == "cover bar");
    CHECK(paareDrei[1].bottom == "third");
    drei.ribStacking = kp::RibStacking::Add;
    CHECK(kp::stiffnessAt(drei, mitte).h == doctest::Approx(h + 0.035).epsilon(1e-12));

    // die Datei: `barOverlap` immer geschrieben (Fassung 8), Hin- und Rueckweg; Fassung 7 ohne das Feld
    CHECK(kp::kBuildPlanVersion >= 8);
    CHECK(alsJson(plan).value(QStringLiteral("barOverlap")).toString() == QStringLiteral("first"));
    const QJsonObject json = alsJson(summe);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    CHECK(json.value(QStringLiteral("barOverlap")).toString() == QStringLiteral("add"));
    kp::BuildPlan zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == summe);
    QJsonObject sieben = json;
    sieben.remove(QStringLiteral("barOverlap"));
    sieben[QStringLiteral("version")] = 7;
    kp::BuildPlan alt;
    REQUIRE(fromJson(sieben, alt));
    CHECK(alt.ribStacking == kp::RibStacking::OnlyFirst);
    // eine unbekannte Art wird nicht geraten
    QJsonObject fremd = json;
    fremd[QStringLiteral("barOverlap")] = QStringLiteral("max");
    CHECK_FALSE(fromJson(fremd, alt));
    // der Abdruck haengt am Feld
    CHECK(buildPlanFingerprint(summe) != buildPlanFingerprint(plan));
}

namespace
{

/// K und M dicht, und alle Eigenpaare (Formen bezueglich M normiert, aufsteigend).
struct DichteModen
{
    Eigen::VectorXd lambda;
    Eigen::MatrixXd formen;
};

DichteModen dichteModen(const kp::PlateSystem& s)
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
    Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::MatrixXd> loeser(k, m);
    return {loeser.eigenvalues(), loeser.eigenvectors()};
}

/// Navier, Mindlin, frei aufliegend, Faser laengs x: je (m, n) bis `bis` alle drei Aeste als (λ, φ(p)²) — φ der Wert
/// der bezueglich der Masse normierten Form am Punkt `p`.
std::vector<std::array<double, 2>> navierAmPunkt(const kp::Material& mat, double a, double b, double h, kp::Point2 p, int bis)
{
    const kp::Stiffness s = kp::rotated(mat, 0.0);
    const double h3 = h * h * h / 12.0;
    const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d22 = h3 * s.q[3], d66 = h3 * s.q[5];
    const double sx = kp::kShearCorrection * h * s.g[0], sy = kp::kShearCorrection * h * s.g[2];
    std::vector<std::array<double, 2>> aus;
    for (int mm = 1; mm <= bis; ++mm)
    {
        for (int nn = 1; nn <= bis; ++nn)
        {
            const double al = mm * std::numbers::pi / a, be = nn * std::numbers::pi / b;
            Eigen::Matrix3d k, m = Eigen::Matrix3d::Zero();
            k << sx * al * al + sy * be * be, -sx * al, -sy * be,  //
                -sx * al, d11 * al * al + d66 * be * be + sx, (d12 + d66) * al * be,  //
                -sy * be, (d12 + d66) * al * be, d66 * al * al + d22 * be * be + sy;
            m(0, 0) = s.rho * h;
            m(1, 1) = m(2, 2) = s.rho * h3;
            Eigen::GeneralizedSelfAdjointEigenSolver<Eigen::Matrix3d> l(k, m);
            const double ort = std::sin(al * p.x) * std::sin(be * p.y);
            // vᵀ M v = 1 je Flaeche; ueber die Platte integriert sin² · sin² = a b / 4
            for (int ast = 0; ast < 3; ++ast)
                aus.push_back({l.eigenvalues()(ast), l.eigenvectors()(0, ast) * l.eigenvectors()(0, ast) * ort * ort * 4.0 / (a * b)});
        }
    }
    std::sort(aus.begin(), aus.end());
    return aus;
}

/// Die Eigenwerte λ mit einer Feder `steife` am Punkt: die Nullstellen von 1 + k Σ φ_r² / (λ_r − λ), je eine
/// zwischen zwei Polen; die ersten `wieviele`.
std::vector<double> mitFederNachReihe(const std::vector<std::array<double, 2>>& reihe, double steife, int wieviele)
{
    const auto g = [&](double lambda) {
        double summe = 0.0;
        for (const auto& [l, phi2] : reihe) summe += phi2 / (l - lambda);
        return 1.0 + steife * summe;
    };
    std::vector<double> aus;
    for (int r = 0; r < wieviele; ++r)
    {
        double unten = reihe[static_cast<std::size_t>(r)][0], oben = reihe[static_cast<std::size_t>(r) + 1][0];
        const double spanne = oben - unten;
        unten += 1e-12 * spanne;
        oben -= 1e-12 * spanne;
        for (int schritt = 0; schritt < 200; ++schritt)
        {
            const double mitte = 0.5 * (unten + oben);
            (g(mitte) < 0.0 ? unten : oben) = mitte;  // g steigt von −∞ nach +∞ zwischen zwei Polen
        }
        aus.push_back(0.5 * (unten + oben));
    }
    return aus;
}

}  // namespace

TEST_CASE("Loop Koerper KQ46 Punktfedern")
{
    const double a = 0.5, b = 0.4, h = 0.003;
    const kp::Material mat = fichte();
    const kp::Point2 ort{0.37 * a, 0.41 * b};  // kein Knoten einer Mode, kein Knoten des Netzes
    const auto steife = [&](kp::Point2) {
        kp::Stiffness s = kp::rotated(mat, 0.0);
        s.h = h;
        s.material = 0;
        return s;
    };
    const kp::LagrangeTriangle element(3);
    const auto hz = [](double lambda) { return std::sqrt(std::max(0.0, lambda)) / (2.0 * std::numbers::pi); };

    // --- gegen die Reihe nach Navier: frei aufliegende Platte, eine Feder am Punkt ---------------------
    const auto reihe = navierAmPunkt(mat, a, b, h, ort, 40);
    const double f1 = hz(reihe[0][0]);
    // eine Feder, die die erste Mode deutlich hebt: k φ₁² ≈ 0,5 λ₁
    const double feder = 0.5 * reihe[0][0] / reihe[0][1];
    const auto soll = mitFederNachReihe(reihe, feder, 2);
    CHECK(hz(soll[0]) > 1.1 * f1);
    // die Reihe haengt kaum an ihrer Laenge (die Punktnachgiebigkeit der schubweichen Platte waechst nur langsam)
    const auto sollKurz = mitFederNachReihe(navierAmPunkt(mat, a, b, h, ort, 20), feder, 2);
    CHECK(sollKurz[0] == doctest::Approx(soll[0]).epsilon(0.005));

    const kp::Mesh netz = rechteckNetz(a, b, 0.07);  // grob: die dichten Eigenwertaufgaben bleiben klein
    REQUIRE(netz.errorText.empty());
    const kp::PlateSystem ohne = kp::buildSystem(netz, element, steife, kp::SupportType::HingedAxisParallel);
    REQUIRE(ohne.errorText.empty());
    kp::PlateSystem mit = ohne;
    kp::setPointSprings(mit, element, {{ort, feder, 0.0, "test"}});
    const DichteModen mo = dichteModen(ohne), mm = dichteModen(mit);
    MESSAGE("KQ46: f1 ohne Feder " << hz(mo.lambda(0)) << " Hz (Navier " << f1 << "), mit Feder " << hz(mm.lambda(0)) << " / "
                                   << hz(mm.lambda(1)) << " Hz, Reihe " << hz(soll[0]) << " / " << hz(soll[1]) << " Hz");
    CHECK(hz(mo.lambda(0)) == doctest::Approx(f1).epsilon(0.01));
    CHECK(hz(mm.lambda(0)) == doctest::Approx(hz(soll[0])).epsilon(0.01));
    CHECK(hz(mm.lambda(1)) == doctest::Approx(hz(soll[1])).epsilon(0.01));
    // M bleibt, K waechst nur um die Feder: die Spur von K steigt um k Σ N²
    const kp::Sampling ab = kp::sampling(ohne, element, ort);
    REQUIRE(ab.inMesh);
    double n2 = 0.0;
    for (const double gw : ab.weights) n2 += gw * gw;
    double spurOhne = 0.0, spurMit = 0.0;
    for (int i = 0; i < ohne.k.n; ++i)
    {
        spurOhne += ohne.k.value(i, i);
        spurMit += mit.k.value(i, i);
    }
    CHECK(spurMit - spurOhne == doctest::Approx(feder * n2).epsilon(1e-6));
    CHECK(mit.m.values == ohne.m.values);

    // --- gegen die Rechnung im Modenraum (wie `harfe_saiten.py`): K = diag(λ) + k φ φᵀ ---------------
    // mit allen Moden des Netzes dasselbe System; mit den ersten 60 nahe daran
    for (const int zahl : {static_cast<int>(mo.lambda.size()), 60})
    {
        Eigen::VectorXd phi(zahl);
        for (int r = 0; r < zahl; ++r)
        {
            const Eigen::VectorXd spalte = mo.formen.col(r);
            phi(r) = kp::valueAt(ab, std::vector<double>(spalte.data(), spalte.data() + spalte.size()));
        }
        Eigen::MatrixXd km = feder * phi * phi.transpose();
        for (int r = 0; r < zahl; ++r) km(r, r) += mo.lambda(r);
        const Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> l(km, Eigen::EigenvaluesOnly);
        CAPTURE(zahl);
        MESSAGE("KQ46 Modenraum mit " << zahl << " Moden: " << hz(l.eigenvalues()(0)) << " / " << hz(l.eigenvalues()(1)) << " Hz");
        const double grenze = zahl == static_cast<int>(mo.lambda.size()) ? 1e-6 : 0.005;
        CHECK(hz(l.eigenvalues()(0)) == doctest::Approx(hz(mm.lambda(0))).epsilon(grenze));
        CHECK(hz(l.eigenvalues()(1)) == doctest::Approx(hz(mm.lambda(1))).epsilon(grenze));
    }

    // --- am feineren Netz: die Feder wird nur wenig weicher ----------------------------------------
    {
        const kp::Mesh fein = rechteckNetz(a, b, 0.045);
        REQUIRE(fein.errorText.empty());
        kp::PlateSystem sf = kp::buildSystem(fein, element, steife, kp::SupportType::HingedAxisParallel);
        kp::setPointSprings(sf, element, {{ort, feder, 0.0, "test"}});
        const double feinHz = frequenzen(sf, 1)[0];
        MESSAGE("KQ46 Netz 7 cm (" << ohne.k.n << " Groessen) " << hz(mm.lambda(0)) << " Hz, 4,5 cm (" << sf.k.n << ") " << feinHz << " Hz");
        CHECK(feinHz == doctest::Approx(hz(mm.lambda(0))).epsilon(0.005));
    }

    // --- die Daempfung (KQ49 a): die Energie in der Feder traegt deren Verlustfaktor ----------------
    {
        const kp::DeformationEnergy energie(mit, element, steife, 1);
        kp::Damping gesetz;
        gesetz.c = 3.0;
        kp::Mode mode;
        mode.frequencyHz = hz(mm.lambda(0));
        const Eigen::VectorXd spalte = mm.formen.col(0);
        mode.form.assign(spalte.data(), spalte.data() + spalte.size());
        const double w = kp::valueAt(ab, mode.form);
        const double anteil = feder * w * w / mm.lambda(0);  // U_F / U bei einer bezueglich M normierten Form
        CHECK(anteil > 0.1);
        CHECK(anteil < 0.6);
        const double etaGesetz = gesetz.lossFactor(mode.frequencyHz);

        kp::Evaluation aus(mit, element, {}, {}, {}, gesetz, &energie, {0.0});
        // ohne Federn in der Auswertung: wie bisher das Gesetz
        CHECK(aus.values(mode).lossFactor == etaGesetz);
        CHECK(aus.values(mode).springShare == 0.0);
        aus.setPointSprings(mit, element, {{ort, feder, 0.0, "test"}});
        const kp::ModeInBody ohneVerlust = aus.values(mode);
        CHECK(ohneVerlust.springShare == doctest::Approx(anteil).epsilon(1e-6));
        CHECK(ohneVerlust.lossFactor == doctest::Approx((1.0 - anteil) * etaGesetz).epsilon(1e-6));
        REQUIRE(ohneVerlust.materialShare.size() == 1);
        CHECK(ohneVerlust.materialShare[0] == doctest::Approx(1.0).epsilon(1e-12));  // auf die Werkstoffe normiert
        aus.setPointSprings(mit, element, {{ort, feder, 0.5, "test"}});
        CHECK(aus.values(mode).lossFactor == doctest::Approx((1.0 - anteil) * etaGesetz + anteil * 0.5).epsilon(1e-6));
        // eine Feder mit dem Verlust des Gesetzes aendert nichts
        aus.setPointSprings(mit, element, {{ort, feder, etaGesetz, "test"}});
        CHECK(aus.values(mode).lossFactor == doctest::Approx(etaGesetz).epsilon(1e-9));
        // ohne die Verformungsenergie: derselbe Anteil aus ½ (2πf)²
        kp::Evaluation schlicht(mit, element, {}, {}, {}, gesetz);
        schlicht.setPointSprings(mit, element, {{ort, feder, 0.0, "test"}});
        CHECK(schlicht.values(mode).springShare == doctest::Approx(anteil).epsilon(1e-6));
    }

    // --- der Bauplan: `baueSystem` setzt seine Federn ------------------------------------------------
    kp::BuildPlan plan;
    plan.title = "Test";
    plan.materials = {mat};
    plan.plate.material = "spruce";
    plan.plate.outline = {{0.0, 0.0}, {a, 0.0}, {a, b}, {0.0, b}};
    plan.plate.thickness = h;
    REQUIRE(kp::check(plan).empty());
    const kp::PlateSystem planOhne = kp::buildSystem(netz, element, plan);
    kp::BuildPlan gefedert = plan;
    gefedert.pointSprings = {{ort, feder, 0.0, "test"}, {{0.1, 0.1}, 0.25 * feder, 0.01, "test"}, {{0.2, 0.3}, 0.0, 0.0, "off"}};
    REQUIRE(kp::check(gefedert).empty());
    const kp::PlateSystem planMit = kp::buildSystem(netz, element, gefedert);
    REQUIRE(planMit.errorText.empty());
    // ohne Federn Bit fuer Bit die Platte wie bisher; `baueSystemOhnePunktfedern` laesst sie weg
    CHECK(kp::buildSystemWithoutPointSprings(netz, element, gefedert).k.values == planOhne.k.values);
    kp::PlateSystem vonHand = planOhne;
    kp::setPointSprings(vonHand, element, gefedert.pointSprings);
    CHECK(planMit.k.values == vonHand.k.values);
    CHECK(planMit.m.values == planOhne.m.values);
    CHECK(planMit.mass == planOhne.mass);  // eine Feder wiegt nichts
    CHECK(frequenzen(planMit, 1)[0] > 1.05 * frequenzen(planOhne, 1)[0]);

    // was `pruefe` abweist
    {
        kp::BuildPlan p = gefedert;
        p.pointSprings[0].stiffness = -1.0;
        CHECK_FALSE(kp::check(p).empty());
        p = gefedert;
        p.pointSprings[0].lossFactor = -0.1;
        CHECK_FALSE(kp::check(p).empty());
        p = gefedert;
        p.pointSprings[0].place = {a + 0.1, 0.1};
        CHECK_FALSE(kp::check(p).empty());
        p = gefedert;
        p.plate.holes = {{{0.16, 0.14}, {0.21, 0.14}, {0.21, 0.19}, {0.16, 0.19}}};  // um die erste Feder
        CHECK_FALSE(kp::check(p).empty());
    }

    // die Datei: `pointSprings` immer geschrieben (Fassung 9), Hin- und Rueckweg; Fassung 8 ohne das Feld
    CHECK(kp::kBuildPlanVersion >= 9);
    REQUIRE(alsJson(plan).contains(QStringLiteral("pointSprings")));
    CHECK(alsJson(plan).value(QStringLiteral("pointSprings")).toArray().isEmpty());
    const QJsonObject json = alsJson(gefedert);
    CHECK(json.value(QStringLiteral("version")).toInt() == kp::kBuildPlanVersion);
    const QJsonArray liste = json.value(QStringLiteral("pointSprings")).toArray();
    REQUIRE(liste.size() == 3);
    for (const char* feld : {"x", "y", "stiffness", "lossFactor", "source"}) CHECK(liste.at(1).toObject().contains(QLatin1String(feld)));
    CHECK(liste.at(1).toObject().value(QStringLiteral("lossFactor")).toDouble() == 0.01);
    kp::BuildPlan zurueck;
    REQUIRE(fromJson(json, zurueck));
    CHECK(zurueck == gefedert);
    QJsonObject acht = json;
    acht.remove(QStringLiteral("pointSprings"));
    acht[QStringLiteral("version")] = 8;
    kp::BuildPlan alt;
    REQUIRE(fromJson(acht, alt));
    CHECK(alt.pointSprings.empty());
    CHECK(alt == plan);
    // der Abdruck haengt an den Federn
    CHECK(buildPlanFingerprint(gefedert) != buildPlanFingerprint(plan));
}
