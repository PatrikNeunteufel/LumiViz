/**
 ****************************************************************************************
 * @file   test_InstrumentModelsFlutes.cpp
 * @brief  Stage 38-2: the mouth as the second open end and the bores of flute, alto flute, shakuhachi and organ pipe
 *         (`InstrumentModels/woodwind/Flutes`); docs/modellierung/luftstrahl-rohr/2027-01-01_S327_mund_griffe.md
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * Without a Qt application, without sound. The impedance of mouth and bore is compared with the same formulas written a second time
 * in Python (`proben/2027-01-01_S327_mund_bezug.py`), the physics with the balance of power. The comparison with measured
 * instruments is in the probes, because the measurements stay out of the repository.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/woodwind/Flutes.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace jet = lumi::core_models::woodwind;

namespace
{

constexpr double kPi = std::numbers::pi;

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }
double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

/// The minimum that the fingering counts to, against equal temperament [cents].
double tuning(const jet::Flute& f, const jet::Fingering& g)
{
    const auto m = jet::mouthModes(f.mouth, jet::fingeredBore(f, g), 40.0, 3000.0, airAt(f.celsius), 4.0, static_cast<std::size_t>(g.resonance));
    REQUIRE(m.size() == static_cast<std::size_t>(g.resonance));
    return cents(m.back().hz, keyHz(g.key));
}

}  // namespace

TEST_CASE("InstrumentModels 38-2 mouth: the impedance against the independent calculation in Python")
{
    struct Row
    {
        const char* name;
        int key;
        double hz, re, im;
    };
    // printed by proben/2027-01-01_S327_mund_bezug.py, with the half holes of the shakuhachi at 2.5 mm (FL26 a opens them per key)
    const Row rows[] = {
        {"flute", 60, 300.0, 6.956252e+04, 8.952663e+05},      {"flute", 60, 700.0, 5.190352e+06, -1.051789e+07},
        {"flute", 60, 1500.0, 7.431063e+06, 8.837095e+06},     {"flute", 60, 2900.0, 2.909232e+06, 9.214272e+05},
        {"flute", 76, 300.0, 6.501834e+04, -4.151454e+05},     {"flute", 76, 700.0, 9.162526e+04, 6.984222e+05},
        {"flute", 76, 1500.0, 3.438287e+05, 3.237120e+06},     {"flute", 76, 2900.0, 4.745031e+05, 3.123629e+06},
        {"flute", 94, 300.0, 1.073473e+06, 1.072937e+07},      {"flute", 94, 700.0, 6.795643e+04, 1.355894e+06},
        {"flute", 94, 1500.0, 1.922000e+05, 1.198534e+06},     {"flute", 94, 2900.0, 8.514561e+05, 3.743003e+06},
        {"alto_flute", 64, 300.0, 3.114628e+04, -2.827991e+05}, {"alto_flute", 64, 700.0, 4.455506e+04, 3.379189e+05},
        {"alto_flute", 64, 1500.0, 1.314903e+05, 1.722293e+06}, {"alto_flute", 64, 2900.0, 1.808027e+05, 3.007967e+06},
        {"shakuhachi", 62, 300.0, 4.744877e+04, 1.539336e+05}, {"shakuhachi", 62, 700.0, 1.509976e+05, 2.028598e+06},
        {"shakuhachi", 62, 1500.0, 2.090782e+05, 2.289330e+05}, {"shakuhachi", 62, 2900.0, 3.483156e+05, 3.963562e+06},
        {"shakuhachi", 66, 300.0, 7.161656e+04, -1.053827e+06}, {"shakuhachi", 66, 700.0, 1.471938e+05, -9.511983e+05},
        {"shakuhachi", 66, 1500.0, 4.281334e+05, -8.868243e+05}, {"shakuhachi", 66, 2900.0, 3.294862e+05, 3.940569e+06},
        {"shakuhachi", 81, 300.0, 1.868887e+05, -3.064917e+06}, {"shakuhachi", 81, 700.0, 1.752135e+06, 9.435191e+06},
        {"shakuhachi", 81, 1500.0, 2.345825e+05, 2.396506e+06}, {"shakuhachi", 81, 2900.0, 3.753959e+05, 3.394707e+06}};
    const Air air = airAt(26.85);
    const jet::Flute flutes[] = {jet::flute(), jet::altoFlute(), jet::shakuhachi()};
    for (const Row& r : rows)
    {
        const std::string name = r.name;
        const jet::Flute& f = *std::find_if(std::begin(flutes), std::end(flutes), [&](const jet::Flute& x) { return x.name == name; });
        const jet::Fingering* g = jet::fingeringFor(f, r.key);
        REQUIRE(g != nullptr);
        jet::Fingering old = *g;
        if (old.half >= 0) old.halfRadiusM = 2.5e-3;
        const Complex ref(r.re, r.im), z = jet::mouthResponse(f.mouth, jet::fingeredBore(f, old), r.hz, air).impedance;
        CAPTURE(name);
        CAPTURE(r.key);
        CAPTURE(r.hz);
        CHECK(std::abs(z - ref) < 5e-3 * std::abs(ref));
    }
}

TEST_CASE("InstrumentModels 38-2 mouth: without wall losses the power of the source leaves through mouth, open holes and end")
{
    const Air air = airAt(26.85);
    for (const jet::Flute& f : {jet::flute(), jet::shakuhachi(), jet::organPipe(60)})
        for (const std::size_t i : {std::size_t{0}, f.fingerings.size() / 2, f.fingerings.size() - 1})
            for (const double hz : {270.0, 900.0, 2100.0})
            {
                Bore b = jet::fingeredBore(f, f.fingerings[i]);
                b.losses = false;
                const std::string name = f.name;
                CAPTURE(name);
                CAPTURE(i);
                CAPTURE(hz);
                const TubeResponse r = jet::mouthResponse(f.mouth, b, hz, air);
                CHECK(r.flows.size() == f.fingerings[i].open.size() + 2);
                CHECK(r.flows.front().hole == jet::kMouthOpening);
                const double omega = 2.0 * kPi * hz;
                double out = 0.0;
                for (const OpeningFlow& o : r.flows)
                {
                    double resistance = omega * omega * air.density / (4.0 * kPi * air.speedOfSound);  // the mouth
                    if (o.hole == -1) resistance = terminationImpedance(b, hz, air).real();
                    if (o.hole >= 0)
                    {
                        const ToneHole& h = b.holes[static_cast<std::size_t>(o.hole)];
                        resistance = (1.0 / toneHoleMatrix(h, radiusAt(b, h.positionM), hz, air, false).c).real();
                    }
                    out += std::norm(o.flow) * resistance;
                }
                CHECK(out == doctest::Approx((1.0 / r.impedance).real()).epsilon(1e-6));
            }
}

TEST_CASE("InstrumentModels 38-2 mouth: the formulas for window, pipe mouth and pad at known values")
{
    // alto recorder of Ernoult & Fabre 2017 Tab. 1: 195 kg/m^4 in their Fig. 10 (read by eye, +-10), ρ = 1.2
    CHECK(1.2 * jet::windowMass(15.0 * kPi / 180.0, 5.6e-3, 8.8e-3, 12.2e-3, 4.45e-3) == doctest::Approx(195.0).epsilon(0.06));
    // the principal of Castellengo 1999: diameter 28, mouth 20.5 x 5 mm; 49 mm as length of the bore
    CHECK(jet::pipeMouthMass(0.014, 20.5e-3, 5e-3) * kPi * 0.014 * 0.014 == doctest::Approx(0.049).epsilon(0.02));
    // a pad that hangs lower adds more, a hole in the pad takes away
    CHECK(jet::padLength(7.1e-3, 9.5e-3, 0.0, 2e-3) > jet::padLength(7.1e-3, 9.5e-3, 0.0, 3e-3));
    CHECK(jet::padLength(7.1e-3, 9.5e-3, 3.4e-3, 2.5e-3) < jet::padLength(7.1e-3, 9.5e-3, 0.0, 2.5e-3));
}

TEST_CASE("InstrumentModels 38-2 flutes: every fingering has its resonance near the key")
{
    const auto check = [](const jet::Flute& f, int first, int last, double low, double high) {
        const std::string name = f.name;
        CAPTURE(name);
        REQUIRE(f.fingerings.size() == static_cast<std::size_t>(last - first + 1));
        for (std::size_t i = 0; i < f.fingerings.size(); ++i)
        {
            const jet::Fingering& g = f.fingerings[i];
            CAPTURE(g.key);
            CHECK(g.key == first + static_cast<int>(i));
            const double c = tuning(f, g);
            CHECK(c > low);
            CHECK(c < high);
        }
    };
    // the resonance rises against the scale with the key; the lips follow, tuned per key later (38-4)
    check(jet::flute(), 60, 96, -52.0, 52.0);
    check(jet::altoFlute(), 55, 91, -50.0, 55.0);
    // the head of the player brings down the half holes (meri)
    check(jet::shakuhachi(), 62, 86, -55.0, 85.0);
}

TEST_CASE("InstrumentModels 38-2 organ pipe: length and dimensions follow the key")
{
    for (const int key : {36, 60, 84, 96})
    {
        const jet::Flute p = jet::organPipe(key);
        CAPTURE(key);
        CHECK(std::abs(tuning(p, p.fingerings.front())) < 0.5);
    }
    jet::PipeScale normal, narrow;
    normal.narrowerByKeys = 0.0;
    narrow.narrowerByKeys = 4.0;
    const Section wide = jet::organPipe(48, normal).bore.sections.front(), slim = jet::organPipe(48, narrow).bore.sections.front();
    CHECK(wide.radiusInM == doctest::Approx(0.5 * 0.1555 * std::exp2(-12.0 / 16.0)));
    CHECK(slim.radiusInM == doctest::Approx(jet::organPipe(52, normal).bore.sections.front().radiusInM));
    CHECK(slim.lengthM > wide.lengthM);
}
