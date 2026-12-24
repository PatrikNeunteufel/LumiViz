/**
 * @file Dynamik.cpp
 * @brief Messen: Stufe → Staerke und Dynamik einer Taste (siehe Kopf von `Dynamik.hpp`)
 */
#include "InstrumentMeasure/Dynamik.hpp"

#include "InstrumentModels/gemeinsam/Dynamik.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace lumi::messung
{

Dynamik messeDynamik(const std::function<double(double)>& pegelDb)
{
    constexpr int kRaster = 21;  // Staerke 0, 0,05 … 1
    std::vector<double> rel(kRaster);
    for (int j = 0; j < kRaster; ++j) rel[static_cast<std::size_t>(j)] = pegelDb(j / 20.0);
    const double voll = rel.back();
    for (double& x : rel) x -= voll;
    Dynamik d;
    d.dynamikDb = -rel.front();
    for (int k = 0; k < core_models::dynamik::kStufen; ++k)
    {
        const double ziel = core_models::dynamik::stufeDb(k);
        if (ziel <= rel.front())
        {
            d.staerkeJeStufe.push_back(0.0);  // unter der Dynamik der Taste
            continue;
        }
        // von oben die erste Stelle, an der die Kurve den Pegel erreicht: das groesste j mit rel[j] ≤ ziel < rel[j + 1]
        int j = kRaster - 2;
        while (j > 0 && rel[static_cast<std::size_t>(j)] > ziel) --j;
        double lo = j / 20.0, hi = (j + 1) / 20.0;
        double lLo = rel[static_cast<std::size_t>(j)], lHi = rel[static_cast<std::size_t>(j + 1)];
        double st = -1.0;
        for (int r = 0; r < 14 && st < 0.0; ++r)
        {
            const double mitte = 0.5 * (lo + hi);
            const double l = pegelDb(mitte) - voll;
            if (std::abs(l - ziel) < 0.05)
                st = mitte;
            else if (l < ziel)
            {
                lo = mitte;
                lLo = l;
            }
            else
            {
                hi = mitte;
                lHi = l;
            }
        }
        if (st < 0.0) st = lHi > lLo ? lo + (ziel - lLo) / (lHi - lLo) * (hi - lo) : lo;
        d.staerkeJeStufe.push_back(std::clamp(st, 0.0, 1.0));
    }
    return d;
}

}  // namespace lumi::messung
