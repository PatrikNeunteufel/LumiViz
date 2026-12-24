/**
 ****************************************************************************************
 * @file   test_LoopCore.cpp
 * @brief  Loop: model, file `.lvloop` and compute core
 *         (docs/audio/Loop_Konzept.md §4)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a window. The cases on the compute core recount the computed
 * samples — at 44100 Hz, 120 BPM and four steps per beat,
 * one step is 5512.5 samples long.
 *
 * The small loops here have one beat per bar: a pattern of four
 * bars (the shortest length) then has 16 steps and lasts 88200
 * samples.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kCoreRate = 44100;
constexpr std::int64_t kSmall = 88200;  ///< one pass of the small loop

/// A loop with one channel, one clip and a pattern of four bars of
/// one beat each (16 steps), with ONE track. `row` names the first
/// steps, the rest is off.
Loop smallLoop(std::vector<double> row, const QString& sound = QStringLiteral("a.wav"))
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("M");
    m.lanes = {{QStringLiteral("A"), sound, 1.0, 0.0, false}};
    m.rows = {std::move(row)};
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("M"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

/// A drum kit in four-four time: four tracks, two of them with the same sound.
Loop drumLoop()
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("Drums");
    m.lanes = {
        {QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
        {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 0.9, 0.0, false},
        {QStringLiteral("Hi-Hat"), QStringLiteral("kit:hat_closed"), 0.6, 0.2, false},
        {QStringLiteral("Kick 2"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
    };
    m.rows = {
        {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0},
        {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0},
        {1, 0, 0.5, 0},
        std::vector<double>(64, 0.0),
    };
    m.rows[3][63] = 1.0;  // the last step of the pattern
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("Drums"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

/// The loop from the file in the case "wird so gelesen, wie es dort steht".
Loop fileLoop(const QString& clapFile)
{
    Loop loop;
    loop.bpm = 97.5;
    loop.beatsPerBar = 1;
    loop.swing = 0.25;
    loop.loudness = 0.8;
    Pattern m;
    m.name = QStringLiteral("A");
    m.lanes = {
        {QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
        {QStringLiteral("My Clap"), clapFile, 0.8, -0.2, true},
    };
    m.rows = {
        {1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.5, 0},
        {0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0},
    };
    loop.pattern = {m};
    loop.channels = {
        {QStringLiteral("Drums"), true, {{QStringLiteral("A"), 0, 2}, {QStringLiteral("A"), 12, 1}}},
        {QStringLiteral("Off"), false, {}},
    };
    loop.sanitize();
    return loop;
}

const char* const kFileText = R"json({
  "format": "lumiviz-loop",
  "version": 2,
  "bpm": 97.5,
  "beatsPerBar": 1,
  "stepsPerBeat": 4,
  "swing": 0.25,
  "volume": 0.8,
  "patterns": [
    {
      "name": "A",
      "kind": "drumkit",
      "bars": 4,
      "tracks": [
        { "name": "Kick",    "sound": "kit:kick",         "volume": 1.0, "pan":  0.0, "mute": false },
        { "name": "My Clap", "sound": "samples/clap.wav", "volume": 0.8, "pan": -0.2, "mute": true }
      ],
      "rows": [
        [1, 0, 0, 0,   1, 0, 0, 0,   1, 0, 0, 0,   1, 0, 0.5, 0],
        [0, 0, 1, 0,   0, 0, 1, 0,   0, 0, 1, 0,   0, 0, 1, 0]
      ]
    }
  ],
  "channels": [
    { "name": "Drums", "enabled": true, "clips": [
        { "pattern": "A", "start": 0,  "repeat": 2 },
        { "pattern": "A", "start": 12, "repeat": 1 } ] },
    { "name": "Off", "enabled": false, "clips": [] }
  ]
})json";

Sound constantSound(int frames, float value)
{
    Sound k;
    k.data.assign(static_cast<std::size_t>(frames) * 2, value);
    return k;
}

/// A sound of fixed, irregular values (left and right different).
Sound variedSound(int frames, std::uint32_t seed)
{
    Sound k;
    k.data.resize(static_cast<std::size_t>(frames) * 2);
    for (float& value : k.data)
    {
        seed = seed * 1664525u + 1013904223u;
        value = static_cast<float>(seed >> 8) / 8388608.0f - 1.0f;
    }
    return k;
}

/// Sounds shared as values, the way the compute core takes them (stage 29b): an empty one becomes `nullptr`.
Sounds shared(const std::vector<Sound>& values)
{
    Sounds sounds;
    for (const Sound& sound : values) sounds.push_back(sound.data.empty() ? nullptr : std::make_shared<const Sound>(sound));
    return sounds;
}

std::vector<float> computeRange(const Procedure& procedure, const std::vector<Sound>& sounds, std::int64_t from,
                                 int frames)
{
    // prefilled with nonsense: `compute` must overwrite the block completely
    std::vector<float> out(static_cast<std::size_t>(frames) * 2, 9.0f);
    compute(procedure, shared(sounds), from, frames, out.data());
    return out;
}

float leftAt(const std::vector<float>& block, std::int64_t frame)
{
    return block[static_cast<std::size_t>(frame) * 2];
}

}  // namespace

// =============================================================================
// Model and file
// =============================================================================

TEST_CASE("Loop model: channels; clips and the length of a pass")
{
    Loop loop = fileLoop(QStringLiteral("kit:clap"));
    CHECK(loop.stepsPerBar() == 4);
    REQUIRE(loop.channels.size() == 2u);
    REQUIRE(loop.channels[0].clips.size() == 2u);
    // a clip is always a multiple of its pattern in length
    CHECK(loop.clipBars(loop.channels[0].clips[0]) == 8);
    CHECK(loop.clipBars(loop.channels[0].clips[1]) == 4);
    // the pass ends with the last clip; the gap before it is silence
    CHECK(loop.passBars() == 16);
    CHECK(loop.passSteps() == 64);
    CHECK(loop.passMs() == doctest::Approx(64 * 60000.0 / 97.5 / 4));
    CHECK(loop.soundNames() == QStringList{QStringLiteral("kit:kick"), QStringLiteral("kit:clap")});

    SUBCASE("a channel that is off counts for the length as well")
    {
        loop.channels[1].clips = {{QStringLiteral("A"), 16, 1}};
        CHECK(loop.passBars() == 20);
    }
    SUBCASE("an empty loop is one bar of silence")
    {
        Loop empty;
        empty.sanitize();
        CHECK(empty.passBars() == 1);
        CHECK(empty.passSteps() == 16);
        CHECK(empty.passMs() == doctest::Approx(2000.0));
        CHECK(empty.soundNames().isEmpty());
        CHECK(empty.loudness == 0.5);  // the default leaves headroom
    }
    SUBCASE("every sound once; tracks without a sound do not count")
    {
        Pattern two = loop.pattern[0];
        two.name = QStringLiteral("B");
        two.lanes[0].sound.clear();
        two.lanes.push_back({QStringLiteral("Tom"), QStringLiteral("kit:tom"), 1.0, 0.0, false});
        loop.pattern.push_back(two);
        CHECK(loop.soundNames() == QStringList{QStringLiteral("kit:kick"), QStringLiteral("kit:clap"),
                                               QStringLiteral("kit:tom")});
    }
}

TEST_CASE("Loop model: sanitize puts nonsense in order")
{
    Loop loop;
    loop.bpm = 5.0;
    loop.beatsPerBar = 0;
    loop.stepsPerBeat = 99;
    loop.swing = 2.0;
    loop.loudness = -1.0;
    Pattern withoutName;
    withoutName.bars = 0;  // shorter than the shortest length (since S124, B1 a: 1 bar)
    withoutName.lanes = {{QStringLiteral("A"), QStringLiteral("kit:a"), 7.0, -3.0, false},
                       {QStringLiteral("B"), QStringLiteral("kit:b"), 1.0, 0.0, false}};
    withoutName.rows = {{3.0, -1.0, 0.5}};  // one row too few, too short, values outside
    Pattern doubled;
    doubled.name = QStringLiteral("Pattern 1");
    doubled.bars = 999;
    loop.pattern = {withoutName, doubled};
    loop.channels = {{QStringLiteral("K"),
                     true,
                     {{QStringLiteral("Pattern 1"), 6, 0},      // later, without a repeat
                      {QStringLiteral("Gibtsnicht"), 2, 1},     // without a pattern
                      {QStringLiteral("Pattern 1"), -3, 2}}}};  // before the start, overlaps the first
    QStringList report;
    loop.sanitize(&report);

    CHECK(loop.bpm == kBpmMin);
    CHECK(loop.beatsPerBar == 1);
    CHECK(loop.stepsPerBeat == kGridMax);
    CHECK(loop.swing == 1.0);
    CHECK(loop.loudness == 0.0);
    CHECK(loop.pattern[0].name == QStringLiteral("Pattern 1"));
    CHECK(loop.pattern[0].bars == kBarsMin);
    CHECK(loop.pattern[1].bars == kBarsMax);
    CHECK(loop.pattern[0].lanes[0].loudness == 1.0);
    CHECK(loop.pattern[0].lanes[0].pan == -1.0);
    REQUIRE(loop.pattern[0].rows.size() == 2u);
    REQUIRE(loop.pattern[0].rows[0].size() == static_cast<std::size_t>(kBarsMin * kGridMax));
    CHECK(loop.pattern[0].rows[0][0] == 1.0);
    CHECK(loop.pattern[0].rows[0][1] == 0.0);
    CHECK(loop.pattern[0].rows[0][2] == 0.5);
    CHECK(loop.pattern[0].rows[0][3] == 0.0);
    CHECK(loop.pattern[0].rows[1].size() == loop.pattern[0].rows[0].size());

    // the clip without a pattern is gone; the two others: sorted, from bar 0,
    // the earlier one ends after 2 x 1 bar, the later one stays at bar 6 (up to S124, with 4 bars, it moved
    // to 8 — that an overlapping clip moves back is checked by test_LoopDrumEditor.cpp, "setPatternBars")
    REQUIRE(loop.channels[0].clips.size() == 2u);
    CHECK(loop.channels[0].clips[0] == LoopClip{QStringLiteral("Pattern 1"), 0, 2});
    CHECK(loop.channels[0].clips[1] == LoopClip{QStringLiteral("Pattern 1"), 6, 1});
    REQUIRE(report.size() == 2);
    CHECK(report[0] == QStringLiteral("Pattern name used twice: Pattern 1"));
    CHECK(report[1] == QStringLiteral("Pattern not found: Gibtsnicht"));

    loop.bpm = std::numeric_limits<double>::quiet_NaN();
    loop.sanitize();
    CHECK(loop.bpm == 120.0);
}

TEST_CASE("Loop file: a file is read as it stands")
{
    QJsonParseError errorText;
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(kFileText), &errorText);
    REQUIRE(errorText.error == QJsonParseError::NoError);

    Loop loaded;
    REQUIRE(fromJson(doc.object(), loaded));
    CHECK(loaded == fileLoop(QStringLiteral("samples/clap.wav")));

    SUBCASE("and comes back the same from its own JSON")
    {
        Loop again;
        REQUIRE(fromJson(asJson(loaded), again));
        CHECK(again == loaded);
    }
    SUBCASE("without the field volume the default of a new loop applies: headroom")
    {
        QJsonObject without = doc.object();
        without.remove(QStringLiteral("volume"));
        Loop softer;
        REQUIRE(fromJson(without, softer));
        CHECK(softer.loudness == 0.5);
    }
    SUBCASE("another format or version 1 is no loop and the loop stays as it was")
    {
        Loop stays = loaded;
        stays.bpm = 99.0;
        QJsonObject foreign = doc.object();
        foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-composition");
        CHECK(!fromJson(foreign, stays));
        QJsonObject old = doc.object();
        old[QStringLiteral("version")] = 1;
        CHECK(!fromJson(old, stays));
        CHECK(stays.bpm == 99.0);
    }
    SUBCASE("a pattern of unknown kind is left out and so are its clips — both are in the report")
    {
        QJsonObject newer = doc.object();
        QJsonArray pattern = newer.value(QStringLiteral("patterns")).toArray();
        QJsonObject first = pattern[0].toObject();
        // the program has known `instrument` since S110 (stage 9a) — a kind that does not exist
        first[QStringLiteral("kind")] = QStringLiteral("vocals");
        pattern[0] = first;
        newer[QStringLiteral("patterns")] = pattern;
        Loop without;
        QStringList report;
        REQUIRE(fromJson(newer, without, {}, &report));
        CHECK(without.pattern.empty());
        CHECK(without.channels[0].clips.empty());
        REQUIRE(report.size() >= 2);
        CHECK(report[0] == QStringLiteral("Unknown pattern kind 'vocals': A"));
        CHECK(report.contains(QStringLiteral("Pattern not found: A")));
    }
}

TEST_CASE("Loop file: the effects on the clip are in version 3 and version 2 is still read")
{
    // Decisions Patrik S113: E2 b (every clip its own effects), F2 a (field
    // `effects` on the clip, version 3)
    Loop loop = fileLoop(QStringLiteral("samples/clap.wav"));
    REQUIRE(loop.channels[0].clips.size() == 2u);
    CHECK(!loop.channels[0].clips[0].effects.anyOn());
    // the sample of the loop does not exist here — that is in the report and
    // is not part of the question; anything else in it would be a finding
    const auto missingFilesOnly = [](const QStringList& report) {
        return std::all_of(report.begin(), report.end(),
                           [](const QString& row) { return row.startsWith(QStringLiteral("File not found: ")); });
    };

    SUBCASE("a clip without effects does not carry the field; version 3 is written")
    {
        const QJsonObject json = asJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // since S157: voice and offset per note
                                                                                     // (14, test_LoopNoteVoice.cpp); since
                                                                                     // S144: frozen on the clip (13,
                                                                                     // test_LoopFreeze.cpp); since S140: the
                                                                                     // lanes over time (12,
                                                                                     // test_LoopTimeLane.cpp); since S139: the
                                                                                     // fader per channel (11,
                                                                                     // test_LoopCore.cpp); since S136: Legato,
                                                                                     // Slide, Bend (10,
                                                                                     // test_LoopArticulation.cpp); S134: strum,
                                                                                     // strokes, articulations (9,
                                                                                     // test_LoopArticulation.cpp); S132: the
                                                                                     // string of a note and String choice (8,
                                                                                     // test_LoopStringSets.cpp); S124: fxOn on
                                                                                     // the clip (E1 a, 7), patterns from 1 bar
                                                                                     // (B1 a, 6); S118: the chain `path` on the
                                                                                     // clip (test_LoopEffectBlocks.cpp); S115:
                                                                                     // drum tracks with a sample of their own
                                                                                     // or an instrument (4)
        const QJsonObject clip =
            json.value(QStringLiteral("channels")).toArray()[0].toObject().value(QStringLiteral("clips")).toArray()[0].toObject();
        CHECK(!clip.contains(QStringLiteral("effects")));
        CHECK(!clip.contains(QStringLiteral("path")));
    }
    SUBCASE("the effects of a clip come back and the neighbor of the same base stays without")
    {
        ClipEffects& e = loop.channels[0].clips[1].effects;
        e.fetch<ClipDistortion>() = {true, 0.7, 0.2, 0.5};
        e.fetch<ClipEcho>() = {true, EchoTime::Quarter, 0.6, 0.1, 0.8};
        e.fetch<ClipHall>().seconds = 3.5;  // off, but set: the value stays
        CHECK(loop.channels[0].clips[1].effects.anyOn());

        const QJsonObject json = asJson(loop);
        const QJsonArray clips =
            json.value(QStringLiteral("channels")).toArray()[0].toObject().value(QStringLiteral("clips")).toArray();
        CHECK(!clips[0].toObject().contains(QStringLiteral("path")));
        // since version 5 the chain `path`: Distortion, Echo, Reverb — in the order in which they were added
        const QJsonArray series = clips[1].toObject().value(QStringLiteral("path")).toArray();
        REQUIRE(series.size() == 3);
        CHECK(series[0].toObject().value(QStringLiteral("type")).toString() == QStringLiteral("distortion"));
        CHECK(series[1].toObject().value(QStringLiteral("type")).toString() == QStringLiteral("echo"));
        CHECK(series[1].toObject().value(QStringLiteral("time")).toString() == QStringLiteral("1/4"));
        CHECK(series[2].toObject().value(QStringLiteral("type")).toString() == QStringLiteral("reverb"));
        CHECK(series[2].toObject().value(QStringLiteral("on")).toBool(true) == false);

        Loop again;
        QStringList report;
        REQUIRE(fromJson(json, again, {}, &report));
        CHECK(missingFilesOnly(report));
        CHECK(again == loop);
        CHECK(again.channels[0].clips[0].effects == ClipEffects{});
        CHECK(again.channels[0].clips[1].effects.value<ClipHall>().seconds == 3.5);
    }
    SUBCASE("a file of version 2 is read without a report and without effects")
    {
        QJsonObject old = asJson(loop);
        old[QStringLiteral("version")] = 2;
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(old, loaded, {}, &report));
        CHECK(missingFilesOnly(report));
        CHECK(loaded == loop);
    }
    SUBCASE("a newer version is read and reported")
    {
        QJsonObject tomorrow = asJson(loop);
        tomorrow[QStringLiteral("version")] = tomorrow.value(QStringLiteral("version")).toInt() + 1;  // a version of tomorrow
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(tomorrow, loaded, {}, &report));
        CHECK(report.contains(QStringLiteral("File was written by a newer version")));
    }
    SUBCASE("values outside come into their limits and an unknown echo time is in the report")
    {
        ClipEffects& e = loop.channels[0].clips[0].effects;
        e.fetch<ClipEcho>().on = true;
        e.fetch<ClipEcho>().feedback = 5.0;
        e.fetch<ClipHall>().seconds = 100.0;
        e.fetch<ClipDistortion>().mix = -1.0;
        loop.sanitize();
        CHECK(loop.channels[0].clips[0].effects.value<ClipEcho>().feedback == kEchoFeedbackMax);
        CHECK(loop.channels[0].clips[0].effects.value<ClipHall>().seconds == kReverbSecMax);
        CHECK(loop.channels[0].clips[0].effects.value<ClipDistortion>().mix == 0.0);

        QJsonObject json = asJson(loop);
        QJsonArray channels = json.value(QStringLiteral("channels")).toArray();
        QJsonObject channel = channels[0].toObject();
        QJsonArray clips = channel.value(QStringLiteral("clips")).toArray();
        QJsonObject clip = clips[0].toObject();
        QJsonArray series = clip.value(QStringLiteral("path")).toArray();
        REQUIRE(series.size() == 3);  // Distortion, Echo, Reverb
        QJsonObject echo = series[1].toObject();
        REQUIRE(echo.value(QStringLiteral("type")).toString() == QStringLiteral("echo"));
        echo[QStringLiteral("time")] = QStringLiteral("1/3");
        series[1] = echo;
        clip[QStringLiteral("path")] = series;
        clips[0] = clip;
        channel[QStringLiteral("clips")] = clips;
        channels[0] = channel;
        json[QStringLiteral("channels")] = channels;
        Loop loaded;
        QStringList report;
        REQUIRE(fromJson(json, loaded, {}, &report));
        CHECK(report.contains(QStringLiteral("Unknown echo time '1/3'")));
        CHECK(loaded.channels[0].clips[0].effects.value<ClipEcho>().time == EchoTime::DottedEighth);
    }
    SUBCASE("the echo time in beats")
    {
        CHECK(echoBeats(EchoTime::Sixteenth) == 0.25);
        CHECK(echoBeats(EchoTime::DottedEighth) == 0.75);
        CHECK(echoBeats(EchoTime::Half) == 2.0);
    }
}

TEST_CASE("Loop file: save and load; sample paths relative to the file")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    REQUIRE(QDir(folder.path()).mkpath(QStringLiteral("samples")));
    const QString clap = folder.filePath(QStringLiteral("samples/clap.wav"));
    {
        QFile f(clap);
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
    const Loop loop = fileLoop(clap);
    const QString filePath = folder.filePath(QStringLiteral("drums.lvloop"));
    REQUIRE(saveLoop(loop, filePath));

    QFile file(filePath);
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QByteArray content = file.readAll();
    file.close();
    CHECK(content.contains("\"samples/clap.wav\""));
    CHECK(content.contains("\"kit:kick\""));
    CHECK(!content.contains(folder.path().toUtf8()));
    // the steps of a track are on ONE line
    CHECK(content.contains("[1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0.5, 0]"));

    Loop loaded;
    QStringList report;
    REQUIRE(loadLoop(filePath, loaded, &report));
    CHECK(report.isEmpty());
    CHECK(loaded == loop);
    CHECK(loaded.pattern[0].lanes[1].sound == clap);

    SUBCASE("if the sample is missing it is in the report — loading goes on all the same")
    {
        REQUIRE(QFile::remove(clap));
        REQUIRE(loadLoop(filePath, loaded, &report));
        REQUIRE(report.size() == 1);
        CHECK(report[0].startsWith(QStringLiteral("File not found: ")));
        CHECK(loaded == loop);
    }
    SUBCASE("a file that is no JSON does not load")
    {
        const QString broken = folder.filePath(QStringLiteral("kaputt.lvloop"));
        QFile f(broken);
        REQUIRE(f.open(QIODevice::WriteOnly));
        f.write("kein json");
        f.close();
        CHECK(!loadLoop(broken, loaded));
        CHECK(!loadLoop(folder.filePath(QStringLiteral("gibtsnicht.lvloop")), loaded));
    }
}

TEST_CASE("Loop file: the example in asset/loop loads without a report and its sounds are in the kit")
{
    // .../projects/apps/LumiViz/tests/unit/UnitTests -> root of the repo
    QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
    for (int i = 0; i < 6; ++i) root.cdUp();
    const QDir folder(root.filePath(QStringLiteral("asset/loop")));
    REQUIRE_MESSAGE(folder.exists(), folder.path().toStdString());

    Loop loop;
    QStringList report;
    REQUIRE(loadLoop(folder.filePath(QStringLiteral("drums_demo.lvloop")), loop, &report));
    CHECK(report.isEmpty());
    CHECK(loop.pattern.size() == 4u);
    CHECK(loop.channels.size() == 2u);
    CHECK(loop.passBars() == 16);
    const QStringList names = loop.soundNames();
    CHECK(names.size() == 6);
    for (const QString& sound : names)
    {
        REQUIRE_MESSAGE(isKitSound(sound), sound.toStdString());
        const QString file = QStringLiteral("kit/%1.wav").arg(sound.mid(4));
        CHECK_MESSAGE(folder.exists(file), file.toStdString());
    }
    // every sound of the kit occurs in the example
    for (const QString& file : QDir(folder.filePath(QStringLiteral("kit"))).entryList({QStringLiteral("*.wav")}))
    {
        const QString sound = QStringLiteral("kit:") + QFileInfo(file).completeBaseName();
        CHECK_MESSAGE(names.contains(sound), sound.toStdString());
    }
}

// =============================================================================
// Compute core: the procedure
// =============================================================================

TEST_CASE("Loop procedure: voices; positions and volumes of the strikes")
{
    Loop loop = drumLoop();
    const Procedure procedure = plane(loop, kCoreRate);

    CHECK(procedure.rate == kCoreRate);
    CHECK(procedure.stepFrames == doctest::Approx(5512.5));
    CHECK(procedure.passFrames == 352800);  // four bars of 16 steps
    CHECK(procedure.soundNames == QStringList{QStringLiteral("kit:kick"), QStringLiteral("kit:snare"),
                                           QStringLiteral("kit:hat_closed")});
    // one voice per track; two tracks share the sound, not the voice
    REQUIRE(procedure.voices.size() == 4u);
    CHECK(procedure.voices[0].sound == 0);
    CHECK(procedure.voices[1].sound == 1);
    CHECK(procedure.voices[2].sound == 2);
    CHECK(procedure.voices[3].sound == 0);
    // kick on 1, 5, 9, 13 of the first bar
    const std::vector<Strike>& kick = procedure.voices[0].strikes;
    REQUIRE(kick.size() == 4u);
    CHECK(kick[0].frame == 0);
    CHECK(kick[1].frame == 22050);
    CHECK(kick[2].frame == 44100);
    CHECK(kick[3].frame == 66150);
    CHECK(kick[0].left == 1.0f);
    CHECK(kick[0].right == 1.0f);
    // snare: track 0.9
    REQUIRE(procedure.voices[1].strikes.size() == 2u);
    CHECK(procedure.voices[1].strikes[0].left == doctest::Approx(0.9f));
    // hi-hat: track 0.6, panorama 0.2 to the right — left drops, right stays
    const std::vector<Strike>& hiHat = procedure.voices[2].strikes;
    REQUIRE(hiHat.size() == 2u);
    CHECK(hiHat[0].left == doctest::Approx(0.48f));
    CHECK(hiHat[0].right == doctest::Approx(0.6f));
    CHECK(hiHat[1].frame == 11025);  // step 3
    CHECK(hiHat[1].left == doctest::Approx(0.24f));
    CHECK(hiHat[1].right == doctest::Approx(0.3f));
    // the last step of the pattern: 63 x 5512.5 = 347287.5
    REQUIRE(procedure.voices[3].strikes.size() == 1u);
    CHECK(procedure.voices[3].strikes[0].frame == 347288);

    SUBCASE("the volume of the loop applies to all tracks")
    {
        loop.loudness = 0.5;
        const Procedure softer = plane(loop, kCoreRate);
        CHECK(softer.voices[0].strikes[0].left == 0.5f);
        CHECK(softer.voices[2].strikes[0].right == doctest::Approx(0.3f));
    }
    SUBCASE("a muted track has no voice")
    {
        loop.pattern[0].lanes[0].muted = true;
        const Procedure withoutKick = plane(loop, kCoreRate);
        REQUIRE(withoutKick.voices.size() == 3u);
        CHECK(withoutKick.voices[0].sound == 1);
        CHECK(withoutKick.passFrames == 352800);
    }
    SUBCASE("a channel that is off has no voices — the pass stays equally long")
    {
        loop.channels[0].on = false;
        const Procedure silent = plane(loop, kCoreRate);
        CHECK(silent.voices.empty());
        CHECK(silent.passFrames == 352800);
    }
    SUBCASE("a clip repeats its pattern")
    {
        loop.channels[0].clips[0].repeats = 2;
        const Procedure doubled = plane(loop, kCoreRate);
        CHECK(doubled.passFrames == 2 * 352800);
        REQUIRE(doubled.voices.size() == 4u);  // the same voices, more beats
        REQUIRE(doubled.voices[0].strikes.size() == 8u);
        CHECK(doubled.voices[0].strikes[4].frame == 352800);
        CHECK(doubled.voices[0].strikes[7].frame == 352800 + 66150);
    }
    SUBCASE("a clip starts at its bar and before it there is silence")
    {
        loop.channels[0].clips[0].startBar = 4;
        const Procedure later = plane(loop, kCoreRate);
        CHECK(later.passFrames == 2 * 352800);
        CHECK(later.voices[0].strikes[0].frame == 352800);
    }
    SUBCASE("two clips of the same pattern in the channel are the same voices")
    {
        loop.channels[0].clips.push_back({QStringLiteral("Drums"), 8, 1});
        const Procedure two = plane(loop, kCoreRate);
        CHECK(two.passFrames == 3 * 352800);
        REQUIRE(two.voices.size() == 4u);
        REQUIRE(two.voices[0].strikes.size() == 8u);
        CHECK(two.voices[0].strikes[4].frame == 2 * 352800);
    }
    SUBCASE("the same pattern in a second channel makes voices of its own")
    {
        loop.channels.push_back({QStringLiteral("K2"), true, {{QStringLiteral("Drums"), 0, 1}}});
        const Procedure two = plane(loop, kCoreRate);
        CHECK(two.voices.size() == 8u);
        CHECK(two.passFrames == 352800);
    }
    SUBCASE("the tempo and the sample rate determine the positions")
    {
        loop.bpm = 60.0;
        CHECK(plane(loop, kCoreRate).voices[0].strikes[1].frame == 44100);
        CHECK(plane(loop, 48000).voices[0].strikes[1].frame == 48000);
        CHECK(plane(loop, 48000).passFrames == 16 * 48000);
        CHECK(plane(loop, 0).passFrames == 0);
        CHECK(plane(loop, 0).voices.empty());
    }
    SUBCASE("a track without a sound has a voice that is silent")
    {
        loop.pattern[0].lanes[1].sound.clear();
        const Procedure without = plane(loop, kCoreRate);
        CHECK(without.soundNames.size() == 2);
        CHECK(without.voices[1].sound == -1);
    }
}

TEST_CASE("Loop procedure: swing delays every second step")
{
    Loop loop = smallLoop({1, 1, 1, 1});
    {
        const Procedure straight = plane(loop, kCoreRate);
        REQUIRE(straight.voices.size() == 1u);
        const std::vector<Strike>& s = straight.voices[0].strikes;
        REQUIRE(s.size() == 4u);
        CHECK(straight.passFrames == kSmall);
        CHECK(s[1].frame == 5513);   // 5512.5 rounded
        CHECK(s[2].frame == 11025);
        CHECK(s[3].frame == 16538);  // 16537.5 rounded
    }
    loop.swing = 1.0;  // half a step
    {
        const Procedure full = plane(loop, kCoreRate);
        const std::vector<Strike>& s = full.voices[0].strikes;
        CHECK(full.passFrames == kSmall);
        CHECK(s[0].frame == 0);
        CHECK(s[1].frame == 8269);   // 1.5 steps = 8268.75
        CHECK(s[2].frame == 11025);  // the third stays
        CHECK(s[3].frame == 19294);  // 3.5 steps = 19293.75
    }
    loop.swing = 0.5;
    CHECK(plane(loop, kCoreRate).voices[0].strikes[1].frame == 6891);  // 1.25 steps = 6890.625
}

// =============================================================================
// Compute core: the samples
// =============================================================================

TEST_CASE("Loop core: every strike lies on the sample with its volume")
{
    const Procedure procedure = plane(smallLoop({1, 0, 0.5, 0}), kCoreRate);
    Sound sound;
    sound.data = {0.1f, -0.1f, 0.2f, -0.2f, 0.3f, -0.3f};  // three samples, mirrored on the right
    const std::vector<float> block = computeRange(procedure, {sound}, 0, static_cast<int>(2 * kSmall));

    int isPlaying = 0;
    for (std::size_t i = 0; i < block.size(); i += 2)
        if (block[i] != 0.0f) ++isPlaying;
    CHECK(isPlaying == 12);  // two beats, two passes, three samples each
    CHECK(leftAt(block, 0) == 0.1f);
    CHECK(block[1] == -0.1f);
    CHECK(leftAt(block, 1) == 0.2f);
    CHECK(leftAt(block, 2) == 0.3f);
    CHECK(leftAt(block, 3) == 0.0f);
    CHECK(leftAt(block, 11024) == 0.0f);
    CHECK(leftAt(block, 11025) == 0.1f * 0.5f);
    CHECK(leftAt(block, 11027) == 0.3f * 0.5f);
    // the second pass
    CHECK(leftAt(block, kSmall - 1) == 0.0f);
    CHECK(leftAt(block, kSmall) == 0.1f);
    CHECK(leftAt(block, kSmall + 11026) == 0.2f * 0.5f);
}

TEST_CASE("Loop core: the same values no matter in which blocks and from where it is computed")
{
    // two channels, two patterns, a repeated clip, swing; three sounds
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    loop.swing = 0.3;
    Pattern one;
    one.name = QStringLiteral("P1");
    one.lanes = {{QStringLiteral("A"), QStringLiteral("a.wav"), 1.0, 0.0, false},
                   {QStringLiteral("B"), QStringLiteral("b.wav"), 0.8, -0.4, false},
                   {QStringLiteral("C"), QStringLiteral("a.wav"), 0.5, 0.5, false}};
    one.rows = {{1, 0, 0, 1, 1, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0},
                   {0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0.5, 0, 0, 0, 1, 1},
                   {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}};
    Pattern two;
    two.name = QStringLiteral("P2");
    two.lanes = {{QStringLiteral("D"), QStringLiteral("c.wav"), 1.0, 0.0, false}};
    two.rows = {{0.7, 0, 0, 0, 0, 0, 0.3, 0, 0, 0, 0, 0, 0, 0, 0, 1}};
    loop.pattern = {one, two};
    loop.channels = {{QStringLiteral("K1"), true, {{QStringLiteral("P1"), 0, 2}}},
                    {QStringLiteral("K2"), true, {{QStringLiteral("P2"), 4, 1}}}};
    loop.sanitize();
    const Procedure procedure = plane(loop, kCoreRate);
    REQUIRE(procedure.passFrames == 2 * kSmall);
    REQUIRE(procedure.soundNames.size() == 3);
    REQUIRE(procedure.voices.size() == 4u);
    // sounds of different length: shorter and longer than the distance of the beats
    const std::vector<Sound> sounds = {variedSound(3000, 1), variedSound(9000, 2), variedSound(20000, 4)};
    const int total = static_cast<int>(3 * 2 * kSmall);  // three passes
    const std::vector<float> inOnePiece = computeRange(procedure, sounds, 0, total);

    SUBCASE("in unequal blocks")
    {
        std::vector<float> inBlocks(inOnePiece.size(), 9.0f);
        const int sizes[] = {1, 7, 441, 220, 8167, 3, 1024};
        std::int64_t position = 0;
        for (int i = 0; position < total; ++i)
        {
            const int frames = static_cast<int>(std::min<std::int64_t>(sizes[i % 7], total - position));
            compute(procedure, shared(sounds), position, frames, inBlocks.data() + 2 * position);
            position += frames;
        }
        CHECK(std::memcmp(inBlocks.data(), inOnePiece.data(), inOnePiece.size() * sizeof(float)) == 0);
    }
    SUBCASE("right into the middle and also across the border of a pass")
    {
        for (const std::int64_t from : {std::int64_t{200000}, 2 * kSmall - 2500, kSmall + 5513})
        {
            const std::vector<float> part = computeRange(procedure, sounds, from, 5000);
            CHECK(std::memcmp(part.data(), inOnePiece.data() + 2 * from, part.size() * sizeof(float)) == 0);
        }
    }
    SUBCASE("before the start there is silence")
    {
        const std::vector<float> part = computeRange(procedure, sounds, -100, 300);
        for (std::size_t i = 0; i < 200; ++i) CHECK(part[i] == 0.0f);
        CHECK(std::memcmp(part.data() + 200, inOnePiece.data(), 400 * sizeof(float)) == 0);
        const std::vector<float> entirelyBefore = computeRange(procedure, sounds, -500, 100);
        CHECK(std::all_of(entirelyBefore.begin(), entirelyBefore.end(), [](float w) { return w == 0.0f; }));
    }
    SUBCASE("something sounds at all in both halves of the pass")
    {
        const auto isPlaying = [&](std::int64_t from, std::int64_t to) {
            return std::any_of(inOnePiece.begin() + 2 * from, inOnePiece.begin() + 2 * to,
                               [](float w) { return w != 0.0f; });
        };
        CHECK(isPlaying(0, kSmall));
        CHECK(isPlaying(kSmall, 2 * kSmall));
    }
}

TEST_CASE("Loop core: a new strike cuts off the sounding one of the same voice")
{
    // two beats 5513 samples apart, the sound is 10000 long
    const Procedure procedure = plane(smallLoop({1, 1, 0, 0}), kCoreRate);
    const std::vector<float> block = computeRange(procedure, {constantSound(10000, 1.0f)}, 0, 22050);

    CHECK(leftAt(block, 5512) == 1.0f);                   // the first alone
    CHECK(leftAt(block, 5513) == 2.0f);                   // the second sets in, the first still full
    CHECK(leftAt(block, 5513 + 32) == 1.5f);              // the first halfway
    CHECK(leftAt(block, 5513 + 63) == 1.0f + 1.0f / 64.0f);
    CHECK(leftAt(block, 5513 + kCutFrames) == 1.0f);  // the first is gone
    CHECK(leftAt(block, 9999) == 1.0f);
    CHECK(leftAt(block, 10000) == 1.0f);                  // without the cut the first would end here
    CHECK(leftAt(block, 5513 + 9999) == 1.0f);            // the second dies away
    CHECK(leftAt(block, 5513 + 10000) == 0.0f);

    SUBCASE("different voices do not cut each other — they add up")
    {
        Loop loop = smallLoop({1, 0, 0, 0});
        loop.pattern[0].lanes.push_back({QStringLiteral("B"), QStringLiteral("a.wav"), 1.0, 0.0, false});
        loop.pattern[0].rows.push_back({0, 1, 0, 0});
        loop.sanitize();
        const std::vector<float> both =
            computeRange(plane(loop, kCoreRate), {constantSound(10000, 1.0f)}, 0, 22050);
        CHECK(leftAt(both, 5513 + 200) == 2.0f);  // far behind any fade: both full
        CHECK(leftAt(both, 9999) == 2.0f);
        CHECK(leftAt(both, 10000) == 1.0f);       // the first has died away
    }
}

TEST_CASE("Loop core: the release tail reaches into the next pass and before the first there is none")
{
    // a beat on the last step (15 x 5512.5 = 82687.5), the sound is 10000 long
    std::vector<double> row(16, 0.0);
    row[15] = 1.0;
    const Procedure procedure = plane(smallLoop(row), kCoreRate);
    const std::vector<float> block =
        computeRange(procedure, {constantSound(10000, 1.0f)}, 0, static_cast<int>(2 * kSmall));

    CHECK(leftAt(block, 0) == 0.0f);  // no release tail of a pass before it
    CHECK(leftAt(block, 82687) == 0.0f);
    CHECK(leftAt(block, 82688) == 1.0f);
    CHECK(leftAt(block, kSmall) == 1.0f);  // across the boundary
    CHECK(leftAt(block, 92687) == 1.0f);
    CHECK(leftAt(block, 92688) == 0.0f);
    CHECK(leftAt(block, kSmall + 82688) == 1.0f);
}

TEST_CASE("Loop core: where there is nothing to play there is silence")
{
    const auto silent = [](const std::vector<float>& block) {
        return std::all_of(block.begin(), block.end(), [](float w) { return w == 0.0f; });
    };
    SUBCASE("an empty loop")
    {
        Loop empty;
        empty.sanitize();
        const Procedure procedure = plane(empty, kCoreRate);
        CHECK(procedure.passFrames == kSmall);  // one bar of 16 steps
        CHECK(silent(computeRange(procedure, {}, 0, 1000)));
    }
    SUBCASE("a voice without a sound")
    {
        const Procedure procedure = plane(smallLoop({1, 1, 1, 1}), kCoreRate);
        CHECK(silent(computeRange(procedure, {}, 0, 1000)));
        CHECK(silent(computeRange(procedure, {Sound{}}, 0, 1000)));
        const Procedure withoutSound = plane(smallLoop({1, 1, 1, 1}, QString()), kCoreRate);
        CHECK(silent(computeRange(withoutSound, {constantSound(100, 1.0f)}, 0, 1000)));
    }
    SUBCASE("a procedure without a rate")
    {
        const Procedure procedure = plane(smallLoop({1, 1, 1, 1}), 0);
        CHECK(silent(computeRange(procedure, {constantSound(100, 1.0f)}, 0, 1000)));
    }
}
