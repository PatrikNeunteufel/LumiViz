/**
 * @file Bow.hpp
 * @brief InstrumentModels, family 3 (bow and string): how the bow is led and a bowed note as it runs
 *        (Instrumente_IC_Konzept.md stage 36-7; BO6 a, BO10 a, BO17 a, BO18 a to BO22 a)
 *
 * - **Way of the strength** (BO18 a): the strength is v / β (bow speed over distance from the bridge as a fraction of the
 *   sounding length). Five strengths pp to ff lie evenly in dB between `softest` and the loudest of the key; each has its
 *   distance, its force and its acceleration, per string and key in `StringPath` — tuned (`InstrumentMeasure/BowTuning`):
 *   the force is 1.4 (pp) to 4 times (ff) the least Helmholtz force (BO22 a), ff is the greatest strength per key that
 *   holds and speaks in time (BO20 a). Between two strengths everything runs evenly in the logarithm.
 * - **Attack** (BO19 a): the bow rests on the string with its full force and accelerates evenly from rest.
 * - **Bow change** (BO21 a): the speed runs straight through zero with the acceleration of the attack, force and distance
 *   stay. The strokes of a note are equally long, none longer than `bowLength` (F-4 a).
 * - **End**: the force goes to zero within `liftTime`, the string rings on.
 * - **Level** (dB): what a strength sounds like is measured per strength (`StringPath::level`); a velocity level and the
 *   expression (40 · lg, XB1 a) become a strength through it, below pp the rest is a level at the output (BD3 a).
 * - **Fluctuation**: with a seed speed and force waver together and the pitch wavers, as measured on held notes without
 *   vibrato (36-2). Seed 0 computes none of it.
 * - **String**: the highest string that plays the note, or the one asked for. An open string has no finger that could
 *   shake: with vibrato or a moving pitch the note goes to the next lower string.
 * - **Slurred notes** (36-8b, F-4 a): a chain stays under one bow, with its bow changes only where the hair ends. *Legato*: the
 *   length jumps, the string sounds on. *Slide*: the finger glides evenly in cents and arrives at the start of the note. Place,
 *   force, speed and acceleration of the bow move to those of the new note within `slurTime` (a slide: at least while it
 *   glides). A chain is played on one string: the highest one that plays all its notes.
 *
 * - **Contact** (36-8c, BO30 a): *Tasto* and *Ponticello* are shares of the sounding length like the ordinary distances. On the
 *   recordings of six cellists sul tasto is 3.7 dB softer than ordinario at the same speed of the bow, just what the longer
 *   distance gives; so the strengths of *Tasto* lie `tastoSofter` below the ordinary ones, with a force of their own.
 *   *Ponticello* keeps the speed of the ordinary place and presses twice as hard (BO34 a); the string slips several times per period there, as wanted.
 * - **Mute**: a mass at the bridge (`BowedString::setMute`), on for the whole chain. Ways of the strength of their own.
 *
 * - **Spiccato** (36-8d, BO29 a): one stroke off the string, speed V sin(π t / T), force the part of
 *   cos(2π t / T) above a threshold, the speed `lag` ahead of it. V, force and lag are tuned per key at ff; softer the force
 *   sinks with the power `spiccatoForceFall` of the speed.
 * - **Tremolo** (BO31 a, BO48 a): the bow swings in a sine at `tremoloRate` strokes per second. Distance and force are those
 *   of the way (`tremoloForce` 1), and so is the mean speed over a stroke; the peak is π/2 times it. More force for the
 *   speed delays the slip and makes the tone flat.
 * - **Pizzicato**: the string let go from a pulled place. Computed is the opposite force from rest, which is the same motion
 *   without the pull before it; that force then fades far below the pitch.
 * - **Col legno**: the stick as a mass with a contact spring thrown at the string, until it leaves it. No friction.
 *
 * Friction, string and body run in one loop (`Bowing`); the body is that at the bridge point of the string.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Bridge.hpp"
#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/bow/SectionValues.hpp"
#include "InstrumentModels/bow/Strings.hpp"
#include "InstrumentModels/bow/ThermalFriction.hpp"
#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/common/Fluctuation.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::bow
{

/// pp, p, mf, f, ff.
inline constexpr int kStrengths = 5;
/// The switch lanes of the core, read at the start of a note: the contact (`BowContact`), the mute (1 = on; at the start of the
/// chain). Values of the same names hold without a lane.
inline constexpr std::string_view kLaneContact = "contact";
inline constexpr std::string_view kLaneMute = "mute";
/// The rate at which the core is tuned and the app computes it, Hz.
inline constexpr double kBowRate = 48000.0;

/// The tuned way of the strength on one string, over the key.
struct StringPath
{
    Curve loudest;                               ///< v / β at ff, m/s
    std::array<Curve, kStrengths> distance;      ///< β
    std::array<Curve, kStrengths> force;         ///< N
    std::array<Curve, kStrengths> acceleration;  ///< m/s²
    std::array<Curve, kStrengths - 1> level;     ///< pp to f against ff, dB

    [[nodiscard]] bool operator==(const StringPath&) const = default;
};

/// The spiccato of one string at ff, over the key.
struct SpiccatoPath
{
    Curve speed;  ///< m/s
    Curve force;  ///< N
    Curve lag;    ///< degrees of a full swing 2π t / T

    [[nodiscard]] bool operator==(const SpiccatoPath&) const = default;
};

/// Where the bow touches the string; the steps of the lane `contact`.
enum class BowContact : int
{
    Tasto = 0,
    Ordinary = 1,
    Ponticello = 2,
};

struct BowPerformance
{
    std::string name;
    int noteMin = 55;
    int noteMax = 105;
    std::vector<InstrumentString> strings;  ///< the lowest first
    Finger finger;
    FrictionValues friction;

    // the way of the strength, from which the tuner finds `path`
    double softest = 0.8;                                                                               ///< v / β at pp, m/s
    double loudest = 7.0;                                                                               ///< v / β at ff at most, m/s
    std::array<double, kStrengths> distance{1.0 / 7.5, 1.0 / 9.5, 1.0 / 12.5, 1.0 / 15.5, 1.0 / 19.5};  ///< β to start from
    std::array<double, kStrengths> forceOverLeast{1.4, 1.7, 2.0, 2.8, 4.0};                             ///< force over the least Helmholtz force (BO22 a)
    double forceOverLeastAtLimit = 1.4;                                                                 ///< the same at `forceLimit`
    double forceLimit = 3.0;                                                                            ///< N
    double speedLimit = 1.0;                                                                            ///< m/s
    double longestRamp = 0.65;                                                                          ///< from rest to full speed at most, s

    double bowLength = 0.65;  ///< hair used per stroke at most, m
    double liftTime = 0.03;   ///< s
    double slurTime = 0.03;   ///< slurred notes: the bow moves to its new place, s
    double slideTime = 0.025;  ///< a slide per semitone, s

    int contact = static_cast<int>(BowContact::Ordinary);  ///< without a lane
    double tasto = 0.183;        ///< distance from the bridge, β
    double tastoSofter = 3.7;    ///< the strengths of *Tasto* under the ordinary ones, dB
    double ponticello = 0.0245;  ///< β
    double ponticelloForce = 2.0;  ///< the force there over that of the ordinary place (BO34 a), above `forceLimit` as well
    int mute = 0;                ///< without a lane: 1 = the mute is on
    double muteMass = 0.0064;    ///< kg

    double spiccatoTime = 0.2;     ///< T, s
    double spiccatoContact = 0.6;  ///< share of T with the hair on the string
    double spiccatoPlace = 0.18;   ///< β
    double spiccatoSofter = 8.0;   ///< ff under an arco ff, dB
    double spiccatoForceFall = 0.75;  ///< softer: force with this power of the speed
    double tremoloRate = 12.5;     ///< strokes per s
    double tremoloForce = 1.0;     ///< over the force of the way, at most `forceLimit`
    double pluckPlace = 0.25;      ///< share of the open string
    double pluckForce = 6.0;       ///< at ff, N
    double pluckRelease = 0.0005;  ///< s
    double stickMass = 0.043;      ///< as the string feels it, kg
    double stickSpeed = 0.5;       ///< at ff, m/s
    double stickStiffness = 1e5;   ///< of the contact, N/m

    double vibratoRate = 5.5;       ///< Hz
    double fluctuationCent = 0.0;   ///< standard deviation of the pitch
    double fluctuationDb = 0.0;     ///< standard deviation of the level
    double fluctuationCorner = 0.6;  ///< Hz

    int bodyChecksum = 0;          ///< the body `path` was tuned with (`bodyChecksum` in `BowCore.hpp`), 0 = rigid bridge
    std::vector<StringPath> path;  ///< tuned, one per string
    std::vector<StringPath> pathTasto, pathMuted, pathTastoMuted;  ///< likewise; empty = not tuned yet

    std::vector<SpiccatoPath> spiccato;  ///< tuned at the ordinary place without the mute

    [[nodiscard]] const std::vector<StringPath>& pathFor(bool overTheFingerboard, bool muted) const
    {
        return overTheFingerboard ? (muted ? pathTastoMuted : pathTasto) : muted ? pathMuted : path;
    }
    double outputReference = 1.0;

    /// Since 36-9d: the players; one is the instrument alone. `BowRun` and the tuner know only one, the factory builds a
    /// `SectionCore` from two on.
    SectionValues section{.voices = 1};
};

/// Where the bow is and what it does.
struct BowPoint
{
    double distance = 0.1;      ///< β
    double speed = 0.2;         ///< m/s
    double force = 1.0;         ///< N
    double acceleration = 1.0;  ///< m/s²
};

/// The way of one key on one string, read once per note.
struct KeyPath
{
    double softest = 0.8, loudest = 7.0;
    std::array<double, kStrengths> distance{}, force{}, acceleration{}, level{};
    double place = 0.0;  ///< β at which the bow really is, whatever the way says (*Ponticello*); 0 = that of the way
    double press = 1.0;  ///< factor of the force there

    /// At the strength `strength` (0 = pp … 1 = ff).
    [[nodiscard]] BowPoint at(double strength) const;
    /// The strength that sounds `levelDb` (≤ 0) below ff, and the rest as a factor.
    [[nodiscard]] dynamics::AtLevel atLevel(double levelDb) const;
};
[[nodiscard]] KeyPath keyPath(const BowPerformance& performance, int string, int note, BowContact contact = BowContact::Ordinary, bool muted = false);

/// The string for a note: `asked` if it can play it, otherwise the highest one; with `shakes` no open string if another one
/// can play the note. −1 = none.
[[nodiscard]] int stringFor(const BowPerformance& performance, int note, int asked = -1, bool shakes = false);

/// The string for a chain: `asked` if it can play all notes, otherwise the highest one that can; with `shakes` none of them open
/// if possible. If no string plays them all, that of the first note.
[[nodiscard]] int stringFor(const BowPerformance& performance, const std::vector<int>& notes, int asked, bool shakes);

/// The body at the bridge point `key` for the loop.
[[nodiscard]] std::vector<BodyMode> bodyAt(const Bridge* bridge, int key);

/// Counts when the string starts to slip.
class SlipCounter
{
public:
    /// `full` is the full bow speed of the note; `relative` hair against string.
    [[nodiscard]] bool step(double relative, double bow, double full);

private:
    bool m_slides = false;
};

/// String, friction and body under a bow whose speed and force the caller sets tick by tick.
class Bowing
{
public:
    Bowing(const InstrumentString& string, const Finger& finger, const FrictionValues& friction, std::shared_ptr<const SteadyFriction> steady,
           double length, double distance, double rate, const std::vector<BodyMode>& body, double muteMass = 0.0);
    /// One tick; gives the force on the bridge, N.
    double step(double bow, double force);
    [[nodiscard]] double relative() const { return m_friction.relative(); }
    [[nodiscard]] BowedString& string() { return m_string; }

private:
    BowedString m_string;
    ThermalFriction m_friction;
};

/// The length at which the fundamental of the string is `hz`, m (at most the open string).
[[nodiscard]] double lengthFor(const InstrumentString& string, double hz);

/// A note slurred to the one before it.
struct BowLink
{
    Frames start = 0;  ///< from the start of the first note
    int note = 60;
    double hz = 261.63;
    bool glides = false;  ///< slide, otherwise legato
    KeyPath path;
    dynamics::AtLevel level;
    Lane strength, rest;  ///< as in `BowStroke`
};

/// A bowed note as the core plays it, or a chain of slurred ones.
struct BowStroke
{
    int note = 60;
    int string = 0;
    double hz = 261.63;
    Frames hold = 48000;
    double rate = kBowRate;
    KeyPath path;
    dynamics::AtLevel start;            ///< strength and rest at the start
    Lane strength, rest, pitch, vibrato;  ///< frames from the start of the note; empty = nothing runs
    double pitchCent = 0.0, vibratoCent = 0.0;
    std::optional<double> vibratoRate;  ///< Hz; without it that of the instrument
    double vibratoPhase = 0.0;          ///< at the start, radians
    std::uint32_t seed = 0;
    std::vector<BowLink> links;  ///< the slurred notes after the first
    double muteMass = 0.0;       ///< kg, 0 = open
    BowStyle style = BowStyle::Arco;
    double levelDb = 0.0;                                           ///< of a style other than arco and tremolo, against its ff
    double spiccatoSpeed = 0.3, spiccatoForce = 1.0, spiccatoLag = 80.0;  ///< at ff
    bool up = false;             ///< the first stroke is an up-bow: the same tone with the other sign
};
/// Notes of the chain that the string cannot play are left out: the one before sounds on.
[[nodiscard]] BowStroke strokeFrom(const BowPerformance& performance, const ToneJob& job);

/// The note, computed in pieces.
class BowRun
{
public:
    BowRun(const BowPerformance& performance, std::shared_ptr<const SteadyFriction> steady, const BowStroke& stroke, const std::vector<BodyMode>& body);
    BowRun(const BowRun&) = delete;  // the members of a chain point into the stroke
    BowRun& operator=(const BowRun&) = delete;
    /// The next force on the bridge, N (with the rest of the level, without the reference).
    [[nodiscard]] double next();
    /// The moments at which the string began to slip, s from the start of the note.
    [[nodiscard]] const std::vector<double>& slips() const { return m_slips; }
    /// The moments at which the bow turned, s.
    [[nodiscard]] const std::vector<double>& changes() const { return m_changes; }
    /// Before the first `next`: where the bow of an *Arco* note is going to turn, frames from the start of the note (36-8f).
    /// Fluctuation and braking move the turn a little.
    [[nodiscard]] std::vector<Frames> plannedTurns() const;

private:
    /// What the bow is to do at a moment, `place` its distance from the bridge in m.
    struct Aim
    {
        BowPoint point;
        double place = 0.0, rest = 1.0;
    };
    /// One note of the chain; the first one has `from` 0.
    struct Member
    {
        const KeyPath* path;
        const Lane *strength, *rest;
        dynamics::AtLevel level;
        double length;
        Frames from, arrival, settled;  ///< finger or bow begin to move, the finger is there, the bow is there
        bool glides;
    };
    void control();
    [[nodiscard]] double pressed(double force) const;
    [[nodiscard]] double bridgeAfterHit(double t);
    [[nodiscard]] Aim aimOf(const Member& member, Frames t) const;
    [[nodiscard]] Aim aimAt(Frames t) const;
    /// The way of the bow in the piece of the note that starts at `t`, m; the pieces are `wayStep` long.
    [[nodiscard]] double wayFrom(Frames t) const;
    [[nodiscard]] Frames wayStep() const;

    BowStroke m_stroke;
    InstrumentString m_values;
    double m_length;  ///< at the pitch of the note
    std::vector<Member> m_members;
    std::size_t m_member = 0;  ///< the one the finger has reached
    Bowing m_bowing;
    SlipCounter m_counter;
    std::vector<double> m_slips, m_changes;

    double m_dt, m_liftFrames, m_strokeLength = 1e9, m_vibratoRate;
    int m_changesLeft = 0;
    double m_cent, m_db, m_corner;
    std::optional<RandomSequence> m_random;
    std::optional<Fluctuation> m_fluctuation;

    Frames m_frame = 0;
    BowPoint m_point;
    double m_speed = 0.0, m_travel = 0.0, m_direction = 1.0;
    double m_force = 0.0, m_forceStep = 0.0, m_rest = 1.0, m_restStep = 0.0;
    double m_forceLimit, m_tremoloRate, m_tremoloForce;
    double m_contactTime = 0.0, m_contactShare = 0.0, m_forceFall = 1.0, m_loudness = 1.0;  ///< spiccato; the factor of the level
    double m_pluck = 0.0, m_release = 0.0;
    double m_stickMass = 0.0, m_stickStiffness = 0.0, m_stickSpeed = 0.0, m_stickWay = 0.0, m_stringWay = 0.0;
    bool m_touches = false;
    Frames m_strokesDone = 0;
    double m_target = 0.0, m_distance = 0.0, m_place = 0.0, m_cents = 0.0, m_phase = 0.0;
};

/// How long the string alone rings after the bow has left it until it is 60 dB down, s.
[[nodiscard]] double ringTime(const BowPerformance& performance, int string, int note);

/// The four instruments as performances, without the tuned way and the reference.
[[nodiscard]] BowPerformance defaultViolin();
[[nodiscard]] BowPerformance defaultViola();
[[nodiscard]] BowPerformance defaultCello();
[[nodiscard]] BowPerformance defaultBass();

}  // namespace lumi::core_models::bow
