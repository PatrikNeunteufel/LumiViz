/**
 * @file ComputeCore.hpp
 * @brief Loop: turns a loop and a position into samples
 *        (docs/audio/Loop_Konzept.md, decision L1 a)
 *
 * Two steps:
 *
 * - `plane` translates a loop for a sample rate into a `Procedure`: per
 *   **voice** the beats of one pass, each with its position in
 *   samples and its volume left and right. A voice is
 *   a track of a pattern in a channel — or, for an
 *   instrument pattern, a tone (pitch and duration): its notes are the
 *   beats, its sound is computed ahead (`loop/Instrument.hpp`).
 * - `compute` fills a block: what the procedure, repeated endlessly, makes
 *   audible at the samples `[from, from + frames)`.
 *
 * `compute` has **no memory**: the same range gives the same values,
 * no matter in which blocks and in which order they are computed. That way
 * the position can be set freely (the source in the mixer keeps track of it itself,
 * evidence §6), and a test verifies the values without audio output. It allocates
 * no memory and reads no file — it may run in the audio thread.
 *
 * A new beat of a voice cuts off its still sounding one, with a
 * fade over `kCutFrames` (like a drum machine) — also across the
 * repeats of a clip and across clips of the same pattern in the channel.
 * Different voices do not cut each other. The voice of a
 * frozen clip (stage 30f) does not cut itself either (FV1 a). Before sample 0
 * there is nothing: the first pass starts without the release tail of an earlier one.
 *
 * A sound with a **lead** (`Sound::lead`, 36-9c) starts that much before its beat, across the seam as well: the beat at the
 * start of a pass begins at the end of the one before. Before sample 0 there is no room for it: the very first beat enters
 * where it is by then, faded in over `kLeadInFrames`. A sounding tone of the same voice is cut at the beat, not at the lead.
 *
 * No audio engine.
 */
#pragma once

#include "loop/Loop.hpp"

#include <QStringList>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace lumi::loop
{

/// How long a cut beat still fades out, in samples. Two beats of a voice are always further apart (at 400 BPM and 16
/// steps per beat it is still 413 at 44100 Hz).
inline constexpr int kCutFrames = 64;
/// How long a sound with a lead fades in, in samples, where the first pass cuts its lead off (36-9c).
inline constexpr int kLeadInFrames = 256;

/// A sound at the sample rate of the procedure: stereo, left and right interleaved.
struct Sound
{
    std::vector<float> data;
    /// This many frames sound before the beat (36-9c, BO38 a: the players of a section who come in early).
    std::int64_t lead = 0;
    [[nodiscard]] std::int64_t frames() const { return static_cast<std::int64_t>(data.size() / 2); }
};

/// The sounds of a procedure, one per name (stage 29b, decision TV4 a): shared with the tone cache and with every other
/// program that plays the same tone. `nullptr` = no sound, the voice is silent (like an empty one).
using Sounds = std::vector<std::shared_ptr<const Sound>>;

/// A beat in the pass.
struct Strike
{
    std::int64_t frame = 0;  ///< position in the pass
    /// Volume: step times track, with pan; without a bus also times fader and loop (with a bus the bus carries both,
    /// after the effects — WX5 a)
    float left = 0.0f;
    float right = 0.0f;
    /// Index into `Procedure::buses` if the clip of the beat has effects; -1 = the beat goes unprocessed into the sum.
    int bus = -1;
    /// Index into `Procedure::expressions` if its clip has an expression contour (stage 28c-1); -1 = none, the tone
    /// sounds as it is.
    int expression = -1;
    /// Index into `Procedure::taps` if the beat without a bus lies in a channel that an effect block names as its
    /// control signal (stage 15l); its volume then carries neither fader nor loop — the tap carries both. -1 = none.
    int tap = -1;
};

/// The expression contour of a clip (stage 28c-1; decisions Patrik SF5 d, SK4 a, SK9 a): the lane of the pattern over all
/// repeats and the curve of the clip, both 0 … 1, in samples of the pass. A tone of the clip is multiplied by the level
/// at its position — its tail too, by the value at the end of the clip.
struct Expression
{
    /// The lane of the pattern: per pass its points, before and after them the first and the last value; two entries at
    /// the same position are a jump (at the seam). Empty = 1.
    std::vector<std::pair<std::int64_t, double>> pattern;
    /// The curve of the clip (SK8 a); empty = 1.
    std::vector<std::pair<std::int64_t, double>> clip;
    std::int64_t end = 0;  ///< the end of the clip — beyond it the value there applies

    /// e = pattern times clip at `frame`; the level of a synth layer is e² (SK9 a: 40 · lg e dB, like the MIDI
    /// recommendation).
    [[nodiscard]] double value(std::int64_t frame) const;
    [[nodiscard]] double level(std::int64_t frame) const
    {
        const double e = value(frame);
        return e * e;
    }
};

/// A clip with effects switched on (stage 12, G1 b): its beats come out separately from the sum, so that its effects only
/// affect it.
struct Bus
{
    int channel = 0;      ///< index of the channel in the loop
    int startBar = 0;  ///< together with the channel: which clip
    ClipEffects effects;
    /// The fader of the channel (stage 27e-1) times the volume of the loop (stage 30, WX5 a): whoever mixes in the bus
    /// after the effects multiplies it by this factor. The beats in the bus carry neither — that way the volume of the
    /// loop does not alter the distortion of a clip. 0 in a channel that is switched off and only sounds as a control
    /// signal (stage 15l).
    float factor = 1.0f;
    /// Index into `Procedure::taps` if its channel is named as a control signal (stage 15l): after the effects the bus
    /// goes into the tap, not with `factor` into the sum. -1 = not.
    int tap = -1;
    /// Per effect block of the chain the index of the tap it gets as its control signal (`controlChannel`); -1 = none.
    /// Empty = none of them has one.
    std::vector<int> controller;
};

/// A channel that an effect block names as its control signal (stage 15l, decision Patrik WV5 a): its sound after the
/// effects of its clips, before fader and switch. Whoever computes collects it in a block of its own, passes it to the
/// effect blocks that name it, and mixes it times `factor` into the sum.
struct Tap
{
    int channel = 0;                ///< index of the channel in the loop
    float factor = 0.0f;          ///< fader times volume of the loop; 0 if the channel is off
    std::vector<int> buses;       ///< indices into `Procedure::buses`: the clips of the channel with effects
};

/// A track of a pattern in a channel, with all its beats.
struct Voice
{
    int sound = -1;                 ///< Index into `Procedure::soundNames`; -1 = no sound
    std::vector<Strike> strikes;   ///< ascending by position
    /// Does a new beat cut off the sounding one? Not for a frozen waveform (stage 30f, decision FV1 a): its tail sounds
    /// to the end below the next passes, just as reverb and echo sound across the seam when live.
    bool cuts = true;
    /// Since 36-9d: so many frames before its beats the sound is needed at most, as the plan knows it — what `Sound::lead`
    /// says once the sound is there. The player waits for it (`LoopPlayer`).
    std::int64_t lead = 0;
};

/// A loop, translated for a sample rate. If the loop changes, a new procedure is created — this one stays as it is.
struct Procedure
{
    int rate = 0;
    double stepFrames = 0.0;         ///< length of a step in samples (not an integer)
    std::int64_t passFrames = 0;   ///< length of a pass; 0 = nothing to play
    /// The sounds the procedure needs (`Loop::soundNames`): whoever calls `compute` passes them in in this order.
    QStringList soundNames;
    std::vector<Voice> voices;        ///< only voices with beats
    double bpm = 0.0;                   ///< the tempo of the loop — the echo time depends on it
    /// The tempo lane of the loop (SPT-3); empty = fixed, `stepFrames` applies everywhere. With points `stepFrames`
    /// only applies before the first one — `timeline()` computes the position in steps.
    std::vector<TempoPoint> tempo;
    int stepsPerBeat = 0;
    [[nodiscard]] TempoMap timeline() const { return TempoMap(bpm, stepsPerBeat, tempo); }
    /// One per clip with effects switched on in a channel that is on — even if the clip has no beat right now: its tail
    /// should not be cut short when someone deletes the last step.
    std::vector<Bus> buses;
    /// One per clip with an expression contour (stage 28c-1): a drum kit with the curve of the clip, an instrument
    /// without strings also with the lane of the pattern. An instrument with strings carries expression in the tone
    /// (stage 28c-2b, SK12 a: `ToneSpec::patternExpression`, `clipExpression`) and has no entry here.
    std::vector<Expression> expressions;
    /// One per channel that an effective effect block names as its control signal (also indirectly, also when switched off)
    /// (stage 15l, WV5 a) — **in the order in which they have to be computed**: a tap comes after every one whose
    /// signal its buses need. Empty = none, everything as up to stage 15k.
    std::vector<Tap> taps;
};

/// Translate the loop. It must be sanitized (`Loop::sanitize`). Channels that are off and muted tracks have no voice;
/// they do not change the length of the pass.
/// Pan: in the centre both sides full, towards one side the other drops off.
/// With `strings` (stage 23b, decision S-A1 a) a pattern whose instrument has strings plays per occurrence the tone from
/// `tonesInChannel` (StringPlan.hpp) — with string and end; the names match `loop.soundNames(strings)`. Without
/// `strings` as up to stage 22.
/// With `frozen` (stage 30f) a frozen clip plays one voice with its waveform: per pass one beat at the start of the
/// clip, with fader and volume of the loop (both live, F3 a), without a bus and without expression (both are contained
/// in the waveform), without cutting itself off (FV1 a). The names then match `loop.soundNames(strings, frozen)`.
/// A wave pattern (stage 15c, WV8 a) is one voice per channel: per repeat one beat at the start of the pattern, without
/// swing and pan, with the expression of the pattern and of the clip.
/// A channel that an effective effect block names as its control signal (stage 15l) has a tap — even when switched off
/// (then it does not sound but still controls); without such an effect block everything computes bit for bit as up to
/// stage 15k.
[[nodiscard]] Procedure plane(const Loop& loop, int rate, const InstrumentLookup& strings = {}, const Frozen& frozen = {});

/// Write `frames` samples from `from` on to `out` (stereo, `2 * frames` values; the block is overwritten). `sounds[i]`
/// is the sound for `procedure.soundNames[i]`; if it is missing, is `nullptr` or empty, the voice is silent.
///
/// `busOutputs`: per entry in `procedure.buses` a block of its own of the same size (also overwritten) — the beats of a
/// clip with effects then end up there instead of in `out`, unprocessed; the caller computes the effects and mixes them
/// in. Without `busOutputs` everything goes unprocessed to `out`.
///
/// `tapOutputs` (stage 15l): per entry in `procedure.taps` a block — the beats without a bus of a named channel end up
/// there, without fader and loop; the caller adds the buses of the channel and mixes the block times `Tap::factor`. Without
/// `tapOutputs` they go to `out` with this factor.
void compute(const Procedure& procedure, const Sounds& sounds, std::int64_t from, int frames, float* out,
            float* const* busOutputs = nullptr, float* const* tapOutputs = nullptr);

}  // namespace lumi::loop
