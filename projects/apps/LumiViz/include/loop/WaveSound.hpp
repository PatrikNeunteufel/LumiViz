/**
 * @file WaveSound.hpp
 * @brief Loop: the sound of a wave pattern — excerpt, placement, gain and fades, without
 *        stretching and pitch (docs/audio/Loop_Konzept.md §4p, stage 15c; decisions
 *        Patrik WV3 a, WV8 a)
 *
 * A wave pattern is **computed ahead** like a tone (WV8 a): per pattern and effective
 * state one sound that is one repeat long — from the start of the pattern, with silence
 * before a positive placement. The compute core plays it per repeat from the start of the
 * pattern (`plane`); Expression and the curve on the clip take effect there during playback.
 *
 * As with a tone, the **name** describes the sound completely (`wave:<values>|<file>`), in
 * units that do not depend on the sample rate; the key in the tone cache adds the
 * status of the file (`soundKey`). This keeps the compute core free of files and
 * the name the same as long as the pattern sounds the same.
 *
 * No Qt widget, no audio engine — decoding goes through the `Decoder` of the
 * tone job.
 */
#pragma once

#include "loop/Loop.hpp"
#include "loop/PYin.hpp"
#include "loop/ComputeCore.hpp"

#include <QString>

#include <vector>

namespace lumi::loop
{

/// What makes up the sound of a wave pattern (without stretching and pitch, stage 15c).
struct WaveSound
{
    QString file;           ///< the ref as on the pattern (`user:`, `lib:`, a path)
    double startS = 0.0;     ///< Excerpt: start in seconds of the file
    double endS = 0.0;      ///< Excerpt: end in seconds of the file; 0 = to the end
    double offsetMs = 0.0;  ///< the placement from the start of the pattern, also negative
    double lengthMs = 0.0;   ///< one repeat of the pattern
    /// Since 36-9d: it sounds from so long before the start of the pattern (`WaveSpec::leadS` at its tempo); `offsetMs`
    /// already contains it. The sound then has a `Sound::lead`.
    double leadMs = 0.0;
    double gainDb = 0.0;
    double fadeInMs = 0.0;
    double fadeOutMs = 0.0;
    /// Stage 15f: the Pitch lane — points in milliseconds from the start of the pattern, values in
    /// semitones, linear in between (`curveAt`). Empty if no point changes the pitch:
    /// then the sound is bit for bit the same as without the lane.
    std::vector<LanePoint> pitch;
    /// Stage 15i: the sections of the Autotune lane (seconds of the file); empty = without.
    std::vector<AutotuneSection> autotune;
    /// Stage 15j: *Follow tempo* — the file plays this much faster (`waveTempoFactor`); 1 = as in the original.
    double tempo = 1.0;
    /// SPT3-1 a: *Follow tempo* under a tempo lane — the lane of this repeat from its
    /// start (`tempoExcerpt`), its tempo there, the grid and the reference tempo of the file. The
    /// file follows the steps: step s of the repeat is at `start + (s − Placement)` steps
    /// at the reference tempo; the time stretcher stretches continuously by this time map. `laneBpm` 0 = without (then
    /// `tempo` applies); otherwise `tempo` is 1.
    double laneBpm = 0.0;
    int laneGrid = 0;
    double referenceBpm = 0.0;
    std::vector<TempoPoint> lane;
    /// Stage 15h: *Pitch method* Voice (TD-PSOLA, `timeStretcherForVoice()`) instead of General. Only has an effect
    /// with Pitch lane, Autotune or Follow tempo; without any of them always false so that the name stays the same.
    bool voice = false;

    /// Is the file stretched (*Follow tempo* with a factor or by the tempo lane)?
    [[nodiscard]] bool stretched() const { return laneBpm > 0.0 || (tempo != 1.0 && tempo > 0.0); }

    [[nodiscard]] bool operator==(const WaveSound&) const = default;
};

/// Does the name start with `wave:`?
[[nodiscard]] bool isWaveSound(const QString& name);
/// The name: `wave:<start>,<end>,<offset>,<length>,<gain>,<fadeIn>,<fadeOut>|<file>`, with
/// a Pitch lane per point `;<ms>:<semitones>` before the `|` — the numbers such that they can be
/// read back exactly, per Autotune section `;at:<start>:<end>:<tone>:<cent>:<strength>:<speed>`
/// (stage 15i), with *Follow tempo* `;tempo:<factor>` (stage 15j) or under a tempo lane
/// `;lane:<bpm>:<grid>:<reference>` with `:<position>/<bpm>/<q>` per point (SPT3-1 a), with *Voice*
/// `;voice` after that (stage 15h), with a lead `;lead:<ms>` right behind the values (36-9d). Without lanes and in the original the same name as since 15c.
[[nodiscard]] QString waveSoundName(const WaveSound& sound);
/// Split the name again. false = not the sound of a wave pattern.
bool parseWaveSound(const QString& name, WaveSound& sound);

/// The sound of the wave pattern `pattern` in the loop: the fields of the pattern, placement and length
/// at the tempo and grid of the loop. The pattern must be a wave pattern. With a tempo lane
/// (SPT-3) per occurrence: the repeat `round` of a clip from `startBar` — placement, length and
/// Pitch lane in its milliseconds, with *Follow tempo* the lane from its start (SPT3-1 a);
/// without a lane neither has any effect.
[[nodiscard]] WaveSound waveSoundOf(const Loop& loop, const Pattern& pattern, int startBar = 0, int round = 0);

/// The sound needs at most this many seconds of the file — this is how far it is decoded.
[[nodiscard]] double waveNeededSeconds(const WaveSound& sound);

/// Gain as a factor: 0 dB = exactly 1; at the lower limit (`kWaveGainMinDb`) it is silent.
[[nodiscard]] double waveGainFactor(double gainDb);

/// Compute the sound from the decoded file (`file`: stereo at `rate`, left and
/// right alternating). Sample k of the sound (from the start of the pattern) is sample
/// k + d of the file, d = round((start − offset) · rate). It is audible from a to b
/// (exclusive): a = max(0, round(start · rate) − d), b = min(n, E − d) with n =
/// ceil(length · rate) and E = the end of the excerpt in samples of the file (with
/// `endS` 0 the end of the file). Per sample times gain, times min(1, (k − a) / fadeIn) and
/// min(1, (b − k) / fadeOut) — both linear, in samples, without a fade 1. The sound
/// is b samples long (silent before a); if nothing is audible, it is empty.
/// With a Pitch lane (stage 15f) the audible piece a … b goes through the
/// `TimeStretcher` before gain and fades (`timeStretcher()`, *General*, WV6 a; with `voice` `timeStretcherForVoice()`,
/// stage 15h), same length, the pitch at sample k by the lane at the position k / rate. With Autotune
/// sections and the contour of the file (`contour`, stage 15i) the correction at the position
/// (k + d) / rate of the file is added (`autotuneCorrection`); without a contour Autotune has no effect.
/// With *Follow tempo* (`tempo` r ≠ 1, stage 15j) sample k is at start · rate + (k − v) · r
/// of the file (v = placement in samples); audible from max(0, v) to v + (E − start · rate) / r,
/// the piece always goes through the time stretcher, the pitch stays. Under a tempo lane
/// (`laneBpm` > 0, SPT3-1 a) sample k is at start · rate + (s(k) − s(v)) · B of the file
/// (s the position in steps on the lane of the repeat, B samples per step at the
/// reference tempo); the time stretcher stretches continuously by this time map.
[[nodiscard]] Sound computeWave(const WaveSound& sound, const std::vector<float>& file, int rate,
                               const PitchContour* contour = nullptr);

}  // namespace lumi::loop
