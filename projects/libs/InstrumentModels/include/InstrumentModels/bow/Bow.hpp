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
 * - **Attack** (BO19 a): the bow lies on the string with its full force and accelerates evenly from rest.
 * - **Bow change** (BO21 a): the speed runs straight through zero with the acceleration of the attack, force and distance
 *   stay. The strokes of a note are equally long, none longer than `bowLength` (F-4 a).
 * - **End**: the force goes to zero within `liftTime`, the string rings on.
 * - **Level** (dB): what a strength sounds like is measured per strength (`StringPath::level`); a velocity level and the
 *   expression (40 · lg, XB1 a) become a strength through it, below pp the rest is a level at the output (BD3 a).
 * - **Fluctuation**: with a seed speed and force waver together and the pitch wavers, as measured on held notes without
 *   vibrato (36-2). Seed 0 computes none of it.
 * - **String**: the highest string that plays the note, or the one asked for. An open string has no finger that could
 *   shake: with vibrato or a moving pitch the note goes to the next lower string.
 *
 * Friction, string and body run in one loop (`Bowing`); the body is that at the bridge point of the string.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Bridge.hpp"
#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/bow/Strings.hpp"
#include "InstrumentModels/bow/ThermalFriction.hpp"
#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/common/Fluctuation.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace lumi::core_models::bow
{

/// pp, p, mf, f, ff.
inline constexpr int kStrengths = 5;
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

    double vibratoRate = 5.5;       ///< Hz
    double fluctuationCent = 0.0;   ///< standard deviation of the pitch
    double fluctuationDb = 0.0;     ///< standard deviation of the level
    double fluctuationCorner = 0.6;  ///< Hz

    int bodyChecksum = 0;          ///< the body `path` was tuned with (`bodyChecksum` in `BowCore.hpp`), 0 = rigid bridge
    std::vector<StringPath> path;  ///< tuned, one per string
    double outputReference = 1.0;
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

    /// At the strength `strength` (0 = pp … 1 = ff).
    [[nodiscard]] BowPoint at(double strength) const;
    /// The strength that sounds `levelDb` (≤ 0) below ff, and the rest as a factor.
    [[nodiscard]] dynamics::AtLevel atLevel(double levelDb) const;
};
[[nodiscard]] KeyPath keyPath(const BowPerformance& performance, int string, int note);

/// The string for a note: `asked` if it can play it, otherwise the highest one; with `shakes` no open string if another one
/// can play the note. −1 = none.
[[nodiscard]] int stringFor(const BowPerformance& performance, int note, int asked = -1, bool shakes = false);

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
           double length, double distance, double rate, const std::vector<BodyMode>& body);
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

/// A bowed note as the core plays it.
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
    std::uint32_t seed = 0;
};
[[nodiscard]] BowStroke strokeFrom(const BowPerformance& performance, const ToneJob& job);

/// The note, computed in pieces.
class BowRun
{
public:
    BowRun(const BowPerformance& performance, std::shared_ptr<const SteadyFriction> steady, const BowStroke& stroke, const std::vector<BodyMode>& body);
    /// The next force on the bridge, N (with the rest of the level, without the reference).
    [[nodiscard]] double next();
    /// The moments at which the string began to slip, s from the start of the note.
    [[nodiscard]] const std::vector<double>& slips() const { return m_slips; }
    /// The moments at which the bow turned, s.
    [[nodiscard]] const std::vector<double>& changes() const { return m_changes; }

private:
    void control();

    BowStroke m_stroke;
    InstrumentString m_values;
    double m_length;  ///< at the pitch of the note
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
    double m_target = 0.0, m_distance = 0.0, m_cents = 0.0, m_phase = 0.0;
};

/// How long the string alone rings after the bow has left it until it is 60 dB down, s.
[[nodiscard]] double ringTime(const BowPerformance& performance, int string, int note);

/// The four instruments as performances, without the tuned way and the reference.
[[nodiscard]] BowPerformance defaultViolin();
[[nodiscard]] BowPerformance defaultViola();
[[nodiscard]] BowPerformance defaultCello();
[[nodiscard]] BowPerformance defaultBass();

}  // namespace lumi::core_models::bow
