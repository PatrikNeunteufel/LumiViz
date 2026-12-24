/**
 * @file PYin.cpp
 * @brief Loop: der Tonhoehenverlauf mit pYIN nach Mauch & Dixon 2014 (Stufe 15g, S169)
 */

#include "loop/PYin.hpp"

#include "InstrumentCore/Fft.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <map>

namespace lumi::loop
{

namespace
{

constexpr int kThresholds = 100;  ///< 0,01 … 1 in Schritten von 0,01 (§2.1)
constexpr double kMinusInfinity = -std::numeric_limits<double>::infinity();

/// Rahmen (halbe Laenge W) und Schritt bei `rate`: dieselben Zeiten wie 2048 / 256 bei 44,1 kHz.
struct Dimensions
{
    std::int64_t half = 0;
    std::int64_t step = 0;
};

Dimensions dimensionsAt(int rate)
{
    return {std::max<std::int64_t>(64, std::llround(kPYinFrame441 / 2.0 * rate / 44100.0)),
            std::max<std::int64_t>(1, std::llround(static_cast<double>(kPYinHop441) * rate / 44100.0))};
}

/// Die Gewichte der Schwellen: Beta(2, β) mit dem verlangten Mittelwert, an 0,01 … 1 genommen
/// und auf 1 gebracht (§2.1, Bild 2; α = 2, siehe Kopf von PYin.hpp).
std::array<double, kThresholds> thresholdWeights(double mean)
{
    const double beta = 2.0 / std::clamp(mean, 0.01, 0.9) - 2.0;
    std::array<double, kThresholds> p{};
    double sum = 0.0;
    for (int i = 0; i < kThresholds; ++i)
    {
        const double s = (i + 1) / 100.0;
        p[static_cast<std::size_t>(i)] = s * std::pow(1.0 - s, beta - 1.0);
        sum += p[static_cast<std::size_t>(i)];
    }
    for (double& w : p) w /= sum;
    return p;
}

/// Die normierte Differenzfunktion d′(τ), τ = 0 … W − 1, fuer den Rahmen ab `anfang` (2W Werte,
/// ausserhalb von `mono` Stille). d(τ) = r(0) + r_τ(0) − 2 r(τ) (Gl. 3), r ueber die FFT.
std::vector<double> normalizedDifference(const std::vector<double>& mono, std::int64_t start, std::int64_t half)
{
    const std::size_t length = core_models::powerOfTwoFrom(static_cast<std::size_t>(2 * half));
    std::vector<double> a(length, 0.0);
    std::vector<double> b(length, 0.0);
    const auto n = static_cast<std::int64_t>(mono.size());
    for (std::int64_t j = 0; j < 2 * half; ++j)
    {
        const std::int64_t i = start + j;
        const double x = i >= 0 && i < n ? mono[static_cast<std::size_t>(i)] : 0.0;
        b[static_cast<std::size_t>(j)] = x;
        if (j < half) a[static_cast<std::size_t>(j)] = x;
    }
    std::vector<std::complex<double>> fa(length / 2 + 1);
    std::vector<std::complex<double>> fb(length / 2 + 1);
    core_models::fft().forward(a, fa);
    core_models::fft().forward(b, fb);
    for (std::size_t k = 0; k < fa.size(); ++k) fa[k] = std::conj(fa[k]) * fb[k];
    std::vector<double> r(length, 0.0);
    core_models::fft().backward(fa, r);  // r(τ) = Σ_j x_j x_{j+τ}, j < W (Gl. 2)

    // die Energie je Fenster der Laenge W ab τ: r_τ(0)
    std::vector<double> squareSum(static_cast<std::size_t>(2 * half + 1), 0.0);
    for (std::int64_t j = 0; j < 2 * half; ++j)
        squareSum[static_cast<std::size_t>(j + 1)] = squareSum[static_cast<std::size_t>(j)] + b[static_cast<std::size_t>(j)] * b[static_cast<std::size_t>(j)];
    const auto energy = [&](std::int64_t tau) {
        return squareSum[static_cast<std::size_t>(tau + half)] - squareSum[static_cast<std::size_t>(tau)];
    };

    std::vector<double> dn(static_cast<std::size_t>(half), 1.0);
    double sum = 0.0;
    for (std::int64_t tau = 1; tau < half; ++tau)
    {
        const double d = std::max(0.0, energy(0) + energy(tau) - 2.0 * r[static_cast<std::size_t>(tau)]);
        sum += d;
        dn[static_cast<std::size_t>(tau)] = sum > 0.0 ? d * static_cast<double>(tau) / sum : 1.0;
    }
    return dn;
}

/// Die Frequenz der Periode τ, parabolisch zwischen den Nachbarn verfeinert wie bei YIN.
double refinedHz(const std::vector<double>& dn, int rate, std::int64_t tau)
{
    const double l = dn[static_cast<std::size_t>(tau - 1)];
    const double m = dn[static_cast<std::size_t>(tau)];
    const double r = dn[static_cast<std::size_t>(tau + 1)];
    const double denominator = l - 2.0 * m + r;
    const double offset = denominator > 0.0 ? std::clamp(0.5 * (l - r) / denominator, -0.5, 0.5) : 0.0;
    return rate / (static_cast<double>(tau) + offset);
}

/// Stufe 1 an einer normierten Differenzfunktion (Gl. 4, 5) mit der **Talregel** (PY2 a, S170;
/// wie librosa `pyin`): je Schwelle s das erste Tal von d′ unter s mit einer Periode im Bereich
/// des HMM, mit seinem Gewicht; ohne eines das tiefste Tal im Bereich mit p_a. Die Frequenz
/// parabolisch verfeinert.
std::vector<PYinCandidate> candidatesFrom(const std::vector<double>& dn, int rate, const std::array<double, kThresholds>& weights,
                                        double pa)
{
    const auto half = static_cast<std::int64_t>(dn.size());
    if (half < 4) return {};
    const auto from = std::max<std::int64_t>(2, static_cast<std::int64_t>(std::ceil(rate / pyinStepHz(kPYinSteps - 1))));
    const auto to = std::min<std::int64_t>(half - 1, static_cast<std::int64_t>(std::floor(rate / kPYinBottomHz)) + 1);
    std::vector<std::int64_t> valleys;
    for (std::int64_t tau = from; tau < to; ++tau)
        if (dn[static_cast<std::size_t>(tau)] <= dn[static_cast<std::size_t>(tau - 1)] &&
            dn[static_cast<std::size_t>(tau)] <= dn[static_cast<std::size_t>(tau + 1)])
            valleys.push_back(tau);
    std::vector<PYinCandidate> candidates;
    if (valleys.empty()) return candidates;
    const std::int64_t lowest = *std::min_element(valleys.begin(), valleys.end(), [&dn](std::int64_t a, std::int64_t b) {
        return dn[static_cast<std::size_t>(a)] < dn[static_cast<std::size_t>(b)];
    });
    std::map<std::int64_t, double> je;
    for (int i = 0; i < kThresholds; ++i)
    {
        const double s = (i + 1) / 100.0;
        const auto first = std::find_if(valleys.begin(), valleys.end(), [&dn, s](std::int64_t t) { return dn[static_cast<std::size_t>(t)] < s; });
        if (first == valleys.end())
            je[lowest] += pa * weights[static_cast<std::size_t>(i)];
        else
            je[*first] += weights[static_cast<std::size_t>(i)];
    }
    for (const auto& [tau, p] : je) candidates.push_back({refinedHz(dn, rate, tau), p});
    return candidates;
}

std::vector<double> monoOf(const std::vector<float>& stereo)
{
    std::vector<double> mono(stereo.size() / 2);
    for (std::size_t i = 0; i < mono.size(); ++i) mono[i] = 0.5 * (static_cast<double>(stereo[2 * i]) + stereo[2 * i + 1]);
    return mono;
}

/// Die Stufe des HMM fuer eine Frequenz; −1 = ausserhalb (55 Hz … knapp 880 Hz).
int stepOf(double hz)
{
    if (hz <= 0.0) return -1;
    const auto velocityLevel = static_cast<int>(std::lround(120.0 * std::log2(hz / kPYinBottomHz)));
    return velocityLevel >= 0 && velocityLevel < kPYinSteps ? velocityLevel : -1;
}

}  // namespace

double pyinStepHz(int velocityLevel)
{
    return kPYinBottomHz * std::pow(2.0, velocityLevel / 120.0);
}

std::vector<PYinCandidate> pyinCandidates(const std::vector<double>& mono, int rate, std::int64_t center,
                                         const PYinSettings& settings)
{
    if (rate <= 0) return {};
    const Dimensions m = dimensionsAt(rate);
    return candidatesFrom(normalizedDifference(mono, center - m.half / 2, m.half), rate, thresholdWeights(settings.thresholdMean),
                         settings.pa);
}

PitchContour measurePitchContour(const std::vector<float>& stereo, int rate, const PYinSettings& e)
{
    PitchContour contour;
    contour.rate = rate;
    if (rate <= 0 || stereo.size() < 2) return contour;
    const Dimensions m = dimensionsAt(rate);
    contour.step = static_cast<int>(m.step);
    const std::vector<double> mono = monoOf(stereo);
    const auto frame = static_cast<std::int64_t>((static_cast<std::int64_t>(mono.size()) + m.step - 1) / m.step);
    const std::array<double, kThresholds> weights = thresholdWeights(e.thresholdMean);

    // --- Stufe 1: je Rahmen die Kandidaten
    // d(τ) vergleicht x_j mit x_(j+τ) fuer j < W: gemessen wird die Periode um Anfang + (W + τ) / 2.
    // Der Rahmen beginnt deshalb W / 2 vor seiner Stelle — sie liegt dann τ / 2 hinter der
    // gemessenen (bei 220 Hz 2,3 ms; mit W vor der Stelle waeren es 11,6 ms zu frueh).
    std::vector<std::vector<PYinCandidate>> candidates(static_cast<std::size_t>(frame));
    for (std::int64_t k = 0; k < frame; ++k)
        candidates[static_cast<std::size_t>(k)] =
            candidatesFrom(normalizedDifference(mono, k * m.step - m.half / 2, m.half), rate, weights, e.pa);

    // --- Stufe 2: das HMM (§2.2) — Zustand = Stufe + M · (gesungen ? 0 : 1)
    const int steps = kPYinSteps;
    const int states = 2 * steps;
    const int jump = std::max(0, e.jumpSteps);
    // die Dreiecksgewichte, je Ausgangsstufe ueber die erreichbaren Stufen auf 1 gebracht (Gl. 8)
    std::vector<double> logNorm(static_cast<std::size_t>(steps));
    for (int i = 0; i < steps; ++i)
    {
        double sum = 0.0;
        for (int d = -jump; d <= jump; ++d)
            if (i + d >= 0 && i + d < steps) sum += jump + 1 - std::abs(d);
        logNorm[static_cast<std::size_t>(i)] = std::log(sum);
    }
    std::vector<double> logTriangle(static_cast<std::size_t>(2 * jump + 1));
    for (int d = -jump; d <= jump; ++d) logTriangle[static_cast<std::size_t>(d + jump)] = std::log(static_cast<double>(jump + 1 - std::abs(d)));
    const double logStays = std::log(1.0 - e.changes);
    const double logChanges = std::log(e.changes);

    // die Beobachtung (Gl. 6): gesungen 0,5 · p*_m, nicht gesungen 0,5 · (1 − Σ p*)
    const auto observation = [&](std::int64_t k, std::vector<double>& log) {
        log.assign(static_cast<std::size_t>(states), kMinusInfinity);
        double sum = 0.0;
        for (const PYinCandidate& c : candidates[static_cast<std::size_t>(k)])
            if (const int velocityLevel = stepOf(c.hz); velocityLevel >= 0)
            {
                double& w = log[static_cast<std::size_t>(velocityLevel)];
                w = std::isinf(w) ? 0.5 * c.p : w + 0.5 * c.p;  // zunaechst linear
                sum += c.p;
            }
        for (int i = 0; i < steps; ++i)
            if (!std::isinf(log[static_cast<std::size_t>(i)])) log[static_cast<std::size_t>(i)] = std::log(log[static_cast<std::size_t>(i)]);
        const double without = std::log(std::max(1e-300, 0.5 * (1.0 - std::min(1.0, sum))));
        for (int i = steps; i < states; ++i) log[static_cast<std::size_t>(i)] = without;
        return sum;
    };

    std::vector<double> delta(static_cast<std::size_t>(states));
    std::vector<double> fresh(static_cast<std::size_t>(states));
    std::vector<double> observations;
    std::vector<std::vector<std::int16_t>> back(static_cast<std::size_t>(frame), std::vector<std::int16_t>(static_cast<std::size_t>(states), 0));
    contour.voiced.assign(static_cast<std::size_t>(frame), 0.0f);
    for (std::int64_t k = 0; k < frame; ++k)
    {
        contour.voiced[static_cast<std::size_t>(k)] = static_cast<float>(std::min(1.0, observation(k, observations)));
        if (k == 0)
        {
            // am Anfang gleich verteilt ueber die Zustaende nicht gesungen
            for (int z = 0; z < states; ++z)
                delta[static_cast<std::size_t>(z)] = z >= steps ? observations[static_cast<std::size_t>(z)] - std::log(static_cast<double>(steps)) : kMinusInfinity;
            continue;
        }
        std::vector<std::int16_t>& from = back[static_cast<std::size_t>(k)];
        for (int z = 0; z < states; ++z)
        {
            if (std::isinf(observations[static_cast<std::size_t>(z)]))
            {
                fresh[static_cast<std::size_t>(z)] = kMinusInfinity;
                continue;
            }
            const int j = z % steps;
            const bool targetSung = z < steps;
            double best = kMinusInfinity;
            int cameFrom = 0;
            for (int d = -jump; d <= jump; ++d)
            {
                const int i = j - d;  // die Ausgangsstufe: j = i + d
                if (i < 0 || i >= steps) continue;
                const double triangle = logTriangle[static_cast<std::size_t>(d + jump)] - logNorm[static_cast<std::size_t>(i)];
                for (int previousSung = 0; previousSung < 2; ++previousSung)
                {
                    const int source = previousSung == 1 ? i : i + steps;
                    const double value = delta[static_cast<std::size_t>(source)] + triangle +
                                        ((previousSung == 1) == targetSung ? logStays : logChanges);
                    if (value > best)
                    {
                        best = value;
                        cameFrom = source;
                    }
                }
            }
            fresh[static_cast<std::size_t>(z)] = best + observations[static_cast<std::size_t>(z)];
            from[static_cast<std::size_t>(z)] = static_cast<std::int16_t>(cameFrom);
        }
        std::swap(delta, fresh);
    }

    // zurueck vom besten Endzustand
    contour.hz.assign(static_cast<std::size_t>(frame), 0.0f);
    if (frame == 0) return contour;
    int z = static_cast<int>(std::max_element(delta.begin(), delta.end()) - delta.begin());
    for (std::int64_t k = frame - 1; k >= 0; --k)
    {
        if (z < steps)
        {
            // gesungen: der Kandidat dieser Stufe mit dem groessten Gewicht, mit seiner verfeinerten Frequenz
            double p = -1.0;
            for (const PYinCandidate& c : candidates[static_cast<std::size_t>(k)])
                if (stepOf(c.hz) == z && c.p > p)
                {
                    p = c.p;
                    contour.hz[static_cast<std::size_t>(k)] = static_cast<float>(c.hz);
                }
        }
        if (k > 0) z = back[static_cast<std::size_t>(k)][static_cast<std::size_t>(z)];
    }
    return contour;
}

}  // namespace lumi::loop
