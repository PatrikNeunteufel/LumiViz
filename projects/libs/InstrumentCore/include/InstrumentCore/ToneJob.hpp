/**
 * @file ToneJob.hpp
 * @brief InstrumentCore: what a core is to compute — note sequence, velocity level, lanes, rate, length
 *        (Instrumente_IC_Konzept.md IK2-3 a)
 *
 * A job carries one note, a chain (one tone over several notes) or the notes of a clip (IC T2 a). **Time is
 * in frames everywhere** (`Frames`, also the points of the lanes), counted from the start of the tone. The pitch comes
 * from outside (`hz`; the tuning stays in the app, `toneHz`). The strength is the velocity level in dB (≤ 0, like
 * `:a<velocityLevel>`, `Strike.hpp`); plus the expression as a lane 0 … 1. How a core turns this into its `strength` 0 … 1
 * is described in its adapter and in the adoption journal.
 *
 * `ChainNote` existed in IC four times, once per class (bow, brass, reed, air jet: `{abS, note, hz}` in seconds) —
 * here once, in frames (IK2-2 a).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Bridge.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models
{

/// Time in samples (IK2-3 a).
using Frames = std::int64_t;

/// Since 0.12.0 (34k-8b, GZ1-1 a): in which direction the string is struck — down (the low string of a chord
/// first, as the app counts `Direction::Ab`) or up.
enum class StrokeDirection : int
{
    Down = 0,
    Up = 1,
};

/// Since 0.13.0 (34k-8c, ZG3 b; replaces `bool glides`): how a note is slurred to the previous one.
enum class Slur : int
{
    New = 0,     ///< struck anew
    Legato = 1,  ///< slurred from the previous one, the hand jumps (hammer-on, pull-off)
    Slide = 2,   ///< slurred from the previous one, the hand glides
    /// Since 0.23.0 (34m-10h-2, BH1 a): slurred with a soft tongue stroke (*Soft tongue* on brass). Cores other than
    /// brass read it like legato
    Soft = 3,
};

/// Since 0.15.0 (34m-8, BW1 a): a gesture at the end of a blown note — the lip glides off (*Fall*) or up (*Doit*).
/// Cores other than `lipReed` and (since 0.35.0) `reedPipe` do not read it.
enum class EndGesture : int
{
    None = 0,
    Fall = 1,
    Doit = 2,
};

/// Since 0.35.0 (37-8b, RO25 a): a trill, a property of the note. Cores other than `reedPipe` do not read it.
struct Trill
{
    int semitones = 0;    ///< the upper note lies this much higher, 1 … `kTrillSemitonesMax`; 0 = none
    double rate = 5.0;    ///< both notes this many times per second, `kTrillRateMin` … `kTrillRateMax`
    double startS = 0.0;  ///< the note itself sounds this long before the upper one comes

    [[nodiscard]] bool operator==(const Trill&) const = default;
};
inline constexpr int kTrillSemitonesMax = 4;
inline constexpr double kTrillRateMin = 0.5;
inline constexpr double kTrillRateMax = 12.0;

/// S304 (RG2 a, F-5 a): on which manual a note is played. Cores with one manual do not read it.
enum class Manual : int
{
    Bottom = 0,
    Top = 1,
};

/// Since 0.28.0 (36-8b): how a bowed string is played. Cores other than `bowedString` do not read it.
enum class BowStyle : int
{
    Arco = 0,       ///< the hair stays on the string
    Spiccato = 1,   ///< a short stroke off the string
    Tremolo = 2,    ///< short strokes back and forth over the whole note
    ColLegno = 3,   ///< struck with the stick
    Pizzicato = 4,  ///< plucked with the finger
};

/// Since 0.12.0: the highest partial of a flageolet (`ChainNote::partial`; the app uses it as `kFlageoletPartialMax`).
inline constexpr int kFlageoletPartialMax = 6;

/// A note of a note sequence.
struct ChainNote
{
    Frames start = 0;     ///< from here on the note sounds (frames from the start of the tone)
    Frames end = 0;       ///< here it is released (> start)
    int note = 60;         ///< MIDI 0 … 127
    double hz = 261.6255653005986;
    /// Since 0.13.0 (ZG3 b): struck anew or slurred from the previous note (legato, slide); until 0.12.0 `bool glides`
    Slur slur = Slur::New;
    /// Since 0.7.0 (34k-7b, ZK2 a): the string of the string set on which the note sounds (0 … , the position in
    /// `StringSet::empty` of the app; a course is one string), and the fret on it (0 = open, counted from the capo).
    /// −1 = not specified — then the core chooses as before; cores without a string set read neither.
    int stringIndex = -1;
    int fret = -1;
    /// Since 0.12.0 (34k-8b, GZ1-1 a, ZG1 a): how the note is played on the string set. If not specified (down, nothing
    /// damped, plucked, partial 1), as before; cores without a string set do not read it.
    StrokeDirection direction = StrokeDirection::Down;
    bool damped = false;  ///< *Palm mute*: the heel of the hand lies on the string near the bridge
    bool tapped = false;    ///< *Tapping*: the finger strikes the string at the fret instead of plucking it
    /// *Harmonic*: the partial that sounds (2 … `kFlageoletPartialMax`; 1 = none). `note` and `hz` are the sounding
    /// pitch; the string is fretted lower by this partial (`fret` counts the fretted position).
    int partial = 1;
    /// Since 0.15.0 (34m-8, BW1 a, BW2 a): end gesture and growl of a blown note. If not specified (none, without
    /// growl), as before; a core with chains reads the end gesture on the note that ends the chain
    EndGesture endGesture = EndGesture::None;
    bool growl = false;
    /// Since 0.22.0 (34m-10h-1): the note's own velocity level in dB, `kVelocityLevelMin` … 0; if not specified, that
    /// of the job. Slurred notes of a chain carry different strengths; the core `lipReed` reads them per link. Cores whose
    /// chain is struck only once (`pluckedString`) do not read it
    std::optional<int> velocityLevel = std::nullopt;
    /// S304 (RG2 a): the manual of the note (the harpsichord); the lower one if not specified
    Manual manual = Manual::Bottom;
    /// Since 0.28.0 (36-8b): the way of playing a bowed string. Notes of a chain are under one bow and all *Arco*
    BowStyle bowStyle = BowStyle::Arco;
    Trill trill = {};  ///< since 0.35.0 (37-8b)
    /// Since 0.36.0 (37-8c, RO24 a): how a note of a reed instrument is tongued and coloured. Cores other than `reedPipe` do not read them.
    bool staccato = false;  ///< short, the tongue ends it; read on the note that ends the chain
    bool slap = false;      ///< *Slap*: the tongue pulls the reed off and lets it snap back; read on the first note
    bool flutter = false;   ///< *Flutter tongue*
    bool subtone = false;   ///< *Subtone*: soft and dark

    [[nodiscard]] bool operator==(const ChainNote&) const = default;
};

/// A point of a lane.
struct LanePoint
{
    Frames frame = 0;
    double value = 0.0;

    [[nodiscard]] bool operator==(const LanePoint&) const = default;
};

/// A lane over time: linear between the points, before them the first, after them the last value.
struct Lane
{
    std::string name;
    std::vector<LanePoint> points;

    [[nodiscard]] bool operator==(const Lane&) const = default;
};

/// The fixed names of the lanes (IK2-3 a); a core names further ones in its info (`motor`, `balg`, `register`,
/// `rotary` …).
namespace lane
{
inline constexpr std::string_view kExpression = "expression";  ///< 0 … 1
inline constexpr std::string_view kPitch = "pitch";            ///< Cent
inline constexpr std::string_view kVibrato = "vibrato";        ///< Cent
inline constexpr std::string_view kBend = "bend";              ///< cents above the fretted pitch (since 0.13.0, ZG3 b)
}  // namespace lane

/// The job for a core.
struct ToneJob
{
    double rate = 48000.0;
    /// the note sequence, ordered by `start`; one note for a core with the calculation span note
    std::vector<ChainNote> notes;
    /// the velocity level in dB, `kVelocityLevelMin` … 0
    int velocityLevel = 0;
    /// this many values the core computes (end of the last note plus tail, determined by the app)
    Frames frames = 0;
    std::vector<Lane> lanes;
    /// Since 0.7.0 (34k-7b, GZ7 a): the body at the bridge, for a core that computes it in its string loop
    /// (`CoreInfo::bridgeInJob`) or, since 0.27.0, reads its braking (`CoreType::stringLoadFrom`); the app loads it
    /// once per instrument and shares it across all jobs. `nullptr` = without a body (rigid bridge). Comparing jobs
    /// compares the pointer.
    std::shared_ptr<const Bridge> bridge;
    /// Since 0.33.0 (36-9c, BO39 a): the further bodies of a section whose players sit at different instruments
    /// (`BridgeForce::body`). Other cores do not read them.
    std::vector<std::shared_ptr<const Bridge>> otherBridges;
    /// Since 0.17.0 (34m-10d-1, SA1 a): the seed of the random processes of a core that sounds different per occurrence
    /// (`CoreType::randomPerOccurrenceFrom`). The app sets it per occurrence of the note (channel, clip, repeat, note);
    /// 0 = without randomness — the core then computes bit for bit as without its random values (tuner, reference,
    /// measurement).
    std::uint32_t seed = 0;
    /// Since 0.32.0 (36-9a, BO36 a): the vibrato of this player — its rate in Hz and the phase it starts with in radians
    /// (0 = at the pitch, rising). Without a rate that of the instrument. The width is the lane `kVibrato`. Of the cores
    /// only `bowedString` reads them; the voices of an ensemble differ in them.
    std::optional<double> vibratoRate = std::nullopt;
    double vibratoPhase = 0.0;

    /// Since 0.38.0 (38-8, FL38 a): when the first note starts in the piece, in s — what all tones of an instrument share runs on it (the tremulant of
    /// an organ). Other cores do not read it.
    double startS = 0.0;

    [[nodiscard]] bool operator==(const ToneJob&) const = default;
};

/// The lane with this name, or `nullptr`.
[[nodiscard]] const Lane* findLane(const ToneJob& job, std::string_view name);

/// The value of a lane at a frame (linear between the points, the boundary value at the ends); without points
/// `without`.
[[nodiscard]] double laneValue(const Lane& lane, Frames frame, double without);

/// A job for one note: `start` 0, `end` = `hold`, `frames` values.
[[nodiscard]] ToneJob singleNote(int note, double hz, int velocityLevel, Frames hold, Frames frames, double rate);

/// What is wrong with a job (empty = good): rate ≤ 0, velocity level outside, `frames` < 0, a note with
/// `end` ≤ `start` or outside 0 … 127, notes not ordered by `start`, lane points not ordered by
/// frame, a lane name twice; since 0.7.0 string or fret below −1, a fret without a string, and what `checkBridge` finds
/// at the bridge (preceded by "bridge: "); since 0.12.0 a partial outside 1 … `kFlageoletPartialMax` and a
/// direction other than down and up; since 0.13.0 an unknown slur and a slurred first note; since 0.22.0 a
/// velocity level of the note outside `kVelocityLevelMin` … 0; since 0.28.0 an unknown way of bowing and a slurred
/// note, or the one before it, that is not *Arco*.
[[nodiscard]] std::vector<std::string> checkJob(const ToneJob& job);

}  // namespace lumi::core_models
