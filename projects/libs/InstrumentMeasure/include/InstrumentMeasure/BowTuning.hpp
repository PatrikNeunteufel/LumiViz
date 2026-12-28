/**
 * @file BowTuning.hpp
 * @brief Measuring and tuning at the core `bowedString` (family 3): does the string move as Helmholtz described it, does the
 *        note speak in time, and the way of the strength per string and key
 *        (Instrumente_IC_Konzept.md stage 36-7; BO4 a, BO18 a to BO20 a)
 *
 * **Measuring** (`measureBowing`): the bow accelerates from rest to its speed and stays there, with the body at the bridge.
 * - `one`: the share of the second half in which the string slips once per period (gaps between slips within 12 %).
 * - `depth`: how much the envelope of the fundamental moves there, (max − min) / (max + min).
 * - `level`: the bridge force against that of an ideal Helmholtz motion, a sawtooth of height Z v / β, dB. A string that
 *   almost rests can count one slip per period; only the level tells it apart (S318).
 * - `tone`: from the onset (−30 dB) to 25 ms within 50 cents of the pitch, as measured on the recordings (BO4 a).
 *
 * **Tuner** (`bowTuner`): per string and key
 * - **ff** (BO20 a): the strengths v / β from the greatest downwards, about 1.3 dB apart; the first that holds and speaks and
 *   from which the way down to pp has no gap (otherwise the one with the smallest). pp to f divide what is left evenly in dB.
 * - **No gap** (S319): the core plays every strength between the five. Louder is never farther from the bridge, and the
 *   point halfway between two strengths has to hold and speak as well.
 * - **Distance and force** (BO18 a): from the distance of the way outwards until a force is found: the least force from which
 *   three steps of √2 hold, times `forceOverLeast` of the strength (towards 2 where that does not speak) — or `forceOverLeastAtLimit` where that passes the greatest force.
 * - **Acceleration** (BO19 a): of ten steps those that speak with 0.9, 1 and 1.1 of the force and with a start no longer than
 *   `longestRamp`; the middle of the widest run of them, near 150 ms if two are equally wide.
 * - **Level**: the loudness of the bridge force per strength against ff, rising with the strength.
 *
 * It needs the body at the bridge (`Tuner::tuneAtBridge`): the least force is set by what the body takes from the string.
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/bow/Bow.hpp"

#include <memory>
#include <string>
#include <vector>

namespace lumi::measure
{

/// BO4 a: a note must stand on its pitch after this time, s.
[[nodiscard]] double longestAttack(double hz);

/// The time from the onset until `force` (at `rate`) stands on the pitch `hz` for 25 ms, s; −1 = not within three times
/// `longestAttack`. The level of the held tone is taken from `heldFrom` on (s).
[[nodiscard]] double timeToPitch(const std::vector<double>& force, double rate, double hz, double heldFrom);

/// The share of `from` to `to` (s) in which the slips follow each other in one period of `hz`.
[[nodiscard]] double oneSlipPerPeriod(const std::vector<double>& slips, double hz, double from, double to);

struct BowingMeasurement
{
    double one = 0.0, depth = 1.0, level = -200.0, tone = -1.0;
    double lufs = -200.0;  ///< loudness of the bridge force in the second half

    [[nodiscard]] bool holds() const { return one > 0.9 && depth < 0.1 && level > -20.0; }
    [[nodiscard]] bool speaks(double hz) const { return one > 0.9 && level > -20.0 && tone >= 0.0 && tone <= longestAttack(hz); }
};

struct BowingTest
{
    int string = 0;
    int note = 60;
    core_models::bow::BowPoint point;
    double seconds = 1.0;
    bool attack = false;  ///< measure `tone`
    double muteMass = 0.0;  ///< kg
};
[[nodiscard]] BowingMeasurement measureBowing(const core_models::bow::BowPerformance& performance,
                                              const std::shared_ptr<const core_models::bow::SteadyFriction>& steady, const BowingTest& test,
                                              const std::vector<core_models::bow::BodyMode>& body);

/// Which way is tuned (36-8c). *Tasto* and the muted ways start at the greatest strength of the ordinary way of the same key,
/// *Tasto* `tastoSofter` below it, all at its one distance.
struct BowWay
{
    bool tasto = false, muted = false;
};

/// What the tuner found at a key of a string.
struct TunedKey
{
    int string = 0;
    int note = 60;
    double loudest = 0.0;                                                 ///< v / β at ff
    std::array<core_models::bow::BowPoint, core_models::bow::kStrengths> point;
    std::array<double, core_models::bow::kStrengths> level{};             ///< dB against ff
    std::array<bool, core_models::bow::kStrengths> holds{}, speaks{};
    std::array<bool, core_models::bow::kStrengths> joined{};              ///< the point halfway to the next louder strength speaks as well
};
/// One key. `bridge` as in the job of the core; nullptr = rigid.
[[nodiscard]] TunedKey tuneBowKey(const core_models::bow::BowPerformance& performance, const std::shared_ptr<const core_models::bow::SteadyFriction>& steady,
                                  int string, int note, const core_models::Bridge* bridge, BowWay way = {});
/// Every `step`-th key of every string and its highest one, on the pool.
[[nodiscard]] std::vector<TunedKey> tuneBowKeys(const core_models::bow::BowPerformance& performance, const core_models::Bridge* bridge, int step = 1, BowWay way = {});
/// The curves of the table from the keys.
[[nodiscard]] std::vector<core_models::bow::StringPath> pathsFrom(const std::vector<TunedKey>& keys, std::size_t strings);

/// A spiccato through the core (36-8d).
struct SpiccatoMeasurement
{
    double one = 0.0;      ///< share of the contact in which the slips follow each other in one period
    double slips = 0.0;    ///< per period of the contact
    double lufs = -200.0;  ///< loudness of the bridge force
};
struct SpiccatoPoint
{
    double speed = 0.3, force = 1.0, lag = 80.0;
};
[[nodiscard]] SpiccatoMeasurement measureSpiccato(const core_models::bow::BowPerformance& performance, const std::shared_ptr<const core_models::bow::SteadyFriction>& steady,
                                                  int string, int note, const SpiccatoPoint& point, double levelDb, const std::vector<core_models::bow::BodyMode>& body);

struct TunedSpiccato
{
    int string = 0;
    int note = 60;
    SpiccatoPoint point;
    double one = 0.0;    ///< at ff
    double soft = 0.0, softer = 0.0;  ///< at −8 and −16 dB
    double worst = 0.0;  ///< the least of ff, −8 and −16 dB
    double off = 0.0;    ///< loudness at ff against the wanted one, dB
};
/// BO29 a: per key the force over the speed and the lead of the speed that give the most periods with one slip at ff, 8 and 16 dB
/// below and with a sixth more and less force; force and speed together set the loudness `spiccatoSofter` below the arco ff.
[[nodiscard]] TunedSpiccato tuneSpiccatoKey(const core_models::bow::BowPerformance& performance, const std::shared_ptr<const core_models::bow::SteadyFriction>& steady,
                                            int string, int note, const core_models::Bridge* bridge);
[[nodiscard]] std::vector<TunedSpiccato> tuneSpiccatoKeys(const core_models::bow::BowPerformance& performance, const core_models::Bridge* bridge, int step = 1);
[[nodiscard]] std::vector<core_models::bow::SpiccatoPath> spiccatoFrom(const std::vector<TunedSpiccato>& keys, std::size_t strings);

/// The tuner of the core `bowedString` for `tuners()`.
[[nodiscard]] Tuner bowTuner();

}  // namespace lumi::measure
