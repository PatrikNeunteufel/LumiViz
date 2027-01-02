// S331 (38-9a): how a note of the core jetPipe speaks, counted from its start and not from -30 dB.
//   2027-01-02_S331_tonbeginn_bau.bat <out.exe>;  <out.exe> <seeds> <every n-th key> <job> [<job> ...]     KEYS=1 prints every key
// job: instrument|strength|rise ms|rise, at most periods|push|push gone after periods; rise 0 = the values of the core; before 38-9a: 100|70|0|1
// columns: notes in their register, time to 30 dB and to 3 dB below the held level (median, 85 %), share within 60 and 150 ms,
// level of the first 120 ms against the held note (median / worst sixth), growth from 30 to 3 dB below [ms]
#include "JetPipeTuned.hpp"
#include "InstrumentCore/Pool.hpp"
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <numbers>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
constexpr int kRate = 48000;
struct Out { double t30, t3, h1, h2, ms120, held, flat; bool reg; };
static double partial(const std::vector<float>& x, std::size_t from, std::size_t n, double hz)
{
    std::complex<double> s;
    double sum = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / n);
        s += w * x[from + i] * std::polar(1.0, -2 * std::numbers::pi * hz * i / kRate), sum += w;
    }
    return 2.0 * std::abs(s) / sum;
}
static double med(std::vector<double> v) { std::sort(v.begin(), v.end()); return v.empty() ? -1 : v[v.size() / 2]; }
int main(int argc, char** argv)
{
    const int seeds = std::atoi(argv[1]), every = std::atoi(argv[2]);
    std::map<std::string, wood::JetPipePerformance> ps;
    std::map<std::string, std::unique_ptr<wood::FlutePipes>> pipes;
    std::printf("%-44s %5s  %-15s %-17s %7s %7s %7s\n", "job", "reg", "bis -30 dB med/85", "bis -3 dB med/85", "<=60ms", "<=150ms", "120ms:dB");
    for (int j = 3; j < argc; ++j)
    {
        std::vector<std::string> f;
        std::istringstream in(argv[j]);
        for (std::string x; std::getline(in, x, '|');) f.push_back(x);
        if (!pipes[f[0]]) ps[f[0]] = jetpipe::performance(f[0]), pipes[f[0]] = std::make_unique<wood::FlutePipes>(wood::pipesOf(ps[f[0]]));
        wood::JetPipePerformance p = ps[f[0]];
        if (std::atof(f[2].c_str()) > 0) p.attackS = 1e-3 * std::atof(f[2].c_str()), p.attackPeriods = std::atof(f[3].c_str()), p.tonguePush = std::atof(f[4].c_str()), p.tonguePushPeriods = std::atof(f[5].c_str());
        std::vector<int> keys;
        if (p.rank) for (int k = p.noteMin; k <= p.noteMax; k += every) keys.push_back(k);
        else for (std::size_t k = 0; k < p.instrument.fingerings.size(); k += every) keys.push_back(p.instrument.fingerings[k].key);
        std::vector<Out> out(keys.size() * seeds);
        parallelPer(out.size(), [&](std::size_t i) {
            const int key = keys[i / seeds];
            wood::JetPipeStroke s;
            s.rate = kRate, s.note = key, s.hz = 440.0 * std::exp2((key - 69) / 12.0), s.holdS = 1.0, s.seed = static_cast<std::uint32_t>(7919 * (i % seeds + 1) + key);
            s.strength.value = std::atof(f[1].c_str());
            std::vector<float> x;
            wood::computeJetPipe(p, *pipes.at(f[0]), s, kRate, x);
            // level in windows of two periods, at least 4 ms
            const std::size_t n = static_cast<std::size_t>(std::max(0.004, 2.0 / s.hz) * kRate), hop = kRate / 1000;
            const auto rms = [&](std::size_t a, std::size_t m) { double q = 0; for (std::size_t k = a; k < a + m; ++k) q += double(x[k]) * x[k]; return std::sqrt(q / m); };
            const double held = rms(kRate * 6 / 10, kRate * 3 / 10);
            Out o{1e3, 1e3, 0, 0, 0, held, 0, false};
            for (std::size_t a = 0; a + n < x.size(); a += hop)
            {
                const double l = rms(a, n), t = 1e3 * (a + 0.5 * n) / kRate;
                if (o.t30 > 999 && l > held * 0.0316) o.t30 = t;
                if (o.t3 > 999 && l > held * 0.708) { o.t3 = t; break; }
            }
            // in its register: the pitch within half a semitone; the note of the next lower / higher resonance is an octave, a fifth or less away
            double best = 0, at = 0;
            for (double r : {0.5, 2.0 / 3, 0.75, 1.0, 4.0 / 3, 1.5}) if (const double a = partial(x, kRate * 6 / 10, kRate * 3 / 10, r * s.hz); a > best) best = a, at = r;
            const double one = partial(x, kRate * 6 / 10, kRate * 3 / 10, s.hz), half = partial(x, kRate * 6 / 10, kRate * 3 / 10, 1.5 * s.hz);
            double odd = half; for (int q = 1; q < 4; ++q) odd = std::max(odd, partial(x, kRate * 6 / 10, kRate * 3 / 10, (q + 0.5) * s.hz));
            double even = 0; for (int q = 2; q < 5; q += 2) even = std::max(even, partial(x, kRate * 6 / 10, kRate * 3 / 10, q * s.hz));
            double oddH = std::max(one, partial(x, kRate * 6 / 10, kRate * 3 / 10, 3 * s.hz));
            o.reg = at == 1.0 && oddH > 0.0316 * std::max(even, one);
            // energy of the first 120 ms against the same stretch of the held note
            o.ms120 = 20 * std::log10(rms(0, kRate * 12 / 100) / held);
            out[i] = o;
        });
        std::vector<double> a, b, c, g; for (const Out& o : out) g.push_back(o.t3 - o.t30);
        int reg = 0, in60 = 0, in150 = 0;
        for (const Out& o : out) a.push_back(o.t30), b.push_back(o.t3), c.push_back(o.ms120), reg += o.reg, in60 += o.t3 <= 60, in150 += o.t3 <= 150;
        auto q85 = [](std::vector<double> v) { std::sort(v.begin(), v.end()); return v[std::min(v.size() - 1, v.size() * 85 / 100)]; };
        std::sort(c.begin(), c.end());
        std::printf("%-44s %3d/%-3zu %6.0f %6.0f %8.0f %6.0f %8.0f%% %6.0f%%   %.0f / %.0f  Wuchs %.0f\n", argv[j], reg, out.size(), med(a), q85(a), med(b), q85(b), 100.0 * in60 / out.size(), 100.0 * in150 / out.size(), med(c), c[c.size() * 15 / 100], med(g));
        if (std::getenv("KEYS")) for (std::size_t k = 0; k < out.size(); k += seeds) std::printf("   %d: t30 %.0f t3 %.0f 120ms %.0f %s\n", keys[k / seeds], out[k].t30, out[k].t3, out[k].ms120, out[k].reg ? "" : "REGISTER");
        std::fflush(stdout);
    }
}
