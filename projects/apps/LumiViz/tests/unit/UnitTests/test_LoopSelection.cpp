/**
 ****************************************************************************************
 * @file   test_LoopSelection.cpp
 * @brief  Loop: several steps or notes of a pattern at once — the rules
 *         (docs/audio/Loop_Konzept.md §4i, stage 13; decisions V1 a, V2 a, V3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Pure functions on the model: without sound, without a window, without a Qt application.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Selection.hpp"
#include "loop/Loop.hpp"

#include <vector>

using namespace lumi::loop;

namespace
{

/// A drum kit pattern with three tracks of eight steps each:
/// Kick  1 . . . 1 . . .
/// Snare . . 0.5 . . . 1 .
/// Hat   . . . . . . . 1
Pattern drumPattern()
{
    Pattern m;
    m.name = QStringLiteral("M");
    m.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                {QStringLiteral("Snare"), QStringLiteral("kit:snare"), 1.0, 0.0, false},
                {QStringLiteral("Hat"), QStringLiteral("kit:hat_closed"), 1.0, 0.0, false}};
    m.rows = {{1, 0, 0, 0, 1, 0, 0, 0}, {0, 0, 0.5, 0, 0, 0, 1, 0}, {0, 0, 0, 0, 0, 0, 0, 1}};
    return m;
}

/// An instrument pattern of 16 steps: C4 from 0 (2 long), E4 from 2 (1), G4 from 4 (4), C5 from 12 (4).
Pattern notePattern()
{
    Pattern m;
    m.name = QStringLiteral("N");
    m.kind = PatternKind::Instrument;
    m.notes = {{0, 2, 60, 1.0}, {2, 1, 64, 0.5}, {4, 4, 67, 0.8}, {12, 4, 72, 1.0}};
    return m;
}

constexpr int kNoteSteps = 16;

}  // namespace

TEST_CASE("Loop selection steps: copy takes exactly the marked ones with their placement to each other")
{
    const Pattern m = drumPattern();
    // a range: kick and snare, steps 0 to 3 — the empty ones count too
    std::vector<StepPlace> range;
    for (int lane = 0; lane < 2; ++lane)
        for (int step = 0; step < 4; ++step) range.push_back({lane, step});
    const StepCopy copy = copySteps(m, range);
    CHECK(copy.parts.size() == 8u);
    CHECK(copy.lanes == 2);
    CHECK(copy.steps == 4);
    CHECK(copy.parts[0] == StepCopy::Part{0, 0, 1.0});
    CHECK(copy.parts[6] == StepCopy::Part{1, 2, 0.5});  // the volume goes along
    CHECK(startOf(range) == StepPlace{0, 0});

    // scattered (V2 a): snare step 6 and hat step 7 — the start is the corner at their top left
    const std::vector<StepPlace> scattered = {{2, 7}, {1, 6}, {1, 6}, {9, 9}};  // duplicate and invalid ones do not count
    const StepCopy two = copySteps(m, scattered);
    CHECK(two.parts.size() == 2u);
    CHECK(two.lanes == 2);
    CHECK(two.steps == 2);
    CHECK(two.parts[0] == StepCopy::Part{1, 1, 1.0});
    CHECK(two.parts[1] == StepCopy::Part{0, 0, 1.0});
    CHECK(copySteps(m, {}).empty());
    CHECK(copySteps(m, {{5, 0}}).empty());
}

TEST_CASE("Loop selection steps: insert replaces the copied range — or only adds to it")
{
    Pattern m = drumPattern();
    std::vector<StepPlace> firstHalfBar;
    for (int lane = 0; lane < 2; ++lane)
        for (int step = 0; step < 4; ++step) firstHalfBar.push_back({lane, step});
    const StepCopy copy = copySteps(m, firstHalfBar);

    SUBCASE("replace (V1 a): where the copy is empty it is empty afterwards")
    {
        std::vector<StepPlace> inserted;
        CHECK(insertSteps(m, copy, {0, 4}, true, &inserted) == 0);
        CHECK(m.rows[0] == std::vector<double>{1, 0, 0, 0, 1, 0, 0, 0});
        // the snare on step 6 is gone, in its place the quiet one from step 2 is on 6
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0.5, 0});
        CHECK(m.rows[2] == drumPattern().rows[2]);  // the hat was not in the copy
        CHECK(inserted.size() == 8u);
        CHECK(inserted.front() == StepPlace{0, 4});
    }
    SUBCASE("add: what is set at the target stays")
    {
        CHECK(insertSteps(m, copy, {1, 4}, false) == 0);  // one track lower: kick onto snare, snare onto hat
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 1, 0, 1, 0});  // step 4 new, step 6 stays
        CHECK(m.rows[2] == std::vector<double>{0, 0, 0, 0, 0, 0, 0.5, 1});
    }
    SUBCASE("what does not fit is cut off and counted — set steps are counted")
    {
        // from step 6: only two of the four steps fit; step 2 of the snare (set) falls out
        std::vector<StepPlace> inserted;
        CHECK(insertSteps(m, copy, {0, 6}, true, &inserted) == 1);
        CHECK(m.rows[0] == std::vector<double>{1, 0, 0, 0, 1, 0, 1, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0, 0});
        CHECK(inserted.size() == 4u);
        // below the last track: the snare row of the copy has no room
        Pattern bottom = drumPattern();
        CHECK(insertSteps(bottom, copy, {2, 0}, true) == 1);
        CHECK(bottom.rows[2] == std::vector<double>{1, 0, 0, 0, 0, 0, 0, 1});
    }
    SUBCASE("scattered steps replace only their positions (V2 a)")
    {
        const StepCopy two = copySteps(m, {{0, 0}, {0, 4}});  // the two kicks, four steps apart
        Pattern target = drumPattern();
        target.rows[2] = {0, 1, 1, 1, 0, 1, 1, 1};
        CHECK(insertSteps(target, two, {2, 0}, true) == 0);
        // only steps 0 and 4 of the hat are written, everything in between stays
        CHECK(target.rows[2] == std::vector<double>{1, 1, 1, 1, 1, 1, 1, 1});
    }
}

TEST_CASE("Loop selection steps: clear; shift up to the edge; rotate in a circle")
{
    Pattern m = drumPattern();
    SUBCASE("clear")
    {
        CHECK(clearSteps(m, {{0, 0}, {0, 1}, {1, 2}}));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 1, 0, 0, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0, 0, 0, 0, 1, 0});
        CHECK_FALSE(clearSteps(m, {{0, 1}, {7, 7}}));  // nothing set, nothing to do
    }
    SUBCASE("shift: the steps move along and so do the markers")
    {
        std::vector<StepPlace> places = {{0, 0}, {1, 2}};
        REQUIRE(shiftSteps(m, places, 1, 1));
        CHECK(places == std::vector<StepPlace>{{1, 1}, {2, 3}});
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 1, 0, 0, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 1, 0, 0, 0, 0, 1, 0});
        CHECK(m.rows[2] == std::vector<double>{0, 0, 0, 0.5, 0, 0, 0, 1});
        // a group may slide over itself
        std::vector<StepPlace> sideBySide = {{0, 4}, {0, 5}};
        REQUIRE(shiftSteps(m, sideBySide, 0, 1));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 0, 1, 0, 0});
    }
    SUBCASE("at the edge the whole selection stops (V3 a)")
    {
        const Pattern previous = m;
        std::vector<StepPlace> places = {{0, 0}, {1, 6}};
        CHECK_FALSE(shiftSteps(m, places, 0, -1));  // step 0 cannot go further left
        CHECK_FALSE(shiftSteps(m, places, -1, 0));  // the kick is the topmost track
        CHECK_FALSE(shiftSteps(m, places, 0, 2));   // the snare would hit the end
        CHECK_FALSE(shiftSteps(m, places, 2, 0));   // there is nothing below the hat
        CHECK_FALSE(shiftSteps(m, places, 0, 0));
        CHECK(m == previous);
        CHECK(places == std::vector<StepPlace>{{0, 0}, {1, 6}});
        REQUIRE(shiftSteps(m, places, 0, 1));  // one step still works
    }
    SUBCASE("rotate: what leaves at the back comes in at the front")
    {
        std::vector<StepPlace> places = {{1, 6}, {2, 7}};
        REQUIRE(rotateSteps(m, places, 1, 8));
        CHECK(places == std::vector<StepPlace>{{1, 7}, {2, 0}});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0, 1});
        CHECK(m.rows[2] == std::vector<double>{1, 0, 0, 0, 0, 0, 0, 0});
        REQUIRE(rotateSteps(m, places, -1, 8));
        CHECK(m == drumPattern());
        // a whole track by one step
        std::vector<StepPlace> kick;
        for (int step = 0; step < 8; ++step) kick.push_back({0, step});
        REQUIRE(rotateSteps(m, kick, -1, 8));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 1, 0, 0, 0, 1});
        CHECK_FALSE(rotateSteps(m, kick, 8, 8));  // once all the way around is nothing
        CHECK_FALSE(rotateSteps(m, kick, 1, 0));
    }
}

TEST_CASE("Loop selection notes: copy and insert — the pitch stays and the rest is counted")
{
    Pattern m = notePattern();
    CHECK(findNote(m, {2, 64}) == 1);
    CHECK(findNote(m, {2, 65}) == -1);

    const NoteCopy copy = copyNotes(m, {{4, 67}, {2, 64}, {9, 9}});  // E4 and G4; one does not exist
    REQUIRE(copy.notes.size() == 2u);
    CHECK(copy.notes[0] == Note{0, 1, 64, 0.5});  // counted from the first onset, ordered
    CHECK(copy.notes[1] == Note{2, 4, 67, 0.8});
    CHECK(copy.steps == 6);
    CHECK(copyNotes(m, {}).empty());

    SUBCASE("insert: the notes are added and the others stay")
    {
        std::vector<NotePlace> inserted;
        const NoteRemainder rest = insertNotes(m, copy, 8, kNoteSteps, &inserted);
        CHECK(rest.path == 0);
        CHECK(rest.shortened == 0);
        CHECK(m.notes.size() == 6u);
        CHECK(inserted == std::vector<NotePlace>{{8, 64}, {10, 67}});
        CHECK(m.notes[findNote(m, {10, 67})] == Note{10, 4, 67, 0.8});
        // ordered by step, then pitch
        for (std::size_t i = 1; i < m.notes.size(); ++i) CHECK(m.notes[i - 1].step <= m.notes[i].step);
    }
    SUBCASE("a note on the same step and the same pitch is replaced")
    {
        const NoteCopy one = copyNotes(m, {{2, 64}});  // E4, one step, half volume
        (void)insertNotes(m, one, 2, kNoteSteps);
        CHECK(m.notes.size() == 4u);
        Pattern longLength = notePattern();
        longLength.notes[1].length = 2;
        const NoteCopy longer = copyNotes(longLength, {{2, 64}});
        (void)insertNotes(m, longer, 2, kNoteSteps);
        CHECK(m.notes.size() == 4u);
        CHECK(m.notes[findNote(m, {2, 64})].length == 2);
    }
    SUBCASE("past the end: shortened or gone and both counted")
    {
        std::vector<NotePlace> inserted;
        // from step 13: E4 on 13 fits; G4 on 15 has only one step left
        NoteRemainder rest = insertNotes(m, copy, 13, kNoteSteps, &inserted);
        CHECK(rest.path == 0);
        CHECK(rest.shortened == 1);
        CHECK(m.notes[findNote(m, {15, 67})].length == 1);
        // from step 15: E4 fits, G4 would start behind the end
        Pattern second = notePattern();
        rest = insertNotes(second, copy, 15, kNoteSteps, &inserted);
        CHECK(rest.path == 1);
        CHECK(rest.shortened == 0);
        CHECK(inserted == std::vector<NotePlace>{{15, 64}});
    }
}

TEST_CASE("Loop selection notes: delete; shift up to the edge; rotate in a circle")
{
    Pattern m = notePattern();
    SUBCASE("delete")
    {
        CHECK(deleteNotes(m, {{0, 60}, {12, 72}}));
        CHECK(m.notes.size() == 2u);
        CHECK_FALSE(deleteNotes(m, {{0, 60}}));
    }
    SUBCASE("shift in time and pitch")
    {
        std::vector<NotePlace> places = {{0, 60}, {2, 64}};
        REQUIRE(shiftNotes(m, places, 4, 12, kNoteSteps));
        CHECK(places == std::vector<NotePlace>{{4, 72}, {6, 76}});
        CHECK(m.notes.size() == 4u);
        CHECK(m.notes[findNote(m, {4, 72})] == Note{4, 2, 72, 1.0});
        CHECK(findNote(m, {4, 67}) >= 0);  // the G4 on the same step stays: different pitch
        // onto an unselected note at the same position: it is replaced
        std::vector<NotePlace> one = {{4, 72}};
        REQUIRE(shiftNotes(m, one, 0, -5, kNoteSteps));
        CHECK(m.notes.size() == 3u);
        CHECK(m.notes[findNote(m, {4, 67})].length == 2);
    }
    SUBCASE("at the edge the whole selection stops (V3 a)")
    {
        const Pattern previous = m;
        std::vector<NotePlace> places = {{0, 60}, {12, 72}};
        CHECK_FALSE(shiftNotes(m, places, -1, 0, kNoteSteps));  // before the start
        CHECK_FALSE(shiftNotes(m, places, 1, 0, kNoteSteps));   // C5 already reaches to the end
        // the edges: since S132 (S-T1 a) A0 and C8, before that C1 and C7
        CHECK_FALSE(shiftNotes(m, places, 0, kPitchMax - 72 + 1, kNoteSteps));  // C5 would lie above the topmost tone
        CHECK_FALSE(shiftNotes(m, places, 0, kPitchMin - 60 - 1, kNoteSteps));  // C4 would lie below the lowest
        CHECK(m == previous);
        REQUIRE(shiftNotes(m, places, 0, kPitchMax - 72, kNoteSteps));          // exactly up to the topmost
        CHECK(places.back() == NotePlace{12, kPitchMax});
    }
    SUBCASE("rotate: in a circle and a note at the end is shortened")
    {
        std::vector<NotePlace> places = {{12, 72}, {0, 60}};
        int shortened = -1;
        REQUIRE(rotateNotes(m, places, 2, kNoteSteps, &shortened));
        // C5 (four long) is now on 14 and has only two steps left; C4 on 2
        CHECK(places == std::vector<NotePlace>{{14, 72}, {2, 60}});
        CHECK(shortened == 1);
        CHECK(m.notes[findNote(m, {14, 72})].length == 2);
        // two more: C5 comes back in at the front — with the shortened length
        REQUIRE(rotateNotes(m, places, 2, kNoteSteps, &shortened));
        CHECK(places.front() == NotePlace{0, 72});
        CHECK(shortened == 0);
        CHECK_FALSE(rotateNotes(m, places, 16, kNoteSteps));
    }
}
