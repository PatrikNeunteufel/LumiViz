/**
 * @file MidiFile.hpp
 * @brief Loop: read a standard MIDI file (docs/audio/Loop_Konzept.md §4r, stage 35b)
 *
 * Only reads, interprets nothing: notes, controllers, pitch bend, program numbers, tempo and time signature with their
 * times in ticks. What becomes of them in the loop (grid, strength, instruments, messages) is decided by the conversion
 * (35c).
 *
 * - Formats 0 and 1, also in a RIFF wrapper (`.rmi`); format 2 (independent sequences) is rejected.
 * - A **voice** is the notes of one channel in one track of the file. Controllers, pitch bend and program apply to the
 *   **channel**, no matter which track they are in — that is also how they act on a device.
 * - A damaged or truncated file yields what is readable up to the damage (`damaged`); only what is not a MIDI file or
 *   carries no note is rejected completely.
 *
 * Pure C++ without Qt and without third-party packages.
 */
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::loop::midi
{

/// The drum channel according to General MIDI, counted from 0 (in programs "10").
inline constexpr int kDrumChannel = 9;

struct MidiNote
{
    std::int64_t start = 0;  ///< in Ticks
    std::int64_t end = 0;    ///< in ticks, never before `start`
    int height = 60;           ///< 0 … 127
    int strength = 100;        ///< Velocity 1 … 127

    [[nodiscard]] bool operator==(const MidiNote&) const = default;
};

/// The notes of one channel in one track of the file, ordered by start and then pitch.
struct MidiVoice
{
    int track = 0;       ///< 0 = the first track of the file
    int port = 0;  ///< the port (Meta 0x21), 0 = not specified
    int channel = 0;      ///< 0 … 15
    std::string name;   ///< the name of the track in UTF-8, empty = none
    std::vector<MidiNote> notes;
    /// Since stage 35f (ME4 a): the texts (Meta 0x01) of the track in UTF-8, in file order — every voice of a track
    /// carries all of them. The export writes `lumiviz:instrument=…` or `lumiviz:kit=…` here (MidiLoop.hpp).
    std::vector<std::string> texts{};

    [[nodiscard]] bool operator==(const MidiVoice&) const = default;
};

/// A value at a position: controller 0 … 127, pitch bend −8192 … 8191, program 0 … 127.
struct MidiValue
{
    std::int64_t tick = 0;
    int number = 0;  ///< the controller (64 = sustain); 0 for pitch bend and program
    int value = 0;

    [[nodiscard]] bool operator==(const MidiValue&) const = default;
};

/// What applies to one channel of a port, each ordered by time (for equal times in file order).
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
    double bpm = 120.0;  ///< quarters per minute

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
    int lanes = 0;  ///< tracks of the file, including those without notes
    /// Ticks per quarter. A file with time in seconds (SMPTE) is placed at 120 BPM, with as many ticks per quarter as
    /// make the times right — hence not an `int`.
    double ticksPerQuarter = 480.0;
    std::string title;  ///< the name of the first track (format 1: the name of the piece), UTF-8
    std::vector<MidiVoice> voices;  ///< only those with notes, by track, port, channel
    std::vector<MidiChannel> channels;   ///< by port, channel; only those with a value
    /// By time, one per time (the last one in the file applies); empty = not specified (120 BPM or 4/4).
    std::vector<MidiTempo> tempo;
    std::vector<MidiTimeSignature> timeSignatures;
    std::int64_t end = 0;     ///< the end of the last note
    int withoutEnd = 0;          ///< notes without a note-off: they end with their track
    bool damaged = false;  ///< truncated or with unreadable places; the rest of the affected track is missing

    [[nodiscard]] const MidiChannel* findChannel(int port, int channel) const;
    [[nodiscard]] std::size_t noteCount() const;

    /// Since stage 35f: for `readMidi(writeMidi(d)) == d` (MidiWriter.hpp).
    [[nodiscard]] bool operator==(const MidiFile&) const = default;
};

/// Why a file was rejected.
enum class MidiError : int
{
    None,
    NoMidiFile,  ///< no `MThd` header or an unusable one
    Format2,         ///< independent sequences
    NoNotes,      ///< readable, but without a single note
};

/// Reads the bytes of a file. nothing = rejected, `errorText` gives the reason.
[[nodiscard]] std::optional<MidiFile> readMidi(std::string_view bytes, MidiError* errorText = nullptr);

}  // namespace lumi::loop::midi
