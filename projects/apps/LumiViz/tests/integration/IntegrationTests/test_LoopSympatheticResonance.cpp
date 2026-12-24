/**
 ****************************************************************************************
 * @file   test_LoopSympatheticResonance.cpp
 * @brief  Loop, stage 31e-2: the sympathetic resonance of the grand piano as one sound per pedal window in planning, tone
 *         cache and compute core (docs/audio/Spielweisen_Konzept.md §4.1, UF8 a, MS1 a, MS2 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Without sound, without an engine; the instruments from `asset/loop/instruments` (start the test exe from the project
 * root).
 *
 * - The name of a window there and back.
 * - The planning: one window per press of the sustain pedal, the same names in `soundNames` and `plane`, one voice that
 *   does not cut itself off, its beat on the grid; the tones stay as they were.
 * - An instrument without a body (Upright) or without a core plans no windows.
 * - The sum of the window sounds equals one window over everything (MS1 a: exact despite windows), at 48 kHz.
 * - The tempo lane: the windows follow `Loop::timeline()`.
 * - Measurement case `LUMIVIZ_SYMPATHETIC_MEASUREMENT=<datei.md>` on `nocturne_demo` (numbers only): compute time per
 *   second of sound, memory, time to the first tone, level, how many windows an edit recomputes.
 *   `LUMIVIZ_SYMPATHETIC_LOOP` takes another loop, `LUMIVIZ_SYMPATHETIC_THREADS` (default 4) the threads.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/hammer/HammerCore.hpp"
#include "loop/Info.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/SympatheticResonance.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneJob.hpp"
#include "loop/ToneCache.hpp"

#include "LoopWithoutEngine.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QTextStream>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <thread>
#include <vector>

using namespace lumi::loop;
namespace km = lumi::core_models::hammer;

namespace
{

constexpr int kRate = 48000;
constexpr int kR = km::kSympatheticRate;

struct WithApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Two bars (32 steps of 125 ms) of the instrument with these notes; sustain pressed in the steps 0–6 and 8–14.
Loop pianoLoop(const QString& instrument, std::vector<Note> notes)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("P");
    m.kind = PatternKind::Instrument;
    m.bars = 2;
    m.instrument = instrument;
    m.notes = std::move(notes);
    std::vector<LanePoint> pedal = {{0.0, 1.0}, {6.0, 1.0}, {6.0, 0.0}, {8.0, 0.0}, {8.0, 1.0}, {14.0, 1.0}, {14.0, 0.0}};
    m.timeLanes.from(ControlLane::Sustain) = pedal;
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.sanitize();
    return loop;
}

std::vector<Note> chords()
{
    return {Note{0, 4, 48, 0.6}, Note{0, 4, 64, 0.5}, Note{2, 3, 67, 0.7}, Note{9, 2, 72, 0.5}, Note{10, 6, 55, 0.6}, Note{20, 4, 60, 0.4}};
}

std::vector<QString> withNames(const QStringList& names)
{
    std::vector<QString> with;
    for (const QString& n : names)
        if (isSympatheticSound(n)) with.push_back(n);
    return with;
}

double energy(const std::vector<float>& x)
{
    double e = 0.0;
    for (float v : x) e += static_cast<double>(v) * v;
    return e;
}

}  // namespace

TEST_SUITE("LoopSympatheticResonance")
{
    TEST_CASE("Loop sympathetic resonance 31e-2: the name of a window there and back")
    {
        SympatheticWindow f;
        f.instrument = QStringLiteral("grand_piano");
        f.end = 54321;
        f.tones = {{QStringLiteral("inst:grand_piano:60:500:a-8"), -120, 3000, 0.731},
                   {QStringLiteral("inst:C:/weg;mit;strich/x.lvinst:62:250"), 40, 900, 1.0}};
        f.open = {{48, {{0, 600}, {1200, 54321}}}, {60, {{3, 4}}}};
        const QString name = sympatheticSound(f);
        CHECK(isSympatheticSound(name));
        CHECK_FALSE(isTone(name));
        SympatheticWindow back;
        REQUIRE(parseSympatheticSound(name, back));
        CHECK(back == f);
        CHECK_FALSE(parseSympatheticSound(QStringLiteral("inst:grand_piano:60:500"), back));
        CHECK_FALSE(parseSympatheticSound(QStringLiteral("mit:9|grand_piano|1"), back));  // a foreign version
    }

    TEST_CASE("Loop sympathetic resonance 31e-2: one window per pedal press; the same names in soundNames and plane; the tones unchanged")
    {
        WithApp app;
        const Loop loop = pianoLoop(QStringLiteral("grand_piano"), chords());
        const InstrumentLookup strings = instrumentInfo();
        const InstrumentInfo info = strings(QStringLiteral("grand_piano"));
        REQUIRE(info.sympatheticResonance.has_value());
        CHECK(info.sympatheticResonance->model->undampedFrom() == km::kDefaultUndampedFrom);

        const QStringList names = loop.soundNames(strings);
        const std::vector<QString> with = withNames(names);
        REQUIRE(with.size() == 2);  // pressed at steps 0 and 8
        const Procedure procedure = plane(loop, kRate, strings);
        CHECK(procedure.soundNames == names);
        int window = 0;
        std::set<std::int64_t> starts;
        for (const Voice& s : procedure.voices)
            if (s.sound >= 0 && isSympatheticSound(procedure.soundNames[s.sound]))
            {
                ++window;
                CHECK_FALSE(s.cuts);
                REQUIRE(s.strikes.size() == 1);
                starts.insert(s.strikes.front().frame);
            }
        CHECK(window == 2);
        CHECK(starts == std::set<std::int64_t>{0, 48000});  // step 8 = 1 s

        // the first window: the tones from the start, the strings with a damper up to its end; key 72 is not struck in
        // the first window
        SympatheticWindow first;
        REQUIRE(parseSympatheticSound(with.front(), first));
        CHECK(first.instrument == QStringLiteral("grand_piano"));
        CHECK(std::all_of(first.tones.begin(), first.tones.end(), [](const SympatheticTone& t) { return t.from >= 0 && t.to <= kR; }));
        CHECK(first.tones.size() == 3);
        CHECK(first.end > kR);

        // without the sympathetic resonance in the info: the same tones, the same beats, only the windows are missing
        const InstrumentLookup without = [strings](const QString& n) {
            InstrumentInfo a = strings(n);
            a.sympatheticResonance.reset();
            return a;
        };
        const Procedure previous = plane(loop, kRate, without);
        CHECK(withNames(previous.soundNames).empty());
        QStringList tones = names;
        tones.removeIf([](const QString& n) { return isSympatheticSound(n); });
        CHECK(previous.soundNames == tones);
        REQUIRE(previous.voices.size() + 2 == procedure.voices.size());
        for (std::size_t i = 0; i < previous.voices.size(); ++i)
        {
            CHECK(previous.voices[i].sound == procedure.voices[i].sound);
            REQUIRE(previous.voices[i].strikes.size() == procedure.voices[i].strikes.size());
            for (std::size_t k = 0; k < previous.voices[i].strikes.size(); ++k)
            {
                CHECK(previous.voices[i].strikes[k].frame == procedure.voices[i].strikes[k].frame);
                CHECK(previous.voices[i].strikes[k].left == procedure.voices[i].strikes[k].left);
            }
        }
    }

    TEST_CASE("Loop sympathetic resonance 31e-2: no windows without a body or without a core")
    {
        WithApp app;
        const InstrumentLookup strings = instrumentInfo();
        for (const char* name : {"upright_piano", "honky_tonk_piano", "electric_grand_piano", "house_piano"})
        {
            CAPTURE(name);
            CHECK_FALSE(strings(QLatin1String(name)).sympatheticResonance.has_value());
            const Loop loop = pianoLoop(QLatin1String(name), chords());
            CHECK(withNames(loop.soundNames(strings)).empty());
        }
        for (const char* name : {"grand_piano_glass", "grand_piano_glass_thin"})
        {
            CAPTURE(name);
            CHECK(strings(QLatin1String(name)).sympatheticResonance.has_value());
        }
    }

    TEST_CASE("Loop sympathetic resonance 31e-2: the windows add up to the sound of one window over everything (MS1 a)")
    {
        WithApp app;
        toneCache().clear();
        const Loop loop = pianoLoop(QStringLiteral("grand_piano"), chords());
        const InstrumentLookup strings = instrumentInfo();
        Instrument piano;
        REQUIRE(fetchInstrument(QStringLiteral("grand_piano"), piano));
        const QByteArray fingerprint = instrumentFingerprint(piano);
        const Procedure procedure = plane(loop, kRate, strings);

        // the windows as planned, and one over everything: each tone once in full, the stretches merged
        SympatheticWindow whole;
        whole.instrument = QStringLiteral("grand_piano");
        std::map<QString, SympatheticTone> tones;
        std::map<int, std::vector<km::OpenStretch>> open;
        std::vector<float> sum;
        const auto t0 = std::chrono::steady_clock::now();
        double windowsOnly = 0.0;
        for (const Voice& s : procedure.voices)
        {
            if (s.sound < 0 || !isSympatheticSound(procedure.soundNames[s.sound])) continue;
            SympatheticWindow f;
            REQUIRE(parseSympatheticSound(procedure.soundNames[s.sound], f));
            const std::int64_t bar = s.strikes.front().frame * kR / kRate;
            for (const SympatheticTone& t : f.tones)
            {
                const QString key = t.tone + QLatin1Char('@') + QString::number(t.from + bar);
                auto [place, fresh] = tones.try_emplace(key, SympatheticTone{t.tone, t.from + bar, t.to + bar, t.factor});
                if (!fresh) place->second.to = std::max(place->second.to, t.to + bar);
            }
            for (const auto& [key, stretches] : f.open)
                for (const km::OpenStretch& x : stretches) open[key].push_back({x.from + bar, x.to + bar});
            whole.end = std::max(whole.end, f.end + bar);
            const auto f0 = std::chrono::steady_clock::now();
            const Sound sound = renderSympatheticResonance(piano, fingerprint, f, kRate);
            windowsOnly += std::chrono::duration<double>(std::chrono::steady_clock::now() - f0).count();
            REQUIRE(!sound.data.empty());
            const auto from = static_cast<std::size_t>(2 * s.strikes.front().frame);
            if (sum.size() < from + sound.data.size()) sum.resize(from + sound.data.size(), 0.0f);
            for (std::size_t i = 0; i < sound.data.size(); ++i) sum[from + i] += sound.data[i];
        }
        const double all = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        for (auto& [key, t] : tones) whole.tones.push_back(t);
        for (auto& [key, stretches] : open)
        {
            std::sort(stretches.begin(), stretches.end(), [](const km::OpenStretch& a, const km::OpenStretch& b) { return a.from < b.from; });
            std::vector<km::OpenStretch> horizontalSum;
            for (const km::OpenStretch& x : stretches)
                if (!horizontalSum.empty() && x.from <= horizontalSum.back().to)
                    horizontalSum.back().to = std::max(horizontalSum.back().to, x.to);
                else
                    horizontalSum.push_back(x);
            whole.open.emplace_back(key, std::move(horizontalSum));
        }
        const Sound single = renderSympatheticResonance(piano, fingerprint, whole, kRate);
        REQUIRE(!single.data.empty());
        double errorText = 0.0;
        for (std::size_t i = 0; i < std::max(sum.size(), single.data.size()); ++i)
        {
            const double d = (i < sum.size() ? sum[i] : 0.0f) - (i < single.data.size() ? single.data[i] : 0.0f);
            errorText += d * d;
        }
        const double db = 10.0 * std::log10(errorText / energy(single.data) + 1e-30);
        MESSAGE("Sum of the windows against one over everything: " << db << " dB; windows " << windowsOnly << " s, with the tones " << all
                                                              << " s; peak " << *std::max_element(single.data.begin(), single.data.end()));
        CHECK(db < -60.0);

        // in the sequence: the sound of the windows against that of the tones (energy over the pass and its tail)
        const Sounds sounds = looptest::soundsWithoutEngine(procedure);
        Procedure tonesOnly = procedure, sympatheticOnly = procedure;
        std::erase_if(tonesOnly.voices, [&](const Voice& s) { return s.sound >= 0 && isSympatheticSound(procedure.soundNames[s.sound]); });
        std::erase_if(sympatheticOnly.voices, [&](const Voice& s) { return s.sound < 0 || !isSympatheticSound(procedure.soundNames[s.sound]); });
        const int frames = static_cast<int>(procedure.passFrames) * 2;
        std::vector<float> a(static_cast<std::size_t>(2 * frames)), b(static_cast<std::size_t>(2 * frames));
        compute(tonesOnly, sounds, 0, frames, a.data());
        compute(sympatheticOnly, sounds, 0, frames, b.data());
        const double level = 10.0 * std::log10(energy(b) / energy(a));
        MESSAGE("Sympathetic resonance against the tones over two passes: " << level << " dB");
        CHECK(level < -3.0);
        CHECK(level > -30.0);
    }

    TEST_CASE("Loop sympathetic resonance 31e-2: the windows follow the tempo lane")
    {
        WithApp app;
        Loop loop = pianoLoop(QStringLiteral("grand_piano"), chords());
        loop.tempo = {TempoPoint{4.0, 120.0, 3}, TempoPoint{12.0, 60.0, 3}};
        loop.sanitize();
        const InstrumentLookup strings = instrumentInfo();
        // without the limit from MS1-4 a: at 60 BPM the second window lasts more than 4 s
        const std::vector<PlannedSympatheticResonance> plan = sympatheticResonanceInChannel(loop, 0, strings, {}, km::kSympatheticThresholdDb, 0.0);
        REQUIRE(plan.size() == 2);
        const TempoMap axis = loop.timeline();
        const auto onGrid = [](double bar) { return (std::llround(bar) + kSympatheticGrid / 2) / kSympatheticGrid * kSympatheticGrid; };
        CHECK(plan[0].bar == 0);
        CHECK(plan[1].bar == onGrid(axis.frameAt(8.0, kR)));
        // the tone on step 10 (key 55) lies in the second window at its position on the timeline
        SympatheticWindow f;
        REQUIRE(parseSympatheticSound(plan[1].name, f));
        const auto tone = std::find_if(f.tones.begin(), f.tones.end(), [](const SympatheticTone& t) { return t.tone.contains(QStringLiteral(":55:")); });
        REQUIRE(tone != f.tones.end());
        CHECK(tone->from == std::llround(axis.frameAt(10.0, kR)) - plan[1].bar);
        // without a tempo lane, different names
        const Loop fixed = pianoLoop(QStringLiteral("grand_piano"), chords());
        CHECK(sympatheticResonanceInChannel(fixed, 0, strings)[1].name != plan[1].name);
    }

    TEST_CASE("Loop sympathetic resonance MS1-4 a: a long stretch without a pedal press splits into segments that crossfade")
    {
        WithApp app;
        toneCache().clear();
        Loop loop = pianoLoop(QStringLiteral("grand_piano"), chords());
        loop.pattern[0].bars = 4;  // 8 s; pressed at 0 and 1 s, then 7 s without
        // a tone that sounds across the division, and one in the middle of the crossfade
        loop.pattern[0].notes.push_back(Note{33, 8, 43, 0.7});
        loop.pattern[0].notes.push_back(Note{39, 6, 67, 0.6});
        loop.sanitize();
        const InstrumentLookup strings = instrumentInfo();
        const std::vector<PlannedSympatheticResonance> plan = sympatheticResonanceInChannel(loop, 0, strings);
        const std::vector<PlannedSympatheticResonance> without = sympatheticResonanceInChannel(loop, 0, strings, {}, km::kSympatheticThresholdDb, 0.0);
        REQUIRE(without.size() == 2);
        REQUIRE(plan.size() == 3);
        CHECK(plan[0].name == without[0].name);  // a short stretch stays as it was
        CHECK(plan[1].bar == kR);
        CHECK(plan[2].bar == kR + 7 * kR / 2);  // half of 7 s, on the grid
        CHECK(plan[2].bar % kSympatheticGrid == 0);
        SympatheticWindow front, back;
        REQUIRE(parseSympatheticSound(plan[1].name, front));
        REQUIRE(parseSympatheticSound(plan[2].name, back));
        CHECK(sympatheticSound(front) == plan[1].name);
        CHECK(front.fadeIn == 0);  // hard at the pedal press
        CHECK(front.fadeOutFrom == plan[2].bar - plan[1].bar);
        CHECK(front.fadeOut == std::llround(kSympatheticFadeS * kR));
        CHECK(back.fadeIn == front.fadeOut);
        CHECK(back.fadeOut == 0);
        CHECK(std::all_of(front.tones.begin(), front.tones.end(), [&](const SympatheticTone& t) { return t.to <= front.fadeOutFrom + front.fadeOut; }));

        // the sum of the two pieces is the window without a limit
        Instrument piano;
        REQUIRE(fetchInstrument(QStringLiteral("grand_piano"), piano));
        const QByteArray fingerprint = instrumentFingerprint(piano);
        const auto soundOf = [&](const PlannedSympatheticResonance& g) {
            SympatheticWindow f;
            REQUIRE(parseSympatheticSound(g.name, f));
            return renderSympatheticResonance(piano, fingerprint, f, kRate);
        };
        const Sound whole = soundOf(without[1]);
        REQUIRE(!whole.data.empty());
        std::vector<float> rest = whole.data;
        for (const PlannedSympatheticResonance& g : {plan[1], plan[2]})
        {
            const Sound k = soundOf(g);
            REQUIRE(!k.data.empty());
            const auto from = static_cast<std::size_t>(2 * (g.bar - plan[1].bar) * kRate / kR);
            if (rest.size() < from + k.data.size()) rest.resize(from + k.data.size(), 0.0f);
            for (std::size_t i = 0; i < k.data.size(); ++i) rest[from + i] -= k.data[i];
        }
        const double db = 10.0 * std::log10(energy(rest) / energy(whole.data) + 1e-30);
        MESSAGE("two segments with crossfade against one window: " << db << " dB");
        CHECK(db < -70.0);
        toneCache().clear();
    }

    TEST_CASE("Loop sympathetic resonance S304 measurement case: shorter windows against one per pedal press (numbers only)")
    {
        // LUMIVIZ_WITH_SHORT=<Loop>: the sum of all windows per length against the one without a limit (sound, compute
        // time, memory)
        const QString filePath = qEnvironmentVariable("LUMIVIZ_WITH_SHORT");
        if (filePath.isEmpty())
        {
            MESSAGE("LUMIVIZ_WITH_SHORT=<datei.lvloop> measures shorter windows");
            return;
        }
        WithApp app;
        toneCache().clear();
        toneCache().setLimit(std::size_t{16} << 30);
        Loop loop;
        REQUIRE(loadLoop(filePath, loop));
        const InstrumentLookup strings = instrumentInfo();
        std::vector<std::int64_t> seams;  // starts of the windows of the last run, frames
        const auto sum = [&](double maximum) {
            std::vector<PlannedSympatheticResonance> plan;
            for (std::size_t k = 0; k < loop.channels.size(); ++k)
                for (PlannedSympatheticResonance& g : sympatheticResonanceInChannel(loop, k, strings, {}, km::kSympatheticThresholdDb, maximum)) plan.push_back(std::move(g));
            seams.clear();
            for (const PlannedSympatheticResonance& g : plan) seams.push_back(g.bar * kRate / kR);
            std::vector<Sound> sound(plan.size());
            std::vector<double> time(plan.size(), 0.0);
            std::atomic<std::size_t> next{0};
            std::vector<std::thread> threads;
            for (int t = 0; t < 12; ++t)
                threads.emplace_back([&] {
                    for (std::size_t i = next++; i < plan.size(); i = next++)
                    {
                        SympatheticWindow f;
                        Instrument piano;
                        if (!parseSympatheticSound(plan[i].name, f) || !fetchInstrument(f.instrument, piano)) continue;
                        const auto t0 = std::chrono::steady_clock::now();
                        sound[i] = renderSympatheticResonance(piano, instrumentFingerprint(piano), f, kRate);
                        time[i] = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
                    }
                });
            for (std::thread& t : threads) t.join();
            std::vector<double> s;
            std::size_t bytes = 0;
            for (std::size_t i = 0; i < plan.size(); ++i)
            {
                bytes += sound[i].data.size() * sizeof(float);
                const auto from = static_cast<std::size_t>(2 * plan[i].bar * kRate / kR);
                if (s.size() < from + sound[i].data.size()) s.resize(from + sound[i].data.size(), 0.0);
                for (std::size_t j = 0; j < sound[i].data.size(); ++j) s[from + j] += sound[i].data[j];
            }
            MESSAGE("at most " << maximum << " s (0 = no limit): " << plan.size() << " windows, together " << std::accumulate(time.begin(), time.end(), 0.0)
                                  << " s of calculation, the longest " << *std::max_element(time.begin(), time.end()) << " s, " << bytes / 1048576 << " MB");
            return s;
        };
        (void)sum(0.0);  // the forces into memory, so that the times count only the windows
        const std::vector<double> whole = sum(0.0);
        double e = 0.0;
        for (const double v : whole) e += v * v;
        const std::vector<std::int64_t> presses = seams;
        for (const double h : {8.0, kSympatheticMaxS, 2.0})
        {
            const std::vector<double> brief = sum(h);
            // at the new seams: the largest difference within ±50 ms against the peak of the sympathetic resonance there
            double seam = 0.0;
            for (const std::int64_t n : seams)
            {
                if (std::find(presses.begin(), presses.end(), n) != presses.end()) continue;
                double d = 0.0, s = 0.0;
                for (std::int64_t i = std::max<std::int64_t>(0, 2 * (n - 2400)); i < std::min<std::int64_t>(2 * (n + 2400), static_cast<std::int64_t>(std::min(whole.size(), brief.size()))); ++i)
                {
                    d = std::max(d, std::abs(whole[i] - brief[i]));
                    s = std::max(s, std::abs(whole[i]));
                }
                if (s > 0.0) seam = std::max(seam, d / s);
            }
            MESSAGE("at most " << h << " s: largest difference at a seam " << 20.0 * std::log10(seam + 1e-15) << " dB against the peak there");
            double errorText = 0.0;
            for (std::size_t i = 0; i < std::max(whole.size(), brief.size()); ++i)
            {
                const double d = (i < whole.size() ? whole[i] : 0.0) - (i < brief.size() ? brief[i] : 0.0);
                errorText += d * d;
            }
            MESSAGE("at most " << h << " s: difference " << 10.0 * std::log10(errorText / e + 1e-30) << " dB against the sympathetic resonance");
        }
        toneCache().clear();
    }

    TEST_CASE("Loop sympathetic resonance 31e-2 measurement case: nocturne_demo (numbers only)")
    {
        const QByteArray target = qgetenv("LUMIVIZ_SYMPATHETIC_MEASUREMENT");
        if (target.isEmpty())
        {
            MESSAGE("LUMIVIZ_SYMPATHETIC_MEASUREMENT=<datei.md> measures the sympathetic resonance on nocturne_demo");
            return;
        }
        WithApp app;
        toneCache().clear();
        const std::size_t limit = toneCache().limit();
        toneCache().setLimit(std::size_t{4} << 30);  // the whole piece does not fit into the default (1 GB)
        const QString filePath = qEnvironmentVariableIsSet("LUMIVIZ_SYMPATHETIC_LOOP")
                                 ? qEnvironmentVariable("LUMIVIZ_SYMPATHETIC_LOOP")
                                 : QStringLiteral("asset/loop/modelled_instruments/full/nocturne_demo.lvloop");
        const int threads = qEnvironmentVariableIsSet("LUMIVIZ_SYMPATHETIC_THREADS") ? qEnvironmentVariableIntValue("LUMIVIZ_SYMPATHETIC_THREADS") : 4;
        Loop loop;
        REQUIRE(loadLoop(filePath, loop));
        const InstrumentLookup strings = instrumentInfo();
        using Clock = std::chrono::steady_clock;
        const auto seconds = [](Clock::time_point a) { return std::chrono::duration<double>(Clock::now() - a).count(); };
        auto t = Clock::now();
        const Procedure procedure = plane(loop, kRate, strings);
        const double planS = seconds(t);
        const std::vector<QString> with = withNames(procedure.soundNames);
        const double soundS = static_cast<double>(procedure.passFrames) / kRate;
        QStringList rows;
        rows << QStringLiteral("# Mitschwingen 31e-2, Messfall") << QString()
               << QStringLiteral("Loop `%1`, %2 s, %3 Toene, %4 Fenster; Planung %5 s; %6 Threads.")
                      .arg(filePath)
                      .arg(soundS, 0, 'f', 1)
                      .arg(procedure.soundNames.size() - static_cast<qsizetype>(with.size()))
                      .arg(with.size())
                      .arg(planS, 0, 'f', 2)
                      .arg(threads)
               << QString();

        // the windows: length of the calculation (forces and tail) against the piece: the saving of MS1 a
        double computedS = 0.0, forceS = 0.0;
        std::size_t longestName = 0;
        for (const QString& n : with)
        {
            SympatheticWindow f;
            REQUIRE(parseSympatheticSound(n, f));
            std::int64_t k = 0;
            for (const SympatheticTone& x : f.tones) k = std::max(k, x.to);
            forceS += static_cast<double>(k) / kR;
            computedS += static_cast<double>(f.end) / kR;
            longestName = std::max<std::size_t>(longestName, static_cast<std::size_t>(n.size()));
        }
        rows << QStringLiteral("Fenster: Kraefte zusammen %1 s, gerechnet bis zur Reichweite zusammen %2 s (%3-fach das Stueck); "
                                 "laengster Name %4 Zeichen.")
                      .arg(forceS, 0, 'f', 1)
                      .arg(computedS, 0, 'f', 1)
                      .arg(computedS / soundS, 0, 'f', 2)
                      .arg(longestName);

        // as in the program: one job on `threads` threads in the sequence of the first onset
        const auto onsets = [](const Procedure& a) {
            std::vector<double> e(static_cast<std::size_t>(a.soundNames.size()), std::numeric_limits<double>::infinity());
            for (const Voice& s : a.voices)
                if (s.sound >= 0 && !s.strikes.empty())
                    e[static_cast<std::size_t>(s.sound)] = std::min(e[static_cast<std::size_t>(s.sound)], static_cast<double>(s.strikes.front().frame));
            return e;
        };
        const std::vector<double> onset = onsets(procedure);
        // first as up to 31e-1: the same job without windows, in an empty tone cache
        double withoutS = 0.0, withoutFirstS = -1.0;
        {
            const InstrumentLookup without = [strings](const QString& n) {
                InstrumentInfo a = strings(n);
                a.sympatheticResonance.reset();
                return a;
            };
            const Procedure previous = plane(loop, kRate, without);
            t = Clock::now();
            ToneJob a0(previous.soundNames, kRate, {});
            a0.setSequence(onsets(previous));
            a0.start(threads);
            while (!a0.done())
            {
                const Sounds soFar = a0.soundsSoFar();
                if (withoutFirstS < 0.0 && std::any_of(soFar.begin(), soFar.end(), [](const auto& k) { return k != nullptr; })) withoutFirstS = seconds(t);
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
            a0.wait();
            withoutS = seconds(t);
            toneCache().clear();
        }
        rows << QStringLiteral("Ohne Mitschwingen (wie bis 31e-1): Auftrag %1 s, erster Klang nach %2 s.").arg(withoutS, 0, 'f', 1).arg(withoutFirstS, 0, 'f', 2);
        t = Clock::now();
        ToneJob job(procedure.soundNames, kRate, {});
        job.setSequence(onset);
        job.start(threads);
        // up to the first tone: the first window and the tones struck before its end are there
        double firstWindowS = -1.0, firstToneS = -1.0;
        const qsizetype first = procedure.soundNames.indexOf(with.empty() ? QString() : with.front());
        while (!job.done())
        {
            const Sounds soFar = job.soundsSoFar();
            if (firstToneS < 0.0 && std::any_of(soFar.begin(), soFar.end(), [](const auto& k) { return k != nullptr; })) firstToneS = seconds(t);
            if (firstWindowS < 0.0 && first >= 0 && soFar[static_cast<std::size_t>(first)] != nullptr) firstWindowS = seconds(t);
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        job.wait();
        const double jobS = seconds(t);
        if (firstWindowS < 0.0) firstWindowS = jobS;
        const Sounds sounds = job.sounds();
        std::size_t bytesTones = 0, bytesWith = 0;
        for (qsizetype i = 0; i < procedure.soundNames.size(); ++i)
        {
            const auto& k = sounds[static_cast<std::size_t>(i)];
            if (k == nullptr) continue;
            (isSympatheticSound(procedure.soundNames[i]) ? bytesWith : bytesTones) += k->data.size() * sizeof(float);
        }
        const ToneCacheStatus states = toneCache().status();
        // the compute time of the windows alone: once more, the forces are in memory
        t = Clock::now();
        Instrument piano;
        SympatheticWindow f0;
        REQUIRE(parseSympatheticSound(with.front(), f0));
        REQUIRE(fetchInstrument(f0.instrument, piano));
        const QByteArray fingerprint = instrumentFingerprint(piano);
        std::vector<std::shared_ptr<const Sound>> windowSounds;
        for (const QString& n : with)
        {
            SympatheticWindow f;
            (void)parseSympatheticSound(n, f);
            windowSounds.push_back(std::make_shared<const Sound>(renderSympatheticResonance(piano, fingerprint, f, kRate)));
        }
        const double windowS = seconds(t);
        rows << QStringLiteral("Auftrag (Toene und Fenster): %1 s; erster Klang nach %2 s, erstes Fenster nach %3 s.")
                      .arg(jobS, 0, 'f', 1)
                      .arg(firstToneS, 0, 'f', 2)
                      .arg(firstWindowS, 0, 'f', 2)
               << QStringLiteral("Fenster allein (Kraefte im Speicher, ein Thread): %1 s = %2 s je s Klang.")
                      .arg(windowS, 0, 'f', 2)
                      .arg(windowS / soundS, 0, 'f', 4)
               << QStringLiteral("Speicher: Toene %1 MB, Fenster %2 MB (%3 %); im Tonspeicher %4 MB in %5 Eintraegen (mit den Kraeften).")
                      .arg(static_cast<double>(bytesTones) / 1048576.0, 0, 'f', 1)
                      .arg(static_cast<double>(bytesWith) / 1048576.0, 0, 'f', 1)
                      .arg(100.0 * static_cast<double>(bytesWith) / std::max<double>(1.0, static_cast<double>(bytesTones)), 0, 'f', 1)
                      .arg(static_cast<double>(states.bytes) / 1048576.0, 0, 'f', 1)
                      .arg(states.tones);

        // the level over the pass
        Procedure tonesOnly = procedure, sympatheticOnly = procedure;
        std::erase_if(tonesOnly.voices, [&](const Voice& s) { return s.sound >= 0 && isSympatheticSound(procedure.soundNames[s.sound]); });
        std::erase_if(sympatheticOnly.voices, [&](const Voice& s) { return s.sound < 0 || !isSympatheticSound(procedure.soundNames[s.sound]); });
        const auto frames = static_cast<int>(procedure.passFrames);
        std::vector<float> a(static_cast<std::size_t>(2 * frames)), b(static_cast<std::size_t>(2 * frames)), c(static_cast<std::size_t>(2 * frames));
        compute(tonesOnly, sounds, 0, frames, a.data());
        compute(sympatheticOnly, sounds, 0, frames, b.data());
        compute(procedure, sounds, 0, frames, c.data());
        float peak = 0.0f, peakWithout = 0.0f;
        for (float v : c) peak = std::max(peak, std::abs(v));
        for (float v : a) peakWithout = std::max(peakWithout, std::abs(v));
        rows << QStringLiteral("Pegel: Mitschwingen gegen die Toene %1 dB (Energie ueber den Durchlauf); beide zusammen gegen die Toene "
                                 "allein %4 dB; Spitze mit %2 dBFS, ohne %3 dBFS (vor Fader und Lautstaerke des Loops: der Ablauf traegt sie).")
                      .arg(10.0 * std::log10(energy(b) / energy(a)), 0, 'f', 2)
                      .arg(20.0 * std::log10(peak), 0, 'f', 2)
                      .arg(20.0 * std::log10(peakWithout), 0, 'f', 2)
                      .arg(10.0 * std::log10(energy(c) / energy(a)), 0, 'f', 2);

        // edits: how many windows change their name (and are recomputed)? Per horizon of the stretches in the name
        const Pattern* pattern = nullptr;
        std::size_t channelIndex = 0;
        for (const Pattern& m : loop.pattern)
            if (m.kind == PatternKind::Instrument && strings(m.instrument).sympatheticResonance) pattern = &m;
        REQUIRE(pattern != nullptr);
        for (std::size_t k = 0; k < loop.channels.size(); ++k)
            for (const LoopClip& c : loop.channels[k].clips)
                if (c.pattern == pattern->name) channelIndex = k;
        const auto namesAt = [&](const Loop& l, double horizon) {
            std::set<QString> n;
            for (const PlannedSympatheticResonance& g : sympatheticResonanceInChannel(l, channelIndex, strings, {}, horizon)) n.insert(g.name);
            return n;
        };
        const auto count = [&](double horizon, const std::function<void(Pattern&, std::size_t)>& change, std::size_t cases, std::size_t from) {
            const std::set<QString> previous = namesAt(loop, horizon);
            std::vector<int> fresh;
            const std::size_t step = std::max<std::size_t>(1, from / cases);
            for (std::size_t i = 0; i < from; i += step)
            {
                Loop different = loop;
                for (Pattern& m : different.pattern)
                    if (m.name == pattern->name) change(m, i);
                different.sanitize();
                int changed = 0;
                for (const QString& n : namesAt(different, horizon))
                    if (!previous.contains(n)) ++changed;
                fresh.push_back(changed);
            }
            std::sort(fresh.begin(), fresh.end());
            return QStringLiteral("Median %1, hoechstens %2 von %3 (%4 Faelle)").arg(fresh[fresh.size() / 2]).arg(fresh.back()).arg(previous.size()).arg(fresh.size());
        };
        const std::vector<LanePoint>& pedal = pattern->timeLanes.from(ControlLane::Sustain);
        for (const double horizon : {120.0, 60.0})
        {
            rows << QStringLiteral("Bearbeitung, Strecken im Namen bis %1 dB:").arg(-horizon)
                   << QStringLiteral("- eine Note eine Stufe lauter: ") +
                          count(horizon, [](Pattern& m, std::size_t i) { m.notes[i].loudness = std::min(1.0, m.notes[i].loudness + 0.1); }, 30,
                                 pattern->notes.size())
                   << QStringLiteral("- eine Note einen Schritt laenger: ") +
                          count(horizon, [](Pattern& m, std::size_t i) { m.notes[i].length += 1; }, 30, pattern->notes.size())
                   << QStringLiteral("- ein Punkt des Pedals einen Schritt spaeter: ") +
                          count(horizon, [](Pattern& m, std::size_t i) { m.timeLanes.from(ControlLane::Sustain)[i].position += 1.0; }, 20,
                                 pedal.size());
        }
        // the sound with the horizon −60 dB against −120 dB (the windows summed over the piece)
        {
            const std::vector<PlannedSympatheticResonance> exact = sympatheticResonanceInChannel(loop, channelIndex, strings);
            const std::vector<PlannedSympatheticResonance> tight = sympatheticResonanceInChannel(loop, channelIndex, strings, {}, 60.0);
            const auto sum = [&](const std::vector<PlannedSympatheticResonance>& plan, double silenceDb, std::size_t& bytes) {
                std::vector<float> s;
                bytes = 0;
                for (const PlannedSympatheticResonance& g : plan)
                {
                    SympatheticWindow f;
                    (void)parseSympatheticSound(g.name, f);
                    const Sound k = renderSympatheticResonance(piano, fingerprint, f, kRate, silenceDb);
                    bytes += k.data.size() * sizeof(float);
                    const auto from = static_cast<std::size_t>(2 * g.bar * kRate / kR);
                    if (s.size() < from + k.data.size()) s.resize(from + k.data.size(), 0.0f);
                    for (std::size_t i = 0; i < k.data.size(); ++i) s[from + i] += k.data[i];
                }
                return s;
            };
            const auto distanceDb = [&](const std::vector<float>& x, const std::vector<float>& y) {
                double errorText = 0.0;
                for (std::size_t i = 0; i < std::max(x.size(), y.size()); ++i)
                {
                    const double d = (i < x.size() ? x[i] : 0.0f) - (i < y.size() ? y[i] : 0.0f);
                    errorText += d * d;
                }
                return 10.0 * std::log10(errorText / energy(x) + 1e-30);
            };
            std::size_t bytes120 = 0, bytes60 = 0, bytesSilent80 = 0, bytesSilent60 = 0;
            t = Clock::now();
            const std::vector<float> s120 = sum(exact, km::kSympatheticThresholdDb, bytes120);
            const double time120 = seconds(t);
            t = Clock::now();
            const std::vector<float> s60 = sum(tight, km::kSympatheticThresholdDb, bytes60);
            const double time60 = seconds(t);
            rows << QStringLiteral("Horizont −60 dB gegen −120 dB: Unterschied %1 dB gegen das Mitschwingen; Fenster %2 s gegen %3 s (ein Thread).")
                          .arg(distanceDb(s120, s60), 0, 'f', 1)
                          .arg(time60, 0, 'f', 2)
                          .arg(time120, 0, 'f', 2);
            // a window ends earlier: silent at −80 and −60 dB below its peak instead of −120 dB
            for (const double silence : {80.0, 60.0})
            {
                std::size_t& bytes = silence > 70.0 ? bytesSilent80 : bytesSilent60;
                t = Clock::now();
                const std::vector<float> s = sum(exact, silence, bytes);
                const double time = seconds(t);
                rows << QStringLiteral("Fenster still bei −%1 dB: %2 s (ein Thread), %3 MB gegen %4 MB; Unterschied %5 dB gegen das Mitschwingen.")
                              .arg(silence, 0, 'f', 0)
                              .arg(time, 0, 'f', 2)
                              .arg(static_cast<double>(bytes) / 1048576.0, 0, 'f', 1)
                              .arg(static_cast<double>(bytes120) / 1048576.0, 0, 'f', 1)
                              .arg(distanceDb(s120, s), 0, 'f', 1);
            }
            // the same in one go (the sum of 31e-1): each tone once in full, the stretches merged
            SympatheticWindow whole;
            whole.instrument = f0.instrument;
            std::map<QString, SympatheticTone> tones;
            std::map<int, std::vector<km::OpenStretch>> open;
            for (const PlannedSympatheticResonance& g : exact)
            {
                SympatheticWindow f;
                (void)parseSympatheticSound(g.name, f);
                for (const SympatheticTone& x : f.tones)
                {
                    auto [place, fresh] = tones.try_emplace(x.tone + QLatin1Char('@') + QString::number(x.from + g.bar),
                                                        SympatheticTone{x.tone, x.from + g.bar, x.to + g.bar, x.factor});
                    if (!fresh) place->second.to = std::max(place->second.to, x.to + g.bar);
                }
                for (const auto& [key, stretches] : f.open)
                    for (const km::OpenStretch& x : stretches) open[key].push_back({x.from + g.bar, x.to + g.bar});
                whole.end = std::max(whole.end, f.end + g.bar);
            }
            for (auto& [s, x] : tones) whole.tones.push_back(x);
            for (auto& [key, stretches] : open)
            {
                std::sort(stretches.begin(), stretches.end(), [](const km::OpenStretch& a, const km::OpenStretch& b) { return a.from < b.from; });
                std::vector<km::OpenStretch> horizontalSum;
                for (const km::OpenStretch& x : stretches)
                    if (!horizontalSum.empty() && x.from <= horizontalSum.back().to)
                        horizontalSum.back().to = std::max(horizontalSum.back().to, x.to);
                    else
                        horizontalSum.push_back(x);
                whole.open.emplace_back(key, std::move(horizontalSum));
            }
            t = Clock::now();
            const Sound single = renderSympatheticResonance(piano, fingerprint, whole, kRate);
            const double dragS = seconds(t);
            double deviation = 0.0;
            for (std::size_t i = 0; i < std::max(s120.size(), single.data.size()); ++i)
            {
                const double d = (i < s120.size() ? s120[i] : 0.0f) - (i < single.data.size() ? single.data[i] : 0.0f);
                deviation += d * d;
            }
            rows << QStringLiteral("In einem Zug (Summe wie 31e-1, ein Thread): %1 s = %2 s je s Klang, %3 MB; gegen die Summe der Fenster %4 dB.")
                          .arg(dragS, 0, 'f', 2)
                          .arg(dragS / soundS, 0, 'f', 4)
                          .arg(static_cast<double>(single.data.size() * sizeof(float)) / 1048576.0, 0, 'f', 1)
                          .arg(10.0 * std::log10(deviation / energy(s120) + 1e-30), 0, 'f', 1);
        }
        QFile file(QString::fromLocal8Bit(target));
        REQUIRE(file.open(QIODevice::WriteOnly | QIODevice::Text));
        QTextStream(&file) << rows.join(QLatin1Char('\n')) << '\n';
        for (const QString& z : rows) MESSAGE(z.toStdString());
        toneCache().clear();
        toneCache().setLimit(limit);
    }
}
