/**
 ****************************************************************************************
 * @file   test_LoopBodyEvaluation.cpp
 * @brief  Loop, stage 31c-5b: what the body carries per mode — value of the shape at the
 *         bridge points, damping, radiation weight after Rayleigh per listening point
 *         (docs/audio/Spielweisen_Konzept.md §4.1, decisions by Patrik S146–S148: KB1 a, BM6 a,
 *         PL31c-5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without a Qt application; only the Steinway reads its build plan.
 *
 * - Damping: α(f) = a f² + b f + c after RT-0425 Eq. 1, η = α/(2πf) in the measured range.
 * - Sampling: at a node exactly its value; polynomials up to the order of the element are
 *   reproduced exactly at arbitrary positions; a point outside is clamped.
 * - Rayleigh at the piston: a disc that moves as a whole, on the axis against the closed
 *   solution — in the near field too.
 * - The first mode of the simply supported test plate: value at two points against Navier
 *   (sin · sin), radiation in the far field against ρ/(2π) e^{−ikR}/R ∫φ dS.
 * - The Steinway D: every bridge point lies in the mesh; reports the time of the preparation.
 * - 31c-6, DM1 a: the mix of the loss factors (without own values exactly the law); on the
 *   test plate with two materials 2 Σ U_m = ω², shares with sum 1, the first mode half and
 *   half; the statistical part with the mean of the shares; every point of the Steinway has a
 *   material.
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

/// A shape that carries the value f(node) at every w, otherwise 0.
template <typename F>
std::vector<double> shapeFrom(const kp::PlateSystem& s, F f)
{
    std::vector<double> shape(static_cast<std::size_t>(s.k.n), 0.0);
    for (std::size_t q = 0; q < s.nodes.size(); ++q)
        if (const int g = s.free[3 * q]; g >= 0) shape[static_cast<std::size_t>(g)] = f(s.nodes[q]);
    return shape;
}

}  // namespace

TEST_CASE("Loop body 31c-5b Damping")
{
    const kp::Damping d;  // RT-0425 Gl. 1: a = 2·10⁻⁵, b = 0,07, c = 0
    CHECK(d.alpha(100.0) == doctest::Approx(0.2 + 7.0));
    CHECK(d.lossFactor(100.0) == doctest::Approx(0.072 / (2.0 * std::numbers::pi)));
    CHECK(d.lossFactor(1000.0) == doctest::Approx(0.09 / (2.0 * std::numbers::pi)));
    // in the measured range 1–3 % (Ege, Boutillon & Rebillat 2013) from 50 Hz to 5 kHz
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
        // a polynomial of degree k is reproduced exactly
        const auto f = [k](kp::Point2 p) { return 1.0 + 2.0 * p.x - p.y + (k >= 2 ? 3.0 * p.x * p.y : 0.0) + (k >= 3 ? p.y * p.y * p.x : 0.0); };
        const std::vector<double> shape = shapeFrom(s, f);
        for (const kp::Point2 p : {kp::Point2{0.123, 0.071}, kp::Point2{0.29, 0.19}, kp::Point2{0.01, 0.15}})
        {
            const kp::Sampling a = kp::sampling(s, element, p);
            CHECK(a.inMesh);
            CHECK(kp::valueAt(a, shape) == doctest::Approx(f(p)).epsilon(1e-10));
        }
        // at a node exactly its value
        const std::size_t q = s.nodes.size() / 2;
        const kp::Sampling atNode = kp::sampling(s, element, s.nodes[q]);
        CHECK(kp::valueAt(atNode, shape) == doctest::Approx(shape[static_cast<std::size_t>(s.free[3 * q])]).epsilon(1e-10));
        // outside: clamped, with distance
        const kp::Sampling outside = kp::sampling(s, element, {-0.05, 0.1});
        CHECK_FALSE(outside.inMesh);
        CHECK(outside.distance == doctest::Approx(0.05).epsilon(1e-9));
        CHECK(kp::valueAt(outside, shape) == doctest::Approx(f({0.0, 0.1})).epsilon(1e-10));
    }
}

TEST_CASE("Loop body 31c-5b Rayleigh piston")
{
    // a disc that moves as a whole with w = 1: on the axis at height z,
    // ∫ e^{−ikR}/R dS = 2π (e^{−ik√(z²+a²)} − e^{−ikz}) / (−ik), exactly (in the near field too)
    std::vector<kp::Point2> circle;
    const int corners = 256;
    const double radius = 0.1;
    for (int i = 0; i < corners; ++i)
    {
        const double w = 2.0 * std::numbers::pi * i / corners;
        circle.push_back({radius * std::cos(w), radius * std::sin(w)});
    }
    const double a = std::sqrt(kp::area(circle) / std::numbers::pi);  // radius of equal area
    const int k = 2;
    const kp::PlateSystem s = plate(circle, 0.015, k, 0.008, kp::SupportType::Free);
    const kp::Air air;
    std::vector<kp::ListeningPoint> places;
    for (const double z : {0.05, 0.2, 1.0}) places.push_back({"z" + std::to_string(z), {0.0, 0.0}, z, "Achse"});
    const kp::Evaluation evaluation(s, kp::LagrangeTriangle(k), {}, places, air);
    kp::Mode mode;
    mode.shape = shapeFrom(s, [](kp::Point2) { return 1.0; });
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
    // the same disc (w = 1), on the axis at height z. Without back side bit for bit as before;
    // with back side each point at distance r gets an additional path R' = (a − r) + 2h + √(a² + z²), with opposite
    // sign: at low frequency (k R' ≪ 1), ∫ dS/R' = 2π (C ln(C/c) − a) with c = 2h + √(a² + z²),
    // C = a + c; a shadow far below the frequency takes the back side out again.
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
    mode.shape = shapeFrom(s, [](kp::Point2) { return 1.0; });
    mode.frequencyHz = 1.0;  // k R' at most 0.02: the phases drop out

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
        const kp::Evaluation on(s, kp::LagrangeTriangle(k), {}, places, air, {}, nullptr, {}, circle, back);
        const kp::ModeInBody m = on.values(mode);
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
            CHECK(std::abs(m.radiation[h]) < std::abs(front.radiation[h]));  // the short circuit takes away
            CHECK(std::abs(m.radiation[h].real() - target) < 1e-2 * std::abs(target));
            CHECK(std::abs(m.radiation[h].imag()) < 1e-2 * std::abs(target));
        }
    }
    SUBCASE("shadow far below the frequency: the back side drops out")
    {
        const kp::BackSide back{0.05, 1e-9, "Test"};
        const kp::Evaluation on(s, kp::LagrangeTriangle(k), {}, places, air, {}, nullptr, {}, circle, back);
        const kp::ModeInBody m = on.values(mode);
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
    // simply supported 0.3 × 0.2 m, 8 mm spruce, k = 3: the first mode is sin(πx/a) sin(πy/b),
    // normalized with respect to M with the amplitude √(4/(ρhab)) (the rotary inertia changes that by per mille)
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
        job.toHz = 400.0;  // Navier: f11 about 300 Hz, f21 about 500 Hz
        std::vector<kp::ModeInBody> modes;
        job.perMode = [&](const kp::Mode& mode) { modes.push_back(evaluation.values(mode)); };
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

        // Far field: G ≈ ρ/(2π) e^{−ikR}/R ∫φ dS, ∫ sin·sin = 4ab/π² (sign as at the center)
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
    // without shares, without own loss factors: exactly the law, bit for bit
    CHECK(kp::lossFactorFromShares(law, f, {}, {}) == law.lossFactor(f));
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {0.0, 0.0}) == law.lossFactor(f));
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {}) == law.lossFactor(f));
    // entirely in one material with its own value: that value
    CHECK(kp::lossFactorFromShares(law, f, {0.0, 1.0}, {0.0, 1.0e-3}) == doctest::Approx(1.0e-3).epsilon(1e-12));
    // mixed: the mean, weighted with the shares
    const double target = 0.3 * law.lossFactor(f) + 0.7 * 1.0e-3;
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {0.0, 1.0e-3}) == doctest::Approx(target).epsilon(1e-12));
    CHECK(kp::lossFactorFromShares(law, f, {0.3, 0.7}, {0.02, 1.0e-3}) == doctest::Approx(0.3 * 0.02 + 0.7 * 1.0e-3).epsilon(1e-12));
}

TEST_CASE("Loop body 31c-6 Damping per material: strain energy on the test plate")
{
    // simply supported 0.3 × 0.2 m, 8 mm spruce, k = 3; left of x = 0.15 material 0, right of it material 1 —
    // both the same spruce, only named differently: the modes stay those of the plate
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
    const std::vector<double> loss = {0.0, 1.0e-3};  // "glass" on the right, the law on the left
    const kp::Evaluation with(s, element, {}, {}, {}, {}, &energy, loss);
    const kp::Evaluation without(s, element, {}, {}, {}, {}, &energy, {0.0, 0.0});

    std::vector<kp::Mode> modes;
    kp::EigenJob job;
    job.k = &s.k;
    job.m = &s.m;
    job.toHz = 1500.0;  // the first modes (Navier: f11 about 300 Hz)
    job.perMode = [&](const kp::Mode& mode) { modes.push_back(mode); };
    const kp::EigenResult result = kp::eigenSolvers().front()->solve(job);
    REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
    REQUIRE(modes.size() >= 4);

    for (const kp::Mode& mode : modes)
    {
        CAPTURE(mode.frequencyHz);
        // 2 Σ U_m = φᵀ K φ = ω² (the shape is normalized with respect to M) — the same energy as K
        const std::vector<double> u = energy.perMaterial(mode.shape);
        REQUIRE(u.size() == 2);
        const double omega = 2.0 * std::numbers::pi * mode.frequencyHz;
        CHECK(2.0 * (u[0] + u[1]) == doctest::Approx(omega * omega).epsilon(1e-6));  // up to the residual of the solver
        CHECK(u[0] > 0.0);
        CHECK(u[1] > 0.0);
        const kp::ModeInBody m = with.values(mode);
        REQUIRE(m.materialShare.size() == 2);
        CHECK(m.materialShare[0] + m.materialShare[1] == doctest::Approx(1.0).epsilon(1e-12));
        CHECK(m.lossFactor == doctest::Approx(kp::lossFactorFromShares(kp::Damping{}, mode.frequencyHz, m.materialShare, loss))
                                     .epsilon(1e-12));
        // without own loss factors: exactly the law
        CHECK(without.values(mode).lossFactor == kp::Damping{}.lossFactor(mode.frequencyHz));
    }
    // the first mode (sin · sin) is symmetric about the center: half left, half right
    const kp::ModeInBody first = with.values(modes.front());
    CHECK(first.materialShare[0] == doctest::Approx(0.5).epsilon(0.01));
    const double target = 0.5 * kp::Damping{}.lossFactor(modes.front().frequencyHz) + 0.5 * 1.0e-3;
    CHECK(first.lossFactor == doctest::Approx(target).epsilon(0.01));
    MESSAGE("first mode ", modes.front().frequencyHz, " Hz: shares ", first.materialShare[0], " / ", first.materialShare[1],
            ", eta ", first.lossFactor, " (law ", kp::Damping{}.lossFactor(modes.front().frequencyHz), ")");

    // the statistical part takes the mean of the shares in the band and the same loss factors
    std::vector<kp::ModeInBody> evaluated;
    for (const kp::Mode& mode : modes) evaluated.push_back(with.values(mode));
    while (evaluated.size() < 12) evaluated.push_back(evaluated.back());  // the estimate needs ten in the band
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
    // every point of the plate has a material of the build plan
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
