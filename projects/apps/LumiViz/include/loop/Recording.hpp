/**
 * @file Recording.hpp
 * @brief Loop: trim a recording and save it as a user sample —
 *        the core behind the window "Record sample"
 *        (docs/audio/Loop_Konzept.md §4h, stage 11b; sketch approved,
 *        Patrik S115)
 *
 * Recording goes through the audio engine (`IAudioEngine::recordStart`). This is what
 * happens to the samples afterwards: find the silence at the edges, cut out a section
 * (with a short fade at both ends, raised to a fixed level if wanted), write it as WAV
 * and put it with the user samples (Sample.hpp, decision S1 a).
 *
 * All recordings are stereo, left and right interleaved. The same call gives the same
 * values. No Qt widget, no audio engine.
 */
#pragma once

#include <QString>

#include <cstdint>
#include <vector>

namespace lumi::loop
{

/// A section of a recording, in samples per side: `from` is included,
/// `to` no longer is.
struct Excerpt
{
    std::int64_t from = 0;
    std::int64_t to = 0;

    [[nodiscard]] std::int64_t frames() const { return to > from ? to - from : 0; }
    [[nodiscard]] bool operator==(const Excerpt&) const = default;
};

/// What is softer than this fraction of the peak counts as silence (around -34 dB).
inline constexpr double kSilenceShare = 0.02;
/// How much is left before the first and after the last tone, in milliseconds.
inline constexpr double kSilenceBeforeMs = 5.0;
inline constexpr double kSilenceAfterMs = 30.0;
/// How long a section fades at both ends so that it does not click.
inline constexpr double kCutFadeMs = 2.0;
/// Normalize raises to this largest magnitude (like the sounds of the kit).
inline constexpr double kNormalPeak = 0.9;

/// The section without the silence at both ends ("Trim silence at both
/// ends"). If everything is silent (or the recording is empty), it stays whole.
[[nodiscard]] Excerpt withoutSilence(const std::vector<float>& stereo, int rate);

/// The largest magnitude in the section.
[[nodiscard]] float peakIn(const std::vector<float>& stereo, Excerpt excerpt);

/// The ends at which a section is briefly faded to zero. An end that was not cut
/// stays unfaded (stage 17: an opened sample keeps its onset).
struct Fades
{
    bool front = true;
    bool back = true;
};

/// Cut out the section: briefly faded at both ends (`fades`), with `normalize`
/// so loud that the largest magnitude is `kNormalPeak` (silence stays silence).
/// The section is limited to the recording; empty = nothing in it.
[[nodiscard]] std::vector<float> cutOut(const std::vector<float>& stereo, int rate, Excerpt excerpt,
                                             bool normalize, Fades fades = {});

/// Write as WAV: stereo, 16 bit — every program reads that (through `audio/WavDatei`, without
/// dither, since stage 30b). Values above 1 are clamped.
/// false = empty, `rate` not greater than 0, or cannot be written.
bool writeWav(const QString& filePath, const std::vector<float>& stereo, int rate);

/// The title "Record sample" suggests: "Recording", otherwise "Recording
/// 2", … — the first one that does not yet exist among the user samples.
[[nodiscard]] QString suggestRecordingTitle();
/// The title "Save as..." suggests for the copy of a sample (stage 17):
/// "kick 2", otherwise "kick 3", … — the first one that does not yet exist among
/// the user samples. Without a title like `suggestRecordingTitle`.
[[nodiscard]] QString suggestCopyTitle(const QString& title);

/// Put a recording with the user samples under this title: as `<name>.wav` with
/// `name = ownName(title)`; an existing sample with that name is replaced (also one
/// with a different extension). What was remembered about it is forgotten; tones that
/// play it are computed again.
/// Empty = the title does not yield a name, the recording is empty, or writing
/// failed; otherwise the ref `user:<name>`.
[[nodiscard]] QString saveRecording(const std::vector<float>& stereo, int rate, const QString& title);

}  // namespace lumi::loop
