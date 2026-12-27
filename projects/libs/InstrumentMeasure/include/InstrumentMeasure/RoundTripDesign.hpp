/**
 * @file RoundTripDesign.hpp
 * @brief The design of the plucked string's round-trip filter: the table per key (harp, harpsichord) and tied per string
 *        (guitar, lute, oud) — Instrumente_IC_Konzept.md UL1 a, UL2 a, UL3 a, UL3-1 a (with the refinement S205),
 *        ZK1 a; derivation `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md` §9; subplan 34k-7c
 *
 * Ported from the probes S204 / S205 (`proben/2026-11-17_S204_umlauf_umfang.py`, `…_dispersion_biquads.py`,
 * `2026-11-18_S205_gebunden_stuetzstellen.py`, `…_tafel_je_taste.py`) and the calculations of the research workbench on
 * which they build (`recherche/2026-11-16_S202_umlauf_filter_grundlagen_werkbank/umlauf_entwurf.py`,
 * `recherche/2026-11-17_S203_umlauf_filter_nacharbeit_werkbank/bank_voll.py`, `remove2.py`):
 *
 * - **Target** on the grid 1 … 20 000 Hz in steps of 0.5 Hz at 48 kHz: magnitude and delay of exp(−2 i k L)
 *   (`core::roundTrip::roundTripOfString`); partials where the delay is 2πn, decay rate σ = −ln|E| / τ_g.
 * - **Counting** (UL1 a): σ ≤ 100 1/s; the fit goes up to 1.5 times the limit (the extra only up to 19.5 kHz).
 * - **Loss** (VF1 a, S225; replaces the design after Bank & Vaelimaeki from UL3 a): four sections (order 8, two with
 *   fewer than 17 partials; below 64 partials also fitted at intermediate positions) and one gain, fitted directly to
 *   ln|H| / ln|E| per partial up to 20 kHz
 *   (least squares, `trf`), partials with σ ≤ 150 1/s with weight 1, the others 0.3, |H| ≤ 1 as a penalty
 *   on a grid; nine starts (real poles and zeros interleaved logarithmically, the same ones perturbed, the
 *   design after Bank & Vaelimaeki). Tied per string: every free value is a Legendre series in the placement (degree 3 for
 *   the plucked strings, 4 for the bowed ones over 24 positions, `DesignOptions::degree`),
 *   started from chains of single solutions (`proben/2026-11-29_S225_verlust_direkt`).
 * - **Chain** (UL3 a): start after Abel & Smith on the residual phase (β 0.85), then least squares like scipy
 *   `least_squares(method="trf", x_scale="jac")` over logit(r / 0.99) and logit(θ / π), error per partial in cents, the
 *   fundamental tenfold.
 * - **Term** (UL3-1 a): Thiran 5 (per key 5, 3, 1 in turn — the first that keeps the threshold), in the
 *   second stage of the fit with its exact phase; retuned at the fundamental for the evaluation.
 * - **Threshold** (UL2 a): position 3 cents per counting partial, decay rate −30.1 … +26.2 %. Per key the design searches
 *   on to 0.3 cent, with chains of up to 60 biquads (CE1 a, S225: a partial detuned by 1 cent next to a body mode
 *   decays differently, harp 45 −0.28 dB); the loss takes the best solution without a hidden pole-zero pair
 *   (delay up to a quarter of the round trip).
 *
 * Deviations from the original: the SVD is our own (one-sided Jacobi method), the random starts come
 * from our own generator, and the constraint |H| ≤ 1 also holds between the 4097 positions (exchange; in the
 * original the spectral factor there depends on rounding, S220 harp T104). If a logit parameter of the chain runs into its
 * limit (θ = π, a column of J exactly zero), the step in the trust region takes α ≥ 0 on rank loss (the step
 * of smallest norm), and the logit parameters are held at ±40, where sigmoid saturates anyway (TK2 a; scipy computes there
 * with α < 0, and only LAPACK rounding keeps the xtol termination open — S220 harpsichord T73). The numbers are therefore
 * not bit for bit those of the probes, they are measured against the same thresholds. For the cross-check TK2 a can be
 * switched off with `DesignOptions::rankLoss = RankLoss::LikeScipy`; every design carries its `ComputeEffort`
 * (RZ2 a, S221).
 *
 * Without Qt.
 */
#pragma once

#include "InstrumentModels/common/RoundTrip.hpp"

#include <limits>
#include <optional>
#include <vector>

namespace lumi::measure::roundtrip
{

using core_models::roundtrip::Biquad;
using core_models::roundtrip::StringValues;
using core_models::roundtrip::RoundTripFilter;

using core_models::roundtrip::StringTable;

/// The sample rate (the default of the design) and the limit of the pole radius have been in
/// `InstrumentModels/common/RoundTrip` since 0.7.0 (the core needs them).
/// UL1 a: a partial counts up to this decay rate at the rigid bridge, 1/s.
inline constexpr double kLimitDecay = 100.0;
/// UL3-1 a refined (a): the fit goes up to this multiple of the limit.
inline constexpr double kExtra = 1.5;
inline constexpr double kRadiusMax = core_models::roundtrip::kRadiusMax;
/// UL2 a.
inline constexpr double kCentThreshold = 3.0;
/// CE1 a (S225): the accuracy to which the design per key searches the position, with chains of up to this many biquads.
inline constexpr double kCentTarget = 0.3;
inline constexpr int kChainTarget = 60;
/// The highest degree of the series that the table in `InstrumentModels` accepts (`degree`, pluck/RoundTripTable.cpp).
inline constexpr int kDegreeMax = 9;
inline constexpr double kDecayLowerLimit = 100.0 * (1.0 / 1.4309 - 1.0);  ///< −30,1 %
inline constexpr double kDecayUpperLimit = 100.0 * (1.0 / 0.7923 - 1.0);   ///< +26,2 %

/// How well a filter matches the round trip, over the counting partials.
struct Rating
{
    bool evaluable = false;
    double centLargest = std::numeric_limits<double>::quiet_NaN();
    double decayLargest = std::numeric_limits<double>::quiet_NaN();  ///< |%|
    double fundamentalCent = std::numeric_limits<double>::quiet_NaN();
    int counting = 0;
    int withinThreshold = 0;  ///< counting partials whose decay is within the threshold

    [[nodiscard]] bool decayHolds() const { return evaluable && withinThreshold == counting; }
    [[nodiscard]] bool holds() const { return decayHolds() && centLargest <= kCentThreshold; }
};

/// What the fit does on rank loss in the trust region (RZ2 a, S221: switch for the cross-check).
enum class RankLoss
{
    SmallestNorm,  ///< TK2 a: step of smallest norm with α = 0, logit parameters held at ±40 (default)
    LikeScipy,      ///< like scipy `solve_lsq_trust_region`: α from the root of φ, also < 0; logit parameters free
};

struct DesignOptions
{
    RankLoss rankLoss = RankLoss::SmallestNorm;
    /// the sample rate of the design, Hz (SU1 a): the default is the sample rate of the string loop; the probes S205
    /// compute at 48 kHz
    double rate = core_models::roundtrip::kRate;
    /// degree of the series over the placement, 1 … kDegreeMax (only `designPerString`): 3 for guitar, lute, oud (12 to 19
    /// positions); over 24 positions of a bowed string degree 3 fails and 4 holds (stage 36-4, S313)
    int degree = 3;
};

/// Compute effort of a design (RZ2 a): counters and times of the fit; the time of the positions and ratings is the
/// rest of `secondsTotal`.
struct ComputeEffort
{
    int fits = 0;   ///< runs of trf
    int steps = 0;      ///< accepted steps
    int discarded = 0;     ///< rejected steps (radius reduced)
    int evaluations = 0;  ///< residuals
    int derivatives = 0;   ///< Jacobians
    int decompositions = 0;   ///< SVD
    int rankLosses = 0;  ///< steps whose SVD did not have full rank
    double secondsResiduals = 0.0;
    double secondsDerivatives = 0.0;
    double decompositionSeconds = 0.0;
    double secondsFitting = 0.0;  ///< in trf in total; a table per string adds up its four starts, which run side by side
    double secondsTotal = 0.0;     ///< the whole design
};

/// Measures a filter on the round trip of the string of length `length` (like `values` in the original: the term retuned at
/// the fundamental — `filter` is tuned for this), at the filter's sample rate.
[[nodiscard]] Rating rate(const StringValues& string, double length, RoundTripFilter& filter);

/// The table of a key (harp, harpsichord).
struct TableKey
{
    RoundTripFilter filter;
    Rating rating;
    double fundamentalHz = 0.0;
    int countingWithExtra = 0;
    int abelSmith = 0;  ///< number of biquads placed by Abel & Smith
    ComputeEffort effort;
};

/// Designs the filter of a key (`tafel_je_taste.py`): terms Thiran 5, 3, 1, biquads one after the other until CE1 a
/// is met; otherwise the best. `std::nullopt` if the string carries too few partials or no term fits into the round trip.
[[nodiscard]] std::optional<TableKey> designPerKey(const StringValues& string, double length, const DesignOptions& options = {});

/// The table of a string, tied over the placement (guitar, lute, oud; UL3-1 a): the table itself (`StringTable`, since
/// 0.7.0 in `InstrumentModels`, read by the core; the loss as series, VF1 a) and what the design
/// knows about it.
struct TableString : StringTable
{
    double startFactor = 0.0;  ///< the chosen start (Abel & Smith up to this multiple of the limit)
    double damping = 0.0;    ///< the chosen damping of the coefficients from degree 1 on
    /// largest error per group of positions: at the frets, halfway, at eighths, at odd sixteenths
    /// (which neither fit nor selection knows)
    Rating fretsRating, halfRating, eighthRating, foreignRating;
    ComputeEffort effort;
};

/// Designs the table of a string (`gebunden_stuetzstellen.py` with `term=T5 degree=3 rand=1.5 loss=half starts=4`; the
/// degree from `options`). `std::nullopt` also for a degree outside 1 … kDegreeMax.
[[nodiscard]] std::optional<TableString> designPerString(const StringValues& string, double scaleLength, int frets,
                                                     const DesignOptions& options = {});

/// The filter of a string at the placement `placement`: chain and loss from the table, the term tuned at the fundamental;
/// measures it at the same time (`rating`, if not `nullptr`).
[[nodiscard]] std::optional<RoundTripFilter> filterAt(const TableString& table, const StringValues& string, double placement,
                                                   Rating* rating = nullptr);

}  // namespace lumi::measure::roundtrip
