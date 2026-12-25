/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureBlowingThreshold.cpp
 * @brief  InstrumentMeasure: test bench for the blowing threshold on the core `lipReed` (class 7; 34m-4, since 34m-7b on
 *         algorithm version 2 after LR28 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound, without an engine.
 *
 * - The analysis and the modal resonator against the probe S252
 *   (`docs/modellierung/lippe-rohr/proben/2026-12-07_S252_alphorn_komplex.txt`, own code): on the alphorn with lip D and
 *   the termination of small ka, as the probe computed, the factor of the threshold B / A, each at its own valley, at the
 *   natural tones 2–21 to 0.006.
 * - The impedance that the test bench measures in the time step (`loopImpedance`) equals that of the core in the frequency
 *   domain (`impedanceInCore`): trombone with slide closed and half, alphorn.
 * - The core against the analysis (tone, threshold, level) has been in `test_InstrumentModelsBrass.cpp` since 34m-7b.
 *
 * Removed with 34m-7b (LR28 a): the comparison with the probe S246 (bores and lip of the IC template), the core against the
 * analysis with factor 1.5 and ±10 cents (replaced by the narrower case in `test_InstrumentModelsBrass.cpp`) and the
 * measurement cases `LUMIVIZ_34M4_MEASUREMENT`, `LUMIVIZ_34M4_LANE` — they split the question on the alphorn into filter length
 * and the one-tick delay of the coupling of algorithm version 1, which no longer exists (LR2 a, LR23 a).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentMeasure/BlowingThreshold.hpp"
#include "InstrumentModels/brass/Brass.hpp"
#include "InstrumentModels/common/Tube.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::brass;
using namespace lumi::measure;

namespace
{

const double kFis1 = 440.0 * std::exp2((30 - 69) / 12.0);

const PeakThreshold* next(const std::vector<PeakThreshold>& t, double target)
{
    const PeakThreshold* best = nullptr;
    for (const PeakThreshold& x : t)
        if (x.threshold.pressurePa > 0.0 && (!best || std::abs(std::log(x.peak.hz / target)) < std::abs(std::log(best->peak.hz / target)))) best = &x;
    return best;
}

}  // namespace

TEST_CASE("InstrumentMeasure 34m-7b blowing threshold: analysis and modal resonator on the alphorn (RT3 e)")
{
    // Until S273 against the probe S252 (32 poles, bore after LR19 a); since LR11-2 a and RT3 e (S274) the probe no longer
    // applies: what is checked is that the threshold of the modal resonator (B) lies close to the exact analysis (A) at
    // every peak. with the default termination (after Silva, LR20 a); the probe S252 computed with `Termination::Open`
    BrassPerformance s = buildDefaultAlphorn();
    prepare(s);
    const LipLinear l = lipFrom(s);
    const std::vector<PeakThreshold> a = thresholdPerPeak(gridOfBore(s, 0.0, 1100.0), l);
    const std::vector<PeakThreshold> b =
        thresholdPerPeak(gridFrom([&](double hz) { return impedanceInCore(s, 0.0, hz); }, 15.0, 1100.0), l);
    // "B at its own valley / A at its own valley", natural tones 2–18 (BF2 a); limit 1.10 as in "core against the
    // analysis" (34m-7b)
    double smallest = 1e9, largest = 0.0;
    std::ostringstream rows;
    for (int n = 2; n <= 18; ++n)
    {
        const PeakThreshold *sa = next(a, n * kFis1), *sb = next(b, n * kFis1);
        CAPTURE(n);
        REQUIRE(sa != nullptr);
        REQUIRE(sb != nullptr);
        const double factor = sb->threshold.pressurePa / sa->threshold.pressurePa;
        rows << " " << n << ": " << factor;
        smallest = std::min(smallest, factor), largest = std::max(largest, factor);
        CHECK(factor >= 0.95);
        CHECK(factor <= 1.10);
    }
    MESSAGE("B / A at the natural tones 2-18: " << smallest << " … " << largest << "\n" << rows.str());
}

TEST_CASE("InstrumentMeasure 34m-7b blowing threshold: the impedance in the time step equal to that of the core")
{
    const BrassPerformance p = buildDefaultTrombone();
    for (const double extra : {0.0, 0.53})
    {
        const LoopImpedance z = loopImpedance(p, extra);
        CHECK(z.hasDecayed);
        double largest = 0.0;
        for (const double hz : {58.0, 113.0, 175.0, 234.0, 300.0, 413.0, 600.0, 720.0})
            largest = std::max(largest, std::abs(z.at(hz) / impedanceInCore(p, extra, hz) - 1.0));
        MESSAGE("Trombone extra " << extra << " m: time step against frequency domain largest relative deviation " << largest);
        // the fractional delay is read linearly in the time step (up to 0.9 kHz below 0.4 % per round trip); the bins are
        // 0.09 Hz apart
        CHECK(largest < 0.05);
    }
    const BrassPerformance al = buildDefaultAlphorn();
    const LoopImpedance z = loopImpedance(al, 0.0);
    double largest = 0.0;
    for (const double hz : {92.5, 185.0, 370.0, 555.0, 740.0, 1000.0}) largest = std::max(largest, std::abs(z.at(hz) / impedanceInCore(al, 0.0, hz) - 1.0));
    MESSAGE("Alphorn: time step against frequency domain largest relative deviation " << largest);
    CHECK(largest < 0.01);
}
