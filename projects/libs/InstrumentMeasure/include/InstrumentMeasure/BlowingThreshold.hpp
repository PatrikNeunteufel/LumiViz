/**
 * @file BlowingThreshold.hpp
 * @brief Test bench for the blowing threshold at the `lipReed` core (family 7; Instrumente_IC_Konzept.md 34m-4): the linear
 *        stability analysis on an input impedance, the impedance the lip sees in the core, and the threshold of the
 *        core in the time domain
 *
 * **Analysis** (from `docs/modellierung/lippe-rohr/proben/2026-12-06_S246_schwelle_linear.cpp`, model as in the
 * original and as in Mattéoli et al. 2021, arXiv 2112.08751, eq. 1–3): lip ÿ + (ω_L/Q)·ẏ + ω_L²·(h − H) = Δp/µ, flow
 * u = w·h·√(2Δp/ρ), p = Z·U. Linearized around the equilibrium, 1/Z + A·G + B = 0 holds at the threshold with
 * A = w·√(2Δp₀/ρ), B = w·h₀/√(2ρΔp₀), G = (1/µ)/(ω_L² − Ω² + iΩω_L/Q). For each Ω the imaginary part gives A (hence Δp₀),
 * the real part gives the residual; its zeros are thresholds. Extended compared with the probe: a static part Z₀ of the
 * impedance (the loop of the core carries one, because the truncated filter does not reflect exactly −1 at 0 Hz) — the
 * equilibrium then depends on the pressure across the lip Δp₀, and the blowing pressure is P = Δp₀ + Z₀·U₀. With Z₀ = 0 the
 * analysis computes like the probe (the grid without accumulated steps).
 *
 * **The impedance in the core** (`loopImpedance`; since 34m-7b, per LR28 a, on algorithm version 2): the tube of the core
 * (the loop with its input term, linear, or the modal resonator) excited with a flow impulse; the pressure at
 * the lip p = before + D·U through the FFT. Lip and tube are solved in the same sample — the one-sample shift of
 * algorithm version 1 (`ohneTakt`) no longer applies.
 *
 * **The threshold in the core** (`coreThreshold`): the core with a fixed lip and fixed pressure, the pressure raised within
 * 0.1 s (the kink at the end gives the oscillation a small push); above the threshold the pressure in the cup grows between
 * the windows 0.30–0.60 s and 1.20–1.50 s (each around the least-squares line, because the static pressure settles
 * slowly; on the alphorn the oscillation just above the threshold grows only with σ ≈ 1–3 1/s) or is already large
 * (peak-to-peak above 10 % of the blowing pressure). Searched on
 * a grid of 13 points in ln P (above the threshold the oscillation can die out again at high pressure), then
 * bisected between the last point below and the first above; the tone from the zero crossings of the cup in the
 * second window at the smallest pressure above. In addition the tuner's criterion (`tunerThreshold`: fluctuation ≥ 0.3
 * after 0.4 s, blowing onset of the defaults), searched the same way.
 *
 * Without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/brass/Brass.hpp"

#include <functional>
#include <vector>

namespace lumi::measure
{

/// The lip for the analysis.
struct LipLinear
{
    double massPerArea = 1.3;  ///< µ, kg/m²
    /// 34m-10g-2b (S288): µ(f_L) = µ · (f_L / massAtHz)^massExponent; 0 Hz = fixed
    double massAtHz = 0.0;
    double massExponent = 0.0;
    double qFactor = 5.0;
    double widthM = 0.01;
    double gapM = 2.9e-4;       ///< Rest gap H (fixed if `gapTimesHz` is 0)
    double gapTimesHz = 0.0;      ///< > 0: H = gapTimesHz / f_L (Mattéoli et al. 2021 after Elliott & Bowsher 1982)
    /// With `gapTimesHz`: H = gapTimesHz · f_L^(−gapExponent) (trumpet and alphorn after Doc et al. 2023 Tab. II,
    /// derivation S250 §3.2, §3.3: 0.333 and 0.608); 1 = as above.
    double gapExponent = 1.0;
    /// 34m-10g (LB1-1 a): the second oscillation inwards (Cullen et al. 2000) — K = K1 − a2 · K2 with w2 = ratio · w_L;
    /// strength 0 = without (the analysis computes as with one oscillation)
    double transverseStrength = 0.0;
    double transverseRatio = 1.18;
    double transverseQFactor = 24.0;
    /// 34m-10g-2e (LQ1 a, S291): a2 as a law over the lip frequency, a2 · (f_L / `transverseAtHz`)^exponent, at most
    /// `transverseMax`; 0 Hz = fixed
    double transverseAtHz = 0.0;
    double transverseExponent = 0.0;
    double transverseMax = 5.0;
    double transverseRounding = 0.0;  ///< 34m-10g-2d (S292): `BrassPerformance::lipTransverseRounding`; 0 = hard kink
    /// 34m-10g-2a (LF1 a, S287): the air at the gap (density in the flow after Bernoulli); `lipFrom` takes that of the
    /// performance
    core_models::Air air;
};

/// The lip of a performance.
[[nodiscard]] LipLinear lipFrom(const core_models::brass::BrassPerformance& s);

/// The admittance Y = 1/Z on a grid (fromHz + i·stepHz) and the static part of the impedance.
struct AdmittanceGrid
{
    double fromHz = 15.0;
    double stepHz = 0.1;
    std::vector<core_models::Complex> y;
    double dcZ = 0.0;  ///< Z at 0 Hz, Pa·s/m³ (the exact bore: 0)
};

/// The grid from an impedance z(f) (with everything the lip sees).
[[nodiscard]] AdmittanceGrid gridFrom(const std::function<core_models::Complex(double)>& z, double fromHz, double toHz,
                                        double stepHz = 0.1, double dcZ = 0.0);

/// The grid of a performance's exact bore with extra length `extraM` (the mouthpiece is part of the bore).
[[nodiscard]] AdmittanceGrid gridOfBore(const core_models::brass::BrassPerformance& s, double extraM, double toHz = 1400.0,
                                               double stepHz = 0.1);

/// A peak of |Z|.
struct ImpedancePeak
{
    double hz = 0.0;
    double magnitude = 0.0;  ///< |Z|, Pa·s/m³
};

/// The peaks of |Z| on the grid (refined parabolically).
[[nodiscard]] std::vector<ImpedancePeak> peaksFrom(const AdmittanceGrid& r);

/// A threshold; `pressurePa` 0: none.
struct Threshold
{
    double pressurePa = 0.0;   ///< Blowing pressure P = Δp₀ + Z₀·U₀
    double hz = 0.0;        ///< Tone at the threshold
    double lipHz = 0.0;
    double gapM = 0.0;    ///< h₀ at equilibrium
};

/// The smallest threshold at lip frequency `lipHz` (tone between f_L and 2.5·f_L).
[[nodiscard]] Threshold thresholdAt(const AdmittanceGrid& r, const LipLinear& l, double lipHz);

/// Per peak the smallest threshold over f_L (the valley of the U curve), f_L from `lipFromHz` in steps of 0.5 % to
/// `lipToHz`; assigned to the peak below the tone.
struct PeakThreshold
{
    ImpedancePeak peak;
    Threshold threshold;
};
[[nodiscard]] std::vector<PeakThreshold> thresholdPerPeak(const AdmittanceGrid& r, const LipLinear& l,
                                                              double lipFromHz = 30.0, double lipToHz = 1100.0);

/// The impedance the lip sees in the core (see header), at `rate` Hz.
struct LoopImpedance
{
    std::vector<core_models::Complex> z;  ///< per bin of the FFT
    double binHz = 0.0;
    double dcZ = 0.0;          ///< Z at 0 Hz (the sum of the response)
    bool hasDecayed = true;       ///< false: the response does not decay within the measuring time (the loop alone is
                                  ///< not passive)
    int rate = 48000;
    /// Z at f (linear between the bins)
    [[nodiscard]] core_models::Complex at(double hz) const;
};
[[nodiscard]] LoopImpedance loopImpedance(const core_models::brass::BrassPerformance& s, double extraM, int rate = 48000);

/// The threshold of the core in the time domain at lip frequency `lipHz` (see header), searched between `fromPa` and
/// `toPa`.
struct CoreThreshold
{
    double pressurePa = 0.0;  ///< 0: none up to `toPa`
    double hz = 0.0;       ///< Tone just above the threshold (zero crossings in the cup)
    bool belowFrom = false; ///< already above the threshold at `fromPa`
};
[[nodiscard]] CoreThreshold coreThreshold(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double fromPa,
                                        double toPa, int steps = 10);

/// The same by the tuner's criterion (fluctuation ≥ 0.3 after 0.4 s); without a tone.
[[nodiscard]] CoreThreshold tunerThreshold(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double fromPa,
                                           double toPa, int steps = 10);

/// One run of the core at fixed pressure (for measurement cases): growth σ (1/s) between the windows, peak-to-peak in the
/// second window over the blowing pressure, tone from the zero crossings, mean pressure in the cup.
struct CoreRun
{
    double growth = 0.0;
    double fluctuation = 0.0;
    double hz = 0.0;
    double cupMean = 0.0;
    bool isFinite = true;
    [[nodiscard]] bool isAboveThreshold() const { return isFinite && (growth > 0.0 || fluctuation > 0.1); }
};
[[nodiscard]] CoreRun coreRun(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double pressurePa);

/// The pressure in the cup per frame at fixed pressure as in `coreRun` (for images in measurement cases), `durationS` long.
[[nodiscard]] std::vector<double> cupContour(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double pressurePa,
                                                double durationS);

}  // namespace lumi::measure
