/**
 ****************************************************************************************
 * @file   PeriodicTone.hpp
 * @brief  The fundamental of a steady tone from its autocorrelation, for tests that ask in which register a tone sounds
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 ****************************************************************************************
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace periodictone
{

/// The fundamental between `low` and `high` from the last 0.12 s of `p`; 0 if the best lag stays below 0.97.
template <typename T>
double fundamental(const std::vector<T>& p, int rate, double low, double high)
{
    const auto lags = static_cast<std::size_t>(rate / low) + 2, w = static_cast<std::size_t>(0.12 * rate);
    const T* x = p.data() + (p.size() - w - lags);
    double mean = 0.0;
    for (std::size_t i = 0; i < w + lags; ++i) mean += x[i] / static_cast<double>(w + lags);
    const auto r = [&](std::size_t lag) {
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (std::size_t i = 0; i < w; ++i)
        {
            const double a = x[i] - mean, b = x[i + lag] - mean;
            xy += a * b;
            xx += a * a;
            yy += b * b;
        }
        return xx > 0.0 && yy > 0.0 ? xy / std::sqrt(xx * yy) : 0.0;
    };
    std::vector<double> c(lags);
    for (std::size_t lag = static_cast<std::size_t>(rate / high); lag < lags; ++lag) c[lag] = r(lag);
    const double most = *std::max_element(c.begin(), c.end());
    if (most < 0.97) return 0.0;
    for (std::size_t lag = static_cast<std::size_t>(rate / high) + 1; lag + 1 < lags; ++lag)
        if (c[lag] > 0.92 * most && c[lag] >= c[lag - 1] && c[lag] >= c[lag + 1])
        {
            const double bend = c[lag - 1] - 2.0 * c[lag] + c[lag + 1];
            return rate / (static_cast<double>(lag) + (bend < 0.0 ? 0.5 * (c[lag - 1] - c[lag + 1]) / bend : 0.0));
        }
    return 0.0;
}

}  // namespace periodictone
