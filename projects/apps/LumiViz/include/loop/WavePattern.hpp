/**
 * @file WavePattern.hpp
 * @brief Loop: the specs of a wave pattern — an audio file as the third kind of
 *        pattern (docs/audio/Loop_Konzept.md §4p, stage 15b; decisions Patrik
 *        S168: WV1 a to WV9 a, SK15-1 a)
 *
 * A wave pattern plays an **excerpt** of its file without modifying the file
 * (WV3 a): `start`/`end` in seconds of the file, the **placement** `offset` in steps from
 * the start of the pattern (also negative — a pickup). In addition gain and fades, a
 * **reference tempo** with *Follow tempo* (WV1-1 a), the method for duration and pitch
 * (WV6 a), the **Autotune** lane of target notes (WV4 a, WV9 a) and, after *Bounce*, the
 * **origin** (WV7 a).
 *
 * Length (`Pattern::bars`) and the lanes Expression and Pitch (`Pattern::timeLanes`)
 * are on the pattern as for an instrument. Only the model is here — how it
 * sounds is computed by stage 15c. No Qt widget, no audio engine.
 *
 * `Waveform` is already the name of the computed wave of a clip in the loop (Freeze); hence
 * `WavePattern`.
 */
#pragma once

#include <QString>

#include <memory>
#include <vector>

namespace lumi::loop
{

struct Loop;

/// A wave pattern carries at most this many bars (WV3 a, chosen by Claude); the
/// other patterns keep `kBarsMax`.
inline constexpr int kWaveBarsMax = 512;
/// Gain and fades (chosen by Claude, S168): gain like the fader of a channel.
inline constexpr double kWaveGainMinDb = -60.0;
inline constexpr double kWaveGainMaxDb = 24.0;
inline constexpr double kWaveFadeMaxMs = 10000.0;
inline constexpr double kWaveLeadMaxS = 1.0;
/// Autotune: Strength 0 … 1, Speed (the time to reach the target tone) 0 … 500 ms, at most this
/// many sections (chosen by Claude, S168).
inline constexpr double kAutotuneSpeedMaxMs = 500.0;
inline constexpr int kAutotuneSectionsMax = 4096;
/// The target tone of a section: a MIDI number and cents beside it, up to half a
/// semitone (chosen by Claude, S169 — further would be the neighboring tone).
inline constexpr int kAutotuneCentMax = 50;

/// The method for duration and pitch (WV6 a, *Pitch method*): *General*
/// (Signalsmith Stretch, any material) or *Voice* (TD-PSOLA, monophonic singing).
enum class PitchKind : int
{
    General = 0,  ///< *General* — the default
    Voice = 1,     ///< *Voice*
};

/// The musical key by which *Detect notes* suggests target notes (WV4 a): a root note and
/// a scale — or chromatic (every semitone is a target).
enum class Scale : int
{
    Chromatic = 0,
    Dur = 1,
    Minor = 2,
};

/// A section of the Autotune lane (WV4 a): from `start` to `end` (seconds of the file)
/// it pulls the sung pitch toward the target tone.
struct AutotuneSection
{
    double start = 0.0;
    double end = 0.0;
    int targetPitch = 60;  ///< MIDI number, 0 … 127
    int targetCent = 0;    ///< −`kAutotuneCentMax` … `kAutotuneCentMax`
    double strength = 1.0;  ///< Strength 0 … 1
    double speedMs = 0.0;  ///< Speed 0 … `kAutotuneSpeedMaxMs`

    [[nodiscard]] bool operator==(const AutotuneSection&) const = default;
};

/// The Autotune lane of a wave pattern: the musical key, the defaults for new sections
/// and the sections. Without a section the tone sounds as sung.
struct Autotune
{
    int rootNote = 0;  ///< 0 = C … 11 = H
    Scale scale = Scale::Chromatic;
    /// The default on the pattern for new sections (chosen by Claude: 100 % and 20 ms —
    /// pulled, but without a jump).
    double strength = 1.0;
    double speedMs = 20.0;
    /// After `sanitizeAutotune` sorted by start, without overlap, at most
    /// `kAutotuneSectionsMax`.
    std::vector<AutotuneSection> sections;

    [[nodiscard]] bool operator==(const Autotune&) const = default;
};

/// The origin after *Bounce* (WV7 a): the original clip as a small loop in the layout
/// of an `.lvclip` (Exchange.hpp) — one channel with one clip from bar 0 and its pattern.
/// Empty = no origin. Two origins are equal if their loops are equal.
class Origin
{
public:
    Origin() = default;
    explicit Origin(Loop clip);

    [[nodiscard]] bool empty() const { return !m_clip; }
    /// The small loop; only valid if not `empty`.
    [[nodiscard]] const Loop& clip() const { return *m_clip; }

    [[nodiscard]] bool operator==(const Origin& other) const;

private:
    /// Shared and immutable: a pattern is copied often (undo, exchange), the
    /// origin is never changed, only replaced.
    std::shared_ptr<const Loop> m_clip;
};

/// What a wave pattern carries besides length and lanes ("Was festliegt", §4p).
struct WaveSpec
{
    /// The audio file, referred to like a sample layer (WV2 a): `user:<name>`, `lib:<name>`,
    /// otherwise a path (absolute). Empty = no file, the pattern is silent.
    QString file;
    double start = 0.0;  ///< Seconds of the file, from 0
    double end = 0.0;   ///< Seconds of the file; 0 = to the end
    /// The placement in steps from the start of the pattern, with fraction, also negative (a
    /// pickup, audible from the start of the pattern).
    double offset = 0.0;
    /// Since 36-9d (BO38 a): the beat lies so many seconds behind `start` in the file; what is before it sounds before the
    /// start of the pattern. Set by *Bounce* for a clip whose tones begin early (a section), otherwise 0.
    double leadS = 0.0;
    double gainDb = 0.0;     ///< `kWaveGainMinDb` … `kWaveGainMaxDb`
    double fadeInMs = 0.0;   ///< 0 … `kWaveFadeMaxMs`
    double fadeOutMs = 0.0;  ///< 0 … `kWaveFadeMaxMs`; also cuts at the end of the pattern
    /// The tempo at which the file was played (WV1-1 a): on insertion that of the loop.
    double referenceBpm = 120.0;
    bool followsTempo = false;  ///< *Follow tempo*: stretched to the tempo of the loop
    PitchKind pitchKind = PitchKind::General;
    Autotune autotune;
    Origin origin;

    [[nodiscard]] bool operator==(const WaveSpec&) const = default;
};

/// Clamp the sections to their limits: start from 0, a section without length is removed; sorted by
/// start, the later one starts where the earlier one ends (like clips); target tone,
/// Strength, Speed clamped to their limits; at most `kAutotuneSectionsMax`.
void sanitizeAutotune(Autotune& autotune);

/// Clamp the specs to their limits. `steps` = the length of the pattern in steps — this is how far
/// the placement reaches in both directions (further, nothing would be audible).
void sanitizeWave(WaveSpec& wave, double steps);

/// *Follow tempo* (stage 15j, WV1-1 a): the file plays this much faster — tempo of the loop divided by
/// reference tempo; without *Follow tempo* (or without a tempo) exactly 1. The pitch stays. One second
/// of the file lasts 1 / factor seconds in the pattern; the placement stays in steps.
[[nodiscard]] double waveTempoFactor(const WaveSpec& wave, double loopBpm);

/// What the values are called in a file: `general`/`voice`, `chromatic`/`major`/`minor`.
[[nodiscard]] QString pitchKindName(PitchKind kind);
[[nodiscard]] PitchKind pitchKindFromName(const QString& name);
[[nodiscard]] QString scaleName(Scale scale);
/// An unknown name: chromatic.
[[nodiscard]] Scale scaleFromName(const QString& name);

}  // namespace lumi::loop
