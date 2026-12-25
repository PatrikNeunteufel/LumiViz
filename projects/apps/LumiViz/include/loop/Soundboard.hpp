/**
 * @file Soundboard.hpp
 * @brief The soundboard in the sound: the response per key and listening point as a filter and the
 *        convolution of a tone with it (docs/audio/Spielweisen_Konzept.md §4.1; Patrik's decisions
 *        S149/S150: AW1 a, FT1 a, PG1 a, FF1 a; stage 31c-7)
 *
 * The response is formed in the spectrum from the computed and the drawn modes of the body
 * (`InstrumentBody/Response.hpp`, ST1 a) and turned into a time series by `Fft`: per sample the
 * pressure in Pa per newton at the bridge. A tone of the hammer string (force in units of
 * `kHammerForceReference`) convolved with it gives the sound pressure at the listening point in Pa.
 * No Qt widget, no audio engine.
 */
#pragma once

#include "InstrumentBody/Body.hpp"
#include "InstrumentCore/Fft.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "loop/ComputeCore.hpp"

#include <QString>

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace lumi::loop
{

struct Layer;

/// All modes of a body: the computed ones and the randomly drawn ones of the statistical part (ST1 a).
[[nodiscard]] std::vector<body::ModeInBody> allModes(const body::Body& body);

/// The index of the bridge point of the key on the bridge `bridge` (0 = main bridge) in the body; −1 = the key has none
/// there.
[[nodiscard]] int bridgePointOf(const body::Body& body, int key, int bridge = 0);

/// The pre-roll of the response before t = 0 (VB1 a, S225): with the fixed phase of the radiation per mode, the response
/// from the spectrum carries a part before the impulse (almost entirely in the 2 ms before it). It belongs to it — without
/// it H(0) = 0 does not hold, and a static force at the bridge gives a lasting pressure. 20 ms like the pre-roll of the
/// reference of the plucked string (`proben/2026-11-26_S222_bezug_zupf.py`).
inline constexpr double kSoundboardPreRollS = 0.02;

/// The pre-roll in samples at `rate`.
[[nodiscard]] std::size_t soundboardPreRoll(int rate);

/// The response at the listening point `listeningPoint` to a force at the bridge point `bridgePoint`, per sample in Pa/N:
/// `soundboardPreRoll(rate)` values before t = 0, then `lengthS` long (AW1 a, AW2 a: `responseLengthS`, to −60 dB; VB1 a).
/// Formed in the spectrum at the next power of two above both — only what lies below −60 dB wraps around.
[[nodiscard]] std::vector<double> soundboardResponse(const std::vector<body::ModeInBody>& modes, std::size_t bridgePoint,
                                               std::size_t listeningPoint, int rate, double lengthS, const core_models::Fft& implementation = core_models::fft());

/// The sound pressure in Pa: the force of a tone (in units of `kHammerForceReference` N) convolved with
/// the response (Pa/N, with pre-roll like `soundboardResponse`), from the start of the tone: length tone plus response
/// minus one minus pre-roll (FT1 a, VB1 a). What the response carries before t = 0 is dropped before the tone.
[[nodiscard]] std::vector<double> soundPressure(std::span<const float> force, std::span<const double> response, int rate,
                                              const core_models::Fft& implementation = core_models::fft());

// --- In the sound (step 3: AW1 a, FT1 a, PG1 a, SB1 a) ----------------------------------

/// A body, ready for the sound: loaded once per file and remembered.
struct SoundboardInSound
{
    body::Body body;
    std::vector<body::ModeInBody> modes;  ///< computed and drawn
    double lengthS = 0.0;                       ///< `responseLengthS`
    QString fingerprint;                            ///< SHA-256 of the file (hex; strung: of the file and the load),
                                                    ///< part of the key in the tone cache
    int left = 0;   ///< the listening point for left: `left`, otherwise the first (SB1 a)
    int right = 0;  ///< the listening point for right: `right`, otherwise the second, with only one the first
    std::shared_ptr<const core_models::Bridge> bridge;  ///< the body at the bridge for cores with `bridgeInJob`
                                                        ///< (34k-7e), once per file
};

/// The body for a link `lib:<name>` (`asset/loop/instrument_bodies/<name>.lvinstbody`),
/// remembered for the whole program; nullptr = not found or not readable (or without a listening point).
/// Usable from any thread.
[[nodiscard]] std::shared_ptr<const SoundboardInSound> soundboardOf(const QString& link);

/// The body of a core layer, the way its tone sounds through it: if its core gives the load of its strings
/// (`CoreType::stringLoadFrom`), the strung one (31i-8, LT2 a; remembered under body and load), otherwise the one from
/// `soundboardOf`.
[[nodiscard]] std::shared_ptr<const SoundboardInSound> soundboardFor(const Layer& layer);

/// The file for a link as with `soundboardOf`; empty = the link is not one (the file need not exist).
[[nodiscard]] QString soundboardFile(const QString& link);

/// The response of a key as a stereo sound (left and right in Pa/N per sample, with pre-roll), from the
/// tone cache under fingerprint, key and rate — or formed anew and stored there (AW1 a).
/// nullptr = the key has no bridge point.
[[nodiscard]] std::shared_ptr<const Sound> soundboardResponseFor(const SoundboardInSound& soundboard, int key, int rate, int bridge = 0);

/// The tone through the soundboard: the force (units of `kHammerForceReference`) convolved with the response
/// (`soundboardResponseFor` at `rate`), left and right, in units of `kSoundPressureReference` (PG1 a), from the start
/// of the tone interleaved in `stereo` (2 × (tone + `soundboardReleaseTail`) values; VB1 a).
void convolveWithSoundboard(std::span<const float> force, const Sound& response, int rate, std::vector<float>& stereo,
                   const core_models::Fft& implementation = core_models::fft());

/// How much longer the convolution with `response` (at `rate`) makes a tone: response minus one minus pre-roll.
[[nodiscard]] std::int64_t soundboardReleaseTail(const Sound& response, int rate);

}  // namespace lumi::loop
