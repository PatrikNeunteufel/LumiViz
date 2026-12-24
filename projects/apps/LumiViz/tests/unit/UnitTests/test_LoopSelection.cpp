/**
 ****************************************************************************************
 * @file   test_LoopAuswahl.cpp
 * @brief  Loop: mehrere Schritte oder Noten eines Musters zugleich — die Regeln
 *         (docs/audio/Loop_Konzept.md §4i, Stufe 13; Entscheide V1 a, V2 a, V3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Reine Funktionen auf dem Modell: ohne Ton, ohne Fenster, ohne Qt-Anwendung.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Selection.hpp"
#include "loop/Loop.hpp"

#include <vector>

using namespace lumi::loop;

namespace
{

/// Ein Drumkit-Muster mit drei Spuren zu je acht Schritten:
/// Kick  1 . . . 1 . . .
/// Snare . . 0,5 . . . 1 .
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

/// Ein Instrument-Muster von 16 Schritten: C4 ab 0 (2 lang), E4 ab 2 (1), G4 ab 4 (4), C5 ab 12 (4).
Pattern notePattern()
{
    Pattern m;
    m.name = QStringLiteral("N");
    m.art = PatternKind::Instrument;
    m.notes = {{0, 2, 60, 1.0}, {2, 1, 64, 0.5}, {4, 4, 67, 0.8}, {12, 4, 72, 1.0}};
    return m;
}

constexpr int kNoteSteps = 16;

}  // namespace

TEST_CASE("Loop selection steps: copy takes exactly the marked ones with their placement to each other")
{
    const Pattern m = drumPattern();
    // ein Bereich: Kick und Snare, Schritte 0 bis 3 — auch die leeren zaehlen
    std::vector<StepPlace> range;
    for (int lane = 0; lane < 2; ++lane)
        for (int step = 0; step < 4; ++step) range.push_back({lane, step});
    const StepCopy copy = copySteps(m, range);
    CHECK(copy.parts.size() == 8u);
    CHECK(copy.lanes == 2);
    CHECK(copy.steps == 4);
    CHECK(copy.parts[0] == StepCopy::Part{0, 0, 1.0});
    CHECK(copy.parts[6] == StepCopy::Part{1, 2, 0.5});  // die Lautstaerke geht mit
    CHECK(startOf(range) == StepPlace{0, 0});

    // verstreut (V2 a): Snare Schritt 6 und Hat Schritt 7 — der Anfang ist die Ecke oben links davon
    const std::vector<StepPlace> scattered = {{2, 7}, {1, 6}, {1, 6}, {9, 9}};  // doppelt und ungueltig zaehlen nicht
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
        // die Snare auf Schritt 6 ist weg, dafuer steht die leise von Schritt 2 auf 6
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0.5, 0});
        CHECK(m.rows[2] == drumPattern().rows[2]);  // die Hat war nicht in der Kopie
        CHECK(inserted.size() == 8u);
        CHECK(inserted.front() == StepPlace{0, 4});
    }
    SUBCASE("add: what is set at the target stays")
    {
        CHECK(insertSteps(m, copy, {1, 4}, false) == 0);  // eine Spur tiefer: Kick auf Snare, Snare auf Hat
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 1, 0, 1, 0});  // Schritt 4 neu, Schritt 6 bleibt
        CHECK(m.rows[2] == std::vector<double>{0, 0, 0, 0, 0, 0, 0.5, 1});
    }
    SUBCASE("what does not fit is cut off and counted — set steps are counted")
    {
        // ab Schritt 6: nur zwei der vier Schritte passen; der Schritt 2 der Snare (gesetzt) faellt hinaus
        std::vector<StepPlace> inserted;
        CHECK(insertSteps(m, copy, {0, 6}, true, &inserted) == 1);
        CHECK(m.rows[0] == std::vector<double>{1, 0, 0, 0, 1, 0, 1, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0, 0});
        CHECK(inserted.size() == 4u);
        // unter die letzte Spur: die Snare-Zeile der Kopie hat keinen Platz
        Pattern bottom = drumPattern();
        CHECK(insertSteps(bottom, copy, {2, 0}, true) == 1);
        CHECK(bottom.rows[2] == std::vector<double>{1, 0, 0, 0, 0, 0, 0, 1});
    }
    SUBCASE("scattered steps replace only their positions (V2 a)")
    {
        const StepCopy two = copySteps(m, {{0, 0}, {0, 4}});  // die zwei Kicks, vier Schritte auseinander
        Pattern target = drumPattern();
        target.rows[2] = {0, 1, 1, 1, 0, 1, 1, 1};
        CHECK(insertSteps(target, two, {2, 0}, true) == 0);
        // nur Schritt 0 und 4 der Hat sind geschrieben, dazwischen bleibt alles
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
        CHECK_FALSE(clearSteps(m, {{0, 1}, {7, 7}}));  // nichts gesetzt, nichts zu tun
    }
    SUBCASE("shift: the steps move along and so do the markers")
    {
        std::vector<StepPlace> places = {{0, 0}, {1, 2}};
        REQUIRE(shiftSteps(m, places, 1, 1));
        CHECK(places == std::vector<StepPlace>{{1, 1}, {2, 3}});
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 1, 0, 0, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 1, 0, 0, 0, 0, 1, 0});
        CHECK(m.rows[2] == std::vector<double>{0, 0, 0, 0.5, 0, 0, 0, 1});
        // eine Gruppe darf ueber sich selbst rutschen
        std::vector<StepPlace> sideBySide = {{0, 4}, {0, 5}};
        REQUIRE(shiftSteps(m, sideBySide, 0, 1));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 0, 1, 0, 0});
    }
    SUBCASE("at the edge the whole selection stops (V3 a)")
    {
        const Pattern previous = m;
        std::vector<StepPlace> places = {{0, 0}, {1, 6}};
        CHECK_FALSE(shiftSteps(m, places, 0, -1));  // Schritt 0 kann nicht weiter nach links
        CHECK_FALSE(shiftSteps(m, places, -1, 0));  // die Kick ist die oberste Spur
        CHECK_FALSE(shiftSteps(m, places, 0, 2));   // die Snare stiesse hinten an
        CHECK_FALSE(shiftSteps(m, places, 2, 0));   // unter der Hat ist nichts
        CHECK_FALSE(shiftSteps(m, places, 0, 0));
        CHECK(m == previous);
        CHECK(places == std::vector<StepPlace>{{0, 0}, {1, 6}});
        REQUIRE(shiftSteps(m, places, 0, 1));  // ein Schritt geht noch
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
        // eine ganze Spur um einen Schritt
        std::vector<StepPlace> kick;
        for (int step = 0; step < 8; ++step) kick.push_back({0, step});
        REQUIRE(rotateSteps(m, kick, -1, 8));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 1, 0, 0, 0, 1});
        CHECK_FALSE(rotateSteps(m, kick, 8, 8));  // einmal ganz herum ist nichts
        CHECK_FALSE(rotateSteps(m, kick, 1, 0));
    }
}

TEST_CASE("Loop selection notes: copy and insert — the pitch stays and the rest is counted")
{
    Pattern m = notePattern();
    CHECK(findNote(m, {2, 64}) == 1);
    CHECK(findNote(m, {2, 65}) == -1);

    const NoteCopy copy = copyNotes(m, {{4, 67}, {2, 64}, {9, 9}});  // E4 und G4; eine gibt es nicht
    REQUIRE(copy.notes.size() == 2u);
    CHECK(copy.notes[0] == Note{0, 1, 64, 0.5});  // ab dem ersten Einsatz gezaehlt, geordnet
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
        // geordnet nach Schritt, dann Tonhoehe
        for (std::size_t i = 1; i < m.notes.size(); ++i) CHECK(m.notes[i - 1].step <= m.notes[i].step);
    }
    SUBCASE("a note on the same step and the same pitch is replaced")
    {
        const NoteCopy one = copyNotes(m, {{2, 64}});  // E4, ein Schritt, halbe Lautstaerke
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
        // ab Schritt 13: E4 auf 13 passt; G4 auf 15 hat nur noch einen Schritt
        NoteRemainder rest = insertNotes(m, copy, 13, kNoteSteps, &inserted);
        CHECK(rest.path == 0);
        CHECK(rest.shortened == 1);
        CHECK(m.notes[findNote(m, {15, 67})].length == 1);
        // ab Schritt 15: E4 passt, G4 begaenne hinter dem Ende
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
        CHECK(findNote(m, {4, 67}) >= 0);  // die G4 auf demselben Schritt bleibt: andere Tonhoehe
        // auf eine nicht markierte Note derselben Stelle: sie wird ersetzt
        std::vector<NotePlace> one = {{4, 72}};
        REQUIRE(shiftNotes(m, one, 0, -5, kNoteSteps));
        CHECK(m.notes.size() == 3u);
        CHECK(m.notes[findNote(m, {4, 67})].length == 2);
    }
    SUBCASE("at the edge the whole selection stops (V3 a)")
    {
        const Pattern previous = m;
        std::vector<NotePlace> places = {{0, 60}, {12, 72}};
        CHECK_FALSE(shiftNotes(m, places, -1, 0, kNoteSteps));  // vor dem Anfang
        CHECK_FALSE(shiftNotes(m, places, 1, 0, kNoteSteps));   // C5 reicht schon bis ans Ende
        // die Raender: seit S132 (S-T1 a) A0 und C8, vorher C1 und C7
        CHECK_FALSE(shiftNotes(m, places, 0, kPitchMax - 72 + 1, kNoteSteps));  // C5 laege ueber dem obersten Ton
        CHECK_FALSE(shiftNotes(m, places, 0, kPitchMin - 60 - 1, kNoteSteps));  // C4 laege unter dem untersten
        CHECK(m == previous);
        REQUIRE(shiftNotes(m, places, 0, kPitchMax - 72, kNoteSteps));          // genau bis zum obersten
        CHECK(places.back() == NotePlace{12, kPitchMax});
    }
    SUBCASE("rotate: in a circle and a note at the end is shortened")
    {
        std::vector<NotePlace> places = {{12, 72}, {0, 60}};
        int shortened = -1;
        REQUIRE(rotateNotes(m, places, 2, kNoteSteps, &shortened));
        // C5 (vier lang) steht jetzt auf 14 und hat nur noch zwei Schritte; C4 auf 2
        CHECK(places == std::vector<NotePlace>{{14, 72}, {2, 60}});
        CHECK(shortened == 1);
        CHECK(m.notes[findNote(m, {14, 72})].length == 2);
        // noch zwei weiter: C5 kommt vorn herein — mit der gekuerzten Laenge
        REQUIRE(rotateNotes(m, places, 2, kNoteSteps, &shortened));
        CHECK(places.front() == NotePlace{0, 72});
        CHECK(shortened == 0);
        CHECK_FALSE(rotateNotes(m, places, 16, kNoteSteps));
    }
}
