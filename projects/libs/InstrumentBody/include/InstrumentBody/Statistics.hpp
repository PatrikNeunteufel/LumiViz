/**
 * @file Statistics.hpp
 * @brief The statistical part of the body above the computed modes: the quantities estimated from
 *        the computed modes, the modes drawn from them with a fixed seed
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S146–S148: KB1 a,
 *        PL31c-5 a, ST1 a; stage 31c-5c)
 *
 * **Quantities (ST1 a)** from the upper band of the computed modes (upper half of the window,
 * 2.5–5 kHz for the Steinway): the mode density n(f) as a straight line, continued past the end (a
 * falling line becomes horizontal — the density of a plate does not fall); per bridge point the
 * spread of the shape values (root mean square); per listening point the magnitude of the radiation weight
 * (root mean square — the same power as the computed modes). The damping follows
 * the same law as the computed modes (RT-0425 eq. 1) so that there is no seam at the
 * limit; if the computed modes carry shares per material (DM1 a), their mean in the band applies with
 * the same loss factors per material (`lossFactorFromShares`).
 *
 * **Drawing** as in Boutillon & Ege 2013: f_{ν+1} = f_ν + r / n(f_ν) with r after Rayleigh (eq. 23,
 * 24: p(x) = πx/2 · exp(−πx²/4), mean 1); per bridge point a shape value normally distributed with
 * its spread, per listening point a weight with its magnitude and uniformly distributed phase. The
 * bridge points are independent of each other (ST1 a).
 *
 * **Randomness** with an own generator (SplitMix64) and own conversions — the same sequence on
 * every compiler and every standard library (std::*_distribution does not define the sequence).
 *
 * Pure C++ without Qt and without any third-party library.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace lumi::body
{

/// The quantities of the statistical part (what the body file carries).
struct StatisticalPart
{
    double fromHz = 0.0;   ///< here it starts (the upper limit of the computed modes)
    double toHz = 0.0;   ///< here it ends
    double density = 0.0;  ///< n(fromHz), modes per Hz
    double rise = 0.0;  ///< dn/df, modes per Hz²; ≥ 0
    Damping damping;
    std::vector<double> materialShare;   ///< mean of the shares per material in the band (DM1 a); empty = only the law
    std::vector<double> materialLoss;  ///< per material its loss factor, 0 = the law
    std::vector<double> bridgeSpread;  ///< per bridge point the root mean square of the shape values, 1/√kg
    std::vector<double> listeningMagnitude;    ///< per listening point the root mean square of |G|, √kg/m²
    /// KQ35-2 a (S206): the magnitude of the angle by which every drawn mode moves the bridge away from the
    /// perpendicular, degrees; the sign is drawn per mode. 0 = perpendicular — then nothing is drawn (bit for bit as
    /// before).
    double bridgeAngleDegrees = 0.0;
    /// KQ35-1 a (S206): > 0 — every drawn mode is joined by a second one that moves the bridge only parallel to the top
    /// plate: halfway to the next drawn mode, damping like the mode, without radiation, shape value = this share
    /// times the perpendicular shape value of the mode. 0 = none.
    double parallelShare = 0.0;
    std::uint64_t seed = 0;
    double bandFromHz = 0.0;  ///< what the estimate is based on (for information)
    double bandToHz = 0.0;
    int bandModes = 0;

    [[nodiscard]] double densityAt(double f) const { return density + rise * (f - fromHz); }

    [[nodiscard]] bool operator==(const StatisticalPart&) const = default;
};

/// SplitMix64 (Steele, Lea & Flood 2014) — small, fast, the same on every compiler.
class Random
{
public:
    explicit Random(std::uint64_t seed) : m_state(seed) {}

    std::uint64_t next()
    {
        std::uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    /// uniformly distributed in (0, 1) — never exactly 0 or 1
    double uniform() { return (static_cast<double>(next() >> 11) + 0.5) * (1.0 / 9007199254740992.0); }

    /// Rayleigh with mean 1 (Boutillon & Ege eq. 24): inverse of the distribution 1 − exp(−πx²/4)
    double rayleigh() { return std::sqrt(-4.0 * std::log(uniform()) / std::numbers::pi); }

    /// normally distributed, mean 0, spread 1 (Box-Muller, one pair per call, one of them discarded); the
    /// two draws in separate statements — within one expression C++ does not define their order
    double normal()
    {
        const double u = uniform();
        const double v = uniform();
        return std::sqrt(-2.0 * std::log(u)) * std::cos(2.0 * std::numbers::pi * v);
    }

private:
    std::uint64_t m_state;
};

/// From this share of the kinetic energy in the air on, a mode does not count for the estimate (KQ66 a, S215): the
/// statistical part continues the modes of the soundboard, not the longitudinal modes of a tube that is no longer valid
/// there.
inline constexpr double kStatisticsAirLimit = 0.5;

/// Estimates the quantities from the computed modes (ascending) in the band [bandFrom, bandTo), without the modes with
/// `airShare` from `kStatisticsAirLimit` on (KQ66 a); the part starts at `fromHz` (the upper limit of the computed
/// window) and ends at `toHz`. Empty (density = 0) if there are fewer than ten modes in the band.
[[nodiscard]] inline StatisticalPart estimate(const std::vector<ModeInBody>& computed, double bandFrom, double bandTo,
                                                double fromHz, double toHz, Damping damping, std::uint64_t seed,
                                                std::vector<double> materialLoss = {})
{
    StatisticalPart st;
    st.fromHz = fromHz;
    st.toHz = toHz;
    st.damping = damping;
    st.materialLoss = std::move(materialLoss);
    st.seed = seed;
    st.bandFromHz = bandFrom;
    st.bandToHz = bandTo;
    std::vector<const ModeInBody*> band;
    for (const ModeInBody& m : computed)
        if (m.frequencyHz >= bandFrom && m.frequencyHz < bandTo && m.airShare < kStatisticsAirLimit) band.push_back(&m);
    st.bandModes = static_cast<int>(band.size());
    if (band.size() < 10 || !(bandTo > bandFrom)) return st;

    // density: count in ten pieces, a straight line through the centers (least squares)
    constexpr int kPieces = 10;
    const double width = (bandTo - bandFrom) / kPieces;
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (int i = 0; i < kPieces; ++i)
    {
        const double a = bandFrom + i * width, b = a + width;
        const double number = static_cast<double>(std::count_if(band.begin(), band.end(), [&](const ModeInBody* m) {
            return m->frequencyHz >= a && m->frequencyHz < b;
        }));
        const double x = (a + b) / 2.0, y = number / width;
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
    }
    const double denominator = kPieces * sxx - sx * sx;
    const double slope = (kPieces * sxy - sx * sy) / denominator;
    const double intercept = (sy - slope * sx) / kPieces;
    st.rise = std::max(0.0, slope);
    st.density = slope > 0.0 ? intercept + slope * fromHz : sy / kPieces;

    // spread per bridge point and magnitude per listening point, root mean square
    const std::size_t ns = band.front()->atBridgePoint.size(), nh = band.front()->radiation.size();
    st.bridgeSpread.assign(ns, 0.0);
    st.listeningMagnitude.assign(nh, 0.0);
    for (const ModeInBody* m : band)
    {
        for (std::size_t j = 0; j < ns; ++j) st.bridgeSpread[j] += m->atBridgePoint[j] * m->atBridgePoint[j];
        for (std::size_t h = 0; h < nh; ++h) st.listeningMagnitude[h] += std::norm(m->radiation[h]);
    }
    for (double& v : st.bridgeSpread) v = std::sqrt(v / static_cast<double>(band.size()));
    for (double& v : st.listeningMagnitude) v = std::sqrt(v / static_cast<double>(band.size()));

    // shares per material (DM1 a): the mean in the band if every mode there carries some
    const std::size_t nw = band.front()->materialShare.size();
    if (nw > 0 && std::all_of(band.begin(), band.end(), [nw](const ModeInBody* m) { return m->materialShare.size() == nw; }))
    {
        st.materialShare.assign(nw, 0.0);
        for (const ModeInBody* m : band)
            for (std::size_t w = 0; w < nw; ++w) st.materialShare[w] += m->materialShare[w];
        for (double& v : st.materialShare) v /= static_cast<double>(band.size());
    }
    return st;
}

/// Draws the modes of the statistical part, ascending, in [fromHz, toHz). The same part always
/// gives the same modes. `mainPoints` (S304): this many bridge points lie on the main bridge; those after them (another
/// bridge) draw their shape values from their own sequence — otherwise every new point would shift all following modes.
[[nodiscard]] inline std::vector<ModeInBody> drawModes(const StatisticalPart& st,
                                                      std::size_t mainPoints = std::numeric_limits<std::size_t>::max())
{
    std::vector<ModeInBody> modes;
    if (!(st.density > 0.0) || !(st.toHz > st.fromHz)) return modes;
    Random random(st.seed), furtherRandom(st.seed ^ 0x5DEECE66D1CE4E5Bull);
    double f = st.fromHz;
    for (;;)
    {
        f += random.rayleigh() / st.densityAt(f);
        if (f >= st.toHz) break;
        ModeInBody m;
        m.frequencyHz = f;
        m.materialShare = st.materialShare;
        m.lossFactor = lossFactorFromShares(st.damping, f, st.materialShare, st.materialLoss);
        for (std::size_t j = 0; j < st.bridgeSpread.size(); ++j)
            m.atBridgePoint.push_back(st.bridgeSpread[j] * (j < mainPoints ? random : furtherRandom).normal());
        for (const double b : st.listeningMagnitude)
        {
            const double phase = 2.0 * std::numbers::pi * random.uniform();
            m.radiation.push_back(std::polar(b, phase));
        }
        // KQ35-2 a: the direction at the bridge, sign drawn — only with an angle, otherwise the sequence stays as before
        if (st.bridgeAngleDegrees != 0.0) m.bridgeAngleDegrees = random.uniform() < 0.5 ? st.bridgeAngleDegrees : -st.bridgeAngleDegrees;
        modes.push_back(std::move(m));
    }
    if (!(st.parallelShare > 0.0) || modes.size() < 2) return modes;
    // KQ35-1 a: per mode a second one only parallel to the top plate, halfway to the next; nothing is drawn for it
    std::vector<ModeInBody> all;
    all.reserve(2 * modes.size() - 1);
    for (std::size_t i = 0; i < modes.size(); ++i)
    {
        all.push_back(modes[i]);
        if (i + 1 == modes.size()) break;
        ModeInBody p;
        p.frequencyHz = 0.5 * (modes[i].frequencyHz + modes[i + 1].frequencyHz);
        p.lossFactor = modes[i].lossFactor;
        p.materialShare = modes[i].materialShare;
        for (std::size_t j = 0; j < modes[i].atBridgePoint.size(); ++j) p.atBridgePoint.push_back(st.parallelShare * modes[i].verticalAt(j));
        p.radiation.assign(modes[i].radiation.size(), std::complex<double>{0.0, 0.0});
        p.bridgeAngleDegrees = 90.0;
        all.push_back(std::move(p));
    }
    return all;
}

}  // namespace lumi::body
