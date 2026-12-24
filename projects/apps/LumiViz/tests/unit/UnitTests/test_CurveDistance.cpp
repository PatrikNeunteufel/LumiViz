/**
 ****************************************************************************************
 * @file   test_Kurvenabstand.cpp
 * @brief  Loop, Stufe 31d-7 B, 7.5.3: der Abstand der Kurven an Huellkurven von Hand
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S155: K3 a, K6 a, K6-1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Qt-Anwendung: die Huellkurven sind gerechnet (Abfall in dB, Schwebung zweier Moden
 * als |1 + r·e^(i2πft)|), daraus Kurven nach Schroeder und Autokovarianz wie in der Messung.
 *
 * - Gleiche Huellkurve, gleicher Abstand null — auch, wenn eine Seite weiter reicht (gekuerzt).
 * - Der Anteil Abklingen waechst stetig mit der Abweichung von T60.
 * - Der Anteil Schwebung waechst stetig mit der Abweichung der Schwebungsfrequenz und hat ein Minimum
 *   (SM4 a: keine Schwellen, an denen eine Suche haengen bleibt).
 * - Gewicht nach dem Fall der Kurve; die Taste gewichtet gemittelt.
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

/// Eine Huellkurve von Hand: Abfall mit `t60` ab Rahmen 0, dazu eine Schwebung (zweite Mode `r`-mal so laut,
/// `schwebungHz` daneben), `rahmen` Rahmen; Boden weit darunter; Bereich [`von`, `bis`).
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
        CHECK(same.endPoint == 160);  // 800 Rahmen = 8 s = 160 Punkte
        CHECK(same.fromPoint == 2);           // Rahmen 10 → der erste Rasterpunkt ab 0,1 s
        CHECK(same.points == 160 - 20 - 2);  // bis 1 s vor dem Ende

        const PartialCurves longer = curvesOf(envelope(4.0, 0.3, 1.0, 1000, 10, 1000));
        const CurveDistance shortened = curveDistance(longer, s);
        REQUIRE(shortened.valid);
        MESSAGE("model reaching further, truncated: decay " << shortened.decayDb << " dB");
        CHECK(shortened.endPoint == 160);
        CHECK(shortened.decayDb < 0.05);  // das Ende liegt auf dem Raster bis zu einem Punkt verschieden
        // spaeterer Anfang des Modells: neu bezogen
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
        // die Tiefe ebenso: r 0,3 … 0,7
        std::vector<double> t;
        for (double r = 0.3; r <= 0.701; r += 0.05) t.push_back(curveDistance(curvesOf(envelope(10.0, r, 1.0, 1000, 10, 900)), s).beatingDb);
        CHECK(std::min_element(t.begin(), t.end()) - t.begin() == 4);  // 0,5
    }
}

TEST_CASE("Loop curve distance S156 missing curve of the model (RV1 a)")
{
    // Salamander: T60 4 s ueber 8 s; das Modell faellt immer schneller, zuletzt fehlt ihm die Kurve
    const PartialCurves s = curvesOf(envelope(4.0, 0.0, 1.0, 1000, 10, 800));
    std::vector<double> d;
    for (const double t60 : {4.0, 2.0, 1.0, 0.5, 0.25, 0.1, 0.05})
        d.push_back(curveDistance(curvesOf(envelope(t60, 0.0, 1.0, 1000, 10, 800)), s).decayDb);
    const CurveDistance missing = curveDistance(PartialCurves{}, s);
    REQUIRE(missing.valid);
    MESSAGE("T60 4 … 0,05 s: " << d[0] << ", " << d[1] << ", " << d[2] << ", " << d[3] << ", " << d[4] << " … " << d.back()
                                << " dB; without a curve " << missing.decayDb << " dB");
    // waechst, bis das Modell schneller faellt als das Raster (0,05 s): ab T60 0,25 s gleich dem Fall ohne Kurve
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
    // nie billiger als ein Modell mit Kurve, und ohne Sprung am Uebergang (T60 0,5 s liegt 0,05 dB darunter)
    for (const double x : d) CHECK(missing.decayDb >= x - 1e-9);
    CHECK(missing.decayDb - d[3] < 0.5);
    // dasselbe Gewicht wie mit Kurve
    CHECK(missing.weight == doctest::Approx(curveDistance(s, s).weight).epsilon(0.05));
}

TEST_CASE("Loop curve distance 31d-7 B weight and key (7.5.3)")
{
    // Fall bis 1 s vor dem Ende: T60 20 s ueber 6 s Bereich faellt etwa 15 dB → Gewicht ≈ 0,25; T60 2 s faellt weit
    // ueber 60 dB → 1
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
    CurveDistance c;  // gilt nicht
    c.decayDb = 100.0;
    const std::optional<double> d = keyDistance({a, b, c});
    REQUIRE(d.has_value());
    CHECK(*d == doctest::Approx(std::sqrt(25.0 / 1.25)));
    CHECK_FALSE(keyDistance({c}).has_value());
}
