/**
 ****************************************************************************************
 * @file   test_CurveDistance.cpp
 * @brief  Loop, stage 31d-7 B, 7.5.3: the distance of the curves on envelopes made by hand
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S155: K3 a, K6 a, K6-1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a Qt application: the envelopes are computed (falloff in dB, beating of two modes
 * as |1 + r·e^(i2πft)|), and from them curves according to Schroeder and autocovariance as in the measurement.
 *
 * - Same envelope, distance zero — even if one side reaches further (shortened).
 * - The decay share grows steadily with the deviation of T60.
 * - The beating share grows steadily with the deviation of the beating frequency and has a minimum
 *   (SM4 a: no thresholds on which a search gets stuck).
 * - Weight according to the fall of the curve; the key averaged with weights.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/CurveDistance.hpp"

#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

using namespace lumi::measure;

namespace
{

constexpr double kStep = 0.01;

/// An envelope made by hand: falloff with `t60` from frame 0, plus a beating (second mode `r` times as loud,
/// `beatingHz` beside it), `frame` frames; floor far below; range [`from`, `to`).
Partial envelope(double t60, double r, double beatingHz, std::size_t frame, std::size_t from, std::size_t to)
{
    Partial t;
    t.k = 1;
    for (std::size_t i = 0; i < frame; ++i)
    {
        const double time = static_cast<double>(i) * kStep;
        const std::complex<double> z = 1.0 + r * std::polar(1.0, 2.0 * std::numbers::pi * beatingHz * time);
        t.levelDb.push_back(-60.0 * time / t60 + 20.0 * std::log10(std::abs(z)));
        t.floorDb.push_back(-250.0);
    }
    t.rangeFrom = from;
    t.rangeTo = to;
    return t;
}

PartialCurves curvesOf(const Partial& t)
{
    PartialCurves k;
    k.detected = true;
    k.rangeFrom = t.rangeFrom;
    k.rangeTo = t.rangeTo;
    k.curve = schroederCurve(t, kStep, t.rangeFrom, t.rangeTo);
    k.covariance = autocovariance(t, kStep, t.rangeFrom, t.rangeTo);
    return k;
}

}  // namespace

TEST_CASE("Loop curve distance 31d-7 B equal; truncated; continuous (7.5.3)")
{
    SUBCASE("equal envelope: distance zero; if the model reaches further it is truncated")
    {
        const PartialCurves s = curvesOf(envelope(4.0, 0.3, 1.0, 1000, 10, 800));
        const CurveDistance same = curveDistance(s, s);
        REQUIRE(same.valid);
        CHECK(same.decayDb == doctest::Approx(0.0).scale(1e-12));
        CHECK(same.beatingDb == doctest::Approx(0.0).scale(1e-12));
        CHECK(same.endPoint == 160);  // 800 frames = 8 s = 160 points
        CHECK(same.fromPoint == 2);           // frame 10 → the first grid point from 0.1 s
        CHECK(same.points == 160 - 20 - 2);  // up to 1 s before the end

        const PartialCurves longer = curvesOf(envelope(4.0, 0.3, 1.0, 1000, 10, 1000));
        const CurveDistance shortened = curveDistance(longer, s);
        REQUIRE(shortened.valid);
        MESSAGE("model reaching further, truncated: decay " << shortened.decayDb << " dB");
        CHECK(shortened.endPoint == 160);
        CHECK(shortened.decayDb < 0.05);  // the end lies on the grid, differing by up to one point
        // later start of the model: referenced anew
        const PartialCurves later = curvesOf(envelope(4.0, 0.3, 1.0, 1000, 60, 800));
        const CurveDistance related = curveDistance(later, s);
        REQUIRE(related.valid);
        CHECK(related.fromPoint == 12);
        CHECK(related.decayDb < 0.05);
    }
    SUBCASE("decay share grows continuously with T60; minimum at the target")
    {
        const PartialCurves s = curvesOf(envelope(4.0, 0.0, 1.0, 1000, 10, 800));
        std::vector<double> d;
        for (double t60 = 3.0; t60 <= 5.01; t60 += 0.1) d.push_back(curveDistance(curvesOf(envelope(t60, 0.0, 1.0, 1000, 10, 800)), s).decayDb);
        const auto minimum = static_cast<std::size_t>(std::min_element(d.begin(), d.end()) - d.begin());
        MESSAGE("T60 3 … 5 s: decay " << d.front() << " … " << d[minimum] << " … " << d.back() << " dB");
        CHECK(minimum == 10);  // 4,0 s
        for (std::size_t i = 1; i < d.size(); ++i)
        {
            CAPTURE(i);
            if (i <= minimum)
                CHECK(d[i] < d[i - 1]);
            else
                CHECK(d[i] > d[i - 1]);
        }
    }
    SUBCASE("beating share grows continuously with the beating frequency; minimum at the target")
    {
        const PartialCurves s = curvesOf(envelope(10.0, 0.5, 1.0, 1000, 10, 900));
        std::vector<double> d;
        for (double f = 0.8; f <= 1.201; f += 0.02) d.push_back(curveDistance(curvesOf(envelope(10.0, 0.5, f, 1000, 10, 900)), s).beatingDb);
        const auto minimum = static_cast<std::size_t>(std::min_element(d.begin(), d.end()) - d.begin());
        double largestStep = 0.0;
        for (std::size_t i = 1; i < d.size(); ++i) largestStep = std::max(largestStep, std::abs(d[i] - d[i - 1]));
        MESSAGE("beating 0.8 … 1.2 Hz: " << d.front() << " … " << d[minimum] << " … " << d.back() << " dB, largest step "
                                             << largestStep);
        CHECK(minimum == 10);  // 1,0 Hz
        for (std::size_t i = 1; i < d.size(); ++i)
        {
            CAPTURE(i);
            if (i <= minimum)
                CHECK(d[i] < d[i - 1]);
            else
                CHECK(d[i] > d[i - 1]);
        }
        // the depth likewise: r 0.3 … 0.7
        std::vector<double> t;
        for (double r = 0.3; r <= 0.701; r += 0.05) t.push_back(curveDistance(curvesOf(envelope(10.0, r, 1.0, 1000, 10, 900)), s).beatingDb);
        CHECK(std::min_element(t.begin(), t.end()) - t.begin() == 4);  // 0,5
    }
}

TEST_CASE("Loop curve distance S156 missing curve of the model (RV1 a)")
{
    // Salamander: T60 4 s over 8 s; the model falls faster and faster, in the end it lacks the curve
    const PartialCurves s = curvesOf(envelope(4.0, 0.0, 1.0, 1000, 10, 800));
    std::vector<double> d;
    for (const double t60 : {4.0, 2.0, 1.0, 0.5, 0.25, 0.1, 0.05})
        d.push_back(curveDistance(curvesOf(envelope(t60, 0.0, 1.0, 1000, 10, 800)), s).decayDb);
    const CurveDistance missing = curveDistance(PartialCurves{}, s);
    REQUIRE(missing.valid);
    MESSAGE("T60 4 … 0,05 s: " << d[0] << ", " << d[1] << ", " << d[2] << ", " << d[3] << ", " << d[4] << " … " << d.back()
                                << " dB; without a curve " << missing.decayDb << " dB");
    // grows until the model falls faster than the grid (0.05 s): from T60 0.25 s equal to the case without a curve
    for (std::size_t i = 1; i <= 3; ++i)
    {
        CAPTURE(i);
        CHECK(d[i] > d[i - 1]);
    }
    for (std::size_t i = 4; i < d.size(); ++i)
    {
        CAPTURE(i);
        CHECK(d[i] == doctest::Approx(missing.decayDb).epsilon(1e-9));
    }
    // never cheaper than a model with a curve, and without a jump at the transition (T60 0.5 s lies 0.05 dB below)
    for (const double x : d) CHECK(missing.decayDb >= x - 1e-9);
    CHECK(missing.decayDb - d[3] < 0.5);
    // the same weight as with a curve
    CHECK(missing.weight == doctest::Approx(curveDistance(s, s).weight).epsilon(0.05));
}

TEST_CASE("Loop curve distance 31d-7 B weight and key (7.5.3)")
{
    // Fall up to 1 s before the end: T60 20 s over a range of 6 s falls about 15 dB → weight ≈ 0.25; T60 2 s falls far
    // more than 60 dB → 1
    const PartialCurves flat = curvesOf(envelope(20.0, 0.0, 1.0, 800, 10, 700));
    const PartialCurves steep = curvesOf(envelope(2.0, 0.0, 1.0, 800, 10, 700));
    const CurveDistance af = curveDistance(flat, flat);
    const CurveDistance as = curveDistance(steep, steep);
    MESSAGE("weight flat " << af.weight << ", steep " << as.weight);
    CHECK(af.weight > 0.1);
    CHECK(af.weight < 0.4);
    CHECK(as.weight == 1.0);

    CurveDistance a;
    a.valid = true;
    a.weight = 1.0;
    a.decayDb = 3.0;
    a.beatingDb = 4.0;
    CurveDistance b = a;
    b.weight = 0.25;
    b.decayDb = 0.0;
    b.beatingDb = 0.0;
    CurveDistance c;  // does not apply
    c.decayDb = 100.0;
    const std::optional<double> d = keyDistance({a, b, c});
    REQUIRE(d.has_value());
    CHECK(*d == doctest::Approx(std::sqrt(25.0 / 1.25)));
    CHECK_FALSE(keyDistance({c}).has_value());
}
