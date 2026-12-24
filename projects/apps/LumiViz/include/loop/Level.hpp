/**
 * @file Level.hpp
 * @brief Loop: how loud an instrument or a drum sound is — the
 *        standard probe and its measurement after EBU R128 (Loop_Konzept §4n,
 *        decisions Patrik S139, LL2 a and LL4 a; stage 27b)
 *
 * Without engine and without window. An instrument is measured with the
 * **standard probe**: a scale over two octaves and a chord, computed the way
 * the program computes a loop (`plane` with the strings of the instrument,
 * sounds from `renderTone`, `compute`); the measure is the **short-term
 * maximum** (3 s). A drum sound is measured with **one beat**, the measure is
 * the **momentary maximum** (0.4 s). Sample layers play what is remembered
 * for their recording (`sampleData`, Sample.hpp) — whoever measures makes
 * sure that it is remembered.
 */
#pragma once

#include "AudioCore/Loudness.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <optional>
#include <vector>

namespace lumi::loop
{

/// The reference (decisions Patrik S139, LL2 a, LL7 a): this is how loud the standard probe of every bundled instrument
/// except the drums measures — the median before stage 27c, short-term maximum at loop 1.
/// `asset/loop/instrument_levels.py` carries the same value (`REFERENCE_LUFS`; a test compares the two).
inline constexpr double kInstrumentReferenceLufs = -13.4;

/// How far an instrument may deviate from the reference without the creator asking or the *Instruments* window marking it
/// (stage 27f, decision Patrik LL14 a).
inline constexpr double kReferenceToleranceDb = 1.0;

/// The rate at which the creator and the *Instruments* window measure (27f) — a single one, so that both find the same
/// remembered value (IP1 a, CR1 a).
inline constexpr int kLevelRate = 44100;

/// How far the standard probe of `instrument` deviates from the reference, in dB (positive = louder than the others).
/// Empty = cannot be measured: the kind `drums` (they follow the kits, LL10 a), a sample layer whose recording is not
/// remembered (it would be silent and falsify the measurement), or silence.
[[nodiscard]] std::optional<double> distanceToReference(const Instrument& instrument, int rate);
/// The volume at which `instrument` would match the reference — clamped to 0 … `kInstrumentLoudnessMax`. Empty as above.
[[nodiscard]] std::optional<double> volumeAtReference(const Instrument& instrument, int rate);

/// Whether `distanceToReference` measures this instrument: not the kind `drums`, not with a sample layer whose recording is
/// not remembered.
[[nodiscard]] bool levelMeasurable(const Instrument& instrument);

/// Like `distanceToReference`, but remembered (decision Patrik IP1 a, S149): under the fingerprint of the instrument
/// (`instrumentFingerprint`, as in the tone cache), the sound revision and the rate. An unchanged instrument is
/// measured only once. What `levelMeasurable` rejects is not remembered — a recording may be remembered later. From any
/// thread.
[[nodiscard]] std::optional<double> rememberedDistanceToReference(const Instrument& instrument, int rate);
/// What is remembered, without measuring: outer empty = nothing remembered.
[[nodiscard]] std::optional<std::optional<double>> rememberedDistance(const Instrument& instrument, int rate);
/// How often `rememberedDistanceToReference` has really measured (for tests).
[[nodiscard]] int measuredDistanceCount();
/// Forget everything remembered (for tests).
void forgetRememberedDistances();

/// The standard probe as a loop: 120 BPM, 4/4, sixteenths; a major scale over two octaves (15 tones, two steps each, volume
/// 0.9), two steps of rest, then the chord root, third, fifth, octave over one bar (0.7); after it an empty bar for the
/// release tail. Root C4, for the kind `bass` C2. Loop and pattern at volume 1, pattern in the centre.
[[nodiscard]] Loop standardProbe(const QString& instrument, const QString& kind);

/// Compute the standard probe of `instrument` — one pass, stereo, at `rate`. The planning gets the strings of this
/// instrument (even if it has no file yet), every tone is computed with it.
[[nodiscard]] std::vector<float> computeStandardProbe(const Instrument& instrument, int rate);

/// Measure the standard probe; the measure for the reference is `shortTermMaxLufs`.
[[nodiscard]] audio::Loudness measureInstrument(const Instrument& instrument, int rate);

/// Measure one beat: the sound once, followed by one second of silence (so that even a short sound fills the window of
/// 0.4 s); the measure for the reference is `momentaryMaxLufs`.
[[nodiscard]] audio::Loudness measureStrike(const Sound& sound, int rate);

/// An instrument as a drum sound: once at C2, `kTrackDurationMs` long — as a drum track plays it — and measured as a beat.
[[nodiscard]] audio::Loudness measureDrumInstrument(const Instrument& instrument, int rate);

/// The standard probe for drums (stage 27d, decision Patrik LL10 a): `strike` on every quarter, two bars at 120 BPM,
/// followed by an empty bar — computed like a loop (`plane`, `compute`), track and loop at volume 1. Measured like the
/// probe of the instruments: the measure is `shortTermMaxLufs`. That way the kick of a kit lies on the same scale as an
/// instrument.
[[nodiscard]] std::vector<float> computeDrumProbe(const Sound& strike, int rate);
[[nodiscard]] audio::Loudness measureDrumProbe(const Sound& strike, int rate);

}  // namespace lumi::loop
