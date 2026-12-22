/**
 * @file MidiDatei.hpp
 * @brief Loop: eine Standard-MIDI-Datei lesen (docs/audio/Loop_Konzept.md §4r, Stufe 35b)
 *
 * Nur lesen, nichts deuten: Noten, Regler, Pitch Bend, Programmnummern, Tempo und Taktart mit ihren Zeiten in
 * Ticks. Was daraus im Loop wird (Raster, Staerke, Instrumente, Meldungen), entscheidet die Umsetzung (35c).
 *
 * - Format 0 und 1, auch in einer RIFF-Huelle (`.rmi`); Format 2 (unabhaengige Folgen) wird abgelehnt.
 * - Eine **Stimme** sind die Noten eines Kanals in einer Spur der Datei. Regler, Pitch Bend und Programm gelten dem
 *   **Kanal**, gleich in welcher Spur sie stehen — so wirken sie auch auf einem Geraet.
 * - Eine beschaedigte oder abgeschnittene Datei gibt, was bis zum Schaden lesbar ist (`beschaedigt`); ganz abgelehnt
 *   wird nur, was keine MIDI-Datei ist oder keine Note traegt.
 *
 * Reines C++ ohne Qt und ohne fremdes Paket.
 */
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::loop::midi
{

/// Der Kanal des Schlagzeugs nach General MIDI, ab 0 gezaehlt (in Programmen „10“).
inline constexpr int kSchlagzeugKanal = 9;

struct MidiNote
{
    std::int64_t anfang = 0;  ///< in Ticks
    std::int64_t ende = 0;    ///< in Ticks, nie vor `anfang`
    int hoehe = 60;           ///< 0 … 127
    int staerke = 100;        ///< Velocity 1 … 127

    [[nodiscard]] bool operator==(const MidiNote&) const = default;
};

/// Die Noten eines Kanals in einer Spur der Datei, nach Anfang und dann Tonhoehe geordnet.
struct MidiStimme
{
    int spur = 0;       ///< 0 = die erste Spur der Datei
    int anschluss = 0;  ///< der Ausgang (Meta 0x21), 0 = ohne Angabe
    int kanal = 0;      ///< 0 … 15
    std::string name;   ///< der Name der Spur in UTF-8, leer = keiner
    std::vector<MidiNote> noten;
    /// Seit Stufe 35f (ME4 a): die Texte (Meta 0x01) der Spur in UTF-8, in der Folge der Datei — jede Stimme einer Spur
    /// traegt alle. Der Export schreibt hier `lumiviz:instrument=…` bzw. `lumiviz:kit=…` (MidiLoop.hpp).
    std::vector<std::string> texte{};

    [[nodiscard]] bool operator==(const MidiStimme&) const = default;
};

/// Ein Wert an einer Stelle: Regler 0 … 127, Pitch Bend −8192 … 8191, Programm 0 … 127.
struct MidiWert
{
    std::int64_t tick = 0;
    int nummer = 0;  ///< der Regler (64 = Sustain); bei Pitch Bend und Programm 0
    int wert = 0;

    [[nodiscard]] bool operator==(const MidiWert&) const = default;
};

/// Was fuer einen Kanal eines Ausgangs gilt, je nach Zeit geordnet (bei gleicher Zeit in der Folge der Datei).
struct MidiKanal
{
    int anschluss = 0;
    int kanal = 0;
    std::vector<MidiWert> regler;
    std::vector<MidiWert> biegung;
    std::vector<MidiWert> programme;

    [[nodiscard]] bool operator==(const MidiKanal&) const = default;
};

struct MidiTempo
{
    std::int64_t tick = 0;
    double bpm = 120.0;  ///< Viertel je Minute

    [[nodiscard]] bool operator==(const MidiTempo&) const = default;
};

struct MidiTaktart
{
    std::int64_t tick = 0;
    int zaehler = 4;
    int nenner = 4;

    [[nodiscard]] bool operator==(const MidiTaktart&) const = default;
};

struct MidiDatei
{
    int format = 0;
    int spuren = 0;  ///< Spuren der Datei, auch solche ohne Noten
    /// Ticks je Viertel. Eine Datei mit Zeit in Sekunden (SMPTE) steht bei 120 BPM, mit so vielen Ticks je Viertel, dass
    /// die Zeiten stimmen — deshalb kein `int`.
    double ticksJeViertel = 480.0;
    std::string titel;  ///< der Name der ersten Spur (Format 1: der Name des Stuecks), UTF-8
    std::vector<MidiStimme> stimmen;  ///< nur solche mit Noten, nach Spur, Ausgang, Kanal
    std::vector<MidiKanal> kanaele;   ///< nach Ausgang, Kanal; nur solche mit einem Wert
    /// Nach der Zeit, je Zeit einer (der letzte der Datei gilt); leer = keine Angabe (120 BPM bzw. 4/4).
    std::vector<MidiTempo> tempo;
    std::vector<MidiTaktart> taktarten;
    std::int64_t ende = 0;     ///< das Ende der letzten Note
    int ohneEnde = 0;          ///< Noten ohne Note-Off: sie enden mit ihrer Spur
    bool beschaedigt = false;  ///< abgeschnitten oder mit unlesbaren Stellen; der Rest der betroffenen Spur fehlt

    [[nodiscard]] const MidiKanal* findeKanal(int anschluss, int kanal) const;
    [[nodiscard]] std::size_t notenZahl() const;

    /// Seit Stufe 35f: fuer `liesMidi(schreibeMidi(d)) == d` (MidiSchreiben.hpp).
    [[nodiscard]] bool operator==(const MidiDatei&) const = default;
};

/// Warum eine Datei abgelehnt wurde.
enum class MidiFehler : int
{
    Keiner,
    KeineMidiDatei,  ///< kein Kopf `MThd` oder ein unbrauchbarer
    Format2,         ///< unabhaengige Folgen
    KeineNoten,      ///< lesbar, aber ohne eine einzige Note
};

/// Liest die Bytes einer Datei. nichts = abgelehnt, `fehler` nennt den Grund.
[[nodiscard]] std::optional<MidiDatei> liesMidi(std::string_view bytes, MidiFehler* fehler = nullptr);

}  // namespace lumi::loop::midi
