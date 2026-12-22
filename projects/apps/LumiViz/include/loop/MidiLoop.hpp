/**
 * @file MidiLoop.hpp
 * @brief Loop: aus einer gelesenen MIDI-Datei (`MidiDatei.hpp`) ein Arrangement machen
 *        (docs/audio/Loop_Konzept.md §4r, Stufe 35c; Entscheide MI1 a bis MI4 a, Patrik S300)
 *
 * - **Zeiten** genau (MI2 a): der Bruchteil eines Schritts steht als Versatz an der Note; mit `einrasten` auf den
 *   naechsten Schritt.
 * - **Staerke**: 40 · lg(v / 127) dB, `Note::laut` also (v / 127)². Dieselbe Kurve gilt Volume und Expression — so
 *   legt es die SoundFont-Spezifikation 2.01 in §8.4.1, §8.4.5 und §8.4.7 fest —, und die Expression des Loops rechnet
 *   schon so (`expressionDb`).
 * - **Verlaeufe**: Sustain (64), Sostenuto (66), Expression (11, mit den Aenderungen von 7) und Pitch Bend auf die
 *   Spuren des Musters; Volume auf den Fader des Kanals, Pan auf das Muster. Seit Stufe 35f (ME4 a) Una corda (67) auf
 *   die Schalter-Spur `unaCorda`, wenn das gewaehlte Instrument sie kennt.
 * - **Instrument und Kit** (ME4 a): traegt die Spur einen Text `lumiviz:instrument=…` bzw. `lumiviz:kit=…` (so schreibt
 *   der Export, MidiExport.hpp) und gibt es das Genannte, waehlt `vorschlag` es vor.
 * - **Schlagzeug** (Kanal 10): ein Drum-Muster mit Rollen nach General MIDI, auf Schritte gerundet.
 * - **Taktart** (MI4 a): die erste der Datei gilt. Mehr als 64 Takte werden auf mehrere Muster geteilt.
 *
 * Was der Import weglaesst oder veraendert, zaehlt `MidiMeldungen` — das Fenster zeigt es vorher.
 */
#pragma once

#include "loop/DrumKit.hpp"  // Rolle
#include "loop/Loop.hpp"
#include "loop/MidiDatei.hpp"

#include <QString>
#include <QStringList>

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace lumi::loop::midi
{

/// Stufe 35f (ME4 a): der Vorsatz der Texte (Meta 0x01), mit denen der Export je Spur das Instrument bzw. das Kit nennt.
inline constexpr std::string_view kTextInstrument = "lumiviz:instrument=";
inline constexpr std::string_view kTextKit = "lumiviz:kit=";
/// Die Schalter-Spur *Una corda* (Stufe 31f, wie `kern::hammer::kSpurUnaCorda`), auf die Regler 67 geht (ME3 a, ME4 a).
inline constexpr const char* kSpurUnaCorda = "unaCorda";

/// Was mit einer Stimme der Datei geschieht (MI3 a).
struct MidiWahl
{
    bool an = true;
    QString instrument;  ///< Nennung wie in einem Muster; beim Schlagzeug leer
    QString kit;         ///< nur beim Schlagzeug (Kanal 10): die Nennung eines Kits

    [[nodiscard]] bool operator==(const MidiWahl&) const = default;
};

struct MidiOptionen
{
    std::vector<MidiWahl> stimmen;  ///< je Stimme der Datei eine; fehlt eine, ist sie aus
    bool einrasten = false;         ///< *Snap to grid* statt *As played*
    int schritteJeSchlag = 4;
    /// 0 = die Taktart der Datei. Sonst die des offenen Loops: ein Viertel der Datei ist ein Schlag — ausser beide
    /// haben gleich viele Schlaege im Takt, dann ihr Schlag.
    int schlaegeJeTakt = 0;

    [[nodiscard]] bool operator==(const MidiOptionen&) const = default;
};

/// Was der Import nicht so uebernimmt, wie es in der Datei steht. 0 = nichts davon.
struct MidiMeldungen
{
    int taktwechsel = 0;          ///< Wechsel der Taktart, die nicht mitkommen (MI4 a)
    bool taktartErsetzt = false;  ///< die erste Taktart passt nicht ins Raster des Loops: 4/4
    bool tempoGeklemmt = false;   ///< ein Tempo liegt ausserhalb 20 … 400 BPM, oder es sind zu viele Wechsel
    int ausserhalb = 0;           ///< Noten ausserhalb A0 … C8: weggelassen
    int doppelt = 0;              ///< dieselbe Tonhoehe zur selben Stelle: die lautere bleibt
    int gekuerzt = 0;             ///< Noten, die ueber das Ende eines Musters reichen und dort enden
    int schlaegeVerschoben = 0;   ///< Drum-Schlaege, die nicht auf einem Schritt liegen
    int schlaegeZusammen = 0;     ///< Drum-Schlaege, die mit einem anderen auf einen Schritt fallen
    int schlaegeOhneKlang = 0;    ///< Drum-Schlaege, fuer die das Kit nichts hat: weggelassen
    QStringList rollenErsetzt;    ///< „Crash → open hat“: das Kit hat die Rolle nicht
    int programmwechsel = 0;      ///< Wechsel des Instruments mitten in einer Stimme
    int softPedal = 0;            ///< getretenes Una corda (67) an einem Instrument ohne die Spur `unaCorda`: weggelassen
    int modulation = 0;           ///< Stimmen mit Modulation (1): nicht uebernommen

    [[nodiscard]] bool operator==(const MidiMeldungen&) const = default;
};

struct MidiUmsetzung
{
    Loop loop;
    MidiMeldungen meldungen;
};

/// Das mitgelieferte Instrument zu einer Programmnummer (0 … 127, General MIDI); ausserhalb: `grand_piano`.
[[nodiscard]] QString instrumentFuerProgramm(int programm);
/// Der Name des Programms nach General MIDI, etwa „Acoustic Grand Piano“; leer ausserhalb.
[[nodiscard]] QString programmName(int programm);
/// Der Name einer Taste des Schlagzeugs nach General MIDI, etwa „Cowbell“; sonst „Drum 24“.
[[nodiscard]] QString schlagzeugName(int hoehe);
/// Die Rolle einer Taste des Schlagzeugs nach General MIDI (36 kick, 38 snare, 42 hat …); eine Taste ohne eigene Rolle
/// ist `perc` mit Nummer 0 — der Import nummeriert sie nach dem, was die Datei spielt. Der Export kehrt das um.
[[nodiscard]] Rolle rolleDerTaste(int hoehe);
/// Kennt das Instrument (Nennung wie in einem Muster) die Schalter-Spur *Una corda* (`unaCorda`, Stufe 31f)?
[[nodiscard]] bool hatUnaCorda(const QString& instrument);

/// Das Programm, mit dem eine Stimme beginnt; −1 = keine Angabe.
[[nodiscard]] int programmVon(const MidiDatei& datei, const MidiStimme& stimme);
/// So heisst die Stimme im Loop: der Name der Spur — tragen mehrere Stimmen ihn, mit dem Kanal —, sonst das Programm,
/// sonst „Channel 3“. Je Stimme ein eigener.
[[nodiscard]] QStringList stimmenNamen(const MidiDatei& datei);

/// Der Anteil der Noten (ohne Schlagzeug, falls es andere gibt), die auf dem Raster anfangen, 0 … 1.
[[nodiscard]] double rasterAnteil(const MidiDatei& datei, int schritteJeSchlag, int schlaegeJeTakt = 0);
/// Die Vorauswahl des Fensters: jede Stimme an, Instrument nach dem Text der Spur (ME4 a), sonst nach Programm, das Kit
/// nach dem Text, sonst das, das am meisten Schlaege mit eigenem Klang spielt, und das Raster: 4, wenn darauf 95 % der Noten liegen, sonst das erste aus 3, 6, 8, 12, 16, sonst 4.
[[nodiscard]] MidiOptionen vorschlag(const MidiDatei& datei);

/// Die Datei als Loop: je Stimme ein Kanal. `titel` fuer die Tags, wenn die Datei keinen traegt.
[[nodiscard]] MidiUmsetzung alsLoop(const MidiDatei& datei, const MidiOptionen& optionen, const QString& titel = {});

/// Ein Ausschnitt zum Anspielen im Fenster (Stufe 35d).
struct MidiVorschau
{
    Loop loop;             ///< nur diese Stimme, nur die Noten des Ausschnitts, danach still; leer = nichts zu hoeren
    int startSchritt = 0;  ///< der Takt, in dem die Stimme beginnt
    double dauerMs = 0.0;  ///< der Ausschnitt und 600 ms Ausklang
};

/// Die ersten `takte` Takte einer Stimme, ab dem Takt, in dem sie beginnt — mit ihrem Instrument und den Spuren, wie
/// `alsLoop` sie umsetzt, auch wenn sie abgewaehlt ist. `bpm` = das Tempo des offenen Loops, sonst das der Datei.
[[nodiscard]] MidiVorschau vorschau(const MidiDatei& datei, const MidiOptionen& optionen, std::size_t stimme, int takte,
                                    std::optional<double> bpm = std::nullopt);

/// Setzt jeden Kanal von `teil` (aus `alsLoop` mit dem Raster von `ziel`) als neuen Kanal in `ziel`, `takt` Takte
/// spaeter; Muster gleichen Namens mit anderem Inhalt heissen `_2`. Tempo, Tags und Lautstaerke von `ziel` bleiben.
/// Gibt die Zahl der neuen Kanaele zurueck; 0 (und nichts geaendert), wenn das Raster nicht das von `ziel` ist.
int setzeSpurenEin(Loop& ziel, const Loop& teil, int takt);

}  // namespace lumi::loop::midi
