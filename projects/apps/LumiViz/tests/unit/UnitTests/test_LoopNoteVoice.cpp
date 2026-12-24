/**
 ****************************************************************************************
 * @file   test_LoopNoteVoice.cpp
 * @brief  Loop, stage 31d-9: voice and offset per note
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions by Patrik S157: HD2 a,
 *         HD2-1 a, N1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without audio, without engine, without a Qt application, without files from the repo.
 *
 * - The file (version 14): `voices` always on the pattern; voice and offset in the line
 *   of the note only if one of them is set — a note without them stays four values long.
 * - Sanitizing: voice 0 … 16, offset of the start 0 … < 1, of the end > −1 … 0, no end
 *   past the pattern; two equal tones in the same step with different offsets
 *   both stay.
 * - Planning: the offset shifts the onset by exactly its fraction of a
 *   step and shortens or lengthens the duration; without an offset as up to version 13.
 * - Pedal plan: a new onset of the same tone ends the held one at its
 *   position with offset.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/TimeLane.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 48000;  // at 120 BPM, 4 steps per beat: 6000 samples, 125 ms per step

/// An instrument pattern "P" of one bar (16 steps) with `notes`, in a clip.
Loop instrumentLoop(std::vector<Note> notes, QStringList voices = {})
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.bars = 1;
    m.instrument = QStringLiteral("piano");
    m.notes = std::move(notes);
    m.voices = std::move(voices);
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), 0, 1)}}};
    loop.sanitize();
    return loop;
}

Note withOffset(int step, int length, int height, double start, double end, int voice = 0)
{
    Note note{step, length, height};
    note.startOffset = start;
    note.endOffset = end;
    note.voice = voice;
    return note;
}

std::vector<std::int64_t> strokes(const Procedure& procedure)
{
    std::vector<std::int64_t> frames;
    for (const Voice& voice : procedure.voices)
        for (const Strike& strike : voice.strikes) frames.push_back(strike.frame);
    std::sort(frames.begin(), frames.end());
    return frames;
}

}  // namespace

TEST_CASE("Loop notes 31d-9 Voice and offset in the file (version 14)")
{
    const Loop loop = instrumentLoop({Note{0, 4, 60}, withOffset(4, 2, 64, 0.25, -0.5, 2)},
                                     {QStringLiteral("Left hand"), QStringLiteral("Right hand")});
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    const QJsonObject pattern = json.value(QStringLiteral("patterns")).toArray().first().toObject();
    CHECK(pattern.value(QStringLiteral("voices")).toArray() ==
          QJsonArray{QStringLiteral("Left hand"), QStringLiteral("Right hand")});
    const QJsonArray notes = pattern.value(QStringLiteral("notes")).toArray();
    REQUIRE(notes.size() == 2);
    CHECK(notes[0].toArray().size() == 4);  // without voice and offset as up to version 13
    const QJsonArray second = notes[1].toArray();
    REQUIRE(second.size() == 10);
    CHECK(second[4].toInt() == -1);  // String: none
    CHECK(second[5].toInt() == 0);   // no articulations
    CHECK(second[6].toArray().isEmpty());  // no bend
    CHECK(second[7].toInt() == 2);
    CHECK(second[8].toDouble() == 0.25);
    CHECK(second[9].toDouble() == -0.5);

    Loop loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == loop);

    // without voices: `voices` is there nevertheless (empty)
    const QJsonObject without = alsJson(instrumentLoop({Note{0, 4, 60}})).value(QStringLiteral("patterns")).toArray().first().toObject();
    CHECK(without.contains(QStringLiteral("voices")));
    CHECK(without.value(QStringLiteral("voices")).toArray().isEmpty());

    // a line from version 13 (four values) reads without a voice, on the grid
    QJsonObject old = json;
    QJsonArray patterns13 = old.value(QStringLiteral("patterns")).toArray();
    QJsonObject m13 = patterns13.first().toObject();
    // appended explicitly: MSVC reads `QJsonArray{QJsonArray{…}}` as a copy of the inner list
    QJsonArray rows13;
    rows13.append(QJsonArray{4, 2, 64, 1.0});
    m13[QStringLiteral("notes")] = rows13;
    m13.remove(QStringLiteral("voices"));
    patterns13[0] = m13;
    old[QStringLiteral("patterns")] = patterns13;
    old[QStringLiteral("version")] = 13;
    Loop thirteen;
    REQUIRE(fromJson(old, thirteen));
    REQUIRE(thirteen.pattern.front().notes.size() == 1);
    const Note& n = thirteen.pattern.front().notes.front();
    CHECK(n.voice == 0);
    CHECK(n.startOffset == 0.0);
    CHECK(n.endOffset == 0.0);
    CHECK(thirteen.pattern.front().voices.isEmpty());
}

TEST_CASE("Loop notes 31d-9 Voice and offset sanitized")
{
    QStringList many;
    for (int i = 1; i <= 20; ++i) many << QStringLiteral("V%1").arg(i);
    const Loop loop = instrumentLoop({withOffset(0, 1, 60, 1.5, 0.4, 20),     // too far: 0.999, 0, voice 16
                                      withOffset(1, 1, 60, -0.2, -3.0, -3),   // 0, −0.999, voice 0
                                      withOffset(15, 1, 62, 0.5, 0.0),        // would reach to 16.5: end −0.5
                                      withOffset(8, 1, 67, 0.5, 0.0),         // two equal tones in step 8 …
                                      withOffset(8, 1, 67, 0.0, 0.0),         // … with different offsets
                                      withOffset(8, 1, 67, 0.0, 0.0)},        // the same start: is dropped
                                     many);
    const Pattern& m = loop.pattern.front();
    CHECK(m.voices.size() == kVoicesMax);
    REQUIRE(m.notes.size() == 5);
    CHECK(m.notes[0].voice == kVoicesMax);
    CHECK(m.notes[0].startOffset == kOffsetMax);
    CHECK(m.notes[0].endOffset == 0.0);
    CHECK(m.notes[1].voice == 0);
    CHECK(m.notes[1].startOffset == 0.0);
    CHECK(m.notes[1].endOffset == -kOffsetMax);
    CHECK(noteDuration(m.notes[1]) > 0.0);
    // Step 8: sorted by offset, both there
    CHECK(m.notes[2].step == 8);
    CHECK(m.notes[2].startOffset == 0.0);
    CHECK(m.notes[3].step == 8);
    CHECK(m.notes[3].startOffset == 0.5);
    // the last one ends at the end of the pattern, not past it
    CHECK(m.notes[4].step == 15);
    CHECK(noteStart(m.notes[4]) + noteDuration(m.notes[4]) == doctest::Approx(16.0));
}

TEST_CASE("Loop notes 31d-9 Offset in the planning: onset and duration")
{
    // without an offset: on the grid, duration in whole steps — as up to version 13
    const Loop without = instrumentLoop({Note{2, 2, 60}, Note{8, 4, 62}});
    const Procedure a = plane(without, kRate);
    CHECK(a.stepFrames == 6000.0);
    CHECK(strokes(a) == std::vector<std::int64_t>{12000, 48000});
    CHECK(without.noteMs(without.pattern.front().notes[0]) == 250);
    CHECK(a.soundNames.contains(toneSound(QStringLiteral("piano"), 60, 250)));

    // with an offset: half a step later, half a step shorter
    const Loop with = instrumentLoop({withOffset(2, 2, 60, 0.5, -0.5), Note{8, 4, 62}});
    const Procedure b = plane(with, kRate);
    CHECK(strokes(b) == std::vector<std::int64_t>{15000, 48000});
    CHECK(with.noteMs(with.pattern.front().notes[0]) == 188);  // 1.5 steps = 187.5 ms
    CHECK(b.soundNames.contains(toneSound(QStringLiteral("piano"), 60, 188)));

    // a grace note shorter than a step: 0.3 to 0.8
    const Loop suggestion = instrumentLoop({withOffset(4, 1, 65, 0.3, -0.5)});
    CHECK(strokes(plane(suggestion, kRate)) == std::vector<std::int64_t>{25800});
    CHECK(suggestion.noteMs(suggestion.pattern.front().notes[0]) == 63);  // 0.5 steps = 62.5 ms
}

TEST_CASE("Loop notes 31d-9 Offset in the pedal plan: the same tone with an offset strikes anew")
{
    Loop loop = instrumentLoop({Note{0, 1, 60}, withOffset(2, 1, 60, 0.5, 0.0)});
    loop.pattern.front().timeLanes.from(ControlLane::Sustain) = {LanePoint{0.0, 1.0}};
    loop.sanitize();
    const Pattern& m = loop.pattern.front();
    REQUIRE(m.notes.size() == 2);
    // the pedal holds the first one until the new onset of the same tone at 2.5
    CHECK(heldUntil(loop, m, 1, 0, 0) == doctest::Approx(2.5));
    CHECK(heldMs(loop, m, 1, 0, 0) == 313);  // 2.5 steps = 312.5 ms
}
