/**
 ****************************************************************************************
 * @file   StringMeasurement.hpp
 * @brief  String tests (stage 23c, 23d): measure at the computed tone — the magnitude at
 *         a frequency, the peak in a range, cents and dB
 *
 * @details
 * Shared by `test_LoopStringKs.cpp` and `test_LoopStringWg.cpp`. The left side
 * is measured with a Hann window; the sample rate is `kStringRate`.
 ****************************************************************************************
 */

#pragma once

#include "loop/ComputeCore.hpp"  // Sound

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace stringtest
{

inline constexpr int kStringRate = 44100;
inline constexpr double kPi = 3.14159265358979323846;

/// The magnitude at `hz` in the window from `fromS`, `longS` long (left side, Hann window).
inline double magnitude(const lumi::loop::Sound& sound, double hz, double fromS, double longS)
{
    const auto from = static_cast<std::int64_t>(fromS * kStringRate);
    const auto longLength = static_cast<std::int64_t>(longS * kStringRate);
    double re = 0.0;
    double im = 0.0;
    for (std::int64_t n = 0; n < longLength && from + n < sound.frames(); ++n)
    {
        const double window = 0.5 - 0.5 * std::cos(2.0 * kPi * n / (longLength - 1));
        const double x = sound.data[static_cast<std::size_t>(2 * (from + n))] * window;
        const double phase = 2.0 * kPi * hz * n / kStringRate;
        re += x * std::cos(phase);
        im -= x * std::sin(phase);
    }
    return 2.0 * std::sqrt(re * re + im * im) / (0.5 * longLength);
}

/// The frequency of the largest magnitude around `approximate` (± `centExtent`), in steps of 0.25 cents.
inline double peak(const lumi::loop::Sound& sound, double approximate, double centExtent, double fromS = 0.2, double longS = 1.0)
{
    double best = approximate;
    double bestMagnitude = -1.0;
    for (double cent = -centExtent; cent <= centExtent; cent += 0.25)
    {
        const double hz = approximate * std::exp2(cent / 1200.0);
        const double b = magnitude(sound, hz, fromS, longS);
        if (b > bestMagnitude)
        {
            bestMagnitude = b;
            best = hz;
        }
    }
    return best;
}

inline double cent(double hz, double target)
{
    return 1200.0 * std::log2(hz / target);
}

inline double db(double ratio)
{
    return 20.0 * std::log10(std::max(ratio, 1e-12));
}

/// The magnitude of the k-th partial at the start (0.05 … 0.25 s), at its measured position.
inline double partial(const lumi::loop::Sound& sound, double f0, int k)
{
    const double hz = peak(sound, f0 * k, 40.0, 0.05, 0.2);
    return magnitude(sound, hz, 0.05, 0.2);
}

}  // namespace stringtest
