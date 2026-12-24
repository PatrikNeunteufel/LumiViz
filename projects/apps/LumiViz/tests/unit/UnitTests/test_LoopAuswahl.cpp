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
Pattern drumMuster()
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
Pattern notenMuster()
{
    Pattern m;
    m.name = QStringLiteral("N");
    m.art = PatternKind::Instrument;
    m.notes = {{0, 2, 60, 1.0}, {2, 1, 64, 0.5}, {4, 4, 67, 0.8}, {12, 4, 72, 1.0}};
    return m;
}

constexpr int kNotenSchritte = 16;

}  // namespace

TEST_CASE("Loop Auswahl Schritte: kopieren nimmt genau die markierten, mit ihrer Lage zueinander")
{
    const Pattern m = drumMuster();
    // ein Bereich: Kick und Snare, Schritte 0 bis 3 — auch die leeren zaehlen
    std::vector<StepPlace> bereich;
    for (int spur = 0; spur < 2; ++spur)
        for (int schritt = 0; schritt < 4; ++schritt) bereich.push_back({spur, schritt});
    const StepCopy kopie = copySteps(m, bereich);
    CHECK(kopie.parts.size() == 8u);
    CHECK(kopie.lanes == 2);
    CHECK(kopie.steps == 4);
    CHECK(kopie.parts[0] == StepCopy::Part{0, 0, 1.0});
    CHECK(kopie.parts[6] == StepCopy::Part{1, 2, 0.5});  // die Lautstaerke geht mit
    CHECK(startOf(bereich) == StepPlace{0, 0});

    // verstreut (V2 a): Snare Schritt 6 und Hat Schritt 7 — der Anfang ist die Ecke oben links davon
    const std::vector<StepPlace> verstreut = {{2, 7}, {1, 6}, {1, 6}, {9, 9}};  // doppelt und ungueltig zaehlen nicht
    const StepCopy zwei = copySteps(m, verstreut);
    CHECK(zwei.parts.size() == 2u);
    CHECK(zwei.lanes == 2);
    CHECK(zwei.steps == 2);
    CHECK(zwei.parts[0] == StepCopy::Part{1, 1, 1.0});
    CHECK(zwei.parts[1] == StepCopy::Part{0, 0, 1.0});
    CHECK(copySteps(m, {}).empty());
    CHECK(copySteps(m, {{5, 0}}).empty());
}

TEST_CASE("Loop Auswahl Schritte: einfuegen ersetzt den kopierten Bereich — oder legt nur dazu")
{
    Pattern m = drumMuster();
    std::vector<StepPlace> ersterHalbtakt;
    for (int spur = 0; spur < 2; ++spur)
        for (int schritt = 0; schritt < 4; ++schritt) ersterHalbtakt.push_back({spur, schritt});
    const StepCopy kopie = copySteps(m, ersterHalbtakt);

    SUBCASE("ersetzen (V1 a): wo die Kopie leer ist, ist es danach leer")
    {
        std::vector<StepPlace> eingefuegt;
        CHECK(insertSteps(m, kopie, {0, 4}, true, &eingefuegt) == 0);
        CHECK(m.rows[0] == std::vector<double>{1, 0, 0, 0, 1, 0, 0, 0});
        // die Snare auf Schritt 6 ist weg, dafuer steht die leise von Schritt 2 auf 6
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0.5, 0});
        CHECK(m.rows[2] == drumMuster().rows[2]);  // die Hat war nicht in der Kopie
        CHECK(eingefuegt.size() == 8u);
        CHECK(eingefuegt.front() == StepPlace{0, 4});
    }
    SUBCASE("dazulegen: was am Ziel gesetzt ist, bleibt")
    {
        CHECK(insertSteps(m, kopie, {1, 4}, false) == 0);  // eine Spur tiefer: Kick auf Snare, Snare auf Hat
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 1, 0, 1, 0});  // Schritt 4 neu, Schritt 6 bleibt
        CHECK(m.rows[2] == std::vector<double>{0, 0, 0, 0, 0, 0, 0.5, 1});
    }
    SUBCASE("was nicht passt, wird abgeschnitten und gezaehlt — gezaehlt werden gesetzte Schritte")
    {
        // ab Schritt 6: nur zwei der vier Schritte passen; der Schritt 2 der Snare (gesetzt) faellt hinaus
        std::vector<StepPlace> eingefuegt;
        CHECK(insertSteps(m, kopie, {0, 6}, true, &eingefuegt) == 1);
        CHECK(m.rows[0] == std::vector<double>{1, 0, 0, 0, 1, 0, 1, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0, 0});
        CHECK(eingefuegt.size() == 4u);
        // unter die letzte Spur: die Snare-Zeile der Kopie hat keinen Platz
        Pattern unten = drumMuster();
        CHECK(insertSteps(unten, kopie, {2, 0}, true) == 1);
        CHECK(unten.rows[2] == std::vector<double>{1, 0, 0, 0, 0, 0, 0, 1});
    }
    SUBCASE("verstreute Schritte ersetzen nur ihre Stellen (V2 a)")
    {
        const StepCopy zwei = copySteps(m, {{0, 0}, {0, 4}});  // die zwei Kicks, vier Schritte auseinander
        Pattern ziel = drumMuster();
        ziel.rows[2] = {0, 1, 1, 1, 0, 1, 1, 1};
        CHECK(insertSteps(ziel, zwei, {2, 0}, true) == 0);
        // nur Schritt 0 und 4 der Hat sind geschrieben, dazwischen bleibt alles
        CHECK(ziel.rows[2] == std::vector<double>{1, 1, 1, 1, 1, 1, 1, 1});
    }
}

TEST_CASE("Loop Auswahl Schritte: leeren, versetzen bis an den Rand, im Kreis drehen")
{
    Pattern m = drumMuster();
    SUBCASE("leeren")
    {
        CHECK(clearSteps(m, {{0, 0}, {0, 1}, {1, 2}}));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 1, 0, 0, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0, 0, 0, 0, 1, 0});
        CHECK_FALSE(clearSteps(m, {{0, 1}, {7, 7}}));  // nichts gesetzt, nichts zu tun
    }
    SUBCASE("versetzen: die Schritte gehen mit, die Marken auch")
    {
        std::vector<StepPlace> orte = {{0, 0}, {1, 2}};
        REQUIRE(shiftSteps(m, orte, 1, 1));
        CHECK(orte == std::vector<StepPlace>{{1, 1}, {2, 3}});
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 1, 0, 0, 0});
        CHECK(m.rows[1] == std::vector<double>{0, 1, 0, 0, 0, 0, 1, 0});
        CHECK(m.rows[2] == std::vector<double>{0, 0, 0, 0.5, 0, 0, 0, 1});
        // eine Gruppe darf ueber sich selbst rutschen
        std::vector<StepPlace> nebeneinander = {{0, 4}, {0, 5}};
        REQUIRE(shiftSteps(m, nebeneinander, 0, 1));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 0, 0, 1, 0, 0});
    }
    SUBCASE("am Rand haelt die ganze Auswahl an (V3 a)")
    {
        const Pattern vorher = m;
        std::vector<StepPlace> orte = {{0, 0}, {1, 6}};
        CHECK_FALSE(shiftSteps(m, orte, 0, -1));  // Schritt 0 kann nicht weiter nach links
        CHECK_FALSE(shiftSteps(m, orte, -1, 0));  // die Kick ist die oberste Spur
        CHECK_FALSE(shiftSteps(m, orte, 0, 2));   // die Snare stiesse hinten an
        CHECK_FALSE(shiftSteps(m, orte, 2, 0));   // unter der Hat ist nichts
        CHECK_FALSE(shiftSteps(m, orte, 0, 0));
        CHECK(m == vorher);
        CHECK(orte == std::vector<StepPlace>{{0, 0}, {1, 6}});
        REQUIRE(shiftSteps(m, orte, 0, 1));  // ein Schritt geht noch
    }
    SUBCASE("drehen: was hinten hinausgeht, kommt vorn herein")
    {
        std::vector<StepPlace> orte = {{1, 6}, {2, 7}};
        REQUIRE(rotateSteps(m, orte, 1, 8));
        CHECK(orte == std::vector<StepPlace>{{1, 7}, {2, 0}});
        CHECK(m.rows[1] == std::vector<double>{0, 0, 0.5, 0, 0, 0, 0, 1});
        CHECK(m.rows[2] == std::vector<double>{1, 0, 0, 0, 0, 0, 0, 0});
        REQUIRE(rotateSteps(m, orte, -1, 8));
        CHECK(m == drumMuster());
        // eine ganze Spur um einen Schritt
        std::vector<StepPlace> kick;
        for (int schritt = 0; schritt < 8; ++schritt) kick.push_back({0, schritt});
        REQUIRE(rotateSteps(m, kick, -1, 8));
        CHECK(m.rows[0] == std::vector<double>{0, 0, 0, 1, 0, 0, 0, 1});
        CHECK_FALSE(rotateSteps(m, kick, 8, 8));  // einmal ganz herum ist nichts
        CHECK_FALSE(rotateSteps(m, kick, 1, 0));
    }
}

TEST_CASE("Loop Auswahl Noten: kopieren und einfuegen — die Tonhoehe bleibt, der Rest wird gezaehlt")
{
    Pattern m = notenMuster();
    CHECK(findNote(m, {2, 64}) == 1);
    CHECK(findNote(m, {2, 65}) == -1);

    const NoteCopy kopie = copyNotes(m, {{4, 67}, {2, 64}, {9, 9}});  // E4 und G4; eine gibt es nicht
    REQUIRE(kopie.notes.size() == 2u);
    CHECK(kopie.notes[0] == Note{0, 1, 64, 0.5});  // ab dem ersten Einsatz gezaehlt, geordnet
    CHECK(kopie.notes[1] == Note{2, 4, 67, 0.8});
    CHECK(kopie.steps == 6);
    CHECK(copyNotes(m, {}).empty());

    SUBCASE("einfuegen: die Noten kommen dazu, die uebrigen bleiben")
    {
        std::vector<NotePlace> eingefuegt;
        const NoteRemainder rest = insertNotes(m, kopie, 8, kNotenSchritte, &eingefuegt);
        CHECK(rest.path == 0);
        CHECK(rest.shortened == 0);
        CHECK(m.notes.size() == 6u);
        CHECK(eingefuegt == std::vector<NotePlace>{{8, 64}, {10, 67}});
        CHECK(m.notes[findNote(m, {10, 67})] == Note{10, 4, 67, 0.8});
        // geordnet nach Schritt, dann Tonhoehe
        for (std::size_t i = 1; i < m.notes.size(); ++i) CHECK(m.notes[i - 1].step <= m.notes[i].step);
    }
    SUBCASE("eine Note auf demselben Schritt und derselben Tonhoehe wird ersetzt")
    {
        const NoteCopy eine = copyNotes(m, {{2, 64}});  // E4, ein Schritt, halbe Lautstaerke
        (void)insertNotes(m, eine, 2, kNotenSchritte);
        CHECK(m.notes.size() == 4u);
        Pattern lang = notenMuster();
        lang.notes[1].length = 2;
        const NoteCopy laengere = copyNotes(lang, {{2, 64}});
        (void)insertNotes(m, laengere, 2, kNotenSchritte);
        CHECK(m.notes.size() == 4u);
        CHECK(m.notes[findNote(m, {2, 64})].length == 2);
    }
    SUBCASE("ueber das Ende: gekuerzt oder weg, beides gezaehlt")
    {
        std::vector<NotePlace> eingefuegt;
        // ab Schritt 13: E4 auf 13 passt; G4 auf 15 hat nur noch einen Schritt
        NoteRemainder rest = insertNotes(m, kopie, 13, kNotenSchritte, &eingefuegt);
        CHECK(rest.path == 0);
        CHECK(rest.shortened == 1);
        CHECK(m.notes[findNote(m, {15, 67})].length == 1);
        // ab Schritt 15: E4 passt, G4 begaenne hinter dem Ende
        Pattern zweites = notenMuster();
        rest = insertNotes(zweites, kopie, 15, kNotenSchritte, &eingefuegt);
        CHECK(rest.path == 1);
        CHECK(rest.shortened == 0);
        CHECK(eingefuegt == std::vector<NotePlace>{{15, 64}});
    }
}

TEST_CASE("Loop Auswahl Noten: loeschen, versetzen bis an den Rand, im Kreis drehen")
{
    Pattern m = notenMuster();
    SUBCASE("loeschen")
    {
        CHECK(deleteNotes(m, {{0, 60}, {12, 72}}));
        CHECK(m.notes.size() == 2u);
        CHECK_FALSE(deleteNotes(m, {{0, 60}}));
    }
    SUBCASE("versetzen in Zeit und Tonhoehe")
    {
        std::vector<NotePlace> orte = {{0, 60}, {2, 64}};
        REQUIRE(shiftNotes(m, orte, 4, 12, kNotenSchritte));
        CHECK(orte == std::vector<NotePlace>{{4, 72}, {6, 76}});
        CHECK(m.notes.size() == 4u);
        CHECK(m.notes[findNote(m, {4, 72})] == Note{4, 2, 72, 1.0});
        CHECK(findNote(m, {4, 67}) >= 0);  // die G4 auf demselben Schritt bleibt: andere Tonhoehe
        // auf eine nicht markierte Note derselben Stelle: sie wird ersetzt
        std::vector<NotePlace> eine = {{4, 72}};
        REQUIRE(shiftNotes(m, eine, 0, -5, kNotenSchritte));
        CHECK(m.notes.size() == 3u);
        CHECK(m.notes[findNote(m, {4, 67})].length == 2);
    }
    SUBCASE("am Rand haelt die ganze Auswahl an (V3 a)")
    {
        const Pattern vorher = m;
        std::vector<NotePlace> orte = {{0, 60}, {12, 72}};
        CHECK_FALSE(shiftNotes(m, orte, -1, 0, kNotenSchritte));  // vor dem Anfang
        CHECK_FALSE(shiftNotes(m, orte, 1, 0, kNotenSchritte));   // C5 reicht schon bis ans Ende
        // die Raender: seit S132 (S-T1 a) A0 und C8, vorher C1 und C7
        CHECK_FALSE(shiftNotes(m, orte, 0, kPitchMax - 72 + 1, kNotenSchritte));  // C5 laege ueber dem obersten Ton
        CHECK_FALSE(shiftNotes(m, orte, 0, kPitchMin - 60 - 1, kNotenSchritte));  // C4 laege unter dem untersten
        CHECK(m == vorher);
        REQUIRE(shiftNotes(m, orte, 0, kPitchMax - 72, kNotenSchritte));          // genau bis zum obersten
        CHECK(orte.back() == NotePlace{12, kPitchMax});
    }
    SUBCASE("drehen: im Kreis, eine Note am Ende wird gekuerzt")
    {
        std::vector<NotePlace> orte = {{12, 72}, {0, 60}};
        int gekuerzt = -1;
        REQUIRE(rotateNotes(m, orte, 2, kNotenSchritte, &gekuerzt));
        // C5 (vier lang) steht jetzt auf 14 und hat nur noch zwei Schritte; C4 auf 2
        CHECK(orte == std::vector<NotePlace>{{14, 72}, {2, 60}});
        CHECK(gekuerzt == 1);
        CHECK(m.notes[findNote(m, {14, 72})].length == 2);
        // noch zwei weiter: C5 kommt vorn herein — mit der gekuerzten Laenge
        REQUIRE(rotateNotes(m, orte, 2, kNotenSchritte, &gekuerzt));
        CHECK(orte.front() == NotePlace{0, 72});
        CHECK(gekuerzt == 0);
        CHECK_FALSE(rotateNotes(m, orte, 16, kNotenSchritte));
    }
}
