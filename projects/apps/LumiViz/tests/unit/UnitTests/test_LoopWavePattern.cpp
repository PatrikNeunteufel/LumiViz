/**
 * @file test_LoopWavePattern.cpp
 * @brief Loop, stage 15b: model and file of the wave pattern (docs/audio/Loop_Konzept.md §4p,
 *        "Was festliegt"; decisions by Patrik WV1 a to WV9 a, S168)
 *
 * - The file (version 16): `kind: "wave"` with all fields, always written, without
 *   `swingOffset`; read back bit for bit equal; the file named like a
 *   sample layer (an own one by name, otherwise a path relative to the file), what is missing in the report.
 * - `sanitize`: the limits from "Was festliegt", 512 bars only for wave patterns, of the lanes
 *   only Expression and Pitch, the sections of Autotune sorted and without overlap.
 * - The origin after *Bounce* (WV7 a) in the wrapper of a `.lvclip`.
 * - The wrappers from §4o carry wave patterns without a version of their own; `convertGrid` converts placement,
 *   bars and lanes by beats, excerpt and Autotune stay.
 * - A wave pattern without a file does not sound: no sounds, no voices (the sound with a
 *   file is computed by stage 15c, test_LoopWaveSound.cpp).
 *
 * Without audio, without a window, without a Qt application.
 */

#include <doctest.h>

#include "loop/Exchange.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Sample.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cmath>
#include <limits>

using namespace lumi::loop;

namespace
{

/// A wave pattern with every field away from the default.
Pattern fullWave(const QString& file)
{
    Pattern m;
    m.name = QStringLiteral("Voc");
    m.kind = PatternKind::Wave;
    m.bars = 8;
    WaveSpec& w = m.wave;
    w.file = file;
    w.start = 1.25;
    w.end = 9.5;
    w.offset = -2.5;  // a pickup of two and a half steps
    w.gainDb = -3.0;
    w.fadeInMs = 15.0;
    w.fadeOutMs = 120.0;
    w.referenceBpm = 96.0;
    w.followsTempo = true;
    w.pitchKind = PitchKind::Voice;
    w.autotune.rootNote = 9;
    w.autotune.scale = Scale::Minor;
    w.autotune.strength = 0.8;
    w.autotune.speedMs = 35.0;
    w.autotune.sections = {{1.5, 2.0, 69, -12, 1.0, 0.0}, {2.5, 3.25, 72, 0, 0.6, 50.0}};
    m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {16.0, 0.5}};
    m.timeLanes.from(ControlLane::Pitch) = {{4.0, 0.0}, {8.0, 2.0}};
    return m;
}

/// A loop with the wave pattern in one channel, two repeats from bar 1.
Loop loopWith(const Pattern& wave)
{
    Loop loop;
    loop.bpm = 100.0;
    loop.pattern = {wave};
    loop.channels = {{QStringLiteral("Vocals"), true, {{wave.name, 1, 2}}}};
    loop.sanitize();
    return loop;
}

/// A drum clip as origin (as *Bounce* stores it): one channel, one clip from bar 0.
Loop drumClip()
{
    Loop source;
    source.bpm = 100.0;
    Pattern d;
    d.name = QStringLiteral("Beat");
    d.bars = 1;
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    d.rows = {std::vector<double>(16, 0.0)};
    d.rows[0][0] = 1.0;
    d.rows[0][8] = 0.7;
    source.pattern = {d};
    source.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Beat"), 3, 2}}}};
    source.sanitize();
    const std::optional<Loop> clip = clipFile(source, 0, 0);
    REQUIRE(clip.has_value());
    return *clip;
}

}  // namespace

TEST_SUITE("LoopWavePattern")
{
    TEST_CASE("Loop Wave 15b: file — version 16; all fields; read again")
    {
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString file = QDir(folder.path()).filePath(QStringLiteral("takes/voc.wav"));
        REQUIRE(QDir(folder.path()).mkpath(QStringLiteral("takes")));
        {
            QFile f(file);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        const Loop loop = loopWith(fullWave(file));

        const QJsonObject json = asJson(loop, folder.path());
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        const QJsonArray pattern = json.value(QStringLiteral("patterns")).toArray();
        REQUIRE(pattern.size() == 1);
        const QJsonObject o = pattern[0].toObject();
        CHECK(o.value(QStringLiteral("kind")).toString() == QStringLiteral("wave"));
        CHECK(o.value(QStringLiteral("file")).toString() == QStringLiteral("takes/voc.wav"));  // relative to the file
        CHECK_FALSE(o.contains(QStringLiteral("swingOffset")));  // RS1-1 a: wave patterns have none
        CHECK(o.value(QStringLiteral("pitchMethod")).toString() == QStringLiteral("voice"));
        const QJsonObject autotune = o.value(QStringLiteral("autotune")).toObject();
        CHECK(autotune.value(QStringLiteral("scale")).toString() == QStringLiteral("minor"));
        CHECK(autotune.value(QStringLiteral("sections")).toArray().size() == 2);

        Loop back;
        QStringList report;
        REQUIRE(fromJson(json, back, folder.path(), &report));
        CHECK(report.isEmpty());
        CHECK(back == loop);
        CHECK(back.pattern[0].kind == PatternKind::Wave);
        CHECK(back.pattern[0].wave.file == QDir::cleanPath(file));

        SUBCASE("all fields always written — even with the defaults")
        {
            Pattern empty;
            empty.name = QStringLiteral("Leer");
            empty.kind = PatternKind::Wave;
            const QJsonObject l = asJson(loopWith(empty)).value(QStringLiteral("patterns")).toArray()[0].toObject();
            for (const char* field : {"name", "bars", "kind", "file", "start", "end", "offset", "gain", "fadeIn",
                                     "fadeOut", "referenceBpm", "followTempo", "pitchMethod", "lanes", "autotune",
                                     "origin"})
            {
                CAPTURE(field);
                CHECK(l.contains(QLatin1String(field)));
            }
            CHECK(l.value(QStringLiteral("origin")).toObject().isEmpty());
            const QJsonObject a = l.value(QStringLiteral("autotune")).toObject();
            for (const char* field : {"key", "scale", "strength", "speed", "sections"})
            {
                CAPTURE(field);
                CHECK(a.contains(QLatin1String(field)));
            }
        }
        SUBCASE("an own sample by name; what is missing is in the report")
        {
            QTemporaryDir samples;
            REQUIRE(samples.isValid());
            setOwnSampleFolderForTests(samples.path());
            {
                QFile f(QDir(samples.path()).filePath(QStringLiteral("take_1.wav")));
                REQUIRE(f.open(QIODevice::WriteOnly));
            }
            Pattern own = fullWave(QStringLiteral("user:take_1"));
            Pattern missing = fullWave(QStringLiteral("user:take_2"));
            missing.name = QStringLiteral("Voc 2");
            Pattern filePath = fullWave(QDir(folder.path()).filePath(QStringLiteral("weg.wav")));
            filePath.name = QStringLiteral("Voc 3");
            Loop three;
            three.pattern = {own, missing, filePath};
            three.sanitize();
            const QJsonObject j = asJson(three, folder.path());
            CHECK(j.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("file")).toString() ==
                  QStringLiteral("user:take_1"));
            Loop loaded;
            QStringList rows;
            REQUIRE(fromJson(j, loaded, folder.path(), &rows));
            setOwnSampleFolderForTests(QString());
            CHECK(loaded == three);
            REQUIRE(rows.size() == 2);
            CHECK(rows[0] == QStringLiteral("Sample not found: user:take_2"));
            CHECK(rows[1].startsWith(QStringLiteral("File not found: ")));
        }
        SUBCASE("version 15 still reads; it does not know a Wave pattern")
        {
            // a loop without wave patterns: read unchanged, as before
            Loop old;
            Pattern d;
            d.name = QStringLiteral("D");
            d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
            old.pattern = {d};
            old.sanitize();
            QJsonObject j = asJson(old);
            j[QStringLiteral("version")] = 15;
            Loop loaded;
            QStringList rows;
            REQUIRE(fromJson(j, loaded, {}, &rows));
            CHECK(rows.isEmpty());
            CHECK(loaded == old);
        }
    }

    TEST_CASE("Loop Wave 15b: sanitize — the limits")
    {
        Pattern m = fullWave(QStringLiteral("/irgendwo/voc.wav"));
        m.bars = 600;
        m.swingOffset = 0.4;
        m.instrument = QStringLiteral("piano");
        m.notes = {Note{0, 1, 60}};
        m.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
        m.timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        m.timeLanes.from(ControlLane::Vibrato) = {{0.0, 20.0}};
        m.timeLanes.switchControl = {{QStringLiteral("unaCorda"), {{0.0, 1.0}}}};
        WaveSpec& w = m.wave;
        w.gainDb = 40.0;
        w.fadeInMs = -5.0;
        w.fadeOutMs = 1.0e6;
        w.referenceBpm = std::numeric_limits<double>::quiet_NaN();
        w.pitchKind = static_cast<PitchKind>(7);
        w.start = -1.0;
        w.offset = -1.0e9;
        w.autotune.rootNote = 14;
        w.autotune.strength = 2.0;
        w.autotune.speedMs = 900.0;
        w.autotune.sections = {
            {3.0, 4.0, 200, 80, 1.5, -10.0},  // target tone, cents, Strength, Speed into their limits
            {1.0, 3.5, 60, 0, 1.0, 0.0},      // overlaps the next one: that one starts where this one ends
            {5.0, 5.0, 62, 0, 1.0, 0.0},      // without length: goes
            {-2.0, 0.5, 64, -80, 1.0, 0.0},   // start from 0
        };
        Loop loop = loopWith(m);
        const Pattern& r = loop.pattern[0];

        CHECK(r.bars == kWaveBarsMax);
        CHECK(r.swingOffset == 0.0);
        CHECK(r.instrument.isEmpty());
        CHECK(r.notes.empty());
        CHECK(r.lanes.empty());
        CHECK(r.rows.empty());
        CHECK(r.timeLanes.from(ControlLane::Sustain).empty());
        CHECK(r.timeLanes.from(ControlLane::Vibrato).empty());
        CHECK(r.timeLanes.switchControl.empty());
        CHECK(r.timeLanes.from(ControlLane::Expression).size() == 2);  // stay
        CHECK(r.timeLanes.from(ControlLane::Pitch).size() == 2);
        CHECK(r.wave.gainDb == kWaveGainMaxDb);
        CHECK(r.wave.fadeInMs == 0.0);
        CHECK(r.wave.fadeOutMs == kWaveFadeMaxMs);
        CHECK(r.wave.referenceBpm == 120.0);
        CHECK(r.wave.pitchKind == PitchKind::General);
        CHECK(r.wave.start == 0.0);
        CHECK(r.wave.offset == -static_cast<double>(kWaveBarsMax * loop.stepsPerBar()));
        const Autotune& a = r.wave.autotune;
        CHECK(a.rootNote == 11);
        CHECK(a.strength == 1.0);
        CHECK(a.speedMs == kAutotuneSpeedMaxMs);
        REQUIRE(a.sections.size() == 3);
        CHECK(a.sections[0] == AutotuneSection{0.0, 0.5, 64, -kAutotuneCentMax, 1.0, 0.0});
        CHECK(a.sections[1] == AutotuneSection{1.0, 3.5, 60, 0, 1.0, 0.0});
        CHECK(a.sections[2] == AutotuneSection{3.5, 4.0, 127, kAutotuneCentMax, 1.0, 0.0});

        SUBCASE("an empty excerpt reaches to the end")
        {
            Pattern k = fullWave(QStringLiteral("/x.wav"));
            k.wave.start = 4.0;
            k.wave.end = 3.0;
            CHECK(loopWith(k).pattern[0].wave.end == 0.0);
        }
        SUBCASE("512 bars only for Wave patterns; the others carry no Wave specs")
        {
            Pattern d;
            d.name = QStringLiteral("D");
            d.bars = 600;
            d.wave = fullWave(QStringLiteral("/x.wav")).wave;
            Pattern i = d;
            i.name = QStringLiteral("I");
            i.kind = PatternKind::Instrument;
            Loop two;
            two.pattern = {d, i};
            two.sanitize();
            CHECK(two.pattern[0].bars == kBarsMax);
            CHECK(two.pattern[1].bars == kBarsMax);
            CHECK(two.pattern[0].wave == WaveSpec{});
            CHECK(two.pattern[1].wave == WaveSpec{});
            CHECK(maxBars(PatternKind::Wave) == 512);
        }
    }

    TEST_CASE("Loop Wave 15b: the origin after a bounce in the wrapper of a .lvclip")
    {
        Pattern m = fullWave(QStringLiteral("/x.wav"));
        m.wave.origin = Origin(drumClip());
        const Loop loop = loopWith(m);

        const QJsonObject o = asJson(loop).value(QStringLiteral("patterns")).toArray()[0].toObject();
        const QJsonObject envelope = o.value(QStringLiteral("origin")).toObject();
        CHECK(envelope.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-clip"));
        CHECK(envelope.value(QStringLiteral("version")).toInt() == kExchangeFormatVersion);
        CHECK(envelope.value(QStringLiteral("loop")).toObject().value(QStringLiteral("version")).toInt() == kLoopFormatVersion);

        // the file does not exist — the report says so; not what is missing in the origin
        const QString missing = QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(QStringLiteral("/x.wav")));
        Loop back;
        QStringList report;
        REQUIRE(fromJson(asJson(loop), back, {}, &report));
        CHECK(report == QStringList{missing});
        CHECK(back == loop);
        const Origin& h = back.pattern[0].wave.origin;
        REQUIRE_FALSE(h.empty());
        CHECK(h.clip().channels.size() == 1);
        CHECK(h.clip().channels[0].clips[0].startBar == 0);
        CHECK(h.clip().channels[0].clips[0].repeats == 2);

        SUBCASE("equal means: the same small loop and not the same pointer")
        {
            CHECK(Origin(drumClip()) == Origin(drumClip()));
            Loop different = drumClip();
            different.pattern[0].rows[0][4] = 0.5;
            CHECK_FALSE(Origin(different) == Origin(drumClip()));
            CHECK_FALSE(Origin() == Origin(drumClip()));
            CHECK(Origin() == Origin());
        }
        SUBCASE("an origin that is no .lvclip: empty with a line in the report")
        {
            QJsonObject j = asJson(loop);
            QJsonArray pattern = j.value(QStringLiteral("patterns")).toArray();
            QJsonObject w = pattern[0].toObject();
            QJsonObject broken = w.value(QStringLiteral("origin")).toObject();
            broken[QStringLiteral("format")] = QStringLiteral("lumiviz-track");
            w[QStringLiteral("origin")] = broken;
            pattern[0] = w;
            j[QStringLiteral("patterns")] = pattern;
            Loop loaded;
            QStringList rows;
            REQUIRE(fromJson(j, loaded, {}, &rows));
            CHECK(loaded.pattern[0].wave.origin.empty());
            CHECK(rows == QStringList{missing, QStringLiteral("Bounce origin not readable: Voc")});
        }
    }

    TEST_CASE("Loop Wave 15b: wrappers from §4o and convertGrid")
    {
        const Loop loop = loopWith(fullWave(QStringLiteral("/x.wav")));

        SUBCASE("in .lvpattern; .lvclip and .lvtrack without a version of their own")
        {
            const std::optional<Loop> pattern = patternFile(loop, QStringLiteral("Voc"));
            const std::optional<Loop> clip = clipFile(loop, 0, 0);
            const std::optional<Loop> lane = trackFile(loop, 0);
            REQUIRE(pattern.has_value());
            REQUIRE(clip.has_value());
            REQUIRE(lane.has_value());
            for (const auto& [kind, part] : {std::pair{ExchangeKind::Pattern, *pattern}, std::pair{ExchangeKind::Clip, *clip},
                                            std::pair{ExchangeKind::Lane, *lane}})
            {
                CAPTURE(static_cast<int>(kind));
                const QByteArray text = exchangeText(kind, part);
                Loop loaded;
                REQUIRE(exchangeFromText(text, kind, loaded));
                CHECK(loaded == part);
                CHECK(loaded.pattern[0].kind == PatternKind::Wave);
            }
        }
        SUBCASE("same grid: bit for bit; the pattern is reused")
        {
            Loop part = *patternFile(loop, QStringLiteral("Voc"));
            const Loop previous = part;
            (void)convertGrid(part, part.beatsPerBar, part.stepsPerBeat);
            CHECK(part == previous);
            Loop target = loop;
            const Insertion e = insertInto(target, part, ExchangeKind::Pattern, 0, 5);
            CHECK(e.renamed.isEmpty());
            CHECK(target.pattern.size() == 1);
        }
        SUBCASE("another grid: placement; bars; lanes by beats; excerpt and Autotune stay")
        {
            Loop part = *patternFile(loop, QStringLiteral("Voc"));  // 4/4 with 4 steps per beat
            (void)convertGrid(part, 3, 2);                             // 3/4 with 2 steps per beat
            const Pattern& r = part.pattern[0];
            const WaveSpec& previous = loop.pattern[0].wave;
            CHECK(r.bars == 11);  // 32 beats in bars of 3, rounded up
            CHECK(r.wave.offset == doctest::Approx(-1.25));
            CHECK(r.timeLanes.from(ControlLane::Pitch)[1].position == doctest::Approx(4.0));
            CHECK(r.wave.start == previous.start);
            CHECK(r.wave.end == previous.end);
            CHECK(r.wave.autotune == previous.autotune);
        }
        SUBCASE("a Wave pattern with more than 64 bars stays long when converted")
        {
            Pattern longLength = fullWave(QStringLiteral("/x.wav"));
            longLength.bars = 200;
            Loop part = *patternFile(loopWith(longLength), QStringLiteral("Voc"));
            (void)convertGrid(part, 2, 4);
            CHECK(part.pattern[0].bars == 400);
        }
    }

    TEST_CASE("Loop Wave 15b: without a file it does not sound — no sounds and no voices")
    {
        // with a file it sounds since stage 15c (test_LoopWaveSound.cpp)
        const Loop loop = loopWith(fullWave(QString()));
        CHECK(loop.soundNames().isEmpty());
        const Procedure procedure = plane(loop, 44100);
        CHECK(procedure.voices.empty());
        CHECK(loop.passBars() == 1 + 2 * 8);  // the clip counts with its length
    }
}
