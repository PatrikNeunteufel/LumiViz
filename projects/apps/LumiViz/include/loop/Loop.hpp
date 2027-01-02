/**
 * @file Loop.hpp
 * @brief Loop: the data model of a loop and the file `.lvloop`
 *        (docs/audio/Loop_Konzept.md §4)
 *
 * A loop is an **arrangement in bars** (decisions Patrik S108, L3 new
 * and L8 a): channels, in the channels clips. A clip plays a **pattern**
 * (the "base") and repeats it; several clips can play the same
 * pattern — whoever changes the pattern changes them all.
 *
 * A pattern carries everything its editor sets: for a drum kit the
 * tracks (the kit) and the steps per track. A track refers to a
 * sound: a name from the bundled kit (`kit:<Name>`) or a
 * sample file — nothing is embedded. For an instrument (stage 9,
 * decision I1 c) it is the instrument and the notes.
 *
 * Tempo and grid are in the loop and apply to everything in it (L2 b). The
 * file `.lvloop` is the whole arrangement. No Qt widget, no
 * audio engine: a pure model.
 */
#pragma once

#include "loop/EffectBlocks.hpp"
#include "loop/Info.hpp"  // InstrumentLookup (HT5 a); brings in StringSets.hpp
#include "loop/Tempo.hpp"
#include "loop/WavePattern.hpp"
#include "loop/TimeLane.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace lumi::loop
{

/// The version of the file `.lvloop` the program writes (history in `Loop.cpp`); tests check against it, never
/// against a number. 28 since S326 (37-8e: tongue, sound and trill of a reed instrument at the note, RO24 a, RO25 a);
/// 27 since S322 (36-9d: the lead of a wave pattern, BO38 a); 26 since S321 (36-8e: way of bowing and stroke at the note, BO26 a, BO27 a); 25 since S304 (31g, RG2 a: the upper manual at the note); 23 since S284 (34m-10f-8: breath marks
/// with an amount, EA1 a); 22 since S281 (34m-10f-2: the breath marks `breaths` at the pattern, AZ1 a); 21 since S280
/// (34m-10e: the lines of the core `lines` at the pattern, AT3-1 a); 20 since S266 (SPT-3: the tempo lane `tempo`, TP1
/// a, TP1-1 a).
inline constexpr int kLoopFormatVersion = 28;
inline constexpr double kBpmMin = 20.0;
inline constexpr double kBpmMax = 400.0;
inline constexpr int kGridMax = 16;  ///< the maximum number of beats per bar and steps per beat
/// A pattern is at least this long (decision Patrik B1 a, S124: one bar for
/// trying things out; until S124 it was 4).
inline constexpr int kBarsMin = 1;
/// The length a new pattern starts with — and a new clip (specified by Patrik S108,
/// confirmed with B1 a).
inline constexpr int kBarsNew = 4;
inline constexpr int kBarsMax = 64;   ///< the maximum number of bars per pattern
/// The distance of a pattern's swing from the loop's swing (stage 15a, decision Patrik
/// RS1-1 a): −1 … 1 like `Loop::swing` (0 … 1), in the program in percentage points.
inline constexpr double kSwingOffsetMax = 1.0;

/// The prefix of a sound from the bundled kit: `kit:kick`.
[[nodiscard]] bool isKitSound(const QString& sound);
/// The prefix of a bundled sample: `lib:voice_female_ah` — the file
/// `asset/loop/samples/voice_female_ah.wav` (decision 1 a, Patrik S123).
[[nodiscard]] bool isLibrarySound(const QString& sound);
/// Bundled and read-only: a sound of the kit or a
/// bundled sample. A file refers to it by name, never by path.
[[nodiscard]] bool isBundledSound(const QString& sound);

/// A path as a file of the loop carries it: relative to `baseFolder`
/// if the file is below it, otherwise absolute (as in the `.lvcomp`).
[[nodiscard]] QString pathForFile(const QString& file, const QString& baseFolder);
/// The way back: a relative entry is resolved from `baseFolder`.
[[nodiscard]] QString pathFromFile(const QString& entry, const QString& baseFolder);
/// The prefix of an own sample from the user folder: `user:table_knock`
/// (Sample.hpp, decision S1 a).
[[nodiscard]] bool isOwnSound(const QString& sound);

/// How long the tone of a track that plays an instrument is held: the
/// default and the limits, in milliseconds (decision K2 a, Patrik S115).
inline constexpr int kTrackDurationMs = 250;
inline constexpr int kTrackDurationMinMs = 1;
inline constexpr int kTrackDurationMaxMs = 30000;

/// A fixed value of a track of the core (stage 34h-5, TM2 a): the articulation with which a drum track or a
/// kit role plays its instrument — `stroke` 4 (cross-stick), `roll` 1, `snaresOff` 1 (InstrumentModels/drum/
/// DrumCore.hpp). Set at the start of every beat; a core reads only the tracks it knows, a layer without a
/// core none. Values per step come with 31g.
struct CoreLaneValue
{
    QString name;
    double value = 0.0;

    [[nodiscard]] bool operator==(const CoreLaneValue&) const = default;
};
/// Ordered by name, every name once (the last one applies), names of letters only — that way the name of the tone can
/// carry them.
[[nodiscard]] std::vector<CoreLaneValue> sanitizeCoreLanes(std::vector<CoreLaneValue> values);
/// In the file (`.lvloop`, `.lvkit`): `coreTracks` as an object name → number, always written where an instrument plays.
[[nodiscard]] QJsonObject coreLanesToJson(const std::vector<CoreLaneValue>& values);
[[nodiscard]] std::vector<CoreLaneValue> coreLanesFromJson(const QJsonObject& object);

/// A track of a drum kit: a sound with volume and pan.
/// Since version 4 (stage 11c, decision K1 a) it has three kinds of sound: one
/// from the kit, an own sample — or an instrument that plays a tone at every
/// beat, always the same note, always the same length.
struct Track
{
    QString name;
    /// `kit:<Name>`, `user:<name>` (an own sample) or the path of a
    /// sample file (absolute); empty = no sound. Does not count as long as
    /// `instrument` is set — but stays there.
    QString sound;
    double loudness = 1.0;   ///< 0…1
    double pan = 0.0;    ///< -1 (left) … 1 (right)
    bool muted = false;
    /// The instrument the track plays — referred to as in a pattern: a
    /// bundled one by name, an own one as `user:<name>`, a file
    /// by path. Empty = the track plays `sound`.
    QString instrument;
    int height = 60;                ///< Note: the pitch of every beat (MIDI number, 0…127)
    int durationMs = kTrackDurationMs;    ///< Length: how long the tone is held, after that it fades out
    /// The role in the kit (`loop/DrumKit.hpp`, decisions K1 a, K5 a, Patrik S123):
    /// "kick", "tom 2", "perc 1" … Empty = none yet; a kit change then guesses it.
    /// In the file the optional field `role` (no new version).
    QString role;
    /// Since version 18 (stage 34h-5, TM2 a): the fixed values of the core's tracks with which the instrument plays
    /// every beat (`sanitizeCoreLanes`); empty = none. In the file `coreTracks`, always written next to `instrument`.
    std::vector<CoreLaneValue> coreTracks;

    Track() = default;
    /// A track with a sound — the way it was fully described up to version 3.
    Track(QString trackName, QString trackSound, double volume = 1.0, double panorama = 0.0, bool isMuted = false)
        : name(std::move(trackName)), sound(std::move(trackSound)), loudness(volume), pan(panorama), muted(isMuted)
    {
    }

    /// What the compute core plays for this track: the sound — or the name
    /// of its instrument's tone (`toneSound`). Empty = nothing.
    [[nodiscard]] QString isPlaying() const;

    [[nodiscard]] bool operator==(const Track&) const = default;
};

/// The kind of a pattern — it determines its editor: a drum kit (tracks and
/// steps), an instrument (notes with pitch and length, stage 9) or an
/// audio file (wave, stage 15b, WV1 a).
enum class PatternKind : int
{
    Drumkit = 0,
    Instrument = 1,
    Wave = 2,
};

/// The maximum number of bars a pattern of this kind carries: a wave pattern
/// `kWaveBarsMax` (WV3 a), the others `kBarsMax`.
[[nodiscard]] constexpr int maxBars(PatternKind kind)
{
    return kind == PatternKind::Wave ? kWaveBarsMax : kBarsMax;
}

/// The pitches of a note, as MIDI numbers: A0 to C8, the key range of a piano (60 = C4, 69 = A4 at 440 Hz).
/// Up to stage 22 C1 to C7; extended in stage 23a (decision Patrik S-T1 a, S132) for the low B string of a
/// five-string bass (B0) and the high positions of a violin (up to A7).
inline constexpr int kPitchMin = 21;
inline constexpr int kPitchMax = 108;

/// A note of an instrument pattern: from a step on, so many steps long, at one pitch.
struct Note
{
    int step = 0;    ///< 0 = the first step of the pattern
    int length = 1;     ///< in steps, at least 1
    int height = 60;     ///< MIDI number, `kPitchMin` … `kPitchMax`
    double loudness = 1.0;  ///< 0…1 (greater than 0 — there is no note without volume)
    /// The string the note is played on (stage 23a, decision S-M2 a): the position in `StringSet::empty` of the
    /// instrument, 0 … `kStringsMax` − 1; −1 = none — then the program selects it by the rule of the pattern.
    /// The piano roll does not set it on its own, the tabs always do. Whether the note can be fretted on this string
    /// is only known to whoever knows the instrument.
    int stringIndex = -1;
    /// The articulations (stage 24a, S-W4 a): bits from `Articulation` (Articulation.hpp), 0 = none. They only take
    /// effect on an instrument with strings.
    int articulations = 0;
    /// The bend (stage 25a, S-L2 a): the curve of the bend above the fretted tone, empty = none. Only takes effect on
    /// an instrument with strings.
    /// With the default `{}`: that way clang reports no missing field for `Note{step, length, height}` (unlike
    /// `StringSet::strum`).
    std::vector<BendPoint> bend{};
    /// The voice (stage 31d-9, HD2 a, HD2-1 a): 0 = none, 1 … `kVoicesMax`; its name is stored in the pattern
    /// (`Pattern::voices`). Does not affect the sound — only display and editing (such as the hand on the grand piano).
    int voice = 0;
    /// Offset of the start in fractions of a step (31d-9, N1 a), 0 … < 1: the note starts at `step + startOffset`.
    /// 0 = on the grid.
    double startOffset = 0.0;
    /// Offset of the end in fractions of a step (N1 a), > −1 … 0: the note sounds for `length + endOffset` steps — so
    /// it can also be shorter than a step (a grace note).
    double endOffset = 0.0;
    /// The trill (37-8e, RO25 a): how far above the note, how fast, how long the note sounds before it; 0 semitones =
    /// none. Only takes effect on a reed instrument (`InstrumentInfo::reed`).
    core_models::Trill trill{};

    [[nodiscard]] bool operator==(const Note&) const = default;
};

/// The longest time the note itself sounds before its trill, s (37-8e, set by Claude).
inline constexpr double kTrillStartMaxS = 10.0;
/// Clamps a trill to its limits, the rate to hundredths, the start to whole ms; without semitones it is none.
void sanitizeTrill(core_models::Trill& trill);

/// The maximum number of voices in a pattern (HD2-1 a: the channels of MIDI).
inline constexpr int kVoicesMax = 16;
/// The maximum reach of an offset (N1 a): just below one step — the start stays in its step, the duration stays
/// greater than 0.
inline constexpr double kOffsetMax = 0.999;

/// Where the note starts, in steps from the start of the pattern, with fraction (N1 a).
[[nodiscard]] inline double noteStart(const Note& note)
{
    return note.step + note.startOffset;
}
/// How long the note sounds, in steps with fraction (N1 a); always greater than 0.
[[nodiscard]] inline double noteDuration(const Note& note)
{
    return note.length + note.endOffset;
}

/// Does a pattern name its instrument by the path of a user file (`.lvinst`) — instead of by the name of a
/// bundled one?
[[nodiscard]] bool isInstrumentFile(const QString& soundRef);
/// The instrument of a new pattern and of a pattern without a spec: `piano`.
[[nodiscard]] QString instrumentDefault();

/// The prefix of a computed tone among the sounds: `inst:piano:60:500` — instrument (name or path), pitch,
/// duration in milliseconds.
[[nodiscard]] bool isTone(const QString& sound);
/// The name of the sound for a tone of an instrument.
[[nodiscard]] QString toneSound(const QString& instrument, int height, int durationMs);
/// Split the name again. false = not a tone. A tone with string and end can be split here too — string and end are
/// dropped.
bool parseTone(const QString& sound, QString& instrument, int& height, int& durationMs);

/// A change of pitch within the tone of a chain of slurred notes (stage 25b, S-L1 a): from `ms` after the onset on
/// the fretted pitch `height` — as a jump (legato) or gliding (slide).
struct ToneChange
{
    int ms = 0;
    int height = 60;
    bool glides = false;  ///< Slide; otherwise legato (hammer-on or pull-off)
    // --- since stage 34m-10h-3 (BH1 a): in a chain of blown notes ---
    bool soft = false;            ///< *Soft tongue*
    std::optional<int> velocityLevel{};    ///< the velocity level of this note; empty = that of the tone (always on a
                                           ///< string)
    bool growl = false;            ///< *Growl* of this note
    // --- since 37-8e: likewise on a reed instrument
    bool flutter = false;  ///< *Flutter tongue*
    bool subtone = false;  ///< *Subtone*
    core_models::Trill trill{};

    [[nodiscard]] bool operator==(const ToneChange&) const = default;
};
/// A point of the bend of a tone (stage 25b, S-L2 a): `ms` after the onset, the bend in quarter tones above the
/// fretted pitch.
struct ToneBend
{
    int ms = 0;
    int quarter = 0;

    [[nodiscard]] bool operator==(const ToneBend&) const = default;
};

/// A point of a contour within the tone (stage 28c-1b): `ms` after the onset a value in cents — the pitch of the
/// Pitch lane or the depth of the Vibrato lane.
struct TonePoint
{
    int ms = 0;
    int cent = 0;

    [[nodiscard]] bool operator==(const TonePoint&) const = default;
};

/// A point of a level contour within the tone (stage 28c-2b, SK12 a): `ms` after the onset the strength of the
/// expression in thousandths (0 … 1000).
struct LevelPoint
{
    int ms = 0;
    int thousandths = 1000;

    [[nodiscard]] bool operator==(const LevelPoint&) const = default;
};

/// A point of a switch lane within the tone (stage 34m-8, BW5 a): `ms` after the onset its value.
struct SwitchPoint
{
    int ms = 0;
    double value = 0.0;

    [[nodiscard]] bool operator==(const SwitchPoint&) const = default;
};
/// A switch lane over the tone (BW5 a).
struct SwitchContour
{
    QString name;
    std::vector<SwitchPoint> points;

    [[nodiscard]] bool operator==(const SwitchContour&) const = default;
};

/// Which layers a tone computes (stage 25c, S-L12 a): in a chain of slurred notes the string (*Extended KS*,
/// *Waveguide*) runs as one tone over the chain, and with it every layer with *Follow string* (since 25c-4); the
/// others play per note (*Own note*). `layerFollowsString` (Instrument.hpp) tells which one follows.
enum class TonePart : int
{
    All = 0,
    Following = 1,  ///< only the layers that follow the string (`:p1`)
    Own = 2,    ///< only the layers with *Own note* (`:p2`)
};

/// A computed tone with everything that defines it (since stage 23b): for a string instrument also the string and
/// the end at which the next note on the same string damps it (decision S-M3 a).
struct ToneSpec
{
    QString instrument;
    int height = 60;
    int durationMs = 1;  ///< how long the tone is held
    int stringIndex = -1;   ///< −1 = none (not a string instrument, or not playable there)
    /// At the latest here, counted from the onset, the tone is silent — it fades out over the last milliseconds
    /// (`kDampOutMs`). 0 = no end, it decays as before.
    int endMs = 0;
    // --- since stage 24b (S-W2 a, S-W6 a, S-W7 a): what changes the sound of the stroke ---
    Direction direction = Direction::Down;  ///< Up: struck from the other side
    /// Only the bits that change the sound: `kPalmMute`, `kTapping`, since 34m-8 `kFall`, `kDoit`, `kGrowl`, since S304
    /// `kUpperManual`, since 36-8e the way of bowing (`kBowStyles`; the stroke is `direction`), since 37-8e
    /// `kReedArticulations` (in a chain *Staccato* belongs to the last note, the others to the first). *Let ring* is contained in
    /// duration and end, *Harmonic* in `partial`.
    int articulations = 0;
    /// A flageolet: the partial that sounds (2 … 6); 1 = none. The pitch is the sounding one; the fretted one is lower
    /// by this partial.
    int partial = 1;
    // --- since stage 25b (S-L1 a, S-L2 a): the contour of a chain and the bend ---
    /// The changes of pitch, sorted by `ms`; empty = a single pitch. The tone starts with `height`.
    std::vector<ToneChange> contour{};
    /// The bend, linear between the points, sorted by `ms` (two points at the same position: a jump); empty = none.
    std::vector<ToneBend> bend{};
    /// Since stage 25c (S-L12 a): which layers this tone computes.
    TonePart part = TonePart::All;
    // --- since stage 28c-1b (SF4 a, SK3 a, SK10 a): the lanes of the pattern over the tone ---
    /// The Pitch lane: cents above the note, linear between the points, after the last one the last value; two points at
    /// the same position: a jump (at the seam). Empty = none.
    std::vector<TonePoint> pitch{};
    /// The Vibrato lane: the depth in cents, likewise. Empty = the vibrato of the layer.
    std::vector<TonePoint> vibrato{};
    // --- since stage 28c-2b (SF6 a, SF7 a, SK12 a): expression on an instrument with strings ---
    /// The Expression lane of the pattern over the tone, up to the end of the clip (also in the release tail), linear
    /// between the points, after that the last one; two points at the same position: a jump (at the seam). Empty = 1.
    std::vector<LevelPoint> patternExpression{};
    /// The Expression curve of the clip over the tone, likewise. Empty = 1. Both are multiplied per sample, the level is
    /// the square (SK9 a).
    std::vector<LevelPoint> clipExpression{};
    // --- since stage 31a (HA3 a, HK2 a): the strike strength of a hammer string ---
    /// The step of the hammer velocity (`velocityLevel`, HammerString.hpp), ≤ 0; 0 = full strength — and every tone of an
    /// instrument without a hammer.
    int velocityLevel = 0;
    // --- since stage 34h-5 (TM2 a): the articulation of a core layer ---
    /// Fixed values of the lanes of the core at the start of the tone (ordered, `sanitizeCoreLanes`); empty = none.
    std::vector<CoreLaneValue> coreTracks{};
    // --- since stage 34m-8 (BW5 a): switch lanes over time for cores with sustained excitation ---
    /// Per switch lane (ordered by name) its steps over the tone: `ms` from the onset, at a change two points at the same
    /// position; the first point is the first of the lane within the tone (before it the default of the instrument
    /// applies). A lane is stored here or in `coreTracks`, never in both. Empty = none.
    std::vector<SwitchContour> switchContour{};
    // --- since stage 34m-10d-1 (SA1 a): the seed of a core that sounds different per occurrence ---
    /// From the id of the channel, start of the clip, repeat and index of the note (`seedInClip`); 0 = none (every
    /// instrument whose core computes no randomness with its values — `InstrumentInfo::randomPerOccurrence`).
    std::uint32_t seed = 0;
    /// Since 37-8e (RO25 a): the trill of the (first) note; that of a bound one is in its `ToneChange`.
    core_models::Trill trill{};
    /// Since 38-8 (FL38 a): where the tone starts in the loop, while the lane all tones share is on (`InstrumentInfo::sharedLane`); otherwise 0.
    int startMs = 0;

    [[nodiscard]] bool operator==(const ToneSpec&) const = default;
};
/// The name: like `toneSound`, for a string followed by `:s<stringIndex>`, then (since stage 24b) `:h<partial>` for a
/// flageolet, `:u` for Up, `:m` for palm mute, `:t` for tapping, (since stage 25b, S-L6 a) `:v<ms><l|g><height>,…` for a
/// contour (since 34m-10h-3 on blown notes also `w` for soft tongue, and after the pitch `a<velocityLevel>` and `g` for
/// growl, since 37-8e `f` for flutter tongue, `u` for subtone, `t<semitones>/<rate>/<ms>` for a trill) and `:b<ms>-<quarter>,…` for a bend, (since stage 28c-1b) `:q<ms>=<cent>,…` for the Pitch lane and
/// `:w<ms>=<cent>,…` for the Vibrato lane, (since stage 28c-2b) `:x<ms>=<thousandths>,…` for the Expression lane and
/// `:y<ms>=<thousandths>,…` for the curve of the clip, (since stage 25c) `:p1` only the string, `:p2` without the
/// string, (since stage 34h-5, TM2 a) `:k<name>=<value>,…` for fixed values of the lanes of the core, (since stage
/// 34m-8, BW5 a) `:z<name>@<ms>=<value>,…/<name>@…` for switch lanes over time, (since stage 34m-10d-1, SA1 a)
/// `:r<seed>` for a seed, (since stage 31a, HK2 a) `:a<velocityLevel>` for a velocity level below 0, finally `:e<ms>`
/// for an end; since 37-8e `:c` with `k` staccato, `s` slap, `f` flutter tongue, `u` subtone and
/// `:j<semitones>/<rate>/<ms>` for a trill; since 38-8 `:i<ms>` for the start in the loop — without any of these the same name as up to stage 22.
[[nodiscard]] QString toneSound(const ToneSpec& tone);
/// Split the name again. false = not a tone.
bool parseTone(const QString& sound, ToneSpec& tone);

/// Since version 22 (34m-10f-3, LV1 a): the air supply of a player in litres when nothing else is set (set by Claude,
/// S281, sketch AZ1-S a: vital capacity of trumpeters 5.3–5.7 l, a female trombonist exhales 3.5–3.8 l per tone —
/// report lippe-rohr/recherche/2026-12-17_S281 §3), and its limits.
inline constexpr double kLungsDefaultL = 4.0;
inline constexpr double kLungsMinL = 0.5;
inline constexpr double kLungsMaxL = 10.0;
/// Since 34m-10f-3: the minimum duration of a gap between two notes for the player to breathe in — the shortest
/// inhalation pause after Fuks 1998 (like `kDefaultBreathDurationS`). For anything shorter he only breathes at a
/// breath mark.
inline constexpr double kBreathGapS = 0.3;

/// Since version 22 (34m-10f-3, LV1 a): the lungs of an instrument pattern. Off (default): as before, bit for bit. On,
/// and the instrument breathes (`InstrumentInfo::flow`): the air supply drops with the flow per note, a breath mark or
/// a gap of at least `kBreathGapS` fills it completely (assumption by Claude, S281: no inhalation flow has been
/// measured on brass; tipping point the texts of Bouhuys), when empty the tone ends — the notes up to the next breath
/// stay silent (`lungsInClip`). In the file `lungs` (`on`, `capacity`), always written.
/// FS1-1 a (S281): the limits of the dynamic scale of a pattern (set by Claude).
inline constexpr double kDynamicsScaleMin = 0.1;
inline constexpr double kDynamicsScaleMax = 2.0;

struct Lungs
{
    bool on = false;
    double airSupplyL = kLungsDefaultL;
    /// FS1-1 a (S281): how the levels of the pattern relate to the played dynamics — 1 = they are the dynamics, 0.5 = they
    /// are compressed to half (the whole brass pieces, AR4 a, GL1 a); the flow reads the level divided by it
    /// (`core::FlowLaw`). In the file `dynamicScale` in `lungs`.
    double scaleFactor = 1.0;

    [[nodiscard]] bool operator==(const Lungs&) const = default;
};

/// A pattern, the "basis" of one or more clips. A **drum kit** carries the kit and one row per track, per step a volume
/// (0 = off). An **instrument** carries the name of its instrument, volume and pan and its notes; it plays several
/// tones at once.
struct Pattern
{
    QString name;
    PatternKind kind = PatternKind::Drumkit;
    int bars = kBarsNew;
    /// Swing offset (stage 15a, RS1-1 a): how much more (+) or less (−) the pattern swings than the loop,
    /// −`kSwingOffsetMax` … `kSwingOffsetMax`; 0 = like the loop. `swingOf` is what gets played. In the file `swingOffset`
    /// (since version 15, always written).
    double swingOffset = 0.0;

    // --- Drumkit ---
    std::vector<Track> lanes;
    /// The kit last applied to the pattern — its ref (`808`, `user:mein_trap`, a path); empty = none (decision K4 a, S123).
    /// In the file the optional field `kit` (no new version).
    QString kit;
    /// `rows[lane][step]`, 0…1; after `Loop::sanitize` one row per track with `bars * stepsPerBar()` steps.
    std::vector<std::vector<double>> rows;

    // --- Instrument ---
    /// The instrument (`loop/Instrument.hpp`): the name of a bundled one, such as `piano`, or the path of a user file
    /// `.lvinst` (absolute).
    QString instrument;
    double loudness = 1.0;   ///< 0…1
    double pan = 0.0;    ///< -1 (left) … 1 (right)
    bool muted = false;
    /// After `Loop::sanitize` sorted by start (step, then offset), then pitch; at most one per start and pitch, none
    /// extends beyond the end of the pattern.
    std::vector<Note> notes;
    /// The names of the voices (31d-9, HD2 a): `voices[0]` is voice 1 of a note, at most `kVoicesMax`; empty = none named.
    /// In the file `voices` (since version 14, always written; voice and offset of a note are in its line only if one of
    /// them is set — like string and bend).
    QStringList voices;
    /// String choice (stage 23a, decision S-M2c a): the rule for notes without a string of their own. A new pattern gets
    /// the default of its instrument (`StringSet::choice`). Only applies if the instrument has strings.
    StringChoice stringChoice = StringChoice::PerSound;
    /// Strum (stage 24a, S-W2 a, S-W3 a): offset of the strings and the pattern of the hand for all chords of this pattern.
    /// A new pattern gets the default of its instrument (`StringSet::strum`). Only applies if the instrument has strings.
    Strum strum;
    /// The chords that deviate from it (S-W4 a): at most one entry per step, sorted by step, only at steps where a note
    /// starts (`Loop::sanitize`). Whoever moves, copies or rotates notes takes the entry of their step along
    /// (Selection.hpp, Editing.hpp).
    std::vector<Stroke> strokes;
    /// The lanes over time (stage 28a, SF5 d): sustain, sostenuto, expression, vibrato, pitch and the switches of the sound
    /// articulations, in steps of this pattern (TimeLane.hpp). Empty = the defaults of the instrument. In the file `lanes`
    /// (since version 12, always written). A wave pattern only has expression and pitch here (stage 15b).
    TimeLanes timeLanes;
    /// Since version 22 (34m-10f-3, LV1 a): the lungs (`Lungs`, above).
    Lungs lungs;
    /// Since version 22 (34m-10f-5, ST1 a, ST1-1 a): *Spread* — two players of the same pattern intone differently. On, and
    /// the instrument spreads (`InstrumentInfo::spread`): per occurrence of a note a fixed offset from its seed on the line
    /// of the core (*lip* on brass), standard deviation according to the partial of the key (`toneInClip`). Off
    /// (default): as before, bit for bit. In the file `spread`, always written.
    bool spread = false;

    // --- Wave (stage 15b) ---
    /// File, excerpt, placement, gain, fades, tempo, method, autotune and origin (WavePattern.hpp); length `bars` and lanes
    /// `timeLanes` are above. For the other kinds the defaults. In the file since version 16 (`kind: "wave"`).
    WaveSpec wave;

    [[nodiscard]] bool operator==(const Pattern&) const = default;
};

/// The entry of a pattern at a step — or nullptr: the chord there follows the pattern.
[[nodiscard]] const Stroke* strokeAt(const Pattern& pattern, int step);
/// Set an entry (replaces the one at the same step); one that does not deviate removes it.
void setStroke(Pattern& pattern, const Stroke& stroke);
/// Bring the entries within their limits: sorted by step, one per step (the first stays), none that does not deviate,
/// none at a step without a starting note. After every change to the notes (also in `sanitize`).
void sanitizeStrokes(Pattern& pattern);
/// A pattern gets the defaults of its instrument: *String choice* and strum (S-M2c a, S-W2 a) — for a new pattern and
/// when the instrument changes.
void applyDefaults(Pattern& pattern, const StringSet& strings);
/// When the instrument changes (S-W13 a): per field (*String choice*, strum) the default of the new one — only where the
/// pattern still has that of the old one. An instrument without strings counts with the empty defaults (`StringSet{}`).
/// *Strokes* stay.
void switchDefaults(Pattern& pattern, const StringSet& old, const StringSet& fresh);

// --- Effects on the clip (stage 12, decisions Patrik S113: E2 b, F2 a) ---
// Every clip has its own effects with all settings, whether drum kit or instrument. Since stage 16a (decisions Patrik
// S117: K1 a, K3 a, K4 a) they are a **chain of effect blocks**: Filter, Distortion, Echo, Reverb, each any number of
// times, in any order, at most `kEffectBlocksMax`. Only the model lives here.

inline constexpr double kEchoFeedbackMax = 0.9;  ///< above this an echo would never die out
inline constexpr double kReverbSecMin = 0.2;
inline constexpr double kReverbSecMax = 8.0;
/// The cutoff of the filter on the clip, in hertz — it does not follow any pitch.
inline constexpr double kClipFilterHzMin = 40.0;
inline constexpr double kClipFilterHzMax = 18000.0;

/// The time of an echo as a note value — it follows the tempo of the loop.
enum class EchoTime : int
{
    Sixteenth = 0,
    Eighth = 1,
    DottedEighth = 2,
    Quarter = 3,
    Half = 4,
};

/// The length of a note value in beats (a quarter = 1).
[[nodiscard]] double echoBeats(EchoTime time);

/// Distortion: distorts the sum of the clip (Drive per layer in the instrument stays alongside and distorts per tone).
struct ClipDistortion
{
    bool on = false;
    double drive = 0.3;  ///< 0…1
    double tone = 0.5;    ///< 0 (dark) … 1 (bright)
    double mix = 1.0;    ///< 0…1, the share of the processed tone

    [[nodiscard]] bool operator==(const ClipDistortion&) const = default;
};

struct ClipEcho
{
    bool on = false;
    EchoTime time = EchoTime::DottedEighth;
    double feedback = 0.4;   ///< 0…`kEchoFeedbackMax`: what each repeat passes on to the next
    double damping = 0.3;  ///< 0…1: how fast the repeats get darker
    double mix = 0.35;       ///< 0…1

    [[nodiscard]] bool operator==(const ClipEcho&) const = default;
};

struct ClipHall
{
    bool on = false;
    double size = 0.5;    ///< 0…1, the size of the room
    double seconds = 1.8;   ///< the reverb tail, `kReverbSecMin` … `kReverbSecMax`
    double damping = 0.4;  ///< 0…1: how fast the highs disappear in the reverb tail
    double mix = 0.25;       ///< 0…1

    [[nodiscard]] bool operator==(const ClipHall&) const = default;
};

/// Filter: kind and resonance as on the layer of an instrument, but the cutoff in hertz and without filter envelope
/// (K3 a).
struct ClipFilter
{
    bool on = false;
    FilterKind kind = FilterKind::LowPass;
    double hz = 1000.0;     ///< `kClipFilterHzMin` … `kClipFilterHzMax`
    double resonance = 0.0;  ///< 0…1

    [[nodiscard]] bool operator==(const ClipFilter&) const = default;
};

/// The limits of the Sidechain effect block (stage 15l, ST1 a), set by Claude.
inline constexpr double kSidechainDepthMaxDb = 48.0;
inline constexpr double kSidechainAttackMinMs = 0.1;
inline constexpr double kSidechainAttackMaxMs = 100.0;
inline constexpr double kSidechainReleaseMinMs = 10.0;
inline constexpr double kSidechainReleaseMaxMs = 2000.0;

/// Sidechain (stage 15l, decisions Patrik WV5 a, ST1 a): the level of the clip drops when the named channel is loud —
/// the first effect block with a **control signal**. The channel is tapped after the effects of its clips, before fader
/// and switch (a channel that is switched off keeps controlling). The envelope of the control signal e (peak of both
/// sides, with attack and release, at most 1) lowers the clip by `depthDb` · e dB. Without a control signal (no channel,
/// channel missing, cycle — `controlChannel`) it leaves the tone as it is.
struct ClipSidechain
{
    bool on = false;
    int channel = 0;            ///< the id of the channel (`Channel::id`); 0 = none
    double depthDb = 12.0;    ///< 0 … `kSidechainDepthMaxDb`
    double attackMs = 5.0;    ///< `kSidechainAttackMinMs` … `kSidechainAttackMaxMs`
    double releaseMs = 150.0; ///< `kSidechainReleaseMinMs` … `kSidechainReleaseMaxMs`

    [[nodiscard]] bool operator==(const ClipSidechain&) const = default;
};

/// An effect block in the chain of a clip. Switched off (`an`) it stays in the chain and is skipped. The sequence of the
/// kinds is the fixed one of the calculation up to version 4 of the `.lvloop` — with the filter in front; Sidechain
/// (stage 15l) was added at the end.
using ClipEffectBlock = std::variant<ClipFilter, ClipDistortion, ClipEcho, ClipHall, ClipSidechain>;

struct ClipEffects
{
    /// The signal path, from front to back; empty = the clip sounds as it is. After `Loop::sanitize` at most
    /// `kEffectBlocksMax`.
    std::vector<ClipEffectBlock> series;

    [[nodiscard]] bool operator==(const ClipEffects&) const = default;
    /// Is one switched on? Then the clip shows the "fx" marker.
    [[nodiscard]] bool anyOn() const
    {
        return std::any_of(series.begin(), series.end(), [](const ClipEffectBlock& effectBlock) {
            return std::visit([](const auto& values) { return values.on; }, effectBlock);
        });
    }

    // --- the first effect block of a kind -------------------------------
    // Shortcuts for whoever builds or inspects a chain by hand (tests): the first effect block of a kind, in the old
    // sequence Distortion, Echo, Reverb. The window and the sound generator have worked with the whole chain since
    // stage 16.

    /// The first effect block of this kind; nullptr = none.
    template <class Kind>
    [[nodiscard]] const Kind* first() const
    {
        for (const ClipEffectBlock& effectBlock : series)
            if (const Kind* values = std::get_if<Kind>(&effectBlock)) return values;
        return nullptr;
    }
    /// Its values — or the default (switched off) if there is none.
    template <class Kind>
    [[nodiscard]] Kind value() const
    {
        const Kind* values = first<Kind>();
        return values != nullptr ? *values : Kind{};
    }
    /// The first effect block of this kind for changing; if it is missing, it is added with the default — before the first
    /// effect block of a kind that comes after it in the old sequence.
    template <class Kind>
    Kind& fetch()
    {
        for (ClipEffectBlock& effectBlock : series)
            if (Kind* values = std::get_if<Kind>(&effectBlock)) return *values;
        const std::size_t rank = ClipEffectBlock(Kind{}).index();
        const auto slot = std::find_if(series.begin(), series.end(),
                                        [rank](const ClipEffectBlock& effectBlock) { return effectBlock.index() > rank; });
        return std::get<Kind>(*series.insert(slot, ClipEffectBlock(Kind{})));
    }
};

struct PlannedTone;  // StringPlan.hpp

/// A clip in the channel: a pattern from a bar on, once or several times in a row. Its length is always a multiple of
/// the pattern length.
struct LoopClip
{
    QString pattern;          ///< Name of the pattern
    int startBar = 0;       ///< 0 = the first bar
    int repeats = 1;  ///< at least 1
    /// Belong to the clip, not to the pattern: two clips of the same basis can sound different.
    ClipEffects effects;
    /// The switch for the whole chain (decision Patrik E1 a, S124): off = the clip sounds dry, the chain stays as it is
    /// (the "fx" marker is dimmed). In the file `fxOn`, only when off.
    bool effectsOn = true;
    /// The Expression contour over the clip (stage 28a, SF5 d, SK8 a): 0 … 1, in bars from the start of the clip,
    /// multiplied by the lane of the pattern; empty = 1. Points beyond the end stay and are not audible. In the file
    /// `expression` (since version 12, always written).
    std::vector<LanePoint> expression;
    /// Freeze (stage 30f, decision FV2 a): the fingerprint (`clipFingerprint`, 40 hex characters) of the revision that was
    /// frozen at the last save; empty = not frozen. What plays is the waveform for the **current** fingerprint — if it
    /// differs from this one, the clip has changed since it was frozen. Is not part of the fingerprint. In the file
    /// `frozen` (since version 13, always written).
    QString frozen;
    /// FZ8 a (S259): only in the version of a clip (`clipVersion`, `fingerprintVersion`) — the tones of its strings
    /// `[repeat][note]`, as the string plan places them in the whole loop: with the ends at the seam of the pass
    /// and at the strokes of the other clips in the channel. `tonesInChannel` takes them instead of placing them anew
    /// in the clip alone — so the clip alone plays the same sounds as in the loop (hourglass, freeze, bounce). Empty =
    /// place anew. Never in a file.
    std::shared_ptr<const std::vector<std::vector<PlannedTone>>> stringsInLoop;
    /// 34m-10d-1 (SA1 a), like FZ8 a: only in the version of a clip — the base of the seed of its tones from the id of the
    /// channel and the start in the whole loop (`seedBase`). The version resets both (id 1, bar 0); with this base the clip
    /// alone sounds as in the loop (hourglass, freeze, bounce). Empty = from channel and clip. Never in a file.
    std::optional<std::uint32_t> seedInLoop;
    /// 31e-2 (MS1 a), like FZ8 a: only in the version of a clip — the windows of the sympathetic resonance that start
    /// with a tone of this clip in the whole loop, by name and start (samples at 6 kHz within the pass,
    /// `sympatheticResonanceInChannel`). The windows depend on the whole channel (the tones of the other clips, the seam of
    /// the pass); with this list the clip alone plays the same ones (hourglass, freeze, bounce). Empty = plan anew.
    /// Never in a file.
    std::shared_ptr<const std::vector<std::pair<QString, std::int64_t>>> sympatheticResonanceInLoop;
    /// Are its effects active right now — switch on and an effect block on?
    [[nodiscard]] bool effectsActive() const { return effectsOn && effects.anyOn(); }

    // With a constructor instead of as an aggregate: `{pattern, start, repeats}` is used in many places and should
    // stay valid without the effects.
    LoopClip() = default;
    LoopClip(QString patternName, int start, int howOften, ClipEffects clipEffects = {})
        : pattern(std::move(patternName)), startBar(start), repeats(howOften), effects(std::move(clipEffects))
    {
    }

    [[nodiscard]] bool operator==(const LoopClip&) const = default;
};

/// The limits of the fader per channel in dB (decision Patrik S139, LL3 a: like the gain in the Composer up to +24 dB).
/// At the lower limit the channel is silent (−∞).
inline constexpr double kChannelGainMinDb = -60.0;
inline constexpr double kChannelGainMaxDb = 24.0;

struct Channel
{
    QString name;
    bool on = true;
    /// After `Loop::sanitize` sorted by start and free of overlaps.
    std::vector<LoopClip> clips;
    /// The fader (stage 27e-1, LL3 a): `kChannelGainMinDb` … `kChannelGainMaxDb`, 0 = unchanged. It acts after the
    /// effects of the clips, as on a mixing console. In the file `gain` (since version 11, always written).
    double gainDb = 0.0;
    /// The id (stage 15l, decision Patrik ST2 a): unique in the loop, from 1; an effect block with a control signal
    /// names the channel by it — renaming and moving change nothing. 0 = none yet: `Loop::sanitize` assigns it. In the
    /// file `id` (since version 17, always).
    int id = 0;

    /// `gainDb` as a factor on the amplitude: 0 dB = exactly 1, at the lower limit 0.
    [[nodiscard]] double gainFactor() const;

    [[nodiscard]] bool operator==(const Channel&) const = default;
};

/// The tags of a loop — the same schema as for a song (requirement Patrik S109): if the loop is used as a clip in the
/// Composer, it counts as the running song, and player panel, text templates and karaoke read here what they read from
/// the file for an MP3. All fields are optional; without a title the file name applies.
struct LoopTags
{
    QString title;
    QString artist;
    QString album;
    QString year;
    QString genre;
    QString trackNumber;  ///< Track number
    /// Lyrics as stored in the tags of a file — they may themselves contain LRC time stamps.
    QString text;

    [[nodiscard]] bool operator==(const LoopTags&) const = default;
};

/// The clips that play their frozen waveform (stage 30f): per clip — channel (index) and start bar — the fingerprint of
/// the waveform. Whoever fills it has checked that the file for the current fingerprint exists; empty = everything live,
/// as up to stage 30e.
using Frozen = std::map<std::pair<int, int>, QString>;

/// The sound name of a frozen waveform (stage 30f): `frozen:<fingerprint>`.
[[nodiscard]] QString frozenSound(const QString& fingerprint);
/// The fingerprint from such a name; empty = not a frozen sound.
[[nodiscard]] QString fingerprintOfSound(const QString& sound);

struct Loop
{
    LoopTags tags;
    double bpm = 120.0;
    int beatsPerBar = 4;
    int stepsPerBeat = 4;
    /// 0…1: delays every second step of a beat, at 1 by half a step.
    double swing = 0.0;
    /// 0…1, the volume of the whole loop. The default leaves headroom: the lanes add up, nothing is limited (decision
    /// Patrik S108, L6 a). It acts after the effects of the clips, like a master fader (stage 30, WX5 a).
    double loudness = 0.5;
    /// The limiter at the output (stage 27e-3, decisions Patrik LL7 a, LL13 a): keeps the sum below 0 dB while the Loop
    /// panel plays the loop — in the Composer only the limiter of the composition applies. In the file `limiter`
    /// (version 11, always written); if it is missing, it is on.
    bool limiter = true;
    /// The tempo lane (SPT-3, TP1 a): points in steps of the arrangement; before the first one `bpm` applies. Empty = the
    /// fixed tempo `bpm`, bit for bit as up to version 19. In the file `tempo` (version 20, always written).
    std::vector<TempoPoint> tempo;

    std::vector<Pattern> pattern;
    std::vector<Channel> channels;

    [[nodiscard]] bool operator==(const Loop&) const = default;

    [[nodiscard]] int stepsPerBar() const { return beatsPerBar * stepsPerBeat; }
    /// The tempo map step <-> time from `bpm`, grid and tempo lane (SPT-3).
    [[nodiscard]] TempoMap timeline() const { return TempoMap(bpm, stepsPerBeat, tempo); }
    /// How many bars from `startBar` on take `seconds`, as a fraction (SPT-3): without a tempo lane exactly
    /// `seconds / (beatsPerBar * 60 / bpm)`; 0 for an invalid tempo.
    [[nodiscard]] double barsForSeconds(int startBar, double seconds) const;
    /// The seconds of the bars `startBar` to `startBar + bars` (SPT-3): without a tempo lane exactly
    /// `bars * (beatsPerBar * 60 / bpm)`.
    [[nodiscard]] double secondsOfBars(int startBar, double bars) const;
    /// The time within a clip that starts at bar `startBar` (SPT-3, TP1-5 a).
    [[nodiscard]] TimeInClip timeInClip(int startBar) const
    {
        return TimeInClip(timeline(), static_cast<double>(startBar) * stepsPerBar());
    }
    /// The first pattern with this name; nullptr = none.
    [[nodiscard]] const Pattern* findPattern(const QString& name) const;
    /// Length of a clip in bars: repeats times pattern length; 0 if its pattern does not exist.
    [[nodiscard]] int clipBars(const LoopClip& clip) const;
    /// Bars of a pass: the end of the last clip, whether its channel is on or not. Without clips one bar (silence).
    [[nodiscard]] int passBars() const;
    [[nodiscard]] int passSteps() const { return passBars() * stepsPerBar(); }
    /// Duration of a pass in milliseconds (computed without swing — the last step still ends at the end of the pass).
    [[nodiscard]] double passMs() const;
    /// The sounds of all tracks of all patterns, each once, in the order of their first occurrence; tracks without a
    /// sound do not count. In addition, per instrument pattern the tones of its notes (`toneSound`): one per pitch and
    /// duration — the duration depends on the tempo.
    /// With `strings` (stage 23b, decision S-A1 a): a pattern whose instrument has strings names its tones per
    /// occurrence in a clip, with string and end (`tonesInChannel`, StringPlan.hpp) — the same calculation as `plane`.
    /// Without `strings` as up to stage 22.
    /// With `frozen` (stage 30f): a frozen clip names its waveform (`frozenSound`, appended at the end in the order of the
    /// channels and clips) instead of its tones — a pattern that is only used in frozen clips names none. Without
    /// `frozen` as up to stage 30e.
    /// A wave pattern with a file (stage 15c, WV8 a) names its sound computed ahead (`waveSoundName`, WaveSound.hpp).
    [[nodiscard]] QStringList soundNames(const InstrumentLookup& strings = {}, const Frozen& frozen = {}) const;
    /// The duration of a note in milliseconds, rounded — as it appears in the name of its tone.
    [[nodiscard]] int noteMs(const Note& note) const;

    /// A position in the pass in milliseconds as a position in steps (linear, without swing — as the marker shows it).
    [[nodiscard]] double stepsFromMs(double ms) const;
    /// Where the pattern `pattern` is at the position `step` of the arrangement, in steps of the pattern (S127, decision
    /// Patrik W1 a): if the position lies in a clip of this pattern, the position within it (repeats taken into
    /// account). If several clips of this pattern lie there, the first of `positionsInPattern`. -1 = no clip of this
    /// pattern lies there.
    [[nodiscard]] double positionInPattern(double step, const QString& pattern) const;
    /// All positions in the pattern `pattern` at the position `step` — one per clip of this pattern that lies there in a
    /// channel that is switched on (S130, decision Patrik W8-2 a): first the one started most recently, then those started
    /// earlier (for the same start the upper channel first). If none lies in a channel that is switched on, the first
    /// in one that is switched off (one position). Empty = no clip of this pattern lies there.
    [[nodiscard]] std::vector<double> positionsInPattern(double step, const QString& pattern) const;

    /// Sanitize nonsense: values into their limits, per pattern one row per track in full length, name patterns without a
    /// name; sort clips by start, resolve overlaps in the same channel (the later clip starts where the earlier one ends),
    /// remove clips without a pattern. Anything noteworthy is then in `report`.
    void sanitize(QStringList* report = nullptr);
};

/// The swing `pattern` plays with (stage 15a, RS1-1 a): that of the loop plus the offset of the pattern, clamped to
/// 0 … 1. With offset 0 exactly `loop.swing`.
[[nodiscard]] double swingOf(const Loop& loop, const Pattern& pattern);

// --- Control signal (stage 15l, decisions Patrik WV5 a, ST2 a) ---

/// The id of the channel that `effectBlock` names as its control signal; 0 = none (also every effect block without a
/// control signal).
[[nodiscard]] int controlId(const ClipEffectBlock& effectBlock);
/// The next free id: above every id of a channel and every id named by an effect block (otherwise a new channel would
/// silently attach to the reference to a deleted one).
[[nodiscard]] int freeId(const Loop& loop);
/// The index of the channel with this id; -1 = none (also for id 0).
[[nodiscard]] int channelWithId(const Loop& loop, int id);
/// The channel whose control signal `effectBlock` gets in a clip of the channel `channel`: its index. -1 = none — the
/// effect block names none, the id is missing in the loop, or it would be a **cycle**: the named channel is `channel`
/// itself or depends (also via others) on a control signal from `channel`. For the cycle every effect block counts,
/// whether on or off — so it does not flip with a switch.
[[nodiscard]] int controlChannel(const Loop& loop, int channel, const ClipEffectBlock& effectBlock);
/// Is the effect block switched on?
[[nodiscard]] bool effectBlockOn(const ClipEffectBlock& effectBlock);
/// The channels whose control signal `clip` in the channel `channel` needs, also indirectly (the named channels need one
/// themselves), ascending by index: per effective effect block (effects of the clip are active, effect block on, no
/// cycle). Empty = none.
[[nodiscard]] std::vector<int> controlSources(const Loop& loop, int channel, const LoopClip& clip);

/// The loop as JSON. Paths of sample files are stored relative to `baseFolder` if they lie below it — otherwise absolute.
[[nodiscard]] QJsonObject asJson(const Loop& loop, const QString& baseFolder = {});
/// Reads a loop and sanitizes it. false = not a loop (wrong format or a version before 2); `loop` then stays as it was. If
/// a sample file is missing, `report` says so.
bool fromJson(const QJsonObject& root, Loop& loop, const QString& baseFolder = {},
             QStringList* report = nullptr);

bool saveLoop(const Loop& loop, const QString& filePath);
bool loadLoop(const QString& filePath, Loop& loop, QStringList* report = nullptr);
/// JSON as text, the way a `.lvloop` writes it: indented, number series on one line (also for files that carry a loop —
/// stage 33, `Exchange.hpp`).
[[nodiscard]] QByteArray loopFileText(const QJsonObject& root);

}  // namespace lumi::loop
