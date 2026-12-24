/**
 * @file Bounce.hpp
 * @brief Loop: *Bounce to wave clip* — a drum or instrument clip becomes an audio file and a
 *        wave clip in its place (docs/audio/Loop_Konzept.md §4p; decision Patrik WV7 a, stage 15k-2)
 *
 * It is computed like *Export audio…* and Freeze (`computeClip`, F3 a): all repeats, with
 * effects and curve on the clip, followed by the tail. The file becomes a user sample (WV2 a);
 * the new wave pattern is as long as the clip plus the bars of the tail — at most up to the
 * start of the next clip in the channel —, reference tempo = tempo of the loop, *Follow tempo* off.
 * The clip is **replaced in its place**: one repeat, no effects, no expression (both are
 * included in the computation). The wave pattern remembers its **origin** (the original clip as a small
 * loop, `clipFile`); the original pattern stays in the loop. If the pattern of the same name differs
 * from the origin (or is missing), the **source has changed** (*source changed*); *Revert to source*
 * restores the original clip, *Bounce again* computes it again.
 *
 * Only what changes and checks the loop is here — without file, audio and interface.
 */
#pragma once

#include "loop/Editing.hpp"  // ClipPlace
#include "loop/Loop.hpp"
#include "loop/Waveform.hpp"

#include <QString>

#include <optional>

namespace lumi::loop
{

/// If the tail is cut off at the next clip, the wave pattern fades out for this long (set by
/// Claude): otherwise it would click there.
inline constexpr double kBounceFadeMs = 20.0;

/// Can the clip at `place` be bounced? A drum or instrument clip whose pattern exists.
[[nodiscard]] bool bouncePossible(const Loop& loop, ClipPlace place);

/// The number of bars the wave pattern gets: clip plus tail, rounded up; at most up to the
/// next clip in the channel, at least the length of the clip. `cutOff` says whether the
/// tail ends there.
[[nodiscard]] int bounceBars(const Loop& loop, ClipPlace place, const Waveform& waveform, bool* cutOff = nullptr);

/// Replace the clip at `place` with a wave clip that plays `soundRef` (the bounced file, for example
/// `user:<name>`); the wave pattern is named like the pattern with " bounce" (made unique).
/// Returns the name of the wave pattern; empty = not possible.
QString insertBounce(Loop& loop, ClipPlace place, const QString& soundRef, const Waveform& waveform);

/// *Bounce again*: the wave pattern `wave` refers to the new file, length and origin anew — from
/// `source`, the loop in which the original clip is at `place` again (`restoreSource`).
/// false = it does not exist.
bool renewBounce(Loop& loop, const QString& wave, const Loop& source, ClipPlace place, const QString& soundRef,
                    const Waveform& waveform);

/// Does the wave pattern have an origin?
[[nodiscard]] bool hasSource(const Pattern& wave);
/// Does the pattern of the same name in the loop differ from the origin, or is it missing (*source changed*)?
[[nodiscard]] bool sourceChanged(const Loop& loop, const Pattern& wave);

/// *Revert to source*: at `place` (a wave clip with an origin) the original clip again, with the
/// current pattern of the same name; if it is missing, it comes back from the origin. The wave pattern
/// stays in the loop. false = not a wave clip with an origin, or not enough room.
bool restoreSource(Loop& loop, ClipPlace place);

}  // namespace lumi::loop
