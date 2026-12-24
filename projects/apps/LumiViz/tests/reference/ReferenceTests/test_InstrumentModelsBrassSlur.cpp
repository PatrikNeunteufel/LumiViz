/**
 ****************************************************************************************
 * @file   test_InstrumentModelsBrassSlur.cpp
 * @brief  InstrumentModels, stage 34m-10h: slurred notes on the core `lipReed` (class 7) — the chain as one tone
 *         (docs/modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md, sub-plan §9)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without a Qt application, without sound. Tuned as shipped: the curves from `werte/blech_ic.txt`.
 *
 * - **34m-10h-1:** strength and rest per link (`ChainNote::velocityLevel`), a boost and a running Expression over the
 *   chain, a trill; and the thresholds of the derivation at its 87 pairs at three strengths (measurement chain
 *   `InstrumentMeasure/Bindung`), every second note against the same note alone. `LUMIVIZ_34M10H_MEASUREMENT=<datei.md>`
 *   appends every run to the file.
 * - **34m-10h-2:** the slur per note (BH1 a, BH3 a) — *Soft tongue* against the dips of the derivation, the light
 *   tonguing of the trombone in *Legato*, *Slide* through the slide and through the lip; the break-off of the lip
 *   glissando in the low range as a known deviation with its value.
 * - **34m-10h-5 (S297, BH4 a):** all 192 valve pairs of the trumpet up to the major third in soft playing — the drop
 *   after the change. The 24 pairs of the derivation did not contain the affected ones.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/Strike.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/Slur.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace lumi::core_models;
using namespace lumi::core_models::brass;

namespace
{

constexpr int kRate = 48000;

double cent(double a, double b) { return a > 0.0 && b > 0.0 ? 1200.0 * std::log2(a / b) : 1e9; }

/// The tuned curves from `werte/blech_ic.txt` (lines `curve <instrument> <value> <note> <hex> …`).
const std::map<std::string, std::map<std::string, Curve>>& tunedCurves()
{
    static const auto all = [] {
        std::map<std::string, std::map<std::string, Curve>> r;
        std::ifstream f(testpaths::folder() / "werte" / "blech_ic.txt");
        std::string row;
        while (std::getline(f, row))
        {
            std::istringstream z(row);
            std::string kind, name, which, hex;
            int note = 0;
            if (!(z >> kind >> name >> which >> note >> hex) || kind != "kurve") continue;
            const std::uint64_t bits = std::stoull(hex, nullptr, 16);
            double value = 0.0;
            std::memcpy(&value, &bits, sizeof value);
            Curve& k = r[name][which];
            k.evidenceLevel = EvidenceLevel::Calculation;
            k.origin = "werte/blech_ic.txt";
            k.points.push_back(NoteValue{note, value});
        }
        return r;
    }();
    return all;
}

/// An instrument tuned, reference 1 (the output in Pa).
const BrassPerformance& tuned(const std::string& name)
{
    static const std::map<std::string, BrassPerformance> all = [] {
        std::map<std::string, BrassPerformance> r;
        for (const Preset& v : presets())
        {
            Values w = valuesOf(v);
            for (const auto& [which, curve] : tunedCurves().at(v.name)) w.set(which, curve);
            w.set(std::string(kReference), 1.0);
            const std::vector<std::string> f = sanitizeValues(coreType().table, w);
            REQUIRE_MESSAGE(f.empty(), v.name << ": " << (f.empty() ? std::string() : f.front()));
            r.emplace(v.name, performanceFrom(w));
        }
        return r;
    }();
    return all.at(name);
}

struct Audio
{
    std::vector<double> soundPressure, cup;
};

Audio compute(const BrassPerformance& s, const BrassStroke& a, double durationS)
{
    BrassInner inner;
    inner.rememberCup = true;
    std::vector<float> mono;
    computeBrassTone(s, a, mono, static_cast<std::int64_t>(std::llround(durationS * kRate)), &inner);
    return {std::vector<double>(mono.begin(), mono.end()), std::move(inner.cup)};
}

Frames frames(double s) { return static_cast<Frames>(std::llround(s * kRate)); }

/// A job made of notes (start in s, key, velocity level of the note or none), each until the start of the next one, the
/// last until `endS`.
struct JobNote
{
    double fromS;
    int note;
    std::optional<int> velocityLevel;
};
ToneJob chainFrom(const BrassPerformance& s, const std::vector<JobNote>& notes, double endS, int velocityLevel, double durationS)
{
    ToneJob a;
    a.rate = kRate;
    a.velocityLevel = velocityLevel;
    a.frames = frames(durationS);
    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        ChainNote n;
        n.start = frames(notes[i].fromS);
        n.end = frames(i + 1 < notes.size() ? notes[i + 1].fromS : endS);
        n.note = notes[i].note;
        n.hz = targetToneHz(s, notes[i].note);
        n.slur = i == 0 ? Slur::New : Slur::Legato;
        n.velocityLevel = notes[i].velocityLevel;
        a.notes.push_back(n);
    }
    REQUIRE(checkJob(a).empty());
    return a;
}

Audio computeJob(const BrassPerformance& s, const ToneJob& a) { return compute(s, strokeFrom(a, s), static_cast<double>(a.frames) / kRate); }

/// The pairs of the derivation S294 (§4): per instrument, both directions per line `a>b`.
const std::map<std::string, std::string>& pairsText()
{
    static const std::map<std::string, std::string> p = {
        {"trombone", "46>53,53>46,53>58,58>53,58>62,62>58,62>65,65>62,65>68,68>65,58>65,65>58,46>58,58>46,58>57,57>58,58>56,56>58,58>54,54>58,"
                     "53>52,52>53,53>48,48>53,62>59,59>62,58>60,60>58,57>62,62>57,46>34,34>46"},
        {"trumpet", "58>65,65>58,65>70,70>65,70>74,74>70,74>77,77>74,77>82,82>77,58>70,70>58,70>68,68>70,70>69,69>70,65>67,67>65,72>74,74>72,"
                    "60>62,62>60,63>65,65>63"},
        {"alphorn", "42>49,49>42,49>54,54>49,54>58,58>54,58>61,61>58,61>64,64>61,64>66,66>64,66>68,68>66,68>70,70>68,70>72,72>70,72>73,73>72,"
                    "73>74,74>73,76>77,77>76,54>66,66>54,61>66,66>61,61>70,70>66,61>68"},
    };
    return p;
}

std::vector<std::pair<int, int>> pairsFrom(const std::string& text)
{
    std::vector<std::pair<int, int>> r;
    std::istringstream z(text);
    std::string t;
    while (std::getline(z, t, ',')) r.emplace_back(std::atoi(t.c_str()), std::atoi(t.c_str() + t.find('>') + 1));
    return r;
}

double medianOf(std::vector<double> v)
{
    std::sort(v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

/// One run over the change and the second note alone.
struct Run
{
    int n1 = 0, n2 = 0;
    double e = 0.0;
    lumi::measure::SlurMeasure m;
    lumi::measure::EndTone alone;
    [[nodiscard]] double tone() const { return cent(m.hz2, alone.hz); }
    [[nodiscard]] double level() const { return m.level2Db - alone.levelDb; }
};

constexpr double kStrengths[] = {0.2, 0.5, 0.9};

/// Every pair times three strengths with this slur; the second note against the same note alone (equally long).
std::vector<Run> computePairs(const BrassPerformance& s, const std::vector<std::pair<int, int>>& pairs, Slur slur)
{
    const bool modal = s.resonator == Resonator::Modal;
    const double from = modal ? 2.5 : 1.5, duration = modal ? 5.0 : 3.0;
    std::vector<Run> runs;
    std::map<std::pair<int, double>, Audio> alone;
    for (const auto& [n1, n2] : pairs)
        for (const double e : kStrengths)
        {
            runs.push_back({n1, n2, e, {}, {}});
            alone[{n2, e}];
        }
    std::vector<std::map<std::pair<int, double>, Audio>::iterator> open;
    for (auto it = alone.begin(); it != alone.end(); ++it) open.push_back(it);
    const auto stroke = [&](std::vector<ChainLink> chain, double e) {
        BrassStroke a;
        a.chain = std::move(chain);
        a.expression = e;
        a.holdS = duration + 1.0;
        a.rate = kRate;
        return a;
    };
    parallelPer(open.size(), [&](std::size_t i) {
        const auto& [note, e] = open[i]->first;
        open[i]->second = compute(s, stroke({{0.0, note, targetToneHz(s, note)}}, e), duration);
    });
    parallelPer(runs.size(), [&](std::size_t i) {
        Run& l = runs[i];
        const double f1 = targetToneHz(s, l.n1), f2 = targetToneHz(s, l.n2);
        const Audio t = compute(s, stroke({{0.0, l.n1, f1}, {from, l.n2, f2, false, slur}}, l.e), duration);
        l.m = lumi::measure::measureSlur(t.soundPressure, t.cup, kRate, from, f1, f2);
        const Audio& a = alone.at({l.n2, l.e});
        l.alone = lumi::measure::measureEnd(a.soundPressure, a.cup, kRate, f1, f2);
    });
    return runs;
}

/// All runs as a table into the file from `LUMIVIZ_34M10H_MEASUREMENT` (appended, one heading per set).
void write(const std::string& preparedSet, const std::string& instrument, const std::vector<Run>& runs)
{
    const char* target = std::getenv("LUMIVIZ_34M10H_MEASUREMENT");
    if (!target || !*target) return;
    std::ofstream f(target, std::ios::binary | std::ios::app);
    f << "\n### " << preparedSet << ", " << instrument << "\n\n"
      << "| Paar | e | Mulde dB | u-10 ms | u-20 ms | an ms | steht ms | Spitze dB | Sprung dB | Ton gegen allein, Cent | Pegel gegen allein, dB |\n"
         "|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const Run& l : runs)
    {
        char z[300];
        std::snprintf(z, sizeof z, "| %d→%d | %.1f | %.1f | %.0f | %.0f | %.0f | %.0f | %+.1f | %+.1f | %+.1f | %+.2f |\n", l.n1, l.n2, l.e, l.m.dipDb,
                      l.m.below10Ms, l.m.below20Ms, l.m.onMs, l.m.settledMs, l.m.peakDb, l.m.jumpDb, l.tone(), l.level());
        f << z;
    }
    REQUIRE(f.good());
}

/// Dip (median, deepest) and break-offs of a selection.
struct Overview
{
    std::size_t runs = 0, breaksOff = 0;
    double median = 0.0, lowest = 0.0;
};
template <typename F>
Overview overview(const std::vector<Run>& runs, const F& take)
{
    Overview u;
    std::vector<double> m;
    for (const Run& l : runs)
        if (take(l))
        {
            m.push_back(l.m.dipDb);
            u.breaksOff += l.m.breaksOff() ? 1 : 0;
        }
    u.runs = m.size();
    u.lowest = m.empty() ? 0.0 : *std::min_element(m.begin(), m.end());
    u.median = medianOf(std::move(m));
    return u;
}
bool upward(const Run& l) { return l.n2 > l.n1; }
bool isDownward(const Run& l) { return l.n2 < l.n1; }

std::string text(const Overview& u)
{
    char z[160];
    std::snprintf(z, sizeof z, "%zu Laeufe, Mulde Median %.1f / tiefste %.1f dB, Abriss %zu", u.runs, u.median, u.lowest, u.breaksOff);
    return z;
}

}  // namespace

TEST_CASE("InstrumentModels 34m-10h-1 core lipReed: strength and rest per note of a chain — each like the note alone (ChainNote::velocityLevel)")
{
    const struct
    {
        const char* name;
        int n1, n2;
        double from, duration;
    } cases[] = {{"trombone", 58, 62, 1.2, 2.8}, {"trumpet", 65, 70, 1.0, 2.4}, {"alphorn", 61, 66, 2.0, 4.6}};
    for (const auto& f : cases)
    {
        CAPTURE(f.name);
        const BrassPerformance& s = tuned(f.name);
        // without a spec the velocity level of the job applies: sample for sample as when stated explicitly
        const Audio without = computeJob(s, chainFrom(s, {{0.0, f.n1, {}}, {f.from, f.n2, {}}}, f.duration, -6, 0.6));
        const Audio with = computeJob(s, chainFrom(s, {{0.0, f.n1, -6}, {f.from, f.n2, -6}}, f.duration, 0, 0.6));
        CHECK(without.soundPressure == with.soundPressure);
        // soft → loud, loud → soft, and below the dynamics of the key (the rest as level, BD3 a)
        for (const auto& [st1, st2] : std::vector<std::pair<int, int>>{{-14, -2}, {-2, -14}, {-4, -34}})
        {
            CAPTURE(st1);
            CAPTURE(st2);
            const Audio k = computeJob(s, chainFrom(s, {{0.0, f.n1, st1}, {f.from, f.n2, st2}}, f.duration, 0, f.duration));
            const Audio alone = computeJob(s, chainFrom(s, {{0.0, f.n2, st2}}, f.duration, 0, f.duration));
            const double f1 = targetToneHz(s, f.n1), f2 = targetToneHz(s, f.n2);
            const lumi::measure::SlurMeasure m = lumi::measure::measureSlur(k.soundPressure, k.cup, kRate, f.from, f1, f2);
            const lumi::measure::EndTone e = lumi::measure::measureEnd(alone.soundPressure, alone.cup, kRate, f1, f2);
            MESSAGE(std::string(f.name) << " " << f.n1 << " → " << f.n2 << ", velocity level " << st1 << " → " << st2 << " dB: level against the note alone "
                                        << m.level2Db - e.levelDb << " dB, tone " << cent(m.hz2, e.hz) << " cents, dip " << m.dipDb << " dB");
            CHECK(std::abs(m.level2Db - e.levelDb) <= 1.0);
            CHECK(std::abs(cent(m.hz2, e.hz)) <= 15.0);
        }
    }
}

TEST_CASE("InstrumentModels 34m-10h-1 core lipReed: expression and breath run over the chain and a push along the curve of every key")
{
    const BrassPerformance& s = tuned("trumpet");
    const double from = 1.0, duration = 2.4;
    const auto withLanes = [&](ToneJob a, const std::vector<std::pair<double, double>>& expression, const std::vector<std::pair<double, double>>& breath) {
        for (const auto& [name, points] : {std::pair{std::string(lane::kExpression), expression}, std::pair{std::string(kLaneBreath), breath}})
        {
            if (points.empty()) continue;
            Lane sp{name, {}};
            for (const auto& [t, w] : points) sp.points.push_back({frames(t), w});
            a.lanes.push_back(std::move(sp));
        }
        return a;
    };
    // the levels above the dynamics of the keys (4.7 and 5.2 dB) — below that the strength would be 0 and the lanes
    // without effect
    const ToneJob chain = chainFrom(s, {{0.0, 65, 0}, {from, 70, -2}}, duration, 0, duration);
    const ToneJob alone = chainFrom(s, {{0.0, 70, -2}}, duration, 0, duration);
    const struct
    {
        const char* name;
        std::vector<std::pair<double, double>> expression, breath;
    } cases[] = {{"Expression laeuft 1 → 0,5", {{0.2, 1.0}, {1.8, 0.5}}, {}},
                  {"Atem laeuft 0,6 → 1", {}, {{0.2, 0.6}, {1.8, 1.0}}},
                  {"Schub 1 → 1,8", {}, {{0.2, 1.0}, {1.8, 1.8}}},
                  {"Schub fest 1,5", {}, {{0.0, 1.5}}}};
    std::vector<double> level;
    for (const auto& f : cases)
    {
        CAPTURE(f.name);
        const Audio k = computeJob(s, withLanes(chain, f.expression, f.breath));
        const Audio a = computeJob(s, withLanes(alone, f.expression, f.breath));
        const double f1 = targetToneHz(s, 65), f2 = targetToneHz(s, 70);
        const lumi::measure::SlurMeasure m = lumi::measure::measureSlur(k.soundPressure, k.cup, kRate, from, f1, f2);
        const lumi::measure::EndTone e = lumi::measure::measureEnd(a.soundPressure, a.cup, kRate, f1, f2);
        MESSAGE(std::string(f.name) << ": level " << m.level2Db << " dB, against the note alone " << m.level2Db - e.levelDb << " dB, tone " << cent(m.hz2, e.hz) << " Cent");
        level.push_back(m.level2Db);
        CHECK(std::abs(m.level2Db - e.levelDb) <= 1.0);
        CHECK(std::abs(cent(m.hz2, e.hz)) <= 15.0);
    }
    CHECK(level[1] > level[0] + 1.0);  // the full breath louder than half the Expression, the boost above it
    CHECK(level[2] > level[1] + 0.5);
    // a contour that stays the same over the whole chain sounds like the fixed value
    const Audio fixed = computeJob(s, withLanes(chain, {{0.0, 0.7}}, {}));
    const Audio same = computeJob(s, withLanes(chain, {{0.0, 0.7}, {2.0, 0.7}}, {}));
    double largest = 0.0, magnitude = 0.0;
    for (std::size_t i = 0; i < fixed.soundPressure.size(); ++i)
    {
        largest = std::max(largest, std::abs(fixed.soundPressure[i] - same.soundPressure[i]));
        magnitude = std::max(magnitude, std::abs(fixed.soundPressure[i]));
    }
    CHECK(largest <= 1e-6 * magnitude);
}

TEST_CASE("InstrumentModels 34m-10h-1 core lipReed: a trill of short slurred notes keeps standing and slide and valves follow")
{
    // the time of the hand on the paths read off (Ekdahl 2001 Fig. 5.4: 0.43 m; Kemp et al. 2015 Fig. 2: 0.30 m)
    const BrassPerformance& p = tuned("trombone");
    CHECK(handTimeS(p, 0.86) == doctest::Approx(0.364).epsilon(0.01));
    CHECK(handTimeS(p, -0.60) == doctest::Approx(0.304).epsilon(0.01));
    CHECK(handTimeS(p, 0.0) == 0.0);
    // changes denser than the transitions (200 ms pressure, up to 160 ms slide): the tone holds between the notes and
    // arrives at the end
    const struct
    {
        const char* name;
        int n1, n2;
        double noteS;
    } cases[] = {{"trumpet", 70, 72, 0.08}, {"trombone", 70, 72, 0.10}, {"alphorn", 70, 72, 0.10}};
    for (const auto& f : cases)
    {
        CAPTURE(f.name);
        const BrassPerformance& s = tuned(f.name);
        std::vector<JobNote> notes;
        const int count = 12;
        const double preRoll = 0.8;
        for (int k = 0; k <= count; ++k) notes.push_back({k == 0 ? 0.0 : preRoll + f.noteS * (k - 1), k % 2 == 0 ? f.n1 : f.n2, {}});
        const double last = notes.back().fromS, duration = last + 1.2;
        const Audio t = computeJob(s, chainFrom(s, notes, duration, -8, duration));
        const Audio alone = computeJob(s, chainFrom(s, {{0.0, f.n1, {}}}, duration, -8, duration));
        const double f1 = targetToneHz(s, f.n1), f2 = targetToneHz(s, f.n2);
        const lumi::measure::EndTone a = lumi::measure::measureEnd(t.soundPressure, t.cup, kRate, f1, f2);
        const lumi::measure::EndTone b = lumi::measure::measureEnd(alone.soundPressure, alone.cup, kRate, f1, f2);
        // the softest section of 30 ms in the trill against the sustained tone
        double softest = 1e9;
        for (double from = preRoll; from + 0.03 < last; from += 0.01)
        {
            double e = 0.0;
            for (Frames i = frames(from); i < frames(from + 0.03); ++i) e += t.soundPressure[static_cast<std::size_t>(i)] * t.soundPressure[static_cast<std::size_t>(i)];
            softest = std::min(softest, 10.0 * std::log10(e / static_cast<double>(frames(0.03)) + 1e-30) - b.levelDb);
        }
        MESSAGE(std::string(f.name) << " Triller " << f.n1 << " / " << f.n2 << " per " << f.noteS * 1e3 << " ms: softest section " << softest
                                    << " dB, end " << a.levelDb - b.levelDb << " dB, " << cent(a.hz, b.hz) << " Cent");
        CHECK(softest > -23.0);
        CHECK(std::abs(a.levelDb - b.levelDb) <= 1.0);
        CHECK(std::abs(cent(a.hz, b.hz)) <= 15.0);
    }
}

TEST_CASE("InstrumentModels 34m-10h-1 guard: the 87 pairs of the derivation S294 slur without a wrong tone and without a break (LUMIVIZ_34M10H_MEASUREMENT=<datei.md>)")
{
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(name);
        BrassPerformance s = tuned(name);
        s.legatoTonguingDepth = 0.0;  // the thresholds of the derivation §9 apply to the change without tongue; the
                                      // tonguing of the trombone is checked by 34m-10h-2
        const bool modal = s.resonator == Resonator::Modal;
        const std::vector<Run> runs = computePairs(s, pairsFrom(pairsText().at(name)), Slur::Legato);
        write("Legato ohne Stoss", name, runs);
        std::vector<double> onsetUp, onsetFrom;
        double onMax = 0.0, jumpMax = -1e9, toneMax = 0.0, levelMax = 0.0;
        for (const Run& l : runs)
        {
            CAPTURE(l.n1);
            CAPTURE(l.n2);
            CAPTURE(l.e);
            CHECK(std::abs(l.tone()) <= 15.0);
            CHECK_FALSE(l.m.breaksOff());
            CHECK(l.m.dipDb >= -23.0);
            CHECK(std::abs(l.level()) <= 1.0);
            jumpMax = std::max(jumpMax, l.m.jumpDb);
            toneMax = std::max(toneMax, std::abs(l.tone()));
            levelMax = std::max(levelMax, std::abs(l.level()));
            // known deviation: the 2nd natural tone of the alphorn (key 42) settles slowly — measured S294 up to 1.2 s
            // onto it, 0.19 s from it
            const bool second = modal && (l.n1 == 42 || l.n2 == 42);
            CHECK(l.m.onMs >= 0.0);
            if (second)
                CHECK(l.m.onMs <= (l.n2 == 42 ? 1300.0 : 200.0));
            else
            {
                CHECK(l.m.onMs <= (name == "trumpet" ? 40.0 : 150.0));
                onMax = std::max(onMax, l.m.onMs);
                (upward(l) ? onsetUp : onsetFrom).push_back(l.m.onMs);
            }
            CHECK(l.m.jumpDb <= 20.0);
        }
        const Overview u = overview(runs, [](const Run&) { return true; });
        CHECK(u.median >= -10.0);
        MESSAGE(name << ": " << text(u) << ", on median up " << medianOf(onsetUp) << " / down " << medianOf(onsetFrom) << " / largest " << onMax
                     << " ms, jump largest " << jumpMax << " dB, tone at most " << toneMax << " cents, level at most " << levelMax
                     << " dB beside the note alone");
    }
}

TEST_CASE("InstrumentModels 34m-10h-5 guard: soft valve slurs of the trumpet do not collapse (BH4 a)")
{
    // S297: in the Arban 29 of 336 slurred notes lost more than 6 dB; the cause was the valve time of 20 ms (log
    // `proben/2026-12-20_S297_boegen_messung.md` §3). A drop: more than 60 ms after the change still more than 6 dB
    // below the stable tone of the second note. Known deviation with 10 ms: at most 6 of 192 pairs, at most 110 ms.
    const BrassPerformance& s = tuned("trumpet");
    std::vector<std::pair<int, int>> pairs;
    for (int a = 55; a <= 80; ++a)
        for (const int i : {-4, -3, -2, -1, 1, 2, 3, 4})
            if (a + i >= 54 && a + i <= 80) pairs.emplace_back(a, a + i);
    REQUIRE(pairs.size() == 192);
    const double from = 0.6, duration = 1.1;
    std::vector<double> dip(pairs.size()), belowMs(pairs.size());
    std::vector<ToneJob> jobs;
    for (const auto& [a, b] : pairs) jobs.push_back(chainFrom(s, {{0.0, a, {}}, {from, b, {}}}, duration, velocityLevelOf(0.3), duration));
    parallelPer(pairs.size(), [&](std::size_t i) {
        const Audio t = computeJob(s, jobs[i]);
        const auto level = [&](double from, double to) {
            double e = 0.0;
            for (Frames n = frames(from); n < frames(to); ++n) e += t.soundPressure[static_cast<std::size_t>(n)] * t.soundPressure[static_cast<std::size_t>(n)];
            return 10.0 * std::log10(e / static_cast<double>(frames(to) - frames(from)) + 1e-30);
        };
        const double isSteady = level(from + 0.3, from + 0.47);
        for (int k = 0; k < 60; ++k)
        {
            const double h = level(from + 0.005 * k, from + 0.005 * k + 0.01) - isSteady;
            dip[i] = std::min(dip[i], h);
            if (h < -6.0) belowMs[i] = 5.0 * (k + 1);
        }
    });
    std::size_t breaks = 0;
    std::ostringstream who;
    for (std::size_t i = 0; i < pairs.size(); ++i)
    {
        CAPTURE(pairs[i].first);
        CAPTURE(pairs[i].second);
        CHECK(dip[i] >= -23.0);
        CHECK(belowMs[i] <= 110.0);
        if (belowMs[i] <= 60.0) continue;
        ++breaks;
        who << " " << pairs[i].first << ">" << pairs[i].second << " (" << belowMs[i] << " ms, " << dip[i] << " dB)";
    }
    MESSAGE("trumpet, " << s.valveTimeS * 1e3 << " ms: " << breaks << " of " << pairs.size() << " pairs collapse:" << who.str() << "; dip median "
                        << medianOf(dip) << ", deepest " << *std::min_element(dip.begin(), dip.end()) << " dB");
    CHECK(breaks <= 6);
}

TEST_CASE("InstrumentModels 34m-10h-2 guard: Soft tongue lowers the level at the change as derived and the trombone tongues in the legato where the slide moves (BH1 a)")
{
    // derivation S294 §7: dip median up / down at 50 % over 60 ms
    const struct
    {
        const char* name;
        double isOpen, from;
    } cases[] = {{"trombone", -12.4, -15.2}, {"trumpet", -12.4, -10.6}, {"alphorn", -10.3, -9.3}};
    for (const auto& f : cases)
    {
        CAPTURE(f.name);
        const std::vector<Run> runs = computePairs(tuned(f.name), pairsFrom(pairsText().at(f.name)), Slur::Soft);
        write("Soft tongue", f.name, runs);
        for (const Run& l : runs)
        {
            CAPTURE(l.n1);
            CAPTURE(l.n2);
            CAPTURE(l.e);
            CHECK(std::abs(l.tone()) <= 15.0);
            CHECK(std::abs(l.level()) <= 1.0);
        }
        const Overview isOpen = overview(runs, upward), from = overview(runs, isDownward);
        MESSAGE(std::string(f.name) << " Soft tongue up: " << text(isOpen) << "; down: " << text(from));
        CHECK(std::abs(isOpen.median - f.isOpen) <= 1.5);
        CHECK(std::abs(from.median - f.from) <= 1.5);
    }
    // the trombone in legato: the tonguing only where the slide moves
    const BrassPerformance& s = tuned("trombone");
    const auto tonguingOf = [&](int n1, int n2, Slur b) {
        BrassStroke a;
        a.chain = {{0.0, n1, targetToneHz(s, n1)}, {1.0, n2, targetToneHz(s, n2), false, b}};
        return controllerFrom(s, a).changes.at(1).tonguing;
    };
    CHECK(tonguingOf(58, 54, Slur::Legato) == 0.3);
    CHECK(tonguingOf(58, 54, Slur::Soft) == 0.5);
    CHECK(tonguingOf(58, 62, Slur::Legato) == 0.0);  // 1 cm of slide
    CHECK(tonguingOf(58, 62, Slur::Soft) == 0.5);
    const std::vector<Run> legato = computePairs(s, pairsFrom(pairsText().at("trombone")), Slur::Legato);
    write("Legato der Posaune mit Stoss", "trombone", legato);
    for (const Run& l : legato)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        CHECK(std::abs(l.tone()) <= 15.0);
        CHECK(std::abs(l.level()) <= 1.0);
        CHECK_FALSE(l.m.breaksOff());
        CHECK(l.m.dipDb >= -26.0);  // derivation §7: −25.5 dB
    }
    MESSAGE("trombone Legato up: " << text(overview(legato, upward)) << "; down: " << text(overview(legato, isDownward)));
}

TEST_CASE("InstrumentModels 34m-10h-2 guard: Slide of the trombone glides over the slide without a dip; tuned position; alternate position; otherwise Legato (BH3 a)")
{
    const BrassPerformance& s = tuned("trombone");
    const auto controller = [&](int n1, int n2) {
        BrassStroke a;
        a.chain = {{0.0, n1, targetToneHz(s, n1)}, {1.5, n2, targetToneHz(s, n2), false, Slur::Slide}};
        return controllerFrom(s, a);
    };
    const auto pairs = pairsFrom("58>54,54>58,53>48,48>53,58>56,56>58,62>59,59>62,65>62,62>65,46>41,41>46");
    const std::vector<Run> runs = computePairs(s, pairs, Slur::Slide);
    write("Slide ueber den Zug", "trombone", runs);
    double low = 0.0, toneTuned = 0.0, toneOff = 0.0;
    int alternatePositions = 0, legato = 0;
    for (const Run& l : runs)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        const BrassController st = controller(l.n1, l.n2);
        const LinkChange& w = st.changes.at(1);
        CHECK(std::abs(l.level()) <= 2.0);
        CHECK_FALSE(l.m.breaksOff());
        if (w.glideS <= 0.0)
        {
            ++legato;  // the slide does not reach
            CHECK(std::abs(l.tone()) <= 15.0);
            continue;
        }
        CHECK(l.m.dipDb >= -3.0);
        low = std::min(low, l.m.dipDb);
        CHECK(w.glideS >= handTimeS(s, st.extra[1] - st.extra[0]) - 1e-12);  // never faster than the hand
        const bool out = w.lipNote != l.n2;
        alternatePositions += out ? 1 : 0;
        CHECK(std::abs(l.tone()) <= (out ? 20.0 : 5.0));
        (out ? toneOff : toneTuned) = std::max(out ? toneOff : toneTuned, std::abs(l.tone()));
    }
    MESSAGE("Slide of the trombone: " << runs.size() << " runs, of these alternate position " << alternatePositions << ", slide not long enough " << legato
                                  << "; dip deepest " << low << " dB, tone tuned " << toneTuned << " / alternate position " << toneOff << " Cent");
    CHECK(controller(65, 62).changes[1].lipNote == 65);  // tuned on the 5th partial, played on the 6th.
    CHECK(controller(62, 65).changes[1].glideS == 0.0);   // shorter than closed
    // the duration: 50 ms per semitone, on the slide at least the time of the hand, at most the note before it
    CHECK(controller(58, 54).changes[1].glideS > 0.2);
    BrassStroke brief;
    brief.chain = {{0.0, 58, targetToneHz(s, 58)}, {0.1, 54, targetToneHz(s, 54), false, Slur::Slide}};
    CHECK(controllerFrom(s, brief).changes[1].glideS == doctest::Approx(0.1));
}

TEST_CASE("InstrumentModels 34m-10h-2 guard: Slide on a fixed bore is the lip glissando and the break in the low range with its value (BH3 a)")
{
    const BrassPerformance& tr = tuned("trumpet");
    const std::vector<Run> t = computePairs(tr, pairsFrom("58>70,70>58,65>74,74>65,58>62,62>58,60>62,62>60,62>67,67>62,65>69,69>65,72>74,74>72"), Slur::Slide);
    write("Slide ueber die Lippe", "trumpet", t);
    for (const Run& l : t)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        CHECK(std::abs(l.tone()) <= 15.0);
        CHECK(std::abs(l.level()) <= 1.0);
        CHECK_FALSE(l.m.breaksOff());
        CHECK(l.m.dipDb >= -27.0);  // measured −26.0 dB (74 → 65 at pp), at mf and ff −16 dB
        if (l.e > 0.3) CHECK(l.m.dipDb >= -16.0);
        CHECK(l.m.jumpDb <= 20.0);
    }
    MESSAGE("trumpet Slide up: " << text(overview(t, upward)) << "; down: " << text(overview(t, isDownward)));
    const BrassPerformance& al = tuned("alphorn");
    const std::vector<Run> a = computePairs(al, pairsFrom("54>66,66>54,61>70,70>61,49>58,58>49,42>54,54>42,66>68,68>66,70>72,72>70"), Slur::Slide);
    write("Slide ueber die Lippe", "alphorn", a);
    for (const Run& l : a)
    {
        CAPTURE(l.n1);
        CAPTURE(l.n2);
        CAPTURE(l.e);
        // known deviation: down to the 2nd natural tone (54 → 42) the note is not yet stable after 2.5 s (45 dB too
        // soft at pp)
        if (l.n2 != 42)
        {
            CHECK(std::abs(l.tone()) <= 15.0);  // otherwise it arrives everywhere, even after a break-off
            CHECK(std::abs(l.level()) <= 1.0);
        }
        // upwards, and downwards to the 6th natural tone (key 61), without a break-off
        if (upward(l) || l.n2 >= 61) CHECK_FALSE(l.m.breaksOff());
    }
    // known deviation: downwards below the 6th natural tone (derivation §8: at 600 ms 5 of 12, deepest −42 dB)
    const Overview depth = overview(a, [](const Run& l) { return isDownward(l) && l.n2 < 61; });
    MESSAGE("alphorn Slide up: " << text(overview(a, upward)) << "; down: " << text(overview(a, isDownward)) << "; of these below the 6th natural tone: " << text(depth));
    CHECK(depth.breaksOff <= 5);
    CHECK(depth.lowest >= -50.0);
}

TEST_CASE("InstrumentModels 34m-10h-2 compute time: a chain against the held tone — share of real time (numbers only)")
{
    const double duration = 4.0;
    for (const std::string name : {"trombone", "trumpet", "alphorn"})
    {
        const BrassPerformance& s = tuned(name);
        const int n1 = name == "alphorn" ? 66 : 58, n2 = name == "alphorn" ? 68 : name == "trombone" ? 54 : 60;
        // the Expression runs as through the app; four notes per second
        const auto job = [&](bool chain, Slur b) {
            std::vector<JobNote> notes;
            for (int k = 0; k < (chain ? 16 : 1); ++k) notes.push_back({0.25 * k, k % 2 == 0 ? n1 : n2, {}});
            ToneJob a = chainFrom(s, notes, duration, -3, duration);
            for (std::size_t i = 1; i < a.notes.size(); ++i) a.notes[i].slur = b;
            a.lanes.push_back(Lane{std::string(lane::kExpression), {{0, 0.6}, {frames(duration), 1.0}}});
            return a;
        };
        // for comparison a single tone with running Pitch: with a moving slide the loop computes two filter sets per tick
        ToneJob pitch = job(false, Slur::New);
        pitch.lanes.push_back(Lane{std::string(lane::kPitch), {}});
        for (int k = 0; k <= 16; ++k) pitch.lanes.back().points.push_back({frames(0.25 * k), k % 2 == 0 ? 0.0 : -200.0});
        const ToneJob cases[] = {job(false, Slur::New), job(true, Slur::Legato), job(true, Slur::Slide), pitch};
        double best[4] = {1e9, 1e9, 1e9, 1e9};
        for (int round = 0; round < 3; ++round)
            for (std::size_t i = 0; i < 4; ++i)
            {
                std::vector<float> t;
                const auto start = std::chrono::steady_clock::now();
                computeBrassTone(s, strokeFrom(cases[i], s), t, cases[i].frames);
                best[i] = std::min(best[i], std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count());
            }
        MESSAGE(name << ": held " << 100.0 * best[0] / duration << " %, Legato " << 100.0 * best[1] / duration << " %, Slide " << 100.0 * best[2] / duration
                     << " %, a tone with running Pitch " << 100.0 * best[3] / duration << " % of real time");
        CHECK(best[1] > 0.0);
    }
}
