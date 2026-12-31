/**
 ****************************************************************************************
 * @file   test_InstrumentModelsPipe.cpp
 * @brief  Stage 37-7a: the tube of a reed instrument per fingering in the time domain (`InstrumentModels/woodwind/Pipe`);
 *         docs/modellierung/rohrblatt-rohr/2026-12-30_S326_rohr_je_griff.md
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. The reference is the input impedance of the whole bore from the matrices
 * (`common/Tube`), which test_InstrumentModelsWoodwind checks against an independent calculation. All fingerings of all
 * instruments were swept once with the probe of the report; here a selection.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/common/WaveLoop.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

constexpr double kPi = std::numbers::pi;

double cents(double a, double b) { return 1200.0 * std::log2(a / b); }

std::vector<ImpedanceMode> peaks(const std::function<Complex(double)>& z, std::size_t count)
{
    return modesFromMagnitude([&](double hz) { return std::abs(z(hz)); }, 40.0, 1300.0, 4.0, count);
}

/// The complex amplitude of `x` at `hz` over whole periods from `from` on.
Complex amplitude(const std::vector<double>& x, std::size_t from, double hz)
{
    Complex sum = 0.0;
    for (std::size_t i = from; i < x.size(); ++i) sum += x[i] * std::polar(1.0, -2.0 * kPi * hz * static_cast<double>(i) / wood::kPipeRate);
    return 2.0 * sum / static_cast<double>(x.size() - from);
}

}  // namespace

TEST_CASE("InstrumentModels 37-7a tube response: one pass gives what impedance and flows give")
{
    const Air air = airAt(26.85);
    for (const wood::Woodwind& w : {wood::oboe(), wood::bassoon()})
        for (const double hz : {110.0, 930.0, 6100.0})
        {
            const Bore b = wood::fingeredBore(w, w.fingerings[6]);  // with the volume of the reed at the input
            const TubeResponse r = tubeResponse(b, hz, air);
            CAPTURE(hz);
            CHECK(std::abs(r.impedance / inputImpedance(b, hz, air) - 1.0) < 1e-8);
            CHECK(r.flows.size() == w.fingerings[6].open.size() + 1);
        }
}

TEST_CASE("InstrumentModels 37-7a pipe: the filters have the impedance of the whole bore and stay passive")
{
    const Air air = airAt(26.85);
    struct Row
    {
        wood::Woodwind w;
        std::vector<int> keys;
        double cents, percent;
    };
    // largest deviations over all fingerings of the first register at 96 kHz (report 37-7c §1): 0.1/0.2/0.2/0.3/0.6/2.3 cents, 0.1 to 4 % in height
    for (const Row& row : {Row{wood::clarinet(), {50, 60}, 0.5, 1.0}, Row{wood::sopranoSaxophone(), {59}, 1.0, 2.0}, Row{wood::altoSaxophone(), {57}, 1.0, 2.0},
                           Row{wood::tenorSaxophone(), {44, 51, 52}, 1.0, 2.0}, Row{wood::oboe(), {58, 72}, 1.0, 3.0}, Row{wood::bassoon(), {34, 40, 53}, 4.0, 5.0}})
        for (const int key : row.keys)
        {
            const std::string name = row.w.name;
            CAPTURE(name);
            CAPTURE(key);
            const wood::Fingering& f = *wood::fingeringFor(row.w, key);
            const wood::PipeFilter p = wood::pipeFilter(row.w, f, air);
            CHECK(!p.divided);
            const Bore b = wood::playedBore(row.w, f);
            const auto want = peaks([&](double hz) { return inputImpedance(b, hz, air); }, 4);
            const auto have = peaks([&](double hz) { return wood::pipeImpedance(p, hz); }, 4);
            REQUIRE(have.size() == want.size());
            for (std::size_t k = 0; k < want.size(); ++k)
            {
                CAPTURE(k);
                CHECK(std::abs(cents(have[k].hz, want[k].hz)) < row.cents);
                CHECK(std::abs(100.0 * (have[k].peak / want[k].peak - 1.0)) < row.percent);
            }
            double least = 1e9;
            for (double hz = 20.0; hz < 0.5 * wood::kPipeRate; hz += 23.0) least = std::min(least, (1.0 / wood::pipeImpedance(p, hz)).real());
            CHECK(least > 0.0);
        }
}

TEST_CASE("InstrumentModels 37-7a pipe: divided at the register hole the played resonance stays, without the jet")
{
    const Air air = airAt(26.85);
    // the series term of the hole is left out and its resistance is that at 400 Hz: the damped first resonance lies up to 25 % lower,
    // the played second one keeps its place. Soprano 75 and alto 68 stood 15 % off in height before the ringing ahead of time zero
    // was kept (`causalFir`, 37-7c)
    for (const auto& [w, key] : {std::pair{wood::clarinet(), 74}, std::pair{wood::clarinet(), 83}, std::pair{wood::clarinet(), 84}, std::pair{wood::sopranoSaxophone(), 75}, std::pair{wood::altoSaxophone(), 68},
                                 std::pair{wood::tenorSaxophone(), 60}, std::pair{wood::oboe(), 80}, std::pair{wood::bassoon(), 55}, std::pair{wood::bassoon(), 60}})
    {
        const std::string name = w.name;
        CAPTURE(name);
        CAPTURE(key);
        const wood::Fingering& f = *wood::fingeringFor(w, key);
        const auto n = static_cast<std::size_t>(f.resonance);
        REQUIRE(n == (w.name == "clarinet" && key > 82 ? 3U : 2U));
        const wood::PipeFilter p = wood::pipeFilter(w, f, air);
        REQUIRE(p.divided);
        const Bore b = wood::playedBore(w, f);
        CHECK(b.holes[wood::registerHole(b)].radiusM < 0.0016);
        const auto want = peaks([&](double hz) { return inputImpedance(b, hz, air); }, n);
        const auto have = peaks([&](double hz) { return wood::pipeImpedance(p, hz); }, n);
        REQUIRE(have.size() == n);
        CHECK(std::abs(cents(have[n - 1].hz, want[n - 1].hz)) < 3.0);
        CHECK(std::abs(have[n - 1].peak / want[n - 1].peak - 1.0) < 0.05);
    }
}

TEST_CASE("InstrumentModels 37-7a pipe: the time step has the impedance of its filters and the output of the matrices")
{
    const Air air = airAt(26.85);
    const auto play = [](const std::shared_ptr<const wood::PipeFilter>& filter, double hz, double flow, std::vector<double>& p, std::vector<double>& out) {
        wood::Pipe pipe(filter, 0.0);
        std::vector<double> forward;
        p.clear();
        for (int i = 0; i < wood::kPipeRate; ++i)
        {
            const double u = flow * std::sin(2.0 * kPi * hz * i / wood::kPipeRate);
            p.push_back(pipe.previous() + pipe.passThrough() * u);
            forward.push_back(pipe.after(u));
        }
        out = wood::soundOutside(*filter, forward);
    };
    std::vector<double> p, out;
    constexpr std::size_t kFrom = wood::kPipeRate / 2;
    for (const auto& [w, key] : {std::pair{wood::tenorSaxophone(), 50}, std::pair{wood::clarinet(), 74}})
    {
        const wood::Fingering& f = *wood::fingeringFor(w, key);
        const auto filter = std::make_shared<const wood::PipeFilter>(wood::pipeFilter(w, f, air));
        const Bore b = wood::playedBore(w, f);
        for (const double hz : {146.0, 330.0, 1244.0})
        {
            const std::string name = w.name;
            CAPTURE(name);
            CAPTURE(hz);
            play(filter, hz, 1e-6, p, out);
            const Complex z = amplitude(p, kFrom, hz) / Complex(0.0, -1e-6);
            CHECK(std::abs(z / wood::pipeImpedance(*filter, hz) - 1.0) < 1e-3);
            // the output against the matrices, per Pa at the input; the sound of the register hole itself is left out by design (at the
            // partials of the played notes at most 0.2 dB, below the played note, where the hole carries much flow, up to 4 dB)
            std::vector<OpeningFlow> flows = openingFlows(b, hz, air);
            if (filter->divided) std::erase_if(flows, [&](const OpeningFlow& o) { return o.hole == static_cast<int>(wood::registerHole(b)); });
            const double want = 0.5 * air.density * hz * radiatingFlow(flows, hz, air);
            const double level = 20.0 * std::log10(std::abs(amplitude(out, kFrom, hz)) / (std::abs(amplitude(p, kFrom, hz)) * want));
            CHECK(std::abs(level) < 0.5);
        }
    }
}

TEST_CASE("InstrumentModels 37-7a pipe: the jet in the register hole damps the first resonance more the louder it is")
{
    const Air air = airAt(26.85);
    const wood::Woodwind w = wood::clarinet();
    const wood::Fingering& f = *wood::fingeringFor(w, 74);
    const auto filter = std::make_shared<const wood::PipeFilter>(wood::pipeFilter(w, f, air));
    const double hz = peaks([&](double x) { return wood::pipeImpedance(*filter, x); }, 1).front().hz;
    const auto impedanceAt = [&](double flow, double loss) {
        wood::Pipe pipe(filter, loss);
        std::vector<double> p;
        for (int i = 0; i < wood::kPipeRate / 2; ++i)
        {
            const double u = flow * std::sin(2.0 * kPi * hz * i / wood::kPipeRate);
            p.push_back(pipe.previous() + pipe.passThrough() * u);
            pipe.after(u);
        }
        return std::abs(amplitude(p, wood::kPipeRate / 4, hz)) / flow;
    };
    const double linear = impedanceAt(1e-5, 0.0);
    CHECK(impedanceAt(1e-4, 0.0) == doctest::Approx(linear).epsilon(1e-6));
    CHECK(impedanceAt(1e-9, wood::kJetLoss) == doctest::Approx(linear).epsilon(1e-2));
    const double soft = impedanceAt(1e-5, wood::kJetLoss), loud = impedanceAt(1e-4, wood::kJetLoss);
    CHECK(soft < linear);
    CHECK(loud < 0.9 * soft);
}

TEST_CASE("InstrumentModels 37-7a pipe set: each fingering once, the same from any thread")
{
    const wood::PipeSet set(wood::clarinet());
    CHECK(set.at(20) == nullptr);
    const std::vector<int> keys = {50, 52, 74, 52, 20};
    set.prepare(keys);
    const auto a = set.at(52);
    REQUIRE(a != nullptr);
    CHECK(a == set.at(52));
    CHECK(set.at(74)->divided);
    const wood::PipeFilter alone = wood::pipeFilter(set.instrument(), *wood::fingeringFor(set.instrument(), 52));
    CHECK(alone.end.reflection == a->end.reflection);
    CHECK(alone.end.radiation == a->end.radiation);
}
