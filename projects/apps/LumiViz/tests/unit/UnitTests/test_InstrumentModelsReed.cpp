/**
 ****************************************************************************************
 * @file   test_InstrumentModelsReed.cpp
 * @brief  Stage 37-7b: the reed and its time step against the tube (`InstrumentModels/woodwind/Reed`), the long FIR in the loop
 *         (`InstrumentModels/common/StreamFir`); docs/modellierung/rohrblatt-rohr/2026-12-30_S326_blatt_zeitschritt.md
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. All 940 tones of the lip tables were played once with the probe of the report; here
 * one or two per instrument.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/common/StreamFir.hpp"
#include "InstrumentModels/woodwind/Reed.hpp"
#include "PeriodicTone.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

/// Values between -1 and 1, the same everywhere.
std::vector<double> noise(std::size_t n, unsigned seed)
{
    std::vector<double> x(n);
    for (double& v : x)
    {
        seed = seed * 1664525u + 1013904223u;
        v = static_cast<double>(seed >> 8) / 8388608.0 - 1.0;
    }
    return x;
}

/// A tube that swallows everything: p = zc·u.
std::shared_ptr<const wood::PipeFilter> matchedPipe(double zc, int rate)
{
    wood::PipeFilter f;
    f.rate = rate;
    f.end.zc = zc;
    f.end.reflection.assign(8, 0.0);
    f.end.radiation.assign(8, 0.0);
    f.end.stream = StreamFilter({&f.end.reflection});
    return std::make_shared<const wood::PipeFilter>(std::move(f));
}

}  // namespace

TEST_CASE("InstrumentModels 37-7b stream FIR: the sum over the past like the direct one, for each length and several inputs")
{
    constexpr std::size_t B = StreamFilter::kBlock;
    for (const std::size_t taps : {std::size_t{8}, B, B + 1, 2 * B, 5 * B + 17})
    {
        const std::vector<double> h[4] = {noise(taps, 1), noise(taps, 2), noise(taps, 3), noise(taps, 4)}, x = noise(1500, 5), y = noise(1500, 6);
        const StreamFilter one({&h[0]}), two({&h[0], &h[1], &h[2], &h[3]}, 2);
        StreamFir a(one), b(two);
        double worst = 0.0;
        for (std::size_t n = 0; n < x.size(); ++n)
        {
            a.push({x[n]});
            b.push({x[n], y[n]});
            double want[3] = {};
            for (std::size_t k = 1; k < taps && k <= n + 1; ++k)
            {
                want[0] += h[0][k] * x[n + 1 - k];
                want[1] += h[0][k] * x[n + 1 - k] + h[1][k] * y[n + 1 - k];
                want[2] += h[2][k] * x[n + 1 - k] + h[3][k] * y[n + 1 - k];
            }
            worst = std::max({worst, std::abs(a.next() - want[0]), std::abs(b.next(0) - want[1]), std::abs(b.next(1) - want[2])});
        }
        CAPTURE(taps);
        CHECK(worst < 1e-11);
    }
}

TEST_CASE("InstrumentModels 37-7b sound outside: the blocks give the direct convolution")
{
    wood::PipeFilter f;
    f.end.radiation = noise(300, 7);
    for (const std::size_t length : {std::size_t{50}, std::size_t{4000}})
    {
        const std::vector<double> x = noise(length, 8), out = wood::soundOutside(f, x);
        REQUIRE(out.size() == length);
        double worst = 0.0;
        for (std::size_t n = 0; n < length; ++n)
        {
            double want = 0.0;
            for (std::size_t k = 0; k < f.end.radiation.size() && k <= n; ++k) want += f.end.radiation[k] * x[n - k];
            worst = std::max(worst, std::abs(out[n] - want));
        }
        CHECK(worst < 1e-11);
    }
}

TEST_CASE("InstrumentModels 37-7b reed: at rest the double reed follows the measured law, the single reed its spring and lay")
{
    // a tube of nearly no impedance keeps the mouthpiece at 0 Pa: the difference is the pressure in the mouth
    const Air air = airAt(26.85);
    for (const wood::Woodwind& w : {wood::oboe(), wood::bassoon(), wood::clarinet()})
    {
        const std::string name = w.name;
        CAPTURE(name);
        const wood::Lip lip{8000.0, 0.4e-3, 1500.0, 1.0};
        const wood::Reed reed = wood::reedUnder(w.reed, lip);
        double last = reed.openingM;
        for (const double share : {0.1, 0.3, 0.5, 0.7, 0.9})
        {
            CAPTURE(share);
            wood::ReedRun run(reed, 0.0, air, wood::Pipe(matchedPipe(1.0, 96000)));
            const double mouth = share * lip.closingPressurePa;
            for (int i = 0; i < 9600; ++i) run.step(mouth * std::min(1.0, i / 960.0));
            const double h = run.opening();
            // the law read as a pressure: h = H (1 − Δp/p_M)^1.5, Grothe 2014 p. 85
            if (w.reed.twoBlades) CHECK(std::abs(1.0 - std::pow(h / lip.openingM, 2.0 / 3.0) - share) < 0.055);
            else
            {
                const double y = reed.openingM - h, over = std::max(0.0, y - (reed.openingM - reed.contactGapM));
                CHECK(reed.stiffness * y + reed.contact * over * over == doctest::Approx(mouth).epsilon(1e-3));
            }
            CHECK(h < last);
            last = h;
        }
    }
}

TEST_CASE("InstrumentModels 37-7b reed: thrown against the lay it never gains energy, however light it is")
{
    // no flow (width 0), no damping: the energy of mass, spring and contact may only stay or fall
    const Air air = airAt(26.85);
    for (const double hz : {1000.0, 5000.0, 12000.0})
    {
        wood::ReedShape shape = wood::clarinet().reed;
        shape.widthM = 0.0;
        shape.contactDamping = 0.0;
        const wood::Lip lip{6000.0, 0.5e-3, hz, 0.0};
        wood::ReedRun run(wood::reedUnder(shape, lip), 0.0, air, wood::Pipe(matchedPipe(1.0, 48000)));
        run.close();  // let go from the lay: swings between −H and far into the contact
        double early = 0.0, late = 0.0;
        for (int i = 0; i < 48000; ++i)
        {
            run.step(0.0);
            const double y = std::abs(lip.openingM - run.opening());
            if (i < 4800) early = std::max(early, y);
            if (i >= 43200) late = std::max(late, y);
        }
        CAPTURE(hz);
        CHECK(early > 0.5 * lip.openingM);
        CHECK(late <= 1.001 * early);
        CHECK(run.mostSteps() <= 12);
    }
}

TEST_CASE("InstrumentModels 37-7b reed: the tongue presses the reed against its spring and lay and lets go")
{
    const Air air = airAt(26.85);
    const wood::Woodwind w = wood::clarinet();
    const wood::Lip lip{6000.0, 0.5e-3, 1500.0, 1.0};
    const wood::Reed reed = wood::reedUnder(w.reed, lip);
    wood::ReedRun run(reed, w.playedVolumeM3, air, wood::Pipe(matchedPipe(1e6, 48000)));
    run.close();
    for (int i = 0; i < 4800; ++i) run.step(2000.0, lip.openingM);
    // the tongue is a stiff spring (2e8 Pa/m): what stays open carries the force of spring and lay less the pressure of the mouth
    const double left = run.opening(), over = reed.contactGapM - left;
    REQUIRE(over > 0.0);
    CHECK(left < 0.07 * lip.openingM);
    CHECK(2.0e8 * left == doctest::Approx(reed.stiffness * (reed.openingM - left) + reed.contact * over * over - (2000.0 - run.mouthpiecePressure())).epsilon(1e-3));
    for (int i = 0; i < 4800; ++i) run.step(2000.0);
    CHECK(run.opening() > 0.5 * lip.openingM);
}

TEST_CASE("InstrumentModels 37-7b reed: every instrument plays in its register, at 48 and at 96 kHz")
{
    const Air air = airAt(26.85);
    struct Row
    {
        wood::Woodwind w;
        int key;
        double mouthPa;
        wood::Lip lip;
    };
    // lips from the tables of 37-5 and 37-6 (mf or f)
    const Row rows[] = {
        {wood::clarinet(), 55, 3758.6, {6866.5, 0.44106e-3, 1841.2, 0.5088}},
        {wood::clarinet(), 74, 3741.8, {8273.4, 0.50016e-3, 1045.4, 0.2967}},
        {wood::sopranoSaxophone(), 60, 2560.0, {5484.0, 0.32336e-3, 2847.5, 0.6645}},
        {wood::altoSaxophone(), 55, 2913.7, {4545.3, 0.63725e-3, 702.5, 2.1602}},
        {wood::tenorSaxophone(), 62, 3538.4, {6784.8, 0.49416e-3, 1434.2, 0.8906}},
        {wood::oboe(), 65, 4545.8, {11027.0, 0.22229e-3, 2425.7, 2.3214}},
        {wood::oboe(), 80, 7185.2, {8108.3, 0.20345e-3, 4398.6, 0.2053}},
        {wood::bassoon(), 40, 2079.5, {7643.4, 0.64493e-3, 921.6, 2.1074}},
        {wood::bassoon(), 60, 4740.9, {9879.6, 0.42264e-3, 1912.0, 0.5198}},
    };
    for (const Row& row : rows)
        for (const int rate : {48000, 96000})
        {
            const std::string name = row.w.name;
            CAPTURE(name);
            CAPTURE(row.key);
            CAPTURE(rate);
            const auto filter = std::make_shared<const wood::PipeFilter>(wood::pipeFilter(row.w, *wood::fingeringFor(row.w, row.key), air, rate));
            wood::ReedRun run(wood::reedUnder(row.w.reed, row.lip), row.w.playedVolumeM3, air, wood::Pipe(filter));
            run.close();
            std::vector<double> p;
            for (int i = 0; i < rate / 2; ++i)
            {
                const double t = static_cast<double>(i) / rate;
                run.step(row.mouthPa * std::min(1.0, t / 0.005), t < 0.02 ? row.lip.openingM : row.lip.openingM * (1.0 - (t - 0.02) / 0.002));
                p.push_back(run.mouthpiecePressure());
            }
            const double want = 440.0 * std::exp2((row.key - 69) / 12.0), hz = periodictone::fundamental(p, rate, 45.0, 1300.0);
            REQUIRE(hz > 0.0);
            CHECK(std::abs(1200.0 * std::log2(hz / want)) < 100.0);
            CHECK(run.mostSteps() <= 12);
        }
}
