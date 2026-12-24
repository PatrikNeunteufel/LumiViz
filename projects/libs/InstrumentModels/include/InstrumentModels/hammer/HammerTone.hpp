/**
 * @file HammerTone.hpp
 * @brief InstrumentModels, core `hammerString`: a tone of the hammer string — modal string, felt hammer, course with
 *        coupled modes, damper (docs/audio/Spielweisen_Konzept.md §4.1, stage 31b; decisions Patrik
 *        S145/S146: HS1 a, HT1 a to HT3 a; here since S175, Instrumente_IC_Konzept.md 34d)
 *
 * Called by the app only through the adapter `HammerCore` (tone core); tests and measurements also call
 * `computeHammerTone` directly.
 *
 * After Bank, Zambon & Fontana 2010: per partial k of the string a damped
 * resonator, excited with b0 = 2/(Lµ) at the strike position, picked up as
 * force at the bridge (w_b,k = kπT0/L); the hammer a mass with the felt after Stulov
 * (HU3-1 c, S159): F = F0·[Δy^p − (ε/τ)·∫Δy^p·e^(−(t−ξ)/τ)dξ], F0 = Q0/(1 − ε) — with
 * ε = 0 the spring F = Q0·Δy^p without hysteresis. The modes are complex poles by
 * impulse invariance — a delay of one sample, no delay-free
 * loop with the hammer. During the contact the calculation runs 32 times
 * finer (`kHammerOversampling`).
 *
 * The course (HT3 a): per partial N ≤ 3 strings, each offset by its
 * detune, coupled through a common bridge — the eigenvalues of
 * A = diag(iω_j − σ_s) − σ_b·J give beating and two-stage decay.
 * Since 31d-7 (P2 a) every string oscillates in two principal directions, rotated by γ against the
 * vertical and detuned by δ; the bridge takes σ_V vertically, σ_H
 * horizontally (`planeModes`, decomposed with `decomposeSmall`).
 *
 * The same call yields the same values. Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentCore/ToneCore.hpp"  // kDamperSteps

#include <complex>
#include <cstdint>
#include <vector>

namespace lumi::core_models::hammer
{

/// How much finer the contact with the hammer is computed. HS-3 a (S187): 32 — with ε close to 1 the fine step must lie
/// below τ0 ≈ 1.7 µs; 8 times (2.6 µs) was off by up to 15 dB at C8, 32 times has converged against 128 times.
inline constexpr int kHammerOversampling = 32;
/// Partials only up to this share of the sample rate.
inline constexpr double kHammerPartialLimit = 0.45;
/// At most this many partials per string.
inline constexpr int kHammerPartialsMax = 400;

// --- the half pedal (S306; HP7-2 a, HP7-3 a;
// docs/modellierung/hammer-saite/2026-12-23_S305_herleitung_halbes_pedal.md) ---
/// How many steps the damper has: 0 rests fully on the string, `kDamperSteps` is free; u = step / `kDamperSteps`.
using core_models::kDamperSteps;
/// While the tone rings on, the share (1 − u)^`kDamperExponent` of the damper loss acts.
inline constexpr double kDamperExponent = 2.5;
/// How long (s) the damper touches the string when it comes from the free position: there the share 1 − u acts
/// (measured at G3, Lehtonen et al. 2009; adopted for all keys: assumption).
inline constexpr double kTouchS = 0.16;

/// From `abFrame` on the damper is at `velocityLevel` (0 … `kDamperSteps`).
struct DamperPoint
{
    std::int64_t fromFrame = 0;
    int velocityLevel = 0;

    [[nodiscard]] bool operator==(const DamperPoint&) const = default;
};

/// The share g of the damper loss at a step: σ + (max(σ, σ_D) − σ) · g; step 0 gives exactly 1, free exactly 0.
[[nodiscard]] double damperShare(int velocityLevel, bool touch);

/// What a tone of the hammer string needs.
struct HammerStrike
{
    int key = 60;          ///< MIDI number — it selects the values of the curves
    double hz = 261.63;      ///< the pitch of the first partial
    int velocityLevel = 0;           ///< velocity level (HK2 a), ≤ 0
    std::int64_t hold = 1; ///< this many samples until the release
    bool damped = true;   ///< does the key have a damper (`undampedFrom`)?
    int rate = 48000;
    // --- from IC (class 1 rest, IC Session 4; IK2-2 a): with the defaults the tone computes bit for bit as without ---
    /// Pedal *Soft* pressed: the hammer velocity times `softFactor` of the table (1 = as without).
    double tempoFactor = 1.0;
    /// Pedal *Practice* pressed: the felt of the moderator in series, Q_m in N/mm^p_m (0 = without).
    double moderatorStiffness = 0.0;
    double moderatorExponent = 2.0;
    /// Pedal *Una corda* pressed (31f, UF11 a): the hammer hits N − 1 strings of the course, the first stays free and
    /// resonates through the bridge; a single string sounds unchanged. The felt stays the same (no numerical value in
    /// the literature, docs/modellierung/hammer-saite/recherche/2026-12-21_S302_halbpedal_unacorda.md).
    bool unaCorda = false;
    /// Half pedal (S306, HP7-2 a): the position of the damper from the release on, ascending by `abFrame`, the first
    /// point at `hold` or before (otherwise its step already applies from `hold`). Empty = step 0 from `hold` on. No effect
    /// if the key has no damper (`damped`).
    std::vector<DamperPoint> dampers = {};
    /// The braking by the body (31i-8, LT2 a; `backReaction`): per partial 1, 2, … how much more it loses in phase at the
    /// bridge, in 1/s; if negative, at most down to the internal loss of the string. Empty = none (the tone bit for bit
    /// as without).
    std::vector<double> braking = {};
    /// How much finer the contact is computed (only for convergence measurements, HS-1 S186; with the default bit for bit
    /// as with `kHammerOversampling`).
    int oversampling = kHammerOversampling;
};

/// A mode of the course at a partial (for tests and measurements): the eigenvalue
/// λ = −α + iΩ in 1/s and its share g in the response at the bridge (Σ g = 1).
struct CourseMode
{
    std::complex<double> lambda;
    std::complex<double> share;
};

/// The modes of the course at a partial (HT3 a): N strings with the angular frequencies
/// `omega`, the loss of each string `sigmaString` and the loss at the bridge
/// `sigmaBridge`. Without detune only the in-phase motion remains.
[[nodiscard]] std::vector<CourseMode> courseModes(const std::vector<double>& omega, double sigmaString, double sigmaBridge);

/// A mode of the course in two planes (31d-7, P2 a): λ, its share g = (c·v)(w·b)/N in the response
/// from the hammer to the bridge (c = b: the vertical share of every position) and `form` — per position 2j + a
/// (string j, principal direction a) the displacement per unit of the state that is excited with g:
/// v_i / (c·v).
struct PlaneMode
{
    std::complex<double> lambda;
    std::complex<double> share;
    std::vector<std::complex<double>> shape;
};

/// Below this share (against the largest of the partial) a mode is dropped (P6 a) — with γ = 0
/// the horizontal ones.
inline constexpr double kPlaneShareMin = 1e-6;

/// The modes of a partial with N strings in two principal directions each (31d-7, P2 a): `omega` the
/// angular frequencies of the first, the second higher by `deltaCent`; the first rotated by `gamma` (rad) against
/// the vertical of the bridge; `sigmaString` the loss of each string, `sigmaV` and `sigmaH`
/// the vertical and horizontal losses at the bridge on the sum. Decomposed with `decomposeSmall`; one
/// string with γ = 0 computes bit for bit like `courseModes`. `excitation` (empty = equal) weights the
/// impulse of the hammer per string, relative to the mean 1 (US2 a, `impulsePerString`).
[[nodiscard]] std::vector<PlaneMode> planeModes(const std::vector<double>& omega, double deltaCent, double gamma,
                                                  double sigmaString, double sigmaV, double sigmaH,
                                                  const std::vector<double>& excitation = {});

/// The modes of a partial as the tone computes them (SZ3 a: also for setting on the model of the modes).
struct PartialModes
{
    int partial = 1;
    double hz = 0.0;     ///< the frequency of the partial
    double sine = 0.0;  ///< sin(kπ·x_H): the strike position
    std::vector<PlaneMode> modes;
};

/// Per partial below the limit of `computeHammerTone` the modes of the course in two planes, from the curves of the
/// string at the key and velocity level of `strike` — the same calculation as in the tone.
[[nodiscard]] std::vector<PartialModes> hammerPartialModes(const HammerString& stringIndex, const HammerStrike& strike);

/// The impulse per string of a course from u (US2 a): with three strings 1 + u : 1 : 1 − u, with two 1 + u : 1 − u;
/// empty with one string or u = 0 (equal impulse).
[[nodiscard]] std::vector<double> impulsePerString(int course, double u);

/// The impulse per string with *Una corda* (31f, UF11 a): like `impulsePerString`, the first string gets nothing; empty for
/// a single string. Which string stays free is not in the model (it knows the detune, not the slot) —
/// the first, the lowest (set by Claude).
[[nodiscard]] std::vector<double> impulseUnaCorda(int course, double u);

/// The minimum detune of the strings of a course with *Una corda*, in cents: without detune an
/// antiphase motion would contribute nothing to the bridge and be dropped, and the hammer would not see it. Far below
/// any audible beating.
inline constexpr double kUnaCordaCentMin = 1e-3;

/// What the hammer sees of a mode with *Una corda*: the mean vertical displacement of the hit strings per
/// unit of the state (`PlaneMode::form`, γ in rad, `course` ≥ 2). Σ share · this number = 1/(N − 1): it sees the
/// mass of N − 1 strings.
[[nodiscard]] std::complex<double> struckDisplacement(const PlaneMode& mode, int course, double gamma);

/// A piece of the free ringing with a fixed share g of the damper (`damperShare`), from `abFrame`.
struct DamperPiece
{
    std::int64_t fromFrame = 0;
    double share = 0.0;

    [[nodiscard]] bool operator==(const DamperPiece&) const = default;
};

/// The pieces of a stroke: free until `hold`, then according to `dampers`. A touch (`kTouchS`) begins where the
/// damper comes from the free position — at the release and when the step falls from free to one below; a change
/// between two steps below free begins none. Equal shares in succession are one piece. The first begins at 0.
[[nodiscard]] std::vector<DamperPiece> damperPieces(const HammerStrike& strike);

/// How long (s) the key sounds at a step of the damper until −60 dB (second stage of the fundamental, without touch) — the
/// measure that `hammerTail` also uses. With it the planning reads how far a contour can still be heard.
[[nodiscard]] double damperReleaseTailS(const HammerString& stringIndex, int key, int velocityLevel);

/// How long the tone rings on after the release, in samples: with a damper
/// until −60 dB under it, without one until −60 dB of the second stage of the fundamental —
/// at most `maxFrames`. With a damper contour the 60 dB fall across its pieces.
[[nodiscard]] std::int64_t hammerTail(const HammerString& stringIndex, const HammerStrike& strike, std::int64_t maxFrames);

/// What happens at the strike (for tests and measurements against the literature).
struct HammerMeasurement
{
    double contactS = 0.0;       ///< how long the hammer was in contact (from the first to the last pressure)
    double forcePeakN = 0.0;   ///< the largest force between hammer and string
    /// The largest displacement of a string in the first 30 ms, searched at nine positions
    /// (L/10 … 9L/10), in m.
    double displacementPeakM = 0.0;
    /// Only for measuring (HS-2, S187): with `true` the force between hammer and string is recorded in `forceN` per
    /// fine step (`1/(rate·oversampling)`), from the first step to the end of the contact.
    bool withForceContour = false;
    std::vector<double> forceN;
};

/// Compute a tone: `frames` samples into one side (mono), the value in
/// units of `kHammerForceReference` newtons at the bridge; ends at zero. With
/// `measurement` it is recorded what happens at the strike.
void computeHammerTone(const HammerString& stringIndex, const HammerStrike& strike, std::vector<float>& mono, std::int64_t frames,
                     HammerMeasurement* measurement = nullptr);

/// The force at the bridge that is output as 1 (set by Claude; the level
/// of the instrument is tuned by stage 31h).
inline constexpr double kHammerForceReference = 200.0;

/// The sound pressure that is output as 1 with a soundboard, in Pa (PG1 a, the same for all
/// bodies). Measured in the measuring part of 31c-7 (S150, `test_LoopKoerperKlang`): the loudest tone of the
/// Steinway D at velocity level 0 (key 90, held for one second) reaches a peak of 48.8 Pa at the listening
/// point; so it lies at −6 dBFS.
inline constexpr double kSoundPressureReference = 97.3;

}  // namespace lumi::core_models::hammer
