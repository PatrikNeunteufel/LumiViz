/**
 * @file Saiten.hpp
 * @brief Loop: die Saiten eines Saiteninstruments — Stimmung, Capo und die
 *        Regel, nach der eine Note ihre Saite bekommt
 *        (docs/audio/Saiten_Konzept.md, Stufe 23a; Entscheide Patrik S132:
 *        S-M1 a, S-M2 a, S-M2b, S-M2c a)
 *
 * Die Saiten gehoeren dem **Instrument** (S-M1 a): ein `Saitensatz` traegt je
 * Saite den Ton der leeren Saite und das Capo. Ein Instrument ohne Saiten ist
 * wie bis Stufe 22. Eine Note kann ihre Saite tragen (S-M2 a); traegt sie
 * keine, waehlt das Programm sie nach der Regel des Musters (S-M2b, S-M2c a).
 *
 * Hier steht nur das Modell — welche Saite eine Note bekommt, rechnet erst
 * Stufe 23b. Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "loop/Articulation.hpp"

#include <QLatin1String>
#include <QString>

#include <algorithm>
#include <functional>
#include <vector>

namespace lumi::loop
{

/// So viele Saiten traegt ein Instrument hoechstens (eine Zwoelfsaitige).
inline constexpr int kStringsMax = 12;
/// So weit kann das Capo hinauf, in Buenden.
inline constexpr int kCapoMax = 12;
/// So viele Buende ueber der leeren Saite (mit Capo) ist ein Ton noch greifbar
/// (Stufe 23b, von Claude gesetzt: eine Gitarre mit 24 Buenden).
inline constexpr int kFretsMax = 24;

/// Die Regel fuer eine Note ohne eigene Saite (S-M2b, beide schaltbar).
enum class StringChoice : int
{
    /// *Per chord*: Noten, die zugleich klingen, auf verschiedenen Saiten mit
    /// dem kleinsten Abstand der Buende; bei Gleichstand die tiefste Lage.
    /// Ohne Gedaechtnis.
    PerSound = 0,
    /// *Follow hand*: wie JeKlang, unter mehreren Moeglichkeiten aber die
    /// naechste zur Lage des vorigen Klangs.
    Hand = 1,
};

/// Wie die Regel in einer Datei steht: `perChord`, `followHand`.
[[nodiscard]] inline QLatin1String stringChoiceName(StringChoice choice)
{
    return QLatin1String(choice == StringChoice::Hand ? "followHand" : "perChord");
}
/// Fehlt die Regel oder ist sie unbekannt, gilt *Per chord*.
[[nodiscard]] inline StringChoice stringChoiceFromName(const QString& name)
{
    return name == QLatin1String("followHand") ? StringChoice::Hand : StringChoice::PerSound;
}

/// Die Saiten eines Instruments.
struct StringSet
{
    /// Je Saite der Ton der leeren Saite (MIDI-Nummer, 0 … 127), in der
    /// Reihenfolge am Instrument — bei der Gitarre von der tiefen E-Saite an
    /// (`E2 A2 D3 G3 B3 E4`), bei der Ukulele `G4 C4 E4 A4` (die G-Saite ist
    /// hoch). Die Stelle in der Liste ist die Saite einer Note (`Note::saite`).
    /// Leer = kein Saiteninstrument.
    std::vector<int> openNote;
    int capo = 0;  ///< 0 … `kCapoMax`: so viele Buende hoeher klingt jede leere Saite
    /// Die Regel, die ein neues Muster dieses Instruments bekommt (S-M2c a).
    StringChoice choice = StringChoice::PerSound;
    /// Scale: die Mensur, die schwingende Laenge vom Sattel zum Steg, in mm
    /// (Stufe 23d, Entscheid S-U3 a); 0 = nicht gesetzt — dann gilt
    /// `kMensurVorgabeMm`. Lagen am Instrument (Tonabnehmer) stehen in mm vom
    /// Steg und werden mit ihr zum Anteil der Saite.
    double scaleLengthMm = 0.0;
    /// Strum, das ein neues Muster dieses Instruments bekommt (Stufe 24a,
    /// S-W2 a) — wie `wahl`.
    Strum strum;
    /// *Fretless* (Stufe 25c, S-L9 a): ohne Buende — ein Slide gleitet stetig statt
    /// von Bund zu Bund; die Tabs zeigen keine Bundzahl.
    bool fretless = false;
    /// *Tremolo arm* (Stufe 28c-2a, SK11 a): so weit senkt und hebt der Vibratohebel den
    /// Ton, in Halbtoenen (0 … `kHebelMaxHt`); beide 0 = kein Hebel — dann wirkt die Spur
    /// Pitch an der Saite nicht (SF6 a). In der Datei `tremoloDown`, `tremoloUp` (seit
    /// `.lvinst` Fassung 15, immer).
    double tremoloArmDownHt = 0.0;
    double tremoloArmUpHt = 0.0;
    /// Seit 34k-8e (ZG2 a): so weit greift die Hand auf dem Instrument, in Halbtoenen ueber der leeren
    /// Saite ohne Capo — der Satz eines Kerns (`kern::KernSaitensatz::buende`; Gitarre 19, Laute und Oud
    /// 12). 0 = keine Grenze des Instruments: dann `kBuendeMax` ab dem Capo. Nicht in der Datei: ein Kern
    /// gibt sie beim Laden (`uebernimmKernSaiten`, Instrument.hpp).
    int frets = 0;

    [[nodiscard]] bool isStringInstrument() const { return !openNote.empty(); }
    [[nodiscard]] bool hasTremoloArm() const { return tremoloArmDownHt > 0.0 || tremoloArmUpHt > 0.0; }
    [[nodiscard]] int count() const { return static_cast<int>(openNote.size()); }

    [[nodiscard]] bool operator==(const StringSet&) const = default;
};

/// Der Vibratohebel (SK11 a): die Grenze je Richtung, und was gilt, wenn man ihn im
/// Creator einschaltet (von Claude gesetzt, in den Hoerproben zu pruefen).
inline constexpr double kTremoloArmMaxHt = 24.0;
inline constexpr double kTremoloArmDownDefault = 2.0;
inline constexpr double kTremoloArmUpDefault = 1.0;

/// Die Grenzen der Mensur, in mm; und was gilt, solange keine gesetzt ist
/// (von Claude gesetzt: eine Gitarre mit 648 mm, bis die Vorlagen ihre eigene
/// mit Quelle tragen — S-U3 a).
inline constexpr double kScaleLengthMinMm = 100.0;
inline constexpr double kScaleLengthMaxMm = 1200.0;
inline constexpr double kScaleLengthDefaultMm = 648.0;
/// Die Mensur, mit der gerechnet wird: die gesetzte oder die Vorgabe.
[[nodiscard]] inline double scaleLengthOf(const StringSet& strings)
{
    return strings.scaleLengthMm > 0.0 ? strings.scaleLengthMm : kScaleLengthDefaultMm;
}

/// Der Bund, in dem `hoehe` auf `saite` liegt — gezaehlt ab dem Capo (0 = die
/// leere Saite mit Capo). Greifbar ist er in 0 … `hoechsterBund`.
[[nodiscard]] inline int fretOn(const StringSet& strings, int stringIndex, int height)
{
    return height - strings.openNote[static_cast<std::size_t>(stringIndex)] - strings.capo;
}
/// Der hoechste greifbare Bund ab dem Capo: `kBuendeMax`, oder seit 34k-8e an einem Instrument mit
/// eigener Grenze (`Saitensatz::buende`) was ueber dem Capo davon bleibt.
[[nodiscard]] inline int highestFret(const StringSet& strings)
{
    return strings.frets > 0 ? std::max(0, strings.frets - strings.capo) : kFretsMax;
}
[[nodiscard]] inline bool grabbableOn(const StringSet& strings, int stringIndex, int height)
{
    if (stringIndex < 0 || stringIndex >= strings.count()) return false;
    const int fret = fretOn(strings, stringIndex, height);
    return fret >= 0 && fret <= highestFret(strings);
}

/// Der hoechste Teilton eines Flageoletts (S-W7 a, von Claude gesetzt: n bis 6).
inline constexpr int kFlageoletPartialMax = 6;

/// Wie ein Ton als Flageolett auf einer Saite entsteht (S-W7 a).
struct Flageolet
{
    int partial = 0;          ///< 2 … `kFlageolettTeiltonMax`; 0 = auf dieser Saite keines
    int fret = 0;             ///< gegriffen (ab dem Capo): 0 bei einem natuerlichen
    bool artificial = false;  ///< gegriffen, der Knoten 12 Buende darueber (n = 2)

    [[nodiscard]] bool operator==(const Flageolet&) const = default;
};
/// So viele Halbtoene liegt der Teilton `n` ueber dem Grundton, gerundet:
/// 12, 19, 24, 28, 31 fuer n = 2 … 6 (n = 5 klingt 14 Cent tiefer, n = 6 2 Cent).
[[nodiscard]] int partialSemitones(int partial);
/// Das Flageolett, mit dem `hoehe` (der klingende Ton) auf `saite` entsteht:
/// zuerst ein natuerliches (leere Saite, das kleinste n), sonst ein
/// kuenstliches (gegriffen auf Bund f, bis f + 12 ≤ `hoechsterBund`).
[[nodiscard]] Flageolet flageoletOn(const StringSet& strings, int stringIndex, int height);

/// Werte in ihre Grenzen: hoechstens `kSaitenMax` Saiten (was dahinter steht,
/// faellt weg), jeder Ton in 0 … 127, das Capo in 0 … `kCapoMax`.
void sanitizeStrings(StringSet& strings);

/// Eine Stimmung, wie sie im Creator unter *Tuning* zur Wahl steht (S-U1 a).
struct TuningTemplate
{
    const char* key;  ///< `guitar`, `dropD` …
    const char* title;       ///< wie es im Programm steht: „Guitar standard"
    std::vector<int> openNote;   ///< die Toene der leeren Saiten, wie `Saitensatz::leer`
    /// Die uebliche Mensur in mm (S-U3 a, S-K7 a; Belege in
    /// docs/audio/Saiten_Konzept.md §6b) — wer die Vorlage waehlt, bekommt sie.
    double scaleLengthMm = 0.0;
    /// Ohne Buende (Stufe 25c, S-L9 a) — wer die Vorlage waehlt, bekommt es (die Violine).
    bool fretless = false;
};

/// Die Vorlagen in der Reihenfolge der Auswahl — ohne *None* und *Custom*.
[[nodiscard]] const std::vector<TuningTemplate>& tuningTemplates();
/// Die Vorlage, deren Toene `saiten` traegt (das Capo zaehlt nicht) — oder
/// nullptr: kein Saiteninstrument oder eine eigene Stimmung (*Custom*). Die
/// Vorlage steht nicht in der Datei; sie folgt aus den Toenen.
[[nodiscard]] const TuningTemplate* templateOf(const StringSet& strings);

}  // namespace lumi::loop
