/**
 ****************************************************************************************
 * @file   test_LoopPlayback.cpp
 * @brief  Loop, stage 5: sound generator, kit and the seam in the audio engine
 *         (docs/audio/Loop_Konzept.md §5 and §6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - The sound generator without an engine: `render` called by hand, the values counted against
 *   the compute core.
 * - The kit: folder, files, decoding through the `BassEngine`.
 * - The sound generator in the playing mixer of the `BassEngine`.
 *
 * The cases with an engine need an output device; without one they report so and
 * check nothing. The last one plays about three seconds of very soft sound.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "audio/BassEngine.hpp"
#include "composer/Composition.hpp"
#include "composer/AudioRouting.hpp"
#include "loop/Kit.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneCache.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QThread>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kPlayRate = 44100;
constexpr float kPlaySoft = 0.03f;  ///< volume of the case with sound

/// Qt application for one case (program folder for the search for the kit
/// and for the engine).
struct PlaybackApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    std::unique_ptr<QCoreApplication> app;
    PlaybackApp()
    {
        if (QCoreApplication::instance() == nullptr) app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

/// A loop with one channel, one clip and one pattern of four bars of
/// one beat each (16 steps, at 120 BPM 88200 samples), with one track.
Loop beatLoop(std::vector<double> row, double bpm = 120.0)
{
    Loop loop;
    loop.loudness = 1.0;
    loop.bpm = bpm;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("M");
    m.lanes = {{QStringLiteral("A"), QStringLiteral("a.wav"), 1.0, 0.0, false}};
    m.rows = {std::move(row)};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

std::shared_ptr<const Sounds> oneSound(int frames, float value)
{
    Sound k;
    k.data.assign(static_cast<std::size_t>(frames) * 2, value);
    return std::make_shared<const Sounds>(Sounds{std::make_shared<const Sound>(std::move(k))});
}

std::vector<float> render(SoundGenerator& generator, int frames)
{
    std::vector<float> out(static_cast<std::size_t>(frames) * 2, 9.0f);
    generator.render(out.data(), frames);
    return out;
}

std::vector<float> expectedValues(const Program& p, std::int64_t from, int frames)
{
    std::vector<float> out(static_cast<std::size_t>(frames) * 2, 9.0f);
    compute(p.procedure, *p.sounds, from, frames, out.data());
    return out;
}

bool same(const std::vector<float>& a, const std::vector<float>& b)
{
    return a.size() == b.size() && std::memcmp(a.data(), b.data(), a.size() * sizeof(float)) == 0;
}

/// The example from `asset/loop`.
bool loadExample(Loop& loop)
{
    const QString file = QDir(kitFolder()).filePath(QStringLiteral("../drums_demo.lvloop"));
    return loadLoop(file, loop);
}

}  // namespace

// =============================================================================
// The sound generator, called by hand
// =============================================================================

TEST_CASE("Loop sound generator: computes its program block by block and counts the position")
{
    const auto program = buildProgram(beatLoop({1, 0, 0.5, 1}), kPlayRate, oneSound(9000, 0.25f));
    REQUIRE(program->procedure.passFrames == 88200);
    SoundGenerator generator;
    generator.setProgram(program);
    CHECK(generator.program() == program);
    CHECK(generator.position() == 0);

    std::int64_t position = 0;
    for (const int frames : {441, 220, 8167, 3, 30000, 60000})
    {
        CHECK(same(render(generator, frames), expectedValues(*program, position, frames)));
        position += frames;
        CHECK(generator.position() == position);
    }
    // beyond the first pass
    CHECK(generator.position() == 98831);
    CHECK(generator.positionInPass() == 98831 - 88200);

    SUBCASE("the position can be set")
    {
        generator.setPosition(5000);
        CHECK(same(render(generator, 2000), expectedValues(*program, 5000, 2000)));
        CHECK(generator.position() == 7000);
        generator.setPosition(-5);
        CHECK(generator.position() == 0);
    }
    SUBCASE("a new program applies from the next block on and the position continues")
    {
        const auto otherOne = buildProgram(beatLoop({1, 1, 1, 1}), kPlayRate, oneSound(9000, 0.5f));
        generator.setProgram(otherOne);
        CHECK(generator.position() == 98831);  // the same tempo: nothing converted
        CHECK(same(render(generator, 4000), expectedValues(*otherOne, 98831, 4000)));
    }
}

TEST_CASE("Loop sound generator 36-9c: a sound with a lead starts before its beat, across the seam as well")
{
    constexpr std::int64_t kLead = 4410;
    // shorter than the gap between two beats, and longer: then the next beat cuts it
    for (const int length : {9000, 60000})
    {
        CAPTURE(length);
        Sound k;
        k.lead = kLead;
        k.data.resize(static_cast<std::size_t>(length) * 2);
        for (int i = 0; i < length; ++i)
        {
            k.data[static_cast<std::size_t>(2 * i)] = 0.1f + 0.5f * static_cast<float>(i) / static_cast<float>(length);
            k.data[static_cast<std::size_t>(2 * i + 1)] = -0.3f;
        }
        const std::vector<float> data = k.data;
        const auto program = buildProgram(beatLoop({1, 0, 1, 0}), kPlayRate, std::make_shared<const Sounds>(Sounds{std::make_shared<const Sound>(std::move(k))}));
        REQUIRE(program->procedure.passFrames == 88200);
        constexpr int kAll = 2 * 88200;
        std::vector<double> expected(2 * static_cast<std::size_t>(kAll), 0.0);
        const std::int64_t beats[] = {0, 11025, 88200, 99225, 176400};  // steps 0 and 2
        for (int b = 0; b < 5; ++b)
            for (std::int64_t i = 0; i < length; ++i)
            {
                const std::int64_t f = beats[b] - kLead + i;
                if (f < 0 || f >= kAll) continue;
                double fade = b == 0 && f < kLeadInFrames ? static_cast<double>(f) / kLeadInFrames : 1.0;
                if (b < 4 && f >= beats[b + 1]) fade = std::max(0.0, 1.0 - static_cast<double>(f - beats[b + 1]) / kCutFrames);
                for (std::size_t s = 0; s < 2; ++s) expected[2 * static_cast<std::size_t>(f) + s] += fade * data[2 * static_cast<std::size_t>(i) + s];
            }
        const std::vector<float> all = expectedValues(*program, 0, kAll);
        double worst = 0.0;
        for (std::size_t i = 0; i < all.size(); ++i) worst = std::max(worst, std::abs(all[i] - expected[i]));
        CHECK(worst < 1e-6);
        CHECK(all[0] == 0.0f);                                                     // the first beat enters from silence
        CHECK(all[2 * static_cast<std::size_t>(88200 - kLead) + 1] != 0.0f);       // the lead of the second pass, before the seam
        // the same in any blocks
        SoundGenerator generator;
        generator.setProgram(program);
        std::vector<float> blocks;
        for (int done = 0, n = 0; done < kAll; done += n)
        {
            n = std::min(kAll - done, 1 + (done * 7 + 311) % 4001);
            const std::vector<float> piece = render(generator, n);
            blocks.insert(blocks.end(), piece.begin(), piece.end());
        }
        CHECK(same(blocks, all));
    }
}

TEST_CASE("Loop sound generator: silence without a program and the position stays put")
{
    SoundGenerator generator;
    const std::vector<float> block = render(generator, 500);
    CHECK(std::all_of(block.begin(), block.end(), [](float w) { return w == 0.0f; }));
    CHECK(generator.position() == 0);
    CHECK(generator.positionInPass() == 0);

    const auto program = buildProgram(beatLoop({1, 0, 0, 0}), kPlayRate, oneSound(100, 1.0f));
    generator.setProgram(program);
    (void)render(generator, 500);
    CHECK(generator.position() == 500);
    generator.setProgram(nullptr);
    const std::vector<float> silent = render(generator, 500);
    CHECK(std::all_of(silent.begin(), silent.end(), [](float w) { return w == 0.0f; }));
    CHECK(generator.position() == 500);
}

TEST_CASE("Loop sound generator: another tempo leaves the position in the bar and not in time")
{
    const auto sounds = oneSound(100, 1.0f);
    const auto at120 = buildProgram(beatLoop({1, 1, 1, 1}, 120.0), kPlayRate, sounds);
    const auto at60 = buildProgram(beatLoop({1, 1, 1, 1}, 60.0), kPlayRate, sounds);
    REQUIRE(at120->procedure.stepFrames == doctest::Approx(5512.5));
    REQUIRE(at60->procedure.stepFrames == doctest::Approx(11025.0));

    SoundGenerator generator;
    generator.setProgram(at120);
    generator.setPosition(3 * 88200 + 11025);  // fourth pass, on the third step
    generator.setProgram(at60);
    CHECK(generator.position() == 2 * (3 * 88200 + 11025));
    CHECK(generator.positionInPass() == 22050);  // the third step again
    generator.setProgram(at120);
    CHECK(generator.position() == 3 * 88200 + 11025);
}

// =============================================================================
// The kit
// =============================================================================

TEST_CASE("Loop kit: the folder is found and a sound becomes its file")
{
    PlaybackApp app;
    const QString folder = kitFolder();
    REQUIRE_MESSAGE(!folder.isEmpty(), "asset/loop/kit not found from the program folder upward");
    CHECK(folder.endsWith(QStringLiteral("asset/loop/kit")));

    const QString kick = soundFile(QStringLiteral("kit:kick"));
    CHECK(kick == QDir(folder).filePath(QStringLiteral("kick.wav")));
    CHECK(QFileInfo::exists(kick));
    // a kit name never leads out of the folder
    CHECK(soundFile(QStringLiteral("kit:../drums_demo")).isEmpty());
    CHECK(soundFile(QStringLiteral("kit:Kick")).isEmpty());
    CHECK(soundFile(QStringLiteral("kit:")).isEmpty());
    // everything else is a path
    CHECK(soundFile(QStringLiteral("C:/x/clap.wav")) == QStringLiteral("C:/x/clap.wav"));
    CHECK(soundFile(QString()).isEmpty());
}

TEST_CASE("Loop kit: the engine decodes the sounds — stereo; at the requested sample rate")
{
    PlaybackApp app;
    // the tone cache applies to the whole program: sounds that a fake engine stored for the same
    // files in other cases must not sound here (stage 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }
    const QString kick = soundFile(QStringLiteral("kit:kick"));

    const std::vector<float> raw = engine.decodeStereo(kick, 44100, 30.0);
    float peak = 0.0f;
    bool bothSame = true;
    for (std::size_t i = 0; i + 1 < raw.size(); i += 2)
    {
        peak = std::max(peak, std::abs(raw[i]));
        if (raw[i] != raw[i + 1]) bothSame = false;
    }
    MESSAGE("kick.wav at 44100 Hz: " << raw.size() / 2 << " samples, peak " << std::to_string(peak));
    CHECK(raw.size() / 2 == 22050u);  // the file has 22050
    CHECK(bothSame);               // mono to both sides
    CHECK(peak == doctest::Approx(0.9f).epsilon(0.01));

    const std::vector<float> resampled = engine.decodeStereo(kick, 48000, 30.0);
    MESSAGE("kick.wav at 48000 Hz: " << resampled.size() / 2 << " samples");
    CHECK(resampled.size() / 2 > 23900u);
    CHECK(resampled.size() / 2 < 24100u);

    CHECK(engine.decodeStereo(kick, 44100, 0.1).size() / 2 == 4410u);
    CHECK(engine.decodeStereo(QStringLiteral("C:/gibts/nicht.wav"), 44100, 30.0).empty());
    CHECK(engine.decodeStereo(kick, 0, 30.0).empty());

    SUBCASE("loadSounds: one sound per name; what is missing is in the report")
    {
        Loop loop;
        REQUIRE(loadExample(loop));
        QStringList names = loop.soundNames();
        REQUIRE(names.size() == 6);
        REQUIRE(names[0] == QStringLiteral("kit:kick"));
        QStringList report;
        Sounds sounds = loadSounds(names, engine, 44100, &report);
        CHECK(report.isEmpty());
        REQUIRE(sounds.size() == 6u);
        for (const auto& k : sounds)
        {
            REQUIRE(k != nullptr);
            CHECK(k->frames() > 3000);
        }
        CHECK(sounds[0]->frames() == 22050);

        names[1] = QStringLiteral("kit:gibtsnicht");
        sounds = loadSounds(names, engine, 44100, &report);
        REQUIRE(report.size() == 1);
        CHECK(report[0] == QStringLiteral("Sound not loaded: kit:gibtsnicht"));
        CHECK(sounds[1] == nullptr);
        REQUIRE(sounds[2] != nullptr);
        CHECK(sounds[2]->frames() > 3000);
    }
    SUBCASE("the example does not clip: the sum stays below 1")
    {
        Loop loop;
        REQUIRE(loadExample(loop));
        const Procedure procedure = plane(loop, 44100);
        const Sounds sounds = loadSounds(procedure.soundNames, engine, 44100);
        std::vector<float> all(static_cast<std::size_t>(procedure.passFrames) * 2);
        compute(procedure, sounds, 0, static_cast<int>(procedure.passFrames), all.data());
        float largest = 0.0f;
        for (const float value : all) largest = std::max(largest, std::abs(value));
        MESSAGE("drums_demo.lvloop: one pass " << procedure.passFrames << " samples, largest magnitude "
                                                    << std::to_string(largest));
        CHECK(largest > 0.3f);
        CHECK(largest < 1.0f);
    }
}

// =============================================================================
// The sound generator in the playing mixer
// =============================================================================

TEST_CASE("Loop playback: the sound generator plays the example in the mixer of the BassEngine")
{
    PlaybackApp app;
    // the tone cache applies to the whole program: sounds that a fake engine stored for the same
    // files in other cases must not sound here (stage 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }
    const int rate = engine.getSampleRate();
    Loop loop;
    REQUIRE(loadExample(loop));
    QStringList report;
    const auto sounds =
        std::make_shared<const Sounds>(loadSounds(loop.soundNames(), engine, rate, &report));
    REQUIRE(report.isEmpty());

    SoundGenerator generator;  // lives longer than its source in the mixer
    generator.setProgram(buildProgram(loop, rate, sounds));
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kPlaySoft);
    const AudioStreamHandle source = engine.mixerAddGenerator(mixer, &generator);
    REQUIRE(source != INVALID_STREAM);
    REQUIRE(engine.play(mixer));

    // attached paused: the mixer runs, but fetches nothing from it
    QThread::msleep(200);
    CHECK(!engine.isSourcePlaying(source));
    CHECK(generator.position() == 0);

    QElapsedTimer clock;
    clock.start();
    REQUIRE(engine.setSourcePaused(source, false));
    float largest = 0.0f;
    while (clock.elapsed() < 1200)
    {
        float left = 0.0f, right = 0.0f;
        engine.getChannelLevels(mixer, left, right);
        largest = std::max(largest, std::max(left, right));
        QThread::msleep(10);
    }
    const qint64 elapsedMs = clock.elapsed();
    const double playedMs = 1000.0 * static_cast<double>(generator.position()) / rate;
    MESSAGE("in " << elapsedMs << " ms the sound generator stands at " << generator.position() << " samples = "
                  << std::to_string(playedMs) << " ms; largest level of the mixer " << std::to_string(largest));
    CHECK(engine.isSourcePlaying(source));
    CHECK(playedMs > 0.6 * static_cast<double>(elapsedMs));
    CHECK(playedMs < 1.5 * static_cast<double>(elapsedMs));
    CHECK(largest > 0.05f);

    // a new program while running (double tempo): it goes on running
    Loop fasterLoop = loop;
    fasterLoop.bpm = 240.0;
    const std::int64_t beforeChange = generator.position();
    generator.setProgram(buildProgram(fasterLoop, rate, sounds));
    QThread::msleep(400);
    CHECK(generator.position() != beforeChange);

    // pausing: the position stands still and can be set
    REQUIRE(engine.setSourcePaused(source, true));
    QThread::msleep(150);
    const std::int64_t held = generator.position();
    QThread::msleep(200);
    CHECK(generator.position() == held);
    generator.setPosition(0);
    CHECK(generator.position() == 0);

    // on from the start
    REQUIRE(engine.setSourcePaused(source, false));
    QThread::msleep(300);
    CHECK(generator.position() > 0);
    CHECK(generator.position() < rate);

    engine.mixerRemoveSource(source);
    const std::int64_t atEnd = generator.position();
    QThread::msleep(100);
    CHECK(generator.position() == atEnd);  // nobody calls any more after removal
    engine.freeStream(mixer);
}

// Stage 7 (Loop_Konzept §7, risk "repositioning by the audio routing"): the clock of the
// composer is the wall clock, the sound generator runs with the clock of the
// output. How far are the two apart, how unsteady is the distance
// from one timer tick to the next, and do they drift apart? The case reports numbers and
// only checks roughly. `LUMIVIZ_LOOP_MEASUREMENT_S=<seconds>` measures longer (default 6).
TEST_CASE("Loop measurement: the sound generator against the wall clock — distance; jitter; drift")
{
    PlaybackApp app;
    // the tone cache applies to the whole program: sounds that a fake engine stored for the same
    // files in other cases must not sound here (stage 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing measured (" << engine.getLastError().toStdString() << ")");
        return;
    }
    const int rate = engine.getSampleRate();
    Loop loop;
    REQUIRE(loadExample(loop));
    const auto sounds = std::make_shared<const Sounds>(loadSounds(loop.soundNames(), engine, rate));
    SoundGenerator generator;
    generator.setProgram(buildProgram(loop, rate, sounds));
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kPlaySoft);
    const AudioStreamHandle source = engine.mixerAddGenerator(mixer, &generator);
    REQUIRE(source != INVALID_STREAM);
    REQUIRE(engine.play(mixer));
    QThread::msleep(200);

    const int seconds = std::clamp(qEnvironmentVariableIntValue("LUMIVIZ_LOOP_MEASUREMENT_S"), 0, 3600);
    const qint64 durationMs = (seconds > 0 ? seconds : 6) * 1000;
    QElapsedTimer clock;
    clock.start();
    REQUIRE(engine.setSourcePaused(source, false));

    // per timer tick of the composer (33 ms): computed sound minus wall clock, in milliseconds
    struct Probe
    {
        double clockMs;
        double distanceMs;
    };
    std::vector<Probe> probes;
    double largestStep = 0.0;
    double largestGap = 0.0;  // between two probes: this long the measuring thread did not get its turn
    while (clock.elapsed() < durationMs)
    {
        QThread::msleep(33);
        const double now = static_cast<double>(clock.nsecsElapsed()) / 1e6;
        const double toneMs = 1000.0 * static_cast<double>(generator.position()) / rate;
        if (!probes.empty())
        {
            largestStep = std::max(largestStep, std::abs((toneMs - now) - probes.back().distanceMs));
            largestGap = std::max(largestGap, now - probes.back().clockMs);
        }
        probes.push_back({now, toneMs - now});
    }
    engine.mixerRemoveSource(source);
    engine.freeStream(mixer);
    REQUIRE(probes.size() > 60);

    // the first half second does not count (like the grace period of the audio routing)
    const auto mean = [&probes](double fromMs, double toMs) {
        double sum = 0.0;
        int number = 0;
        for (const Probe& p : probes)
            if (p.clockMs >= fromMs && p.clockMs < toMs)
            {
                sum += p.distanceMs;
                ++number;
            }
        return number > 0 ? sum / number : 0.0;
    };
    const double end = probes.back().clockMs;
    const double reason = mean(500.0, 1500.0);
    const double atEnd = mean(end - 1000.0, end + 1.0);
    double smallest = 1e9;
    double largest = -1e9;
    int aboveTolerance = 0;
    for (const Probe& p : probes)
    {
        if (p.clockMs < 500.0) continue;
        smallest = std::min(smallest, p.distanceMs);
        largest = std::max(largest, p.distanceMs);
        if (std::abs(p.distanceMs - reason) > 80.0) ++aboveTolerance;  // AudioRouting::kToleranceMs
    }
    const double driftPpm = (atEnd - reason) / std::max(1.0, end - 1500.0) * 1e6;
    MESSAGE("Measurement over " << std::to_string(end / 1000.0) << " s, " << probes.size() << " probes, rate " << rate
                             << " Hz: base distance (audio ahead of the clock) " << std::to_string(reason) << " ms; at the end "
                             << std::to_string(atEnd) << " ms; smallest " << std::to_string(smallest)
                             << ", largest " << std::to_string(largest) << " ms; largest step from probe to probe "
                             << std::to_string(largestStep) << " ms; Drift " << std::to_string(driftPpm)
                             << " ppm; probes further than 80 ms from the base distance: " << aboveTolerance
                             << "; longest gap of the measuring thread " << std::to_string(largestGap) << " ms");
    // roughly: the sound runs along with the clock
    CHECK(std::abs(atEnd - reason) < 250.0);
}

// Stage 7: the loop as a clip in the composer, with sound: the audio routing ticks like
// the session (33 ms, the wall clock as the clock) through the BassEngine. The clip
// starts after half a second. `LUMIVIZ_LOOP_MEASUREMENT_S=<seconds>` runs
// longer (default 3).
TEST_CASE("Loop in the Composer with audio: the clip plays in the mixer of the BassEngine and stays on the clock")
{
    PlaybackApp app;
    // the tone cache applies to the whole program: sounds that a fake engine stored for the same
    // files in other cases must not sound here (stage 29b)
    lumi::loop::toneCache().clear();
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }
    QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) root.cdUp();
    const QString example = root.filePath(QStringLiteral("asset/loop/drums_demo.lvloop"));
    REQUIRE(QFileInfo::exists(example));

    fake::FakePlayer player;
    player.loudness = kPlaySoft;  // the volume of the player applies to the mixer
    REQUIRE(player.volume() <= 0.05f);
    lumi::composer::Clip clip;
    clip.file = example;
    clip.startMs = 500;
    clip.endMs = 3600000;
    lumi::composer::Channel channel;
    channel.kind = lumi::composer::ChannelKind::Audio;
    channel.clips = {clip};
    lumi::composer::Composition k;
    k.channels = {channel};

    lumi::composer::AudioRouting routing;
    REQUIRE(routing.apply(engine, player));
    const int seconds = std::clamp(qEnvironmentVariableIntValue("LUMIVIZ_LOOP_MEASUREMENT_S"), 0, 3600);
    const qint64 durationMs = (seconds > 0 ? seconds : 3) * 1000;
    QElapsedTimer clock;
    clock.start();
    float largest = 0.0f;
    bool reported = false;
    TrackInfo song;
    int songDuration = 0;
    while (clock.elapsed() < durationMs)
    {
        const lumi::composer::AudioRouting::Result e = routing.bar(k, clock.elapsed(), true);
        if (e.songChanged)
        {
            reported = true;
            song = e.song;
        }
        if (e.hasSong) songDuration = e.songDurationMs;
        float left = 0.0f, right = 0.0f;
        engine.getChannelLevels(routing.mixer(), left, right);
        largest = std::max(largest, std::max(left, right));
        QThread::msleep(33);
    }
    MESSAGE("Loop clip over " << clock.elapsed() << " ms: sources " << routing.sources() << ", davon Loops "
                               << routing.loops() << ", repositioned " << routing.repositionCount()
                               << " times, largest level of the mixer " << std::to_string(largest) << ", Song '"
                               << song.title.toStdString() << "' " << songDuration << " ms");
    CHECK(routing.loops() == 1);
    CHECK(largest > 0.0005f);  // it sounds (very softly)
    CHECK(reported);
    CHECK(song.title == QStringLiteral("drums_demo"));  // the example carries no tags: the file name
    CHECK(songDuration == 32000);                          // 16 bars at 120 BPM
    // on the clock: in such a short time it does not drift away from it (measurement: distance below 10 ms)
    CHECK(routing.repositionCount() == 0);
    routing.releaseHold();
}
