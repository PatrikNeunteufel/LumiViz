/**
 * @file BrassTuning.hpp
 * @brief Measuring and tuning at the `lipReed` core (family 7): pitch, speaking and cup fluctuation of a
 *        brass instrument, the tuner (Instrumente_IC_Konzept.md 34m-2, 34m-3, IK2-2 a, IK2-11 a)
 *
 * Taken over from IC `rechnung/klassen/07_lippe_rohr/Brass.cpp` (original under `harvest/`), the measuring part of
 * `simulate` verbatim: IC measured in the core (`BlechMessung`), here `InstrumentMeasure` measures on the inner
 * quantities of the core (`BrassInner`, IK2-2 a) — the fluctuation as peak-to-peak of the cup pressure in the last
 * fifth of the hold over the blowing pressure (at least 1 Pa), the pitch with YIN (B2, 25 … 2000 Hz) as the median of
 * the voiced frames in the held part of the last note (from 0.1 s after its start, from half of the hold at the
 * earliest, at least 0.1 s, more than half voiced) at the output before reference and fade-out.
 *
 * **The tuner of algorithm version 2** (34m-7d, S270; after the probes S252 `umfang_posaune`, `trompete_sw2`,
 * `umfang_alphorn`, derivation `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §8–§10), per playable key
 * on the pool, from the untuned performance (the tuned curves have no effect here):
 *
 * 1. **Register and slide or fingering** from the linear analysis (`BlowingThreshold`) on the impedance the lip sees in the
 *    core (`impedanceInCore`), lip frequency in steps of 0.2 %: with a slide, a grid of 22 slide positions, per peak the
 *    position at which its valley (smallest threshold) lies on the key, the shortest wins, readjusted once; if no valley
 *    carries the key, the slide at its stop (§9.2). With valves, the fingering of the key (`Key::grip`, LR22 a
 *    standard fingerings), the register being the peak with the nearest valley; without either (alphorn) likewise.
 * 2. **The place:** where the tone at the threshold lies on the key, otherwise the valley; it spans the map.
 * 3. **Lip per strength in the map**, not with a secant (§10.1: the secant failed on the trumpet). First the
 *    mf with a blowing pressure of 2.06 times the analysis threshold at each lip; **the threshold S of the key is the
 *    one at the tuned mf lip (BS2 a, Patrik S270; reads LR14 a "at the tuned tone" like the probe `trompete_sw2`)**,
 *    then pp and ff with 1.25 / 3.4 · S fixed (the core knows one threshold per key). Lip frequency in steps of 0.5 %
 *    from the place to the valley, 4 % beyond on each side (without a place on the key, 12 % below the valley), run of
 *    4 s (below 300 Hz 6 s, alphorn 12 s) without a push; the best point is the steady tone of the right register (±60
 *    cents, swing above half the blowing pressure, the window of the last 0.6 s against the one 1.2 s earlier within 3
 *    %) nearest to the key, then refined twice, linear in cents, between it and a neighbor with a change of sign. The
 *    pianissimo is thus tuned on its own (§9.5: with a fixed lip the tone drifts near the threshold). **BS3 a (Patrik
 *    S274):** the chosen point is additionally played the way the app plays it (tone start of LR16 a: the lip starts at
 *    its opening); if it does not hold within ±10 cents there, the next steady point by closeness to the key that does
 *    is used (on the alphorn the pp lip of key 66 lay on the edge of the register, probes
 *    `docs/modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md` §5).
 * 4. **End of the characteristic curve** (new curve `blowingEnd`): above the mf, on the grid 2.25 … 10 · S (at most 32 kPa)
 *    with the lip as in the tone between the tuned strengths, the first falloff — the tone does not hold or the A-weighted
 *    level drops by more than 3 dB (§9.7 item 5: the end is the first falloff); the last blowing pressure before it is
 *    stored. If it lies below 3.4 · S, ff is tuned there (LR17 a).
 *
 * **Register with two oscillations (34m-10g-2d, S292):** on the fixed bore (trumpet, alphorn) the tone also lies below
 * its peak; if the second oscillation is on, it counts there towards the nearest peak instead of the one below
 * (otherwise the tuner took the second register for the third natural tone on the alphorn). With a slide it stays with
 * the peak below: the valley below the peak is 2–7 LU softer there, and the slide chooses the position. If the tone at
 * the threshold jumps across the key, the map is spanned by the point of the register whose tone is nearest to the key.
 *
 * **34m-10g-2d (S292), both without effect as long as the performance's fields are 0:** with
 * `BrassPerformance::pressureMaxPa` (BF2 a, 25 kPa) no blowing pressure lies above it — mf and ff are tuned there at
 * most, the end of the characteristic curve lies there at most, its last point at the cap. With `slideExtra` /
 * `slidePositionCent` the slide is made longer starting from the valley of the threshold, as long as S on the key rises
 * by at most this share and the tone lies at most this far above the peak: with two oscillations S is almost flat
 * around the valley, while the level changes there by 2–3 LU per 5–10 cents.
 *
 * The report per key (`BrassKeyReport`) carries what measurement case 34m-7d checks against §9 and §10.
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/brass/Brass.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace lumi::measure
{

/// What IC `BlechMessung` measured on the tone.
struct BrassTone
{
    double playingHz = 0.0;  ///< the pitch of the last note in the held part (YIN)
    bool isOscillating = false;
    /// peak-to-peak of the cup pressure in the last fifth of the held part, relative to the blowing pressure — the
    /// threshold (tuner) requires 0.3: below that there is only a small remainder, no tone
    double cupFluctuation = 0.0;
};

/// Measures a computed tone from its inner quantities as IC does: `a` and `frames` as in the calculation.
[[nodiscard]] BrassTone measureBrassTone(const core_models::brass::BrassInner& inner, const core_models::brass::BrassStroke& a, std::int64_t frames);

/// Compute a tone (`computeBrassTone`) and measure it; with `tone`, also the tone itself.
[[nodiscard]] BrassTone measureBrass(const core_models::brass::BrassPerformance& performance, const core_models::brass::BrassStroke& a, std::int64_t frames,
                                  std::vector<float>* tone = nullptr);

/// The same with a given controller (`computeBrassToneControlled`) — the tuner's path.
[[nodiscard]] BrassTone measureBrassControlled(const core_models::brass::BrassPerformance& performance, const core_models::brass::BrassStroke& a,
                                           const core_models::brass::BrassController& st, std::int64_t frames, std::vector<float>* tone = nullptr);

/// The tuned curves of a performance (evidence level *calculation*, one point per playable key).
struct BrassTuning
{
    core_models::Curve lip;       ///< `lipRatio` (mf)
    core_models::Curve lipSoft;  ///< `lipRatioPp`
    core_models::Curve lipLoud;   ///< `lipRatioFf`
    core_models::Curve tension;         ///< `slideExtension`
    core_models::Curve threshold;    ///< `blowingThreshold`
    core_models::Curve end;        ///< `blowingEnd`
    core_models::Curve opening;       ///< `lipOpening` (LR16 a new, S271)
    core_models::Curve openingSoft;  ///< `lipOpeningPp`
    core_models::Curve openingLoud;   ///< `lipOpeningFf`
    core_models::Curve tail;      ///< `releaseTime` (BW4 a)
    std::vector<core_models::Curve> strengthPerLevel;  ///< `strengthAtLevel2` … `strengthAtLevel20` (BD1 a, S272)
    core_models::Curve dynamics;                      ///< `dynamicRange` (BD3 a)
    core_models::Curve lipShare;                 ///< `lipPitchShare` (ST1-2 a, S282)
};

/// ST1-2 a (S282): how far the lip is shifted for measuring the share (± cents) — fixed, so that the share does not
/// depend on the table of the spread; close to its values (6.7 … 14 cents).
inline constexpr double kLipShareMeasurementCent = 10.0;
/// ST1-2 a (S282): the share of a lip offset in the played tone at one key — the sustained tone at mf (expression
/// 0.5, held like `sustainedToneLevel`) with *lip* at ±`kLipShareMeasurementCent`, the pitch close to the target
/// (`pitchNear`) over the last 1 s; played cents per cent. If no tone is steady: 1 (as without tuning).
[[nodiscard]] double lipShare(const core_models::brass::BrassPerformance& performance, int note);
/// … as the curve `lipPitchShare` over the keys `onlyKeys` (empty: every playable one), on the pool.
[[nodiscard]] core_models::Curve lipShareCurve(const core_models::brass::BrassPerformance& performance, const std::vector<int>& onlyKeys = {});

/// What the tuner finds at one strength of a key.
struct BrassStrengthReport
{
    bool isSteady = false;        ///< a steady tone of the right register was found
    double pressurePa = 0.0;
    double lip = 0.0;        ///< f_L / Zielton
    double cent = 0.0;         ///< against the target tone
    double levelDbA = -200.0;  ///< at 1 m, A-weighted, from the partials of the radiated pressure
    double halfS = -1.0;       ///< time to half the swing (from rest)
    double opening = 0.0;     ///< LR16 a (new): largest opening of the lip in the steady state above the rest gap
    int positions = 0;           ///< points of the map with a steady tone of the right register
    int within = 0;         ///< of these within ±10 cents
    int runs = 0;
};

/// What the tuner finds per key (for measurement case 34m-7d).
struct BrassKeyReport
{
    int note = 0;
    double targetHz = 0.0;
    int peak = 0;            ///< the register (1 = the first peak of the impedance)
    double extraM = 0.0;      ///< slide position or fingering
    bool placeOnTone = false;    ///< the tone at the threshold reaches the key (otherwise starting from the valley)
    double valleyCent = 0.0;      ///< the tone in the valley against the key
    double thresholdPa = 0.0;   ///< 0: the register does not speak
    double endPa = 0.0;
    double endFactor = 0.0;      ///< the blowing pressure of the first falloff (or the last one checked) in multiples of S
    std::string endReason;
    std::array<BrassStrengthReport, 3> strength;  ///< pp, mf, ff
    double tailS = 0.0;   ///< BW4 a: release tail after the end of the hold in pp (without pp: mf) down to −60 dB
    double seconds = 0.0;
};

/// Tunes a performance over its playable keys (see header; `onlyKeys` not empty: only these); the tuned curves
/// in `performance` have no effect here.
/// The level of a key's sustained tone at one expression (BD2 a): K-weighted at 1 m over the last 0.6 s, held
/// like the guard (12 s on the modal resonator, otherwise 6 s below 300 Hz, 4 s above), from the tuned curves of
/// `performance`.
[[nodiscard]] double sustainedToneLevel(const core_models::brass::BrassPerformance& performance, int note, double expression);

[[nodiscard]] BrassTuning brassTuning(const core_models::brass::BrassPerformance& performance, const std::vector<int>& onlyKeys = {},
                                          std::vector<BrassKeyReport>* report = nullptr);

/// The tuner of the `lipReed` core.
[[nodiscard]] Tuner brassTuner();

}  // namespace lumi::measure
