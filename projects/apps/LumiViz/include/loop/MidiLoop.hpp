/**
 * @file MidiLoop.hpp
 * @brief Loop: make an arrangement from a MIDI file that has been read (`MidiFile.hpp`)
 *        (docs/audio/Loop_Konzept.md §4r, stage 35c; decisions MI1 a to MI4 a, Patrik S300)
 *
 * - **Times** exact (MI2 a): the fraction of a step is stored as an offset on the note; with `snap` to the nearest
 *   step.
 * - **Strength**: 40 · lg(v / 127) dB, hence `Note::loudness` (v / 127)². The same curve applies to volume and expression —
 *   as laid down by the SoundFont specification 2.01 in §8.4.1, §8.4.5 and §8.4.7 —, and the expression of the loop
 *   already computes this way (`expressionDb`).
 * - **Contours**: sustain (64), sostenuto (66), expression (11, with the changes of 7) and pitch bend to the lanes of the
 *   pattern; volume to the fader of the channel, pan to the pattern. Since stage 35f (ME4 a) una corda (67) to the switch
 *   lane `unaCorda` if the selected instrument knows it.
 * - **Instrument and kit** (ME4 a): if the track carries a text `lumiviz:instrument=…` or `lumiviz:kit=…` (as written by
 *   the export, MidiExport.hpp) and what it names exists, `suggestion` preselects it.
 * - **Drums** (channel 10): a drum pattern with roles according to General MIDI, rounded to steps.
 * - **Time signature** (MI4 a): the first one in the file applies. More than 64 bars are split into several patterns.
 *
 * `MidiMessages` counts what the import leaves out or changes — the window shows it beforehand.
 */
#pragma once

#include "loop/DrumKit.hpp"  // role
#include "loop/Loop.hpp"
#include "loop/MidiFile.hpp"

#include <QString>
#include <QStringList>

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace lumi::loop::midi
{

/// Stage 35f (ME4 a): the prefix of the texts (Meta 0x01) with which the export names the instrument or the kit per track.
inline constexpr std::string_view kTextInstrument = "lumiviz:instrument=";
inline constexpr std::string_view kTextKit = "lumiviz:kit=";
/// The switch lane *Una corda* (stage 31f, like `core::hammer::kLaneUnaCorda`) that controller 67 goes to (ME3 a, ME4 a).
inline constexpr const char* kLaneUnaCorda = "unaCorda";

/// What happens to a voice of the file (MI3 a).
struct MidiSelection
{
    bool an = true;
    QString instrument;  ///< ref as in a pattern; empty for drums
    QString kit;         ///< only for drums (channel 10): the ref of a kit

    [[nodiscard]] bool operator==(const MidiSelection&) const = default;
};

struct MidiOptions
{
    std::vector<MidiSelection> voices;  ///< one per voice of the file; if one is missing, it is off
    bool snap = false;         ///< *Snap to grid* instead of *As played*
    int stepsPerBeat = 4;
    /// 0 = the time signature of the file. Otherwise that of the open loop: a quarter of the file is one beat — unless
    /// both have the same number of beats per bar, then its beat.
    int beatsPerBar = 0;

    [[nodiscard]] bool operator==(const MidiOptions&) const = default;
};

/// What the import does not take over as it is in the file. 0 = none of it.
struct MidiMessages
{
    int timeSignatureChanges = 0;          ///< changes of the time signature that are not carried over (MI4 a)
    bool timeSignatureReplaced = false;  ///< the first time signature does not fit the grid of the loop: 4/4
    bool tempoClamped = false;   ///< a tempo is outside 20 … 400 BPM, or there are too many changes
    int outside = 0;           ///< notes outside A0 … C8: left out
    int doubled = 0;              ///< the same pitch at the same position: the louder one stays
    int shortened = 0;             ///< notes that extend beyond the end of a pattern and end there
    int strikesShifted = 0;   ///< drum beats that are not on a step
    int strikesMerged = 0;     ///< drum beats that fall on one step together with another one
    int strikesWithoutSound = 0;    ///< drum beats for which the kit has nothing: left out
    QStringList rolesReplaced;    ///< "Crash → open hat": the kit does not have the role
    int programChanges = 0;      ///< change of the instrument in the middle of a voice
    int softPedal = 0;            ///< una corda (67) pressed on an instrument without the `unaCorda` lane: left out
    int modulation = 0;           ///< voices with modulation (1): not taken over

    [[nodiscard]] bool operator==(const MidiMessages&) const = default;
};

struct MidiConversion
{
    Loop loop;
    MidiMessages messages;
};

/// The bundled instrument for a program number (0 … 127, General MIDI); outside: `grand_piano`.
[[nodiscard]] QString instrumentForProgram(int program);
/// The name of the program according to General MIDI, such as "Acoustic Grand Piano"; empty outside the range.
[[nodiscard]] QString programName(int program);
/// The name of a drum key according to General MIDI, such as "Cowbell"; otherwise "Drum 24".
[[nodiscard]] QString drumName(int height);
/// The role of a drum key according to General MIDI (36 kick, 38 snare, 42 hat …); a key without a role of its own is
/// `perc` with number 0 — the import numbers them according to what the file plays. The export reverses this.
[[nodiscard]] Role roleForKey(int height);
/// Does the instrument (ref as in a pattern) know the switch lane *Una corda* (`unaCorda`, stage 31f)?
[[nodiscard]] bool hasUnaCorda(const QString& instrument);

/// The program a voice starts with; −1 = not specified.
[[nodiscard]] int programOf(const MidiFile& file, const MidiVoice& voice);
/// The name of the voice in the loop: the name of the track — with the channel if several voices carry it —, otherwise the
/// program, otherwise "Channel 3". A distinct one per voice.
[[nodiscard]] QStringList voiceNames(const MidiFile& file);

/// The share of the notes (without drums, if there are others) that start on the grid, 0 … 1.
[[nodiscard]] double gridShare(const MidiFile& file, int stepsPerBeat, int beatsPerBar = 0);
/// The preselection of the window: every voice on, instrument by the text of the track (ME4 a), otherwise by program, the
/// kit by the text, otherwise the one that plays the most beats with a sound of its own, and the grid: 4 if 95 % of the
/// notes lie on it, otherwise the first of 3, 6, 8, 12, 16, otherwise 4.
[[nodiscard]] MidiOptions suggestion(const MidiFile& file);

/// The file as a loop: one channel per voice. `title` for the tags if the file carries none.
[[nodiscard]] MidiConversion alsLoop(const MidiFile& file, const MidiOptions& options, const QString& title = {});

/// An excerpt for the audition in the window (stage 35d).
struct MidiPreview
{
    Loop loop;             ///< only this voice, only the notes of the excerpt, then silent; empty = nothing to hear
    int startStep = 0;  ///< the bar in which the voice starts
    double durationMs = 0.0;  ///< the excerpt and 600 ms release tail
};

/// The first `bars` bars of a voice, from the bar in which it starts — with its instrument and the lanes, as `alsLoop`
/// converts them, even if it is deselected. `bpm` = the tempo of the open loop, otherwise that of the file.
[[nodiscard]] MidiPreview preview(const MidiFile& file, const MidiOptions& options, std::size_t voice, int bars,
                                    std::optional<double> bpm = std::nullopt);

/// Puts every channel of `part` (from `alsLoop` with the grid of `target`) as a new channel into `target`, `bar` bars
/// later; patterns of the same name with different content are called `_2`. Tempo, tags and volume of `target` stay.
/// Returns the number of new channels; 0 (and nothing changed) if the grid is not that of `target`.
int insertTracks(Loop& target, const Loop& part, int bar);

}  // namespace lumi::loop::midi
