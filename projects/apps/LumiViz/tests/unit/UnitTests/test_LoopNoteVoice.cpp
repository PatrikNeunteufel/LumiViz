/**
 ****************************************************************************************
 * @file   test_LoopNotenStimme.cpp
 * @brief  Loop, Stufe 31d-9: Stimme und Versatz je Note
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S157: HD2 a,
 *         HD2-1 a, N1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Engine, ohne Qt-Anwendung, ohne Dateien aus dem Repo.
 *
 * - Die Datei (Fassung 14): `voices` am Muster immer; Stimme und Versatz in der Zeile
 *   der Note nur, wenn einer davon gesetzt ist — eine Note ohne bleibt vier Werte lang.
 * - Richten: Stimme 0 … 16, Versatz des Anfangs 0 … < 1, des Endes > −1 … 0, kein Ende
 *   hinter dem Muster; zwei gleiche Toene im selben Schritt mit verschiedenem Versatz
 *   bleiben beide.
 * - Planung: der Versatz verschiebt den Anschlag um genau seinen Bruchteil eines
 *   Schritts und kuerzt oder verlaengert die Dauer; ohne Versatz wie bis Fassung 13.
 * - Pedalplan: ein neuer Anschlag desselben Tons beendet den gehaltenen an seiner
 *   Stelle mit Versatz.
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

constexpr int kRate = 48000;  // bei 120 BPM, 4 Schritten je Schlag: 6000 Abtastwerte, 125 ms je Schritt

/// Ein Instrument-Muster „P" von einem Takt (16 Schritte) mit `noten`, in einem Clip.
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
    CHECK(notes[0].toArray().size() == 4);  // ohne Stimme und Versatz wie bis Fassung 13
    const QJsonArray second = notes[1].toArray();
    REQUIRE(second.size() == 10);
    CHECK(second[4].toInt() == -1);  // Saite: keine
    CHECK(second[5].toInt() == 0);   // keine Artikulationen
    CHECK(second[6].toArray().isEmpty());  // kein Bend
    CHECK(second[7].toInt() == 2);
    CHECK(second[8].toDouble() == 0.25);
    CHECK(second[9].toDouble() == -0.5);

    Loop loaded;
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded == loop);

    // ohne Stimmen: `voices` steht trotzdem da (leer)
    const QJsonObject without = alsJson(instrumentLoop({Note{0, 4, 60}})).value(QStringLiteral("patterns")).toArray().first().toObject();
    CHECK(without.contains(QStringLiteral("voices")));
    CHECK(without.value(QStringLiteral("voices")).toArray().isEmpty());

    // eine Zeile aus Fassung 13 (vier Werte) liest sich ohne Stimme, auf dem Raster
    QJsonObject old = json;
    QJsonArray patterns13 = old.value(QStringLiteral("patterns")).toArray();
    QJsonObject m13 = patterns13.first().toObject();
    // ausdruecklich angehaengt: `QJsonArray{QJsonArray{…}}` liest MSVC als Kopie der inneren Liste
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
    const Loop loop = instrumentLoop({withOffset(0, 1, 60, 1.5, 0.4, 20),     // zu weit: 0,999, 0, Stimme 16
                                      withOffset(1, 1, 60, -0.2, -3.0, -3),   // 0, −0,999, Stimme 0
                                      withOffset(15, 1, 62, 0.5, 0.0),        // reichte bis 16,5: Ende −0,5
                                      withOffset(8, 1, 67, 0.5, 0.0),         // zwei gleiche Toene im Schritt 8 …
                                      withOffset(8, 1, 67, 0.0, 0.0),         // … mit verschiedenem Versatz
                                      withOffset(8, 1, 67, 0.0, 0.0)},        // derselbe Anfang: faellt weg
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
    // Schritt 8: nach dem Versatz sortiert, beide da
    CHECK(m.notes[2].step == 8);
    CHECK(m.notes[2].startOffset == 0.0);
    CHECK(m.notes[3].step == 8);
    CHECK(m.notes[3].startOffset == 0.5);
    // die letzte endet am Ende des Musters, nicht dahinter
    CHECK(m.notes[4].step == 15);
    CHECK(noteStart(m.notes[4]) + noteDuration(m.notes[4]) == doctest::Approx(16.0));
}

TEST_CASE("Loop notes 31d-9 Offset in the planning: onset and duration")
{
    // ohne Versatz: auf dem Raster, Dauer in ganzen Schritten — wie bis Fassung 13
    const Loop without = instrumentLoop({Note{2, 2, 60}, Note{8, 4, 62}});
    const Procedure a = plane(without, kRate);
    CHECK(a.stepFrames == 6000.0);
    CHECK(strokes(a) == std::vector<std::int64_t>{12000, 48000});
    CHECK(without.noteMs(without.pattern.front().notes[0]) == 250);
    CHECK(a.soundNames.contains(toneSound(QStringLiteral("piano"), 60, 250)));

    // mit Versatz: ein halber Schritt spaeter, ein halber Schritt kuerzer
    const Loop with = instrumentLoop({withOffset(2, 2, 60, 0.5, -0.5), Note{8, 4, 62}});
    const Procedure b = plane(with, kRate);
    CHECK(strokes(b) == std::vector<std::int64_t>{15000, 48000});
    CHECK(with.noteMs(with.pattern.front().notes[0]) == 188);  // 1,5 Schritte = 187,5 ms
    CHECK(b.soundNames.contains(toneSound(QStringLiteral("piano"), 60, 188)));

    // ein Vorschlag kuerzer als ein Schritt: 0,3 bis 0,8
    const Loop suggestion = instrumentLoop({withOffset(4, 1, 65, 0.3, -0.5)});
    CHECK(strokes(plane(suggestion, kRate)) == std::vector<std::int64_t>{25800});
    CHECK(suggestion.noteMs(suggestion.pattern.front().notes[0]) == 63);  // 0,5 Schritte = 62,5 ms
}

TEST_CASE("Loop notes 31d-9 Offset in the pedal plan: the same tone with an offset strikes anew")
{
    Loop loop = instrumentLoop({Note{0, 1, 60}, withOffset(2, 1, 60, 0.5, 0.0)});
    loop.pattern.front().timeLanes.from(ControlLane::Sustain) = {LanePoint{0.0, 1.0}};
    loop.sanitize();
    const Pattern& m = loop.pattern.front();
    REQUIRE(m.notes.size() == 2);
    // das Pedal haelt die erste bis zum neuen Anschlag desselben Tons bei 2,5
    CHECK(heldUntil(loop, m, 1, 0, 0) == doctest::Approx(2.5));
    CHECK(heldMs(loop, m, 1, 0, 0) == 313);  // 2,5 Schritte = 312,5 ms
}
