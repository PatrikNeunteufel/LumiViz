// 37-8c: staccato, slap, flutter tongue, growl and subtone against the plain note of the same key and level.
// farben.exe [staccato] [slap] [flutter] [growl] [subtone] [list]; Env ONLY=<instruments>, STEP=<keys>, and SET=<name>=<value>,… for the values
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

/// Mean power of the component at `hz` in frames of `n` samples under Hann windows that overlap by half.
double at(const std::vector<double>& x, double hz, std::size_t n)
{
    double sum = 0;
    int frames = 0;
    const double cs = std::cos(kTau * hz / kRate), sn = std::sin(kTau * hz / kRate), cw = std::cos(kTau / n), sw = std::sin(kTau / n);
    for (std::size_t from = 0; from + n <= x.size(); from += n / 2, ++frames)
    {
        double re = 0, im = 0, c = 1, s = 0, wc = 1, ws = 0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const double y = x[from + i] * (0.5 - 0.5 * wc);
            re += y * c, im += y * s;
            const double c1 = c * cs - s * sn, w1 = wc * cw - ws * sw;
            s = s * cs + c * sn, c = c1, ws = ws * cw + wc * sw, wc = w1;
        }
        sum += 8.0 * (re * re + im * im) / (static_cast<double>(n) * n);
    }
    return frames > 0 ? sum / frames : 0.0;
}
struct Seen
{
    double cent = 9999, share = 0, level = -300, centroid = 0, between = -300, side = -300, deep = 0, length = 0, fall = 0, onset = -1, first = -300, octave = -300;
};
Seen look(const std::vector<float>& tone, int key, double sungHz, double fromS, double toS)
{
    Seen s;
    const std::vector<double> x(tone.begin(), tone.end());
    const std::vector<double> held(x.begin() + static_cast<long long>(fromS * kRate), x.begin() + static_cast<long long>(toS * kRate));
    const double hz = keyHz(key);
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
    const std::size_t frame = std::min(held.size(), static_cast<std::size_t>(4.0 * kRate / hz + 0.5));
    double best = -1;
    for (int c = -60; c <= 60; c += 6)
    {
        double p = 0;
        for (int h = 1; h <= 5; ++h) p += at(held, h * hz * std::exp2(c / 1200.0), frame);
        if (p > best) best = p, s.cent = c;
    }
    const double f = hz * std::exp2(s.cent / 1200);
    double sum = 0, weighted = 0, notTwo = 0, notThree = 0, sides = 0;
    for (int h = 1; h <= 30 && h * f < 16000; ++h)
    {
        const double p = at(held, h * f, frame);
        sum += p, weighted += h * p, notTwo += h % 2 != 0 ? p : 0.0, notThree += h % 3 != 0 ? p : 0.0;
        if (sungHz > 0 && h <= 9) sides += at(held, (h - 1) * f + sungHz, frame);
    }
    s.centroid = weighted / (sum + 1e-30);
    s.between = 10 * std::log10(std::max(1e-12, (e - sum) / e));
    s.side = 10 * std::log10(sides / e + 1e-30);
    s.share = (sum + sides) / e;                       // how much of the sound is the note (and the voice)
    s.octave = 10 * std::log10(std::min(notTwo, notThree) / e + 1e-30);  // the partials a jump to 2f or 3f would lose
    return s;
}
bool inRegister(const Seen& x, const Seen& plain) { return x.share > 0.6 && x.octave > plain.octave - 12 && x.level > plain.level - 25 && std::abs(x.cent) < 59; }
int main(int n, char** v)
{
    std::set<std::string> want(v + 1, v + n);
    const bool list = want.erase("list") > 0;
    const int step = std::getenv("STEP") != nullptr ? std::atoi(std::getenv("STEP")) : 3;
    std::map<std::string, double wood::ReedPipePerformance::*> names{
        {"flutterDepth", &wood::ReedPipePerformance::flutterDepth}, {"flutterRate", &wood::ReedPipePerformance::flutterHz}, {"growlDepth", &wood::ReedPipePerformance::growlDepth},
        {"growlInterval", &wood::ReedPipePerformance::growlInterval}, {"slapDepth", &wood::ReedPipePerformance::slapDepth}, {"slapBlowing", &wood::ReedPipePerformance::slapBlowing},
        {"subtoneStrength", &wood::ReedPipePerformance::subtoneStrength}, {"subtoneOpening", &wood::ReedPipePerformance::subtoneOpening}, {"slapDamping", &wood::ReedPipePerformance::slapDamping}, {"subtonePressure", &wood::ReedPipePerformance::subtonePressure}, {"subtoneNoise", &wood::ReedPipePerformance::subtoneNoise},
        {"staccatoTongue", &wood::ReedPipePerformance::staccatoTongueS}};
    for (const char* name : reedpipe::kNames)
    {
        if (std::getenv("ONLY") != nullptr && std::string(std::getenv("ONLY")).find(name) == std::string::npos) continue;
        wood::ReedPipePerformance p = reedpipe::performance(name);
        if (const char* set = std::getenv("SET"))
        {
            std::stringstream s(set);
            for (std::string one; std::getline(s, one, ',');) p.*names.at(one.substr(0, one.find('='))) = std::atof(one.c_str() + one.find('=') + 1);
        }
        const wood::ReedPipeCore core(p);
        std::vector<int> keys;
        for (const auto& f : p.instrument.fingerings) if ((f.key - p.noteMin) % step == 0) keys.push_back(f.key);
        std::printf("%s\n", name);
        for (const std::string& way : want)
        {
            const bool noise = way == "subtone";
            struct Row { int key, level; Seen plain, with; };
            std::vector<Row> rows;
            for (const int k : keys) for (const int l : {-30, -10, 0}) rows.push_back({k, l, {}, {}});
            parallelPer(rows.size(), [&](std::size_t i) {
                Row& r = rows[i];
                const double hold = way == "staccato" ? 0.4 : 0.9;
                ToneJob j = singleNote(r.key, keyHz(r.key), r.level, static_cast<Frames>(hold * kRate), kRate, kRate);
                j.seed = noise ? 7 : 0;
                std::vector<float> tone;
                core.compute(j, tone);
                const double from = way == "staccato" ? 0.08 : 0.3, to = way == "staccato" ? 0.18 : 0.85, sung = keyHz(r.key) * std::exp2(p.growlInterval / 12);
                r.plain = look(tone, r.key, sung, from, to);
                ChainNote& c = j.notes.front();
                c.staccato = way == "staccato", c.slap = way == "slap", c.flutter = way == "flutter", c.growl = way == "growl", c.subtone = way == "subtone";
                core.compute(j, tone);
                r.with = look(tone, r.key, sung, from, to);
            });
            for (const int level : {-30, -10, 0})
            {
                std::vector<double> cent, dl, dc, between, between0, side, side0, deep, length, fall, onset, onset0, first, first0;
                std::string wrong;
                int right = 0, all = 0;
                for (const Row& r : rows)
                {
                    if (r.level != level) continue;
                    ++all;
                    const bool ok = inRegister(r.with, r.plain);
                    right += ok;
                    if (!ok) wrong += " " + std::to_string(r.key);
                    if (list) std::printf("   %-9s %3d %3d: cent %6.0f share %.2f level %+6.1f centroid %.2f/%.2f octave %5.1f/%5.1f side %5.1f/%5.1f deep %4.1f onset %3.0f/%3.0f first %+5.1f/%+5.1f\n", way.c_str(), r.key, r.level, r.with.cent, r.with.share,
                                          r.with.level - r.plain.level, r.with.centroid, r.plain.centroid, r.with.octave, r.plain.octave, r.with.side, r.plain.side, r.with.deep, r.with.onset, r.plain.onset, r.with.first - r.plain.level, r.plain.first - r.plain.level);
                    if (!ok) continue;
                    cent.push_back(std::abs(r.with.cent - r.plain.cent)), dl.push_back(r.with.level - r.plain.level), dc.push_back(r.with.centroid / r.plain.centroid);
                    between.push_back(r.with.between), between0.push_back(r.plain.between), side.push_back(r.with.side), side0.push_back(r.plain.side), deep.push_back(r.with.deep);
                    length.push_back(r.with.length), fall.push_back(r.with.fall), onset.push_back(r.with.onset), onset0.push_back(r.plain.onset), first.push_back(r.with.first - r.plain.level), first0.push_back(r.plain.first - r.plain.level);
                }
                std::printf("  %-9s %3d dB: %2d/%2d in register, |cent| %3.0f/%3.0f, level %+5.1f (%+.1f…%+.1f), centroid x%.2f (%.2f…%.2f)", way.c_str(), level, right, all, median(cent), part(cent, 0.9), median(dl), part(dl, 0.1), part(dl, 0.9), median(dc), part(dc, 0.1), part(dc, 0.9));
                if (way == "subtone") std::printf(", between %.1f / plain %.1f", median(between), median(between0));
                if (way == "growl") std::printf(", sung %.1f (%.1f…%.1f) / plain %.1f", median(side), part(side, 0.1), part(side, 0.9), median(side0));
                if (way == "flutter") std::printf(", modulation %.1f dB (%.1f…%.1f)", median(deep), part(deep, 0.1), part(deep, 0.9));
                if (way == "staccato") std::printf(", onset %.0f / plain %.0f ms, length %.0f ms (%.0f…%.0f), fall %.0f ms (%.0f…%.0f)", median(onset), median(onset0), median(length), part(length, 0.1), part(length, 0.9), median(fall), part(fall, 0.1), part(fall, 0.9));
                if (way == "slap") std::printf(", onset %.0f / plain %.0f ms, first 12 ms %+.1f (%.1f…%.1f) / plain %+.1f dB", median(onset), median(onset0), median(first), part(first, 0.1), part(first, 0.9), median(first0));
                std::printf("%s%s\n", wrong.empty() ? "" : ", not:", wrong.c_str());
            }
        }
    }
}
