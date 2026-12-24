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
inline constexpr int kDrumChannel = 9;

struct MidiNote
{
    std::int64_t start = 0;  ///< in Ticks
    std::int64_t end = 0;    ///< in Ticks, nie vor `anfang`
    int height = 60;           ///< 0 … 127
    int strength = 100;        ///< Velocity 1 … 127

    [[nodiscard]] bool operator==(const MidiNote&) const = default;
};

/// Die Noten eines Kanals in einer Spur der Datei, nach Anfang und dann Tonhoehe geordnet.
struct MidiVoice
{
    int track = 0;       ///< 0 = die erste Spur der Datei
    int port = 0;  ///< der Ausgang (Meta 0x21), 0 = ohne Angabe
    int channel = 0;      ///< 0 … 15
    std::string name;   ///< der Name der Spur in UTF-8, leer = keiner
    std::vector<MidiNote> notes;
    /// Seit Stufe 35f (ME4 a): die Texte (Meta 0x01) der Spur in UTF-8, in der Folge der Datei — jede Stimme einer Spur
    /// traegt alle. Der Export schreibt hier `lumiviz:instrument=…` bzw. `lumiviz:kit=…` (MidiLoop.hpp).
    std::vector<std::string> texts{};

    [[nodiscard]] bool operator==(const MidiVoice&) const = default;
};

/// Ein Wert an einer Stelle: Regler 0 … 127, Pitch Bend −8192 … 8191, Programm 0 … 127.
struct MidiValue
{
    std::int64_t tick = 0;
    int number = 0;  ///< der Regler (64 = Sustain); bei Pitch Bend und Programm 0
    int value = 0;

    [[nodiscard]] bool operator==(const MidiValue&) const = default;
};

/// Was fuer einen Kanal eines Ausgangs gilt, je nach Zeit geordnet (bei gleicher Zeit in der Folge der Datei).
struct MidiChannel
{
    int port = 0;
    int channel = 0;
    std::vector<MidiValue> controllers;
    std::vector<MidiValue> bend;
    std::vector<MidiValue> programme;

    [[nodiscard]] bool operator==(const MidiChannel&) const = default;
};

struct MidiTempo
{
    std::int64_t tick = 0;
    double bpm = 120.0;  ///< Viertel je Minute

    [[nodiscard]] bool operator==(const MidiTempo&) const = default;
};

struct MidiTimeSignature
{
    std::int64_t tick = 0;
    int numerator = 4;
    int denominator = 4;

    [[nodiscard]] bool operator==(const MidiTimeSignature&) const = default;
};

struct MidiFile
{
    int format = 0;
    int lanes = 0;  ///< Spuren der Datei, auch solche ohne Noten
    /// Ticks je Viertel. Eine Datei mit Zeit in Sekunden (SMPTE) steht bei 120 BPM, mit so vielen Ticks je Viertel, dass
    /// die Zeiten stimmen — deshalb kein `int`.
    double ticksPerQuarter = 480.0;
    std::string title;  ///< der Name der ersten Spur (Format 1: der Name des Stuecks), UTF-8
    std::vector<MidiVoice> voices;  ///< nur solche mit Noten, nach Spur, Ausgang, Kanal
    std::vector<MidiChannel> channels;   ///< nach Ausgang, Kanal; nur solche mit einem Wert
    /// Nach der Zeit, je Zeit einer (der letzte der Datei gilt); leer = keine Angabe (120 BPM bzw. 4/4).
    std::vector<MidiTempo> tempo;
    std::vector<MidiTimeSignature> timeSignatures;
    std::int64_t end = 0;     ///< das Ende der letzten Note
    int withoutEnd = 0;          ///< Noten ohne Note-Off: sie enden mit ihrer Spur
    bool damaged = false;  ///< abgeschnitten oder mit unlesbaren Stellen; der Rest der betroffenen Spur fehlt

    [[nodiscard]] const MidiChannel* findChannel(int port, int channel) const;
    [[nodiscard]] std::size_t noteCount() const;

    /// Seit Stufe 35f: fuer `liesMidi(schreibeMidi(d)) == d` (MidiSchreiben.hpp).
    [[nodiscard]] bool operator==(const MidiFile&) const = default;
};

/// Warum eine Datei abgelehnt wurde.
enum class MidiError : int
{
    None,
    NoMidiFile,  ///< kein Kopf `MThd` oder ein unbrauchbarer
    Format2,         ///< unabhaengige Folgen
    NoNotes,      ///< lesbar, aber ohne eine einzige Note
};

/// Liest die Bytes einer Datei. nichts = abgelehnt, `fehler` nennt den Grund.
[[nodiscard]] std::optional<MidiFile> readMidi(std::string_view bytes, MidiError* errorText = nullptr);

}  // namespace lumi::loop::midi
