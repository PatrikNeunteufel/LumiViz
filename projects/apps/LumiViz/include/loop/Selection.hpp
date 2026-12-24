/**
 * @file Auswahl.hpp
 * @brief Loop: mehrere Schritte oder Noten eines Musters zugleich — kopieren,
 *        einfuegen, leeren, versetzen (docs/audio/Loop_Konzept.md §4i, Stufe 13)
 *
 * Reine Funktionen auf dem Modell, ohne Fenster: der Drum-Editor und der
 * Instrument-Editor rufen sie aus ihren Gesten, die Tests direkt.
 *
 * Entscheide Patrik S113:
 * - **V1 a:** Einfuegen im Drum-Editor **ersetzt** — wo die Kopie einen Schritt
 *   hat, steht danach einer; wo sie leer ist, ist es danach leer. Daneben
 *   gibt es das Dazulegen, das stehen laesst, was schon gesetzt ist.
 * - **V2 a:** es zaehlen genau die markierten Schritte, mit ihrer Lage
 *   zueinander. Was zwischen verstreuten Schritten liegt, bleibt unberuehrt.
 * - **V3 a:** stoesst beim Versetzen eines der Teile an einen Rand, bewegt
 *   sich nichts.
 *
 * Was beim Einfuegen ueber das Ende des Musters reicht, wird abgeschnitten —
 * und gezaehlt, damit der Editor es sagen kann.
 */
#pragma once

#include "loop/Loop.hpp"

#include <optional>
#include <utility>
#include <vector>

namespace lumi::loop
{

// --- Schritte eines Drumkit-Musters ------------------------------------------

/// Ein Schritt einer Spur.
struct StepPlace
{
    int lane = 0;
    int step = 0;

    [[nodiscard]] bool operator==(const StepPlace&) const = default;
};

/// Kopierte Schritte: jeder mit seiner Lage zum ersten (kleinste Spur,
/// kleinster Schritt der Auswahl) und seiner Lautstaerke — 0 = ein leerer
/// Schritt, der mitkopiert wurde.
struct StepCopy
{
    struct Part
    {
        int lane = 0;     ///< Spuren unter der obersten der Auswahl
        int step = 0;  ///< Schritte hinter dem ersten der Auswahl
        double value = 0.0;

        [[nodiscard]] bool operator==(const Part&) const = default;
    };
    std::vector<Part> parts;
    int lanes = 0;    ///< so viele Spuren ueberspannt die Kopie
    int steps = 0;  ///< und so viele Schritte

    [[nodiscard]] bool empty() const { return parts.empty(); }
    [[nodiscard]] bool operator==(const StepCopy&) const = default;
};

/// Die oberste Spur und der erste Schritt der Auswahl — die Stelle, an der sie
/// „beginnt". Ohne Auswahl {0, 0}.
[[nodiscard]] StepPlace startOf(const std::vector<StepPlace>& places);
/// Die genannten Schritte kopieren. Orte, die es im Muster nicht gibt, zaehlen nicht.
[[nodiscard]] StepCopy copySteps(const Pattern& pattern, const std::vector<StepPlace>& places);
/// Die Kopie so einfuegen, dass ihr erster Teil auf `ziel` liegt. `ersetzen`
/// true (V1 a): jede Stelle der Kopie wird geschrieben, auch die leeren;
/// false: nur gesetzte Schritte, und nur wo das Ziel leer ist. Gibt zurueck,
/// wie viele **gesetzte** Schritte der Kopie keinen Platz hatten (ueber das
/// Ende des Musters oder unter der letzten Spur). `eingefuegt` nennt die
/// Stellen, die die Kopie am Ziel belegt.
int insertSteps(Pattern& pattern, const StepCopy& copy, StepPlace target, bool replace,
                     std::vector<StepPlace>* inserted = nullptr);
/// Die genannten Schritte ausschalten. false = es war keiner gesetzt.
bool clearSteps(Pattern& pattern, const std::vector<StepPlace>& places);
/// Die genannten Schritte um Spuren und Schritte versetzen: sie werden
/// herausgenommen und an der neuen Stelle geschrieben (was dort stand, ist
/// ersetzt). Stoesst einer an einen Rand, geschieht nichts (V3 a). true =
/// versetzt, `orte` nennt die neuen Stellen.
bool shiftSteps(Pattern& pattern, std::vector<StepPlace>& places, int trackOffset, int stepOffset);
/// Die genannten Schritte in der Zeit **im Kreis** versetzen (Wunsch Patrik
/// S113, neben V3 a als eigener Handgriff): was hinten ueber das Ende des
/// Musters geht, kommt vorn wieder herein. `schritteImMuster` ist die Laenge
/// des Musters. true = gedreht, `orte` nennt die neuen Stellen.
bool rotateSteps(Pattern& pattern, std::vector<StepPlace>& places, int stepOffset, int stepsInPattern);

// --- Noten eines Instrument-Musters ------------------------------------------

/// Eine Note, benannt nach Schritt und Tonhoehe — je Muster eindeutig.
struct NotePlace
{
    int step = 0;
    int height = 60;

    [[nodiscard]] bool operator==(const NotePlace&) const = default;
};

/// Kopierte Noten: der Schritt jeder Note zaehlt ab dem ersten der Auswahl,
/// die Tonhoehe bleibt, wie sie war.
struct NoteCopy
{
    std::vector<Note> notes;
    int steps = 0;  ///< vom ersten Einsatz bis zum letzten Ende
    /// Die Abweichungen der Akkorde, an deren Schritt eine kopierte Note
    /// anschlaegt (Stufe 24a, S-W4 a) — Schritte wie bei `noten` ab dem Anfang
    /// der Kopie.
    std::vector<Stroke> strokes;

    [[nodiscard]] bool empty() const { return notes.empty(); }
    [[nodiscard]] bool operator==(const NoteCopy&) const = default;
};

/// Was beim Einfuegen von Noten nicht ganz passte.
struct NoteRemainder
{
    int path = 0;       ///< Noten, die hinter dem Ende des Musters begonnen haetten
    int shortened = 0;  ///< Noten, die am Ende des Musters abgeschnitten wurden
};

/// Der Platz der Note im Muster; -1 = es gibt sie nicht.
[[nodiscard]] int findNote(const Pattern& pattern, NotePlace place);
/// Ohne `zeitraum` reicht die Kopie von der ersten Note bis zum Ende der
/// letzten. Mit `zeitraum` (von, bis in Schritten — der Rahmen, Entscheid
/// Patrik B3 a, S124) beginnt sie bei `von` und reicht bis `bis`, auch wenn dort
/// keine Note liegt; eine Note, die vor `von` beginnt oder ueber `bis` reicht,
/// weitet die Kopie.
[[nodiscard]] NoteCopy copyNotes(const Pattern& pattern, const std::vector<NotePlace>& places,
                                      std::optional<std::pair<int, int>> timeSpan = std::nullopt);
/// Die Kopie ab `schritt` einfuegen, in ihren Tonhoehen. Eine Note des
/// Musters auf demselben Schritt und derselben Tonhoehe wird ersetzt, alle
/// anderen bleiben. `schritteImMuster` ist die Laenge des Musters.
NoteRemainder insertNotes(Pattern& pattern, const NoteCopy& copy, int step, int stepsInPattern,
                        std::vector<NotePlace>* inserted = nullptr);
bool deleteNotes(Pattern& pattern, const std::vector<NotePlace>& places);
/// Die genannten Noten in Zeit und Tonhoehe versetzen. Stoesst eine an einen
/// Rand — Anfang oder Ende des Musters, `kHoeheMin`, `kHoeheMax` —, geschieht
/// nichts (V3 a). Eine nicht markierte Note auf demselben Schritt und
/// derselben Tonhoehe wird ersetzt.
bool shiftNotes(Pattern& pattern, std::vector<NotePlace>& places, int stepOffset, int pitchOffset,
                   int stepsInPattern);
/// Die genannten Noten in der Zeit im Kreis versetzen, wie `dreheSchritte`.
/// Eine Note, die danach ueber das Ende des Musters reichte, wird dort
/// gekuerzt (eine Note endet spaetestens mit ihrem Muster); `gekuerzt` zaehlt
/// sie. true = gedreht.
bool rotateNotes(Pattern& pattern, std::vector<NotePlace>& places, int stepOffset, int stepsInPattern,
                int* shortened = nullptr);
/// Die Abweichungen der Akkorde (`Muster::anschlaege`, S-W4 a) folgen
/// bewegten Noten: `wege` nennt je bewegter Note ihren Ort in `vorher` und
/// ihren neuen Schritt. Ein Eintrag bleibt an seinem Schritt, solange dort
/// eine nicht bewegte Note anschlaegt; der Eintrag des alten Schritts geht mit
/// an den neuen und ersetzt einen, der dort stand. Danach `richteAnschlaege`.
/// Das Versetzen und Drehen tun es selbst; der Editor ruft es beim Ziehen einer
/// einzelnen Note.
void carryStrokesAlong(Pattern& pattern, const Pattern& previous, const std::vector<std::pair<NotePlace, int>>& moves);

}  // namespace lumi::loop
