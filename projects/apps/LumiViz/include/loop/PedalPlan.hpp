/**
 * @file PedalPlan.hpp
 * @brief Loop: how long sustain and sostenuto hold a note
 *        (docs/audio/Spielweisen_Konzept.md, stage 28b; decisions Patrik S140:
 *        SK5 a, SK6 a, SF7 a)
 *
 * The pedals extend a note beyond its end — so its tone is held longer and only
 * decays afterwards. The calculation is done per **occurrence** of a note in a
 * clip, because how long it holds depends on the position in the clip (SK5 a):
 *
 * - The lane is read like the pattern, pass by pass. Before the first point of a
 *   pass the pedal is up — at the seam it only holds if the lane has a point
 *   there that is pressed.
 * - At the very end of the clip the pedal counts as released.
 * - A synth layer reads both pedals as switches (SK6 a): pressed from
 *   `kPedalThreshold` on. On an instrument whose core computes the damper
 *   (`InstrumentInfo::damper`, the hammer string), sustain has been continuous
 *   since S306 (HP7-3 a): if it is partly pressed while a note
 *   sounds, the tone carries the contour of the damper (`damperContour`).
 *   Sostenuto is a switch everywhere.
 * - **Sustain** holds a note whose end lies within a pressed pedal until the
 *   pedal is released. **Sostenuto** only holds the notes that have already
 *   started and not yet ended when it is pressed (one that starts at the same
 *   moment counts too), until it is released.
 * - If the same pitch is struck again in the clip, the held tone ends there
 *   (set by Claude: a key has one string — the new stroke takes over the held
 *   tone, just as the same tone cuts itself off in the compute core).
 *
 * Since GS-5-5 (GS14 a): on the harp *Let ring* holds a note until the next pluck
 * of the same string (under the diagram of the pedal lanes, the same rule as the
 * core) or until its pedal changes (`harpPlaysUntil`).
 *
 * A pattern without points on the pedals stays as it was: its tones are named as
 * up to stage 27 (`toneSound` with `noteMs`). No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Info.hpp"
#include "loop/Loop.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lumi::loop
{

struct BowPlan;  // loop/BowPlan.hpp

/// From here on a pedal counts as pressed on a synth layer (SK6 a).
inline constexpr double kPedalThreshold = 0.5;

/// Does the pattern have a point on sustain or sostenuto?
[[nodiscard]] bool hasPedal(const Pattern& pattern);

/// How far the note `note` sounds in the repeat `round` of a clip with `repeats` repeats, in steps from the start of
/// the clip: its end — or later if a pedal holds it. Never beyond the end of the clip, never beyond the next onset of
/// the same pitch in it.
[[nodiscard]] double heldUntil(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note);

/// 31e-2 (UF8 a): the stretches of a clip with `repeats` repeats in which the sustain pedal is pressed — [from, to) in
/// steps from the start of the clip, as `heldUntil` reads it (up before the first point, released at the end of the
/// clip). Empty without a lane.
[[nodiscard]] std::vector<std::pair<double, double>> sustainPressed(const Loop& loop, const Pattern& pattern, int repeats);

/// S306 (HP7-4 a): a stretch [from, to) of the clip in steps in which the sustain pedal is on one damper step
/// (1 … `core::kDamperSteps`, the latter = fully pressed).
struct SustainStretch
{
    double from = 0.0;
    double to = 0.0;
    int velocityLevel = 0;

    [[nodiscard]] bool operator==(const SustainStretch&) const = default;
};
/// The stretches with a step above 0, divided at every change of the step; a ramp changes where it crosses half a step. A
/// lane that only jumps between 0 and 1 gives the stretches from `sustainPressed`.
[[nodiscard]] std::vector<SustainStretch> sustainSteps(const Loop& loop, const Pattern& pattern, int repeats);
/// S306 (HP7-3 a): the contour of the damper over the tone of this occurrence — the first point at the release of the
/// key (the end of the note or what sostenuto holds), then every change of the step, in ms from the onset, values step /
/// `core::kDamperSteps`; step 0 at the next onset of the same pitch and at the end of the clip. Only as far as the key
/// still sounds (`DamperInfo::law`, −60 dB). Empty if the damper is only fully on or fully free there — then the pedal
/// holds as before (`heldMs`) —, if the key has none or the pattern has no sustain.
[[nodiscard]] std::vector<SwitchPoint> damperContour(const Loop& loop, const Pattern& pattern, int repeats, int round,
                                                         std::size_t note, const DamperInfo& damper, int startBar = 0);

/// The duration of the note in milliseconds, rounded, at its position `stroke` in the clip (SPT-3): without a tempo lane
/// exactly `Loop::noteMs`.
[[nodiscard]] int noteMsAt(const TimeInClip& time, const Note& note, double stroke);

/// 34m-10f-2 (AZ1 a): the duration `durationMs` of the occurrence `round` of the note according to the breath marks of the
/// pattern (`TimeLanes::breath`, `steps` = length of the pattern in steps): if the note sounds into the breath before a
/// mark that lies after its onset (in this or the next repeat), it ends before the mark by the duration of the breath,
/// shortened to no less than `kBreathNoteMinMs`; never longer than `durationMs`. Without breath marks exactly `durationMs`.
[[nodiscard]] int breathMs(const TimeInClip& time, const Pattern& pattern, double steps, int round, const Note& note, int durationMs);
/// … with the duration of the note (`noteMsAt`): the duration without a pedal, as every planning uses it.
[[nodiscard]] int noteMsWithBreath(const TimeInClip& time, const Pattern& pattern, double steps, int round, const Note& note);

/// How long the tone of this occurrence is held, in milliseconds: without a pedal the duration of the note (`noteMsAt`),
/// otherwise the time from the onset to `heldUntil`. `startBar` is the start of the clip in the arrangement — with the
/// tempo lane the time depends on the position (SPT-3, TP1-5 a); without a lane it has no effect. Applies to all
/// functions here with `startBar`.
[[nodiscard]] int heldMs(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                             int startBar = 0);

/// Does the pattern compute its tones per occurrence (pedal, pitch, vibrato or, since GS-5-1, a switch have points)?
/// Otherwise they are named as up to stage 27, one per pitch and duration.
[[nodiscard]] bool playsPerOccurrence(const Pattern& pattern);

/// The values of the switches at the start of the note `note` (GS-5-1, GS12 a): per switch lane of the pattern whose
/// name is given by `switchControl` and which has points, the value of the step there (`levelAt`), put into the range
/// of the switch, rounded to an integer where it is one. No value before the first point — the default of the
/// instrument applies there. Read in the pattern, hence the same in every pass. Ordered like `sanitizeCoreLanes`; empty
/// without lanes.
[[nodiscard]] std::vector<CoreLaneValue> switchesAtOnset(const Pattern& pattern, std::size_t note,
                                                           const std::vector<CoreSwitch>& switchControl);

/// Does an instrument with these switches have two manuals (S304, 31g, RG2 a: the harpsichord with its coupler)? Then
/// the note with `kUpperManual` is on the upper one.
[[nodiscard]] bool hasManuals(const std::vector<CoreSwitch>& switchControl);
/// Does at least one register of its manual pluck at the note `note` (RG1 a: no register on = silent)? Lower: *8' back* and
/// *4'*, with the coupler also *8' front*; upper: only *8' front*. Always without two manuals.
[[nodiscard]] bool registerIsPlaying(const Pattern& pattern, std::size_t note, const std::vector<CoreSwitch>& switchControl);

/// The tone of this occurrence of an instrument without strings (stage 28c-1b): duration according to the pedals
/// (`heldMs`), plus the Pitch and Vibrato lanes over it — in ms from the onset, across the seam into the next repeat,
/// beyond the end of the clip the value there. Read up to the end of the held note; in the release tail the last value
/// applies (set by Claude). A Pitch lane that is 0 everywhere is dropped — the tone is then named as without it. With
/// `hammer` (the instrument has a hammer string, `InstrumentInfo::hammer`) it carries the velocity level of the note
/// (HK2 a, `velocityLevel`); without it stays 0.
[[nodiscard]] ToneSpec toneInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                  bool hammer = false, int startBar = 0);
/// As above with the whole info (GS-5-1): step according to `info.velocityLevelInName`, plus the switches at the onset
/// as fixed values of the lanes of the core (`switchesAtOnset`); since GS-5-4 the partial (`partialOfNote`).
[[nodiscard]] ToneSpec toneInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                  const InstrumentInfo& info, int startBar = 0);
/// Since GS-5-4 (GS13 a): the partial of the tone of a note without a string plan — 2 for *Harmonic* on a core that
/// plays the flageolet without a string set (`InstrumentInfo::harp`), otherwise 1.
[[nodiscard]] int partialOfNote(const Note& note, const InstrumentInfo& info);
/// As above, with the info: since GS-5-5 (GS14 a) also on the harp with a *Let ring* note (its end depends on the notes
/// after it).
[[nodiscard]] bool playsPerOccurrence(const Pattern& pattern, const InstrumentInfo& info);
/// GS-5-5 (GS14 a): the diagram of the harp at `position` (steps in the pattern) — per pedal the step of its switch lane
/// (`pedalC` … `pedalB`, rounded to −1 … 1), before its first point the table; like `switchesAtOnset`.
[[nodiscard]] std::array<int, 7> harpDiagramAt(const Pattern& pattern, double position, const HarpInfo& harp);
/// GS-5-5: the string (its natural note) that the note `note` plucks under the diagram at its start — with *Harmonic* the
/// string an octave lower (GS13 a); the same rule as the core (`core::pluck::playedNaturalNote`). −1 without a note.
[[nodiscard]] int harpStringOfNote(const Pattern& pattern, std::size_t note, const HarpInfo& harp);
/// GS-5-5 (GS14 a): how far a note with *Let ring* sounds on the harp (steps from the start of the clip): until the next
/// stroke of the same string or the next change of its pedal; after the last one in the clip the next pass counts (like the
/// string plan, S-W6 a). −1 without *Let ring*.
[[nodiscard]] double harpPlaysUntil(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                    const HarpInfo& harp);
/// S259: the same for all notes of a clip in one pass (index `round · notes + note`; −1 without *Let ring*) — the string of
/// each note once, sorted lists per string and pedal; O(n log n) instead of quadratic.
[[nodiscard]] std::vector<double> harpPlaysUntilAll(const Loop& loop, const Pattern& pattern, int repeats,
                                                     const HarpInfo& harp);
/// S259: the ends for `toneInClip` once per clip — empty without a harp; whoever runs over all notes of a clip (`plane`,
/// `Loop::soundNames`) computes them beforehand and passes them along.
[[nodiscard]] std::vector<double> harpEndsInClip(const Loop& loop, const Pattern& pattern, int repeats,
                                                    const InstrumentInfo& info);
/// Like `toneInClip` with info, with the ends from `harpEndsInClip` of the same clip. Since 34m-10d-1 (SA1 a) the tone
/// of an instrument with randomness per occurrence (`InstrumentInfo::randomPerOccurrence`) carries the seed from the
/// base `reason` of the clip (`seedBaseOf`), the repeat and the note (`seedInClip`).
/// Since 34m-10f-3 (LV1 a) with `lungs` from `lungsInClip` of the same clip: an occurrence with 0 stays silent
/// (`durationMs` 0 — whoever plans leaves the tone out), one with > 0 ends after that many ms; `nullptr` or empty =
/// without lungs. Since 34m-10f-5 (ST1 a) with *Spread* on the pattern and spread on the instrument
/// (`InstrumentInfo::spread`) the offset `intonationImClip` of this occurrence on the line of the core: added to its
/// points or its value at the onset, without points as the value at the onset (default plus offset), within the limits
/// of the line.
[[nodiscard]] ToneSpec toneInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                  const InstrumentInfo& info, const std::vector<double>& harpEnds,
                                  int startBar = 0, std::uint32_t reason = 0, const std::vector<int>* lungs = nullptr);
/// 34m-10h-3 (BH1 a): the slurs of a pattern on an instrument that slurs blown notes (`InstrumentInfo::slurs`) — per
/// note the index of the previous one it is slurred to, otherwise −1; empty if the instrument does not slur or no note
/// carries *Legato*, *Slide* or *Soft tongue*. The previous one is the most recent note of the same voice that starts
/// before it (several at once: the nearest in pitch) and does not have a successor yet. No slur is made after a rest of
/// at least one step (a smaller gap is a shortened end, N1 a), across a breath mark, after *Fall* or *Doit* and on a
/// key that does not sound; never across the seam of a repeat. Since 36-8e for a bowed instrument the slurs of its plan
/// (`planBow`).
[[nodiscard]] std::vector<int> slursInPattern(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info);
/// 34m-10h-4 (XB2 a): why a note with *Legato*, *Slide* or *Soft tongue* does not slur — the editor shows it as a red "!".
enum class SlurObstacle : int
{
    Nothing = 0,   ///< it slurs, or it does not want to slur
    NoPrevious,  ///< no note of its voice starts before it (or the previous one already has a successor)
    Muted,        ///< its own key does not sound on this instrument
    PreviousMuted,  ///< the key of the previous one does not sound
    EndGesture,     ///< the previous one ends with *Fall* or *Doit*
    Pause,        ///< there is a rest of at least one step before it
    Breath,         ///< there is a breath mark in between
    Slap,           ///< it is a *Slap* itself, which always starts anew (37-8e)
    Staccato,       ///< the previous one is *Staccato*: the tongue has ended it (37-8e)
};
struct Slurs
{
    std::vector<int> previous;                     ///< per note like `slursInPattern`
    std::vector<SlurObstacle> obstacle;    ///< per note, why it does not slur despite its articulation
};
/// 37-8e: the trill of a note as it sounds — none if the instrument plays none or does not play the upper key.
[[nodiscard]] core_models::Trill trillOfNote(const Note& note, const InstrumentInfo& info);
/// `slursInPattern` with the reason per note; both empty if the instrument does not slur or no note wants to slur.
[[nodiscard]] Slurs slursWithReason(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info);
/// 34m-10h-3: the maximum length of a tone made of slurred notes (s) — longer chains start anew at the next note (a tone
/// computes at most `kToneMaxSeconds`, release tail included; set by Claude).
inline constexpr double kChainMaxS = 26.0;
/// 34m-10h-3: the tones of an occurrence on an instrument without strings. Without a slur the tone from `toneInClip` (none
/// without air supply). With a slur the head carries the chain (`ToneSpec::contour`: per link time, key, kind, level and
/// growl): duration up to the end of the last note, lanes over the whole chain, *Fall* and *Doit* of the last one, the
/// intonation offset per note as steps on the line of the core, the seed of the head; if the air supply of the lungs ends
/// within a note, the chain ends there. A link has no tone of its own — except on an instrument with layers that do not
/// follow the chain: these play per note (`TonePart::Own`). Since 36-8e with `bow` (`BowedClip`; `pattern` is then that of
/// the repeat) the slurs of the plan apply, and the tone carries string, stroke and way of bowing and ends where the next
/// note starts on its string.
[[nodiscard]] std::vector<ToneSpec> tonesInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                                 const InstrumentInfo& info, const std::vector<double>& harpEnds, int startBar,
                                                 std::uint32_t reason, const std::vector<int>& lungs, const std::vector<int>& slurs,
                                                 const LoopClip* clip = nullptr, const BowPlan* bow = nullptr);
/// XB1 a (S296): does an instrument take the expression within the tone (a layer with sustained excitation,
/// `InstrumentInfo:: switchesOverTime`, and no strings)? Then the tone carries it (`tonesInClip` with `clip`: the lane
/// of the pattern and the curve of the clip, read up to the end of the held note), and `plane` no longer puts a level
/// behind it.
[[nodiscard]] bool expressionInTone(const InstrumentInfo& info);
/// … and does this pattern have one (lane or curve) in any clip? Then its tones are named per occurrence.
[[nodiscard]] bool playsExpressionInTone(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info);
/// 34m-10f-3 (LV1 a): the lungs of a clip — per occurrence (index `round · notes + note`) −1 (sounds as planned), 0
/// (silent: no air supply) or the time in ms after which the supply is empty and the tone ends. Empty if the pattern
/// has no lungs switched on or the instrument does not breathe (`InstrumentInfo::flow`). The supply starts full with
/// the clip, drops per note with the flow (key, level of the note, expression factor of pattern and clip × breath line,
/// every 10 ms) and fills up before a note that the player breathes in before: at the breath marks since the onset of
/// the previous one by their amount (34m-10f-8, EA1 a: sum of the amounts × supply, at most full), without a mark
/// completely after a gap of at least `kBreathGapS`; between slurred notes he does not breathe (34m-10h-3). Notes that
/// overlap each draw on it separately (brass plays monophonically).
[[nodiscard]] std::vector<int> lungsInClip(const Loop& loop, const Pattern& pattern, const LoopClip& clip,
                                           const InstrumentInfo& info);
/// … the air supply in litres over time for the display (34m-10f-6): per occurrence the supply at the onset and at the
/// end of the tone; empty like `lungsInClip`.
struct LungsState
{
    double onsetMs = 0.0;  ///< from the start of the clip
    double endMs = 0.0;      ///< how long the tone sounds (0 = silent)
    double previous = 0.0;      ///< litres at the onset (after breathing in)
    double after = 0.0;     ///< litres at the end of the tone
    double durationMs = 0.0;     ///< 34m-10f-4: how long the tone would be without lungs (held, with breath marks)
    bool inhaled = false;  ///< 34m-10f-4: the supply filled up before this note (the first note: yes)
    /// 34m-10f-8 (EA1 a): the inhalation before this note as a ramp from `inhaleFromMs` to `inhaleToMs` (from the start
    /// of the clip) — at breath marks over their duration (not before the end of the previous note) up to the last
    /// mark; at a gap without a mark and without inhalation both at the onset (a jump)
    double inhaleFromMs = 0.0;
    double inhaleToMs = 0.0;
};
[[nodiscard]] std::vector<LungsState> lungsStatesInClip(const Loop& loop, const Pattern& pattern, const LoopClip& clip,
                                                          const InstrumentInfo& info);

/// 34m-10f-4 (AZ2 a, AZ3 a): what "Breathe from notes" yields for a pattern.
struct BreathPrefill
{
    std::vector<BreathMark> breath;  ///< all breath marks afterwards (the existing ones stay, with their amount), sanitized
    int atGaps = 0;            ///< added at gaps of at least the breath duration (they change no tone)
    int inPhrases = 0;            ///< added within phrases where the supply does not suffice
    int withoutRemedy = 0;          ///< notes that on their own need more air than the full supply holds
};
/// 34m-10f-4: sets breath marks from the notes of the pattern `pattern` (by name) in the loop, no effect if the
/// instrument does not breathe. (1) At every gap before a note that is at least `kDefaultBreathDurationS` long in
/// **every** occurrence (all clips, all repeats; before the first note also up to the end of the clip) — so the mark
/// changes no tone. (2) Then as long as the first occurrence in which the supply runs empty needs a mark (AZ3 a): after
/// the longest note once half the supply has been used up, the later one if equal; if there is none, before the note
/// that no longer has enough (AZ2 a). The mark is at the start of the following note and lasts
/// `kDefaultBreathDurationS`. Computed with *Lungs* on and the supply and scale of the pattern.
[[nodiscard]] BreathPrefill breathFromNotes(const Loop& loop, const QString& pattern, const InstrumentInfo& info);
/// 34m-10d-1 (SA1 a): the base of the seed of a clip from the id of its channel and its start — two channels with the same
/// pattern get different ones, the same clip gets the same one on every playback.
[[nodiscard]] std::uint32_t seedBase(int id, int startBar);
/// … the base of a clip in its channel: in the version of a clip that from the whole loop (`LoopClip::seedInLoop`).
[[nodiscard]] std::uint32_t seedBaseOf(const Channel& channel, const LoopClip& clip);
/// … the seed of a note: from the base, the repeat and the index of the note; never 0 (0 = without randomness).
[[nodiscard]] std::uint32_t seedInClip(std::uint32_t reason, int round, std::size_t note);
/// 34m-10f-5 (ST1 a, ST1-1 a): the fixed intonation offset of an occurrence in cents — normally distributed with standard
/// deviation `sdCent` from a sequence of its own at the same place as `seedInClip` (Box–Muller), rounded to 0.1 cents; 0
/// without spread. Two channels with the same pattern thus draw differently, the same clip the same on every playback.
[[nodiscard]] double intonationInClip(double sdCent, std::uint32_t reason, int round, std::size_t note);
/// The velocity level of a note on an instrument with or without a hammer (HK2 a) — this is how its tone is named, and
/// `velocityRemainder` compensates the rest as a level.
[[nodiscard]] int velocityLevelOfNote(const Note& note, bool hammer);
/// Put the Pitch and Vibrato lanes over a tone that starts with the note `note` of this occurrence and is held for
/// `tone.durationMs` — as in `toneInClip`; also for the tones of an instrument with strings (stage 28c-2a,
/// `tonesInChannel`).
void setLanes(ToneSpec& tone, const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                 int startBar = 0);
/// Put the expression over a tone of an instrument with strings (stage 28c-2b; SF6 a, SF7 a, SK12 a): the lane of the
/// pattern and the curve of the clip, each separately, in ms from the onset — which lies `offsetMs` behind the step of
/// the note (swing, strum). Read up to the end of the clip, also in the release tail; if the tone has an end (`endMs`,
/// set beforehand), up to there. Beyond the end of the clip the value there applies. A contour that is 1 everywhere is
/// dropped — the tone is then named as without it. An instrument without strings takes expression in the compute core
/// (stage 28c-1a).
void setExpression(ToneSpec& tone, const Loop& loop, const Pattern& pattern, const LoopClip& clip, int round, std::size_t note,
                   double offsetMs);

}  // namespace lumi::loop
