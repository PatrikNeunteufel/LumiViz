/**
 * @file SympatheticResonance.hpp
 * @brief Loop: the sympathetic resonance of the undamped strings of the grand piano as a sound per pedal window
 *        (docs/audio/Spielweisen_Konzept.md stage 31e-2; decisions UF8 a, UF9 a, MS1 a, MS2 a)
 *
 * The computing is done in the core (`core::hammer::SympatheticResonance`, InstrumentModels); this file defines how the
 * planning divides it, what a window is called and how its sound is created.
 *
 * - **What resonates:** an instrument with an enabled core layer `hammerString` with a body — the first such layer
 *   (`sympatheticLayer`). An instrument without it sounds bit for bit as up to 31e-1.
 * - **Windows** (MS1 a): per channel and instrument the stretches between two presses of the sustain pedal, their limits
 *   placed on 20 ms (`kSympatheticGrid`: that way the start falls on a whole frame at 44.1, 48, 88.2 and 96 kHz).
 *   A stretch longer than 4 s is divided into segments of equal length, where the neighbours crossfade over 1 s (MS1-4 a,
 *   `kSympatheticMaxS`, `kSympatheticFadeS`): without a pedal a window would otherwise extend over the whole piece. The
 *   system is linear: the sound of a window is the response to the forces of all tones as far as they act within it, on
 *   through the later damper positions until it stays 80 dB below its peak for 0.5 s (MS1-1 a,
 *   `kSympatheticEndDb`); the sum over the windows is the sound of the whole except for this remainder (measured −84 dB
 *   relative to the sympathetic resonance, −91 dB relative to the tone).
 * - A string is **open** (UF8 a) as long as the sustain pedal is pressed or its key is held — held means as in the planning
 *   without sustain (`heldUntil`: the note and what sostenuto catches) —, from `undampedFrom` on always.
 * - **The name** (`with:`) carries everything the sound depends on: the instrument, for each tone its name, its
 *   position, its end (the next stroke of the same voice cuts it) and its factor (remainder of the velocity level times
 *   volume of the pattern), plus the stretches of the strings the window can excite until it has decayed
 *   (`core::hammer::SympatheticResonance::reach`). Times in samples of the calculation (6 kHz) from the start of the
 *   window — the name does not depend on the output rate nor on the placement in the loop; the tone cache remembers it
 *   under rate and fingerprint of the instrument like a tone. An edit recomputes only the windows whose name changes.
 * - **The forces** of the tones (at 6 kHz, in units of `kHammerForceReference`) are stored in the tone cache by
 *   `renderTone` when it computes each tone (`storeForce`); if one is missing, the window computes the tone (`forceFor`).
 * - **In the procedure** (`plane`) a window is a voice with one stroke at the start of the window that does not cut itself
 *   (like a frozen waveform), with fader, volume of the loop, bus, expression and pan of the clip of its first tone. Its
 *   tail extends beyond the end of the pass into the next one.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "loop/Info.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include "InstrumentModels/hammer/SympatheticResonance.hpp"

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace lumi::loop
{

struct SoundboardInSound;
struct Instrument;
struct Layer;

/// The limits of the windows lie on this grid (samples at 6 kHz): 20 ms.
inline constexpr std::int64_t kSympatheticGrid = 120;
/// A window sounds at most this long after the end of its forces (like a tone, `kToneMaxSeconds`).
inline constexpr double kSympatheticTailMaxS = 30.0;
/// A window ends when its pressure stays this far (dB) below its peak for 0.5 s (MS1-1 a: 198 instead of 320 MB for the
/// Nocturne Op. 9 No. 2, remainder −84 dB relative to the sympathetic resonance). Part of the sound revision: whoever
/// changes it increments `kSoundRevision`.
inline constexpr double kSympatheticEndDb = 80.0;

/// MS1-4 a (S304): no stretch of a window is longer (s) — a longer one between two pedal presses is divided into
/// segments of equal length. Otherwise a window without a pedal extends over the whole piece, and the start waits for
/// it (Etude 31 s).
inline constexpr double kSympatheticMaxS = 4.0;
/// Two segments crossfade for this long (s) at such a division: the weights of their forces add up to 1, the sum stays the
/// same, and none starts or ends with a jump. At most half of `kSympatheticMaxS` (the shortest segment). Both are part of
/// the sound revision.
inline constexpr double kSympatheticFadeS = 1.0;

/// The prefix of the names: `with:`.
[[nodiscard]] bool isSympatheticSound(const QString& sound);

/// A tone in a window: times in samples at 6 kHz from the start of the window.
struct SympatheticTone
{
    QString tone;               ///< its name (`toneSound`)
    std::int64_t from = 0;       ///< its stroke (negative before the window)
    std::int64_t to = 0;      ///< its force acts in the window up to here (end of the window, cut of the voice)
    double factor = 1.0;       ///< remainder of the velocity level times volume of the pattern

    [[nodiscard]] bool operator==(const SympatheticTone&) const = default;
};

/// A window as described by its name.
struct SympatheticWindow
{
    QString instrument;
    std::int64_t end = 0;  ///< it computes up to here (`reach`)
    std::vector<SympatheticTone> tones;
    /// MS1-4 a: the crossfade with the neighbour at a division without a pedal press — the forces rise in [0, fadeIn)
    /// from 0 to 1 and fall from `fadeOutFrom` on within `fadeOut` samples from 1 to 0; 0 = hard limit (at every pedal
    /// press).
    std::int64_t fadeIn = 0;
    std::int64_t fadeOutFrom = 0;
    std::int64_t fadeOut = 0;
    /// per key with a damper whose string it can excite, its stretches in [0, end)
    std::vector<std::pair<int, std::vector<core_models::hammer::OpenStretch>>> open;

    [[nodiscard]] bool operator==(const SympatheticWindow&) const = default;
};

[[nodiscard]] QString sympatheticSound(const SympatheticWindow& window);
[[nodiscard]] bool parseSympatheticSound(const QString& sound, SympatheticWindow& window);

/// The layer whose tones cause sympathetic resonance: the first enabled core layer `hammerString` with a body that exists;
/// −1 = none.
[[nodiscard]] int sympatheticLayer(const Instrument& instrument);
/// The info for an instrument; empty without `sympatheticLayer`.
[[nodiscard]] std::optional<SympatheticInfo> sympatheticInfo(const Instrument& instrument);
/// The model of a layer (remembered under the fingerprint of its values and its body); nullptr if it is not a
/// `hammerString` with a body.
[[nodiscard]] std::shared_ptr<const core_models::hammer::SympatheticResonance> sympatheticModelFor(const Layer& layer);
/// The body for the sympathetic resonance: the modes of the file, the vertical mode-shape value, the radiation to the
/// listening points left and right of the sound (`SoundboardInSound::left`, `right`).
[[nodiscard]] core_models::hammer::SympatheticBody sympatheticBodyFrom(const SoundboardInSound& noiseFloor);

/// A window as `plane` needs it.
struct PlannedSympatheticResonance
{
    QString name;
    std::int64_t bar = 0;   ///< the start in the pass, samples at 6 kHz (a multiple of `kSympatheticGrid`)
    std::size_t clip = 0;    ///< the clip of its first tone in the channel
};

/// The windows of a channel (see header). None without info or without an instrument that resonates. The tones of frozen
/// clips excite as well; a window whose first tone lies in a frozen clip is dropped (it is contained in its waveform). If a
/// clip carries `LoopClip::sympatheticResonanceInLoop` (the version of a clip, FZ8 a), these windows apply without planning
/// anew. `horizonDb`: down to which level of a string its stretches get into the name (`reach`); the planning uses the
/// default −120 dB, a measurement case compares others.
/// `maxS`: the longest stretch of a window (MS1-4 a); 0 = no limit (measurement case and test only).
[[nodiscard]] std::vector<PlannedSympatheticResonance> sympatheticResonanceInChannel(const Loop& loop, std::size_t channel, const InstrumentLookup& strings,
                                                                     const Frozen& frozen = {},
                                                                     double horizonDb = core_models::hammer::kSympatheticThresholdDb,
                                                                     double maxS = kSympatheticMaxS);

/// Store the force of a tone at 6 kHz (from `renderTone`): `mono` at `rate` in units of `kHammerForceReference`, from the
/// onset `onset` (frames) of the layer on. Only for the layer `sympatheticLayer`.
void storeForce(const Instrument& instrument, const ToneSpec& tone, int rate, std::span<const float> mono, std::int64_t onset);

/// As long as it lives, `storeForce` on this thread takes this fingerprint of the instrument (`instrumentFingerprint`)
/// instead of building it anew per tone (which reads the whole instrument as JSON). Whoever computes tones of an instrument
/// and already knows the fingerprint (the tone job) puts it around `renderTone`.
class ForceFingerprintOnThread
{
public:
    explicit ForceFingerprintOnThread(const QByteArray& fingerprint);
    ~ForceFingerprintOnThread();
    ForceFingerprintOnThread(const ForceFingerprintOnThread&) = delete;
    ForceFingerprintOnThread& operator=(const ForceFingerprintOnThread&) = delete;

private:
    const QByteArray* m_before = nullptr;
};
/// The force of a tone at 6 kHz (mono in `Sound::data`) from the tone cache — otherwise the tone is computed (and
/// stored as a tone). nullptr = the instrument does not let it cause sympathetic resonance.
[[nodiscard]] std::shared_ptr<const Sound> forceFor(const Instrument& instrument, const QByteArray& fingerprint, const QString& tone, int rate);
/// The sound of a window at `rate` (stereo, in units of `kSoundPressureReference`, times volume of the instrument and
/// pan of the layer). `fingerprint` = `instrumentFingerprint(instrument)`. Empty without `sympatheticLayer`.
/// `silenceDb`: the calculation ends when the pressure stays this far below its peak over 0.5 s (the planning uses
/// `kSympatheticEndDb`, a measurement case compares others).
[[nodiscard]] Sound renderSympatheticResonance(const Instrument& instrument, const QByteArray& fingerprint, const SympatheticWindow& window, int rate,
                                        double silenceDb = kSympatheticEndDb);

}  // namespace lumi::loop
