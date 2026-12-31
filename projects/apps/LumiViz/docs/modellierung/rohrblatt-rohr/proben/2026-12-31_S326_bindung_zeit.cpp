// 37-8a: percent of real time of a tone with a change of the fingering every 100 ms, against single notes of both keys; taken in turn
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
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
        const wood::ReedPipeStroke s[] = {stroke(key, false), stroke(key - 1, false), stroke(key, true)};
        std::vector<double> x[4];
        // a slide of an octave up to the key: 0.6 of 1 s
        const auto hz = [](int k) { return 440.0 * std::exp2((k - 69) / 12.0); };
        ToneJob j = singleNote(key - 12, hz(key - 12), -10, 38400, 48000, 48000);
        ChainNote b = j.notes.front();
        b.start = 38400, b.end = 48000, b.note = key, b.hz = hz(key), b.slur = Slur::Slide;
        j.notes.push_back(b), j.seed = 7;
        std::vector<float> t;
        for (int i = 0; i < 25; ++i)
            for (int k = 0; k < 4; ++k)
            {
                const auto t0 = std::chrono::steady_clock::now();
                if (k == 3) core.compute(j, t);
                else wood::computeReedPipe(p, pipes, s[k], 48000, t);
                x[k].push_back(100.0 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            }
        for (auto& v : x) std::sort(v.begin(), v.end());
        std::printf("%-18s %3d: key %.2f / %.2f, key below %.2f / %.2f, bound %.2f / %.2f, slide %.2f / %.2f (least / median)\n", name, key, x[0][0], x[0][12], x[1][0], x[1][12], x[2][0], x[2][12], x[3][0], x[3][12]);
    }
}
