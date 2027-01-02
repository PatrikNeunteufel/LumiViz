/**
 ****************************************************************************************
 * @file   test_InstrumentModelsAirJet.cpp
 * @brief  Stage 38-7b: the jet across the mouth and its time step with the tube (`InstrumentModels/woodwind/AirJet`);
 *         docs/modellierung/luftstrahl-rohr/2027-01-01_S331_rohr_und_strahl.md
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * Without a Qt application, without sound. The comparison with the test bench of the jet is in `proben/2027-01-01_S331_kern_vergleich.cpp`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/AirJet.hpp"
#include "InstrumentModels/woodwind/FlutePipe.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace lumi::core_models;
namespace jet = lumi::core_models::woodwind;

namespace
{

constexpr double kPi = std::numbers::pi;

double keyHz(int key) { return 440.0 * std::exp2((key - 69) / 12.0); }

/// A flute as it is blown in the middle of its range; the mouth hole is half covered.
struct Blown
{
    int key;
    double pressurePa, openingM, way, aim;  // way: on the length after Fletcher 1975
};
std::vector<double> blow(const Blown& n, int rate, double seconds, bool stops = false)
{
    const jet::Flute f = jet::flute();
    const Air air = airAt(f.celsius);
    auto filter = std::make_shared<const jet::PipeFilter>(jet::flutePipeFilter(f, *jet::fingeringFor(f, n.key), air, rate));
    jet::JetRun run({0.5 * kPi * f.mouth.holeOutRadiusM * f.mouth.holeOutRadiusM, 50.0}, air, jet::Pipe(filter));
    jet::AirJet a{0.0, 0.1 * n.openingM, n.way * (1.8e-3 + 0.1 / std::sqrt(keyHz(n.key))), n.aim, std::min(1.0, n.openingM / 11.4e-3)};
    const std::size_t ms = static_cast<std::size_t>(rate / 1000), count = static_cast<std::size_t>(seconds * rate);
    std::vector<double> flow;
    run.move(a, 1.0, 0);
    for (std::size_t i = 0; i < count; ++i)
    {
        if (i % ms == 0)
        {
            const double t = static_cast<double>(i + ms) / rate;
            a.velocity = std::sqrt(2.0 * n.pressurePa / air.density) * std::min(1.0, t / 0.05);
            if (stops && t > 0.5 * seconds) a.velocity = 0.0;
            run.move(a, 1.0, ms);
        }
        run.step();
        flow.push_back(run.mouthFlow());
    }
    return flow;
}

/// Rising zeros of the last 0.2 s [Hz].
double pitchOf(const std::vector<double>& x, int rate)
{
    double first = -1.0, last = -1.0;
    int count = 0;
    double low1 = 0.0, low2 = 0.0;  // two low-passes take the upper partials away
    double before = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        low1 += 0.02 * (48000.0 / rate) * (x[i] - low1);
        low2 += 0.02 * (48000.0 / rate) * (low1 - low2);
        if (i + static_cast<std::size_t>(rate / 5) >= x.size() && before < 0.0 && low2 >= 0.0)
        {
            last = static_cast<double>(i) - low2 / (low2 - before);
            if (first < 0.0) first = last;
            else ++count;
        }
        before = low2;
    }
    return count > 0 ? count * rate / (last - first) : 0.0;
}
double levelOf(const std::vector<double>& x, std::size_t from, std::size_t to)
{
    double e = 0.0;
    for (std::size_t i = from; i < to; ++i) e += x[i] * x[i];
    return 10.0 * std::log10(e / static_cast<double>(to - from) + 1e-40);
}

}  // namespace

TEST_CASE("InstrumentModels 38-7b air jet: between the cells of the grid the response is that of the formula")
{
    for (const int rate : {48000, 96000})
    {
        const jet::JetResponses& all = jet::JetResponses::at(rate);
        CHECK(all.head() % 16 == 0);
        CHECK(all.tail() % 16 == 0);
        std::vector<double> h(all.length()), work(all.length());
        for (const double delayS : {0.00031, 0.00077, 0.00153, 0.0031})
            for (const double width : {0.095, 0.123, 0.19})
            {
                all.mix(delayS, width, h, work);
                // the formula itself on a long transform; what lies before time 0 is cut there as well
                const std::size_t n = std::size_t{1} << 15;
                std::vector<Complex> spectrum(n / 2 + 1);
                for (std::size_t k = 0; k <= n / 2; ++k)
                {
                    const double r = 2.0 * static_cast<double>(k) / static_cast<double>(n);
                    spectrum[k] = jet::JetResponses::displacement(delayS, width, std::max(0.5, static_cast<double>(k) * rate / static_cast<double>(n))) *
                                  (r > 0.8 ? 0.5 + 0.5 * std::cos(kPi * (r - 0.8) / 0.2) : 1.0);
                }
                spectrum.front() = spectrum.front().real();
                spectrum.back() = spectrum.back().real();
                const std::vector<double> direct = fixedFir(spectrum, n, all.head() + jet::JetResponses::kShared * all.tail());
                std::vector<double> whole(h.begin(), h.begin() + static_cast<std::ptrdiff_t>(all.head()));
                for (std::size_t k = all.head(); k < all.length(); ++k) whole.insert(whole.end(), jet::JetResponses::kShared, h[k]);
                REQUIRE(whole.size() == direct.size());
                for (const double strouhal : {0.1, 0.3, 0.5, 1.0, 1.5})  // periods that fit into the way
                {
                    CAPTURE(rate);
                    CAPTURE(delayS);
                    CAPTURE(width);
                    CAPTURE(strouhal);
                    const double hz = strouhal / delayS;
                    CHECK(std::abs(firResponse(whole, hz, rate) - firResponse(direct, hz, rate)) < 0.01 * std::abs(firResponse(direct, 0.3 / delayS, rate)));
                }
            }
    }
}

TEST_CASE("InstrumentModels 38-7b air jet: a flute speaks from silence in both registers, at 96 and at 48 kHz alike")
{
    for (const Blown& n : {Blown{62, 160.0, 8e-3, 1.0, 0.2}, Blown{69, 240.0, 8e-3, 1.0, 0.2}, Blown{79, 420.0, 7e-3, 1.0, 0.2}, Blown{84, 560.0, 7e-3, 1.0, 0.2}})
    {
        CAPTURE(n.key);
        const double full = pitchOf(blow(n, 96000, 0.6), 96000), half = pitchOf(blow(n, 48000, 0.6), 48000);
        CHECK(std::abs(1200.0 * std::log2(full / keyHz(n.key))) < 80.0);
        CHECK(std::abs(1200.0 * std::log2(half / full)) < 8.0);
    }
}

TEST_CASE("InstrumentModels 38-7b air jet: without a jet the tone dies, and nothing blows up when the jet jumps")
{
    const std::vector<double> x = blow({69, 240.0, 8e-3, 1.0, 0.2}, 96000, 0.8, true);
    const double held = levelOf(x, 28800, 38400), after = levelOf(x, x.size() - 9600, x.size());
    CHECK(after < held - 60.0);
    // as hard as the time step can be driven: far beyond what anybody blows, at once
    const std::vector<double> y = blow({69, 20000.0, 12e-3, 0.5, 0.0}, 96000, 0.3);
    CHECK(std::all_of(y.begin(), y.end(), [](double v) { return std::isfinite(v) && std::abs(v) < 0.1; }));
}
