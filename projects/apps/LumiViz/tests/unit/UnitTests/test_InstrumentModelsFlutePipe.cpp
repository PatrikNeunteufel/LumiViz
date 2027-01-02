/**
 ****************************************************************************************
 * @file   test_InstrumentModelsFlutePipe.cpp
 * @brief  Stage 38-7a: the filters of a flute behind its mouth (`InstrumentModels/woodwind/FlutePipe`);
 *         docs/modellierung/luftstrahl-rohr/2027-01-01_S331_rohr_und_strahl.md
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * Without a Qt application, without sound. The filters are compared with the tube they stand for, in the frequency domain.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/FlutePipe.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace jet = lumi::core_models::woodwind;

namespace
{

constexpr double kPi = std::numbers::pi;

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }

struct Case
{
    jet::Flute flute;
    jet::Fingering fingering;
};
/// Flute, alto flute and shakuhachi with every `step`-th fingering, six organ pipes.
std::vector<Case> cases(std::size_t step)
{
    std::vector<Case> c;
    for (const jet::Flute& f : {jet::flute(), jet::altoFlute(), jet::shakuhachi()})
        for (std::size_t i = 0; i < f.fingerings.size(); i += step) c.push_back({f, f.fingerings[i]});
    for (const int key : {36, 48, 60, 72, 84, 96})
    {
        const jet::Flute p = jet::organPipe(key);
        c.push_back({p, p.fingerings.front()});
    }
    return c;
}

/// What the jet sees with these filters: the tube behind the mass, the mass beside the resistance of its radiation.
Complex seen(const jet::PipeFilter& f, const jet::Mouth& mouth, double hz, const Air& air)
{
    const double perDensity = jet::lumpedMass(mouth), r = jet::radiationResistance(perDensity, air);
    const Complex x(0.0, 2.0 * kPi * hz * air.density * perDensity);
    return jet::pipeImpedance(f, hz) + x * r / (x + r);
}

/// The minimum of |impedance| nearest to `hz`, within a semitone.
template <class F>
double minimumNear(const F& impedance, double hz)
{
    double best = hz, least = 1e300;
    for (double c = -100.0; c <= 100.0; c += 0.5)
    {
        const double f = hz * std::exp2(c / 1200.0), z = std::abs(impedance(f));
        if (z < least) least = z, best = f;
    }
    return best;
}

}  // namespace

TEST_CASE("InstrumentModels 38-7a flute pipe: the filters have the minima of mouth and bore, at 96 and at 48 kHz")
{
    const std::vector<Case> all = cases(3);
    std::vector<double> off(all.size()), off48(all.size()), depth(all.size());
    lumi::core_models::parallelPer(all.size(), [&](std::size_t i) {
        const auto& [flute, g] = all[i];
        const Air air = airAt(flute.celsius);
        const auto low = jet::mouthModes(flute.mouth, jet::fingeredBore(flute, g), 40.0, 3000.0, air, 3.0, static_cast<std::size_t>(g.resonance));
        const double hz = low.back().hz;
        const jet::PipeFilter f = jet::flutePipeFilter(flute, g, air), at48 = jet::flutePipeFilter(flute, g, air, 48000);
        const double a = minimumNear([&](double x) { return seen(f, flute.mouth, x, air); }, hz);
        off[i] = cents(a, hz);
        off48[i] = cents(minimumNear([&](double x) { return seen(at48, flute.mouth, x, air); }, hz), hz);
        depth[i] = std::abs(seen(f, flute.mouth, a, air)) / std::abs(jet::mouthResponse(flute.mouth, jet::fingeredBore(flute, g), hz, air).impedance);
    });
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const std::string name = all[i].flute.name + " " + std::to_string(all[i].fingering.key);
        CAPTURE(name);
        CHECK(std::abs(off[i]) < 3.0);
        CHECK(std::abs(off48[i]) < 3.0);
        CHECK(depth[i] == doctest::Approx(1.0).epsilon(0.1));
    }
}

TEST_CASE("InstrumentModels 38-7a flute pipe: the reflection never returns more than it gets")
{
    for (const auto& [flute, g] : cases(9))
    {
        const std::string name = flute.name + " " + std::to_string(g.key);
        CAPTURE(name);
        for (const int rate : {48000, 96000})
        {
            CAPTURE(rate);
            const jet::PipeFilter f = jet::flutePipeFilter(flute, g, airAt(flute.celsius), rate);
            double most = 0.0;
            for (double hz = 5.0; hz < 0.5 * rate; hz *= 1.006) most = std::max(most, std::abs(firResponse(f.end.reflection, hz, f.rate)));
            CHECK(most < 1.0);
        }
    }
}

TEST_CASE("InstrumentModels 38-7a flute pipe: the sound outside is that of mouth, holes and end together")
{
    for (const auto& [flute, g] : cases(9))
    {
        const std::string name = flute.name + " " + std::to_string(g.key);
        const Air air = airAt(flute.celsius);
        const jet::PipeFilter f = jet::flutePipeFilter(flute, g, air);
        const Bore b = jet::fingeredBore(flute, g);
        for (const double hz : {300.0, 700.0, 1900.0, 4100.0, 9000.0})
        {
            CAPTURE(name);
            CAPTURE(hz);
            // per flow in the mouth, from the filters: forward wave per flow is zc/(1 − R)
            const double fromFilter =
                std::abs(firResponse(f.end.radiation, hz, f.rate) * f.end.zc / (1.0 - firResponse(f.end.reflection, hz, f.rate)));
            const TubeResponse t = jet::mouthResponse(flute.mouth, b, hz, air);
            const double direct = 0.5 * air.density * hz * radiatingFlow(t.flows, hz, air) * std::abs(t.impedance);
            CHECK(20.0 * std::log10(fromFilter / direct) == doctest::Approx(0.0).scale(0.5).epsilon(1.0));
        }
    }
}

TEST_CASE("InstrumentModels 38-7a flute pipe: divided at the thumb hole it is the same tube")
{
    jet::Flute f = jet::shakuhachi();
    f.divides = true;
    const Air air = airAt(f.celsius);
    for (const int key : {84, 85})
    {
        CAPTURE(key);
        const jet::Fingering& g = *jet::fingeringFor(f, key);
        REQUIRE(g.resonance == 2);
        const jet::PipeFilter divided = jet::flutePipeFilter(f, g, air);
        REQUIRE(divided.divided.has_value());
        const Bore b = jet::fingeredBore(f, g);
        const double hz = jet::mouthModes(f.mouth, b, 40.0, 3000.0, air, 3.0, 2).back().hz;
        CHECK(std::abs(cents(minimumNear([&](double x) { return seen(divided, f.mouth, x, air); }, hz), hz)) < 10.0);
    }
}

TEST_CASE("InstrumentModels 38-7a flute pipe: one set per instrument, each fingering once; a rank has a pipe per key")
{
    const jet::FlutePipes flute(jet::flute()), rank(jet::PipeScale{}, 36, 96);
    CHECK(flute.at(59) == nullptr);
    CHECK(flute.at(97) == nullptr);
    CHECK(rank.at(35) == nullptr);
    CHECK(rank.at(97) == nullptr);
    const auto* a = flute.at(72);
    REQUIRE(a != nullptr);
    CHECK(a->fingering->key == 72);
    CHECK(flute.at(72)->filter == a->filter);
    const std::vector<int> keys{60, 61, 62, 200, -3};
    rank.prepare(keys);
    REQUIRE(rank.at(60) != nullptr);
    CHECK(rank.at(60)->flute != rank.at(61)->flute);
}
