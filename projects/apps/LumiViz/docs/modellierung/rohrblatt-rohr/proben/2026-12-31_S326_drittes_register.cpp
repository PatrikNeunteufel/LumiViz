// 37-10 (RO32 a): fingerings of the clarinet for sounding B5 and C6 (written C sharp 6 and D6) on the third resonance.
//   register.exe peaks                      peaks of the input impedance of the played bore per fingering, in cents against the key
//   register.exe search <number> [seed]     the tuner on both keys with fingering set <number>; then every way of playing
// Fingerings: Woodwind Fingering Guide, Boehm clarinet, basic: C#6 `RT -23|12-`, D6 `RT -23|1--G#`; alternates as listed there.
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;

struct Way
{
    const char* name;
    int key;
    std::vector<const char*> open;
};
// hole 4 = G sharp key; 5, 6, 8 = fingers of the right hand, 9 its ring; 16 = first finger of the left hand; 24 = register hole
static const std::vector<Way> kWays = {
    {"C#6 RT -23|12-   (basic)", 83, {"1", "2", "3", "5", "16", "24"}},
    {"C#6 RT 123|12-   (first finger down)", 83, {"1", "2", "3", "5", "24"}},
    {"D6  RT -23|1--", 84, {"1", "2", "3", "5", "6", "16", "24"}},
    {"D6  RT -23|1--G# (basic)", 84, {"1", "2", "3", "4", "5", "6", "16", "24"}},
    {"D6  RT -23|-23G# (NL2)", 84, {"1", "2", "3", "4", "8", "9", "16", "24"}},
    {"D6  RT G#-23|12- (GK)", 84, {"1", "2", "3", "5", "16", "20", "24"}},
};
static const std::size_t kSets[][2] = {{0, 3}, {0, 2}, {1, 4}, {0, 5}};

static wood::Fingering fingering(const wood::Woodwind& w, const Way& way, int resonance)
{
    wood::Fingering f;
    f.key = way.key, f.resonance = resonance;
    for (const char* n : way.open) f.open.push_back(static_cast<int>(std::find(w.holeNames.begin(), w.holeNames.end(), n) - w.holeNames.begin()));
    std::sort(f.open.begin(), f.open.end());
    return f;
}

static void peaks(const wood::Woodwind& w, const wood::Fingering& f, const char* name)
{
    const Air air = airAt(26.85);
    const Bore b = wood::playedBore(w, f);
    const double z0 = waveImpedance(b, air), key = 440.0 * std::exp2((f.key - 69) / 12.0);
    std::printf("%-38s", name);
    double a = 0, m = 0;
    for (double hz = 100.0; hz < 2600.0; hz *= std::exp2(1.0 / 1200.0))
    {
        const double z = std::abs(inputImpedance(b, hz, air));
        if (a > 0 && m > a && m > z) std::printf("  %5.0f Hz %5.1f (%+.0f)", hz, m / z0, 1200.0 * std::log2(hz / key));
        a = m, m = z;
    }
    std::printf("\n");
}

int main(int n, char** v)
{
    const std::string what = v[1];
    if (what == "peaks")
    {
        const wood::Woodwind w = wood::clarinet();
        for (const int key : {79, 80, 81, 82}) peaks(w, *wood::fingeringFor(w, key), ("today " + std::to_string(key)).c_str());
        for (const Way& way : kWays) peaks(w, fingering(w, way, 3), way.name);
        return 0;
    }
    const auto& all = wood::presets();
    wood::ReedPipePerformance p = std::find_if(all.begin(), all.end(), [](const wood::Preset& q) { return q.name == "clarinet"; })->performance;
    auto& f = p.instrument.fingerings;
    f.clear();
    for (const std::size_t i : kSets[std::atoi(v[2])]) f.push_back(fingering(p.instrument, kWays[i], 2));  // 2: divided at the register hole
    measure::ReedPipeSearch s;
    s.first = 400, s.generations = 20;
    if (n > 3) s.seed = std::strtoull(v[3], nullptr, 10);
    const wood::PipeSet pipes(p.instrument, airAt(p.airC));
    const auto t0 = std::chrono::steady_clock::now();
    p = measure::settleReedPipe(measure::searchReedPipe(p, pipes, s), pipes);
    std::printf("set %s: %.0f s\n", v[2], std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    for (const wood::Fingering& g : f)
    {
        for (const double x : {0.0, 0.5, 1.0})
        {
            const wood::Embouchure e = wood::embouchureAt(p, g.key, x);
            std::printf("%d %.1f: P %.0f pM %.0f H %.3f mm fr %.0f q %.2f corr %.1f\n", g.key, x, e.pressurePa, e.lip.closingPressurePa, e.lip.openingM * 1000,
                        e.lip.resonanceHz, e.lip.damping, wood::correctionAt(p, g.key, x));
        }
        int bad = 0, count = 0;
        const auto play = [&](const char* name, const measure::PipePlay& q, bool tell) {
            const measure::PipeTone t = measure::measurePipeTone(p, pipes, g.key, q);
            ++count, bad += t.inRegister ? 0 : 1;
            if (!tell && t.inRegister) return;
            std::printf("%d %-6s %.3f seed %-8u %s %+6.1f cent %6.1f dB centroid %.2f onset %4.0f between %.0f |", g.key, name, q.strength, q.seed,
                        t.inRegister ? "ok  " : "MISS", t.cent, t.loudnessDb, t.centroid, t.onsetMs, t.betweenDb);
            for (const double h : t.partialDb) std::printf(" %.0f", h);
            std::printf("\n");
        };
        for (int i = 0; i <= 8; ++i) play("hard", {i / 8.0, 0.0, false, 0, 1.0}, i % 2 == 0);
        for (int i = 2; i <= 8; i += 2) play("soft", {i / 8.0, 0.0, true, 0, 1.0}, true);
        for (const double x : {0.0, 0.5, 1.0})
            for (std::uint32_t seed = 1; seed <= 20; ++seed) play("seed", {x, 0.0, false, seed * 104729 + static_cast<std::uint32_t>(g.key), 1.0}, false);
        for (const double x : {0.0, 0.5, 1.0}) play("lip-", {x, -1.0, false, 0, 1.0}, false), play("lip+", {x, 1.0, false, 0, 1.0}, false);
        std::printf("%d: %d of %d tones outside the register\n", g.key, bad, count);
    }
}
