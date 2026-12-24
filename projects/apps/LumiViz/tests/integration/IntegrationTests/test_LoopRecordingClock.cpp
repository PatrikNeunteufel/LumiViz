/**
 * @file test_LoopRecordingClock.cpp
 * @brief Loop, stage 15k-1: recording along with playback — clock, latency, take, window
 *        (docs/audio/Loop_Konzept.md §4p; decisions Patrik WV10-1 a, WR1 a, sketch SK15k-1 a)
 *
 * - `clockOffset`: the median over the blocks during which the clock was running.
 * - `measureLatency` on a computed recording with a known latency; too few clicks: none.
 * - `cutTake`: the take sits at its position, whatever would lie before the recording is silent.
 * - `recordingVersion`: a count-in before bar 0 shifts the clips, the click as a channel of its own.
 * - The latency per pair of input and output is remembered.
 * - The window *Measure latency* and the mode for wave clips in the window *Record sample*,
 *   against a fake engine that plays an ideal device: what is played comes back after
 *   exactly L samples — L is what gets measured, the take sits exactly on the bar.
 * - The loop panel: *Record wave clip...* and *Record...* open the window, *Keep take*
 *   creates the clip or replaces the file of the pattern.
 *
 * Without sound and without a shown window.
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/RecordingClock.hpp"
#include "loop/LatencyWindow.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/BarRuler.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QLabel>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace lumi::loop;
using Marker = IAudioEngine::RecordClockMark;

namespace
{

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopRecordingClock"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

constexpr int kRate = 48000;
constexpr int kBlock = 480;

/// 120 BPM, 4/4, four steps per beat: one bar = 2 s = 96 000 samples at 48 kHz.
Loop fourBars()
{
    Loop loop;
    Pattern d;
    d.name = QStringLiteral("D");
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    loop.pattern = {d};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

}  // namespace

TEST_SUITE("LoopRecordingClock")
{
    TEST_CASE("Loop recording 15k-1: clock; latency; take; version")
    {
        SUBCASE("clockOffset: the median only while the clock was running")
        {
            const std::vector<Marker> markers{{480, 0},     {960, 0},      // before playback: stands still
                                            {1440, 1940}, {1920, 2420}, {2400, 2905}, {2880, 3380}, {3360, 3860}};
            CHECK(clockOffset(markers) == 500);
            CHECK_FALSE(clockOffset({}).has_value());
            CHECK_FALSE(clockOffset({{480, 7}, {960, 7}}).has_value());
        }
        SUBCASE("measureLatency: the clicks found again with 37.5 ms latency")
        {
            const std::int64_t offset = 1000;
            const std::int64_t latency = 1800;  // 37,5 ms
            const std::vector<std::int64_t> clicks = clickPositions(kRate);
            const auto n = static_cast<std::size_t>(measurementFrames(kRate));
            std::vector<float> recording(2 * n, 0.0f);
            for (std::size_t k = 0; k < n; ++k)
            {
                // a little noise and each click where it arrives: k = click − offset + latency
                float value = (k % 7 == 0) ? 0.002f : 0.0f;
                for (const std::int64_t c : clicks) value += clickValue(static_cast<std::int64_t>(k) - (c - offset + latency), kRate);
                recording[2 * k] = value;
                recording[2 * k + 1] = value;
            }
            const LatencyMeasurement m = measureLatency(recording, offset, clicks, kRate);
            REQUIRE(m.ms.has_value());
            CHECK(*m.ms == doctest::Approx(37.5).epsilon(0.005));
            CHECK(m.found == kLatencyClicks);
            CHECK(m.expected == kLatencyClicks);
            CHECK(m.spreadMs < 0.1);
            // only two clicks arrive (a quiet microphone): no measurement
            std::vector<float> soft = recording;
            for (std::size_t k = static_cast<std::size_t>(clicks[2] - offset); k < n; ++k)
                soft[2 * k] = soft[2 * k + 1] = 0.0f;
            const LatencyMeasurement tooLittle = measureLatency(soft, offset, clicks, kRate);
            CHECK_FALSE(tooLittle.ms.has_value());
            CHECK(tooLittle.found == 2);
        }
        SUBCASE("cutTake: at its position; silent at the front; what is missing")
        {
            // sample k carries the value k; the recording lies against the clock with offset 100, latency 30
            std::vector<float> stereo;
            for (int k = 0; k < 1000; ++k) stereo.insert(stereo.end(), {static_cast<float>(k), static_cast<float>(-k)});
            const std::vector<float> take = cutTake(stereo, 100, 30, 200, 260);
            REQUIRE(take.size() == 2 * 60);
            CHECK(take[0] == 130.0f);  // k = 200 − 100 + 30
            CHECK(take[1] == -130.0f);
            CHECK(take[2 * 59] == 189.0f);
            // the recording started too late: silent at the front
            const std::vector<float> late = cutTake(stereo, 100, 30, 50, 80);
            CHECK(late[0] == 0.0f);
            CHECK(late[2 * 20] == 0.0f);   // k = −20 + 20 = 0 → value 0
            CHECK(late[2 * 21] == 1.0f);
            CHECK(cutTake(stereo, 0, 0, 10, 10).empty());
        }
        SUBCASE("recordingVersion: count-in; click; moved clips")
        {
            const Loop loop = fourBars();
            // from bar 0 with one bar of count-in: everything shifts by one bar
            const RecordingVersion f = recordingVersion(loop, {0, 1, 2, Monitor::LoopAndClick});
            CHECK(f.playbackBar == 0);
            CHECK(f.recordingBar == 1);
            CHECK(f.loop.channels[0].clips[0].startBar == 1);
            REQUIRE(f.loop.channels.size() == 2);
            const LoopClip& click = f.loop.channels[1].clips[0];
            CHECK(click.startBar == 0);
            CHECK(click.repeats == 3);  // count-in and two bars of recording
            const Pattern* clickPattern = f.loop.findPattern(click.pattern);
            REQUIRE(clickPattern != nullptr);
            CHECK(clickPattern->lanes[0].sound == QStringLiteral("kit:hat_closed"));
            CHECK(clickPattern->rows[0][0] == 1.0);  // beat one is louder
            CHECK(clickPattern->rows[0][4] == 0.6);
            // from bar 3 with two bars of count-in, Click only until Stop (MH1 a): nothing shifts, the loop
            // ends at bar 3, the click reaches to the maximum length of the take
            const RecordingVersion g = recordingVersion(loop, {3, 2, 0, Monitor::ClickOnly});
            CHECK(g.playbackBar == 1);
            CHECK(g.recordingBar == 3);
            REQUIRE(g.loop.channels.size() == 2);
            REQUIRE(g.loop.channels[0].clips.size() == 1);
            const LoopClip& brief = g.loop.channels[0].clips[0];
            CHECK(brief.startBar == 0);
            CHECK(brief.pattern == QStringLiteral("D (count-in)"));
            CHECK(g.loop.clipBars(brief) == 3);
            REQUIRE(g.loop.channels[1].clips.size() == 1);
            CHECK(g.loop.channels[1].clips[0].startBar == 1);
            CHECK(g.loop.channels[1].clips[0].repeats == 2 + 301);  // count-in, 600 s at 2 s per bar and one more
            CHECK(g.loop.passBars() == 304);  // the player does not jump back during the take
            // Click only from bar 3 for two bars: the loop up to bar 3, the click up to the end of the take
            const RecordingVersion h = recordingVersion(loop, {2, 1, 2, Monitor::ClickOnly});
            CHECK(h.loop.clipBars(h.loop.channels[0].clips[0]) == 2);
            REQUIRE(h.loop.channels[1].clips.size() == 1);
            CHECK(h.loop.channels[1].clips[0].startBar == 1);
            CHECK(h.loop.channels[1].clips[0].repeats == 3);
            // without a count-in, Loop and click: the loop stays whole, the click only in the take
            const RecordingVersion k = recordingVersion(loop, {2, 0, 1, Monitor::LoopAndClick});
            CHECK(k.loop.channels[0].clips[0] == loop.channels[0].clips[0]);
            CHECK(k.loop.channels[1].clips[0].startBar == 2);
            CHECK(k.loop.channels[1].clips[0].repeats == 1);
            CHECK(barFrames(loop, kRate) == doctest::Approx(96000.0));
        }
        SUBCASE("cutFrom: whole repeats stay and the partial one is shortened")
        {
            Loop loop = fourBars();
            loop.pattern[0].rows[0][0] = 1.0;                       // bar 1 of the pattern
            loop.pattern[0].rows[0][3 * loop.stepsPerBar()] = 1.0;  // bar 4 of the pattern
            loop.channels[0].clips[0].repeats = 3;               // bars 0 … 11
            loop.channels[0].clips[0].expression = {{5.0, 0.5}, {7.0, 1.0}};
            loop.channels[0].clips[0].frozen = QString(40, QLatin1Char('a'));
            loop.channels.push_back({QStringLiteral("L"), true, {{QStringLiteral("D"), 8, 1}}});  // entirely behind it
            loop.sanitize();
            cutFrom(loop, 6);
            REQUIRE(loop.channels[0].clips.size() == 2);
            CHECK(loop.channels[0].clips[0].repeats == 1);
            CHECK(loop.channels[0].clips[0].frozen == QString(40, QLatin1Char('a')));  // unchanged: stays frozen
            const LoopClip& brief = loop.channels[0].clips[1];
            CHECK(brief.startBar == 4);
            CHECK(loop.clipBars(brief) == 2);
            CHECK(brief.frozen.isEmpty());
            CHECK(brief.expression == std::vector<LanePoint>{{1.0, 0.5}, {3.0, 1.0}});
            const Pattern* shortPattern = loop.findPattern(brief.pattern);
            REQUIRE(shortPattern != nullptr);
            CHECK(shortPattern->rows[0].size() == static_cast<std::size_t>(2 * loop.stepsPerBar()));
            CHECK(shortPattern->rows[0][0] == 1.0);
            CHECK(loop.channels[1].clips.empty());
            CHECK(loop.passBars() == 6);
        }
        SUBCASE("the indicator light (LD1 a): on briefly per beat; bright on the one")
        {
            const Loop loop = fourBars();  // 120 BPM, 4/4: one beat 24 000, one bar 96 000
            const auto on = static_cast<std::int64_t>(kIndicatorLightS * kRate);  // 5760
            CHECK(indicatorLightAt(-1, loop, kRate) == IndicatorLight::Off);
            CHECK(indicatorLightAt(0, loop, kRate) == IndicatorLight::One);
            CHECK(indicatorLightAt(on - 1, loop, kRate) == IndicatorLight::One);
            CHECK(indicatorLightAt(on, loop, kRate) == IndicatorLight::Off);
            CHECK(indicatorLightAt(24000, loop, kRate) == IndicatorLight::Beat);
            CHECK(indicatorLightAt(72000 + 100, loop, kRate) == IndicatorLight::Beat);
            CHECK(indicatorLightAt(96000, loop, kRate) == IndicatorLight::One);
            CHECK(indicatorLightAt(5 * 96000 + 3 * 24000, loop, kRate) == IndicatorLight::Beat);
            Loop threeQuarter = loop;
            threeQuarter.beatsPerBar = 3;
            CHECK(indicatorLightAt(72000, threeQuarter, kRate) == IndicatorLight::One);
        }
        SUBCASE("SmoothClock: continued between the blocks; at most 50 ms ahead")
        {
            SmoothClock clock;
            CHECK(clock.now(0, kRate) == 0);
            clock.read(1000, 0);
            CHECK(clock.now(10, kRate) == 1480);
            clock.read(1000, 20);  // the same state: the time stays that of the change
            CHECK(clock.now(20, kRate) == 1960);
            CHECK(clock.now(100, kRate) == 1000 + 2400);
            clock.read(2200, 30);
            CHECK(clock.now(30, kRate) == 2200);
        }
        SUBCASE("the latency per pair of input and output")
        {
            Application application;
            OwnSettings settings;
            CHECK_FALSE(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers")).has_value());
            rememberLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers"), 38.0);
            rememberLatencyMs(QStringLiteral("USB/In"), QStringLiteral("Speakers"), 12.0);
            CHECK(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers")) == 38.0);
            CHECK(rememberedLatencyMs(QStringLiteral("USB/In"), QStringLiteral("Speakers")) == 12.0);
            CHECK_FALSE(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Headphones")).has_value());
        }
    }

    TEST_CASE("Loop recording 15k-1: Measure latency against an ideal device")
    {
        Application application;
        OwnSettings settings;
        fake::RecordingEngine engine;
        engine.inputs = {fake::input(3, QStringLiteral("Mic"), true)};
        LatencyWindow window;
        window.set(&engine, 3, QStringLiteral("Mic"), QStringLiteral("Speakers"));
        REQUIRE(window.startMeasurement());
        REQUIRE(window.isMeasuring());
        REQUIRE(engine.generator == window.provider());
        // the ideal device: what the click generator plays arrives after 1800 samples (37.5 ms)
        const std::int64_t latency = 1800;
        std::vector<float> played;
        std::vector<float> block(2 * kBlock);
        // until the window finishes by itself: after that there is no click generator any more
        while (window.isMeasuring())
        {
            engine.generator->render(block.data(), kBlock);
            played.insert(played.end(), block.begin(), block.end());
            std::vector<float> on(2 * kBlock, 0.0f);
            const auto from = static_cast<std::int64_t>(engine.recording.size() / 2);
            for (int i = 0; i < kBlock; ++i)
            {
                const std::int64_t source = from + i - latency;
                if (source >= 0) on[2 * i] = on[2 * i + 1] = played[static_cast<std::size_t>(2 * source)];
            }
            engine.block(on);
            window.bar();
        }
        CHECK_FALSE(window.isMeasuring());
        REQUIRE(window.result().ms.has_value());
        CHECK(*window.result().ms == doctest::Approx(37.5).epsilon(0.005));
        CHECK(window.resultText().startsWith(QStringLiteral("Result: 38 ms (5 of 5 clicks found")));
        double reported = -1.0;
        QObject::connect(&window, &LatencyWindow::latencySelected, [&reported](double ms) { reported = ms; });
        REQUIRE(window.take());
        CHECK(reported == doctest::Approx(37.5).epsilon(0.005));
        CHECK(rememberedLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers")).value_or(0.0) == doctest::Approx(37.5).epsilon(0.005));
    }

    TEST_CASE("Loop recording 15k-1: Record sample for wave clips — the take sits in time")
    {
        Application application;
        OwnSettings settings;
        QTemporaryDir samples;
        REQUIRE(samples.isValid());
        setOwnSampleFolderForTests(samples.path());
        fake::RecordingEngine engine;
        engine.inputs = {fake::input(3, QStringLiteral("Mic"), true)};
        rememberLatencyMs(QStringLiteral("Mic"), QStringLiteral("Speakers"), 25.0);  // 1200 samples

        // the fake playback: the clock runs when the test sets it
        std::int64_t clock = 0;
        bool ready = false;
        Loop played;
        int playbackBar = -1;
        int held = 0;
        RecordingWindow window;
        window.setEngine(&engine);
        RecordingWindow::WaveRecording job;
        job.loop = fourBars();
        job.plan = {2, 1, 0, Monitor::LoopAndClick};  // from bar 3, one bar of count-in, until Stop
        job.output = QStringLiteral("Speakers");
        job.rate = kRate;
        job.play = [&](const Loop& version, int bar) {
            played = version;
            playbackBar = bar;
            return true;
        };
        job.ready = [&] { return ready; };
        job.stop = [&] { ++held; };
        job.clock = [&] { return clock; };
        window.beginWaveClip(job);
        CHECK(window.waveMode());
        CHECK(window.windowTitle() == QStringLiteral("Record wave clip"));
        CHECK(window.latencyMs() == 25.0);  // remembered for Mic and Speakers
        CHECK(window.plan() == WaveRecordingPlan{2, 1, 0, Monitor::LoopAndClick});
        CHECK(window.stripText() == QStringLiteral("bar 2 · count-in | from bar 3 · recording until Stop, to the end of that bar"));

        REQUIRE(window.startRecording());
        CHECK(playbackBar == 1);  // from the count-in bar
        window.bar();           // the loop is still loading: no recording
        CHECK(engine.calls.isEmpty());
        clock = 96000;  // playback starts there (bar 2)
        ready = true;
        window.bar();
        REQUIRE(engine.calls == QStringList{QStringLiteral("start 3 48000 600")});
        // the ideal device: the sample that belongs to the played position s arrives with the
        // latency — its value is s / 1 000 000, which shows whether the take sits on the bar
        const std::int64_t latency = 1200;
        const auto play = [&](int blocks) {
            for (int b = 0; b < blocks; ++b)
            {
                std::vector<float> on(2 * kBlock);
                for (int i = 0; i < kBlock; ++i)
                {
                    const auto value = static_cast<float>(static_cast<double>(clock + i - latency) / 1.0e6);
                    on[2 * i] = on[2 * i + 1] = value;
                }
                clock += kBlock;
                engine.block(on);
                window.bar();
            }
        };
        play(250);  // 2.5 s: heard bar 2 and half of bar 3
        CHECK(window.stripText().contains(QStringLiteral("recording bar 3")));
        REQUIRE(window.stopRecording());  // Stop in bar 3: the take ends at the end of bar 3
        CHECK(window.stripText().contains(QStringLiteral("ends at the end of the bar")));
        play(300);
        REQUIRE(engine.calls.contains(QStringLiteral("stop")));
        CHECK(held == 1);
        CHECK(window.takeBars() == 1);
        REQUIRE(window.frames() == 96000);
        // the take starts exactly at bar 3 (clock 192 000) and ends at bar 4
        const std::vector<float> take = window.result();
        CHECK(take[0] == doctest::Approx(0.192));
        CHECK(take[2 * 95999] == doctest::Approx(0.287999));
        // the version: count-in from bar 2, plus the click
        CHECK(played.channels.size() == 2);

        QString soundRef;
        int start = -1;
        int bars = -1;
        QObject::connect(&window, &RecordingWindow::waveTakeKept, [&](const QString& n, int s, int t) {
            soundRef = n;
            start = s;
            bars = t;
        });
        const QString keep = window.keepTake();
        setOwnSampleFolderForTests(QString());
        CHECK(keep == QStringLiteral("user:take_1"));
        CHECK(soundRef == keep);
        CHECK(start == 2);
        CHECK(bars == 1);
    }

    TEST_CASE("Loop recording 15k-1: Play while recording — remembered; with hint (MH1 a; MH2 a)")
    {
        Application application;
        OwnSettings settings;
        fake::RecordingEngine engine;
        engine.inputs = {fake::input(3, QStringLiteral("Mic"), true)};
        Loop played;
        RecordingWindow window;
        window.setEngine(&engine);
        RecordingWindow::WaveRecording job;
        job.loop = fourBars();
        job.plan = {2, 1, 2};  // with the default, as the panel sends it
        job.rate = kRate;
        job.play = [&](const Loop& version, int) {
            played = version;
            return true;
        };
        job.clock = [] { return std::int64_t{0}; };
        window.beginWaveClip(job);
        auto* choice = window.findChild<QComboBox*>(QStringLiteral("recordPlayWhile"));
        REQUIRE(choice != nullptr);
        CHECK(choice->count() == 3);
        CHECK(choice->currentText() == QStringLiteral("Nothing — record right away"));  // MH2 a: the default
        auto* hint = window.findChild<QLabel*>(QStringLiteral("recordHeadphonesHint"));
        REQUIRE(hint != nullptr);
        CHECK(hint->text().startsWith(QStringLiteral("Without headphones the microphone hears the speakers")));
        // free: the indicator light counts in silently (LD1 a), no latency
        auto* countIn = window.findChild<QComboBox*>(QStringLiteral("recordCountIn"));
        auto* latency = window.findChild<QSpinBox*>(QStringLiteral("recordLatency"));
        REQUIRE(countIn != nullptr);
        REQUIRE(latency != nullptr);
        CHECK(countIn->isEnabled());
        CHECK_FALSE(latency->isEnabled());
        CHECK(window.stripText() ==
              QStringLiteral("the light counts in 1 bar | bar 3 – 4 · recording | nothing plays"));
        // selecting Click only, as with the mouse: remembered, stated in the strip, the loop is silent from the take on
        choice->setCurrentIndex(1);
        Q_EMIT choice->activated(1);
        CHECK(window.plan().monitor == Monitor::ClickOnly);
        CHECK(latency->isEnabled());
        CHECK(window.stripText().endsWith(QStringLiteral("only the click plays")));
        REQUIRE(window.startRecording());
        REQUIRE(played.channels.size() == 2);
        CHECK(played.channels[0].clips[0].pattern == QStringLiteral("D (count-in)"));
        CHECK(played.channels[1].clips[0].repeats == 3);  // count-in and two bars of click
        REQUIRE(window.stopRecording());  // still preparing: keep nothing
        CHECK_FALSE(window.stopRecording());  // ready again

        // a new job with the default: it stays at Click only
        RecordingWindow second;
        second.setEngine(&engine);
        second.beginWaveClip(job);
        CHECK(second.plan().monitor == Monitor::ClickOnly);
    }

    TEST_CASE("Loop recording MH2 a: Nothing — recorded freely like a sample; to whole bars")
    {
        Application application;
        OwnSettings settings;
        QTemporaryDir samples;
        REQUIRE(samples.isValid());
        setOwnSampleFolderForTests(samples.path());
        fake::RecordingEngine engine;
        engine.inputs = {fake::input(3, QStringLiteral("Mic"), true)};
        bool played = false;
        RecordingWindow window;
        window.setEngine(&engine);
        RecordingWindow::WaveRecording job;
        job.loop = fourBars();  // 2 s je Takt
        job.plan = {4, 1, 0};
        job.rate = kRate;
        job.play = [&](const Loop&, int) {
            played = true;
            return true;
        };
        job.clock = [] { return std::int64_t{0}; };
        window.beginWaveClip(job);
        REQUIRE(window.plan().monitor == Monitor::Free);
        REQUIRE(window.startRecording());
        CHECK_FALSE(played);  // nothing is playing
        REQUIRE(engine.calls == QStringList{QStringLiteral("start 3 48000 600")});
        CHECK(window.stripText() == QStringLiteral("counting in with the light… | nothing plays"));
        const auto append = [&engine](int frames, bool tone) {
            std::vector<float> on;
            for (int k = 0; k < frames; ++k)
            {
                const float value = tone ? 0.5f * static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * k / kRate)) : 0.0f;
                on.insert(on.end(), {value, value});
            }
            engine.block(on);
        };
        // LD1 a: the recording is the clock — sample 0 is beat one of the count-in bar
        append(1000, false);
        window.indicatorLightTick();
        CHECK(window.indicatorLight() == IndicatorLight::One);
        append(kRate / 2 - 1000 + 100, false);  // just after beat 2
        window.indicatorLightTick();
        CHECK(window.indicatorLight() == IndicatorLight::Beat);
        // the rest of the count-in, then 0.5 s silence and 2.5 s tone — the onset lies on beat 2
        append(2 * kRate - kRate / 2 - 100, false);
        append(kRate / 2, false);
        append(kRate * 5 / 2, true);
        window.bar();
        CHECK(window.stripText().startsWith(QStringLiteral("recording bar 6")));
        // Stop in bar 6: the recording runs until the end of the bar
        REQUIRE(window.stopRecording());
        CHECK_FALSE(engine.calls.contains(QStringLiteral("stop")));
        CHECK(window.stripText().contains(QStringLiteral("ends at the end of the bar")));
        append(kRate + kRate / 20, false);  // to behind the end of bar 6
        window.bar();
        CHECK(engine.calls.contains(QStringLiteral("stop")));
        // the take: two whole bars from beat one after the count-in; Trim silence only at the back —
        // the half second before the onset stays, otherwise it would move to beat one
        CHECK(window.frames() == 4 * kRate);
        const std::vector<float> take = window.result();
        const auto stays = static_cast<double>(take.size() / 2) / kRate;
        CHECK(stays > 3.0);
        CHECK(stays < 3.2);
        CHECK(take[2 * (kRate / 4)] == 0.0f);                  // silent before the onset
        CHECK(std::abs(take[2 * (kRate / 2 + 60)]) > 0.01f);   // the tone starts after 0.5 s
        CHECK(window.takeBars() == 2);
        CHECK(window.stripText() == QStringLiteral("take: bar 5 – 6 (2 bars) | nothing plays"));

        QString soundRef;
        int start = -1;
        int bars = -1;
        QObject::connect(&window, &RecordingWindow::waveTakeKept, [&](const QString& n, int s, int t) {
            soundRef = n;
            start = s;
            bars = t;
        });
        const QString keep = window.keepTake();
        setOwnSampleFolderForTests(QString());
        CHECK(keep == QStringLiteral("user:take_1"));
        CHECK(start == 4);
        CHECK(bars == 2);
    }

    TEST_CASE("Loop recording 15k-1: the panel — Record wave clip... and Keep take")
    {
        Application application;
        OwnSettings settings;
        ServiceContainer services;
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::RecordingEngine); });
        LoopPanel panel(services);  // not shown
        panel.fresh();
        REQUIRE(panel.recordWaveClip(0, 2, {}, false));
        RecordingWindow* window = panel.waveRecording();
        REQUIRE(window != nullptr);
        CHECK(window->waveMode());
        CHECK(window->plan().startBar == 2);
        CHECK(window->plan().bars == 0);
        // Keep take reports: a wave clip from bar 3, two bars long
        Q_EMIT window->waveTakeKept(QStringLiteral("user:take_1"), 2, 2);
        const Pattern* take = panel.loop().findPattern(QStringLiteral("take_1"));
        REQUIRE(take != nullptr);
        CHECK(take->kind == PatternKind::Wave);
        CHECK(take->bars == 2);
        CHECK(take->wave.file == QStringLiteral("user:take_1"));
        CHECK(panel.loop().channels[0].clips.back().startBar == 2);

        SUBCASE("Record... in the Wave editor: the take replaces the file of the pattern")
        {
            REQUIRE(panel.recordWaveClip(-1, 0, QStringLiteral("take_1"), false));
            CHECK(window->plan().startBar == 2);  // the first clip of the pattern
            CHECK(window->plan().bars == 2);      // as long as the pattern
            Q_EMIT window->waveTakeKept(QStringLiteral("user:take_2"), 2, 2);
            const Pattern* fresh = panel.loop().findPattern(QStringLiteral("take_1"));
            REQUIRE(fresh != nullptr);
            CHECK(fresh->wave.file == QStringLiteral("user:take_2"));
            CHECK(fresh->wave.start == 0.0);
            CHECK(fresh->wave.offset == 0.0);
        }
    }
}
