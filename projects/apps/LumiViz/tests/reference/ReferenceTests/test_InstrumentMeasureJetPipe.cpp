/**
 ****************************************************************************************
 * @file   test_InstrumentMeasureJetPipe.cpp
 * @brief  Stage 38-7e: the tuner of the core `jetPipe`, its curves in `werte/jet_pipe.txt`, every key in its register, the thresholds of 38-1;
 *         docs/modellierung/luftstrahl-rohr/2027-01-01_S331_kern_jetpipe.md
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 *
 * @details
 * - `LUMIVIZ_JET_PIPE_WRITE=<preset>,…` or `all` tunes and writes `werte/jet_pipe.txt` (5 to 10 minutes per flute); with
 *   `LUMIVIZ_JET_PIPE_SETTLE=1` the ways of the file stay and only pitch, strength and release are measured anew (seconds). Then the two below.
 * - `LUMIVIZ_JET_PIPE_KNOWN_WRITE=1` writes `werte/jet_pipe_known.txt`: what does not hold a threshold, with its value. A new
 *   deviation is an error, so are one that grew and one that is gone.
 * - `LUMIVIZ_JET_PIPE_FINGERPRINT_WRITE=1` writes `werte/jet_pipe_core.txt`.
 * - `LUMIVIZ_38_7E_MEASUREMENT=<file.md>` writes the figures of all instruments.
 * - `LUMIVIZ_38_7E_TONES=<file>` writes every held tone in the form that `proben/2027-01-01_S330_tu_vergleich.py` reads.
 * - `LUMIVIZ_JET_PIPE_ONLY=<preset>` keeps the measurements to one instrument (the known deviations of the others are then missing).
 * - `LUMIVIZ_JET_PIPE_LIP=<reach>,<aim>;…` measures what the line *lip* does at its ends with these values of `lipReach` and `lipAim`.
 * - `LUMIVIZ_RECORDER=<file>` plays the treble recorder CL 417, whose dimensions stay out of the repository (FL4-1 a, FL32 a).
 * - `LUMIVIZ_JET_PIPE_TIME=1` measures the compute time of the core.
 ****************************************************************************************
 */

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/BuildingBlocks.hpp"
#include "InstrumentMeasure/JetPipeTuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/woodwind/AirJet.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"
#include "JetPipeTuned.hpp"
#include "PipeGuard.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;
namespace jet = lumi::core_models::woodwind::jet;
namespace measure = lumi::measure;
using namespace pipeguard;

namespace
{

/// An instrument with its tubes, built once.
struct Player
{
    std::string name;
    wood::JetPipePerformance performance;
    std::unique_ptr<wood::FlutePipes> pipes;
    std::vector<wood::Fingering> keys;
};

const std::vector<Player>& players()
{
    static const std::vector<Player> all = [] {
        std::vector<Player> v;
        const std::string only = env("LUMIVIZ_JET_PIPE_ONLY");
        for (const char* name : jetpipe::kNames)
        {
            if (!only.empty() && only != name) continue;
            Player p{name, jetpipe::performance(name), nullptr, {}};
            p.pipes = std::make_unique<wood::FlutePipes>(wood::pipesOf(p.performance));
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
            t[i] = measure::measureJetTone(p.performance, *p.pipes, p.keys[i / kStrengths].key, {0.25 * static_cast<double>(i % kStrengths), 0.0, 0, measure::kJetSteadyS});
        });
    }
    return t;
}

/// The thresholds of the class (FL10 a to FL13 a, 38-1); `report` gets the figures as Markdown.
std::vector<Deviation> thresholds(const Player& p, std::string& report)
{
    std::vector<Deviation> d;
    const std::vector<measure::PipeTone>& t = held(p);
    const bool rank = p.performance.rank;
    const double tolerance = p.performance.goal.timbreTolerance;
    const auto within = [&](const std::string& what, double value, double low, double high) {
        if (value < low) d.push_back({p.name + " " + what, value - low});
        if (value > high) d.push_back({p.name + " " + what, value - high});
    };
    report += "\n### " + p.name + "\n\n| strength | slope LU/octave | range | largest step | mean step | within 150 ms |\n|---|---|---|---|---|---|\n";
    for (std::size_t s = 0; s < kStrengths; ++s)
    {
        std::vector<std::pair<int, double>> at;
        double quick = 0.0, silent = 0.0;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
        {
            const measure::PipeTone& x = t[k * kStrengths + s];
            if (!x.inRegister) continue;
            at.emplace_back(p.keys[k].key, x.loudnessDb);
            quick += x.onsetMs >= 0.0 && x.onsetMs <= 150.0;
            silent += x.leadMs < 0.0 || x.leadMs > 30.0;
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
        within("slope" + at2, o.slope, rank ? -3.0 : 5.0, rank ? 3.0 : 8.0);
        within("attack" + at2, quick, 85.0, 100.0);
        // FL45 a: the attack is counted from -30 dB, so what is silent before it counts on its own
        within("silence" + at2, 100.0 * silent / static_cast<double>(p.keys.size()), 0.0, 15.0);
    }
    if (!rank)
    {
        std::vector<double> dynamics;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
            if (t[k * kStrengths].inRegister && t[k * kStrengths + 4].inRegister) dynamics.push_back(t[k * kStrengths + 4].loudnessDb - t[k * kStrengths].loudnessDb);
        within("dynamics", median(dynamics), 10.0, 16.0);
        report += "\nDynamics pp to ff, median: " + text(median(dynamics)) + " LU\n";
    }
    if (p.performance.goal.timbre.empty()) return d;
    report += "\n| register | strength | H1 | H2 | H3 | H4 | H5 | H6 | H7 | H8 | centroid | outside |\n|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const wood::JetPipeGoal::Timbre& g : p.performance.goal.timbre)
    {
        const auto s = static_cast<std::size_t>(std::lround(4.0 * g.strength));
        std::array<std::vector<double>, 8> partials;
        std::vector<double> centroid;
        for (std::size_t k = 0; k < p.keys.size(); ++k)
            if (const measure::PipeTone& x = t[k * kStrengths + s]; std::min(p.keys[k].resonance, 3) == g.resonance && x.inRegister)
            {
                for (std::size_t h = 0; h < 8; ++h) partials[h].push_back(std::max(x.partialDb[h], -60.0));
                centroid.push_back(x.centroid);
            }
        std::vector<Deviation> outside;
        const std::string group = p.name + " timbre " + std::to_string(g.resonance) + " " + kStrengthNames[s] + " ";
        report += "| " + std::to_string(g.resonance) + " | " + kStrengthNames[s];
        for (std::size_t h = 0; h < 8; ++h)
        {
            const double off = median(partials[h]) - std::max(g.partialDb[h], -60.0), limit = (h < 4 ? 3.0 : 5.0) * tolerance;
            report += " | " + text(median(partials[h]), 0) + " (" + (off < 0.0 ? "" : "+") + text(off) + ")";
            if (std::abs(off) > limit) outside.push_back({group + "H" + std::to_string(h + 1), off});
        }
        const double ratio = std::log(median(centroid) / g.centroid) / std::log(tolerance > 1.0 ? 1.5 : 1.22);
        if (std::abs(ratio) > 1.0) outside.push_back({group + "centroid", ratio});
        report += " | " + text(median(centroid), 2) + " (" + text(g.centroid, 2) + ") | " + std::to_string(outside.size()) + " |\n";
        if (outside.size() > 1) d.insert(d.end(), outside.begin(), outside.end());  // one may lie outside
    }
    return d;
}

}  // namespace

TEST_CASE("InstrumentMeasure 38-7e jetPipe: write the tuned curves")
{
    const std::string wanted = env("LUMIVIZ_JET_PIPE_WRITE");
    if (wanted.empty())
    {
        MESSAGE("LUMIVIZ_JET_PIPE_WRITE=<preset>,… or all tunes and writes werte/jet_pipe.txt (5 to 10 minutes per flute); with "
                "LUMIVIZ_JET_PIPE_SETTLE=1 only pitch, strength and release of the ways in the file");
        return;
    }
    for (const char* name : jetpipe::kNames)
    {
        if (wanted != "all" && ("," + wanted + ",").find("," + std::string(name) + ",") == std::string::npos) continue;
        Values w = jet::valuesOf(jetpipe::preset(name));
        for (const std::string& n : jetpipe::tunedNames()) w.set(n, Curve{});
        w.set(std::string(jet::kReference), 1.0);
        const auto from = std::chrono::steady_clock::now();
        const bool settle = !env("LUMIVIZ_JET_PIPE_SETTLE").empty();
        if (settle)
        {
            const wood::JetPipePerformance p = jetpipe::performance(name);
            const Values fresh = jet::valuesFrom(measure::settleJetPipe(p, wood::pipesOf(p)));
            for (const std::string& n : jetpipe::tunedNames()) w.set(n, std::get<Curve>(*fresh.find(n)));
            // nothing is stale now: only the reference is computed
            for (const std::string& n : jetpipe::tunedNames()) w.rememberFingerprint(n, inputsFingerprint(jet::coreType().table, w, n));
        }
        const measure::TuningReport r = measure::tuneAndNormalize(cores(), measure::tuners(), jet::kCoreName, w, !settle, true);
        if (settle) CHECK(r.tuned.empty());
        for (const std::string& e : r.errorText) FAIL_CHECK(e);
        std::fprintf(stderr, "%s tuned in %.0f s\n", name, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count());
        // the others stay as they are in the file
        const std::vector<std::string> names = jetpipe::tunedNames();
        std::vector<std::string> old = readLines("jet_pipe.txt"), lines{"curves"};
        for (const std::string& n : names) lines.front() += " " + n;
        for (const char* each : jetpipe::kNames)
        {
            if (std::string(each) == name)
                for (std::string& l : jetpipe::linesOf(name, w, w.fingerprintOf(names.front()))) lines.push_back(std::move(l));
            else
                for (const std::string& l : old)
                    if (l.rfind(std::string(each) + " ", 0) == 0) lines.push_back(l);
        }
        writeLines(jetpipe::file(), "# 38-7e: the tuned curves of the core jetPipe, written by test_InstrumentMeasureJetPipe.cpp with LUMIVIZ_JET_PIPE_WRITE\n", lines);
    }
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe: the curves belong to the presets of today")
{
    const measure::Tuner* tuner = measure::tunerFor(measure::tuners(), jet::kCoreName);
    REQUIRE(tuner != nullptr);
    REQUIRE(jetpipe::tuned().size() == std::size(jetpipe::kNames));
    const std::string first = jetpipe::tunedNames().front();
    for (const char* name : jetpipe::kNames)
    {
        CAPTURE(std::string(name));
        Values w = jetpipe::values(name);
        const Values before = w;
        const std::vector<std::string> wrong = sanitizeValues(jet::coreType().table, w);
        CHECK_MESSAGE(wrong.empty(), (wrong.empty() ? std::string() : wrong.front()));
        CHECK(w == before);
        const jetpipe::Tuned& t = jetpipe::tuned().at(name);
        CHECK_MESSAGE(t.inputs == inputsFingerprint(jet::coreType().table, w, first), "the table changed: LUMIVIZ_JET_PIPE_WRITE");
        // the reference: peak 0.5 at the middle key
        double fresh = 0.0;
        CHECK_FALSE(measure::referenceStale(cores(), jet::kCoreName, w, 2e-3, &fresh));
        CHECK(fresh > 0.0);
        // the goals steer the tuner and nothing else
        for (const ParameterSpec& a : jet::coreType().table.values)
            if (a.group == "Goals")
            {
                CHECK(a.inFingerprint);
                CHECK_FALSE(a.definesSound);
            }
    }
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe: the same search gives the same way, the settling what stands in the file, and the signal stops it")
{
    // four keys of the flute over the change of the register
    wood::JetPipePerformance p = jetpipe::performance("flute");
    const wood::JetPipePerformance whole = p;
    std::erase_if(p.instrument.fingerings, [](const wood::Fingering& f) { return f.key < 74 || f.key > 77; });
    REQUIRE(p.instrument.fingerings.size() == 4);
    const wood::FlutePipes pipes = wood::pipesOf(p);
    const measure::JetPipeSearch little{6, 3, 3, 1, 1, 1};
    const Values a = jet::valuesFrom(measure::searchJetPipe(p, pipes, little)), b = jet::valuesFrom(measure::searchJetPipe(p, pipes, little));
    CHECK(a == b);

    const wood::JetPipePerformance again = measure::settleJetPipe(p, pipes);
    for (const wood::Fingering& f : p.instrument.fingerings)
    {
        CAPTURE(f.key);
        for (const auto curve : {&wood::JetPipePerformance::correctionPp, &wood::JetPipePerformance::correctionMf, &wood::JetPipePerformance::correctionFf})
            CHECK(std::abs(valueAtNote(again.*curve, f.key, Scale::Linear) - valueAtNote(whole.*curve, f.key, Scale::Linear)) < 1.0);
        CHECK(std::abs(valueAtNote(again.dynamicsDb, f.key, Scale::Linear) - valueAtNote(whole.dynamicsDb, f.key, Scale::Linear)) < 0.2);
        for (std::size_t k = 0; k < again.strengthPerLevel.size(); ++k)
            CHECK(std::abs(valueAtNote(again.strengthPerLevel[k], f.key, Scale::Linear) - valueAtNote(whole.strengthPerLevel[k], f.key, Scale::Linear)) < 0.02);
    }

    Values w = jetpipe::values("flute");
    const Values before = w;
    std::atomic<bool> signal{false};
    measure::TuningReport report;
    std::thread worker([&] { report = measure::tuneAndNormalize(cores(), measure::tuners(), jet::kCoreName, w, true, true, &signal); });
    std::this_thread::sleep_for(std::chrono::seconds(2));
    signal = true;
    const auto from = std::chrono::steady_clock::now();
    worker.join();
    CHECK(std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() < 5.0);
    CHECK(report.cancelled);
    CHECK(w == before);
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe guard: every key plays its register, in tune, at every strength")
{
    struct Way
    {
        std::string name;
        measure::JetPlay play;
        double cent;  ///< greatest deviation of the pitch
    };
    std::vector<Way> ways;
    for (int s = 0; s <= 8; ++s) ways.push_back({"strength " + text(0.125 * s, 3), {0.125 * s, 0.0, 0, measure::kJetSteadyS}, s % 4 == 0 ? 5.0 : 15.0});
    for (const double s : {0.0, 0.5, 1.0})
        for (std::uint32_t seed = 101; seed <= 104; ++seed) ways.push_back({"seed " + std::to_string(seed) + " " + text(s, 3), {s, 0.0, seed, measure::kJetSteadyS}, 60.0});
    for (const Player& p : players())
    {
        std::vector<measure::PipeTone> t(ways.size() * p.keys.size());
        parallelPer(t.size(), [&](std::size_t i) {
            measure::JetPlay play = ways[i % ways.size()].play;
            const int key = p.keys[i / ways.size()].key;
            if (play.seed != 0) play.seed = play.seed * 7919 + static_cast<std::uint32_t>(key);
            t[i] = measure::measureJetTone(p.performance, *p.pipes, key, play);
        });
        // seeds that the tuner does not know. Without randomness every tone; with a seed one in a hundred may leave its register or lie far beside its pitch
        int good = 0, seeded = 0, astray = 0;
        double furthest = 0.0;
        for (std::size_t i = 0; i < t.size(); ++i)
        {
            const Way& w = ways[i % ways.size()];
            const bool there = t[i].inRegister && (w.play.seed == 0 || std::abs(t[i].cent) <= w.cent);
            good += there;
            if (w.play.seed == 0 && t[i].inRegister) furthest = std::max(furthest, std::abs(t[i].cent));
            if (w.play.seed != 0)
            {
                ++seeded, astray += !there;
                if (!there) MESSAGE(p.name << " key " << p.keys[i / ways.size()].key << " leaves its register with " << w.name);
            }
            else CHECK_MESSAGE(there, p.name << " key " << p.keys[i / ways.size()].key << ", " << w.name);
            if (w.play.seed == 0 && there) CHECK_MESSAGE(std::abs(t[i].cent) <= w.cent, p.name << " key " << p.keys[i / ways.size()].key << ", " << w.name << ": " << t[i].cent << " cent");
        }
        CHECK(astray * 100 <= seeded);
        // the line `lip` at both ends is a way of playing that may throw a note out of its register, seldom
        std::vector<char> stays(6 * p.keys.size());
        parallelPer(stays.size(), [&](std::size_t i) {
            stays[i] = measure::measureJetTone(p.performance, *p.pipes, p.keys[i / 6].key, {0.5 * static_cast<double>(i % 3), i % 6 < 3 ? -1.0 : 1.0, 0, measure::kJetSteadyS}).inRegister;
        });
        const auto bent = std::count(stays.begin(), stays.end(), 1);
        CHECK_MESSAGE(static_cast<double>(bent) >= 0.95 * static_cast<double>(stays.size()), p.name << ": " << bent << " of " << stays.size() << " with the lip at its ends");
        std::fprintf(stderr, "%s: %d of %d in the register, %d of %d seeded astray, at most %.1f cent off; lip at its ends %d of %d\n", p.name.c_str(), good,
                     static_cast<int>(t.size()), astray, seeded, furthest, static_cast<int>(bent), static_cast<int>(stays.size()));
    }
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe: the thresholds of the class against the recordings")
{
    std::vector<Deviation> found;
    std::string report = "# 38-7e: the tuned instruments against the thresholds of 38-1\n\nWritten by test_InstrumentMeasureJetPipe.cpp with LUMIVIZ_38_7E_MEASUREMENT.\n";
    for (const Player& p : players())
        for (Deviation& d : thresholds(p, report)) found.push_back(std::move(d));
    if (const std::string to = env("LUMIVIZ_38_7E_MEASUREMENT"); !to.empty()) writeLines(to, report, {});
    if (const std::string to = env("LUMIVIZ_38_7E_TONES"); !to.empty())
    {
        std::vector<std::string> lines{"inst key right loud cent onset between h1 h2 h3 h4 h5 h6 h7 h8 centroid"};
        for (const Player& p : players())
            for (std::size_t i = 0; i < held(p).size(); ++i)
            {
                const measure::PipeTone& x = held(p)[i];
                std::string l = p.name + " " + std::to_string(p.keys[i / kStrengths].key) + (x.inRegister ? " 1 " : " 0 ") + text(x.loudnessDb, 2) + " " + text(x.cent, 2) + " " +
                                text(x.onsetMs, 0) + " " + text(x.betweenDb, 1);
                for (std::size_t h = 0; h < 8; ++h) l += " " + text(x.partialDb[h], 2);
                lines.push_back(l + " " + text(x.centroid, 3));
            }
        writeLines(to, "", lines);
    }
    if (!env("LUMIVIZ_JET_PIPE_KNOWN_WRITE").empty())
    {
        std::vector<std::string> lines;
        for (const Deviation& d : found) lines.push_back(d.what + " = " + text(d.beyond));
        writeLines(testpaths::folder() / "werte" / "jet_pipe_known.txt",
                   "# 38-7e: what does not hold the thresholds of 38-1 (partials: dB beside the goal, centroid: multiples of its tolerance, the others: beyond the threshold)\n"
                   "# written by test_InstrumentMeasureJetPipe.cpp with LUMIVIZ_JET_PIPE_KNOWN_WRITE=1\n",
                   lines);
        return;
    }
    checkKnown(found, "jet_pipe_known.txt");
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe: strength per level, release and reference as the app plays them")
{
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        const jet::JetPipeCore core(p.performance);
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
            constexpr Frames kHeld = 96000;
            ToneJob j = singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), jobs[i].level, kHeld, kHeld, 48000);
            j.frames += core.tail(j, 480000);
            std::vector<float> tone, stereo;
            core.compute(j, tone);
            for (std::size_t n = kHeld - 19200; n < kHeld; ++n) stereo.push_back(tone[n]), stereo.push_back(0.0f);
            lumi::audio::LoudnessMeasurement l(48000);
            l.feed(stereo.data(), stereo.size() / 2);
            loud[i] = l.result().momentaryMaxLufs;
            double e = 0.0, sounding = 0.0;
            for (std::size_t n = tone.size() - 48; n < tone.size(); ++n) e += static_cast<double>(tone[n]) * tone[n] / 48.0;
            for (std::size_t n = kHeld - 9600; n < kHeld; ++n) sounding += static_cast<double>(tone[n]) * tone[n] / 9600.0;
            rest[i] = 10.0 * std::log10((e + 1e-30) / (sounding + 1e-30));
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

TEST_CASE("InstrumentMeasure 38-7f jetPipe: every key sounds alike at 44.1, 48 and 96 kHz, without mirrored partials")
{
    for (const Player& p : players())
    {
        CAPTURE(p.name);
        const jet::JetPipeCore core(p.performance);
        checkRates(p.name, core, p.keys);
    }
}

TEST_CASE("InstrumentMeasure 38-7c jetPipe: what the line lip does at its ends")
{
    const std::string wanted = env("LUMIVIZ_JET_PIPE_LIP");
    if (wanted.empty())
    {
        MESSAGE("LUMIVIZ_JET_PIPE_LIP=<reach>,<aim>;… measures registers, loudness, centroid and pitch at lip -1 and 1 over all keys at pp, mf and ff");
        return;
    }
    std::istringstream in(wanted);
    for (std::string each; std::getline(in, each, ';');)
        for (const Player& p : players())
        {
            if (p.performance.rank) continue;
            wood::JetPipePerformance q = p.performance;
            q.lipReach = std::stod(each), q.lipAim = std::stod(each.substr(each.find(',') + 1));
            const std::vector<measure::PipeTone>& plain = held(p);
            std::vector<measure::PipeTone> t(6 * p.keys.size());
            parallelPer(t.size(), [&](std::size_t i) {
                t[i] = measure::measureJetTone(q, *p.pipes, p.keys[i / 6].key, {0.5 * static_cast<double>(i % 3), i % 6 < 3 ? -1.0 : 1.0, 0, measure::kJetSteadyS});
            });
            std::string line = p.name + " reach " + text(q.lipReach, 2) + " aim " + text(q.lipAim, 2);
            for (const std::size_t end : {std::size_t{0}, std::size_t{3}})
            {
                int good = 0;
                std::vector<double> loud, bright, cent;
                for (std::size_t i = 0; i < t.size(); ++i)
                {
                    if (i % 6 / 3 * 3 != end) continue;
                    const measure::PipeTone& x = plain[i / 6 * kStrengths + 2 * (i % 3)];
                    good += t[i].inRegister;
                    if (t[i].inRegister && x.inRegister) loud.push_back(t[i].loudnessDb - x.loudnessDb), bright.push_back(std::log2(t[i].centroid / x.centroid)), cent.push_back(t[i].cent - x.cent);
                }
                line += std::string(end == 0 ? " | lip -1: " : " | lip +1: ") + std::to_string(good) + "/" + std::to_string(t.size() / 2) + ", " + text(median(loud)) + " LU, centroid " +
                        text(median(bright), 2) + " oct, " + text(median(cent)) + " cent";
            }
            std::fprintf(stderr, "%s\n", line.c_str());
        }
}

TEST_CASE("InstrumentMeasure 38-8a jetPipe guard: the second of two bound notes sounds in its register")
{
    for (const Player& p : players())
    {
        if (p.performance.rank) continue;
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
            std::vector<char> good(pairs.size());
            parallelPer(good.size(), [&](std::size_t i) {
                good[i] = measure::measureJetSlur(p.performance, *p.pipes, pairs[i].first, pairs[i].second, {pairs[i].strength, 0.0, 0, 0.6}, tongued).second.inRegister;
            });
            int count = 0;
            std::string missed;
            for (std::size_t i = 0; i < good.size(); ++i)
                if (good[i] != 0) ++count;
                else missed += " " + std::to_string(pairs[i].first) + ">" + std::to_string(pairs[i].second) + "@" + text(pairs[i].strength, 1);
            std::fprintf(stderr, "%s %s: %d of %d;%s\n", p.name.c_str(), tongued ? "soft tongue" : "legato", count, static_cast<int>(good.size()), missed.c_str());
            CHECK_MESSAGE(100 * count >= 98 * static_cast<int>(good.size()), p.name << (tongued ? " soft tongue:" : " legato:") << missed);
        }
    }
}

TEST_CASE("InstrumentMeasure 38-8b 38-8c jetPipe guard: after a slide, a trill and with the flutter tongue the note sounds in its register")
{
    constexpr Frames kHalf = 24000;
    const auto keyHz = [](int key) { return 440.0 * std::exp2((key - 69) / 12.0); };
    for (const Player& p : players())
    {
        if (p.performance.rank) continue;
        const jet::JetPipeCore core(p.performance);
        struct Case
        {
            ToneJob job;
            int last;
            std::string name;
        };
        std::vector<Case> cases;
        for (const wood::Fingering& f : p.keys)
            if (f.key % 2 == 0)
                for (const int level : {-30, -10, 0})
                {
                    const std::string where = " " + std::to_string(f.key) + "@" + std::to_string(level);
                    for (const int d : {-7, 7})
                        if (p.pipes->at(f.key + d) != nullptr)
                        {
                            ToneJob j = singleNote(f.key, keyHz(f.key), level, kHalf + kHalf / 2, 3 * kHalf, 48000);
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
                    ToneJob j = singleNote(f.key, keyHz(f.key), level, 2 * kHalf, 2 * kHalf, 48000);
                    j.notes.front().flutter = true;
                    cases.push_back({std::move(j), f.key, " flutter" + where});
                }
        std::vector<char> good(cases.size());
        parallelPer(cases.size(), [&](std::size_t i) {
            std::vector<float> tone;
            core.compute(cases[i].job, tone);
            const std::vector<double> end(tone.end() - 7200, tone.end());
            const double hz = keyHz(cases[i].last);
            for (const double x : measure::pitch(end, 48000, 0.45 * hz, 3.2 * hz, 2.0 / hz, 0.005, 0.25).hz)
                if (x > 0.0 && std::abs(1200.0 * std::log2(x / hz)) < 60.0) good[i] = 1;
        });
        int count = 0;
        std::string missed;
        for (std::size_t i = 0; i < cases.size(); ++i)
            if (good[i] != 0) ++count;
            else missed += cases[i].name;
        std::fprintf(stderr, "%s gestures: %d of %d;%s\n", p.name.c_str(), count, static_cast<int>(cases.size()), missed.c_str());
        CHECK_MESSAGE(100 * count >= 97 * static_cast<int>(cases.size()), p.name << ":" << missed);
    }
}

TEST_CASE("InstrumentMeasure 38-8c jetPipe guard: the head of the shakuhachi moves every key by its semitones, the vibrato leaves every key in its register")
{
    for (const Player& p : players())
    {
        if (p.performance.rank) continue;
        if (p.performance.headLow > 1.0)
        {
            constexpr double kHeads[] = {-2.0, -1.0, 0.5};
            std::vector<double> off(9 * p.keys.size());
            parallelPer(off.size(), [&](std::size_t i) {
                const double head = kHeads[i / 3 % 3];
                off[i] = measure::measureJetTone(p.performance, *p.pipes, p.keys[i / 9].key, {0.5 * static_cast<double>(i % 3), 0.0, 0, measure::kJetSteadyS, head}).cent - 100.0 * head;
            });
            for (std::size_t i = 0; i < off.size(); ++i)
                CHECK_MESSAGE(std::abs(off[i]) < 15.0, p.name << " " << p.keys[i / 9].key << " head " << kHeads[i / 3 % 3] << " off by " << off[i]);
        }
        const jet::JetPipeCore core(p.performance);
        std::vector<char> good(3 * p.keys.size());
        parallelPer(good.size(), [&](std::size_t i) {
            const int key = p.keys[i / 3].key, levels[] = {-30, -10, 0};
            const double hz = 440.0 * std::exp2((key - 69) / 12.0);
            ToneJob j = singleNote(key, hz, levels[i % 3], 72000, 72000, 48000);
            j.lanes.push_back({std::string(lane::kVibrato), {{0, 17.0}}});
            std::vector<float> tone;
            core.compute(j, tone);
            const std::vector<double> end(tone.begin() + 48000, tone.end());
            int in = 0, all = 0;
            for (const double x : measure::pitch(end, 48000, 0.45 * hz, 3.2 * hz, std::max(0.03, 3.0 / hz), 0.01, 0.25).hz)
                ++all, in += x > 0.0 && std::abs(1200.0 * std::log2(x / hz)) < 60.0;
            good[i] = in >= 0.95 * all;
        });
        for (std::size_t i = 0; i < good.size(); ++i) CHECK_MESSAGE(good[i] != 0, p.name << " vibrato " << p.keys[i / 3].key);
    }
}

TEST_CASE("InstrumentMeasure 38-7f jetPipe: compute time")
{
    if (env("LUMIVIZ_JET_PIPE_TIME").empty())
    {
        MESSAGE("LUMIVIZ_JET_PIPE_TIME=1 measures one core: seconds of work per second of tone, with breath and fluctuation");
        return;
    }
    for (const Player& p : players())
    {
        const jet::JetPipeCore core(p.performance);
        double most = 0.0, sum = 0.0;
        int at = 0, count = 0;
        for (std::size_t k = 0; k < p.keys.size(); k += 4, ++count)
        {
            const int key = p.keys[k].key;
            ToneJob j = singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), 0, 96000, 96000, 48000);
            j.seed = 1;
            std::vector<float> tone;
            core.compute(j, tone);
            double best = 1e9;
            for (int n = 0; n < 5; ++n)
            {
                const auto from = std::chrono::steady_clock::now();
                core.compute(j, tone);
                best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() / 2.0);
            }
            sum += best;
            if (best > most) most = best, at = key;
        }
        std::fprintf(stderr, "%s: mean %.2f %%, at most %.2f %% (key %d)\n", p.name.c_str(), 100.0 * sum / count, 100.0 * most, at);
    }
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe: the recorder, from a local file")
{
    const std::string file = env("LUMIVIZ_RECORDER");
    if (file.empty())
    {
        MESSAGE("LUMIVIZ_RECORDER=<file>: lines air, mouth, tube, note, hole as proben/2027-01-01_S327_strahl_volksfloete.cpp reads them");
        return;
    }
    std::ifstream in(file);
    REQUIRE(in.good());
    wood::JetPipePerformance p;
    p.instrument.name = "recorder", p.instrument.divides = true, p.instrument.bore.end = Termination::Unflanged;
    // c' = 60; b after the letter is a flat
    const auto keyOf = [](const std::string& name) {
        constexpr int kSteps[] = {9, 11, 0, 2, 4, 5, 7};
        int key = 48 + kSteps[name.front() - 'a'];
        for (const char c : name.substr(1)) key += c == '#' ? 1 : c == 'b' ? -1 : 12;
        return key;
    };
    struct Note
    {
        int key = 0, resonance = 1;
        double pa = 0.0, hz = 0.0;
        std::vector<ToneHole> holes;
    };
    std::vector<Note> notes;
    double way = 0.0, width = 0.0;
    for (std::string line; std::getline(in, line);)
    {
        std::istringstream l(line);
        std::string what, name;
        l >> what;
        if (what == "air") l >> p.instrument.celsius;
        if (what == "mouth") l >> p.instrument.mouth.massPerDensity >> way >> width >> p.slitM;
        if (what == "tube") l >> p.instrument.bore.sections.emplace_back().lengthM >> p.instrument.bore.sections.back().radiusInM >> p.instrument.bore.sections.back().radiusOutM;
        if (what == "note") l >> name >> notes.emplace_back().resonance >> notes.back().pa >> notes.back().hz, notes.back().key = keyOf(name);
        if (what == "hole")
        {
            ToneHole& h = notes.back().holes.emplace_back();
            l >> h.positionM >> h.radiusM >> h.chimneyM >> h.outerRadiusM >> h.open;
        }
    }
    REQUIRE(notes.size() > 20);
    // from its own pitch to a' = 440 Hz: every dimension shorter by the same factor
    double scale = 1.0;
    for (const Note& n : notes)
        if (n.key == 69) scale = n.hz / 440.0;
    p.instrument.bore.holes = notes.front().holes;
    for (Note& n : notes)
    {
        const int key = n.key;
        if (wood::fingeringFor(p.instrument, key) != nullptr) continue;
        wood::Fingering& f = p.instrument.fingerings.emplace_back();
        f.key = key, f.resonance = n.resonance;
        for (std::size_t h = 0; h < n.holes.size(); ++h)
        {
            if (!n.holes[h].open) continue;
            f.open.push_back(static_cast<int>(h));
            const double whole = notes.front().holes[h].radiusM;
            if (n.holes[h].radiusM < 0.9 * whole) f.half = static_cast<int>(h), f.halfRadiusM = n.holes[h].radiusM * scale;  // the thumb
            p.instrument.bore.holes[h] = n.holes[h];
            p.instrument.bore.holes[h].radiusM = whole;
        }
        p.pressurePp.points.push_back({key, n.pa});
    }
    for (Section& s : p.instrument.bore.sections) s.lengthM *= scale, s.radiusInM *= scale, s.radiusOutM *= scale;
    for (ToneHole& h : p.instrument.bore.holes) h.positionM *= scale, h.radiusM *= scale, h.chimneyM *= scale, h.outerRadiusM *= scale, h.open = false;
    p.instrument.mouth.massPerDensity /= scale;
    p.slitM *= scale, way *= scale, width *= scale;
    p.noteMin = p.instrument.fingerings.front().key, p.noteMax = p.instrument.fingerings.back().key;
    p.pressureFf = p.pressurePp;
    p.openingPp.points = p.openingFf.points = {{p.noteMin, width}};
    p.way.points = {{p.noteMin, way}};
    p.mass.points = {{p.noteMin, 1.0}};
    p.lipRatio = 0.0, p.slitPerOctave = 0.0, p.attackS = 0.04;
    wood::AirJet j;
    j.heightM = p.slitM, j.wayM = way;
    p.aimPp.points = p.aimFf.points = {{p.noteMin, 1e-4 * scale / wood::halfWidthAtEdge(j)}};
    p.jetNoise = 0.042, p.jetNoiseQ = 0.2, p.jetNoisePlace = 0.16, p.pressureSpread = 0.08, p.levelSpreadDb = 0.85;
    const wood::FlutePipes pipes = wood::pipesOf(p);
    p = measure::settleJetPipe(p, pipes);
    const std::vector<wood::Fingering>& keys = p.instrument.fingerings;
    constexpr std::size_t kSeeds = 4;
    std::vector<measure::PipeTone> t((1 + kSeeds) * keys.size());
    parallelPer(t.size(), [&](std::size_t i) {
        const auto seed = static_cast<std::uint32_t>(i % (1 + kSeeds));
        const int key = keys[i / (1 + kSeeds)].key;
        t[i] = measure::measureJetTone(p, pipes, key, {1.0, 0.0, seed == 0 ? 0 : seed * 7919 + static_cast<std::uint32_t>(key), measure::kJetSteadyS});
    });
    int still = 0, seeded = 0, quick = 0;
    for (std::size_t i = 0; i < t.size(); ++i)
    {
        (i % (1 + kSeeds) == 0 ? still : seeded) += t[i].inRegister;
        if (i % (1 + kSeeds) == 0)
        {
            quick += t[i].onsetMs >= 0.0 && t[i].onsetMs <= 150.0;
            CHECK_MESSAGE(t[i].inRegister, "recorder key " << keys[i / (1 + kSeeds)].key);
            if (t[i].inRegister) CHECK_MESSAGE(std::abs(t[i].cent) < 5.0, "recorder key " << keys[i / (1 + kSeeds)].key << ": " << t[i].cent << " cent");
        }
        else if (!t[i].inRegister) MESSAGE("recorder key " << keys[i / (1 + kSeeds)].key << " leaves its register with a seed");
    }
    CHECK(static_cast<std::size_t>(seeded) * 100 >= 99 * kSeeds * keys.size());
    double most = 0.0;
    for (const int key : {p.noteMin, 72, 79, p.noteMax})
    {
        wood::JetPipeStroke a;
        a.note = key, a.hz = 440.0 * std::exp2((key - 69) / 12.0), a.holdS = 2.0, a.seed = 1;
        std::vector<float> tone;
        double best = 1e9;
        for (int n = 0; n < 6; ++n)
        {
            const auto from = std::chrono::steady_clock::now();
            wood::computeJetPipe(p, pipes, a, 96000, tone);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() / 2.0);
        }
        most = std::max(most, best);
    }
    std::fprintf(stderr, "recorder: %d of %d still, %d of %d with a seed, %d within 150 ms; compute time at most %.2f %%\n", still, static_cast<int>(keys.size()), seeded,
                 static_cast<int>(kSeeds * keys.size()), quick, 100.0 * most);
}

TEST_CASE("InstrumentMeasure 38-7e jetPipe: fingerprints of the core")
{
    // three notes per instrument with lanes and seed; the sum over the bits of the tone and its level per 100 ms
    std::vector<std::string> lines;
    for (const Player& p : players())
    {
        const jet::JetPipeCore core(p.performance);
        for (const int part : {0, 1, 2})
        {
            const int key = p.keys[p.keys.size() * static_cast<std::size_t>(2 * part + 1) / 6].key;
            ToneJob j = singleNote(key, 440.0 * std::exp2((key - 69) / 12.0), -4 * part, 28800, 38400, 48000);
            if (part == 1) j.lanes.push_back({std::string(lane::kExpression), {{0, 0.7}, {24000, 1.0}}}), j.lanes.push_back({std::string(jet::kLaneLip), {{0, 0.0}, {24000, 0.5}}});
            if (part == 2) j.seed = 11, j.lanes.push_back({std::string(lane::kVibrato), {{0, 0.0}, {24000, 20.0}}});
            std::vector<float> tone;
            core.compute(j, tone);
            lines.push_back(fingerprintOf(p.name, key, tone));
        }
    }
    if (!env("LUMIVIZ_JET_PIPE_FINGERPRINT_WRITE").empty())
    {
        writeLines(testpaths::folder() / "werte" / "jet_pipe_core.txt",
                   "# 38-7e: the core jetPipe - instrument, key, sum over the bits of the tone, level per 100 ms in dB\n"
                   "# written by test_InstrumentMeasureJetPipe.cpp with LUMIVIZ_JET_PIPE_FINGERPRINT_WRITE=1\n",
                   lines);
        return;
    }
    const std::vector<std::string> expected = readLines("jet_pipe_core.txt");
    CHECK(expected.size() == lines.size());
    for (const std::string& l : lines) CHECK_MESSAGE(std::find(expected.begin(), expected.end(), l) != expected.end(), l);
}
