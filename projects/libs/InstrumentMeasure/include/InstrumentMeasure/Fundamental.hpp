/**
 * @file Fundamental.hpp
 * @brief The fundamental from the partials — a second, independent pitch measurement (Instrumente_IC_Konzept.md 34k-3)
 *
 * **What for:** with a weak fundamental YIN (B2) jumps to ratios of the partials (finding S192 on the original of
 * family 2), and the tuner's measurement (`ZupfStimmen`, IC) only looks for the strongest peak within ±60 cents around the
 * note — if the fundamental is missing, it measures noise. This measurement reads the fundamental from the **partials
 * at the measured pitch** (ZV12 a / ZV14 a: never at the nominal frequency): it does not need the fundamental in the
 * signal.
 *
 * **Method:** an excerpt with a Hann window; for each partial k = 1 … `maximum` the peak of |X(f)| near the
 * prediction (first k·estimate within ±50 cents on a grid of 1 cent, then golden-section search to 10⁻⁵ cent), taken
 * only if it lies inside (not at the edge of the search range) and at most `lowerLimitDb` below the strongest partial.
 * From the peaks f_k the law of the stiff string f_k = k·f₀·√(1 + B·k²) as a weighted straight line (f_k/k)² = f₀² +
 * f₀²B·k² (weight amplitude²; with a single partial B = 0); a second pass searches around the prediction of the first
 * within ±20 cents. The amplitude spectrum of a sine under a real envelope is symmetric around its frequency — so the
 * peak sits on the frequency even with decaying partials.
 *
 * Without Qt.
 */
#pragma once

#include <span>

namespace lumi::measure
{

/// What `fundamentalFromPartials` found.
struct Fundamental
{
    double hz = 0.0;     ///< f₀ of the straight line
    double stiffness = 0.0; ///< B (0 = harmonic)
    int partials = 0;   ///< number of partials that supported the line
    bool found = false;
};

/// The fundamental of a signal from its partials (see header): `estimateHz` is the prediction (the note or a first
/// measurement, accurate to ±50 cents), the excerpt starts at `abS` and lasts `durationS`.
[[nodiscard]] Fundamental fundamentalFromPartials(std::span<const double> signal, int rate, double estimateHz, double fromS = 0.1, double durationS = 0.4,
                                             int maximum = 12, double lowerLimitDb = -60.0);

}  // namespace lumi::measure
