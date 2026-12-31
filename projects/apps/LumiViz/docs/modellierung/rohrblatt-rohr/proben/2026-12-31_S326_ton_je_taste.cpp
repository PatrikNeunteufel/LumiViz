// 37-7f: search, settle and measure at the core.
// tune.exe search <instrument> <start|none|file> <out> [generations] [seed]     the curves of pressure and lip, all of them settled
// tune.exe measure <instrument> <start|file> <out.tsv> [soft|seed=n|lip=x]      columns of 2026-12-30_S325_ansatz_ziele.py check
#include "../../../../projects/apps/LumiViz/docs/modellierung/rohrblatt-rohr/proben/2026-12-30_S326_startkurven.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;

static std::vector<std::string> tunedNames()
{
    std::vector<std::string> v;
    for (const auto& a : wood::coreType().table.values) if (a.tuned) v.push_back(a.name);
    return v;
}

static wood::ReedPipePerformance load(const std::string& name, const std::string& from)
{
    if (from == "start") return reedstart::performance(name);
    const auto& all = wood::presets();
    const auto preset = std::find_if(all.begin(), all.end(), [&](const wood::Preset& p) { return p.name == name; });
    if (from == "none") return preset->performance;
    Values w = wood::valuesFrom(preset->performance);
    std::ifstream file(from);
    for (std::string line; std::getline(file, line);)
    {
        std::istringstream in(line);
        std::string who; int key = 0;
        if (!(in >> who >> key) || who != name) continue;
        for (const std::string& n : tunedNames()) { double x = 0; in >> x; std::get<Curve>(*w.find(n)).points.push_back({key, x}); }
    }
    return wood::performanceFrom(w);
}

int main(int n, char** v)
{
    const std::string what = v[1], name = v[2], out = v[4];
    wood::ReedPipePerformance p = load(name, v[3]);
    const wood::PipeSet pipes(p.instrument, airAt(p.airC));
    const auto t0 = std::chrono::steady_clock::now();
    const auto passed = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    if (what == "search")
    {
        measure::ReedPipeSearch s;
        if (n > 5) s.generations = std::atoi(v[5]);
        if (n > 6) s.seed = std::strtoull(v[6], nullptr, 10);
        p = measure::searchReedPipe(p, pipes, s);
        std::printf("%s search %.0f s", name.c_str(), passed());
        p = measure::settleReedPipe(p, pipes);
        std::printf(", settled %.0f s\n", passed());
        const Values w = wood::valuesFrom(p);
        std::FILE* f = std::fopen(out.c_str(), "wb");
        for (const auto& fingering : p.instrument.fingerings)
        {
            std::fprintf(f, "%s %d", name.c_str(), fingering.key);
            for (const std::string& c : tunedNames()) std::fprintf(f, " %.6g", valueAtNote(std::get<Curve>(*w.find(c)), fingering.key, Scale::Linear));
            std::fprintf(f, "\n");
        }
        std::fclose(f);
        return 0;
    }
    measure::PipePlay play;
    if (n > 5)
    {
        const std::string a = v[5];
        play.soft = a == "soft";
        if (a.rfind("seed=", 0) == 0) play.seed = static_cast<std::uint32_t>(std::atoi(a.c_str() + 5));
        if (a.rfind("lip=", 0) == 0) play.lip = std::atof(a.c_str() + 4);
    }
    const auto& f = p.instrument.fingerings;
    std::vector<measure::PipeTone> t(5 * f.size());
    parallelPer(t.size(), [&](std::size_t j) {
        measure::PipePlay q = play;
        q.strength = 0.25 * static_cast<double>(j % 5);
        if (q.seed != 0) q.seed = q.seed * 7919 + static_cast<std::uint32_t>(j);
        t[j] = measure::measurePipeTone(p, pipes, f[j / 5].key, q);
    });
    std::FILE* o = std::fopen(out.c_str(), "wb");
    std::fprintf(o, "key\treg\tlip\tP\tpM\tH\tfr\tq\thz\tper\tpeak\tloud\tcentroid\tonset\th1\th2\th3\th4\th5\th6\th7\th8\th9\th10\tbetween\n");
    for (std::size_t j = 0; j < t.size(); ++j)
    {
        const int key = f[j / 5].key;
        const wood::Embouchure e = wood::embouchureAt(p, key, 0.25 * static_cast<double>(j % 5));
        std::fprintf(o, "%d\t%d\t%d\t%.0f\t%.3f\t%.4f\t%.1f\t%.3f\t%.3f\t%d\t0\t%.2f\t%.3f\t%.1f", key, f[j / 5].resonance, static_cast<int>(j % 5), e.pressurePa, e.lip.closingPressurePa / 1000,
                     e.lip.openingM * 1000, e.lip.resonanceHz, e.lip.damping, 440 * std::exp2((key - 69) / 12.0 + t[j].cent / 1200), t[j].inRegister ? 1 : 0, t[j].loudnessDb, t[j].centroid,
                     t[j].onsetMs);
        for (const double h : t[j].partialDb) std::fprintf(o, "\t%.1f", h);
        std::fprintf(o, "\t%.1f\n", t[j].betweenDb);
    }
    std::fclose(o);
    std::printf("%s measured %.1f s\n", name.c_str(), passed());
}
