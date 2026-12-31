// 37-8c: grid over the levers of flutter tongue and subtone, before they are built
// farbraster.exe flutter|subtone
#include "../../../../tests/common/TestSupport/ReedPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;
constexpr int kRate = 48000;
constexpr double kTau = 6.283185307179586;
double keyHz(double key) { return 440.0 * std::exp2((key - 69.0) / 12.0); }
double median(std::vector<double> v) { if (v.empty()) return NAN; std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
double part(std::vector<double> v, double q) { if (v.empty()) return NAN; std::sort(v.begin(), v.end()); return v[static_cast<std::size_t>(q * (v.size() - 1) + 0.5)]; }

/// Power of the component at `hz` under a Hann window.
double at(const std::vector<double>& x, double hz)
{
    double re = 0, im = 0;
    const double n = static_cast<double>(x.size());
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(kTau * i / n), p = kTau * hz * i / kRate;
        re += w * x[i] * std::cos(p), im += w * x[i] * std::sin(p);
    }
    return 8.0 * (re * re + im * im) / (n * n);
}
struct Seen
{
    double cent = 9999, share = 0, level = -300, centroid = 0, between = -300, side = -300, deep = 0, length = 0, fall = 0, onset = -1, first = -300;
};
Seen look(const std::vector<float>& tone, int key, double sungHz, double fromS, double toS)
{
    Seen s;
    const std::vector<double> x(tone.begin(), tone.end());
    const std::vector<double> held(x.begin() + static_cast<long long>(fromS * kRate), x.begin() + static_cast<long long>(toS * kRate));
    const double hz = keyHz(key), window = std::max(0.02, 3.0 / hz);
    const measure::Pitch q = measure::pitch(held, kRate, 0.7 * hz, std::min(4.0 * hz, 9000.0), window, 0.01, 0.25);
    std::vector<double> cent;
    int good = 0;
    for (const double f : q.hz)
        if (f > 0) cent.push_back(1200 * std::log2(f / hz)), good += std::abs(cent.back()) < 60;
    s.cent = median(cent), s.share = q.hz.empty() ? 0.0 : static_cast<double>(good) / q.hz.size();
    double e = 0;
    for (const double v : held) e += v * v;
    e /= held.size();
    s.level = 10 * std::log10(e + 1e-30);
    // envelope in windows of at least one period
    const std::size_t one = static_cast<std::size_t>(std::max(0.004, 1.0 / hz) * kRate);
    std::vector<double> env;
    for (std::size_t i = 0; i + one <= x.size(); i += kRate / 1000)
    {
        double p = 0;
        for (std::size_t k = i; k < i + one; ++k) p += x[k] * x[k];
        env.push_back(10 * std::log10(p / one + 1e-30));
    }
    std::vector<double> inside(env.begin() + static_cast<long long>(fromS * 1000), env.begin() + static_cast<long long>(toS * 1000 - 12));
    s.deep = part(inside, 0.95) - part(inside, 0.05);
    const double top = *std::max_element(env.begin(), env.end());
    std::size_t a = 0, b = env.size() - 1;
    while (env[a] < top - 10) ++a;
    while (env[b] < top - 10) --b;
    s.length = static_cast<double>(b - a);
    std::size_t c = b;
    while (c > 0 && env[c] < top - 3) --c;
    while (b < env.size() && env[b] > top - 20) ++b;
    s.fall = static_cast<double>(b - c);
    std::size_t o = 0;
    while (o < env.size() && env[o] < s.level - 3) ++o;
    s.onset = static_cast<double>(o);
    s.first = *std::max_element(env.begin(), env.begin() + 12);
    if (!(std::abs(s.cent) < 9000)) return s;
    const double f = hz * std::exp2(s.cent / 1200);
    double sum = 0, weighted = 0;
    for (int h = 1; h <= 30 && h * f < 16000; ++h) { const double p = at(held, h * f); sum += p, weighted += h * p; }
    s.centroid = weighted / (sum + 1e-30);
    s.between = 10 * std::log10(std::max(1e-12, (e - sum) / e));
    double sides = 0;
    if (sungHz > 0) for (int h = 0; h <= 8; ++h) sides += at(held, h * f + sungHz);
    s.side = 10 * std::log10(sides / e + 1e-30);
    return s;
}
int main(int, char** v)
{
    const bool flutter = std::string(v[1]) == "flutter";
    struct Way { std::string name; double a[5]; };  // flutter: pressure, strength; subtone: factors of closing, opening, resonance, damping, pressure
    std::vector<Way> ways;
    const auto text = [](std::initializer_list<double> x) { std::string s; char b[16]; for (double y : x) std::snprintf(b, 16, " %.2f", y), s += b; return s; };
    if (flutter)
    {
        for (const double x : {0.1, 0.15, 0.2, 0.25, 0.3, 0.4}) ways.push_back({"pressure" + text({x}), {x, 0}});
        for (const double x : {0.3, 0.5, 0.75, 1.0}) ways.push_back({"strength" + text({x}), {0, x}});
        for (const double x : {0.3, 0.5}) ways.push_back({"both" + text({0.1, x}), {0.1, x}});
    }
    else
        for (const double c : {0.8, 1.0, 1.25}) for (const double o : {0.8, 1.0, 1.25}) for (const double q : {1.0, 1.5, 2.0, 3.0}) for (const double r : {0.7, 1.0}) for (const double b : {0.85, 1.0, 1.15})
            ways.push_back({"" + text({c, o, r, q, b}), {c, o, r, q, b}});
    std::vector<wood::ReedPipePerformance> ps;
    for (const char* name : reedpipe::kNames) ps.push_back(reedpipe::performance(name));
    std::vector<wood::PipeSet> pipes;
    for (const auto& p : ps) pipes.emplace_back(p.instrument, airAt(p.airC));
    struct Row { std::size_t ins; int key; int s; };
    std::vector<Row> rows;
    for (std::size_t i = 0; i < ps.size(); ++i)
        for (const auto& f : ps[i].instrument.fingerings) if ((f.key - ps[i].noteMin) % 5 == 1) for (int s = 0; s < 3; ++s) rows.push_back({i, f.key, s});
    const std::size_t R = rows.size();
    std::vector<Seen> plain(R), seen(R * ways.size());
    const auto run = [&](const Row& r, const Way* w) {
        const auto& p0 = ps[r.ins];
        wood::ReedPipeStroke a;
        a.rate = kRate, a.note = r.key, a.hz = keyHz(r.key), a.holdS = 0.8, a.strength.value = 0.5 * r.s;
        const wood::ReedPipePerformance* p = &p0;
        wood::ReedPipePerformance q;
        if (w != nullptr && flutter)
        {
            q = p0, q.flutterDepth = w->a[0], p = &q, a.colour.flutter = w->a[0] > 0;
            if (w->a[1] > 0)
                for (int ms = 0; ms < 800; ms += 2)
                    a.strength.lane.points.push_back({ms * 48, std::max(0.0, 0.5 * r.s - w->a[1] * (0.5 - 0.5 * std::cos(kTau * 28 * 1e-3 * ms)))});
        }
        else if (w != nullptr)
        {
            q = p0, p = &q;
            const auto by = [](Curve& c, double f) { for (auto& x : c.points) x.value *= f; };
            by(q.closingPp, w->a[0]), by(q.closingFf, w->a[0]), by(q.openingPp, w->a[1]), by(q.openingFf, w->a[1]), by(q.resonance, w->a[2]);
            by(q.dampingPp, w->a[3]), by(q.dampingFf, w->a[3]), by(q.pressurePp, w->a[4]), by(q.pressureFf, w->a[4]);
        }
        std::vector<float> tone;
        wood::computeReedPipe(*p, pipes[r.ins], a, 40000, tone);
        return look(tone, r.key, 0, 0.35, 0.78);
    };
    parallelPer(R * (ways.size() + 1), [&](std::size_t i) {
        const std::size_t r = i % R, w = i / R;
        if (w == 0) plain[r] = run(rows[r], nullptr);
        else seen[(w - 1) * R + r] = run(rows[r], &ways[w - 1]);
    });
    std::printf("%zu tones; per strength pp, mf, ff: in register, level, centroid, modulation, cents; then per instrument\n", R);
    for (std::size_t w = 0; w < ways.size(); ++w)
    {
        const auto good = [&](std::size_t r) { return seen[w * R + r].share >= 0.8 && seen[w * R + r].level > plain[r].level - 15; };
        std::printf("%-26s", ways[w].name.c_str());
        int all = 0;
        for (int s = 0; s < 3; ++s)
        {
            int right = 0, n = 0;
            std::vector<double> dl, dc, deep, ct;
            for (std::size_t r = 0; r < R; ++r)
            {
                if (rows[r].s != s) continue;
                ++n;
                if (!good(r)) continue;
                const Seen& x = seen[w * R + r];
                ++right, dl.push_back(x.level - plain[r].level), dc.push_back(x.centroid / plain[r].centroid), deep.push_back(x.deep), ct.push_back(std::abs(x.cent - plain[r].cent));
            }
            all += right;
            std::printf(" | %2d/%2d %+5.1f x%.2f %4.1f %3.0fc", right, n, median(dl), median(dc), median(deep), median(ct));
        }
        std::printf(" | %d", all);
        for (std::size_t i = 0; i < ps.size(); ++i)
        {
            int g = 0, n = 0;
            for (std::size_t r = 0; r < R; ++r) if (rows[r].ins == i) ++n, g += good(r);
            std::printf(" %d/%d", g, n);
        }
        std::printf("\n");
    }
}
