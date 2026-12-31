// 37-8c, from 37-8a: percent of real time of a tone with a change of the fingering every 100 ms, against single notes of both keys; taken in turn
#include "../../../../tests/common/TestSupport/ReedPipeTuned.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
int main()
{
    for (const char* name : {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"})
    {
        wood::ReedPipePerformance p = reedpipe::performance(name);
        if (const char* e = std::getenv("STEP")) p.stepS = std::atof(e);
        const wood::ReedPipeCore core(p);
        const wood::PipeSet pipes(p.instrument, airAt(p.airC));
        const int key = p.noteMax - 1;
        const auto stroke = [&](int k, bool chain) {
            wood::ReedPipeStroke a;
            a.note = k, a.hz = 440.0 * std::exp2((k - 69) / 12.0), a.holdS = 1.0, a.strength.value = 0.5, a.seed = 7, a.vibratoCent.value = 20.0;
            a.strength.lane.points = {{0, 0.0}, {48000, 1.0}};
            for (int i = 1; chain && i < 10; ++i)
            {
                wood::ReedPipeStroke::Link l;
                l.startS = 0.1 * i, l.note = i % 2 ? k - 1 : k, l.hz = 440.0 * std::exp2((l.note - 69) / 12.0), l.strength = a.strength;
                a.chain.push_back(l);
            }
            return a;
        };
        const wood::ReedPipeStroke plain = stroke(key, false);
        std::vector<wood::ReedPipeStroke> s(6, plain);
        s[1].slap = true, s[2].colour.flutter = true, s[3].colour.growl = true, s[4].colour.subtone = true, s[5].holdS = 0.2, s[5].tongueEnds = true;
        std::vector<double> x[6];
        std::vector<float> t;
        for (int i = 0; i < 25; ++i)
            for (int k = 0; k < 6; ++k)
            {
                const auto t0 = std::chrono::steady_clock::now();
                wood::computeReedPipe(p, pipes, s[k], 48000, t);
                x[k].push_back(100.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
        for (auto& v : x) std::sort(v.begin(), v.end());
        const char* what[] = {"plain", "slap", "flutter", "growl", "subtone", "staccato"};
        std::printf("%-18s %3d:", name, key);
        for (int k = 0; k < 6; ++k) std::printf(" %s %.2f / %.2f", what[k], x[k][0], x[k][12]);
        std::printf(" (least / median)\n");
    }
}
