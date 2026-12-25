/**
 * @file Pluck.hpp
 * @brief InstrumentModels, core `pluckedString` (family 2, plucked string) algorithm version 2: the performance of an
 *        instrument and the note in the string loop (Instrumente_IC_Konzept.md GZ1-1 a, GZ5 a, GZ6 a, GZ10 a, GZ13 a,
 *        KQ30 a, ZK1 a, ZK2 a, ZB1 a, ZU1 a, ZW1 a, ZD1 a, ZD1-1 a, ZD2 a, ZN1 a; derivation
 *        `docs/modellierung/gezupfte-saite/ 2026-11-18_S205_herleitung.md`; cut sequence 34k-7d-4 (c))
 *
 * Since 34k-7d-4 algorithm version 2 replaces the version from IC (ZB1 a). A `PluckPerformance` holds what the table of
 * the core holds:
 *
 * - **Strings** (GZ1-1 a): harp and harpsichord per key as curves (length, tension, mass per length, bending stiffness,
 *   losses; monofilament with diameter and density, otherwise after Valette) — a sample point at every key, the curves
 *   hit the strings of the defaults (`pluck/Strings`) exactly; guitar, lute and oud a string set (`StringSet`: scale
 *   length, frets, courses with open string, octave and length factor). A set with courses takes precedence over the
 *   curves.
 * - **Pluck**: the place per key (m from the bridge; ZW1 a on guitar, lute, oud 16 cm fixed), the displacement (guitar
 *   4 mm, lute and oud 4 mm transferred — LI3 a, confirmed in S242 after report 40 —, harp 4 mm) or for the harpsichord
 *   the force per key at release (KQ30 a, GZ13 a), the level per dB of velocity level
 *   (displacement or force · 10^(level · velocity level / 20): guitar, lute, oud, harp 1 after GZ6 a, ZD1 a, ZD2 a;
 *   harpsichord 1/18 — pp 1 dB below ff, GZ10 a), the tilt per velocity level k (GZ6 a: guitar 0.16, lute and oud
 *   transferred, ZD2 a; harp 0, ZD1-1 a; harpsichord 0), angle, finger width and the velocity at release (harp 2 m/s,
 *   in the same ratio as the displacement, ZD1 a).
 * - **End of the note** (ZN1 a): a damper at the nut, by 60 dB in `dampS`.
 * - **Sympathetic resonance** (34k-7d-5, GZ3 a, GZ8 a): which unplayed strings resonate on the body per note — none
 *   (harpsichord), the other strings of the set open (guitar, lute, oud), or the strings whose sounding tone under the
 *   pedal diagram is 0, 5 or 7 semitones modulo 12 from the note (harp; PD2 a, replaces the step from GZ8 a —
 *   in C major the same ones on the white keys except F and B). They keep ringing freely after the end of the note (NF1 a).
 * - **Pedals** (34k-7d-6; PD1 a, PD3 a, PD4 a; harp only): a fixed diagram. It determines which string plays the note
 *   (if two give the tone: ♮ before ♯ before ♭; if it is not playable, the string of the key with its own pedal, KQ22
 *   a), and tunes the sympathetic ones. One entry of the round-trip filter table per string and position; the bridge
 *   point of a string in a position that is not the string of the key is that of its white key (the same eyelet).
 * - **Key impulse** (34k-7d-6; GZ10 a, KQ30 a, KQ75 a; harpsichord only): a force impulse normal to the soundboard at
 *   the bridge point of the key, Gaussian 0.4 ms around the release, 3.8 mN s at ff on every key, 10 dB less per
 *   velocity level ff, mf, pp (10/9 dB per dB). Without a body in the job it is dropped: there is no soundboard for it
 *   to hit.
 * - **Buff stop** (34k-7d-6; GZ11 a; harpsichord only, off): a damper at the nut, 40 N s/m at a distance of 0.5 mm on
 *   every key.
 * - **Round-trip filter** (ZK1 a): the table `loopFilterTable`, tuned (`pluck/RoundTripTable`).
 * - **Reference** of the output.
 *
 * The note in the loop (`pluckNote`): the string(s) of the key or of the course (string and fret from `ChainNote`,
 * ZK2 a; if not given, the highest string whose open key is not above the note — as on the test bench), the round-trip
 * filter from the table (per key the term tuned to the fundamental; per string `filterAn` at the placement, a course
 * detuned in unison shifted by −12 lb(factor) frets), the pluck and the key impulse according to the velocity level,
 * the damper from the end of the note on.
 *
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/pluck/Pedals.hpp"
#include "InstrumentModels/pluck/Strings.hpp"
#include "InstrumentModels/pluck/Loop.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace lumi::core_models::pluck
{

/// The pre-roll of the note in the loop: whatever lies before the release (pre-ringing of the finger-width low-pass and
/// of the band limit) falls in here; the tone sets in this much later (2 ms).
inline constexpr double kPreRoll = 0.002;

/// LS3-2-2 a: the upper limit of the value *body modes up to* — set to this, the sympathetic strings couple to all modes.
inline constexpr double kSympatheticAllHz = 20000.0;

/// Which unplayed strings resonate per note (GZ3 a, GZ8 a).
enum class SympatheticResonance
{
    None,                  ///< harpsichord (dampers)
    OpenStrings,            ///< the other strings of the set, open (guitar, lute, oud)
    OctavesFifthsFourths,  ///< harp: the sounding tone 0, 5 or 7 semitones modulo 12 from the note (PD2 a)
    Register,               ///< harpsichord with registers: the strings of the key whose jacks it raises without
                            ///< plucking (GZ8 a, RG2 a)
};

/// The performance of an instrument (see header).
struct PluckPerformance
{
    std::string name;
    int noteMin = 40;
    int noteMax = 84;
    // --- strings per key (harp, harpsichord); a sample point at every key ---
    Curve length, tension, mass, bendingStiffness, lossBending, lossInner, lossAir, diameter, density;
    // --- or a string set (guitar, lute, oud) ---
    StringSet stringSet;
    // --- pluck ---
    Curve pluckPoint;                 ///< m from the bridge, per key
    bool forceGiven = false;     ///< harpsichord: the force at release instead of the displacement
    double displacement = 0.004;     ///< m at velocity level 0
    Curve force;                   ///< N at velocity level 0, per key (only with `forceGiven`)
    double levelPerVelocityLevel = 1.0;     ///< dB of the displacement or force per dB of velocity level
    double tiltPerVelocityLevel = 0.0;   ///< k, dB per octave around 1 kHz per dB of velocity level
    double angleDegrees = 30.0;
    double width = 0.0075;        ///< m
    double tempo = 0.0;            ///< m/s at release at velocity level 0
    double dampS = 0.08;       ///< end of the note: by 60 dB in this many s (ZN1 a)
    // --- left hand (34k-8c, ZG3 b; only with a string set) ---
    double glideMsPerSemitone = 20.0;  ///< *Slide time* (S-L10 a)
    double slideLossDb = 2.0;     ///< 34k-8d-4: the loss per slide, dB (ZG8 a: fitted to electric guitars, S136; GW1 a)
    double vibratoHz = 5.5;          ///< the rate of the Vibrato lane (SK10 a)
    double vibratoOnsetMs = 0.0;   ///< its depth grows linearly up to here
    // --- articulations (34k-8d; only with a string set) ---
    double palmMute = 0.6;           ///< *Mute*: ρ as a whole = Mute² (ZG7 a; the default of the strings layer)
    double palmMuteFrom = 0.020;      ///< the contact position of the hand, m from the bridge (ZG7 a, transferred from
                                      ///< electric guitars)
    double palmMuteTo = 0.060;
    /// flageolet: with a string set and since GS-5-4 (GS13 a) on the harp (`hasPedals`; heel of the hand or knuckle, values
    /// transferred)
    double flageoletPressure = 0.3;    ///< *Touch*: the finger at the node, ρ = R / z₀ (ZG5 a; S134 on electric guitars)
    double flageoletFingertipWidth = 0.010;  ///< width of the fingertip, m: low-pass of the images (ZG5 a (3), assumption)
    /// String action (ZG9 a): per open string (key) the height above the fret plane at the placement `stringActionAt`
    /// (semitones from the nut), at the nut `stringActionNut`; in between and up to the bridge a straight line in the
    /// length
    Curve stringAction;
    double stringActionNut = 0.00041;
    double stringActionAt = 12.0;
    /// *Legato level*: the finger at the hammer-on, m/s (ZG11 a, LI4 a: fitted on the core at the bridge force for
    /// measurement case S136 — median +3.36 dB against the measured +3.3; until S238 5.3 m/s, fitted at the smoothed
    /// listening point, where the velocity had hardly any effect)
    double legatoTempo = 2.6;
    double tappingTempo = 2.6;       ///< *Tap level*: the finger when tapping, m/s (ZG8 a, ZG11 a, LI4 a)
    double pullOffDepth = 0.0017;    ///< pull-off: the displacement at the old fret, m (ZG8 a, fitted to measurement
                                     ///< case S136)
    double pullOffAngle = 60.0;     ///< pull-off: against the normal of the top plate, degrees (ZG8 a, assumption)
    /// 34k-8d-5 (ZG6 a, UD1 a): *Up level* — Up plucks softer than Down by this many dB, like a softer velocity level
    /// (displacement, release velocity, tilt); −40 … 0, default 0. Up always mirrors the angle.
    double toLevelDb = 0.0;
    // --- sympathetic resonance ---
    SympatheticResonance sympatheticResonance = SympatheticResonance::None;
    /// LS3-2 a, LS3-2-1 a, LS3-2-2 a (S254): the sympathetic strings couple only to the modes of the body up to here, Hz
    /// (core value *Sympathetic strings: body modes up to*); per instrument the smallest of 2, 3, 4 kHz that at all
    /// measured keys holds distance ≤ −40 dB, loudness ≤ 0.02 LU, tail ≤ 0.1 dB against all modes (measurement case
    /// `InstrumentModels LS3 measurement case`) and by measurement saves at least 20 % of the loop (LS3-2-3 a:
    /// only the harp, 2 kHz); 20 000 = all (the bodies have modes up to 5 kHz)
    double sympatheticToHz = kSympatheticAllHz;
    // --- pedals (PD1 a) ---
    bool hasPedals = false;              ///< the harp
    Pedals pedals{0, 0, 0, 0, 0, 0, 0};  ///< the diagram C D E F G A B
    // --- key impulse (GZ10 a) ---
    double impulseMomentum = 0.0;            ///< N s at velocity level 0 (0 = none)
    double impulseWidth = 0.0004;         ///< s, standard deviation of the Gaussian
    double impulsePerVelocityLevel = 10.0 / 9.0;    ///< dB per dB of velocity level
    // --- buff stop (GZ11 a) ---
    bool buffStop = false;
    double feltResistance = 40.0;        ///< N s/m
    double feltDistance = 0.0005;         ///< m from the nut
    // --- registers of the harpsichord (S304; GZ12 a, RG1 a, RG2 a, RG3 a) ---
    bool hasRegisters = false;            ///< second 8' and 4' on the same key, two manuals
    Curve fourLength, fourTension, fourMass, fourBendingStiffness, fourLossBending, fourDiameter, fourDensity;  ///< the strings of the 4'
    Curve fourPluckPoint;                   ///< m from the 4' bridge
    double fourForceDb = -6.4;           ///< the force of the 4' relative to that of the 8' of the same key (RG3 a)
    double frontOffset = 0.029;          ///< m: the front 8' plucks this much further from the nut (two rows of jacks,
                                         ///< assumption)
    double frontCent = -2.0;              ///< the front 8' against the back one, cents (assumption)
    int eightBack = 1, eightFront = 0, fourFoot = 0;  ///< which registers are on without a lane
    int coupler = 1;                      ///< the upper manual coupled to the lower one (RG2 a: on by itself)
    std::vector<RoundTripEntry> fourRoundTrip;  ///< the table of the 4' (tuned)
    // --- round-trip filter (tuned) ---
    std::vector<RoundTripEntry> roundTrip;
    double outputReference = 1.0;

    /// per string of the set (guitar, lute, oud) instead of per key
    [[nodiscard]] bool perString() const { return !stringSet.courses.empty(); }
};

/// The string of a key from the curves (harp, harpsichord); `std::nullopt` outside the key range or without a length.
[[nodiscard]] std::optional<KeyString> keyStringFrom(const PluckPerformance& performance, int key);

/// A string of the harp in one position: its white key and the pedal (−1 ♭, 0 ♮, +1 ♯).
struct HarpString
{
    int naturalNote = 60;
    int pedal = 0;

    [[nodiscard]] int key() const { return naturalNote + pedal; }
    [[nodiscard]] bool operator==(const HarpString&) const = default;
};

/// Is the string in this position the string of its key (KQ22 a: ♮; ♯ on a black key; the lowest string in ♭)?
/// Then the table carries it as a key.
[[nodiscard]] bool isStringOfKey(const PluckPerformance& performance, const HarpString& stringIndex);
/// The string of the key (KQ22 a).
[[nodiscard]] HarpString harpStringOfKey(const PluckPerformance& performance, int key);
/// The string that plays the note under the diagram (PD3 a).
[[nodiscard]] HarpString playedHarpString(const PluckPerformance& performance, int note);
/// The same under a diagram other than that of the table (GS-5-2, GS12 a: the diagram of the job).
[[nodiscard]] HarpString playedHarpString(const PluckPerformance& performance, int note, const Pedals& diagram);
/// GS-5-2 (GS12 a): the diagram of a job — the lanes `pedalC` … `pedalB` at frame 0 (rounded, −1 … 1), where they are
/// missing the position from the table. Without pedals (`hasPedals` false) always that of the table.
[[nodiscard]] Pedals diagramFrom(const PluckPerformance& performance, const ToneJob& job);
/// The values of the string in its position: the string of the key from the curves, otherwise from the curves of its
/// white key, the length and the pluck point times 2^(−pedal / 12) (PD4 a), the bridge point of the white key.
[[nodiscard]] std::optional<KeyString> keyStringFrom(const PluckPerformance& performance, const HarpString& stringIndex);
/// The strings and positions that are not the string of their key (PD4 a: 58 on the harp), from the lowest string on.
[[nodiscard]] std::vector<HarpString> pedalPositions(const PluckPerformance& performance);

/// The curves of the strings per key from a function of the string (this is how the defaults build their curves,
/// evidence level and origin as given); keys without a string get no sample point.
void setStringsPerKey(PluckPerformance& performance, const std::function<std::optional<KeyString>(int)>& stringIndex, EvidenceLevel evidenceLevel,
                        const std::string& origin);

/// What a note needs, apart from the bridge.
struct PluckNote
{
    std::vector<LoopString> strings;
    PluckSpec pluck;
    double impulseMomentum = 0.0;  ///< the key impulse at this velocity level, N s
    int bridgeKey = -1;   ///< the bridge point of the string(s) in the body
    std::string errorText;   ///< empty = good; otherwise why the note stays silent
};

/// The note `note` at velocity level `velocityLevel` (dB): string and fret from the note (−1 = not given), held for
/// `hold` frames, then damped (see header). The level may lie between whole dB (34k-8d-5: Up with *Up level*); with
/// integers as before.
[[nodiscard]] PluckNote pluckNote(const PluckPerformance& performance, int note, int stringIndex, double velocityLevel, long long hold, double rate);
/// The same on the harp under the diagram `diagram` instead of that of the table (GS-5-2).
[[nodiscard]] PluckNote pluckNote(const PluckPerformance& performance, int note, int stringIndex, double velocityLevel, long long hold, double rate,
                                const Pedals& diagram);

/// 34k-8c (ZG3 b): the path of the hand for a chain — the first note of the job and the slurred ones after it (up to
/// the first one with a new onset; each on the string of the first one or not given), the lanes `bend` (cents) and
/// `vibrato` (depth in cents) with *Slide time* and the vibrato of the performance; time from the start of the first
/// note, at the rate of the job. `members` says how many notes the chain has. `std::nullopt` if nothing moves (one
/// note, no lanes with points) or the performance has no string set; `errorText` if a slurred note lies on another string.
struct ChainPath
{
    HandPath path;
    std::size_t members = 1;
};
[[nodiscard]] std::optional<ChainPath> chainPath(const PluckPerformance& performance, const ToneJob& job, std::string& errorText);
/// How many notes the chain at the start of the job has (the first one and the slurred ones after it).
[[nodiscard]] std::size_t chainMembers(const ToneJob& job);

/// 34k-8c: gives the plucked strings of the note (`note.strings`, the course of the note on guitar, lute, oud) their
/// `PlacementRun` on the path, the filter at the start of the path and the damper of the note end at the placement the
/// path reaches at the end `hold`. False with `note.errorText` if a string has no valid run.
bool setPlacementRun(const PluckPerformance& performance, PluckNote& note, int key, int stringIndex, const HandPath& path, long long hold, double rate);

/// 34k-8d (ZG7 a): the points of the hand for *Palm mute* on one string — the contact `palmMuteFrom` … `palmMuteTo` in
/// three equal parts, one point in the middle of each, rounded to whole loop ticks with c₀ = √(T / m) (at least 1),
/// each with one third of ρ = Mute²; if two fall on the same tick, they act together.
[[nodiscard]] std::vector<RingPoint> palmMutePoints(const PluckPerformance& performance, const roundtrip::StringValues& stringIndex);

/// 34k-8d-3 (ZG8 a, ZG9 a): the height of the string above the fret `fret` (semitones from the nut) of an open string
/// `openNote`, fretted at `from` (0 = open): open, a straight line from the nut (`stringActionNut`) through the height
/// at `stringActionAt` to the bridge; fretted, the straight line from the fret plane at fret `from` to the same height
/// at the bridge (test bench S234 `height`). m; 0 without a string set or string action.
[[nodiscard]] double heightAboveFret(const PluckPerformance& performance, int openNote, double fret, double from);

/// A sympathetic string: without pluck and without damper (NF1 a), at its bridge point.
struct FreeString
{
    LoopString stringIndex;  ///< `plucked` false, the core sets `point`
    int bridgeKey = -1;
};

/// The sympathetic strings for the note (see header), from the lowest on; a string without a matching table entry is
/// dropped. Without `withFilter` the round-trip filters stay empty (for the tail).
/// `capo`: on guitar, lute, oud the open strings sound this many frets higher (34k-7e; `capoFrom`).
[[nodiscard]] std::vector<FreeString> freeStrings(const PluckPerformance& performance, int note, int stringIndex, bool withFilter = true, int capo = 0);
/// The same on the harp under the diagram `diagram` instead of that of the table (GS-5-2).
[[nodiscard]] std::vector<FreeString> freeStrings(const PluckPerformance& performance, int note, int stringIndex, bool withFilter, int capo,
                                                  const Pedals& diagram);

/// The capo from the note: the fret counts from the capo (`ChainNote::fret`, ZK2 a), the placement from the nut — the
/// difference is the capo. 0 without a fret, without a string set or if it does not fit.
[[nodiscard]] int capoFrom(const PluckPerformance& performance, const ChainNote& note);

/// How long a freely vibrating string rings until −60 dB, s: its loss per round trip at the fundamental times the
/// magnitude of the reflection at the bridge (z₀ Y − 1) / (z₀ Y + 1) with the vertical admittance at its point; 0
/// without a fundamental.
[[nodiscard]] double freeToSilence(const FreeString& stringIndex, const Bridge& bridge, const Bridge::Point& point);

// --- several notes in one loop (BZ1 a; reference of the tests for linearity, GZ3 a) ---
/// A note of a clip.
struct ClipNote
{
    int note = 60;
    int stringIndex = -1;
    int velocityLevel = 0;
    long long start = 0;  ///< Frames
    long long end = 0;    ///< Frames
};

/// The job for the loop for a clip: each string once — the plucked ones (with the length of their note; two notes on
/// one string must have the same length) and the free strings of all notes, as far as they are not plucked — and per note
/// one entry in `plucks` per string of its course, in the order of the notes (`noteOfPluck`). Strings count as the same if
/// they are attached to the same bridge point (harp: the white key and its black key are then two). With `damp` ZN1 a
/// damps each plucked string after its last note, otherwise none. Without key impulse. `bridge` must outlive the job.
struct PluckClip
{
    LoopJob job;
    std::vector<int> keys;                ///< per bridge point
    std::vector<std::size_t> noteOfPluck;   ///< per entry in `job.plucks`
    std::string errorText;
};
[[nodiscard]] PluckClip buildPluckClip(const PluckPerformance& performance, const Bridge& bridge, const std::vector<ClipNote>& notes, bool damp);
/// The computed clip: the force per bridge point, `frames` values, without the reference of the output.
[[nodiscard]] LoopForce computePluckClip(const PluckClip& clip, std::size_t frames);

// --- registers of the harpsichord (S304) ---
/// The names of the switch lanes (RG1 a, RG2 a): the registers, the coupler and the buff stop.
inline constexpr std::string_view kRegisterNames[] = {"eightBack", "eightFront", "fourFoot", "coupler", "buffStop"};

/// Which registers, whether they are coupled and whether the buff stop is engaged.
struct RegisterState
{
    bool eightBack = true, eightFront = false, fourFoot = false, coupler = true, buffStop = false;

    [[nodiscard]] bool operator==(const RegisterState&) const = default;
};
/// The state for a job: the switch lanes at frame 0 (on from 0.5), where they are missing the values of the performance.
[[nodiscard]] RegisterState registersFrom(const PluckPerformance& performance, const ToneJob& job);

/// The 4' string of a key from the curves; `std::nullopt` without registers or outside the key range.
[[nodiscard]] std::optional<KeyString> fourFootFrom(const PluckPerformance& performance, int key);

/// A string of the key whose jack the note raises.
struct RegisterString
{
    LoopString stringIndex;  ///< with damper; the core sets `point`
    PluckSpec pluck;       ///< only with `plucked`
    int bridge = 0;          ///< 0 the 8' bridge, 1 the 4' bridge
    bool plucked = false;  ///< false: the register is off, the string resonates sympathetically (GZ8 a)
};
/// The strings for the note (RG2 a): the lower manual raises *8' back* and *4'*, with the coupler also *8' front*; the
/// upper one only *8' front*. `back` is the note of `pluckNote` (the back 8'). Empty with `errorText` if a plucked string
/// does not work.
[[nodiscard]] std::vector<RegisterString> registerStrings(const PluckPerformance& performance, const PluckNote& back, int key,
                                                        const RegisterState& registerState, Manual manual, std::string& errorText);

/// The defaults of the five instruments without tuned table and reference (`InstrumentTuneTool` sets those).
[[nodiscard]] PluckPerformance buildDefaultHarpsichord();
[[nodiscard]] PluckPerformance buildDefaultHarp();
[[nodiscard]] PluckPerformance buildDefaultGuitar();
/// GS-4-1 a (S261): the guitar with the sixth string in D (`guitar6DStringSet`), otherwise like `buildDefaultGuitar`
[[nodiscard]] PluckPerformance buildDefaultGuitar6D();
[[nodiscard]] PluckPerformance buildDefaultLute();
[[nodiscard]] PluckPerformance buildDefaultOud();

}  // namespace lumi::core_models::pluck
