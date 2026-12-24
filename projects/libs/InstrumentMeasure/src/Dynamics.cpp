/**
 * @file Dynamik.cpp
 * @brief Messen: Stufe → Staerke und Dynamik einer Taste (siehe Kopf von `Dynamik.hpp`)
 */
#include "InstrumentMeasure/Dynamics.hpp"

#include "InstrumentModels/common/Dynamics.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace lumi::measure
{

Dynamics measureDynamics(const std::function<double(double)>& levelDb)
{
    constexpr int kGrid = 21;  // Staerke 0, 0,05 … 1
    std::vector<double> rel(kGrid);
    for (int j = 0; j < kGrid; ++j) rel[static_cast<std::size_t>(j)] = levelDb(j / 20.0);
    const double full = rel.back();
    for (double& x : rel) x -= full;
    Dynamics d;
    d.dynamicsDb = -rel.front();
    for (int k = 0; k < core_models::dynamics::kLevels; ++k)
    {
        const double target = core_models::dynamics::velocityLevelDb(k);
        if (target <= rel.front())
        {
            d.strengthPerLevel.push_back(0.0);  // unter der Dynamik der Taste
            continue;
        }
        // von oben die erste Stelle, an der die Kurve den Pegel erreicht: das groesste j mit rel[j] ≤ ziel < rel[j + 1]
        int j = kGrid - 2;
        while (j > 0 && rel[static_cast<std::size_t>(j)] > target) --j;
        double lo = j / 20.0, hi = (j + 1) / 20.0;
        double lLo = rel[static_cast<std::size_t>(j)], lHi = rel[static_cast<std::size_t>(j + 1)];
        double st = -1.0;
        for (int r = 0; r < 14 && st < 0.0; ++r)
        {
            const double center = 0.5 * (lo + hi);
            const double l = levelDb(center) - full;
            if (std::abs(l - target) < 0.05)
                st = center;
            else if (l < target)
            {
                lo = center;
                lLo = l;
            }
            else
            {
                hi = center;
                lHi = l;
            }
        }
        if (st < 0.0) st = lHi > lLo ? lo + (target - lLo) / (lHi - lLo) * (hi - lo) : lo;
        d.strengthPerLevel.push_back(std::clamp(st, 0.0, 1.0));
    }
    return d;
}

}  // namespace lumi::messung
