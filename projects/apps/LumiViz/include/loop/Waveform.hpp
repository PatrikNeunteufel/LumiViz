/**
 * @file Waveform.hpp
 * @brief Loop: a clip as a waveform (docs/audio/Spielweisen_Konzept.md §4.4,
 *        stage 30a; decisions F3 a, WX1 a, WX3 a, WX4 a, WX5 a)
 *
 * Two calculations, both without engine and without user interface, both through the
 * `SoundGenerator` itself — the same path as live:
 *
 * - **A clip in the Loop panel** (F3 a): only this clip at its position, over
 *   all its repeats, with its effects and the curve on the clip — without the
 *   fader of its channel and without the volume of the loop (both act after
 *   the effects, WX5 a, and stay live). After it the **tail**:
 *   tones ringing out, reverb, echo. So that nothing wraps around to the start
 *   (string planning would otherwise damp the last tones with the first), the
 *   calculation plays a pass that is longer than the tail.
 * - **The whole loop in the Loop panel** (WX7 a, WX9 a): as the panel plays it, with
 *   its limiter — seamless or with tail, over one or several passes.
 * - **A loop clip in the composer** (WX3 a): the loop from its offset over the
 *   length of the clip, with faders and switches of its channels and its
 *   volume — without gain, fades and level curve of the composer, without limiter
 *   and without tail: the file ends where the clip ends.
 *
 * The sounds are passed in by the caller (for example via a `ToneJob`), in the
 * order of `soundNames` of the version being computed.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QStringList>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

namespace lumi::loop
{

/// The tail ends when the sum stays below this limit for this long — at most
/// this long after the end of the clip (stage 30a, WX4 a; values chosen by Claude).
inline constexpr double kTailSilenceDb = -96.0;
inline constexpr int kTailSilenceMs = 500;
inline constexpr int kTailMaxMs = 30000;

/// What `computeClip` plays: the loop with only this clip in its channel, fader 0 dB,
/// volume 1, only its pattern — and a pass that suffices for the longest tail
/// (a channel switched off with an empty pattern after it). Empty = the clip
/// or its pattern does not exist. Its `soundNames(strings)` are the sounds that
/// `computeClip` needs. If an active effect block of the clip names a channel as
/// control signal (stage 15l, `controlSources`), this channel is included, switched off — with
/// all clips at their positions and their patterns, after the clip's own channel, in the order of the
/// channels: it controls but does not sound. With `strings` (as in planning, `instrumentInfo`) the clip carries the tones
/// of its strings from the whole loop (`LoopClip::stringsInLoop`, FZ8 a): alone it plays the same sounds as in the loop.
[[nodiscard]] std::optional<Loop> clipVersion(const Loop& loop, ClipPlace place, const InstrumentLookup& strings);

/// A computed clip.
struct Waveform
{
    Sound sound;                        ///< Stereo, left and right alternating
    int rate = 0;
    std::int64_t clipFrames = 0;        ///< from the first beat (behind the lead) to the end of the clip; after it the tail
    bool tailTruncated = false;      ///< not yet silent after `kTailMaxMs`
};

/// Progress 0 … 1; false = cancel.
using Progress = std::function<bool(double)>;

/// How a clip begins whose tones start before the beat (36-9d, BO38 a: a section).
enum class ClipStart
{
    AtBeat,    ///< on its first beat as out of silence, what lies before it fades in — for a file by itself
    WithLead,  ///< `Waveform::sound.lead` frames earlier, as it sounds in the loop — for Freeze and Bounce
};

/// Compute the clip at `place` (F3 a, see above). `sounds` belong to
/// `clipVersion(loop, place, strings)->soundNames(strings)`. Empty = the clip does not exist, or
/// `progress` has cancelled.
[[nodiscard]] std::optional<Waveform> computeClip(const Loop& loop, ClipPlace place, int rate,
                                                   std::shared_ptr<const Sounds> sounds, const InstrumentLookup& strings,
                                                   const Progress& progress = {}, ClipStart start = ClipStart::AtBeat);

/// How the whole loop ends (WX9 a).
enum class LoopEnd
{
    Seamless,    ///< Passes as they sound from the second one on — repeatable without a gap
    Tail,  ///< starting from silence, ringing out at the end
};

/// At most this many passes in one go (*Passes*, WX9 a).
inline constexpr int kPassesMax = 64;

/// What `computeLoop` plays with a tail: the clips of every channel `passes` times
/// in a row (string planning thus runs across the passes as in a circle),
/// after them room for the longest tail. Empty without clips.
[[nodiscard]] std::optional<Loop> loopVersion(const Loop& loop, int passes);

/// The sounds that `computeLoop` needs — different ones depending on the end (with a tail those of
/// `loopVersion`).
[[nodiscard]] QStringList loopSoundNames(const Loop& loop, LoopEnd end, int passes, const InstrumentLookup& strings);

/// Compute the whole loop as the Loop panel plays it (WX7 a, WX9 a): with faders,
/// switches, volume and — if it is on — its limiter. `Seamless`: one pass
/// ahead for effects and limiter, discarded, then `passes` passes. `Tail`:
/// from silence, after it the tail as in `computeClip`; effects on the clip have their own
/// memory per pass (a drive across the tail of the previous one
/// can therefore differ slightly from live). `clipFrames` = the passes.
/// `sounds` belong to `loopSoundNames`.
[[nodiscard]] std::optional<Waveform> computeLoop(const Loop& loop, LoopEnd end, int passes, int rate,
                                                   std::shared_ptr<const Sounds> sounds, const InstrumentLookup& strings,
                                                   const Progress& progress = {});

/// Compute a loop clip of the composer (WX3 a): `loop` from `offsetMs` over `lengthMs`,
/// as the audio routing plays it (the pass repeats). `sounds` belong to
/// `loop.soundNames(strings)`. Empty = nothing to compute, or cancelled.
[[nodiscard]] std::optional<Waveform> computeExcerpt(const Loop& loop, double offsetMs, double lengthMs, int rate,
                                                         std::shared_ptr<const Sounds> sounds,
                                                         const InstrumentLookup& strings, const Progress& progress = {});

}  // namespace lumi::loop
