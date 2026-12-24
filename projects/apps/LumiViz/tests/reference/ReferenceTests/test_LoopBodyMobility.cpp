/**
 ****************************************************************************************
 * @file   test_LoopBodyMobility.cpp
 * @brief  Loop, stage 31c-6: the mobility at the bridge from the modes — MAESSTRO Eq. 10 and 12,
 *         third-octave bands, modal density (docs/audio/Spielweisen_Konzept.md §4.1, decisions
 *         Patrik S149: PS1 a, KV1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without the engine, without a Qt application.
 *
 * - A single-mass oscillator (one mode): Y against the closed-form solution, |Y| at resonance
 *   1/(η ω0).
 * - Third-octave bands: centers after IEC 61260 (1 kHz, 1.25 kHz …), limits adjoin each other.
 * - The geometric mean (Eq. 12) of one mode against the sum in dB; the modal density in the band.
 * - A large thin aluminum plate (simply supported, η = 2 %): the mean of Re(Y) over a
 *   band of many modes against the characteristic mobility of the infinite plate
 *   1/(8 √(ρh D)) (MAESSTRO Eq. 11; Skudrzyk) — the mean-value theorem against which PS1 a checks.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/Mobility.hpp"
#include "InstrumentBody/Conversions.hpp"
#include "InstrumentBody/StrainEnergy.hpp"

#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

namespace kp = lumi::body;

TEST_CASE("Loop body 31c-6 mobility: a single-mass oscillator")
{
    kp::ModeInBody m;
    m.frequencyHz = 100.0;
    m.lossFactor = 0.02;
    m.atBridgePoint = {2.0};  // φ = 2 → modal mass 1/4 kg
    const std::vector<kp::ModeInBody> modes{m};
    const double w0 = 2.0 * std::numbers::pi * 100.0;
    for (const double f : {10.0, 99.0, 100.0, 101.0, 1000.0})
    {
        CAPTURE(f);
        const double w = 2.0 * std::numbers::pi * f;
        const std::complex<double> target = std::complex<double>(0.0, w) * 4.0 / std::complex<double>(w0 * w0 - w * w, 0.02 * w0 * w);
        const std::complex<double> actual = kp::mobility(modes, 0, f);
        CHECK(std::abs(actual - target) < 1e-12 * std::abs(target));
    }
    // at resonance real and |Y| = φ² / (η ω0)
    const std::complex<double> resonance = kp::mobility(modes, 0, 100.0);
    CHECK(std::abs(resonance.imag()) < 1e-12 * std::abs(resonance));
    CHECK(std::abs(resonance) == doctest::Approx(4.0 / (0.02 * w0)).epsilon(1e-12));
    CHECK(kp::mobilityDb(resonance) == doctest::Approx(20.0 * std::log10(4.0 / (0.02 * w0))).epsilon(1e-12));
    // a bridge point that the mode does not know has no mobility
    CHECK(kp::mobility(modes, 1, 100.0) == std::complex<double>(0.0, 0.0));
    // KQ35-2 a: if the mode moves the bridge at 60 degrees to the vertical, only φ cos 60° = φ / 2 carries vertically —
    // the mobility perpendicular to the top plate is a quarter; a mode only parallel to the top plate carries nothing
    kp::ModeInBody oblique = m;
    oblique.bridgeAngleDegrees = 60.0;
    CHECK(std::abs(kp::mobility({oblique}, 0, 100.0)) == doctest::Approx(std::abs(resonance) / 4.0).epsilon(1e-12));
    oblique.bridgeAngleDegrees = -90.0;
    CHECK(std::abs(kp::mobility({oblique}, 0, 100.0)) < 1e-30 * std::abs(resonance));
}

TEST_CASE("Loop body 31c-6 mobility: third-octave bands; mean and density")
{
    const auto bands = kp::thirdOctaveBands(100.0, 5000.0);
    REQUIRE(bands.size() == 18);  // 100, 125, 160 … 5000 Hz (computed centers 10^(n/10))
    CHECK(bands.front().centerHz == doctest::Approx(100.0));
    CHECK(bands.back().centerHz == doctest::Approx(std::pow(10.0, 3.7)));  // „5000 Hz" nominal
    for (std::size_t i = 0; i + 1 < bands.size(); ++i)
    {
        CHECK(bands[i].toHz == doctest::Approx(bands[i + 1].fromHz));
        CHECK(bands[i].toHz / bands[i].fromHz == doctest::Approx(std::pow(10.0, 0.1)));
    }
    // the geometric mean is the mean in dB
    kp::ModeInBody m;
    m.frequencyHz = 300.0;
    m.lossFactor = 0.05;
    m.atBridgePoint = {1.0, 0.5};
    const std::vector<kp::ModeInBody> modes{m};
    double sum = 0.0;
    for (double f = 25.0; f <= 5000.0; f += 1.0) sum += kp::mobilityDb(kp::mobility(modes, 1, f));
    CHECK(kp::meanMobilityDb(modes, 1) == doctest::Approx(sum / 4976.0).epsilon(1e-12));
    // half the shape → 6.02 dB less at every point, so also in the mean
    CHECK(kp::meanMobilityDb(modes, 0) - kp::meanMobilityDb(modes, 1) == doctest::Approx(20.0 * std::log10(4.0)).epsilon(1e-9));
    // the density: three modes in the band around 1 kHz
    std::vector<kp::ModeInBody> three;
    for (const double f : {900.0, 1000.0, 1100.0, 2000.0})
    {
        kp::ModeInBody k;
        k.frequencyHz = f;
        three.push_back(k);
    }
    const kp::ThirdOctaveBand kilo{1000.0, 1000.0 / std::pow(10.0, 0.05), 1000.0 * std::pow(10.0, 0.05)};
    CHECK(kp::bandDensity(three, kilo) == doctest::Approx(3.0 / (kilo.toHz - kilo.fromHz)));
}

TEST_CASE("Loop body 31c-6 mobility: large plate against the infinite one (mean value theorem)")
{
    // Aluminum 1.0 × 0.8 m, 1 mm, simply supported, k = 3, η = 2 %
    const double la = 1.0, lb = 0.8, h = 0.001;
    kp::Material alu;
    alu.name = "aluminium";
    alu.kind = kp::MaterialKind::Isotropic;
    alu.density = 2700.0;
    alu.ex = 70.0e9;
    alu.nuxy = 0.33;
    const double d = alu.ex * h * h * h / (12.0 * (1.0 - alu.nuxy * alu.nuxy));
    const double yc = 1.0 / (8.0 * std::sqrt(alu.density * h * d));  // MAESSTRO Gl. 11

    kp::MeshJob meshJob;
    meshJob.outline = {{0.0, 0.0}, {la, 0.0}, {la, lb}, {0.0, lb}};
    meshJob.edge = 0.03;
    const kp::Mesh mesh = kp::MeshProviderCdt().createMesh(meshJob);
    REQUIRE(mesh.errorText.empty());
    const auto stiffness = [&](kp::Point2) {
        kp::Stiffness st = kp::rotated(alu, 0.0);
        st.h = h;
        st.material = 0;
        return st;
    };
    const kp::LagrangeTriangle element(3);
    const kp::PlateSystem s = kp::buildSystem(mesh, element, stiffness, kp::SupportType::HingedAxisParallel);
    REQUIRE_MESSAGE(s.errorText.empty(), s.errorText);
    const kp::DeformationEnergy energy(s, element, stiffness, 1);
    // three points in the interior, far from the rim and from the lines of symmetry
    const std::vector<kp::BridgePoint> points = {{60, {0.37, 0.29}, "a"}, {61, {0.61, 0.47}, "b"}, {62, {0.29, 0.53}, "c"}};
    const kp::Evaluation evaluation(s, element, points, {}, {}, {}, &energy, {0.02});

    std::vector<kp::ModeInBody> modes;
    kp::EigenJob job;
    job.k = &s.k;
    job.m = &s.m;
    job.toHz = 1200.0;  // the band 300–1000 Hz and modes above it for the flank
    job.perMode = [&](const kp::Mode& mode) { modes.push_back(evaluation.values(mode)); };
    const kp::EigenResult result = kp::eigenSolvers().front()->solve(job);
    REQUIRE_MESSAGE(result.errorText.empty(), result.errorText);
    for (const kp::ModeInBody& m : modes) CHECK(m.lossFactor == doctest::Approx(0.02).epsilon(1e-9));

    // Mean of Re(Y) over 300–1000 Hz, per point and over all three
    double sum = 0.0;
    int number = 0;
    for (std::size_t j = 0; j < points.size(); ++j)
    {
        double re = 0.0;
        int n = 0;
        for (double f = 300.0; f <= 1000.0; f += 1.0, ++n) re += kp::mobility(modes, j, f).real();
        MESSAGE("Point ", points[j].source, ": mean Re(Y) ", re / n, " s/kg (infinite plate ", yc, ")");
        sum += re;
        number += n;
    }
    const double mean = sum / number;
    const kp::ThirdOctaveBand band{650.0, 300.0, 1000.0};
    MESSAGE(modes.size(), " modes up to 1200 Hz, density in the band ", kp::bandDensity(modes, band), " /Hz (asymptotic ",
            la * lb / 2.0 * std::sqrt(alu.density * h / d), "), mean Re(Y) ", mean, " against ", yc, " s/kg");
    CHECK(mean == doctest::Approx(yc).epsilon(0.15));
}
