// 37-8b: legato by the size of the step: pairs in their register and depth of the dip. schritt.exe <instrument> (<finger ms> <lip ms> <damping> | preset)...
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;
int main(int n, char** v)
{
    for (const char* name : {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"})
    {
        const wood::ReedPipePerformance preset = reedpipe::performance(name);
        const wood::PipeSet pipes(preset.instrument, airAt(preset.airC));
        std::printf("%s\n", name);
        for (int at = 1; at < n; )
        {
            wood::ReedPipePerformance p = preset;
            std::string title = v[at];
            if (title == "preset") ++at;
            else
            {
                p.fingerS = 1e-3 * std::atof(v[at]), p.lipMoveS = 1e-3 * std::atof(v[at + 1]), p.slurDamping = std::atof(v[at + 2]);
                title += std::string("/") + v[at + 1] + "/" + v[at + 2], at += 3;
            }
            std::printf("  %-10s", title.c_str());
            for (const int d : {1, 2, 3, 4, 5, 7})
                for (const bool other : {false, true})
                {
                    struct Pair { int a, b; double s; };
                    std::vector<Pair> x;
                    for (const auto& f : p.instrument.fingerings)
                        for (const int sign : {-1, 1})
                            if (const auto* g = wood::fingeringFor(p.instrument, f.key + sign * d); g != nullptr && (g->resonance != f.resonance) == other && (d < 3 || other || f.key % 2 == 0))
                                for (const double s : {0.0, 0.5, 1.0}) x.push_back({f.key, f.key + sign * d, s});
                    std::vector<measure::PipeSlur> r(x.size());
                    parallelPer(x.size(), [&](std::size_t i) { r[i] = measure::measurePipeSlur(p, pipes, x[i].a, x[i].b, {x[i].s, 0.0, false, 0, 0.4}, false); });
                    int good = 0;
                    std::vector<double> dip;
                    for (const auto& q : r) good += q.second.inRegister, dip.push_back(q.dipDb);
                    std::sort(dip.begin(), dip.end());
                    std::printf(" |%d%s %d/%zu %.0f", d, other ? "R" : "", good, x.size(), dip[dip.size() / 2]);
                }
            std::printf("\n");
        }
    }
}
