/**
 * @file JetPipeTuning.hpp
 * @brief Measuring and tuning of the core `jetPipe` (class 9, air jet and tube; stage 38-7e)
 *
 * **Search** (flutes, whose player shapes the jet): per key eight numbers — pressure and opening of the lips at pp and ff, way of the jet, its aim at pp
 * and ff, air in the mouth — within the goals of the instrument (`JetPipeGoal`). A way costs what its tones at five strengths lack: register, pitch,
 * loudness on the line of the instrument, attack, partials of the recordings; and how far it lies beside those of the neighbouring keys. It begins
 * with random ways and goes on from the best ones of a key and its neighbours with ever smaller steps.
 *
 * In the last rounds every way also plays with breath and fluctuation half as large again, several seeds each: a way whose tone leaves the register then is
 * no way (38-6: the flute at pp). Keys that still fail look further on alone.
 *
 * Random numbers come from one fixed sequence, the jobs are independent of each other: the same result on any number of threads.
 *
 * **Organ pipes** are not searched: wind, mouth and aim follow the rule in the goals.
 *
 * **Then, on the finished way:** the correction of the pitch at pp, mf and ff, the strength per velocity level with the dynamic range and the release.
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/PipeTone.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/woodwind/JetPipe.hpp"

#include <cstdint>

namespace lumi::measure
{

/// Until every tone stands: soft ones grow for more than half a second [s].
inline constexpr double kJetSteadyS = 2.0;

/// How a tone is played for the measurement; `seconds` 0 = as long as the search takes, 0.6 s and more in the bass.
struct JetPlay
{
    double strength = 1.0, lip = 0.0;
    std::uint32_t seed = 0;
    double seconds = 0.0;
    double head = 0.0;  ///< semitones
};
/// Plays a key and measures it over its last 0.15 s.
[[nodiscard]] PipeTone measureJetTone(const core_models::woodwind::JetPipePerformance& p, const core_models::woodwind::FlutePipes& pipes, int key,
                                      const JetPlay& play);

/// Plays `key` and bound to it `next`, each for `play.seconds`; `tongued` = *Soft tongue*.
[[nodiscard]] PipeSlur measureJetSlur(const core_models::woodwind::JetPipePerformance& p, const core_models::woodwind::FlutePipes& pipes, int key, int next,
                                      const JetPlay& play, bool tongued = false);

/// Size and start of the search.
struct JetPipeSearch
{
    int first = 150;   ///< ways per key in the first round
    int rounds = 45;
    int perRound = 10;
    int strict = 20;   ///< the last ones, with seeds
    int repair = 12;   ///< rounds for the keys whose way is not safe with more seeds
    std::uint64_t seed = 1;
};
/// The curves of the jet; those of `p` take part in the search if they are there. The rest of `p` stays.
[[nodiscard]] core_models::woodwind::JetPipePerformance searchJetPipe(const core_models::woodwind::JetPipePerformance& p,
                                                                      const core_models::woodwind::FlutePipes& pipes, const JetPipeSearch& search = {});
/// The curves of the jet of a rank after the rule of the goals.
[[nodiscard]] core_models::woodwind::JetPipePerformance windOfRank(const core_models::woodwind::JetPipePerformance& p,
                                                                   const core_models::woodwind::FlutePipes& pipes);
/// Pitch, strength per level, dynamic range and release of the way that `p` has.
[[nodiscard]] core_models::woodwind::JetPipePerformance settleJetPipe(const core_models::woodwind::JetPipePerformance& p,
                                                                      const core_models::woodwind::FlutePipes& pipes);

/// The tuner of the core `jetPipe`: the jet only if one of its curves is asked for.
[[nodiscard]] Tuner jetPipeTuner();

}  // namespace lumi::measure
