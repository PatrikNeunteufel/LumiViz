// 37-8a: bound pairs. slur.exe <finger ms> <lip ms> <tongued 0|1> <depth> <width ms> [list] -> per instrument: pairs whose second note is in its register
// Pairs: every key with -12, -7, -5, -2, -1, 1, 2, 5, 7, 12 semitones, at pp, mf, ff.
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include <cstdlib>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;
int main(int n, char** v)
{
    const double finger = std::atof(v[1]) * 1e-3, lip = std::atof(v[2]) * 1e-3, depth = std::atof(v[4]), width = std::atof(v[5]) * 1e-3;
    const bool tongued = std::atoi(v[3]) != 0;
    int allGood = 0, all = 0;
    for (const char* name : reedpipe::kNames) if (const char* only = std::getenv("ONLY"); only == nullptr || std::string(name).rfind(only, 0) == 0)
    {
        wood::ReedPipePerformance p = reedpipe::performance(name);
        if (std::getenv("PRESET") == nullptr) p.fingerS = finger, p.lipMoveS = lip, p.softTongueDepth = depth, p.softTongueS = width;
        const wood::PipeSet pipes(p.instrument, airAt(p.airC));
        struct Pair { int a, b; double s; measure::PipeSlur r; };
        std::vector<Pair> x;
        for (const auto& f : p.instrument.fingerings) if (std::getenv("HALF") == nullptr || f.key % 2 == 0)
            for (const int d : {-12, -7, -5, -2, -1, 1, 2, 5, 7, 12})
                if (pipes.at(f.key + d) != nullptr)
                    for (const double s : {0.0, 0.5, 1.0}) x.push_back({f.key, f.key + d, s, {}});
        parallelPer(x.size(), [&](std::size_t i) { x[i].r = measure::measurePipeSlur(p, pipes, x[i].a, x[i].b, {x[i].s, 0.0, false, 0, 0.4}, tongued); });
        int good = 0, cross = 0, crossGood = 0;
        std::vector<double> settled, dip;
        std::string missed;
        for (const Pair& q : x)
        {
            const bool other = wood::fingeringFor(p.instrument, q.a)->resonance != wood::fingeringFor(p.instrument, q.b)->resonance;
            good += q.r.second.inRegister, cross += other, crossGood += other && q.r.second.inRegister;
            if (q.r.second.inRegister) settled.push_back(q.r.settledMs), dip.push_back(q.r.dipDb);
            else if (missed.size() < 4000) missed += " " + std::to_string(q.a) + ">" + std::to_string(q.b) + (q.s == 0 ? "pp" : q.s < 1 ? "mf" : "ff") + "(" + std::to_string(static_cast<int>(std::lround(q.r.second.cent))) + ")";
        }
        std::sort(settled.begin(), settled.end()), std::sort(dip.begin(), dip.end());
        std::printf("%-18s %4d of %4zu | across registers %3d of %3d | settled median %3.0f, 90 %% %3.0f ms | dip median %5.1f, 10 %% %5.1f dB\n", name, good, x.size(), crossGood, cross,
                    settled[settled.size() / 2], settled[settled.size() * 9 / 10], dip[dip.size() / 2], dip[dip.size() / 10]);
        if (n > 6) std::printf("   missed:%s\n", missed.c_str());
        allGood += good, all += static_cast<int>(x.size());
    }
    std::printf("all %d of %d\n", allGood, all);
}
