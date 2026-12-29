/**
 * @file BridgeTone.hpp
 * @brief Loop: the tone of a core that computes the body at the bridge within its loop (`CoreInfo::bridgeInJob` — the
 *        plucked string; docs/audio/Instrumente_IC_Konzept.md GZ5 a, GZ7 a, NK1 a, RU1 a; 34k-7e)
 *
 * The core outputs one force per bridge point; each is convolved with the response of the body at its point and everything
 * is added together. It is computed in blocks: the tone ends as soon as the pressure after the end of the note is 60 dB
 * below the loudest such window over 0.4 s (both listening points together), at the latest at the limit. No Qt widget, no
 * audio engine.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "loop/Soundboard.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace lumi::loop
{

/// The end of the tone (NK1 a): this far below the loudest window, over this long.
inline constexpr double kBridgeToneDepthDb = 60.0;
inline constexpr double kBridgeToneWindowS = 0.4;
/// At the end the tone fades out for this long.
inline constexpr double kBridgeToneFadeS = 0.05;
/// The length of a block.
inline constexpr double kBridgeToneBlockS = 0.5;

/// A computed tone.
struct BridgeTone
{
    std::vector<float> stereo;  ///< interleaved, at `job.rate`, like `convolveWithSoundboard` (units of
                                ///< `kSoundPressureReference`)
    bool silent = false;         ///< ended by the pressure (otherwise at the limit)
    int points = 0;             ///< this many bridge points
    std::int64_t lead = 0;      ///< the tone begins this many frames before the time 0 of the job (`ToneCore::lead`)
};

/// Computes the note of the job (rate of the core; `notes.back().end` its end, `bridge` the body) with `noiseFloor`,
/// at most `maximum` frames. If the core cannot work in pieces (`beginAtBridge` empty), it computes in one go up to the
/// limit. `upToLimit` switches off the end by pressure (for tests).
[[nodiscard]] BridgeTone computeBridgeTone(const core_models::ToneCore& core, core_models::ToneJob job, const SoundboardInSound& noiseFloor, std::int64_t maximum,
                                    bool upToLimit = false);
/// The same for a section whose players sit at several bodies (36-9c, BO39 a): `BridgeForce::body` counts them in this order.
/// Sets `bridge` and `otherBridges` of the job; at least one body.
[[nodiscard]] BridgeTone computeBridgeTone(const core_models::ToneCore& core, core_models::ToneJob job,
                                    const std::vector<std::shared_ptr<const SoundboardInSound>>& bodies, std::int64_t maximum, bool upToLimit = false);

}  // namespace lumi::loop
