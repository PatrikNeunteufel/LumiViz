// 37-8d: the clarinet searched again with a price on a flow that falls with the strength.
// klarinette_fluss.exe <instrument> <price> [search] : with `search` tunes and writes <instrument>_<price>.txt; always reports flow, loudness and timbre.
#include "tuner_fluss.inc"
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include <chrono>
#include <cstdio>
#include <fstream>
namespace lumi::flowmeasure { double g_price = 0.0; }
namespace flow = lumi::flowmeasure;
#include "InstrumentCore/Pool.hpp"
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

int main(int argc, char** argv)
{
    const std::string name = argv[1];
    flow::g_price = std::atof(argv[2]);
    auto p = reedpipe::performance(name);
    const wood::PipeSet pipes(p.instrument, lumi::core_models::airAt(p.airC));
    if (argc > 3)
    {
        const auto t0 = std::chrono::steady_clock::now();
        p = flow::settleReedPipe(flow::searchReedPipe(p, pipes, {}), pipes);
        std::printf("search %.0f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        std::ofstream(name + "_" + argv[2] + ".txt") << [&] {
            std::string all;
            for (const auto& l : reedpipe::linesOf(name, wood::valuesFrom(p), reedpipe::tuned().at(name).inputs)) all += l + "\n";
            return all;
        }();
    }
    const auto& keys = p.instrument.fingerings;
    struct Row { flow::PipeTone t[5]; int seeds = 0; };
    std::vector<Row> rows(keys.size());
    parallelPer(keys.size(), [&](std::size_t i) {
        for (int s = 0; s < 5; ++s) rows[i].t[s] = flow::measurePipeTone(p, pipes, keys[i].key, {0.25 * s, 0.0, false, 0, 1.0});
        for (const double s : {0.0, 0.5, 1.0})
            for (std::uint32_t seed = 11; seed < 21; ++seed) rows[i].seeds += flow::measurePipeTone(p, pipes, keys[i].key, {s, 0.0, false, seed * 104729u, 1.0}).inRegister;
    });
    int falls = 0, lost = 0, seeds = 0;
    double sum[5] = {}, dyn = 0;
    for (std::size_t i = 0; i < keys.size(); ++i)
    {
        const Row& r = rows[i];
        for (int s = 0; s < 5; ++s) sum[s] += r.t[s].flow / keys.size(), lost += !r.t[s].inRegister;
        falls += r.t[4].flow < r.t[0].flow, seeds += r.seeds, dyn += (r.t[4].loudnessDb - r.t[0].loudnessDb) / keys.size();
    }
    std::printf("%s price %s: flow pp %.3f mf %.3f ff %.3f l/s; ff under pp %d of %zu; lost %d; seeds in register %d of %zu; pp to ff %.1f dB\n", name.c_str(), argv[2], sum[0], sum[2],
                sum[4], falls, keys.size(), lost, seeds, 30 * keys.size(), dyn);
    // the timbre against the recordings: median per register and strength over the tolerance
    for (const auto& g : p.goal.timbre)
    {
        const int s = static_cast<int>(4 * g.strength + 0.5);
        std::printf("  R%d %s:", g.resonance, s == 0 ? "pp" : s == 2 ? "mf" : "ff");
        int out = 0;
        for (int h = 0; h < 11; ++h)
        {
            std::vector<double> v;
            for (std::size_t i = 0; i < keys.size(); ++i)
                if (keys[i].resonance == g.resonance && rows[i].t[s].inRegister) v.push_back(h < 10 ? rows[i].t[s].partialDb[h] - g.partialDb[h] : std::log(rows[i].t[s].centroid / g.centroid) / std::log(1.22));
            if (v.empty()) continue;
            std::sort(v.begin(), v.end());
            const double m = v[v.size() / 2], limit = h < 10 ? (h < 4 ? 3.0 : 5.0) * p.goal.timbreTolerance : 1.0;
            if (std::abs(m) > limit) ++out;
            std::printf(" %+.1f", m);
        }
        std::printf("  outside %d\n", out);
    }
}
