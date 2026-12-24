/**
 ****************************************************************************************
 * @file   PartialMeasurement.hpp
 * @brief  Measuring the partials of a tone over time: frequencies and B, two decay stages,
 *         beating, brightness at the start, decay over frequency (stage 31d-2;
 *         docs/audio/Spielweisen_Konzept.md §4.1, decisions Patrik S151: UF3 a, IK1)
 *
 * @details
 * One code for *Salamander* and for the computed tones (UF3 a). Pure C++ without Qt,
 * only against the interface `lumi::core::Fft` (IK1). Every least-squares fit is linear
 * (tipping point of UF3 a: nonlinear with several parameters).
 *
 * Procedure of `measureTone`:
 * 1. *Onset:* the first sample above 1 % of the peak.
 * 2. *Frequencies:* a long spectrum from 50 ms after the onset (Blackman-Harris, padded to
 *    four times the length, peak parabolic on dB); partial k is searched around k·f0·√(1 + B·k²), B
 *    and f0 are refitted after each partial found: (f_k / k)² = f0² + f0²·B·k²
 *    (straight line in k², least squares) without outliers (a foreign peak in the search window, more than
 *    max(5 cents, 4·MAD) off the series, does not count). The search covers only the band that the pitch
 *    of the key allows for partial k (`tuningCent`, `bMax`) — otherwise a soundboard mode next to
 *    a weak partial 1 would put the whole series wrong. Five partials in a row without a
 *    peak end the search.
 * 3. *Envelopes:* per partial the level over time from a short-time FFT (window of
 *    `windowPeriods` periods of f0 — the neighbor lies at the edge of the main lobe; step
 *    `stepS`), plus per frame the floor midway to both neighbors (noise and the
 *    leakage of the other partials — slow low partials put a falling floor under
 *    fast high ones).
 * 4. *Two stages* (since N1 a on the backward-integrated energy after Schroeder, `twoStage`): from the
 *    end of the attack to the last point `limitDb`
 *    above the floor — the one from 3 or, if the partial reaches its own before the end, that one
 *    (median of the last 10 %, idea after Lundeby for reverberation in noise) —, one straight line
 *    and two straight lines with the best kink (the early one at least a twentieth of the range,
 *    the late one a fifth; at least 10 dB of decay over the range, otherwise no decay time); two
 *    stages if they
 *    at least halve the residual and the early one falls 1.3 times more steeply. T60 = 60 dB
 *    divided by the slope (like `decay` and `lateDecay`). Since KQ32 a (S203) the straight lines are only the starting
 *    value: the decay times and the kink come from two decaying components with a floor, fitted to the Schroeder curve
 *    (Levenberg–Marquardt) — with a shallow kink the straight lines estimated the early stage too flat (kink 20 dB
 *    below the peak: +20 % on T60). Without a plausible result the straight lines apply.
 * 5. *Beating:* the strongest periodicity in the residual around the straight lines, at least two periods
 *    within the range, at most half the window rate; detected from 1 dB depth (peak to peak) and
 *    ten times the median in the periodogram.
 * 6. *Decay over frequency:* σ = b1 + b3·ω² from the early stages (Bank 2010, eq. 7);
 *    `highDecay` = σ(f1) / σ(10·f1) as in the model (`modell.md` §3).
 * 7. *Forward envelope* (HU2 a, S159; `Forward`): per partial the straight line over the first `forwardS` after the
 *    peak as T60 — the first stage as it is heard; on *Salamander* the search for two straight lines from 4 was
 *    erratic per channel (finding HU1 a: C4, partial 1 1.2–3.7 s instead of 2.5 s) — and, where 4 found two stages, the
 *    level at the kink below the peak (the depth of the kink). The whole tone from its peak is in
 *    `GrandPianoMeasurement.hpp` (`envelopeTimes`).
 *
 * For setting on the curves (31d-7 B, SM4 a, subplan 7.5.1, S155): per partial the floor per frame
 * (`floorDb`) and the measured range (`rangeFrom`, `rangeTo`); from these `schroederCurve` (the Schroeder
 * curve on a fixed grid, up to a selectable end, without the energy of its own floor —
 * K5 a, K6 a) and `autocovariance` (the residual of the envelope around its moving mean, K3 a). Neither
 * changes the values of `measureTone`.
 *
 * In addition, for the whole tone (31d-3): `endBeforeFade` (cutting off a fade at the end of the file),
 * `levelAtStart`, `directSoundDb` (SB1 a), `thirdOctaveLevels` (UF6 a) and `phantoms` (`bridgeAngle`).
 ****************************************************************************************
 */

#pragma once

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

namespace lumi::measure
{

struct Settings
{
    int highestPartial = 60;
    /// Step of the envelopes.
    double stepS = 0.01;
    /// Length of the envelope window in periods of f0 (between 20 ms and 0.5 s).
    double windowPeriods = 8.0;
    /// The envelope counts down to this far above the noise.
    double limitDb = 10.0;
    /// … and at most down to this far below its peak (US6 a, US6-1 a, S154): a tone without noise (the model) otherwise
    /// falls to the remainders of the calculation, where the measurement counts dips that are none; 60 dB cut off
    /// late stages on Salamander, 90 dB lie below the noise of every recording there.
    double lowerLimitDb = 90.0;
    /// The brightness: the peak of each envelope within this much time after the onset.
    double startToS = 0.1;
    /// A peak in the long spectrum counts from this far above its median.
    double peakAboveMedianDb = 20.0;
    /// The beating is searched up to here at most.
    double beatingToHz = 8.0;
    /// Partial k lies between k·f_key·2^(−tuningCent/1200) and
    /// k·f_key·√((1 + bMax·k²)/(1 + bMax))·2^(tuningCent/1200) — a stronger foreign
    /// peak outside (a soundboard mode) is not a partial (finding S152, computed C2).
    double tuningCent = 60.0;
    double bMax = 0.02;
    /// The forward envelope: the straight line of the first stage covers this long after the peak (HU2 a).
    double forwardS = 0.5;
};

/// The forward envelope of a partial (HU2 a, S159): the slope of the first `forwardS` after the peak as
/// T60 — the first stage, robust against what bent the Schroeder search for two straight lines per channel on
/// *Salamander* — and the level at the kink below the peak.
struct Forward
{
    bool detected = false;
    double t60 = 0.0;           ///< s, from the straight line starting at the peak over `forwardS` (or to the end of
                                ///< the range)
    double toS = 0.0;          ///< length of the straight line
    bool kinkDetected = false;  ///< only with two stages (`Decay::twoStage`)
    /// The depth of the kink: the energy from the kink on against the energy from the start of the range, in dB
    /// (negative) — the Schroeder curve at the kink; this much of the tone lies in the second stage.
    double kinkDepthDb = 0.0;
};

struct Decay
{
    bool detected = false;
    bool twoStage = false;
    double t60Early = 0.0;  ///< s; without a second stage equal to `t60Late`
    double t60Late = 0.0;  ///< s
    double kinkS = 0.0;    ///< time of the kink after the onset
    double fromS = 0.0;      ///< measured range after the onset
    double toS = 0.0;
};

struct Beating
{
    bool detected = false;
    double frequency = 0.0;  ///< Hz
    double depthDb = 0.0;   ///< peak to peak of the periodicity found
    /// Depth of the dips (TB1 a, S154): per full period the maximum minus the minimum of the residual, median over the
    /// periods — `depthDb`, as a fundamental, saturates at around 17 dB, this quantity does not.
    double dipDb = 0.0;
};

struct Partial
{
    int k = 0;
    double frequency = 0.0;  ///< Hz, from the long spectrum
    std::vector<double> levelDb;  ///< envelope, amplitude in dB, from the onset in steps of `stepS`
    /// The floor per frame like `levelDb`: midway to both neighbors (step 3) — noise and leakage of the other
    /// partials; `schroederCurve` subtracts its energy (K6 a).
    std::vector<double> floorDb;
    /// The measured range in frames [from, to): from the end of the attack to `limitDb` above the floor or
    /// `lowerLimitDb` below the peak — even if the partial gets no decay time; empty (0, 0) if
    /// there is none.
    std::size_t rangeFrom = 0;
    std::size_t rangeTo = 0;
    double whiteNoiseDb = 0.0;
    double startDb = 0.0;  ///< peak within `startToS` after the onset
    Decay decay;
    Beating beating;
    Forward forward;
};

struct Result
{
    bool detected = false;
    int rate = 0;
    double onsetS = 0.0;
    double f0 = 0.0;  ///< from the fit; the first partial lies at f0·√(1 + B)
    double b = 0.0;
    double bError = 0.0;  ///< standard error of B (approximate: slope only)
    double stepS = 0.0;
    std::vector<Partial> partials;
    /// σ = b1 + b3·ω² over the early stages; `highDecay` as in the model.
    bool highDetected = false;
    double sigmaB1 = 0.0;
    double sigmaB3 = 0.0;
    double highDecay = 0.0;

    [[nodiscard]] const Partial* partial(int k) const
    {
        for (const Partial& t : partials)
            if (t.k == k) return &t;
        return nullptr;
    }
};

namespace detail
{

std::vector<double> blackmanHarris(std::size_t n);

double db(double amplitude);

/// A windowed segment starting at `from` (zero outside the tone), padded to `n`, as level in dB
/// per bin; 0 dB = a sine of amplitude 1.
class Spectrum
{
public:
    Spectrum(const lumi::core_models::Fft& fft, std::size_t windowLength, std::size_t n);

    void compute(std::span<const double> tone, std::ptrdiff_t from);

    [[nodiscard]] std::size_t bins() const { return m_db.size(); }
    [[nodiscard]] double binDb(std::size_t i) const { return m_db[std::min(i, m_db.size() - 1)]; }

    /// The largest peak between the bins `from` and `to` (both inclusive), parabolic
    /// on dB: position in bins and level.
    [[nodiscard]] std::pair<double, double> peak(std::size_t from, std::size_t to) const;

private:
    const lumi::core_models::Fft& m_fft;
    std::vector<double> m_window;
    std::vector<double> m_time;
    std::vector<std::complex<double>> m_spectrum;
    std::vector<double> m_db;
    double m_normalization = 1.0;
};

/// Least squares of a straight line y = a + s·x via prefix sums: each range in O(1).
class StraightLines
{
public:
    StraightLines(std::span<const double> x, std::span<const double> y);

    struct StraightLine
    {
        double intercept = 0.0;
        double slope = 0.0;
        double rest = 0.0;  ///< sum of the squared deviations
    };

    /// The straight line over [from, to).
    [[nodiscard]] StraightLine fitOver(std::size_t from, std::size_t to) const;

private:
    std::vector<double> m_sx, m_sy, m_sxx, m_sxy, m_syy;
};

/// f0 and B from (f_k / k)² = f0² + f0²·B·k²; `bError` from the standard error of the slope.
struct Inharmonicity
{
    bool detected = false;
    double f0 = 0.0;
    double b = 0.0;
    double bError = 0.0;
};

Inharmonicity fitInharmonicity(const std::vector<int>& k, const std::vector<double>& f);

double median(std::vector<double> values);

/// Like `fitInharmonicity`, but without outliers (finding S152: on the computed C2 a stronger foreign peak lies next to
/// the weak partial 2, 166 cents off, and changed B by a factor of three hundred):
/// fit, take the deviation of each partial in cents, drop those more than max(5 cents, 4·1.4826·MAD)
/// off, until nothing changes any more. `valid` says for each point whether it counts.
Inharmonicity fitInharmonicityRobust(const std::vector<int>& k, const std::vector<double>& f, std::vector<bool>& valid);

/// The decay times from the backward-integrated energy after Schroeder (N1 a, S152): dips of a
/// beating — almost complete cancellations on the model — bend straight lines in dB, the integrated energy
/// smooths them. The curve L(t) = 10·lg(∫_t^end e / ∫_from^end e) falls like the level in dB.
/// - Evaluated up to where the level was last 10 dB above the end of the range: the truncation bends
///   the curve at the end, 10 dB before it the error is below 0.5 dB.
/// - At least 10 dB of decay of the partial (energy of the first against the last 5 %), otherwise no decay time
///   (a partial in the noise).
/// - Two stages: the same search for straight lines with a kink on L (the early one may be short, the late one at least a
///   fifth); the late slope is that of the curve. For the early one the energy of the late straight line is
///   subtracted and the remainder integrated again — otherwise the energy of the long late stage flattens the early one.
Decay twoStage(std::span<const double> levelDb, double stepS, std::size_t from, std::size_t to);

/// The value of the measured stages at time t (the straight lines from `twoStage`, placed against `levelDb`).
std::vector<double> residualAroundSteps(std::span<const double> levelDb, double stepS, std::size_t from, std::size_t to,
                                        const Decay& a);

/// The forward envelope (HU2 a, S159): the straight line over `levelDb` from the peak `highest` over `forwardS`
/// (at most up to `to`, at least ten frames) as T60; with two stages (`a`) the depth of the kink as the energy
/// from the kink on against the energy from `from` on (the Schroeder curve at the kink) — so it stays continuous even
/// on the model with its complete cancellations, where the level at the kink itself can lie in a dip.
Forward envelopeForward(std::span<const double> levelDb, double stepS, std::size_t highest, std::size_t from,
                                     std::size_t to, double forwardS, const Decay& a);

Beating findBeating(std::span<const double> rest, double stepS, double toHz);

double median(std::vector<double> values);

}  // namespace detail

/// Measure a tone. `nominalFrequency` is the pitch of the key (the first partial lies close to it).
Result measureTone(std::span<const double> tone, int rate, double nominalFrequency, const lumi::core_models::Fft& fft,
                     const Settings& settings = {});

/// The decay curve of a partial after Schroeder on a fixed grid (SM4 a, K5 a, K6 a; S155).
struct DecayCurve
{
    double gridS = 0.0;
    /// Point j lies at (firstPoint + j)·gridS after the onset — so two curves with the same grid
    /// coincide point by point.
    std::size_t firstPoint = 0;
    /// L = 10·lg(∫_t^end e / ∫_t0^end e) in dB, 0 at the first point.
    std::vector<double> db;
    /// Number of points from the start to `marginS` before the end (K6-1 a) — beyond that a point averages over too few
    /// frames.
    std::size_t validCount = 0;
};

/// The Schroeder curve of partial `t` over the frames [from, end), sampled on the grid `gridS`
/// (the first point is the first grid point from `from` on). With `subtractFloor` the energy of
/// `floorDb` is subtracted per frame, below 0 counts as 0 (K6 a). `end` may lie beyond `rangeTo` (the common end of two
/// curves, K6 a), not beyond `levelDb`; the curve ends earlier where no energy is left after the subtraction.
/// Valid up to `marginS` before the end (K6-1 a). Empty if the range has no grid point or no energy.
DecayCurve schroederCurve(const Partial& t, double stepS, std::size_t from, std::size_t end, double gridS = 0.05,
                                   bool subtractFloor = true, double marginS = 1.0);

/// The autocovariance of the residual of the envelope around its smooth contour (K3 a, beating part; S155).
struct Autocovariance
{
    double gridS = 0.0;
    /// C(τ) in dB² for τ = 0, gridS, 2·gridS, …
    std::vector<double> db2;
};

/// The residual of `levelDb` over [from, to) around its moving mean in dB over `smoothS` (centered, shortened symmetrically
/// at the edge), around its own mean, and from this C(τ) = mean of residual(t)·residual(t + τ) for τ up to `toS`,
/// at most half of the range,
/// on the grid `gridS`. A beating with depth D (peak to peak, sinusoidal in dB) and frequency f gives
/// C(τ) ≈ (D²/8)·cos(2π·f·τ); a beating slower than 1/`smoothS` is partly followed by the smooth contour.
Autocovariance autocovariance(const Partial& t, double stepS, std::size_t from, std::size_t to, double toS = 2.0,
                                   double gridS = 0.02, double smoothS = 2.0);

/// How many samples lie before a fade at the end (finding S152: every file of *Salamander*
/// is faded out at the end; all partials fall steeply together there). Measured on the broadband
/// level in frames of 50 ms: a straight line through 40–70 % of the file; the fade starts where the level
/// stays more than 3 dB below it from then on to the end — two stages or a floor lie above it.
/// Returns one second before this position, not before 70 %; without a fade the whole length.
std::size_t endBeforeFade(std::span<const double> tone, int rate);

// ---------------------------------------------------------------------------------------
// Quantities of the whole tone (31d-3): level, direct sound, third-octave bands, phantom partials.
// All measure from the onset given by `measureTone`; the same for recording and model (UF3 a).
// ---------------------------------------------------------------------------------------

/// The level of the tone in the first `durationS` after the onset (RMS in dB, 0 dB = a
/// sine of amplitude 1).
double levelAtStart(std::span<const double> tone, int rate, double onsetS, double durationS = 0.3);

/// The direct sound as a finding (SB1 a): the energy of the first `shortS` after the onset against that
/// of the following part up to `longS`, per time, in dB — a knock before the partials build up raises it.
double directSoundDb(std::span<const double> tone, int rate, double onsetS, double shortS = 0.005, double longS = 0.05);

/// The centers of the third-octave bands from 31.5 Hz to 10 kHz (1000·2^(i/3), i = −15 … 10).
std::vector<double> thirdOctaveCenters();

/// The level per third-octave band (`thirdOctaveCenters`) over `durationS` from the onset: the power of the spectrum
/// (Hann) in the band, in dB — for the smoothed timbre of the soundboard (UF6 a). Only ratios
/// count; computed the same way for recording and model.
std::vector<double> thirdOctaveLevels(std::span<const double> tone, int rate, double onsetS, const lumi::core_models::Fft& fft,
                                     double durationS = 1.0);

/// A phantom partial: the sum f_(n/2) + f_(n/2) of the longitudinal oscillation next to the transverse partial n.
struct Phantom
{
    int n = 0;
    double frequency = 0.0;
    double distanceDb = 0.0;  ///< level against the transverse partial n
};

/// The phantom partials at 2·f_(n/2) for even n up to `toN`, each against the transverse partial n, from a
/// spectrum over up to `durationS` from 50 ms after the onset (Blackman-Harris, padded to twice the length).
/// Counted only where the two peaks are at least four bins of the window apart and the
/// phantom peak is 10 dB above the median of the spectrum (`bridgeAngle`, measurement plan table A).
std::vector<Phantom> phantoms(std::span<const double> tone, int rate, const Result& e, const lumi::core_models::Fft& fft,
                                     int toN = 20, double durationS = 4.0);

}  // namespace lumi::measure
