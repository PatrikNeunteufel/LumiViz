// 37-8d: the mean air flow through the slit in the steady tone, per key at pp, mf, ff, plain and with the colours of 37-8c.
// fluss.exe [colours]
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
constexpr int kRate = 48000;

/// Mean flow in l/s between 0.4 and 0.9 s; `strength`, `pressure` for the drop at the slit.
double flowOf(const wood::ReedPipePerformance& p, const wood::PipeSet& pipes, int key, double strength, wood::ReedPipeStroke::Colour c)
{
    wood::ReedPipeStroke a;
    a.rate = kRate, a.note = key, a.hz = 440.0 * std::exp2((key - 69) / 12.0), a.holdS = 1.0;
    a.strength.value = strength;
    a.colour = c;
    std::vector<float> tone;
    wood::ReedPipeInner inner;
    wood::computeReedPipe(p, pipes, a, kRate, tone, &inner);
    const double s = c.subtone ? strength * p.subtoneStrength : strength;
    const double mouth = wood::embouchureAt(p, key, s).pressurePa * (c.subtone ? p.subtonePressure : 1.0);
    const double rho = airAt(p.airC).density;
    const double w = p.instrument.reed.widthM;
    double sum = 0;
    int n = 0;
    for (std::size_t i = static_cast<std::size_t>(0.4 * kRate); i < static_cast<std::size_t>(0.9 * kRate); ++i, ++n)
    {
        const double d = mouth - inner.mouthpiecePa[i];
        sum += w * std::max(0.0, inner.openingM[i]) * std::sqrt(2 * std::abs(d) / rho) * (d < 0 ? -1 : 1);
    }
    return 1000.0 * sum / n;
}

int main(int argc, char** argv)
{
    const bool colours = argc > 1;
    for (const char* name : reedpipe::kNames)
    {
        const auto p = reedpipe::performance(name);
        const wood::PipeSet pipes(p.instrument, airAt(p.airC));
        std::vector<int> keys;
        for (const auto& f : p.instrument.fingerings) keys.push_back(f.key);
        const int cols = colours ? 6 : 3;
        std::vector<double> q(keys.size() * cols);
        parallelPer(q.size(), [&](std::size_t i) {
            const int c = static_cast<int>(i % cols);
            const int key = keys[i / cols];
            if (c < 3) q[i] = flowOf(p, pipes, key, 0.5 * c, {});
            else q[i] = flowOf(p, pipes, key, c == 5 ? 1.0 : 0.5, {false, c == 4, c != 4});
        });
        std::printf("%s\n", name);
        for (std::size_t k = 0; k < keys.size(); ++k)
        {
            std::printf("%d", keys[k]);
            for (int c = 0; c < cols; ++c) std::printf(" %.3f", q[k * cols + c]);
            const auto e = wood::embouchureAt(p, keys[k], 1.0);
            std::printf(" | ff %.0f Pa close %.0f open %.2f mm\n", e.pressurePa, e.lip.closingPressurePa, 1000 * e.lip.openingM);
        }
    }
}
