/**
 * @file Grundton.cpp
 * @brief Loop: den Grundton einer Aufnahme messen (Stufe 11a, Schritt 3)
 */

#include "loop/Fundamental.hpp"

#include "loop/Instrument.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

constexpr std::int64_t kWindowMax = 2048;  ///< so viele Abtastwerte werden je Stelle verglichen
constexpr std::int64_t kFramesMin = 1024;   ///< darunter wird nicht gemessen
constexpr int kPositions = 5;                 ///< an so vielen Stellen der Aufnahme
constexpr double kThreshold = 0.15;          ///< darunter gilt eine Verschiebung als Periode
constexpr double kThresholdWide = 0.30;      ///< ohne eine solche: das kleinste, wenn es darunter liegt
constexpr double kSilentLevel = 1e-3;             ///< eine Stelle unter diesem Pegel zaehlt nicht
constexpr double kAgreementSemitones = 0.5;     ///< so nah muessen die Stellen beieinander liegen

/// Die Periode an einer Stelle, in Abtastwerten (mit Bruchteil); 0 = keine.
double periodAt(const std::vector<double>& mono, std::int64_t ab, std::int64_t window, std::int64_t tauFrom,
                  std::int64_t tauTo)
{
    // die Abweichung von sich selbst je Verschiebung, bezogen auf ihren laufenden Mittelwert
    std::vector<double> d(static_cast<std::size_t>(tauTo + 1), 1.0);
    double sum = 0.0;
    for (std::int64_t tau = 1; tau <= tauTo; ++tau)
    {
        double deviation = 0.0;
        for (std::int64_t j = 0; j < window; ++j)
        {
            const double delta = mono[static_cast<std::size_t>(ab + j)] - mono[static_cast<std::size_t>(ab + j + tau)];
            deviation += delta * delta;
        }
        sum += deviation;
        d[static_cast<std::size_t>(tau)] = sum > 0.0 ? deviation * static_cast<double>(tau) / sum : 1.0;
    }
    // die erste Verschiebung unter der Schwelle, bis in ihr Tal — so gewinnt die Periode
    // und nicht ihr Doppeltes
    std::int64_t best = 0;
    for (std::int64_t tau = tauFrom; tau <= tauTo; ++tau)
    {
        if (d[static_cast<std::size_t>(tau)] >= kThreshold) continue;
        while (tau + 1 <= tauTo && d[static_cast<std::size_t>(tau + 1)] < d[static_cast<std::size_t>(tau)]) ++tau;
        best = tau;
        break;
    }
    if (best == 0)
    {
        std::int64_t smallest = tauFrom;
        for (std::int64_t tau = tauFrom; tau <= tauTo; ++tau)
            if (d[static_cast<std::size_t>(tau)] < d[static_cast<std::size_t>(smallest)]) smallest = tau;
        if (d[static_cast<std::size_t>(smallest)] >= kThresholdWide) return 0.0;
        best = smallest;
    }
    // zwischen den Abtastwerten: der Scheitel einer Parabel durch drei Punkte
    if (best > tauFrom && best < tauTo)
    {
        const double a = d[static_cast<std::size_t>(best - 1)];
        const double b = d[static_cast<std::size_t>(best)];
        const double c = d[static_cast<std::size_t>(best + 1)];
        const double denominator = a - 2.0 * b + c;
        if (std::abs(denominator) > 1e-12) return static_cast<double>(best) + 0.5 * (a - c) / denominator;
    }
    return static_cast<double>(best);
}

}  // namespace

Fundamental measureFundamental(const std::vector<float>& stereo, int rate, std::int64_t abFrame)
{
    Fundamental result;
    const auto all = static_cast<std::int64_t>(stereo.size() / 2);
    const std::int64_t ab = std::clamp<std::int64_t>(abFrame, 0, all);
    const std::int64_t frames = all - ab;
    if (rate <= 0 || frames < kFramesMin) return result;

    std::vector<double> mono(static_cast<std::size_t>(frames));
    double peak = 0.0;
    for (std::int64_t t = 0; t < frames; ++t)
    {
        const auto i = static_cast<std::size_t>(2 * (ab + t));
        mono[static_cast<std::size_t>(t)] = 0.5 * (static_cast<double>(stereo[i]) + stereo[i + 1]);
        peak = std::max(peak, std::abs(mono[static_cast<std::size_t>(t)]));
    }
    if (peak < kSilentLevel) return result;

    // ein Fenster und dahinter Platz fuer die laengste Verschiebung
    const std::int64_t window = std::min(kWindowMax, frames / 2);
    const auto tauFrom = std::max<std::int64_t>(2, static_cast<std::int64_t>(rate / kFundamentalToHz));
    const std::int64_t tauTo = std::min(static_cast<std::int64_t>(rate / kFundamentalFromHz), frames - window - 1);
    if (tauTo <= tauFrom + 2) return result;

    // die Stellen: hinter dem Anschlag, ueber die erste Haelfte verteilt — dort klingt ein Ton am klarsten
    const std::int64_t performance = frames - window - tauTo - 1;
    std::vector<double> semitones;
    int measured = 0;
    for (int position = 0; position < kPositions; ++position)
    {
        const std::int64_t from = performance <= 0 ? 0 : static_cast<std::int64_t>(static_cast<double>(performance) * (0.10 + 0.125 * position));
        double energy = 0.0;
        for (std::int64_t j = 0; j < window; ++j) energy += mono[static_cast<std::size_t>(from + j)] * mono[static_cast<std::size_t>(from + j)];
        if (std::sqrt(energy / static_cast<double>(window)) < kSilentLevel) continue;  // hier ist nichts zu hoeren
        ++measured;
        const double period = periodAt(mono, from, window, tauFrom, tauTo);
        if (period > 0.0) semitones.push_back(69.0 + 12.0 * std::log2(rate / period / 440.0));
        if (performance <= 0) break;  // die Aufnahme reicht nur fuer eine Stelle
    }
    if (semitones.empty() || 2 * static_cast<int>(semitones.size()) < measured) return result;

    std::sort(semitones.begin(), semitones.end());
    const double center = semitones[semitones.size() / 2];
    // einig: wenigstens die Haelfte der gemessenen Stellen liegt beim mittleren Wert
    double sum = 0.0;
    int agreeing = 0;
    for (const double value : semitones)
        if (std::abs(value - center) <= kAgreementSemitones)
        {
            sum += value;
            ++agreeing;
        }
    if (2 * agreeing < measured) return result;

    const double tone = sum / agreeing;
    result.found = true;
    result.hz = 440.0 * std::exp2((tone - 69.0) / 12.0);
    result.height = static_cast<int>(std::lround(tone));
    result.cent = (tone - result.height) * 100.0;
    return result;
}

QString fundamentalText(const Fundamental& fundamental)
{
    if (!fundamental.found) return {};
    const auto cent = static_cast<int>(std::lround(fundamental.cent));
    if (cent == 0) return toneName(fundamental.height);
    return QStringLiteral("%1 %2%3 ct").arg(toneName(fundamental.height), cent > 0 ? QStringLiteral("+") : QString()).arg(cent);
}

}  // namespace lumi::loop
