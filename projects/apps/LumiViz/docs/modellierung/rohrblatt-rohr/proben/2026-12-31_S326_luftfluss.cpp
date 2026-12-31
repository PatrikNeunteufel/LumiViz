// 37-8d: adds the three curves of the air flow to a copy of reed_pipe.txt (ts/werte; its last three columns may hold anything) and checks the law
// between the measured strengths. flusskurven.exe <out>
#include "ts/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;

int main(int, char** argv)
{
    std::ofstream out(argv[1], std::ios::binary);
    out << "curves";
    for (const std::string& n : reedpipe::tunedNames()) out << " " << n;
    out << "\n";
    for (const char* name : reedpipe::kNames)
    {
        auto p = reedpipe::performance(name);
        const wood::PipeSet pipes(p.instrument, airAt(p.airC));
        std::vector<int> keys;
        for (const auto& f : p.instrument.fingerings) keys.push_back(f.key);
        std::vector<double> q(keys.size() * 8);  // five strengths, subtone, flutter, growl at mf
        parallelPer(q.size(), [&](std::size_t i) {
            const std::size_t c = i % 8;
            measure::PipePlay play;
            play.strength = c < 5 ? 0.25 * static_cast<double>(c) : 0.5;
            q[i] = measure::measureAirFlow(p, pipes, keys[i / 8], play, {c == 6, c == 7, c == 5});
        });
        Curve* const curves[] = {&p.airFlowPp, &p.airFlowMf, &p.airFlowFf};
        for (int c = 0; c < 3; ++c)
        {
            curves[c]->points.clear();
            for (std::size_t k = 0; k < keys.size(); ++k) curves[c]->points.push_back({keys[k], q[k * 8 + 2 * c]});
        }
        const std::string inputs = reedpipe::tuned().at(name).inputs;
        for (const std::string& l : reedpipe::linesOf(name, wood::valuesFrom(p), inputs)) out << l << "\n";
        double worst = 0, sum = 0;
        std::vector<double> colour[3];
        int where = 0, falling = 0;
        for (std::size_t k = 0; k < keys.size(); ++k)
        {
            for (const int c : {1, 3})
            {
                const double off = std::log2(wood::airFlowAt(p, keys[k], 0.25 * c) / q[k * 8 + c]);
                sum += std::abs(off);
                if (std::abs(off) > std::abs(worst)) worst = off, where = keys[k] * 10 + c;
            }
            falling += q[k * 8 + 4] < q[k * 8];
            for (int c = 0; c < 3; ++c) colour[c].push_back(q[k * 8 + 5 + c] / q[k * 8 + 2]);
        }
        for (auto& v : colour) std::sort(v.begin(), v.end());
        std::printf("%-18s between: mean %.1f %%, worst %.0f %% at %d; ff under pp at %d of %zu keys; subtone %.2f flutter %.2f growl %.2f of mf\n", name,
                    100 * (std::exp2(sum / (2 * keys.size())) - 1), 100 * (std::exp2(worst) - 1), where, falling, keys.size(), colour[0][keys.size() / 2],
                    colour[1][keys.size() / 2], colour[2][keys.size() / 2]);
    }
}
