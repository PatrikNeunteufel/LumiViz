/**
 * @file   NelderMead.cpp
 * @brief  Die Rechnung zu `InstrumentMeasure/NelderMead.hpp` (Herleitung dort). Wortgleich aus dem Kopf der
 *         Unit-Tests gezogen (Instrumente_IC_Konzept.md, Teilplan 34e-1): in der .cpp, damit die Schalter nach
 *         E1 a (PRIVATE) gelten.
 */
#include "InstrumentMeasure/NelderMead.hpp"

namespace lumi::measure
{

NelderMead nelderMead(const std::function<double(const std::vector<double>&)>& f, const std::vector<double>& x0,
                             const std::vector<double>& steps, int maxEvaluations)
{
    const std::size_t d = x0.size();
    std::vector<std::vector<double>> points{x0};
    for (std::size_t j = 0; j < d; ++j)
    {
        std::vector<double> p = x0;
        p[j] += steps[j];
        points.push_back(p);
    }
    int evaluations = 0;
    const auto values = [&](const std::vector<double>& p) {
        ++evaluations;
        return f(p);
    };
    std::vector<double> residuals;
    for (const auto& p : points) residuals.push_back(values(p));
    while (evaluations < maxEvaluations)
    {
        std::vector<std::size_t> order(d + 1);
        for (std::size_t i = 0; i <= d; ++i) order[i] = i;
        std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return residuals[a] < residuals[b]; });
        const std::size_t best = order.front();
        const std::size_t worst = order.back();
        const std::size_t second = order[d - 1];  // der zweitschlechteste
        if (residuals[worst] - residuals[best] < 1e-4) break;
        std::vector<double> center(d, 0.0);
        for (std::size_t i = 0; i <= d; ++i)
            if (i != worst)
                for (std::size_t j = 0; j < d; ++j) center[j] += points[i][j] / static_cast<double>(d);
        const auto along = [&](double t) {
            std::vector<double> p(d);
            for (std::size_t j = 0; j < d; ++j) p[j] = center[j] + t * (points[worst][j] - center[j]);
            return p;
        };
        const std::vector<double> mirrored = along(-1.0);
        const double rMirror = values(mirrored);
        if (rMirror < residuals[best])
        {
            const std::vector<double> stretched = along(-2.0);
            const double rStretch = values(stretched);
            points[worst] = rStretch < rMirror ? stretched : mirrored;
            residuals[worst] = std::min(rStretch, rMirror);
        }
        else if (rMirror < residuals[second])
        {
            points[worst] = mirrored;
            residuals[worst] = rMirror;
        }
        else
        {
            const std::vector<double> compressed = along(0.5);
            const double rCompress = values(compressed);
            if (rCompress < residuals[worst])
            {
                points[worst] = compressed;
                residuals[worst] = rCompress;
            }
            else
                for (std::size_t i = 0; i <= d; ++i)
                {
                    if (i == best) continue;
                    for (std::size_t j = 0; j < d; ++j) points[i][j] = points[best][j] + 0.5 * (points[i][j] - points[best][j]);
                    residuals[i] = values(points[i]);
                }
        }
    }
    const auto best = static_cast<std::size_t>(std::min_element(residuals.begin(), residuals.end()) - residuals.begin());
    return {points[best], residuals[best], evaluations};
}

}  // namespace lumi::messung
