/**
 * @file Freeze.hpp
 * @brief Loop: Freeze — the fingerprint of a clip and the sound revision
 *        (docs/audio/Spielweisen_Konzept.md §4.3/§4.4, stage 30d; decisions F1 a,
 *        F3 a, WX5 a, FZ1 a)
 *
 * A frozen waveform is named after the fingerprint of its clip: when something
 * that goes into the clip changes, a new name results — nothing is ever
 * overwritten, and an Undo finds the old file again (F1 a). The fingerprint covers:
 * the clip with its pattern, its effects and its curve, tempo, swing and
 * grid of the loop — of a tempo lane only the excerpt the clip hears with all
 * repeats, shifted to its start, and with an echo that rings out extending over
 * the tail (SPT-4, TP1-4 a) —, the rate, for each sound its content (the instrument with its
 * sample files and drawings, the sound file) and the **sound revision** of the
 * program. Every reference to a file enters through its **content**, not
 * through location or time (FZ2 a) — so a fingerprint also matches on another
 * computer and after a checkout; the content hash of a file is remembered with location,
 * size and modification time and read anew only after a change. Not included
 * is what stays live — fader and switches of the channel, the volume of the
 * loop, the limiter (F3 a, WX5 a) —, and what makes no sound: tags, names of channel
 * and pattern, the position of the clip in the loop, its marker `frozen` (30f). Identical clips
 * thus share one file.
 *
 * The sound revision grows with every change to the compute core that alters computed
 * tones — otherwise old waveforms would silently keep playing (H3 b). A test ties
 * it to `loop_werte.txt`: if that file changes without the revision
 * growing too, the test fails.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Info.hpp"  // InstrumentLookup (HT5 a); brings StringSets.hpp along

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// The sound revision of the program (F1 a). Increment it when computed tones
/// change (then renew `loop_werte.txt` as well) — and write `werte/klangfassung.txt`
/// anew (`LUMIVIZ_SOUND_VERSION_WRITE=1`).
/// 2 (S153, 31d-7, P7 a): the hammer string computes in two planes, the longitudinal force per string.
/// 3 (S154, 31d-7 B, US4 a): the impulse per string (`impulseSoft`, `impulseLoud`).
/// 4 (S159, HU3-1 c): the hammer after Stulov (mass, p, Q0, hysteresis ε, τ) instead of RT-0425.
/// 5 (S160, HU4-1 a): the low soundboard modes damped after Ege.
/// 6 (S225, VB1 a): the response of the soundboard with its pre-roll before t = 0 (`kSoundboardPreRollS`).
/// 7 (S295, 34m-10h-3, BH1 a): slurred blown notes (Legato, Slide, Soft tongue) sound in one tone.
/// 8 (S296, XB1 a): the expression on brass and reed as strength of the excitation in the tone instead of a level
/// behind it; *breath* below 1 on the velocity level in dB.
/// 9 (S302, 31e-2, MS1 a): the grand piano with a body resonates sympathetically — one sympathetic resonance sound per
/// pedal window. 10 (S304, MS1-4 a): a window of the sympathetic resonance is at most 4 s long, the segments crossfade
/// over 1 s. 11 (S307, 31i-8, LT2 a): the soundboard of the grand piano carries the load of the strings and brakes them.
/// 12 (S323, BO48 a): the tremolo of the bow with the mean speed and the force of the ordinary stroke.
inline constexpr int kSoundRevision = 12;

/// The fingerprint of the clip at `place` for `rate`, as hex (40 characters); empty = the
/// clip does not exist. `strings` as in planning (`instrumentInfo`).
[[nodiscard]] QByteArray clipFingerprint(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// What `clipFingerprint` computes, without the keys of the sounds: the clip alone at bar 0,
/// without tags and names (for tests and for inspection). Empty = the clip does not exist.
/// If the clip gets a control signal (stage 15l, WV5 a), the named channels are included with
/// all their clips, and the clip stays at its bar — its position relative to them is audible;
/// names and ids are fixed (own channel 1, the named ones 2 …). The tones of the strings come from the whole
/// loop (FZ8 a, `clipVersion` with `strings`): where a string is damped in the loop also goes in through the names.
[[nodiscard]] std::optional<Loop> fingerprintVersion(const Loop& loop, ClipPlace place, const InstrumentLookup& strings);

// --- the files (stage 30e; decisions F5 a, FZ3 a) ---------------------------------
//
// One WAV with 32-bit float per fingerprint in the `frozen` folder of the user area, with the
// fingerprint as its name. A cache, not a work: it can be computed again at any time and is not in the
// backup. When the limit is reached, those not played for the longest time go — the
// modification time of a file is its last use (`fetchFrozen` sets it). Only files
// named like a fingerprint (40 hex characters, `.wav`) belong to it.

/// The range of the limit in the Settings (FZ3 a): 0.25 to 256 GB, default 2 GB.
inline constexpr int kFrozenDefaultMb = 2048;
inline constexpr int kFrozenMinMb = 256;
inline constexpr int kFrozenMaxMb = 256 * 1024;

/// The `frozen` folder in the user area; empty = none.
[[nodiscard]] QString frozenFolder();
/// For tests only: a throwaway folder instead of the user area; empty = the real one again.
void setFrozenFolderForTests(const QString& folder);
/// The file for the fingerprint (whether it exists or not); empty = no folder or no fingerprint.
[[nodiscard]] QString frozenFile(const QByteArray& fingerprint);
/// Store a waveform (32-bit float), then the limit applies. false = not written. `lead`: so many frames of it lie before
/// the first beat (36-9d); the file carries them (`audio::WavContent::lead`), Publish with it.
bool storeFrozen(const QByteArray& fingerprint, const std::vector<float>& stereo, int rate, std::int64_t lead = 0);
/// Read the waveform for the fingerprint — it then counts as just played. Empty = none there,
/// or it has a different rate.
[[nodiscard]] std::optional<std::vector<float>> fetchFrozen(const QByteArray& fingerprint, int rate, std::int64_t* lead = nullptr);

/// What `storeFrozenData` did.
enum class FrozenStoreResult : int
{
    Stored,     ///< the file is now stored under the fingerprint
    AlreadyThere,    ///< a readable one was already there — it stays (FP3 a)
    Invalid,  ///< no fingerprint, no readable WAV or a different rate — nothing written
};
/// Store a finished waveform as the bytes of a WAV (Publish, stage 30i, FP3 a): only one
/// that can be read and has the rate `rate`; an existing file stays. Then the limit applies.
[[nodiscard]] FrozenStoreResult storeFrozenData(const QByteArray& fingerprint, const QByteArray& wav, int rate);

struct FrozenStatus
{
    int files = 0;
    qint64 bytes = 0;
};
[[nodiscard]] FrozenStatus frozenStatus();
/// Delete all frozen waveforms; returns the number deleted.
int clearFrozen();
/// Keep to the limit: those not played for the longest time go until everything is below it —
/// even the one stored last, if it exceeds the limit alone. Without an argument the limit from the Settings.
void enforceFrozenLimit();
void enforceFrozenLimit(qint64 limitBytes);
/// The limit from the Settings (`loop/frozenMB`), without an entry the default; clamped.
[[nodiscard]] int rememberedFrozenLimitMb();
/// Remember (clamped; the default is not written) and enforce it at once.
void rememberFrozenLimitMb(int mb);

// --- playing (stage 30f; decisions F3 a, FV1 a, FV2 a) ------------------------------

/// Which clips now play their waveform: each one with the marker `frozen` whose **current**
/// fingerprint exists as a file (FV2 a) — whether it equals the saved one or not; the
/// file then counts as just used. The others play live. A fingerprint that could
/// not be read (`forgetFrozen`) no longer counts until it is stored again.
[[nodiscard]] Frozen frozenOf(const Loop& loop, int rate, const InstrumentLookup& strings);
/// Grows as soon as a waveform is stored, forgotten or cleared (stage 30g): whoever
/// plays frozen clips then plans again — `frozenOf` may answer differently even
/// if the loop has not changed. From any thread.
[[nodiscard]] std::uint64_t frozenRevision();
/// A waveform that could not be read: the file goes (a cache, not a work —
/// F5 a), and until `storeFrozen` stores it again its clip plays live. From any thread.
void forgetFrozen(const QByteArray& fingerprint);
/// Is a frozen waveform from `names` missing among `sounds` (one per name) — could it
/// not be loaded? Then planning must be redone: `frozenOf` no longer names its clip.
[[nodiscard]] bool frozenMissing(const QStringList& names, const Sounds& sounds);

// --- operation (stage 30g; decisions F2 a, F5 a, FV2 a, FZ4 a) -------------------------

/// How a clip stands with Freeze. Only the holder of the job knows about computing ("computing…").
enum class FrozenState
{
    Off,        ///< no marker: live
    Frozen,     ///< the waveform for the current fingerprint exists
    Changed, ///< changed since freezing — the current fingerprint is not the saved one ("frozen · changed"), live
    Missing,      ///< unchanged, but the file is missing (cleared, unreadable, never computed) — to be computed again
                  ///< (F5 a)
};

[[nodiscard]] FrozenState frozenState(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// Set the markers of the clips at `places` to their current fingerprint (*Freeze clip*, FZ4 a).
/// Returns the clips whose waveform for it is missing — they have to be computed.
std::vector<ClipPlace> setFrozenMarkers(Loop& loop, const std::vector<ClipPlace>& places, int rate, const InstrumentLookup& strings);
/// On saving (F2 a): the markers of all frozen clips to their current fingerprint.
/// Returns the clips whose waveform for it is missing.
std::vector<ClipPlace> refreshFrozenMarkers(Loop& loop, int rate, const InstrumentLookup& strings);
/// Remove the markers of the clips at `places` (*Unfreeze clip*); the files stay in the cache.
void removeFrozenMarkers(Loop& loop, const std::vector<ClipPlace>& places);
/// The frozen clips whose file is missing although they are unchanged (`FrozenState::Missing`).
[[nodiscard]] std::vector<ClipPlace> missingFrozen(const Loop& loop, int rate, const InstrumentLookup& strings);

// --- measuring (stage 30h; decisions F4 a, FZ5 a to FZ7 a) ------------------------------

/// The compute time of a clip (FZ6 a): the sum of the measured times of its sounds from the
/// tone cache, in ms — the work on one CPU core. Empty = the clip does not exist, or one of
/// its sounds is not (or no longer) in the cache. Loads and computes nothing.
[[nodiscard]] std::optional<double> clipComputeTimeMs(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// FZ9 a (S259): the compute time of a clip for the hourglass — measured once each of its sounds has a time; before that
/// estimated: the measured ones plus their mean for each missing sound.
struct ClipComputeTime
{
    double ms = 0.0;
    bool estimated = false;
};
/// Empty = the clip does not exist, or none of its sounds has been measured yet. Loads and computes nothing.
[[nodiscard]] std::optional<ClipComputeTime> clipComputeTime(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// S323: a clip and the keys of its sounds in the tone cache.
struct ClipSoundKeys
{
    ClipPlace place;
    std::vector<QString> keys;
};
/// S323: the keys of every clip that is not frozen — they hold as long as loop and instruments stay the same. Whoever
/// asks again and again while sounds are being computed keeps them and calls `computeTimeOf`: planning the clips and
/// fetching their instruments each time held the main thread for half a second in a whole piece.
[[nodiscard]] std::vector<ClipSoundKeys> clipSoundKeys(const Loop& loop, int rate, const InstrumentLookup& strings);
/// The compute time of the sounds with these keys, as `clipComputeTime` gives it.
[[nodiscard]] std::optional<ClipComputeTime> computeTimeOf(const std::vector<QString>& keys);

/// Which number the hourglass shows (FZ6 a with addition, FZ7 a).
enum class FreezeHintKind
{
    Work,  ///< *computing work*: the sum (default)
    Waiting,  ///< *waiting time*: the sum divided by the number of threads computing
};

/// The threshold in the Settings (FZ5 a D): 0.1 to 60 s, default 1 s.
inline constexpr double kFreezeHintDefaultS = 1.0;
inline constexpr double kFreezeHintMinS = 0.1;
inline constexpr double kFreezeHintMaxS = 60.0;

[[nodiscard]] double rememberedFreezeHintS();  ///< `loop/freezeHintS`, clamped
void rememberFreezeHintS(double seconds);       ///< clamped; the default is not written
[[nodiscard]] FreezeHintKind rememberedFreezeHintKind();  ///< `loop/freezeHintWaiting`
void rememberFreezeHintKind(FreezeHintKind kind);

}  // namespace lumi::loop
