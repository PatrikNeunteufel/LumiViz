/**
 * @file ReedPipeTuning.hpp
 * @brief Measuring and tuning of the core `reedPipe` (class 8, reed and tube; stage 37-7f)
 *
 * **What is searched per key:** closing pressure, opening, resonance and damping of the reed at ff, the blowing pressure at pp and ff, and how
 * far the lip closes the opening and damps more towards pp (RO14 a; the stiffness stays, so the closing pressure falls with the opening).
 * A tone counts if it plays the register of its key: the period of the key within 120 cents, and in the mouthpiece the fundamental
 * at most 14 dB below the strongest partial (below that it is the rest of a decaying lower register).
 *
 * **What a way costs:** a tone outside its register; loudness against the line of the instrument (tilt, dynamics); the partials and their centroid
 * at pp, mf and ff against the recordings (`ReedPipeGoal`); the attack from mf on; sound between the partials (restless tones); a
 * pitch that the correction, linear between pp, mf and ff, cannot follow; and values that jump against the neighbouring keys. The thresholds of the class
 * are judged over the instrument, so what misses there weighs more in the next generation: a partial by its median over the register, the loudness
 * by its slope over the keys and the median of the dynamics.
 *
 * **Search:** a first generation spread over the ranges of the goal (and the curves that are already there), then normally distributed steps
 * around the best way of the key or of a neighbour in its register, narrower from one generation to the next. The last generations also
 * play the strengths in between, the soft attack, both ends of the line *lip* and the randomness of 37-7e, hold the tone for 1 s and already have
 * the correction of the pitch. Own random
 * sequence, the jobs independent of each other: the same result on any number of threads.
 *
 * **Then, on the finished way:** the correction of the pitch at pp, mf and ff, the strength per velocity level with the dynamic range
 * (`Dynamics.hpp`), the release and the air flow at pp, mf and ff (37-8d).
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/Dynamics.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/woodwind/ReedPipe.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace lumi::measure
{

/// The end of a held tone and its attack.
struct PipeTone
{
    bool inRegister = false;
    double cent = 0.0;            ///< against the key
    double loudnessDb = -200.0;   ///< K-weighted, of the sound outside [dB re 1 Pa² at 1 m]
    double centroid = 0.0;        ///< of the partials, weighted by their power
    std::array<double, 10> partialDb{};  ///< of the whole tone
    double betweenDb = 0.0;       ///< sound between the partials against the tone
    double onsetMs = -1.0;        ///< from 30 dB to 3 dB below the held level; −1 = not reached
};

/// How a tone is played for the measurement; everything else as in `ReedPipeStroke`.
struct PipePlay
{
    double strength = 1.0, lip = 0.0;
    bool soft = false;
    std::uint32_t seed = 0;
    double seconds = 1.0;
};
/// Plays a key and measures it over its last 0.15 s.
[[nodiscard]] PipeTone measurePipeTone(const core_models::woodwind::ReedPipePerformance& p, const core_models::woodwind::PipeSet& pipes, int key,
                                       const PipePlay& play);

/// The mean air through the slit of a held key in l/s, over half a second (37-8d); of `play` only strength, lip and seed count.
[[nodiscard]] double measureAirFlow(const core_models::woodwind::ReedPipePerformance& p, const core_models::woodwind::PipeSet& pipes, int key,
                                    const PipePlay& play, const core_models::woodwind::ReedPipeStroke::Colour& colour = {});

/// Two bound notes (37-8a): how the second one arrives.
struct PipeSlur
{
    PipeTone second;            ///< its end; `onsetMs` stays −1
    double settledMs = -1.0;    ///< from the change until the pitch stays within 35 cents of its end
    double dipDb = 0.0;         ///< the least level around the change against the quieter of the two held notes
};
/// Plays `key` and bound to it `next`, each for `play.seconds`; `tongued` = *Soft tongue*.
[[nodiscard]] PipeSlur measurePipeSlur(const core_models::woodwind::ReedPipePerformance& p, const core_models::woodwind::PipeSet& pipes, int key, int next,
                                       const PipePlay& play, bool tongued = false);

/// Size and start of the search.
struct ReedPipeSearch
{
    int first = 100;      ///< ways per key in the first generation
    int generations = 27;
    int perGeneration = 16;
    int strict = 8;       ///< the last ones, with every way of playing
    std::uint64_t seed = 1;
    int repair = 14;      ///< rounds for the keys whose way is not safe with more seeds
    std::vector<int> only{};  ///< search these keys; the others play as `p` has them and only set level and weights. Empty = all
};
/// The curves of pressure and lip; those of `p` take part in the search if they are there. The rest of `p` stays.
[[nodiscard]] core_models::woodwind::ReedPipePerformance searchReedPipe(const core_models::woodwind::ReedPipePerformance& p,
                                                                        const core_models::woodwind::PipeSet& pipes, const ReedPipeSearch& search = {});

/// Pitch, strength per level, dynamic range and release of the way that `p` has.
[[nodiscard]] core_models::woodwind::ReedPipePerformance settleReedPipe(const core_models::woodwind::ReedPipePerformance& p,
                                                                        const core_models::woodwind::PipeSet& pipes);

/// The tuner of the core `reedPipe`: the search only if one of its curves is asked for.
[[nodiscard]] Tuner reedPipeTuner();

}  // namespace lumi::measure
