// S331 (38-8a to 38-8c): the bound notes, slides, trills and the ways of the tongue on the core `jetPipe`, all four instruments of the class.
//   <exe> bind [name=value ...]      bound notes: register, dip, time to settle; name=value sets a number of the table, ONLY=<name> one instrument
//   <exe> gestures [name=value ...]  slides, trills, flutter tongue
//   <exe> head | vibrato | organ     the line head of the shakuhachi, the vibrato of all keys, swell and tremulant
// Build like the other probes, with InstrumentMeasure, AudioCore and tests/common/TestSupport as well.
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/JetPipeTuning.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"
#include "JetPipeTuned.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

using namespace lumi;
using namespace lumi::core_models;
namespace wood = core_models::woodwind;

namespace
{
double keyHz(int k) { return 440.0 * std::exp2((k - 69) / 12.0); }
double median(std::vector<double> v) { if (v.empty()) return NAN; std::sort(v.begin(), v.end()); return v[v.size() / 2]; }

wood::JetPipePerformance performance(const char* name, int argc, char** argv)
{
    Values w = jetpipe::values(name);
    for (int i = 2; i < argc; ++i)
        if (char* e = std::strchr(argv[i], '='))
        {
            const std::string n(argv[i], e);
            if (w.find(n) == nullptr) { std::printf("unknown %s\n", n.c_str()); std::exit(1); }
            if (std::holds_alternative<std::int64_t>(*w.find(n))) w.set(n, static_cast<std::int64_t>(std::atoi(e + 1)));
            else w.set(n, std::atof(e + 1));
        }
    return wood::jet::performanceFrom(w);
}

void bind(const char* name, int argc, char** argv)
{
    const wood::JetPipePerformance p = performance(name, argc, argv);
    const wood::FlutePipes pipes = wood::pipesOf(p);
    struct Pair { int a, b; double s; };
    std::vector<Pair> pairs;
    for (const wood::Fingering& f : p.instrument.fingerings)
        if (f.key % 2 == 0)
            for (const int d : {-12, -7, -5, -2, -1, 1, 2, 5, 7, 12})
                if (pipes.at(f.key + d) != nullptr)
                    for (const double s : {0.0, 0.5, 1.0}) pairs.push_back({f.key, f.key + d, s});
    for (const bool tongued : {false, true})
    {
        std::vector<measure::PipeSlur> r(pairs.size());
        parallelPer(r.size(), [&](std::size_t i) { r[i] = measure::measureJetSlur(p, pipes, pairs[i].a, pairs[i].b, {pairs[i].s, 0.0, 0, 0.6}, tongued); });
        int good = 0;
        std::map<int, std::pair<int, int>> by;
        std::vector<double> settled[2], dip[2];
        std::string missed;
        for (std::size_t i = 0; i < r.size(); ++i)
        {
            const int d = pairs[i].b - pairs[i].a;
            auto& [g, n] = by[d];
            ++n;
            if (r[i].second.inRegister) ++g, ++good, settled[std::abs(d) > 2].push_back(r[i].settledMs), dip[std::abs(d) > 2].push_back(r[i].dipDb);
            else if (missed.size() < 420) missed += " " + std::to_string(pairs[i].a) + ">" + std::to_string(pairs[i].b) + "@" + std::to_string(pairs[i].s).substr(0, 3);
        }
        std::printf("%-11s %s %4d of %4zu (%.1f %%); steps settled %.0f ms, dip %.1f dB; leaps %.0f ms, %.1f dB; by interval", name, tongued ? "soft  " : "legato", good, r.size(), 100.0 * good / r.size(),
                    median(settled[0]), median(dip[0]), median(settled[1]), median(dip[1]));
        for (const auto& [d, c] : by) std::printf(" %+d:%d/%d", d, c.first, c.second);
        std::printf("\n   missed%s\n", missed.c_str());
    }
}

void gestures(const char* name, int argc, char** argv)
{
    const wood::jet::JetPipeCore core(performance(name, argc, argv));
    const wood::JetPipePerformance p = performance(name, argc, argv);
    const wood::FlutePipes pipes = wood::pipesOf(p);
    struct Case { ToneJob job; int last; std::string kind, name; };
    std::vector<Case> cases;
    for (const wood::Fingering& f : p.instrument.fingerings)
        if (f.key % 2 == 0)
            for (const int level : {-30, -10, 0})
            {
                const std::string where = " " + std::to_string(f.key) + "@" + std::to_string(level);
                for (const int d : {-12, -7, -3, 3, 7, 12})
                    if (pipes.at(f.key + d) != nullptr)
                    {
                        ToneJob j = singleNote(f.key, keyHz(f.key), level, 36000, 72000, 48000);
                        ChainNote n = j.notes.front();
                        n.start = n.end, n.end = j.frames, n.note = f.key + d, n.hz = keyHz(n.note), n.slur = Slur::Slide;
                        j.notes.push_back(n);
                        cases.push_back({std::move(j), f.key + d, "slide", where + (d > 0 ? "+" : "") + std::to_string(d)});
                    }
                for (const int d : {1, 2})
                    for (const double rate : {4.0, 6.0, 8.0})
                        if (pipes.at(f.key + d) != nullptr)
                        {
                            ToneJob j = singleNote(f.key, keyHz(f.key), level, 60000, 60000, 48000);
                            j.notes.front().trill = {d, rate, 0.1};
                            cases.push_back({std::move(j), f.key, "trill", where + "+" + std::to_string(d) + "/" + std::to_string(static_cast<int>(rate))});
                        }
                ToneJob j = singleNote(f.key, keyHz(f.key), level, 48000, 48000, 48000);
                j.notes.front().flutter = true;
                cases.push_back({j, f.key, "flutter", where});
                j.notes.front().flutter = false;
                cases.push_back({std::move(j), f.key, "held", where});
            }
    std::vector<char> good(cases.size());
    std::vector<double> swing(cases.size(), NAN), loud(cases.size());
    parallelPer(cases.size(), [&](std::size_t i) {
        std::vector<float> tone;
        core.compute(cases[i].job, tone);
        const std::size_t n = std::min<std::size_t>(tone.size(), 7200);
        const std::vector<double> end(tone.end() - static_cast<std::ptrdiff_t>(n), tone.end());
        const double hz = keyHz(cases[i].last);
        for (const double x : measure::pitch(end, 48000, 0.45 * hz, 3.2 * hz, 2.0 / hz, 0.005, 0.25).hz) good[i] |= x > 0.0 && std::abs(1200.0 * std::log2(x / hz)) < 60.0;
        // level: how far frames of 10 ms swing in the last third, and as a whole
        double most = 0.0, least = 1e30, all = 0.0;
        for (std::size_t k = 2 * tone.size() / 3; k + 480 <= tone.size(); k += 240)
        {
            double e = 0.0;
            for (std::size_t q = k; q < k + 480; ++q) e += static_cast<double>(tone[q]) * tone[q];
            most = std::max(most, e), least = std::min(least, e), all += e;
        }
        swing[i] = 10.0 * std::log10(most / (least + 1e-30)), loud[i] = 10.0 * std::log10(all + 1e-30);
    });
    for (const char* kind : {"slide", "trill", "flutter", "held"})
    {
        int all = 0, n = 0;
        std::string missed;
        std::vector<double> s;
        for (std::size_t i = 0; i < cases.size(); ++i)
            if (cases[i].kind == kind)
            {
                ++n, all += good[i], s.push_back(swing[i]);
                if (!good[i] && missed.size() < 300) missed += cases[i].name;
            }
        std::printf("%-11s %-8s %4d of %4d (%.1f %%), level swings %.1f dB;%s\n", name, kind, all, n, 100.0 * all / n, median(s), missed.c_str());
    }
}
}  // namespace


int headProbe()
{
    for (const double soft : {0.0, 2.0})
    {
        wood::JetPipePerformance p = performance("shakuhachi", 0, nullptr);
        p.headSoftDb = soft;
        const wood::FlutePipes pipes = wood::pipesOf(p);
        p = measure::settleJetPipe(p, pipes);
        std::vector<double> low, high;
        for (const auto& x : p.headLowCent.points) low.push_back(x.value);
        for (const auto& x : p.headHighCent.points) high.push_back(x.value);
        std::printf("soft %.1f: mouth alone at -1: median %.0f cent (%.0f ... %.0f), at +0.5: %.0f (%.0f ... %.0f)\n", soft, median(low), *std::min_element(low.begin(), low.end()),
                    *std::max_element(low.begin(), low.end()), median(high), *std::min_element(high.begin(), high.end()), *std::max_element(high.begin(), high.end()));
        const auto& keys = p.instrument.fingerings;
        const double heads[] = {0.0, -0.5, -1.0, -1.5, -2.0, 0.25, 0.5};
        for (const double s : {0.0, 0.5, 1.0})
        {
            std::vector<std::vector<measure::PipeTone>> t(7, std::vector<measure::PipeTone>(keys.size()));
            parallelPer(7 * keys.size(), [&](std::size_t j) { t[j % 7][j / 7] = measure::measureJetTone(p, pipes, keys[j / 7].key, {s, 0.0, 0, 2.0, heads[j % 7]}); });
            for (std::size_t h = 0; h < 7; ++h)
            {
                int in = 0;
                std::vector<double> cent, loud, bright;
                std::string off;
                for (std::size_t i = 0; i < keys.size(); ++i)
                {
                    const double e = t[h][i].cent - 100.0 * heads[h];
                    if (std::abs(e) < 50.0) ++in, cent.push_back(e), loud.push_back(t[h][i].loudnessDb - t[0][i].loudnessDb), bright.push_back(t[h][i].centroid / t[0][i].centroid);
                    else off += " " + std::to_string(keys[i].key);
                }
                std::vector<double> a;
                for (const double x : cent) a.push_back(std::abs(x));
                std::printf("  strength %.1f head %+.2f: %2d of %zu in the register, off by %+.0f cent (median |%.0f|), %+.1f LU, centroid x%.2f;%s\n", s, heads[h], in, keys.size(), median(cent), median(a),
                            median(loud), median(bright), off.c_str());
            }
        }
    }
    return 0;
}

/// The core with a vibrato of 17 cents: register, swing of pitch and level; and every way of the line head through the job.
int vibratoProbe(const char* name)
{
    const wood::JetPipePerformance p = performance(name, 0, nullptr);
    const wood::jet::JetPipeCore core(p);
    for (const double cents : {17.0, 30.0, 60.0})
        for (const int level : {-30, -10, 0})
        {
            const auto& keys = p.instrument.fingerings;
            std::vector<char> good(keys.size());
            std::vector<double> pitchRms(keys.size()), levelRms(keys.size());
            parallelPer(keys.size(), [&](std::size_t i) {
                const double hz = keyHz(keys[i].key);
                ToneJob j = singleNote(keys[i].key, hz, level, 96000, 96000, 48000);
                j.lanes.push_back({std::string(lane::kVibrato), {{0, cents}}});
                std::vector<float> tone;
                core.compute(j, tone);
                const std::vector<double> x(tone.begin() + 48000, tone.end());
                int n = 0, in = 0;
                double sum = 0.0, sq = 0.0;
                for (const double f : measure::pitch(x, 48000, 0.45 * hz, 3.2 * hz, std::max(0.03, 3.0 / hz), 0.01, 0.25).hz)
                {
                    const double c = f > 0.0 ? 1200.0 * std::log2(f / hz) : 9999.0;
                    ++n;
                    if (std::abs(c) < 50.0 + cents) ++in, sum += c, sq += c * c;
                }
                good[i] = in >= 0.97 * n;
                pitchRms[i] = in ? std::sqrt(std::max(0.0, sq / in - sum / in * sum / in)) : NAN;
                std::vector<double> l;
                for (std::size_t k = 0; k + 1920 <= x.size(); k += 480)
                {
                    double e = 0.0;
                    for (std::size_t q = k; q < k + 1920; ++q) e += x[q] * x[q];
                    l.push_back(10.0 * std::log10(e + 1e-30));
                }
                double m = 0.0, v = 0.0;
                for (const double y : l) m += y / l.size();
                for (const double y : l) v += (y - m) * (y - m) / l.size();
                levelRms[i] = std::sqrt(v);
            });
            std::string off;
            int all = 0;
            for (std::size_t i = 0; i < keys.size(); ++i) if (good[i]) ++all; else off += " " + std::to_string(keys[i].key);
            std::printf("%-11s vibrato %2.0f level %3d: %2d of %zu stay, pitch %.1f cent, level %.2f dB rms;%s\n", name, cents, level, all, keys.size(), median(pitchRms), median(levelRms), off.c_str());
        }
    return 0;
}

int organProbe()
{
    const wood::JetPipePerformance p = performance("pipe_organ", 0, nullptr);
    const wood::jet::JetPipeCore core(p);
    const auto& keys = p.instrument.fingerings;
    std::vector<double> depthDb(keys.size()), centSwing(keys.size()), closed(keys.size());
    std::vector<char> same(keys.size()), good(keys.size());
    parallelPer(keys.size(), [&](std::size_t i) {
        const double hz = keyHz(keys[i].key);
        ToneJob j = singleNote(keys[i].key, hz, 0, 96000, 96000, 48000);
        std::vector<float> plain, open, shut, trem;
        core.compute(j, plain);
        j.lanes = {{std::string(wood::jet::kLaneSwell), {{0, 1.0}}}, {std::string(lane::kExpression), {{0, 0.3}}}};
        core.compute(j, open);
        same[i] = plain == open;
        j.lanes = {{std::string(wood::jet::kLaneSwell), {{0, 0.0}}}};
        core.compute(j, shut);
        j.lanes = {{std::string(wood::jet::kLaneTremulant), {{0, 1.0}}}};
        core.compute(j, trem);
        const auto energy = [](const std::vector<float>& x) { double e = 1e-30; for (std::size_t k = 48000; k < x.size(); ++k) e += static_cast<double>(x[k]) * x[k]; return e; };
        closed[i] = 10.0 * std::log10(energy(shut) / energy(plain));
        double most = -1e9, least = 1e9, hi = -1e9, lo = 1e9;
        const std::vector<double> x(trem.begin() + 48000, trem.end());
        for (std::size_t k = 0; k + 1440 <= x.size(); k += 480)
        {
            double e = 1e-30;
            for (std::size_t q = k; q < k + 1440; ++q) e += x[q] * x[q];
            most = std::max(most, 10.0 * std::log10(e)), least = std::min(least, 10.0 * std::log10(e));
        }
        int n = 0, in = 0;
        for (const double f : measure::pitch(x, 48000, 0.45 * hz, 3.2 * hz, std::max(0.03, 3.0 / hz), 0.01, 0.25).hz)
        {
            const double c = f > 0.0 ? 1200.0 * std::log2(f / hz) : 9999.0;
            ++n;
            if (std::abs(c) < 80.0) ++in, hi = std::max(hi, c), lo = std::min(lo, c);
        }
        good[i] = in >= 0.97 * n, depthDb[i] = most - least, centSwing[i] = hi - lo;
    });
    int all = 0, equal = 0;
    std::string off;
    for (std::size_t i = 0; i < keys.size(); ++i) { equal += same[i]; if (good[i]) ++all; else off += " " + std::to_string(keys[i].key); }
    std::printf("organ: open swell and expression leave %d of %zu bit for bit; closed %.1f dB; tremulant: %d stay, level %.1f dB and pitch %.0f cent from peak to peak;%s\n", equal, keys.size(), median(closed), all,
                median(depthDb), median(centSwing), off.c_str());
    return 0;
}

int main(int argc, char** argv)
{
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "head") return headProbe();
    if (what == "organ") return organProbe();
    if (what == "vibrato") { for (const char* n : {"flute", "alto_flute", "shakuhachi"}) vibratoProbe(n); return 0; }
    for (const char* name : {"flute", "alto_flute", "shakuhachi"})
    {
        const char* only = std::getenv("ONLY");
        if (only != nullptr && std::strcmp(only, name) != 0) continue;
        if (what == "gestures") gestures(name, argc, argv);
        else bind(name, argc, argv);
    }
    return 0;
}
