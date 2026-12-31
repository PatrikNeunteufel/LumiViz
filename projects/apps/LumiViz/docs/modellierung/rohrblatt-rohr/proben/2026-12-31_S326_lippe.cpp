// 37-8b: how far the lip alone pulls the sounding pitch at every key, mf, against the note as tuned, and where the register breaks.
// The lip closes less and lies looser on the reed (resonance lower) or the other way round; the note keeps its fingering and the time of the calculation.
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include <algorithm>
#include <cstdio>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;
int main()
{
    for (const char* name : {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"})
    {
        wood::ReedPipePerformance p = reedpipe::performance(name);
        const wood::PipeSet pipes(p.instrument, airAt(p.airC));
        const double resonance[] = {0.5, 0.7, 0.85, 1.0, 1.2, 1.5}, opening[] = {0.8, 1.0, 1.3, 1.6};
        std::vector<int> keys;
        for (const auto& f : p.instrument.fingerings) if ((f.key - p.noteMin) % 3 == 0) keys.push_back(f.key);
        struct Way { wood::ReedPipePerformance p; };
        std::vector<Way> ways;
        for (const double r : resonance)
            for (const double o : opening)
            {
                wood::ReedPipePerformance q = p;
                for (auto& x : q.resonance.points) x.value *= r;
                for (auto* c : {&q.openingPp, &q.openingFf}) for (auto& x : c->points) x.value *= o;
                for (auto* c : {&q.closingPp, &q.closingFf}) for (auto& x : c->points) x.value *= o;
                ways.push_back({q});
            }
        std::vector<measure::PipeTone> t(keys.size() * ways.size());
        parallelPer(t.size(), [&](std::size_t i) { t[i] = measure::measurePipeTone(ways[i % ways.size()].p, pipes, keys[i / ways.size()], {0.5, 0.0, false, 0, 0.6}); });
        std::printf("%s\n", name);
        for (std::size_t k = 0; k < keys.size(); ++k)
        {
            double low = 0.0, high = 0.0;
            int astray = 0;
            for (std::size_t w = 0; w < ways.size(); ++w)
            {
                const auto& x = t[k * ways.size() + w];
                if (std::abs(x.cent) > 350.0 || !x.inRegister) { ++astray; continue; }
                low = std::min(low, x.cent), high = std::max(high, x.cent);
            }
            std::printf("  %d (R%d): %5.0f ... %4.0f cent, astray %d of %zu\n", keys[k], wood::fingeringFor(p.instrument, keys[k])->resonance, low, high, astray, ways.size());
        }
    }
}
