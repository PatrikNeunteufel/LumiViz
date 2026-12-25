/**
 * @file RoundTrip.hpp
 * @brief InstrumentModels, common: the round trip of the string per sample — the target (the string as a wave) and the
 *        filter that reproduces it (Instrumente_IC_Konzept.md UL1 a–UL3-1 a, ZK1 a; derivation
 *        `docs/modellierung/gezupfte-saite/ 2026-11-18_S205_herleitung.md` §2, §9; subplan 34k-7c)
 *
 * **The target.** A wave runs from the bridge to the nut and back: E(ω) = exp(−2 i k L) with the wavenumber of the stiff,
 * damped string (test bench S199 `saite_wellen`, `saiten_eta`):
 *
 * - k² = (−T + √(T² + 4 EI m ω²)) / (2 EI), k ← k · (1 − i η / 2)
 * - η after Valette (Woodhouse et al. 2012 Eq. 4): T (η_F + η_A / ω) / (T + EI k²) + EI η_B k² / (T + EI k²);
 * - monofilament (diameter > 0): the air after Stokes with the allowance (d + 0.2 mm) and the bending (Woodhouse &
 *   Lynch-Aird 2019 Eq. 11, 12, 14, 15), the frequency of the air at least 20 Hz.
 *
 * Magnitude |E| = exp(2 L Im k) (Im k < 0), phase (positive, growing) 2 L Re k.
 *
 * **The filter** (UL3 a, UL3-1 a): H(z) = z^(−N) · Term(D) · Chain(z) · Loss(z) — integer delay N, a
 * Thiran all-pass for the fractional delay D (order 5, D in [4.5 ; 5.5)), a chain of biquad all-passes
 *
 *   A(z) = (r² − 2 r cos θ z⁻¹ + z⁻²) / (1 − 2 r cos θ z⁻¹ + r² z⁻²)
 *
 * and a loss b(z) / a(z) (a₀ = 1, |H| ≤ 1). The Thiran all-pass: a_k = (−1)^k C(N,k) Π_{n=0..N} (D − N + n) /
 * (D − N + k + n), the numerator is the mirrored denominator.
 *
 * Phase here always means the **delay** −arg H (positive, continuous along ω); frequencies ω in rad per sample.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <cmath>
#include <vector>

namespace lumi::core_models::roundtrip
{

/// The values of a string (SI). Diameter > 0: monofilament (air after Stokes), otherwise Valette with η_F and η_A.
struct StringValues
{
    double tension = 0.0;             ///< T, N
    double mass = 0.0;           ///< m, kg/m
    double bendingStiffness = 0.0;     ///< EI, N m²
    double lossBending = 0.0;  ///< η_B
    double lossInner = 0.0;    ///< η_F (Valette)
    double lossAir = 0.0;     ///< η_A (Valette), 1/s
    double diameter = 0.0;     ///< m; > 0: monofil
    double density = 0.0;          ///< kg/m³ (monofil)

    [[nodiscard]] bool operator==(const StringValues&) const = default;
};

/// The wavenumber k(ω) of the string with the vibrating length `length` at the angular frequency ω (rad/s, > 0) — causal
/// (VL7 a, see `CausalLoss`): Re k = k′(ω) + Δk(ω), Im k as in `wavenumberWithoutDispersion`.
[[nodiscard]] std::complex<double> wavenumber(const StringValues& string, double length, double omega);

/// The wavenumber until S224: k = √k² (1 − i η / 2) — the loss without the dispersion that belongs to it by Kramers–Kronig
/// (acausal: on lute and oud the pluck lay up to −68 dB before the release, `proben/2026-11-27_S224_*`).
[[nodiscard]] std::complex<double> wavenumberWithoutDispersion(const StringValues& string, double omega);

/// √k² of the lossless stiff string with tension `tension` and bending stiffness `stiffness` (ω may also be complex).
[[nodiscard]] std::complex<double> wavenumberLossless(double tension, double mass, double stiffness, std::complex<double> omega);

/// VL7 a: the loss of the string made causal. The magnitude of the round trip stays e^(−α x) (α = −Im k without
/// dispersion), the phase gets the dispersion Δk that belongs to it by Kramers–Kronig (minimum-phase: the real cepstrum
/// of Im k on kLossFine values of the real axis at kLossRate, folded; Δk = −Im FFT(folded)) — once per set of string
/// values. So that the partials stay where the sources measure them (E_B comes from the measured overtones: Lynch-Aird
/// & Woodhouse 2017 Eq. 17, 18), tension and bending stiffness of the lossless wavenumber k′ are refitted per string
/// and length (`causallyFitted`): the partials 2 L (Re k′(ω_n) + Δk(ω_n)) = 2π n equal to the specified ones, f_n =
/// √((T q² + EI q⁴) / m) / 2π with q = n π / L, n = 1 … 30 up to 20 kHz, in cents (Gauss-Newton in (T′/T, EI′/EI),
/// differences 10⁻⁷, 30 steps; the partials of the new model per n with 60 bisections in [0.9 ; 1.1] ω_n). Shared over
/// all lengths, two values are not enough: 10.6 cents remained on the gut string of lute 38 (S224). The string values
/// themselves stay.
struct CausalLoss
{
    double step = 0.0;       ///< Hz between the values of `dk`
    std::vector<double> dk;     ///< Δk ab 0 Hz, 1/m

    /// Δk at ω (rad/s, magnitude), linear between the values.
    [[nodiscard]] double at(double omega) const;
};
/// The sample rate in which the causal loss is computed: its band (Kramers–Kronig over 0 … 24 kHz) is part of the model
/// as in the reference (`kausal_verlust` with FS 48 kHz) — it does not move with the sample rate of the loop (SU1 a, S225).
inline constexpr double kLossRate = 48000.0;
inline constexpr std::size_t kLossFine = std::size_t{1} << 20;  ///< the grid of the cepstrum (21.8 s at kLossRate)
inline constexpr std::size_t kLossStoreStride = 16;                   ///< every 16th value is remembered (0.73 Hz)

/// The causal loss of a string; computed once per set of string values and shared (usable by several threads).
[[nodiscard]] std::shared_ptr<const CausalLoss> causalLoss(const StringValues& string);

/// The causal loss on the straight line ω − i s₀ (the source and the reference compute there): Δk + i Im k continued as an
/// analytic function. The folded cepstrum c of Im k (see `CausalLoss`) is causal; G(ω) = FFT(c) carries on
/// the real axis Im k − i Δk, hence Δk + i Im k = i G. On the line, G(ω − i s₀) = FFT(c · e^(−s₀ q / kLossRate)),
/// exactly. Until S224 the source took Δk at |Re ω| and added it to the continued wavenumber k′(ω − i s₀): on the line
/// −i s₀ dΔk/dω was missing against the share of the fitted tension, so in the reference lute 38 (T′/T 1.041) decayed
/// about 10 % more slowly (`proben/2026-11-28_S224_laute38_kopplung.txt`). On the real axis (s₀ = 0) Δk + i Im k with Im k
/// on the grid (from 1 Hz), linear between the values.
struct CausalLossOnStraightLine
{
    double s0 = 0.0;                         ///< 1/s
    double step = 0.0;                    ///< Hz between the values
    std::vector<std::complex<double>> value;  ///< Δk + i Im k at ω − i s₀ from 0 Hz, 1/m

    /// The value at ω − i s₀ (ω in rad/s, magnitude), linear between the values.
    [[nodiscard]] std::complex<double> at(double omega) const;
};
/// Computed once per set of string values and s₀, and shared.
[[nodiscard]] std::shared_ptr<const CausalLossOnStraightLine> causalLossOn(const StringValues& string, double s0);

/// Tension and bending stiffness of the lossless wavenumber, fitted per string and length (see `CausalLoss`).
struct CausallyFitted
{
    double tensionFactor = 1.0;     ///< T′ / T
    double stiffnessFactor = 1.0;  ///< EI′ / EI
    double restCent = 0.0;      ///< the largest magnitude of the deviation of the partials from the specified ones
                                ///< after the fit
};
[[nodiscard]] CausallyFitted causallyFitted(const StringValues& string, double length);

/// Magnitude and delay of the round trip exp(−2 i k L) at `hz`.
struct RoundTripValue
{
    double magnitude = 1.0;
    double delay = 0.0;  ///< rad, positive
};
[[nodiscard]] RoundTripValue roundTripOfString(const StringValues& string, double length, double hz);

/// A biquad all-pass with pole radius r and pole angle θ.
struct Biquad
{
    double radius = 0.0;
    double angle = 0.0;

    [[nodiscard]] bool operator==(const Biquad&) const = default;
};

/// The delay of the chain at ω (continuous, positive): Σ 2ω + 2 atan2(r sin(ω − θ), 1 − r cos(ω − θ)) + 2 atan2(r sin(ω
/// + θ), 1 − r cos(ω + θ)).
[[nodiscard]] double chainDelay(const std::vector<Biquad>& chain, double omega);

/// The response b(e^{iω}) / a(e^{iω}) = Σ b_k e^{−ikω} / Σ a_k e^{−ikω}.
[[nodiscard]] std::complex<double> response(const std::vector<double>& b, const std::vector<double>& a, double omega);

/// A section of the loss: (1 + b1 z⁻¹ + b2 z⁻²) / (1 + a1 z⁻¹ + a2 z⁻²).
struct LossSection
{
    double b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    [[nodiscard]] bool operator==(const LossSection&) const = default;
};

/// The loss per round trip (VF1 a, S225): a gain and second-order sections. Until S225 it was in direct form
/// of 8th order — with poles around 0.997 at 96 kHz its denominator cancels at low frequencies down to a few digits.
struct Loss
{
    double gain = 1.0;
    std::vector<LossSection> sections;

    [[nodiscard]] std::complex<double> response(double omega) const;
    [[nodiscard]] bool operator==(const Loss&) const = default;
};

/// Poles and zeros of a section from two free values: c2 = tanh q, c1 = (1 + c2) tanh p (the stability triangle).
[[nodiscard]] inline std::pair<double, double> sectionFrom(double p, double q)
{
    const double c2 = std::tanh(q);
    return {(1.0 + c2) * std::tanh(p), c2};
}

/// The denominator of the Thiran all-pass of order `order` for the delay `delay` (a₀ = 1); the numerator is its mirror
/// image.
[[nodiscard]] std::vector<double> thiranDenominator(double delay, int order);

/// The delay of the Thiran all-pass at ω, continuous from ω → 0 on (like the original: unwrapped from 10⁻⁶ on).
[[nodiscard]] double delayThiran(double delay, int order, double omega);

/// The lower limit of the fractional delay: Thiran of order N takes D in [N − ½ ; N + ½).
[[nodiscard]] inline double delayLowerLimit(int order) { return order - 0.5; }

/// The sample rate of the string loop and the default of the design (SU1 a, S225: 96 kHz — the bridge "exact for piecewise
/// linear force" fell off 0.5–1.2 dB too little above 8 kHz at 48 kHz). A filter and a table carry their sample rate
/// (`rate`); the design computes at any (`DesignOptions::rate`), the probes S205 at 48 kHz.
inline constexpr double kRate = 96000.0;

/// The round-trip filter of one position (a key, or a placement on a string).
struct RoundTripFilter
{
    double rate = kRate;        ///< the sample rate it is designed for, Hz
    int delayWhole = 0;         ///< N
    int termOrder = 5;       ///< Thiran
    double termDelay = 4.5;   ///< D
    std::vector<Biquad> chain;
    Loss loss;

    /// The response without z^(−N).
    [[nodiscard]] std::complex<double> response(double omega) const;

    [[nodiscard]] bool operator==(const RoundTripFilter&) const = default;
};

/// Tunes the term: `targetDelay` is the delay that the term and the integer delay are to carry together at `omega1` (the
/// fundamental) (target minus loss minus chain). Sets N = ⌊target/ω₁ − (order − ½)⌋ and D with eight
/// Newton steps on the exact phase of the term (like the original). False if there is no room left
/// (target/ω₁ < order + ½) — then the filter stays unchanged.
bool tuneTerm(RoundTripFilter& filter, double omega1, double targetDelay);

// ---------------------------------------------------------------- at runtime (since 0.9.0, 34k-7d-3)
// What the core needs to form a filter from the tuned table: tune the term at the fundamental and read the bound
// table of a string at a placement. The design (`InstrumentMeasure/RoundTripDesign`) computes with the same functions.

/// The grid of the design: 1 … 20 000 Hz in 0.5 Hz (the same at every sample rate).
inline constexpr std::size_t kGrid = 39999;
/// The frequency of position `i` of the grid.
[[nodiscard]] inline double gridHz(std::size_t i) { return 1.0 + 0.5 * static_cast<double>(i); }
/// Hz to rad per sample at `rate`.
[[nodiscard]] inline double omegaOf(double hz, double rate) { return 2.0 * std::numbers::pi * hz / rate; }

/// The delay −unwrap(arg h) along a sequence of responses (like numpy; the sequence on the grid).
[[nodiscard]] std::vector<double> delayOf(const std::vector<std::complex<double>>& h);

/// The fundamental of the string from its round trip: the position at which the delay reaches 2π, linear on the grid
/// (like the design, `np.interp`). 0 if the delay does not reach 2π up to 20 kHz.
[[nodiscard]] double fundamentalOfString(const StringValues& string, double length);

/// Tunes the term of a filter at the fundamental of the string, as the design does after every fit: the target is the delay
/// of the target curve minus that of the loss (unwrapped on the grid) minus that of the chain, each linear on the grid
/// at f₁. False if the string has no fundamental up to 20 kHz or the term does not fit (`tuneTerm`). At the sample rate
/// of the filter.
bool tuneAtFundamental(RoundTripFilter& filter, const StringValues& string, double length);

/// What `tuneAtFundamental` specifies for the term (since 0.26.0, 34k-8c): the fundamental ω₁ (rad per sample) and the
/// delay that the term and the integer delay are to carry there. `tuneAtFundamental` is `tuneTerm(filter, omega,
/// target)` with it, bit for bit.
struct TermTarget
{
    double omega = 0.0;
    double target = 0.0;
};
[[nodiscard]] std::optional<TermTarget> termTargetAtFundamental(const RoundTripFilter& filter, const StringValues& string, double length);

/// The upper limit of the pole radius of the chain.
inline constexpr double kRadiusMax = 0.99;
/// Beyond this limit sigmoid is constant (the logit parameters of the chain, TK2 a).
inline constexpr double kLogitLimit = 40.0;
[[nodiscard]] double sigmoid(double x);
/// The Legendre polynomials P₀ … P_degree at t.
[[nodiscard]] std::vector<double> legendre(double t, int degree);

/// The table of a string, bound over the placement (guitar, lute, oud; UL3-1 a): per biquad the coefficients of
/// logit(r / kRadiusMax) and logit(θ / π) as a Legendre series in 2 u / frets − 1, likewise the loss (VF1 a): ln of the
/// gain and per section the four free values (`sectionFrom`). The core tunes the term at the placement itself
/// (`filterAn`).
struct StringTable
{
    double rate = kRate;  ///< the sample rate it is designed for, Hz (SU1 a)
    int frets = 0;
    double scaleLength = 0.0;
    int degree = 3;
    std::vector<std::vector<double>> radiusSeries, angleSeries;
    struct LossSeries
    {
        std::vector<double> numeratorP, numeratorQ, denominatorP, denominatorQ;

        [[nodiscard]] bool operator==(const LossSeries&) const = default;
    };
    std::vector<double> lossLevel;  ///< ln of the gain, Legendre series
    std::vector<LossSeries> loss;  ///< per section

    /// The chain at the placement `placement` (frets, fractional).
    [[nodiscard]] std::vector<Biquad> chainAt(double placement) const;
    /// The loss at the placement.
    [[nodiscard]] Loss lossAt(double placement) const;

    [[nodiscard]] bool operator==(const StringTable&) const = default;
};

/// The filter of a string at the placement `placement` (frets, fractional; the length is scaleLength ·
/// 2^(−placement/12)): chain and loss from the table, the term (Thiran 5) tuned at the fundamental. `std::nullopt` if
/// it does not fit.
[[nodiscard]] std::optional<RoundTripFilter> filterAt(const StringTable& table, const StringValues& string, double placement);

/// An IIR in transposed direct form II (a₀ = 1), double precision.
class Iir
{
public:
    Iir() = default;
    Iir(std::vector<double> b, std::vector<double> a);
    double step(double x);
    void clear();
    /// Since 0.26.0 (34k-8c): new coefficients, the state stays (same order; otherwise it starts empty).
    void setCoefficients(std::vector<double> b, std::vector<double> a);
    /// The same for a second-order section with a₀ = 1, without new memory (only if it is already second-order).
    void setSecondOrder(double b0, double b1, double b2, double a1, double a2);

private:
    std::vector<double> m_b, m_a, m_z;
};

/// An IIR in direct form I (a₀ = 1), double precision (since 0.28.0, GW5 a): its state is its own last inputs and
/// outputs — signals, not mixtures weighted with the coefficients. If it gets new coefficients, it continues on the same
/// signals; the transposed direct form II (`Iir`) then gives an impulse per retuning, which accumulates in the ring of
/// a string with changing placement (S237: bend 200 cents there and back +1.4 dB, vibrato 30 cents in 0.6 s +6.1 dB).
class IirSignal
{
public:
    IirSignal() = default;
    IirSignal(std::vector<double> b, std::vector<double> a);
    double step(double x);
    /// It reads the inputs in the ring: x[t − k] = ring[readIndex − k] (backwards around the ring). If `readIndex`
    /// jumps, they move along — its own state is only the last outputs. The ring must still hold `order()` samples
    /// behind `readIndex`.
    double stepAtRing(const std::vector<double>& ring, std::size_t readIndex);
    void clear();
    /// New coefficients, the signals stay (same order; otherwise it starts empty).
    void setCoefficients(std::vector<double> b, std::vector<double> a);
    /// The same for a second-order section with a₀ = 1, without new memory (only if it is already second-order).
    void setSecondOrder(double b0, double b1, double b2, double a1, double a2);
    [[nodiscard]] std::size_t order() const { return m_b.empty() ? 0 : m_b.size() - 1; }

private:
    std::vector<double> m_b, m_a, m_x, m_y;  // m_x, m_y: most recent first
};

/// How many samples behind the read pointer the ring of a string with changing placement must still hold (the term,
/// Thiran 5, reads its inputs there; GW5 a).
inline constexpr std::size_t kTermTapsAtRing = 5;

/// The round-trip filter per sample, without the integer delay: loss, chain, term in series.
class RoundTripRunner
{
public:
    RoundTripRunner() = default;
    explicit RoundTripRunner(const RoundTripFilter& filter);
    /// Since 0.28.0 (GW5 a): `amRing` — for a string with changing placement. All parts in direct form I (`IirSignal`), the
    /// term first: it reads in the ring (`stepAtRing`), after it loss and chain. The same filters as without `amRing`,
    /// in the steady state the same output except for rounding; `step` is then not valid.
    RoundTripRunner(const RoundTripFilter& filter, bool atRing);
    double step(double x);
    /// Only with `amRing`: one sample, the input is ring[readIndex].
    double stepAtRing(const std::vector<double>& ring, std::size_t readIndex);
    [[nodiscard]] bool atRing() const { return m_atRing; }
    void clear();
    /// Since 0.26.0 (34k-8c, a string with changing placement): the coefficients of another filter of the same layout
    /// (number of sections, of biquads and order of the term), the state of every part stays.
    void set(const RoundTripFilter& filter);

private:
    double m_gain = 1.0;
    std::vector<Iir> m_loss;
    std::vector<Iir> m_chain;
    Iir m_term;
    bool m_atRing = false;
    std::vector<IirSignal> m_lossS;
    std::vector<IirSignal> m_chainS;
    IirSignal m_termS;
};

}  // namespace lumi::core_models::roundtrip
