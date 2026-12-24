/**
 * @file PYin.hpp
 * @brief Loop: the pitch contour of a monophonic recording with pYIN — our own reimplementation after
 *        Mauch & Dixon, "PYIN: A fundamental frequency estimator using probabilistic threshold
 *        distributions", ICASSP 2014 (docs/audio/Loop_Konzept.md §4p, WV6 a, stage 15g)
 *
 * **Stage 1 (§2.1 of the paper):** per frame the difference function d(τ) (Eq. 1, via the
 * autocorrelation Eq. 2 and 3 with `loop/Fft`), normalized to d′(τ) as in YIN. Instead of one
 * threshold s, 100 thresholds 0.01 … 1 apply with a beta distribution as weight; per threshold
 * YIN selects a period (the first valley with d′ < s within the range of the HMM; otherwise the deepest
 * valley within the range with the weight p_a = 0.01). The sum of the weights per period is its probability (Eq. 4, 5);
 * the frequency is refined parabolically as in YIN.
 *
 * **Stage 2 (§2.2):** an HMM with 480 steps of 10 cents from 55 Hz to just below 880 Hz, per step one
 * voiced and one unvoiced state; observation after Eq. 6, voiced / unvoiced transition
 * 0.99 / 0.01 (Eq. 7), the pitch jumps at most 25 steps per frame,
 * with triangular weights (Eq. 8); start uniformly distributed over the unvoiced states;
 * Viterbi.
 *
 * **Deviations from the text of the paper:** (1) it states "α = 1" for the beta distributions; Fig. 2
 * and the given means 0.1 / 0.15 / 0.2 only fit α = 2 (derivation in
 * docs/modellierung/wave-clips/recherche/2026-11-01_S169_pyin.md). (2) **Valley rule** (decision
 * Patrik PY2 a, S170; like librosa `pyin`): the paper searches from τ = 2 on for the first position below s. For
 * high voices half the period (or a valley at a formant around 1 kHz) then lies above
 * the top step of the HMM, is dropped, and the frame counts as silent — a soprano at 440 Hz
 * was 0 % voiced, with the rule 99.6 %; the same on vocadito (report
 * docs/modellierung/wave-clips/proben/S170_pruefstein_15h.md).
 *
 * Frame 2048, hop 256 at 44.1 kHz as in the paper — the same times at another rate.
 * Frame k starts W / 2 before sample k · hop (W = half the frame length; silence before the
 * start and after the end): d(τ) measures around start + (W + τ) / 2, so the measured
 * position lies τ / 2 behind k · hop (the paper does not define the time reference; set by Claude,
 * cross-checked on vocadito). Pure C++ without Qt; the same call gives the same values.
 */
#pragma once

#include <cstdint>
#include <vector>

namespace lumi::loop
{

/// As in the paper (§2.2): 480 steps of 10 cents from 55 Hz.
inline constexpr int kPYinSteps = 480;
inline constexpr double kPYinBottomHz = 55.0;
/// Frame and hop at 44.1 kHz (§3).
inline constexpr int kPYinFrame441 = 2048;
inline constexpr int kPYinHop441 = 256;

/// The settings; the defaults are those of the paper.
struct PYinSettings
{
    /// The mean of the beta distribution of the thresholds (0.10, 0.15 or 0.20 in the paper; α = 2). 0.20 as the default
    /// (decision Patrik PY1 a, S169): on vocadito the best F-measure (94.2 % versus 91.4 % with 0.10) and the fewest wrong
    /// frames; on synthetic singing the paper slightly prefers 0.10 (report
    /// docs/modellierung/wave-clips/proben/S169_pyin_vocadito.md).
    double thresholdMean = 0.20;
    double pa = 0.01;            ///< weight of the smallest d′ if no period lies below the threshold (Eq. 5)
    double changes = 0.01;       ///< voiced / unvoiced transition per frame (Eq. 7)
    int jumpSteps = 25;       ///< the pitch jumps at most this far per frame (Eq. 8)
};

/// A candidate from stage 1.
struct PYinCandidate
{
    double hz = 0.0;
    double p = 0.0;  ///< its probability (Eq. 4)
};

/// The contour: per frame the frequency (0 = unvoiced) and how certain stage 1 was of a tone.
struct PitchContour
{
    int rate = 0;
    int step = 0;              ///< samples per frame
    std::vector<float> hz;        ///< per frame; 0 = unvoiced
    std::vector<float> voiced; ///< per frame the sum of the candidates (0 … 1)

    [[nodiscard]] double timeS(std::size_t frame) const { return rate > 0 ? static_cast<double>(frame) * step / rate : 0.0; }
    [[nodiscard]] bool operator==(const PitchContour&) const = default;
};

/// Stage 1 alone, for tests: the candidates of the frame around sample `center` (mono).
[[nodiscard]] std::vector<PYinCandidate> pyinCandidates(const std::vector<double>& mono, int rate, std::int64_t center,
                                                       const PYinSettings& settings = {});

/// Measure the contour: `stereo` (left and right interleaved; measured on their centre) at `rate`.
[[nodiscard]] PitchContour measurePitchContour(const std::vector<float>& stereo, int rate,
                                                     const PYinSettings& settings = {});

/// The frequency of the step `velocityLevel` (0 … 479) of the HMM.
[[nodiscard]] double pyinStepHz(int velocityLevel);

}  // namespace lumi::loop
