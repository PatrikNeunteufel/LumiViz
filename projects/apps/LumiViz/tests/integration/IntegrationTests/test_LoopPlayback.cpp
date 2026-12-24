/**
 ****************************************************************************************
 * @file   test_LoopWiedergabe.cpp
 * @brief  Loop, Stufe 5: Klangerzeuger, Kit und die Naht in der Audio-Engine
 *         (docs/audio/Loop_Konzept.md §5 und §6)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - Der Klangerzeuger ohne Engine: `render` von Hand gerufen, die Werte gegen
 *   den Rechenkern gezaehlt.
 * - Das Kit: Ordner, Dateien, Dekodieren ueber die `BassEngine`.
 * - Der Klangerzeuger im spielenden Mixer der `BassEngine`.
 *
 * Die Faelle mit Engine brauchen ein Ausgabegeraet; ohne melden sie das und
 * pruefen nichts. Der letzte spielt etwa drei Sekunden sehr leisen Ton.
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
constexpr float kPlaySoft = 0.03f;  ///< Lautstaerke des Falls mit Ton

/// Qt-Anwendung fuer einen Fall (Programmordner fuer die Suche nach dem Kit
/// und fuer die Engine).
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

/// Ein Loop mit einem Kanal, einem Clip und einem Muster von vier Takten zu
/// je einem Schlag (16 Schritte, bei 120 BPM 88200 Abtastwerte), mit einer Spur.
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

/// Das Beispiel aus `asset/loop`.
bool loadExample(Loop& loop)
{
    const QString file = QDir(kitFolder()).filePath(QStringLiteral("../drums_demo.lvloop"));
    return loadLoop(file, loop);
}

}  // namespace

// =============================================================================
// Der Klangerzeuger, von Hand gerufen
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
    // ueber den ersten Durchlauf hinaus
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
        CHECK(generator.position() == 98831);  // gleiches Tempo: nichts umgerechnet
        CHECK(same(render(generator, 4000), expectedValues(*otherOne, 98831, 4000)));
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
    const std::vector<float> still = render(generator, 500);
    CHECK(std::all_of(still.begin(), still.end(), [](float w) { return w == 0.0f; }));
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
    generator.setPosition(3 * 88200 + 11025);  // vierter Durchlauf, auf dem dritten Schritt
    generator.setProgram(at60);
    CHECK(generator.position() == 2 * (3 * 88200 + 11025));
    CHECK(generator.positionInPass() == 22050);  // wieder der dritte Schritt
    generator.setProgram(at120);
    CHECK(generator.position() == 3 * 88200 + 11025);
}

// =============================================================================
// Das Kit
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
    // ein Kit-Name fuehrt nie aus dem Ordner hinaus
    CHECK(soundFile(QStringLiteral("kit:../drums_demo")).isEmpty());
    CHECK(soundFile(QStringLiteral("kit:Kick")).isEmpty());
    CHECK(soundFile(QStringLiteral("kit:")).isEmpty());
    // alles andere ist ein Pfad
    CHECK(soundFile(QStringLiteral("C:/x/clap.wav")) == QStringLiteral("C:/x/clap.wav"));
    CHECK(soundFile(QString()).isEmpty());
}

TEST_CASE("Loop kit: the engine decodes the sounds — stereo; at the requested sample rate")
{
    PlaybackApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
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
    CHECK(raw.size() / 2 == 22050u);  // die Datei hat 22050
    CHECK(bothSame);               // Mono auf beide Seiten
    CHECK(peak == doctest::Approx(0.9f).epsilon(0.01));

    const std::vector<float> um = engine.decodeStereo(kick, 48000, 30.0);
    MESSAGE("kick.wav at 48000 Hz: " << um.size() / 2 << " samples");
    CHECK(um.size() / 2 > 23900u);
    CHECK(um.size() / 2 < 24100u);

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
// Der Klangerzeuger im spielenden Mixer
// =============================================================================

TEST_CASE("Loop playback: the sound generator plays the example in the mixer of the BassEngine")
{
    PlaybackApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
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

    SoundGenerator generator;  // lebt laenger als seine Quelle im Mixer
    generator.setProgram(buildProgram(loop, rate, sounds));
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    engine.setVolume(mixer, kPlaySoft);
    const AudioStreamHandle source = engine.mixerAddGenerator(mixer, &generator);
    REQUIRE(source != INVALID_STREAM);
    REQUIRE(engine.play(mixer));

    // angehalten eingehaengt: der Mixer laeuft, holt bei ihr aber nichts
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

    // ein neues Programm im Lauf (doppeltes Tempo): es laeuft weiter
    Loop fasterLoop = loop;
    fasterLoop.bpm = 240.0;
    const std::int64_t beforeChange = generator.position();
    generator.setProgram(buildProgram(fasterLoop, rate, sounds));
    QThread::msleep(400);
    CHECK(generator.position() != beforeChange);

    // anhalten: die Stelle bleibt stehen und laesst sich setzen
    REQUIRE(engine.setSourcePaused(source, true));
    QThread::msleep(150);
    const std::int64_t held = generator.position();
    QThread::msleep(200);
    CHECK(generator.position() == held);
    generator.setPosition(0);
    CHECK(generator.position() == 0);

    // weiter von vorn
    REQUIRE(engine.setSourcePaused(source, false));
    QThread::msleep(300);
    CHECK(generator.position() > 0);
    CHECK(generator.position() < rate);

    engine.mixerRemoveSource(source);
    const std::int64_t atEnd = generator.position();
    QThread::msleep(100);
    CHECK(generator.position() == atEnd);  // nach dem Entfernen ruft niemand mehr
    engine.freeStream(mixer);
}

// Stufe 7 (Loop_Konzept §7, Risiko „Nachsetzen der Tonfuehrung"): die Uhr des
// Composers ist die Wanduhr, der Klangerzeuger laeuft mit dem Takt der
// Ausgabe. Wie weit liegen die zwei auseinander, wie unruhig ist der Abstand
// von Takt zu Takt, und laufen sie auseinander? Der Fall meldet Zahlen und
// prueft nur grob. `LUMIVIZ_LOOP_MESSUNG_S=<Sekunden>` misst laenger (Vorgabe 6).
TEST_CASE("Loop measurement: the sound generator against the wall clock — distance; jitter; drift")
{
    PlaybackApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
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

    const int seconds = std::clamp(qEnvironmentVariableIntValue("LUMIVIZ_LOOP_MESSUNG_S"), 0, 3600);
    const qint64 durationMs = (seconds > 0 ? seconds : 6) * 1000;
    QElapsedTimer clock;
    clock.start();
    REQUIRE(engine.setSourcePaused(source, false));

    // je Takt des Composers (33 ms): gerechneter Ton minus Wanduhr, in Millisekunden
    struct Probe
    {
        double clockMs;
        double distanceMs;
    };
    std::vector<Probe> probes;
    double largestStep = 0.0;
    double largestGap = 0.0;  // zwischen zwei Proben: so lange kam der Messfaden nicht dran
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

    // die erste halbe Sekunde zaehlt nicht (wie die Schonfrist der Tonfuehrung)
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
        if (std::abs(p.distanceMs - reason) > 80.0) ++aboveTolerance;  // Tonfuehrung::kToleranzMs
    }
    const double driftPpm = (atEnd - reason) / std::max(1.0, end - 1500.0) * 1e6;
    MESSAGE("Measurement over " << std::to_string(end / 1000.0) << " s, " << probes.size() << " probes, rate " << rate
                             << " Hz: base distance (audio ahead of the clock) " << std::to_string(reason) << " ms; at the end "
                             << std::to_string(atEnd) << " ms; smallest " << std::to_string(smallest)
                             << ", largest " << std::to_string(largest) << " ms; largest step from probe to probe "
                             << std::to_string(largestStep) << " ms; Drift " << std::to_string(driftPpm)
                             << " ppm; probes further than 80 ms from the base distance: " << aboveTolerance
                             << "; longest gap of the measuring thread " << std::to_string(largestGap) << " ms");
    // grob: der Ton laeuft mit der Uhr mit
    CHECK(std::abs(atEnd - reason) < 250.0);
}

// Stufe 7: der Loop als Clip im Composer, mit Ton — die Tonfuehrung taktet wie
// die Sitzung (33 ms, die Wanduhr als Uhr) ueber die BassEngine. Der Clip
// beginnt nach einer halben Sekunde. `LUMIVIZ_LOOP_MESSUNG_S=<Sekunden>` laeuft
// laenger (Vorgabe 3).
TEST_CASE("Loop in the Composer with audio: the clip plays in the mixer of the BassEngine and stays on the clock")
{
    PlaybackApp app;
    // der Tonspeicher gilt fuer das ganze Programm: Klaenge, die eine Engine aus Pappe in
    // anderen Faellen zu denselben Dateien gelegt hat, sollen hier nicht klingen (Stufe 29b)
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
    player.loudness = kPlaySoft;  // die Lautstaerke des Players gilt fuer den Mixer
    REQUIRE(player.volume() <= 0.05f);
    lumi::composer::Clip clip;
    clip.file = example;
    clip.startMs = 500;
    clip.endMs = 3600000;
    lumi::composer::Channel channel;
    channel.art = lumi::composer::ChannelKind::Audio;
    channel.clips = {clip};
    lumi::composer::Composition k;
    k.channels = {channel};

    lumi::composer::AudioRouting routing;
    REQUIRE(routing.apply(engine, player));
    const int seconds = std::clamp(qEnvironmentVariableIntValue("LUMIVIZ_LOOP_MESSUNG_S"), 0, 3600);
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
    CHECK(largest > 0.0005f);  // es klingt (sehr leise)
    CHECK(reported);
    CHECK(song.title == QStringLiteral("drums_demo"));  // das Beispiel traegt keine Tags: der Dateiname
    CHECK(songDuration == 32000);                          // 16 Takte bei 120 BPM
    // an der Uhr: in so kurzer Zeit laeuft er ihr nicht davon (Messung: Abstand unter 10 ms)
    CHECK(routing.repositionCount() == 0);
    routing.releaseHold();
}
