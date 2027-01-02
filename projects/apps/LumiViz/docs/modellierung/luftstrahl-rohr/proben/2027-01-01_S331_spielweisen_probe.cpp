// S331 (38-8): ways of playing on the finished core `jetPipe`, before the sketch — vibrato, harmonics, the head of the shakuhachi.
// Needs the include folders and libraries of InstrumentMeasure and AudioCore besides those of 2027-01-01_S327_strahl_bau.bat, and tests/common/TestSupport.
//   <exe> vibrato | harmonic | head
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/JetPipeTuning.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"
#include "JetPipeTuned.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <numbers>

using namespace lumi;
namespace wood = core_models::woodwind;
using core_models::Curve;

namespace
{
constexpr int kRate = 48000;
double keyHz(int k) { return 440.0 * std::exp2((k - 69) / 12.0); }

double median(std::vector<double> v)
{
    if (v.empty()) return NAN;
    std::sort(v.begin(), v.end());
    return v[v.size() / 2];
}

/// rms around the mean.
double spreadOf(const std::vector<double>& v)
{
    double m = 0.0, s = 0.0;
    for (const double x : v) m += x / static_cast<double>(v.size());
    for (const double x : v) s += (x - m) * (x - m) / static_cast<double>(v.size());
    return std::sqrt(s);
}

struct Swing { double cent = 0, level = 0, h1 = 0, h3 = 0; };

/// How much pitch, level and two partials swing from 1 s on: windows of 40 ms every 10 ms.
Swing swingOf(const std::vector<float>& x, double hz)
{
    const int n = kRate / 25, hop = kRate / 100;
    std::vector<double> level, h1, h3, cent;
    double before = 0.0;
    for (std::size_t from = kRate; from + static_cast<std::size_t>(n) < x.size(); from += static_cast<std::size_t>(hop))
    {
        std::complex<double> a[2]{};
        double e = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / n), v = w * x[from + static_cast<std::size_t>(i)], t = static_cast<double>(from + static_cast<std::size_t>(i)) / kRate;
            e += v * v;
            a[0] += v * std::polar(1.0, -2.0 * std::numbers::pi * hz * t);
            a[1] += v * std::polar(1.0, -2.0 * std::numbers::pi * 3.0 * hz * t);
        }
        level.push_back(10.0 * std::log10(e));
        h1.push_back(20.0 * std::log10(std::abs(a[0])));
        h3.push_back(20.0 * std::log10(std::abs(a[1])));
        const double phase = std::arg(a[0]);
        if (level.size() > 1) cent.push_back(1200.0 * std::log2(1.0 + std::remainder(phase - before, 2.0 * std::numbers::pi) / (2.0 * std::numbers::pi * hop / static_cast<double>(kRate)) / hz));
        before = phase;
    }
    return {spreadOf(cent), spreadOf(level), spreadOf(h1), spreadOf(h3)};
}

void vibrato(const char* name, bool pressureAlone)
{
    const wood::JetPipePerformance p = jetpipe::performance(name);
    const wood::FlutePipes pipes = wood::pipesOf(p);
    std::vector<int> keys;
    for (std::size_t i = 0; i < p.instrument.fingerings.size(); i += 3) keys.push_back(p.instrument.fingerings[i].key);
    for (const auto& [cents, depth] : {std::pair{17.0, 0.0}, {0.0, 0.1}, {17.0, 0.1}, {17.0, 0.15}, {17.0, 0.2}, {17.0, 0.3}})
        for (const double s0 : {0.5, 0.9})
        {
            std::vector<Swing> r(keys.size());
            core_models::parallelPer(keys.size(), [&](std::size_t i) {
                wood::JetPipePerformance q = p;
                double centre = s0;
                if (pressureAlone)
                {
                    // the embouchure stands still, strength 0 … 1 is the pressure times 1 -+ depth
                    const wood::JetEmbouchure e = wood::jetEmbouchureAt(p, keys[i], s0);
                    const int k = keys[i];
                    q.pressurePp.points = {{k, e.pressurePa * (1.0 - std::max(depth, 1e-6))}}, q.pressureFf.points = {{k, e.pressurePa * (1.0 + std::max(depth, 1e-6))}};
                    q.openingPp.points = q.openingFf.points = {{k, e.openingM}};
                    q.aimPp.points = q.aimFf.points = {{k, e.jet.aim}};
                    q.correctionPp.points = q.correctionMf.points = q.correctionFf.points = {{k, wood::correctionAt(p, k, s0)}};
                    centre = 0.5;
                }
                wood::JetPipeStroke a;
                a.note = keys[i], a.hz = keyHz(a.note), a.holdS = 3.0, a.vibratoCent.value = cents;
                a.strength.value = centre;
                for (int n = 0; n <= 600; ++n) a.strength.lane.points.push_back({n * 240, centre + (pressureAlone ? 0.5 : depth) * std::sin(2.0 * std::numbers::pi * 5.0 * n * 0.005)});
                std::vector<float> x;
                wood::computeJetPipe(q, pipes, a, 3 * kRate, x);
                r[i] = swingOf(x, a.hz);
            });
            const auto of = [&](double Swing::*w) { std::vector<double> v; for (const Swing& z : r) v.push_back(z.*w); return median(v); };
            std::printf("%-11s %s strength %.1f: %2.0f cent, depth %.2f -> pitch %4.1f cent, level %.2f dB, H1 %.2f dB, H3 %.2f dB (rms, median of %zu keys)\n", name,
                        pressureAlone ? "pressure" : "strength", s0, cents, depth, of(&Swing::cent), of(&Swing::level), of(&Swing::h1), of(&Swing::h3), keys.size());
        }
}

void harmonic(const char* name, int lastLow)
{
    const wood::JetPipePerformance p = jetpipe::performance(name);
    const wood::FlutePipes plain = wood::pipesOf(p);
    for (const int partial : {2, 3, 4})
    {
        const int up = static_cast<int>(std::lround(12.0 * std::log2(partial)));
        wood::JetPipePerformance q = p;
        q.instrument.fingerings.clear();
        for (const wood::Fingering& f : p.instrument.fingerings)
            if (f.key <= lastLow && f.resonance == 1 && wood::fingeringFor(p.instrument, f.key + up) != nullptr)
            {
                wood::Fingering g = f;
                g.key += up, g.resonance = partial;
                q.instrument.fingerings.push_back(g);
            }
        const wood::FlutePipes pipes = wood::pipesOf(q);
        const std::size_t n = q.instrument.fingerings.size();
        for (const double s : {0.0, 0.5, 1.0})
        {
            std::vector<measure::PipeTone> a(n), b(n);
            core_models::parallelPer(2 * n, [&](std::size_t j) {
                const int key = q.instrument.fingerings[j / 2].key;
                (j % 2 ? a : b)[j / 2] = measure::measureJetTone(j % 2 ? q : p, j % 2 ? pipes : plain, key, {s, 0.0, 0, 2.0});
            });
            int in = 0;
            std::vector<double> cent, loud, bright;
            for (std::size_t i = 0; i < n; ++i)
                if (a[i].inRegister) ++in, cent.push_back(a[i].cent - b[i].cent), loud.push_back(a[i].loudnessDb - b[i].loudnessDb), bright.push_back(a[i].centroid / b[i].centroid);
            std::printf("%-11s partial %d strength %.1f: %2d of %2zu in the register; against the usual fingering %+.0f cent, %+.1f LU, centroid x%.2f\n", name, partial, s, in, n, median(cent), median(loud),
                        median(bright));
        }
    }
}

void head()
{
    const wood::JetPipePerformance p = jetpipe::performance("shakuhachi");
    const wood::FlutePipes pipes = wood::pipesOf(p);
    const auto& keys = p.instrument.fingerings;
    for (const double cover : {0.5, 0.7, 1.0, 1.4, 2.0, 2.8, 4.0})
        for (const double wayFactor : {1.0, std::pow(cover, -0.3)})
        {
            wood::JetPipePerformance q = p;
            for (auto& x : q.mass.points) x.value *= cover;
            for (auto& x : q.way.points) x.value *= wayFactor;
            std::vector<measure::PipeTone> a(keys.size()), b(keys.size());
            core_models::parallelPer(2 * keys.size(), [&](std::size_t j) { (j % 2 ? a : b)[j / 2] = measure::measureJetTone(j % 2 ? q : p, pipes, keys[j / 2].key, {0.5, 0.0, 0, 2.0}); });
            std::vector<double> low, high, loud, bright;
            int same = 0;
            for (std::size_t i = 0; i < keys.size(); ++i)
                if (const double c = a[i].cent - b[i].cent; a[i].loudnessDb > b[i].loudnessDb - 15 && std::abs(c) < 400)
                    ++same, (keys[i].resonance == 1 ? low : high).push_back(c), loud.push_back(a[i].loudnessDb - b[i].loudnessDb), bright.push_back(a[i].centroid / b[i].centroid);
            std::printf("mass x%.1f way x%.2f: %2d of %zu sound near the key; lower octave %+.0f cent, upper %+.0f cent, %+.1f LU, centroid x%.2f\n", cover, wayFactor, same, keys.size(), median(low),
                        median(high), median(loud), median(bright));
        }
}
}  // namespace

int main(int argc, char** argv)
{
    const char* what = argc > 1 ? argv[1] : "vibrato";
    if (!std::strcmp(what, "vibrato"))
        for (const char* n : {"flute", "shakuhachi"}) vibrato(n, true), vibrato(n, false);
    if (!std::strcmp(what, "harmonic")) harmonic("flute", 76), harmonic("alto_flute", 71), harmonic("shakuhachi", 73);
    if (!std::strcmp(what, "head")) head();
}
