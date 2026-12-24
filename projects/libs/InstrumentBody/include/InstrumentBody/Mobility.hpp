/**
 * @file Mobility.hpp
 * @brief The mobility at the bridge from the modes of the body — for the benchmark
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S149: PS1 a, KV1 a; stage 31c-6)
 *
 * **Driving-point mobility** (velocity per force, s/kg) at the bridge point A after MAESSTRO
 * (Elie, Cotté & Boutillon 2022) eq. 10, the shapes normalized with respect to M (m_n = 1):
 *
 *     Y_A(ω) = jω Σ_n φ_n(A)² / (ω_n² + j η_n ω_n ω − ω²)
 *
 * **Mean mobility** per bridge point after MAESSTRO eq. 12: the geometric mean of |Y_A| over
 * the frequency points from 25 to 5000 Hz (here in steps of 1 Hz), in dB re 1 s/kg.
 *
 * **Third-octave bands** per IEC 61260 (base 10): centers 10^(n/10) Hz, limits center · 10^(±1/20). Per band
 * the geometric mean of |Y| over the frequency points in the band and over the selected
 * bridge points (averaged in dB); the mode density per band as the number of modes divided by the width.
 *
 * Pure C++ without Qt and without any third-party library.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"

#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <vector>

namespace lumi::body
{

/// From this key on a bridge point counts as treble (PF2 a, S150): MAESSTRO fig. 6 counts the notes
/// from C1 on (index 1–84 = MIDI 24–107), the bass bridge carries the indices 1–17 = MIDI 24–40 — as in
/// RT-0425 appendix A, where the bass arm ends at key 40. PS1 a averages the bands over the treble.
inline constexpr int kTrebleFrom = 41;

/// Y_A at `frequencyHz` at the bridge point `bridgePoint` from the modes (MAESSTRO eq. 10), s/kg.
[[nodiscard]] inline std::complex<double> mobility(const std::vector<ModeInBody>& modes, std::size_t bridgePoint, double frequencyHz)
{
    const double w = 2.0 * std::numbers::pi * frequencyHz;
    std::complex<double> sum{0.0, 0.0};
    for (const ModeInBody& m : modes)
    {
        if (bridgePoint >= m.atBridgePoint.size()) continue;
        const double wn = 2.0 * std::numbers::pi * m.frequencyHz;
        const double phi = m.verticalAt(bridgePoint);  // the mobility perpendicular to the top plate (KQ35-2 a)
        sum += phi * phi / std::complex<double>(wn * wn - w * w, m.lossFactor * wn * w);
    }
    return std::complex<double>(0.0, w) * sum;
}

/// 20 log10 |Y| in dB re 1 s/kg.
[[nodiscard]] inline double mobilityDb(std::complex<double> y)
{
    return 20.0 * std::log10(std::abs(y));
}

/// The geometric mean of |Y_A| over [fromHz, toHz] in steps of `stepHz`
/// (MAESSTRO eq. 12), in dB re 1 s/kg.
[[nodiscard]] inline double meanMobilityDb(const std::vector<ModeInBody>& modes, std::size_t bridgePoint, double fromHz = 25.0,
                                                 double toHz = 5000.0, double stepHz = 1.0)
{
    double sumDb = 0.0;
    int number = 0;
    for (double f = fromHz; f <= toHz + 1e-9; f += stepHz)
    {
        sumDb += mobilityDb(mobility(modes, bridgePoint, f));
        ++number;
    }
    return number > 0 ? sumDb / number : 0.0;
}

/// A third-octave band (IEC 61260, base 10).
struct ThirdOctaveBand
{
    double centerHz = 0.0;
    double fromHz = 0.0;
    double toHz = 0.0;
};

/// The third-octave bands from the one with nominal center `fromHz` to the one with nominal center `toHz`
/// (centers 10^(n/10) Hz; the nominal center "5000 Hz" is computed as 5012 Hz — the selection goes by n).
[[nodiscard]] inline std::vector<ThirdOctaveBand> thirdOctaveBands(double fromHz, double toHz)
{
    std::vector<ThirdOctaveBand> bands;
    const int from = static_cast<int>(std::lround(10.0 * std::log10(fromHz)));
    const int to = static_cast<int>(std::lround(10.0 * std::log10(toHz)));
    const double factor = std::pow(10.0, 1.0 / 20.0);
    for (int n = from; n <= to; ++n)
    {
        const double center = std::pow(10.0, n / 10.0);
        bands.push_back({center, center / factor, center * factor});
    }
    return bands;
}

/// The mean mobility in the band: the geometric mean of |Y| over the frequency points in the
/// band (steps of `stepHz`, from the lower limit on) and over the bridge points `bridgePoints`,
/// in dB re 1 s/kg.
[[nodiscard]] inline double bandMobilityDb(const std::vector<ModeInBody>& modes, const std::vector<std::size_t>& bridgePoints,
                                             const ThirdOctaveBand& band, double stepHz = 1.0)
{
    double sumDb = 0.0;
    int number = 0;
    for (const std::size_t j : bridgePoints)
        for (double f = band.fromHz; f < band.toHz; f += stepHz)
        {
            sumDb += mobilityDb(mobility(modes, j, f));
            ++number;
        }
    return number > 0 ? sumDb / number : 0.0;
}

/// The mode density in the band: number of modes in [fromHz, toHz) divided by the width, per Hz.
[[nodiscard]] inline double bandDensity(const std::vector<ModeInBody>& modes, const ThirdOctaveBand& band)
{
    int number = 0;
    for (const ModeInBody& m : modes) number += (m.frequencyHz >= band.fromHz && m.frequencyHz < band.toHz) ? 1 : 0;
    return number / (band.toHz - band.fromHz);
}

}  // namespace lumi::body
