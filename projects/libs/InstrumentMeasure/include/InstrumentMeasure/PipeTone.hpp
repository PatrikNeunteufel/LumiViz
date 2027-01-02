/**
 * @file PipeTone.hpp
 * @brief Measuring a held tone of a wind instrument with a tube (classes 8 and 9): pitch, register, loudness, partials, attack, release
 *
 * Out of `ReedPipeTuning` (37-7f), since 38-7e shared by `reedPipe` and `jetPipe`. All tones at `kPipeToneRate`, the end over its last 0.15 s.
 *
 * Without Qt.
 */
#pragma once

#include <array>
#include <cstddef>
#include <vector>

namespace lumi::measure
{

inline constexpr int kPipeToneRate = 48000;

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
    double leadMs = -1.0;         ///< from the start of the note to 30 dB below the held level: silence (FL45 a); −1 = not measured
};

/// The end of a tone that should sound at `keyHertz`; `hz` becomes what it sounds at (0 = no period). `within`: the same tone inside the tube (pressure
/// in the mouthpiece, flow in the mouth), whose fundamental tells the register. `periodic`: the least likeness of two periods, less where breath is heard.
[[nodiscard]] PipeTone pipeToneAtEnd(const std::vector<float>& tone, const std::vector<double>& within, double keyHertz, double& hz, double periodic = 0.9);
/// From 30 dB to 3 dB below the level at the end, which sounds at `hz` [ms]; −1 = not reached. `leadMs` becomes what passes before that.
[[nodiscard]] double pipeOnsetMs(const std::vector<float>& tone, double hz, double* leadMs = nullptr);
/// From the frame `held` until the sound stays 60 dB below its loudest 5 ms [s].
[[nodiscard]] double pipeReleaseS(const std::vector<float>& tone, std::size_t held);

/// Two bound notes (37-8a): how the second one arrives.
struct PipeSlur
{
    PipeTone second;            ///< its end; `onsetMs` stays −1
    double settledMs = -1.0;    ///< from the change until the pitch stays within 35 cents of its end
    double dipDb = 0.0;         ///< the least level around the change against the quieter of the two held notes
};
/// From a tone that changes from `firstHz` to `secondHz` after `seconds` and lasts as long again.
[[nodiscard]] PipeSlur pipeSlurOf(const std::vector<float>& tone, const std::vector<double>& within, double firstHz, double secondHz, double seconds,
                                  double periodic = 0.9);

}  // namespace lumi::measure
