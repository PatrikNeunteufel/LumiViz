/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureReedPipe.cpp
 * @brief  Stage 37-7f: the tuner of the core `reedPipe`, its curves in `werte/reed_pipe.txt`, every key in its register, the thresholds of 37-1;
 *         docs/modellierung/rohrblatt-rohr/2026-12-30_S326_stimmer.md
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * - `LUMIVIZ_REED_PIPE_WRITE=<preset>,…` or `all` tunes and writes `werte/reed_pipe.txt` (2 to 5 minutes per instrument). Then the two below.
 * - `LUMIVIZ_REED_PIPE_KNOWN_WRITE=1` writes `werte/reed_pipe_known.txt`: what does not hold a threshold, with its value. A new
 *   deviation is an error, so are one that grew and one that is gone.
 * - `LUMIVIZ_REED_PIPE_FINGERPRINT_WRITE=1` writes `werte/reed_pipe_core.txt`.
 * - `LUMIVIZ_37_7F_MEASUREMENT=<file.md>` writes the figures of all instruments.
 ****************************************************************************************
 */

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/ReedPipeTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"
#include "ReedPipeTuned.hpp"
#include "TestPaths.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <thread>
#include <tuple>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace measure = lumi::measure;

namespace
{

std::string env(const char* name)
{
    return qEnvironmentVariable(name).toStdString();
}

std::vector<std::string> readLines(const char* name)
{
    std::vector<std::string> v;
    std::ifstream f(testpaths::folder() / "werte" / name);
    for (std::string line; std::getline(f, line);)
        if (!line.empty() && line[0] != '#') v.push_back(line);
    return v;
}

void writeLines(const std::filesystem::path& path, const std::string& head, const std::vector<std::string>& lines)
{
    std::ofstream f(path, std::ios::binary);
    f << head;
    for (const std::string& l : lines) f << l << '\n';
}

/// An instrument with its tubes, built once.
struct Player
{
    std::string name;
    wood::ReedPipePerformance performance;
    std::unique_ptr<wood::PipeSet> pipes;
    std::vector<wood::Fingering> keys;
};

const std::vector<Player>& players()
{
    static const std::vector<Player> all = [] {
        std::vector<Player> v;
        for (const char* name : reedpipe::kNames)
        {
            Player p{name, reedpipe::performance(name), nullptr, {}};
            p.pipes = std::make_unique<wood::PipeSet>(p.performance.instrument, airAt(p.performance.airC));
            p.keys = p.performance.instrument.fingerings;
            std::vector<int> keys;
            for (const wood::Fingering& f : p.keys) keys.push_back(f.key);
            p.pipes->prepare(keys);
            v.push_back(std::move(p));
        }
        return v;
    }();
    return all;
}

/// Every key at the strengths 0, 0.25 … 1.
constexpr std::size_t kStrengths = 5;
const char* const kStrengthNames[kStrengths] = {"pp", "p", "mf", "f", "ff"};

const std::vector<measure::PipeTone>& held(const Player& p)
{
    static std::map<std::string, std::vector<measure::PipeTone>> all;
    std::vector<measure::PipeTone>& t = all[p.name];
    if (t.empty())
    {
        t.resize(kStrengths * p.keys.size());
        parallelPer(t.size(), [&](std::size_t i) {
            t[i] = measure::measurePipeTone(p.performance, *p.pipes, p.keys[i / kStrengths].key, {0.25 * static_cast<double>(i % kStrengths), 0.0, false, 0, 1.0});
        });
    }
    return t;
}

double median(std::vector<double> x)
{
    if (x.empty()) return 0.0;
    std::sort(x.begin(), x.end());
    return x.size() % 2 == 1 ? x[x.size() / 2] : 0.5 * (x[x.size() / 2 - 1] + x[x.size() / 2]);
}

/// Loudness over the keys against its line of best fit: slope per octave, range, largest step within four semitones, mean step.
struct OverKeys
{
    double slope = 0.0, range = 0.0, largest = 0.0, mean = 0.0;
};

OverKeys overKeys(const std::vector<std::pair<int, double>>& at)
{
    double n = 0, x = 0, y = 0, xx = 0, xy = 0;
    for (const auto& [key, db] : at) n += 1, x += key / 12.0, y += db, xx += key / 12.0 * key / 12.0, xy += key / 12.0 * db;
    OverKeys o;
    o.slope = (n * xy - x * y) / (n * xx - x * x);
    std::vector<double> rest;
    for (const auto& [key, db] : at) rest.push_back(db - y / n - o.slope * (key / 12.0 - x / n));
    o.range = *std::max_element(rest.begin(), rest.end()) - *std::min_element(rest.begin(), rest.end());
    for (std::size_t i = 0; i < at.size(); ++i)
        for (std::size_t j = i + 1; j < at.size() && at[j].first - at[i].first <= 4; ++j) o.largest = std::max(o.largest, std::abs(rest[j] - rest[i]));
    for (std::size_t i = 1; i < rest.size(); ++i) o.mean += std::abs(rest[i] - rest[i - 1]) / static_cast<double>(rest.size() - 1);
    return o;
}

/// A figure outside its threshold; `beyond` is how far.
struct Deviation
{
    std::string what;
    double beyond = 0.0;
};

std::string text(double x, int digits = 1)
{
    char t[32];
    std::snprintf(t, sizeof t, "%.*f", digits, x);
    return t;
}

/// The thresholds of the class (RO6 a to RO9 a, 37-1 §8); `report` gets the figures as Markdown.
std::vector<Deviation> thresholds(const Player& p, std::string& report)
{
    std::vector<Deviation> d;
    const std::vector<measure::PipeTone>& t = held(p);
    const bool clarinet = p.name == "clarinet";
    const double tolerance = p.performance.goal.timbreTolerance;
    const auto within = [&](const std::string& what, double value, double low, double high) {
        if (value < low) d.push_back({p.name + " " + what, value - low});
        if (value > high) d.push_back({p.name + " " + what, value - high});
    };
    report += "\n### " + p.name + "\n\n| strength | slope LU/octave | range | largest step | mean step | within 120 ms |\n|---|---|---|---|---|---|\n";
    for (std::size_t s = 0; s < kStrengths; ++s)
    {
        std::vector<std::pair<int, double>> at;
        double quick = 0.0;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
        {
            const measure::PipeTone& x = t[k * kStrengths + s];
            if (!x.inRegister) continue;
            at.emplace_back(p.keys[k].key, x.loudnessDb);
            quick += x.onsetMs >= 0.0 && x.onsetMs <= 120.0;
        }
        const OverKeys o = overKeys(at);
        quick *= 100.0 / static_cast<double>(p.keys.size());
        report += std::string("| ") + kStrengthNames[s] + " | " + text(o.slope) + " | " + text(o.range) + " | " + text(o.largest) + " | " + text(o.mean) + " | " + text(quick, 0) + " % |\n";
        if (s % 2 != 0) continue;
        const std::string at2 = std::string(" ") + kStrengthNames[s];
        within("range" + at2, o.range, 0.0, s == 0 ? 18.0 : 15.0);
        within("step" + at2, o.largest, 0.0, s == 0 ? 14.0 : 12.0);
        within("meanstep" + at2, o.mean, 0.0, 3.0);
        if (s == 0) continue;
        within("slope" + at2, o.slope, clarinet ? 3.0 : -1.0, clarinet ? 4.5 : 3.0);
        within("attack" + at2, quick, 85.0, 100.0);
    }
    std::vector<double> dynamics;
    for (std::size_t k = 0; k < p.keys.size(); ++k)
        if (t[k * kStrengths].inRegister && t[k * kStrengths + 4].inRegister) dynamics.push_back(t[k * kStrengths + 4].loudnessDb - t[k * kStrengths].loudnessDb);
    within("dynamics", median(dynamics), clarinet ? 22.0 : 12.0, clarinet ? 30.0 : 18.0);
    report += "\nDynamics pp to ff, median: " + text(median(dynamics)) + " LU\n\n| register | strength | H1 | H2 | H3 | H4 | H5 | H6 | H7 | H8 | H9 | H10 | centroid | outside |\n"
              "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const wood::ReedPipeGoal::Timbre& g : p.performance.goal.timbre)
    {
        const auto s = static_cast<std::size_t>(std::lround(4.0 * g.strength));
        std::array<std::vector<double>, 10> partials;
        std::vector<double> centroid;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
            if (const measure::PipeTone& x = t[k * kStrengths + s]; p.keys[k].resonance == g.resonance && x.inRegister)
            {
                for (std::size_t h = 0; h < 10; ++h) partials[h].push_back(x.partialDb[h]);
                centroid.push_back(x.centroid);
            }
        std::vector<Deviation> outside;
        const std::string group = p.name + " timbre " + std::to_string(g.resonance) + " " + kStrengthNames[s] + " ";
        report += "| " + std::to_string(g.resonance) + " | " + kStrengthNames[s];
        for (std::size_t h = 0; h < 10; ++h)
        {
            const double off = median(partials[h]) - g.partialDb[h], limit = (h < 4 ? 3.0 : 5.0) * tolerance;
            report += " | " + text(median(partials[h]), 0) + " (" + (off < 0.0 ? "" : "+") + text(off) + ")";
            if (std::abs(off) > limit) outside.push_back({group + "H" + std::to_string(h + 1), off});
        }
        const double ratio = std::log(median(centroid) / g.centroid) / std::log(tolerance > 1.0 ? 1.5 : 1.22);
        if (std::abs(ratio) > 1.0) outside.push_back({group + "centroid", ratio});
        report += " | " + text(median(centroid), 2) + " (" + text(g.centroid, 2) + ") | " + std::to_string(outside.size()) + " |\n";
        if (outside.size() > 1) d.insert(d.end(), outside.begin(), outside.end());  // one may lie outside
        if (clarinet && g.resonance == 1 && s > 0) within("timbre 1 " + std::string(kStrengthNames[s]) + " H2 under H3", median(partials[2]) - median(partials[1]), 20.0, 200.0);
    }
    return d;
}

}  // namespace

TEST_CASE("InstrumentMeasure 37-7f reedPipe: write the tuned curves")
{
    const std::string wanted = env("LUMIVIZ_REED_PIPE_WRITE");
    if (wanted.empty())
    {
        MESSAGE("LUMIVIZ_REED_PIPE_WRITE=<preset>,… or all tunes and writes werte/reed_pipe.txt (2 to 5 minutes per instrument); with "
                "LUMIVIZ_REED_PIPE_KEYS=<key>,… only these keys of one instrument");
        return;
    }
    if (const std::string only = env("LUMIVIZ_REED_PIPE_KEYS"); !only.empty())
    {
        // the other keys keep their lines
        measure::ReedPipeSearch search;
        std::istringstream in(only);
        for (std::string k; std::getline(in, k, ',');) search.only.push_back(std::stoi(k));
        const auto asked = [&](int key) { return std::find(search.only.begin(), search.only.end(), key) != search.only.end(); };
        const wood::ReedPipePerformance p = reedpipe::performance(wanted);
        wood::ReedPipePerformance found = measure::searchReedPipe(p, wood::PipeSet(p.instrument, airAt(p.airC)), search);
        std::erase_if(found.instrument.fingerings, [&](const wood::Fingering& f) { return !asked(f.key); });
        found = measure::settleReedPipe(found, wood::PipeSet(found.instrument, airAt(p.airC)));
        const Values fresh = wood::valuesFrom(found);
        Values w = reedpipe::values(wanted);
        const std::vector<std::string> names = reedpipe::tunedNames();
        for (const std::string& n : names)
        {
            Curve c = std::get<Curve>(*w.find(n));
            std::erase_if(c.points, [&](const NoteValue& x) { return asked(x.note); });
            for (const int key : search.only) c.points.push_back({key, valueAtNote(std::get<Curve>(*fresh.find(n)), key, Scale::Linear)});
            std::sort(c.points.begin(), c.points.end(), [](const NoteValue& a, const NoteValue& b) { return a.note < b.note; });
            w.set(n, c);
        }
        // nothing is stale now: only the reference is computed
        for (const std::string& n : names) w.rememberFingerprint(n, inputsFingerprint(wood::coreType().table, w, n));
        const measure::TuningReport r = measure::tuneAndNormalize(cores(), measure::tuners(), wood::kCoreName, w, false, true);
        CHECK(r.tuned.empty());
        for (const std::string& e : r.errorText) FAIL_CHECK(e);
        std::vector<std::string> lines{"curves"};
        for (const std::string& n : names) lines.front() += " " + n;
        for (const char* each : reedpipe::kNames)
            for (const std::string& l : each == wanted ? reedpipe::linesOf(wanted, w, w.fingerprintOf(names.front())) : readLines("reed_pipe.txt"))
                if (l.rfind(std::string(each) + " ", 0) == 0) lines.push_back(l);
        writeLines(reedpipe::file(), "# 37-7f: the tuned curves of the core reedPipe, written by test_InstrumentMeasureReedPipe.cpp with LUMIVIZ_REED_PIPE_WRITE\n", lines);
        return;
    }
    for (const char* name : reedpipe::kNames)
    {
        if (wanted != "all" && ("," + wanted + ",").find("," + std::string(name) + ",") == std::string::npos) continue;
        Values w = wood::valuesOf(reedpipe::preset(name));
        for (const std::string& n : reedpipe::tunedNames()) w.set(n, Curve{});
        w.set(std::string(wood::kReference), 1.0);
        const auto from = std::chrono::steady_clock::now();
        const measure::TuningReport r = measure::tuneAndNormalize(cores(), measure::tuners(), wood::kCoreName, w, true, true);
        for (const std::string& e : r.errorText) FAIL_CHECK(e);
        std::fprintf(stderr, "%s tuned in %.0f s\n", name, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count());
        // the others stay as they are in the file
        const std::vector<std::string> names = reedpipe::tunedNames();
        std::vector<std::string> old = readLines("reed_pipe.txt"), lines{"curves"};
        for (const std::string& n : names) lines.front() += " " + n;
        for (const char* each : reedpipe::kNames)
        {
            if (std::string(each) == name)
                for (std::string& l : reedpipe::linesOf(name, w, w.fingerprintOf(names.front()))) lines.push_back(std::move(l));
            else
                for (const std::string& l : old)
                    if (l.rfind(std::string(each) + " ", 0) == 0) lines.push_back(l);
        }
        writeLines(reedpipe::file(), "# 37-7f: the tuned curves of the core reedPipe, written by test_InstrumentMeasureReedPipe.cpp with LUMIVIZ_REED_PIPE_WRITE\n", lines);
    }
}

TEST_CASE("InstrumentMeasure 37-7f reedPipe: the curves belong to the presets of today")
{
    const measure::Tuner* tuner = measure::tunerFor(measure::tuners(), wood::kCoreName);
    REQUIRE(tuner != nullptr);
    REQUIRE(reedpipe::tuned().size() == std::size(reedpipe::kNames));
    const std::string first = reedpipe::tunedNames().front();
    for (const char* name : reedpipe::kNames)
    {
        CAPTURE(std::string(name));
        Values w = reedpipe::values(name);
        const Values before = w;
        const std::vector<std::string> wrong = sanitizeValues(wood::coreType().table, w);
        CHECK_MESSAGE(wrong.empty(), (wrong.empty() ? std::string() : wrong.front()));
        CHECK(w == before);
        const reedpipe::Tuned& t = reedpipe::tuned().at(name);
        CHECK_MESSAGE(t.inputs == inputsFingerprint(wood::coreType().table, w, first), "the table changed: LUMIVIZ_REED_PIPE_WRITE");
        // the reference: peak 0.5 at the middle key
        double fresh = 0.0;
        CHECK_FALSE(measure::referenceStale(cores(), wood::kCoreName, w, 2e-3, &fresh));
        CHECK(fresh > 0.0);
        // the goals steer the tuner and nothing else
        for (const ParameterSpec& a : wood::coreType().table.values)
            if (a.group == "Goals")
            {
                CHECK(a.inFingerprint);
                CHECK_FALSE(a.definesSound);
            }
    }
}

TEST_CASE("InstrumentMeasure 37-7f reedPipe: the same search gives the same way, the settling what stands in the file, and the signal stops it")
{
    // four keys of the oboe over the change of the register
    wood::ReedPipePerformance p = reedpipe::performance("oboe");
    const wood::ReedPipePerformance whole = p;
    std::erase_if(p.instrument.fingerings, [](const wood::Fingering& f) { return f.key < 73 || f.key > 76; });
    REQUIRE(p.instrument.fingerings.size() == 4);
    const wood::PipeSet pipes(p.instrument, airAt(p.airC));
    const measure::ReedPipeSearch little{6, 3, 3, 1, 1, 1};
    const Values a = wood::valuesFrom(measure::searchReedPipe(p, pipes, little)), b = wood::valuesFrom(measure::searchReedPipe(p, pipes, little));
    CHECK(a == b);

    const wood::ReedPipePerformance again = measure::settleReedPipe(p, pipes);
    for (const wood::Fingering& f : p.instrument.fingerings)
    {
        CAPTURE(f.key);
        for (const auto curve : {&wood::ReedPipePerformance::correctionPp, &wood::ReedPipePerformance::correctionMf, &wood::ReedPipePerformance::correctionFf})
            CHECK(std::abs(valueAtNote(again.*curve, f.key, Scale::Linear) - valueAtNote(whole.*curve, f.key, Scale::Linear)) < 1.0);
        CHECK(std::abs(valueAtNote(again.dynamicsDb, f.key, Scale::Linear) - valueAtNote(whole.dynamicsDb, f.key, Scale::Linear)) < 0.2);
        for (const auto curve : {&wood::ReedPipePerformance::airFlowPp, &wood::ReedPipePerformance::airFlowMf, &wood::ReedPipePerformance::airFlowFf})
            CHECK(valueAtNote(again.*curve, f.key, Scale::Logarithmic) == doctest::Approx(valueAtNote(whole.*curve, f.key, Scale::Logarithmic)).epsilon(0.02));
        for (std::size_t k = 0; k < again.strengthPerLevel.size(); ++k)
            CHECK(std::abs(valueAtNote(again.strengthPerLevel[k], f.key, Scale::Linear) - valueAtNote(whole.strengthPerLevel[k], f.key, Scale::Linear)) < 0.02);
    }

    Values w = reedpipe::values("oboe");
    const Values before = w;
    std::atomic<bool> signal{false};
    measure::TuningReport report;
    std::thread worker([&] { report = measure::tuneAndNormalize(cores(), measure::tuners(), wood::kCoreName, w, true, true, &signal); });
    std::this_thread::sleep_for(std::chrono::seconds(2));
    signal = true;
    const auto from = std::chrono::steady_clock::now();
    worker.join();
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() < 5.0);
    CHECK(report.cancelled);
    CHECK(w == before);
}

TEST_CASE("InstrumentMeasure 37-7f reedPipe guard: every key plays its register, in tune, at every strength and attack")
{
    struct Way
    {
        std::string name;
        measure::PipePlay play;
        double cent;  ///< greatest deviation of the pitch
    };
    std::vector<Way> ways;
    for (int s = 0; s <= 8; ++s) ways.push_back({"strength " + text(0.125 * s, 3), {0.125 * s, 0.0, false, 0, 1.5}, s % 4 == 0 ? 5.0 : 10.0});
    for (const double s : {0.375, 0.5, 0.75, 1.0}) ways.push_back({"soft " + text(s, 3), {s, 0.0, true, 0, 1.5}, 10.0});
    for (const double s : {0.0, 0.5, 1.0})
        for (const std::uint32_t seed : {11U, 12U}) ways.push_back({"seed " + std::to_string(seed) + " " + text(s, 3), {s, 0.0, false, seed, 1.5}, 60.0});
    for (const Player& p : players())
    {
        std::vector<measure::PipeTone> t(ways.size() * p.keys.size());
        parallelPer(t.size(), [&](std::size_t i) {
            measure::PipePlay play = ways[i % ways.size()].play;
            const int key = p.keys[i / ways.size()].key;
            if (play.seed != 0) play.seed = play.seed * 7919 + static_cast<std::uint32_t>(key);
            t[i] = measure::measurePipeTone(p.performance, *p.pipes, key, play);
        });
        // without randomness every tone; with a seed one in a hundred may leave its register
        int good = 0, seeded = 0, astray = 0;
        double furthest = 0.0;
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const Way& w = ways[i % ways.size()];
            good += t[i].inRegister;
            if (w.play.seed == 0 && t[i].inRegister) furthest = std::max(furthest, std::abs(t[i].cent));
            if (w.play.seed != 0)
            {
                ++seeded, astray += !t[i].inRegister;
                if (!t[i].inRegister) MESSAGE(p.name << " key " << p.keys[i / ways.size()].key << " leaves its register with " << w.name);
            }
            else CHECK_MESSAGE(t[i].inRegister, p.name << " key " << p.keys[i / ways.size()].key << ", " << w.name);
            if (t[i].inRegister) CHECK_MESSAGE(std::abs(t[i].cent) <= w.cent, p.name << " key " << p.keys[i / ways.size()].key << ", " << w.name << ": " << t[i].cent << " cent");
        }
        CHECK(astray * 100 <= seeded);
        // the line `lip` at both ends is a way of playing that may throw a note out of its register, seldom
        std::vector<char> stays(6 * p.keys.size());
        parallelPer(stays.size(), [&](std::size_t i) {
            stays[i] = measure::measurePipeTone(p.performance, *p.pipes, p.keys[i / 6].key, {0.5 * static_cast<double>(i % 3), i % 6 < 3 ? -1.0 : 1.0, false, 0, 1.0}).inRegister;
        });
        const auto bent = std::count(stays.begin(), stays.end(), 1);
        CHECK_MESSAGE(static_cast<double>(bent) >= 0.95 * static_cast<double>(stays.size()), p.name << ": " << bent << " of " << stays.size() << " with the lip at its ends");
        std::fprintf(stderr, "%s: %d of %d in the register, at most %.1f cent off; lip at its ends %d of %d\n", p.name.c_str(), good, static_cast<int>(t.size()), furthest,
                     static_cast<int>(bent), static_cast<int>(stays.size()));
    }
}

TEST_CASE("InstrumentMeasure 37-7f reedPipe: the thresholds of the class against the recordings")
{
    std::vector<Deviation> found;
    std::string report = "# 37-7f: the tuned instruments against the thresholds of 37-1\n\nWritten by test_InstrumentMeasureReedPipe.cpp with LUMIVIZ_37_7F_MEASUREMENT.\n";
    for (const Player& p : players())
        for (Deviation& d : thresholds(p, report)) found.push_back(std::move(d));
    if (const std::string to = env("LUMIVIZ_37_7F_MEASUREMENT"); !to.empty()) writeLines(to, report, {});
    if (!env("LUMIVIZ_REED_PIPE_KNOWN_WRITE").empty())
    {
        std::vector<std::string> lines;
        for (const Deviation& d : found) lines.push_back(d.what + " = " + text(d.beyond));
        writeLines(testpaths::folder() / "werte" / "reed_pipe_known.txt",
                   "# 37-7f: what does not hold the thresholds of 37-1 (partials: dB beside the goal, centroid: multiples of its tolerance, the others: beyond the threshold)\n"
                   "# written by test_InstrumentMeasureReedPipe.cpp with LUMIVIZ_REED_PIPE_KNOWN_WRITE=1\n",
                   lines);
        return;
    }
    std::map<std::string, double> known;
    for (const std::string& l : readLines("reed_pipe_known.txt"))
        if (const auto at = l.rfind(" = "); at != std::string::npos) known[l.substr(0, at)] = std::stod(l.substr(at + 3));
    for (const Deviation& d : found)
    {
        const auto k = known.find(d.what);
        CHECK_MESSAGE(k != known.end(), "new: " << d.what << " " << d.beyond);
        if (k == known.end()) continue;
        CHECK_MESSAGE(std::abs(d.beyond) < std::abs(k->second) + 0.3, "grew: " << d.what << " " << k->second << " to " << d.beyond);
        known.erase(k);
    }
    for (const auto& [what, value] : known) CHECK_MESSAGE(false, "holds now: " << what << " (" << value << ")");
}

TEST_CASE("InstrumentMeasure 37-7f reedPipe: strength per level, release and reference as the app plays them")
{
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        const wood::ReedPipeCore core(p.performance);
        struct Job
        {
            int key, level;
        };
        std::vector<Job> jobs;
        for (std::size_t k = 0; k < p.keys.size(); k += 5)
            for (const int level : {0, -4, -8, -20}) jobs.push_back({p.keys[k].key, level});
        std::vector<double> loud(jobs.size()), rest(jobs.size());
        parallelPer(jobs.size(), [&](std::size_t i) {
            const int key = jobs[i].key;
            ToneJob j = singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), jobs[i].level, 48000, 48000, 48000);
            const Frames tail = core.tail(j, 480000);
            j.frames += tail;
            std::vector<float> tone, stereo;
            core.compute(j, tone);
            for (std::size_t n = 28800; n < 48000; ++n) stereo.push_back(tone[n]), stereo.push_back(0.0f);
            lumi::audio::LoudnessMeasurement l(48000);
            l.feed(stereo.data(), stereo.size() / 2);
            loud[i] = l.result().momentaryMaxLufs;
            double e = 0.0, held = 0.0;
            for (std::size_t n = tone.size() - 48; n < tone.size(); ++n) e += static_cast<double>(tone[n]) * tone[n] / 48.0;
            for (std::size_t n = 38400; n < 48000; ++n) held += static_cast<double>(tone[n]) * tone[n] / 9600.0;
            rest[i] = 10.0 * std::log10((e + 1e-30) / (held + 1e-30));
        });
        for (std::size_t i = 0; i < jobs.size(); ++i)
        {
            CAPTURE(jobs[i].key);
            CAPTURE(jobs[i].level);
            CHECK(std::abs(loud[i] - loud[i - i % 4] - jobs[i].level) < 0.5);
            CHECK(rest[i] < -45.0);
        }
    }
}

TEST_CASE("InstrumentMeasure 37-7g reedPipe: every key sounds alike at 44.1, 48 and 96 kHz, without mirrored partials")
{
    constexpr int kRates[3] = {48000, 44100, 96000};
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        const wood::ReedPipeCore core(p.performance);
        struct Spectrum
        {
            std::vector<double> partials;  ///< dB, up to 16 kHz
            std::vector<double> folded;    ///< dB where a partial above half of 44.1 or 48 kHz would fold to: at the rate itself, then at 96 kHz
        };
        std::vector<Spectrum> s(3 * p.keys.size());
        parallelPer(s.size(), [&](std::size_t i) {
            const int key = p.keys[i / 3].key, rate = kRates[i % 3];
            const double hz = 440.0 * std::exp2((key - 69) / 12.0);
            std::vector<float> tone;
            core.compute(singleNote(key, hz, 0, rate, rate, rate), tone);
            // Blackman-Harris over 0.4 s: side lobes under -92 dB
            const auto n = static_cast<std::size_t>(0.4 * rate), from = tone.size() - n;
            std::vector<double> x(n);
            double power = 0.0;
            for (std::size_t k = 0; k < n; ++k)
            {
                const double at = 2.0 * 3.14159265358979323846 * static_cast<double>(k) / static_cast<double>(n);
                x[k] = tone[from + k] * (0.35875 - 0.48829 * std::cos(at) + 0.14128 * std::cos(2 * at) - 0.01168 * std::cos(3 * at));
                power += static_cast<double>(tone[from + k]) * tone[from + k] / static_cast<double>(n);
            }
            const auto level = [&](double f) {
                const double w = 2.0 * std::cos(2.0 * 3.14159265358979323846 * f / rate);
                double a = 0.0, b = 0.0;
                for (const double v : x)
                {
                    const double c = v + w * a - b;
                    b = a, a = c;
                }
                const double amplitude = 2.0 * std::sqrt(std::max(0.0, a * a + b * b - w * a * b)) / (0.35875 * static_cast<double>(n));
                return 10.0 * std::log10(0.5 * amplitude * amplitude / power + 1e-20);
            };
            for (int h = 1; h * hz < 16000.0; ++h) s[i].partials.push_back(level(h * hz));
            for (const int fold : {48000, 44100})
            {
                if (rate != fold && rate != 96000) continue;
                for (int h = static_cast<int>(0.5 * fold / hz) + 1; h * hz < 0.5 * fold + 8000.0; ++h)
                {
                    const double folded = fold - h * hz, beside = std::abs(folded / hz - std::round(folded / hz)) * hz;
                    if (beside > 25.0) s[i].folded.push_back(level(folded));
                }
            }
        });
        double furthest = 0.0, mirrored = -200.0;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
        {
            // what stands there at 96 kHz too belongs to the tone
            const std::vector<double>&at48 = s[3 * k].folded, &at44 = s[3 * k + 1].folded, &at96 = s[3 * k + 2].folded;
            REQUIRE(at96.size() == at48.size() + at44.size());
            for (std::size_t j = 0; j < at96.size(); ++j)
                if (const double x = j < at48.size() ? at48[j] : at44[j - at48.size()]; x > at96[j] + 3.0) mirrored = std::max(mirrored, x);
        }
        for (std::size_t i = 0; i < s.size(); ++i)
        {
            const std::vector<double>& at48 = s[i - i % 3].partials;
            REQUIRE(at48.size() == s[i].partials.size());
            for (std::size_t h = 0; h < at48.size(); ++h)
                if (at48[h] > -60.0) furthest = std::max(furthest, std::abs(s[i].partials[h] - at48[h]));
        }
        std::fprintf(stderr, "%s: partials to 16 kHz differ by at most %.3f dB between the rates, mirrored at most %.0f dB\n", p.name.c_str(), furthest, mirrored);
        CHECK(furthest < 0.2);
        CHECK(mirrored < -60.0);
    }
}

TEST_CASE("InstrumentMeasure 37-7f reedPipe: fingerprints of the core")
{
    // three notes per instrument with lanes and seed; the sum over the bits of the tone and its level per 100 ms
    std::vector<std::string> lines;
    for (const Player& p : players())
    {
        const wood::ReedPipeCore core(p.performance);
        for (const int part : {0, 1, 2})
        {
            const int key = p.keys[p.keys.size() * static_cast<std::size_t>(2 * part + 1) / 6].key;
            ToneJob j = singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), -4 * part, 28800, 38400, 48000);
            if (part == 0) j.lanes.push_back({std::string(wood::kLaneSoft), {{0, 1.0}}});
            if (part == 1) j.lanes.push_back({std::string(lane::kExpression), {{0, 0.7}, {24000, 1.0}}}), j.lanes.push_back({std::string(wood::kLaneLip), {{0, 0.0}, {24000, 0.5}}});
            if (part == 2) j.seed = 11, j.lanes.push_back({std::string(lane::kVibrato), {{0, 0.0}, {24000, 20.0}}});
            std::vector<float> tone;
            core.compute(j, tone);
            std::uint64_t h = 1469598103934665603ULL;
            std::string levels;
            double square = 0.0;
            for (std::size_t i = 0; i < tone.size(); ++i)
            {
                std::uint32_t bits = 0;
                std::memcpy(&bits, &tone[i], sizeof bits);
                h = (h ^ bits) * 1099511628211ULL;
                square += static_cast<double>(tone[i]) * tone[i];
                if (i % 4800 != 4799) continue;
                levels += " " + text(10.0 * std::log10(square / 4800.0 + 1e-20), 3);
                square = 0.0;
            }
            char head[96];
            std::snprintf(head, sizeof head, "%s %d %016llx", p.name.c_str(), key, static_cast<unsigned long long>(h));
            lines.push_back(head + levels);
        }
    }
    if (!env("LUMIVIZ_REED_PIPE_FINGERPRINT_WRITE").empty())
    {
        writeLines(testpaths::folder() / "werte" / "reed_pipe_core.txt",
                   "# 37-7f: the core reedPipe - instrument, key, sum over the bits of the tone, level per 100 ms in dB\n"
                   "# written by test_InstrumentMeasureReedPipe.cpp with LUMIVIZ_REED_PIPE_FINGERPRINT_WRITE=1\n",
                   lines);
        return;
    }
    const std::vector<std::string> expected = readLines("reed_pipe_core.txt");
    CHECK(expected.size() == lines.size());
    for (const std::string& l : lines) CHECK_MESSAGE(std::find(expected.begin(), expected.end(), l) != expected.end(), l);
}

TEST_CASE("InstrumentMeasure 37-8a reedPipe guard: the second of two bound notes sounds in its register")
{
    for (const Player& p : players())
    {
        struct Pair
        {
            int first, second;
            double strength;
        };
        std::vector<Pair> pairs;
        for (const wood::Fingering& f : p.keys)
            if (f.key % 2 == 0)
                for (const int d : {-12, -7, -5, -2, -1, 1, 2, 5, 7, 12})
                    if (p.pipes->at(f.key + d) != nullptr)
                        for (const double s : {0.0, 0.5, 1.0}) pairs.push_back({f.key, f.key + d, s});
        for (const bool tongued : {false, true})
        {
            std::vector<measure::PipeSlur> r(pairs.size());
            parallelPer(r.size(), [&](std::size_t i) {
                r[i] = measure::measurePipeSlur(p.performance, *p.pipes, pairs[i].first, pairs[i].second, {pairs[i].strength, 0.0, false, 0, 0.4}, tongued);
            });
            int good = 0;
            std::string missed;
            for (std::size_t i = 0; i < r.size(); ++i)
            {
                good += r[i].second.inRegister;
                if (!r[i].second.inRegister) missed += " " + std::to_string(pairs[i].first) + ">" + std::to_string(pairs[i].second) + "@" + text(pairs[i].strength, 1);
            }
            std::fprintf(stderr, "%s %s: %d of %d;%s\n", p.name.c_str(), tongued ? "soft tongue" : "legato", good, static_cast<int>(r.size()), missed.c_str());
            CHECK_MESSAGE(100 * good >= 98 * static_cast<int>(r.size()), p.name << (tongued ? " soft tongue:" : " legato:") << missed);
        }
    }
}

namespace
{

/// How much of `x` lies on the partials of `hz`, and without every second or every third of them (what a jump to the next register would lose).
struct OnPartials
{
    double share = 0.0, own = 0.0;
};
/// Frames of four periods, so that a sound that swings stays on them; `voice`: the components half way between belong to it.
OnPartials onPartials(const std::vector<float>& x, double hz, bool voice)
{
    constexpr double kTurn = 6.283185307179586;
    const std::size_t from = 14400, to = 40800, n = std::min(to - from, static_cast<std::size_t>(4.0 * 48000.0 / hz + 0.5));
    double energy = 0.0;
    for (std::size_t i = from; i < to; ++i) energy += static_cast<double>(x[i]) * x[i];
    energy /= static_cast<double>(to - from);
    const auto power = [&](double f) {
        double sum = 0.0;
        int frames = 0;
        for (std::size_t start = from; start + n <= to; start += n / 2, ++frames)
        {
            double re = 0.0, im = 0.0, c = 1.0, s = 0.0;
            const double cs = std::cos(kTurn * f / 48000.0), sn = std::sin(kTurn * f / 48000.0);
            for (std::size_t i = 0; i < n; ++i)
            {
                const double v = x[start + i] * (0.5 - 0.5 * std::cos(kTurn * static_cast<double>(i) / static_cast<double>(n)));
                re += v * c, im += v * s;
                const double next = c * cs - s * sn;
                s = s * cs + c * sn, c = next;
            }
            sum += 8.0 * (re * re + im * im) / (static_cast<double>(n) * static_cast<double>(n));
        }
        return sum / frames;
    };
    double all = 0.0, odd = 0.0, third = 0.0, between = 0.0;
    for (int h = 1; h <= 24 && h * hz < 16000.0; ++h)
    {
        const double p = power(h * hz);
        all += p, odd += h % 2 != 0 ? p : 0.0, third += h % 3 != 0 ? p : 0.0;
        if (voice && h <= 9) between += power((h - 0.5) * hz);
    }
    return {(all + between) / (energy + 1e-30), std::min(odd, third) / (energy + 1e-30)};
}

}  // namespace

TEST_CASE("InstrumentMeasure 37-8c reedPipe guard: staccato, slap, flutter tongue, growl and subtone stay in the register")
{
    struct Way
    {
        const char* name;
        bool ChainNote::* on;
        int least;  // percent of the notes of an instrument
    };
    const Way ways[] = {{"slap", &ChainNote::slap, 98}, {"flutter", &ChainNote::flutter, 98}, {"growl", &ChainNote::growl, 90}, {"subtone", &ChainNote::subtone, 90}};
    constexpr int kLevels[] = {-30, -10, 0};
    for (const Player& p : players())
    {
        const wood::ReedPipeCore core(p.performance);
        std::vector<int> keys;
        for (const wood::Fingering& f : p.keys) if (f.key % 2 == 0) keys.push_back(f.key);
        std::vector<std::array<char, std::size(ways) + 1>> good(3 * keys.size());
        parallelPer(good.size(), [&](std::size_t i) {
            const int key = keys[i / 3];
            const double hz = 440.0 * std::exp2((key - 69) / 12.0);
            ToneJob j = singleNote(key, hz, kLevels[i % 3], 43200, 43200, 48000);
            std::vector<float> tone;
            core.compute(j, tone);
            const std::vector<float> held = tone;
            const OnPartials plain = onPartials(tone, hz, false);
            for (std::size_t w = 0; w < std::size(ways); ++w)
            {
                ToneJob k = j;
                k.notes.front().*ways[w].on = true;
                core.compute(k, tone);
                const OnPartials o = onPartials(tone, hz, ways[w].on == &ChainNote::growl);
                good[i][w] = o.share > 0.6 && o.own > 0.06 * plain.own;
            }
            // staccato: the note as it is, until the tongue ends it
            j.notes.front().staccato = true;
            core.compute(j, tone);
            double left = 0.0, before = 1e-30;
            for (std::size_t n = 24000; n < 26400; ++n) left += static_cast<double>(tone[n]) * tone[n], before += static_cast<double>(held[n]) * held[n];
            // the sound outside is a convolution over the whole note: up to there the same but for the rounding of its FFT
            float most = 0.0f, off = 0.0f;
            for (std::size_t n = 0; n < 9000; ++n) most = std::max(most, std::abs(held[n])), off = std::max(off, std::abs(tone[n] - held[n]));
            if (off > 0.0f) std::fprintf(stderr, "%s staccato %d@%d: %.1e of the peak beside the held note\n", p.name.c_str(), key, kLevels[i % 3], static_cast<double>(off / most));
            good[i].back() = off < 1e-6f * most && left < 1e-3 * before;
        });
        for (std::size_t w = 0; w <= std::size(ways); ++w)
        {
            int count = 0;
            std::string missed;
            for (std::size_t i = 0; i < good.size(); ++i)
                if (good[i][w] != 0) ++count;
                else missed += " " + std::to_string(keys[i / 3]) + "@" + std::to_string(kLevels[i % 3]);
            const std::string name = w < std::size(ways) ? ways[w].name : "staccato";
            const int least = w < std::size(ways) ? ways[w].least : 100;
            std::fprintf(stderr, "%s %s: %d of %d;%s\n", p.name.c_str(), name.c_str(), count, static_cast<int>(good.size()), missed.c_str());
            CHECK_MESSAGE(100 * count >= least * static_cast<int>(good.size()), p.name << " " << name << ":" << missed);
        }
    }
}

TEST_CASE("InstrumentMeasure 37-8d reedPipe guard: the air flow of every key against the core, and within what players blow")
{
    // the greatest flow after Bouhuys 1964 (table in Cugell 1986 p. 20); the saxophones are not in it
    const std::map<std::string, double> most{{"bassoon", 0.70}, {"oboe", 0.15}, {"clarinet", 0.96}};
    // on a real instrument the flow grows with the dynamics (Fuks 1998); here it is less at ff than at pp on so many keys at most
    const std::map<std::string, int> falling{{"clarinet", 19}, {"alto_saxophone", 6}};
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        std::vector<double> flow(p.keys.size() * 5);
        parallelPer(flow.size(), [&](std::size_t i) {
            flow[i] = measure::measureAirFlow(p.performance, *p.pipes, p.keys[i / 5].key, {0.25 * static_cast<double>(i % 5), 0.0, false, 0, 1.0});
        });
        int less = 0;
        double between = 0.0, low = 0.0, middle = 0.0;
        int lows = 0, middles = 0;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
        {
            const int key = p.keys[k].key;
            CAPTURE(key);
            for (std::size_t s = 0; s < 5; ++s)
            {
                const double law = wood::airFlowAt(p.performance, key, 0.25 * static_cast<double>(s));
                if (s % 2 == 0) CHECK(law == doctest::Approx(flow[5 * k + s]).epsilon(0.01));
                else between += std::abs(std::log(law / flow[5 * k + s])) / (2.0 * static_cast<double>(p.keys.size()));
                if (const auto m = most.find(p.name); m != most.end()) CHECK(flow[5 * k + s] < m->second);
            }
            if (flow[5 * k + 4] < flow[5 * k]) ++less;
            if (key <= 40) low += flow[5 * k + 2], ++lows;
            else if (key >= 53) middle += flow[5 * k + 2], ++middles;
        }
        CHECK(between < 0.06);
        const auto known = falling.find(p.name);
        CHECK(less <= (known == falling.end() ? 0 : known->second));
        std::fprintf(stderr, "%s air flow: %d keys with less at ff than at pp, off between the strengths %.1f %%\n", p.name.c_str(), less, 100.0 * between);
        if (p.name == "bassoon")
        {
            // Grothe 2014 Fig. 5.12 b (artificial mouth, all dynamics): about 0.2 l/s from Bb1 to E2, 0.03 to 0.15 l/s from F3 on
            CHECK(low / lows == doctest::Approx(0.2).epsilon(0.35));
            CHECK(middle / middles > 0.03);
            CHECK(middle / middles < 0.15);
        }
    }
}

TEST_CASE("InstrumentMeasure 37-8b reedPipe guard: after a slide and after a trill the note sounds in its register")
{
    const std::map<std::string, int> least{{"clarinet", 97}, {"soprano_saxophone", 95}, {"alto_saxophone", 90}, {"tenor_saxophone", 85}, {"oboe", 95}, {"bassoon", 80}};
    for (const Player& p : players())
    {
        const wood::ReedPipeCore core(p.performance);
        const auto keyHz = [](int key) { return 440.0 * std::exp2((key - 69) / 12.0); };
        struct Case
        {
            ToneJob job;
            int last;
            std::string name;
        };
        std::vector<Case> cases;
        constexpr Frames kHalf = 24000;
        for (const wood::Fingering& f : p.keys)
            if (f.key % 2 == 0)
                for (const int level : {-30, -10, 0})
                {
                    const std::string where = " " + std::to_string(f.key) + "@" + std::to_string(level);
                    for (const int d : {-7, 7})
                        if (p.pipes->at(f.key + d) != nullptr)
                        {
                            ToneJob j = singleNote(f.key, keyHz(f.key), level, kHalf + kHalf / 2, 2 * kHalf + kHalf / 2, 48000);
                            ChainNote n = j.notes.front();
                            n.start = n.end, n.end = j.frames, n.note = f.key + d, n.hz = keyHz(n.note), n.slur = Slur::Slide;
                            j.notes.push_back(n);
                            cases.push_back({std::move(j), f.key + d, " slide" + where + (d > 0 ? "+" : "") + std::to_string(d)});
                        }
                    for (const int d : {1, 2})
                        if (p.pipes->at(f.key + d) != nullptr)
                        {
                            ToneJob j = singleNote(f.key, keyHz(f.key), level, 2 * kHalf + kHalf / 2, 2 * kHalf + kHalf / 2, 48000);
                            j.notes.front().trill = {d, 6.0, 0.1};
                            cases.push_back({std::move(j), f.key, " trill" + where + "+" + std::to_string(d)});
                        }
                }
        std::vector<char> good(cases.size());
        parallelPer(cases.size(), [&](std::size_t i) {
            std::vector<float> tone;
            core.compute(cases[i].job, tone);
            const std::size_t n = std::min<std::size_t>(tone.size(), cases[i].last < 45 ? 7200 : 4800);
            const std::vector<double> end(tone.end() - static_cast<std::ptrdiff_t>(n), tone.end());
            const double hz = keyHz(cases[i].last);
            for (const double x : measure::pitch(end, 48000, 0.45 * hz, 3.2 * hz, 2.0 / hz, 0.005, 0.25).hz) good[i] = x > 0.0 && std::abs(1200.0 * std::log2(x / hz)) < 60.0;
        });
        int all = 0;
        std::string missed;
        for (std::size_t i = 0; i < cases.size(); ++i)
            if (good[i] != 0) ++all;
            else missed += cases[i].name;
        std::fprintf(stderr, "%s gestures: %d of %d;%s\n", p.name.c_str(), all, static_cast<int>(cases.size()), missed.c_str());
        CHECK_MESSAGE(100 * all >= least.at(p.name) * static_cast<int>(cases.size()), p.name << ":" << missed);
    }
}


