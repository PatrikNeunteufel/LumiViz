// 37-8b: does the pitch follow slide, fall, doit, bend and trill? gesten.exe [slide] [end] [bend] [trill] [list]
// Per instrument and gesture: tones whose end is right, parts of the way within 60 cents of the target, median error, depth of the dip on the way.
#include "../../../../projects/apps/LumiViz/tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;
constexpr int kRate = 48000;
double kNear = 60.0;  // a chromatic run lies up to half a semitone beside the glide
double keyHz(double key) { return 440.0 * std::exp2((key - 69.0) / 12.0); }
struct Case
{
    std::string name;
    ToneJob job;
    std::function<double(double)> hz;  // the target over time
    double fromS, toS;                 // of the gesture
    int key;
};
struct Result { double share = 0.0, median = 0.0, end = 9999.0, dip = 0.0; };
double powerDb(const std::vector<double>& x, double fromS, double lengthS)
{
    double e = 0.0;
    const auto a = static_cast<std::size_t>(std::max(0.0, fromS) * kRate), n = static_cast<std::size_t>(lengthS * kRate);
    for (std::size_t i = a; i < std::min(x.size(), a + n); ++i) e += x[i] * x[i];
    return 10.0 * std::log10(e / n + 1e-30);
}
Result judge(const Case& c, const std::vector<float>& tone, bool trill)
{
    const std::vector<double> x(tone.begin(), tone.end());
    double low = 1e9, high = 0.0;
    for (double t = c.fromS; t <= c.toS; t += 0.002) low = std::min(low, c.hz(t)), high = std::max(high, c.hz(t));
    const double window = std::max(trill ? 0.012 : 0.015, 2.0 / low);
    const measure::Pitch q = measure::pitch(x, kRate, 0.45 * low, std::min(3.2 * high, 9000.0), window, 0.005, 0.25);
    Result r;
    std::vector<double> error, late;
    int good = 0, all = 0;
    for (std::size_t k = 0; k < q.hz.size(); ++k)
    {
        const double t = q.stepS * k + 0.5 * (window + 1.0 / low);
        const double cent = q.hz[k] > 0.0 ? 1200.0 * std::log2(q.hz[k] / c.hz(t)) : 9999.0;
        if (t >= c.fromS && t <= c.toS && c.hz(t) > 0.0) ++all, good += std::abs(cent) < kNear, error.push_back(std::abs(cent));
        if (t > c.toS - 0.05 && t < c.job.notes.back().end / static_cast<double>(kRate) - 0.5 * window) late.push_back(cent);
    }
    std::sort(error.begin(), error.end()), std::sort(late.begin(), late.end());
    if (!error.empty()) r.share = static_cast<double>(good) / all, r.median = error[error.size() / 2];
    if (!late.empty()) r.end = late[late.size() / 2];
    const double part = std::max(0.01, 2.0 / low), held = powerDb(x, c.fromS - 0.15, 0.1);
    for (double t = c.fromS; t < c.toS - part; t += 0.003) r.dip = std::min(r.dip, powerDb(x, t, part) - held);
    return r;
}
int main(int n, char** v)
{
    std::set<std::string> want(v + 1, v + n);
    const bool list = want.erase("list") > 0;
    for (const char* name : {"clarinet", "soprano_saxophone", "alto_saxophone", "tenor_saxophone", "oboe", "bassoon"})
    {
        if (std::getenv("ONLY") != nullptr && std::string(std::getenv("ONLY")).find(name) == std::string::npos) continue;
        wood::ReedPipePerformance p = reedpipe::performance(name);
        if (const char* e = std::getenv("DAMP")) std::sscanf(e, "%lf,%lf", &p.stepDamping, &p.stepS);
        if (const char* e = std::getenv("SLIDE")) p.slideS = std::atof(e);
        const wood::ReedPipeCore core(p);
        kNear = p.slideSmooth > 0.5 ? 60.0 : 110.0;
        std::vector<Case> cases;
        const auto one = [&](int key, double seconds, int level) { return singleNote(key, keyHz(key), level, static_cast<Frames>(seconds * kRate), static_cast<Frames>(seconds * kRate), kRate); };
        for (const auto& f : p.instrument.fingerings)
        {
            const int key = f.key;
            if ((key - p.noteMin) % (std::getenv("QUICK") != nullptr ? 4 : 2) != 0) continue;
            for (const int level : {-30, -10, 0})
            {
                if (want.contains("slide"))
                    for (const int d : {-12, -7, -3, 3, 7, 12})
                    {
                        if (wood::fingeringFor(p.instrument, key + d) == nullptr) continue;
                        const double T = p.slideS * std::abs(d), at = 0.35 + T;
                        ToneJob j = one(key, at, level);
                        ChainNote b = j.notes.front();
                        b.start = static_cast<Frames>(at * kRate), b.end = b.start + static_cast<Frames>(0.3 * kRate), b.note = key + d, b.hz = keyHz(key + d), b.slur = Slur::Slide;
                        j.notes.push_back(b), j.frames = b.end;
                        cases.push_back({"slide " + std::to_string(d), j, [=](double t) { const double u = std::clamp((t - 0.35) / T, 0.0, 1.0); return keyHz(key + d * (0.5 - 0.5 * std::cos(3.14159265358979 * u))); }, 0.35, at, key});
                    }
                if (want.contains("end"))
                    for (const int d : {-1, 1})
                    {
                        ToneJob j = one(key, 0.7, level);
                        j.notes.front().endGesture = d < 0 ? EndGesture::Fall : EndGesture::Doit;
                        cases.push_back({d < 0 ? "fall" : "doit", j, [=](double t) { const double u = std::clamp((t - 0.45) / 0.25, 0.0, 1.0); return keyHz(key + d * 5.0 * u * u); }, 0.45, 0.68, key});
                    }
                if (want.contains("bend"))
                    for (const int d : {-400, -200, 50, 200, 400})
                    {
                        ToneJob j = one(key, 0.8, level);
                        j.lanes.push_back(Lane{std::string(lane::kPitch), {{static_cast<Frames>(0.3 * kRate), 0.0}, {static_cast<Frames>(0.5 * kRate), static_cast<double>(d)}}});
                        cases.push_back({"bend " + std::to_string(d), j, [=](double t) { return keyHz(key + 0.01 * d * std::clamp((t - 0.3) / 0.2, 0.0, 1.0)); }, 0.3, 0.6, key});
                    }
                if (want.contains("trill"))
                    for (const int d : {1, 2})
                        for (const double rate : {4.0, 6.0, 8.0})
                        {
                            if (wood::fingeringFor(p.instrument, key + d) == nullptr) continue;
                            ToneJob j = one(key, 1.5, level);
                            j.notes.front().trill = {d, rate, 0.2};
                            const double half = 0.5 / rate;
                            const int turns = static_cast<int>((1.3 + 1e-6) / half) / 2;
                            // the first 40 % of every half are left to the change
                            cases.push_back({"trill " + std::to_string(d) + " " + std::to_string(static_cast<int>(rate)), j, [=](double t) {
                                const double u = (t - 0.2) / half;
                                if (u < 0.0 || u >= 2 * turns) return keyHz(key);
                                if (u - std::floor(u) < 0.4) return -1.0;
                                return keyHz(key + (static_cast<int>(u) % 2 == 0 ? d : 0)); }, 0.2, 0.2 + 2 * turns * half, key});
                        }
            }
        }
        std::vector<Result> r(cases.size());
        parallelPer(cases.size(), [&](std::size_t i) {
            std::vector<float> tone;
            core.compute(cases[i].job, tone);
            Case c = cases[i];
            const bool trill = c.name.rfind("trill", 0) == 0;
            if (trill)
            {
                // low and high from the keys themselves
                const auto f = c.hz;
                const double hz = keyHz(c.key);
                c.hz = [f, hz](double t) { const double x = f(t); return x > 0.0 ? x : hz; };
                const Result a = judge(c, tone, true);
                r[i] = a;
                // the share only where the change is over
                int good = 0, all = 0;
                const std::vector<double> x(tone.begin(), tone.end());
                const double window = std::max(0.012, 2.0 / hz);
                const measure::Pitch q = measure::pitch(x, kRate, 0.45 * hz, std::min(4.0 * hz, 9000.0), window, 0.005, 0.25);
                for (std::size_t k = 0; k < q.hz.size(); ++k)
                    if (const double t = q.stepS * k + 0.5 * (window + 1.0 / hz), w = f(t); w > 0.0 && t > c.fromS && t < c.toS) ++all, good += q.hz[k] > 0.0 && std::abs(1200.0 * std::log2(q.hz[k] / w)) < 60.0;
                r[i].share = all > 0 ? static_cast<double>(good) / all : 0.0;
            }
            else r[i] = judge(c, tone, false);
        });
        std::map<std::string, std::vector<double>> sum;
        if (std::getenv("QUICK") == nullptr) std::printf("%s\n", name);
        std::set<std::string> names;
        for (const Case& c : cases) names.insert(c.name);
        for (const std::string& s : names)
        {
            int good = 0, whole = 0, all = 0;
            std::vector<double> share, median, dip;
            std::string missed;
            for (std::size_t i = 0; i < cases.size(); ++i)
            {
                if (cases[i].name != s) continue;
                ++all, good += std::abs(r[i].end) < kNear, whole += r[i].share >= 0.8;
                share.push_back(r[i].share), median.push_back(r[i].median), dip.push_back(r[i].dip);
                if (std::abs(r[i].end) >= kNear || r[i].share < 0.8) missed += " " + std::to_string(cases[i].key) + "@" + std::to_string(cases[i].job.velocityLevel) + ":" + std::to_string(static_cast<int>(100 * r[i].share)) + "%/" + std::to_string(static_cast<int>(r[i].end));
            }
            const auto mid = [](std::vector<double>& x) { std::sort(x.begin(), x.end()); return x[x.size() / 2]; };
            auto& t = sum[s.substr(0, s.find(' '))];
            t.resize(5);
            t[0] += good, t[1] += whole, t[2] += all, t[3] += mid(dip), t[4] += 1;
            if (std::getenv("QUICK") == nullptr) std::printf("  %-11s end %3d, way %3d of %3d | share %.2f, error %4.0f cent, dip %5.1f dB\n", s.c_str(), good, whole, all, mid(share), mid(median), mid(dip));
            if (list && !missed.empty()) std::printf("      %s\n", missed.substr(0, 700).c_str());
        }
        if (std::getenv("QUICK") != nullptr)
        {
            std::printf("%-18s", name);
            for (const auto& [s, t] : sum) std::printf(" | %s end %.0f way %.0f of %.0f, dip %.1f", s.c_str(), t[0], t[1], t[2], t[3] / t[4]);
            std::printf("\n");
        }
    }
}
