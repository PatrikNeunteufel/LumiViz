/**
 * @file ReedTuning.hpp
 * @brief Measuring and tuning at the `freeReed` core (family 10): pitch, speaking, loudness and attack transient of a reed,
 *        f₀ per note at the middle pressure (Instrumente_IC_Konzept.md 34j-2, 34j-3, 34j-6, IK2-2 a, IK2-11 a, ZV5 a)
 *
 * **Measuring at the key** (34j-6, the measurement chain of the test bench S190 `docs/modellierung/zunge/proben/
 * 2026-11-11_S190_pruefstand.cpp`): one reed alone, held for 1 s, computed for 1.2 s, 48 kHz, wind up to the pressure in
 * 20 ms. Pitch from the rising zero crossings of the displacement around its center in the last quarter of the hold;
 * amplitude is half the span there; "speaks" = amplitude ≥ ¼ of the rest position and grown by no more
 * than 10 % against the quarter before; loudness of the sound (ρ/(4π)·dU/dt) over the last 0.4 s of the hold with
 * `AudioCore` (momentary after BS.1770, mono); attack transient = first 5 ms block with the peak ≥ −5 dB of the final
 * envelope (the peak of the last 50 blocks), rise from −50 dB.
 *
 * **Tuner** (34j-6, ZV5 a): per note f₀ in at most six rounds such that the reed plays on the note at the middle pressure
 * `windCenter(performance)` (to 0.05 cent; start 1.02 · f, it oscillates "somewhat below" f₀) — like the
 * test bench. If it does not speak there, it keeps the last value and the note is listed in `muted`. Then, where the
 * performance bends through the valve (ZV7 a, ZV8 a), the bend per note: the pitch against open at the openings 2^(−k/4),
 * k = 1 … 7, and the limit (the smallest opening that still speaks, in at most 12 bisections to 1 %); without a bend
 * flat curves (0 cents, limit 1). Per note on the pool (`core::parallelJe`). In a second round, with the
 * tuned f₀ of all notes (the tone of a key computes the reeds of its footages), per key on the whole tone velocity level →
 * strength (ZV10 a, `measureDynamics`) and the release tail (ZV11 a, ZV13 a: the longest over six hold durations and three
 * strengths, `measureTail`). Up to algorithm version 1 (IC `tune`, J69)
 * it tuned one pressure window per note.
 *
 * **Measuring like IC** (34j-2, J68): `measureReedTone` — pitch with YIN (B2, 30 … 3000 Hz) as the median of the voiced
 * frames from half of the hold to its end, attack transient (B5) over the hold; for the cases from IC `test_zunge`.
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/Dynamics.hpp"
#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/reed/Reed.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace lumi::measure
{

/// What IC `ReedMeasurement` measured on the tone of a reed.
struct ReedTone
{
    double playingHz = 0.0;
    bool isOscillating = false;      ///< more than half of the frames voiced — also possible on muted tones (S188)
    double amplitudeRel = 0.0;  ///< from the core (`reedTip`)
    double attackTransientS = 0.0;
};

/// Measures the tone of a reed (`computeOneReed`, without reference) like IC: `holdS` and `rate` from the stroke.
[[nodiscard]] ReedTone measureReedTone(std::span<const double> tone, double holdS, int rate, double amplitudeRel);

/// Compute a reed with f₀ at its pitch and measure it like IC; with `tone`, also the tone itself.
[[nodiscard]] ReedTone measureOneReed(const core_models::reed::ReedPerformance& performance, double f0, int reedNote, const core_models::reed::ReedStroke& a,
                                       std::int64_t frames, std::vector<double>* tone = nullptr);

/// The first reed of the tone: the first course of the side (bass below `bassAb`), measured as in IC.
[[nodiscard]] ReedTone measureFirstReed(const core_models::reed::ReedPerformance& performance, const core_models::reed::ReedStroke& a, std::int64_t frames);

/// A reed at the key with the measurement chain of the test bench (see header).
struct ReedKey
{
    bool speaks = false;
    bool isGrowing = false;     ///< grown by more than 10 % in the last quarter
    double hz = 0.0;          ///< 0 = fewer than three zero crossings
    double lufs = -200.0;     ///< momentary over the last 0.4 s of the hold
    double speakS = -1.0;       ///< up to −5 dB of the final envelope
    double riseS = -1.0;   ///< −50 → −5 dB
    double ampPerLength = 0.0;   ///< amplitude / length
    double ampPerRest = 0.0;     ///< amplitude / rest position
};
[[nodiscard]] ReedKey measureReedKey(const core_models::reed::ReedPerformance& performance, double f0, int reedNote, double pressurePa,
                                           double valveFactor = 1.0);

/// f₀ of a reed such that it plays on its note at the pressure (see header); `speaks` is false if it does not speak there.
[[nodiscard]] double tuneReed(const core_models::reed::ReedPerformance& performance, int reedNote, double pressurePa, bool* speaks = nullptr);

/// The tuned curves of a performance, with evidence level *calculation*, and the notes that do not speak at the middle
/// pressure.
struct ReedTuning
{
    core_models::Curve naturalFrequency;                  ///< `reedFrequency`
    std::vector<core_models::Curve> bendCentPerStep;   ///< `bendStep1` … `bendStep7`
    core_models::Curve bendLimitOpening;             ///< `bendLimitOpening`
    core_models::Curve bendLimitCent;                 ///< `bendLimitCent`
    std::vector<core_models::Curve> strengthPerLevel;    ///< `strengthAtLevel2` … `strengthAtLevel20`
    core_models::Curve dynamics;                        ///< `dynamicRange` (BD3 a)
    core_models::Curve tail;                      ///< `releaseTime`
    std::vector<int> muted;
};

/// The loudness of the whole tone of a key (all courses, casing, reference) at one strength: held for 1 s, momentary
/// over the last 0.4 s of the hold (ZV10 a; the quantity of finding S188 and measurement case S191).
[[nodiscard]] double toneLoudness(const core_models::reed::ReedPerformance& performance, int note, double strength);

/// Velocity level → strength and dynamics of a key (ZV10 a, BD3 a) on `toneLoudness` — the shared measurement
/// `Dynamics.hpp`.
[[nodiscard]] Dynamics measureDynamics(const core_models::reed::ReedPerformance& performance, int note);

/// The release tail of a note after the wind (ZV11 a, ZV13 a): the whole tone at one hold duration and strength; from
/// the end of the wind until every 5 ms block (mean of the energy) stays 60 dB below the loudest block of the same note
/// — even if the reed still grows after the wind —, in seconds. Computed for 8 s after the wind; if that is not enough,
/// twice as long, at most 32 s.
[[nodiscard]] double measureTail(const core_models::reed::ReedPerformance& performance, int note, double holdS, double strength);
/// The hold durations and strengths over which the release tail of a key is tuned (ZV13 a).
inline constexpr double kTailHold[] = {0.1, 0.25, 0.5, 1.0, 2.0, 4.0};
inline constexpr double kTailStrengths[] = {0.0, 0.5, 1.0};
/// The release tail of a key (`releaseTime`, ZV13 a): the longest over `kTailHold` × `kTailStrengths`.
[[nodiscard]] double measureTail(const core_models::reed::ReedPerformance& performance, int note);

/// The bend of a reed at the pressure (ZV8 a): measured against open at the openings `bendStep(k)`, the limit (last
/// opening that speaks) bracketed to 1 %; cents ≤ 0, below the limit the value at the limit.
struct ReedBend
{
    std::vector<double> centPerStep;
    double limitOpening = 1.0;
    double limitCent = 0.0;
};
[[nodiscard]] ReedBend measureBend(const core_models::reed::ReedPerformance& performance, double f0, int reedNote, double pressurePa);
/// Tunes a performance over its key range `noteMin` … `noteMax`; the tuned curve in `performance` has no effect here.
[[nodiscard]] ReedTuning reedTuning(const core_models::reed::ReedPerformance& performance);

/// The check quantity "every key covers the wind range" (34j-6): per note `noteMin` … `noteMax` the reed of this
/// pitch with the tuned f₀ at `windMinPa`, at the middle pressure and at `windMaxPa` (the reeds of the footages
/// lie within the key range and are thus checked as well).
struct ReedWindRange
{
    std::vector<int> notes;
    std::vector<ReedKey> min, center, max;  ///< je Note
};
[[nodiscard]] ReedWindRange measureWindRange(const core_models::reed::ReedPerformance& performance);

/// The tuner of the `freeReed` core.
[[nodiscard]] Tuner reedTuner();

}  // namespace lumi::measure
