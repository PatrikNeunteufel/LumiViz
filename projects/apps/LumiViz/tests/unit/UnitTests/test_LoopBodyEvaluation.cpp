/**
 ****************************************************************************************
 * @file   test_LoopKoerperAuswertung.cpp
 * @brief  Loop, Stufe 31c-5b: was der Koerper je Mode traegt — Wert der Form an den
 *         Stegpunkten, Daempfung, Abstrahlgewicht nach Rayleigh je Hoerort
 *         (docs/audio/Spielweisen_Konzept.md §4.1, Entscheide Patrik S146–S148: KB1 a, BM6 a,
 *         PL31c-5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung; nur der Steinway liest seinen Bauplan.
 *
 * - Daempfung: α(f) = a f² + b f + c nach RT-0425 Gl. 1, η = α/(2πf) im gemessenen Bereich.
 * - Abtastung: an einem Knoten genau sein Wert; Polynome bis zur Ordnung des Elements werden
 *   an beliebigen Stellen genau wiedergegeben; ein Punkt ausserhalb wird geklemmt.
 * - Rayleigh am Kolben: eine Scheibe, die sich ganz bewegt, auf der Achse gegen die geschlossene
 *   Loesung — auch im Nahfeld.
 * - Die erste Mode der frei aufliegenden Pruefplatte: Wert an zwei Punkten gegen Navier
 *   (sin · sin), Abstrahlung im Fernfeld gegen ρ/(2π) e^{−ikR}/R ∫φ dS.
 * - Der Steinway D: jeder Stegpunkt liegt im Netz; meldet die Zeit der Vorbereitung.
 * - 31c-6, DM1 a: die Mischung der Verlustfaktoren (ohne eigene Werte genau das Gesetz); an der
 *   Pruefplatte mit zwei Werkstoffen 2 Σ U_m = ω², Anteile mit Summe 1, die erste Mode halb und
 *   halb; der statistische Teil mit dem Mittel der Anteile; jeder Punkt des Steinway hat einen
 *   Werkstoff.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/Statistics.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "InstrumentBody/StrainEnergy.hpp"
#include "loop/BodyBuildPlan.hpp"

#include <QtGlobal>

#include <chrono>
#include <cmath>
#include <complex>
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

kp::PlateSystem plate(const std::vector<kp::Point2>& outline, double edge, int k, double h, kp::SupportType supportType)
{
    kp::MeshJob job;
    job.outline = outline;
    job.edge = edge;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(job);
    REQUIRE(mesh.errorText.empty());
    const kp::Material mat = spruce();
    kp::PlateSystem s = kp::buildSystem(mesh, kp::LagrangeTriangle(k),
                                         [&](kp::Point2) {
                                             kp::Stiffness st = kp::rotated(mat, 0.0);
                                             st.h = h;
                                             return st;
                                         },
                                         supportType);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    return s;
}

/// Eine Form, die an jedem w den Wert f(Knoten) traegt, sonst 0.
template <typename F>
std::vector<double> shapeFrom(const kp::PlateSystem& s, F f)
{
    std::vector<double> form(static_cast<std::size_t>(s.k.n), 0.0);
    for (std::size_t q = 0; q < s.nodes.size(); ++q)
        if (const int g = s.free[3 * q]; g >= 0) form[static_cast<std::size_t>(g)] = f(s.nodes[q]);
    return form;
}

}  // namespace

TEST_CASE("Loop body 31c-5b Damping")
{
    const kp::Damping d;  // RT-0425 Gl. 1: a = 2·10⁻⁵, b = 0,07, c = 0
    CHECK(d.alpha(100.0) == doctest::Approx(0.2 + 7.0));
    CHECK(d.lossFactor(100.0) == doctest::Approx(0.072 / (2.0 * std::numbers::pi)));
    CHECK(d.lossFactor(1000.0) == doctest::Approx(0.09 / (2.0 * std::numbers::pi)));
    // im gemessenen Bereich 1–3 % (Ege, Boutillon & Rebillat 2013) von 50 Hz bis 5 kHz
    for (const double f : {50.0, 200.0, 1000.0, 3000.0, 5000.0})
    {
        CAPTURE(f);
        CHECK(d.lossFactor(f) > 0.01);
        CHECK(d.lossFactor(f) < 0.03);
    }
    CHECK(d.lossFactor(0.0) == 0.0);
}

TEST_CASE("Loop body 31c-5b Sampling")
{
    const std::vector<kp::Point2> rectangle = {{0.0, 0.0}, {0.3, 0.0}, {0.3, 0.2}, {0.0, 0.2}};
    for (const int k : {1, 2, 3})
    {
        CAPTURE(k);
        const kp::LagrangeTriangle element(k);
        const kp::PlateSystem s = plate(rectangle, 0.05, k, 0.008, kp::SupportType::Free);
        REQUIRE(s.elements.size() > 0);
        // ein Polynom vom Grad k wird genau wiedergegeben
        const auto f = [k](kp::Point2 p) { return 1.0 + 2.0 * p.x - p.y + (k >= 2 ? 3.0 * p.x * p.y : 0.0) + (k >= 3 ? p.y * p.y * p.x : 0.0); };
        const std::vector<double> form = shapeFrom(s, f);
        for (const kp::Point2 p : {kp::Point2{0.123, 0.071}, kp::Point2{0.29, 0.19}, kp::Point2{0.01, 0.15}})
        {
            const kp::Sampling a = kp::sampling(s, element, p);
            CHECK(a.inMesh);
            CHECK(kp::valueAt(a, form) == doctest::Approx(f(p)).epsilon(1e-10));
        }
        // an einem Knoten genau sein Wert
        const std::size_t q = s.nodes.size() / 2;
        const kp::Sampling atNode = kp::sampling(s, element, s.nodes[q]);
        CHECK(kp::valueAt(atNode, form) == doctest::Approx(form[static_cast<std::size_t>(s.free[3 * q])]).epsilon(1e-10));
        // ausserhalb: geklemmt, mit Abstand
        const kp::Sampling outside = kp::sampling(s, element, {-0.05, 0.1});
        CHECK_FALSE(outside.inMesh);
        CHECK(outside.distance == doctest::Approx(0.05).epsilon(1e-9));
        CHECK(kp::valueAt(outside, form) == doctest::Approx(f({0.0, 0.1})).epsilon(1e-10));
    }
}

TEST_CASE("Loop body 31c-5b Rayleigh piston")
{
    // eine Scheibe, die sich ganz mit w = 1 bewegt: auf der Achse in der Hoehe z ist
    // ∫ e^{−ikR}/R dS = 2π (e^{−ik√(z²+a²)} − e^{−ikz}) / (−ik), genau (auch im Nahfeld)
    std::vector<kp::Point2> circle;
    const int corners = 256;
    const double radius = 0.1;
    for (int i = 0; i < corners; ++i)
    {
        const double w = 2.0 * std::numbers::pi * i / corners;
        circle.push_back({radius * std::cos(w), radius * std::sin(w)});
    }
    const double a = std::sqrt(kp::area(circle) / std::numbers::pi);  // flaechengleicher Radius
    const int k = 2;
    const kp::PlateSystem s = plate(circle, 0.015, k, 0.008, kp::SupportType::Free);
    const kp::Air air;
    std::vector<kp::ListeningPoint> places;
    for (const double z : {0.05, 0.2, 1.0}) places.push_back({"z" + std::to_string(z), {0.0, 0.0}, z, "Achse"});
    const kp::Evaluation evaluation(s, kp::LagrangeTriangle(k), {}, places, air);
    kp::Mode mode;
    mode.form = shapeFrom(s, [](kp::Point2) { return 1.0; });
    for (const double f : {200.0, 2000.0, 8000.0})
    {
        mode.frequencyHz = f;
        const kp::ModeInBody m = evaluation.values(mode);
        REQUIRE(m.radiation.size() == places.size());
        const double wavenumber = 2.0 * std::numbers::pi * f / air.speedOfSound;
        const std::complex<double> i(0.0, 1.0);
        for (std::size_t h = 0; h < places.size(); ++h)
        {
            const double z = places[h].height;
            const std::complex<double> integral =
                2.0 * std::numbers::pi * (std::exp(-i * wavenumber * std::sqrt(z * z + a * a)) - std::exp(-i * wavenumber * z)) / (-i * wavenumber);
            const std::complex<double> target = air.density / (2.0 * std::numbers::pi) * integral;
            CAPTURE(f);
            CAPTURE(z);
            CHECK(std::abs(m.radiation[h] - target) < 2e-3 * std::abs(target));
        }
    }
}

TEST_CASE("Loop body HU4 Back side: piston without a baffle")
{
    // dieselbe Scheibe (w = 1), auf der Achse in der Hoehe z. Ohne Rueckseite Bit fuer Bit wie bisher;
    // mit Rueckseite kommt je Punkt im Abstand r ein Weg R' = (a − r) + 2h + √(a² + z²) dazu, mit umgekehrtem
    // Vorzeichen: bei tiefer Frequenz (k R' ≪ 1) ist ∫ dS/R' = 2π (C ln(C/c) − a) mit c = 2h + √(a² + z²),
    // C = a + c; ein Schatten weit unter der Frequenz nimmt die Rueckseite wieder heraus.
    std::vector<kp::Point2> circle;
    const int corners = 256;
    const double radius = 0.1;
    for (int i = 0; i < corners; ++i)
    {
        const double w = 2.0 * std::numbers::pi * i / corners;
        circle.push_back({radius * std::cos(w), radius * std::sin(w)});
    }
    const double a = std::sqrt(kp::area(circle) / std::numbers::pi);
    const int k = 2;
    const kp::PlateSystem s = plate(circle, 0.015, k, 0.008, kp::SupportType::Free);
    const kp::Air air;
    const std::vector<kp::ListeningPoint> places = {{"z0.05", {0.0, 0.0}, 0.05, "Achse"}, {"z0.2", {0.0, 0.0}, 0.2, "Achse"}};
    kp::Mode mode;
    mode.form = shapeFrom(s, [](kp::Point2) { return 1.0; });
    mode.frequencyHz = 1.0;  // k R' hoechstens 0,02: die Phasen fallen weg

    const kp::Evaluation baffle(s, kp::LagrangeTriangle(k), {}, places, air);
    const kp::ModeInBody front = baffle.values(mode);

    SUBCASE("back side off: like the baffle bit for bit")
    {
        const kp::Evaluation out(s, kp::LagrangeTriangle(k), {}, places, air, {}, nullptr, {}, circle, kp::BackSide{});
        const kp::ModeInBody m = out.values(mode);
        for (std::size_t h = 0; h < places.size(); ++h) CHECK(m.radiation[h] == front.radiation[h]);
    }
    SUBCASE("back side on: the short circuit at low frequency")
    {
        const double hDeep = 0.05;
        const kp::BackSide back{hDeep, 0.0, "Test"};
        const kp::Evaluation an(s, kp::LagrangeTriangle(k), {}, places, air, {}, nullptr, {}, circle, back);
        const kp::ModeInBody m = an.values(mode);
        for (std::size_t h = 0; h < places.size(); ++h)
        {
            const double z = places[h].height;
            const double c = 2.0 * hDeep + std::sqrt(a * a + z * z);
            const double large = a + c;
            const double frontExpected = 2.0 * std::numbers::pi * (std::sqrt(z * z + a * a) - z);
            const double backExpected = 2.0 * std::numbers::pi * (large * std::log(large / c) - a);
            const double target = air.density / (2.0 * std::numbers::pi) * (frontExpected - backExpected);
            CAPTURE(z);
            CHECK(backExpected > 0.0);
            CHECK(std::abs(m.radiation[h]) < std::abs(front.radiation[h]));  // der Kurzschluss nimmt
            CHECK(std::abs(m.radiation[h].real() - target) < 1e-2 * std::abs(target));
            CHECK(std::abs(m.radiation[h].imag()) < 1e-2 * std::abs(target));
        }
    }
    SUBCASE("shadow far below the frequency: the back side drops out")
    {
        const kp::BackSide back{0.05, 1e-9, "Test"};
        const kp::Evaluation an(s, kp::LagrangeTriangle(k), {}, places, air, {}, nullptr, {}, circle, back);
        const kp::ModeInBody m = an.values(mode);
        for (std::size_t h = 0; h < places.size(); ++h)
            CHECK(std::abs(m.radiation[h] - front.radiation[h]) < 1e-6 * std::abs(front.radiation[h]));
    }
    SUBCASE("the nearest edge point")
    {
        const kp::RimPoint r = kp::nearestRimPoint(circle, {0.03, 0.0});
        CHECK(std::abs(r.distance - (radius - 0.03)) < 1e-4);
        CHECK(std::abs(r.point.x - radius) < 1e-4);
        CHECK(std::abs(r.point.y) < 1e-3);
        const kp::RimPoint outer = kp::nearestRimPoint({{0.0, 0.0}, {1.0, 0.0}, {1.0, 1.0}, {0.0, 1.0}}, {0.5, 1.5});
        CHECK(outer.distance == doctest::Approx(0.5));
        CHECK(outer.point.x == doctest::Approx(0.5));
        CHECK(outer.point.y == doctest::Approx(1.0));
    }
}

TEST_CASE("Loop body 31c-5b First mode of the test plate")
{
    // frei aufliegend 0,3 × 0,2 m, 8 mm Fichte, k = 3: die erste Mode ist sin(πx/a) sin(πy/b),
    // bezueglich M normiert mit der Amplitude √(4/(ρhab)) (die Drehtraegheit aendert das um Promille)
    const double la = 0.3, lb = 0.2, h = 0.008, rho = 380.0;
    const kp::PlateSystem s = plate({{0.0, 0.0}, {la, 0.0}, {la, lb}, {0.0, lb}}, 0.04, 3, h, kp::SupportType::HingedAxisParallel);
    const std::vector<kp::BridgePoint> points = {{60, {la / 2, lb / 2}, "Mitte"}, {61, {la / 4, lb / 4}, "Viertel"}};
    const kp::ListeningPoint farPoint{"far", {la / 2, lb / 2}, 20.0, "Fernfeld"};
    const kp::Evaluation evaluation(s, kp::LagrangeTriangle(3), points, {farPoint});

    for (const auto& solver : kp::eigenSolvers())
    {
        CAPTURE(solver->name());
        kp::EigenJob job;
        job.k = &s.k;
        job.m = &s.m;
        job.toHz = 400.0;  // Navier: f11 rund 300 Hz, f21 rund 500 Hz
        std::vector<kp::ModeInBody> modes;
        job.jeMode = [&](const kp::Mode& mode) { modes.push_back(evaluation.values(mode)); };
        const kp::EigenResult result = solver->solve(job);
        REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
        REQUIRE(modes.size() == 1);
        const kp::ModeInBody& m = modes.front();
        REQUIRE(m.atBridgePoint.size() == 2);
        CHECK(evaluation.bridgePoints()[0].inMesh);

        const double amplitude = std::sqrt(4.0 / (rho * h * la * lb));
        CHECK(std::abs(m.atBridgePoint[0]) == doctest::Approx(amplitude).epsilon(0.01));
        CHECK(m.atBridgePoint[1] / m.atBridgePoint[0] == doctest::Approx(0.5).epsilon(1e-3));  // sin²(π/4)
        CHECK(m.lossFactor == doctest::Approx(kp::Damping{}.lossFactor(m.frequencyHz)));

        // Fernfeld: G ≈ ρ/(2π) e^{−ikR}/R ∫φ dS, ∫ sin·sin = 4ab/π² (Vorzeichen wie die Mitte)
        const kp::Air air;
        const double integral = std::copysign(amplitude * 4.0 * la * lb / (std::numbers::pi * std::numbers::pi), m.atBridgePoint[0]);
        const double wavenumber = 2.0 * std::numbers::pi * m.frequencyHz / air.speedOfSound;
        const std::complex<double> target =
            air.density / (2.0 * std::numbers::pi) * std::exp(std::complex<double>(0.0, -wavenumber * farPoint.height)) / farPoint.height * integral;
        REQUIRE(m.radiation.size() == 1);
        CHECK(std::abs(m.radiation[0] - target) < 0.01 * std::abs(target));
        MESSAGE(solver->name(), ": f1 ", m.frequencyHz, " Hz, phi(center) ", m.atBridgePoint[0], " (Navier ", amplitude, "), |G| ",
                std::abs(m.radiation[0]), " (", std::abs(target), ")");
    }
}

TEST_CASE("Loop Koerper 31c-5b Steinway D")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "start the test exe from the project root");
    REQUIRE(plan.listeningPoints.size() == 2);
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(kp::meshJob(plan, 1000.0));
    REQUIRE(mesh.errorText.empty());
    const kp::LagrangeTriangle element(2);
    const kp::PlateSystem s =
        kp::buildSystem(mesh, element, plan);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    const auto start = std::chrono::steady_clock::now();
    const kp::Evaluation evaluation(s, element, plan.bridgePoints, plan.listeningPoints);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    int inMesh = 0;
    double largestDistance = 0.0;
    for (const kp::Sampling& a : evaluation.bridgePoints())
    {
        inMesh += a.inMesh ? 1 : 0;
        largestDistance = std::max(largestDistance, a.distance);
    }
    MESSAGE("Steinway D (mesh up to 1 kHz, k = 2): ", inMesh, " of ", plan.bridgePoints.size(), " bridge points in the mesh, largest distance ",
            largestDistance * 1e3, " mm; preparation ", seconds, " s");
    CHECK(inMesh == static_cast<int>(plan.bridgePoints.size()));
}

TEST_CASE("Loop body 31c-6 Damping per material: the mixture")
{
    const kp::Damping law;
    const double f = 1234.5;
    // ohne Anteile, ohne eigene Verlustfaktoren: genau das Gesetz, Bit fuer Bit
    CHECK(kp::lossFactorFromShares(law, f, {}, {}) == law.lossFactor(f));
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {0.0, 0.0}) == law.lossFactor(f));
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {}) == law.lossFactor(f));
    // ganz in einem Werkstoff mit eigenem Wert: dieser Wert
    CHECK(kp::lossFactorFromShares(law, f, {0.0, 1.0}, {0.0, 1.0e-3}) == doctest::Approx(1.0e-3).epsilon(1e-12));
    // gemischt: das Mittel, gewichtet mit den Anteilen
    const double target = 0.3 * law.lossFactor(f) + 0.7 * 1.0e-3;
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {0.0, 1.0e-3}) == doctest::Approx(target).epsilon(1e-12));
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {0.02, 1.0e-3}) == doctest::Approx(0.3 * 0.02 + 0.7 * 1.0e-3).epsilon(1e-12));
}

TEST_CASE("Loop body 31c-6 Damping per material: strain energy on the test plate")
{
    // frei aufliegend 0,3 × 0,2 m, 8 mm Fichte, k = 3; links von x = 0,15 Werkstoff 0, rechts Werkstoff 1 —
    // beide dieselbe Fichte, nur anders benannt: die Moden bleiben die der Platte
    const double la = 0.3, lb = 0.2, h = 0.008;
    kp::MeshJob meshJob;
    meshJob.outline = {{0.0, 0.0}, {la, 0.0}, {la, lb}, {0.0, lb}};
    meshJob.edge = 0.04;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(meshJob);
    REQUIRE(mesh.errorText.empty());
    const kp::Material mat = spruce();
    const auto stiffness = [&](kp::Point2 p) {
        kp::Stiffness st = kp::rotated(mat, 0.0);
        st.h = h;
        st.material = p.x < la / 2 ? 0 : 1;
        return st;
    };
    const kp::LagrangeTriangle element(3);
    const kp::PlateSystem s = kp::buildSystem(mesh, element, stiffness, kp::SupportType::HingedAxisParallel);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    const kp::DeformationEnergy energy(s, element, stiffness, 2);
    CHECK(energy.materialCount() == 2);
    const std::vector<double> loss = {0.0, 1.0e-3};  // rechts „Glas", links das Gesetz
    const kp::Evaluation with(s, element, {}, {}, {}, {}, &energy, loss);
    const kp::Evaluation without(s, element, {}, {}, {}, {}, &energy, {0.0, 0.0});

    std::vector<kp::Mode> modes;
    kp::EigenJob job;
    job.k = &s.k;
    job.m = &s.m;
    job.toHz = 1500.0;  // die ersten Moden (Navier: f11 rund 300 Hz)
    job.jeMode = [&](const kp::Mode& mode) { modes.push_back(mode); };
    const kp::EigenResult result = kp::eigenSolvers().front()->solve(job);
    REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
    REQUIRE(modes.size() >= 4);

    for (const kp::Mode& mode : modes)
    {
        CAPTURE(mode.frequencyHz);
        // 2 Σ U_m = φᵀ K φ = ω² (die Form ist bezueglich M normiert) — dieselbe Energie wie K
        const std::vector<double> u = energy.perMaterial(mode.form);
        REQUIRE(u.size() == 2);
        const double omega = 2.0 * std::numbers::pi * mode.frequencyHz;
        CHECK(2.0 * (u[0] + u[1]) == doctest::Approx(omega * omega).epsilon(1e-6));  // bis auf den Rest des Loesers
        CHECK(u[0] > 0.0);
        CHECK(u[1] > 0.0);
        const kp::ModeInBody m = with.values(mode);
        REQUIRE(m.materialShare.size() == 2);
        CHECK(m.materialShare[0] + m.materialShare[1] == doctest::Approx(1.0).epsilon(1e-12));
        CHECK(m.lossFactor == doctest::Approx(kp::lossFactorFromShares(kp::Damping{}, mode.frequencyHz, m.materialShare, loss))
                                     .epsilon(1e-12));
        // ohne eigene Verlustfaktoren: genau das Gesetz
        CHECK(without.values(mode).lossFactor == kp::Damping{}.lossFactor(mode.frequencyHz));
    }
    // die erste Mode (sin · sin) liegt symmetrisch zur Mitte: halb links, halb rechts
    const kp::ModeInBody first = with.values(modes.front());
    CHECK(first.materialShare[0] == doctest::Approx(0.5).epsilon(0.01));
    const double target = 0.5 * kp::Damping{}.lossFactor(modes.front().frequencyHz) + 0.5 * 1.0e-3;
    CHECK(first.lossFactor == doctest::Approx(target).epsilon(0.01));
    MESSAGE("first mode ", modes.front().frequencyHz, " Hz: shares ", first.materialShare[0], " / ", first.materialShare[1],
            ", eta ", first.lossFactor, " (law ", kp::Damping{}.lossFactor(modes.front().frequencyHz), ")");

    // der statistische Teil nimmt das Mittel der Anteile im Band und dieselben Verlustfaktoren
    std::vector<kp::ModeInBody> evaluated;
    for (const kp::Mode& mode : modes) evaluated.push_back(with.values(mode));
    while (evaluated.size() < 12) evaluated.push_back(evaluated.back());  // zehn im Band braucht die Schaetzung
    const kp::StatisticalPart st =
        kp::estimate(evaluated, 0.0, 2000.0, 2000.0, 4000.0, kp::Damping{}, 7, loss);
    REQUIRE(st.materialShare.size() == 2);
    CHECK(st.materialShare[0] + st.materialShare[1] == doctest::Approx(1.0).epsilon(1e-12));
    for (const kp::ModeInBody& g : kp::drawModes(st))
    {
        CHECK(g.materialShare == st.materialShare);
        CHECK(g.lossFactor == kp::lossFactorFromShares(st.damping, g.frequencyHz, st.materialShare, loss));
    }
}

TEST_CASE("Loop body 31c-6 Damping per material: the Steinway D knows its materials")
{
    kp::BuildPlan plan;
    REQUIRE_MESSAGE(loadBuildPlan(QStringLiteral("asset/loop/instrument_bodies/steinway_d") + QLatin1String(kBuildPlanExtension), plan),
                    "start the test exe from the project root");
    REQUIRE(plan.materials.size() >= 2);
    // jeder Punkt der Platte hat einen Werkstoff des Bauplans
    int without = 0, plate = 0;
    for (double x = 0.05; x < 1.4; x += 0.05)
        for (double y = 0.05; y < 1.9; y += 0.05)
        {
            const kp::Stiffness st = kp::stiffnessAt(plan, {x, y});
            without += st.material < 0 || st.material >= static_cast<int>(plan.materials.size()) ? 1 : 0;
            plate += plan.materials[static_cast<std::size_t>(std::max(0, st.material))].name == plan.plate.material ? 1 : 0;
        }
    CHECK(without == 0);
    CHECK(plate > 0);
}
