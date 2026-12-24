/**
 * @file Statistik.hpp
 * @brief Der statistische Teil des Koerpers oberhalb der gerechneten Moden: die Groessen aus
 *        den gerechneten Moden geschaetzt, die Moden daraus mit festem Samen gezogen
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S146–S148: KB1 a,
 *        PL31c-5 a, ST1 a; Stufe 31c-5c)
 *
 * **Groessen (ST1 a)** aus dem oberen Band der gerechneten Moden (obere Haelfte des Fensters,
 * beim Steinway 2,5–5 kHz): die Modendichte n(f) als Gerade, ueber das Ende fortgesetzt (eine
 * fallende Gerade wird waagrecht — die Dichte einer Platte faellt nicht); je Stegpunkt die
 * Streuung der Formwerte (quadratisches Mittel); je Hoerort der Betrag des Abstrahlgewichts
 * (quadratisches Mittel — dieselbe Leistung wie die gerechneten Moden). Die Daempfung folgt
 * demselben Gesetz wie die gerechneten Moden (RT-0425 Gl. 1), damit es an der Grenze keine Naht
 * gibt; tragen die gerechneten Moden Anteile je Werkstoff (DM1 a), gilt deren Mittel im Band mit
 * denselben Verlustfaktoren je Werkstoff (`verlustfaktorAusAnteilen`).
 *
 * **Ziehung** wie Boutillon & Ege 2013: f_{ν+1} = f_ν + r / n(f_ν) mit r nach Rayleigh (Gl. 23,
 * 24: p(x) = πx/2 · exp(−πx²/4), Mittel 1); je Stegpunkt ein Formwert normal verteilt mit
 * seiner Streuung, je Hoerort ein Gewicht mit seinem Betrag und gleichverteilter Phase. Die
 * Stegpunkte sind unabhaengig voneinander (ST1 a).
 *
 * **Zufall** mit eigenem Generator (SplitMix64) und eigenen Umrechnungen — dieselbe Folge auf
 * jedem Compiler und jeder Standardbibliothek (std::*_distribution legt die Folge nicht fest).
 *
 * Reines C++ ohne Qt und ohne fremde Bibliothek.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace lumi::body
{

/// Die Groessen des statistischen Teils (was die Koerperdatei traegt).
struct StatisticalPart
{
    double fromHz = 0.0;   ///< hier beginnt er (die obere Grenze der gerechneten Moden)
    double toHz = 0.0;   ///< hier endet er
    double density = 0.0;  ///< n(vonHz), Moden je Hz
    double rise = 0.0;  ///< dn/df, Moden je Hz²; ≥ 0
    Damping damping;
    std::vector<double> materialShare;   ///< Mittel der Anteile je Werkstoff im Band (DM1 a); leer = nur das Gesetz
    std::vector<double> materialLoss;  ///< je Werkstoff sein Verlustfaktor, 0 = das Gesetz
    std::vector<double> bridgeSpread;  ///< je Stegpunkt das quadratische Mittel der Formwerte, 1/√kg
    std::vector<double> listeningMagnitude;    ///< je Hoerort das quadratische Mittel von |G|, √kg/m²
    /// KQ35-2 a (S206): der Betrag des Winkels, um den jede gezogene Mode den Steg gegen die Senkrechte bewegt, Grad;
    /// das Vorzeichen wird je Mode gezogen. 0 = senkrecht — dann wird nichts gezogen (Bit fuer Bit wie vorher).
    double bridgeAngleDegrees = 0.0;
    /// KQ35-1 a (S206): > 0 — zu jeder gezogenen Mode kommt eine zweite, die den Steg nur parallel zur Decke bewegt:
    /// auf halbem Weg zur naechsten gezogenen Mode, Daempfung wie die Mode, ohne Abstrahlung, Formwert = dieser Anteil
    /// mal der senkrechte Formwert der Mode. 0 = keine.
    double parallelShare = 0.0;
    std::uint64_t seed = 0;
    double bandFromHz = 0.0;  ///< woraus geschaetzt wurde (zur Auskunft)
    double bandToHz = 0.0;
    int bandModes = 0;

    [[nodiscard]] double densityAt(double f) const { return density + rise * (f - fromHz); }

    [[nodiscard]] bool operator==(const StatisticalPart&) const = default;
};

/// SplitMix64 (Steele, Lea & Flood 2014) — klein, schnell, auf jedem Compiler gleich.
class Random
{
public:
    explicit Random(std::uint64_t seed) : m_state(seed) {}

    std::uint64_t next()
    {
        std::uint64_t z = (m_state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    /// gleichverteilt in (0, 1) — nie genau 0 oder 1
    double uniform() { return (static_cast<double>(next() >> 11) + 0.5) * (1.0 / 9007199254740992.0); }

    /// Rayleigh mit Mittel 1 (Boutillon & Ege Gl. 24): Umkehr der Verteilung 1 − exp(−πx²/4)
    double rayleigh() { return std::sqrt(-4.0 * std::log(uniform()) / std::numbers::pi); }

    /// normal verteilt, Mittel 0, Streuung 1 (Box-Muller, je Aufruf ein Paar, eines verworfen); die
    /// beiden Zuege in getrennten Anweisungen — in einem Ausdruck legt C++ ihre Reihenfolge nicht fest
    double normal()
    {
        const double u = uniform();
        const double v = uniform();
        return std::sqrt(-2.0 * std::log(u)) * std::cos(2.0 * std::numbers::pi * v);
    }

private:
    std::uint64_t m_state;
};

/// Ab diesem Anteil der Bewegungsenergie in der Luft zaehlt eine Mode nicht zur Schaetzung (KQ66 a, S215): der
/// statistische Teil setzt die Moden des Bodens fort, nicht die Laengsmoden eines Rohrs, das dort nicht mehr gilt.
inline constexpr double kStatisticsAirLimit = 0.5;

/// Schaetzt die Groessen aus den gerechneten Moden (aufsteigend) im Band [bandVon, bandBis), ohne die Moden mit
/// `luftAnteil` ab `kStatistikLuftGrenze` (KQ66 a); der Teil beginnt bei `vonHz` (der oberen Grenze des gerechneten
/// Fensters) und endet bei `bisHz`. Leer (dichte = 0), wenn im Band weniger als zehn Moden liegen.
[[nodiscard]] inline StatisticalPart estimate(const std::vector<ModeInBody>& computed, double bandFrom, double bandTo,
                                                double fromHz, double toHz, Damping damping, std::uint64_t seed,
                                                std::vector<double> materialLoss = {})
{
    StatisticalPart st;
    st.fromHz = fromHz;
    st.toHz = toHz;
    st.damping = damping;
    st.materialLoss = std::move(materialLoss);
    st.seed = seed;
    st.bandFromHz = bandFrom;
    st.bandToHz = bandTo;
    std::vector<const ModeInBody*> band;
    for (const ModeInBody& m : computed)
        if (m.frequencyHz >= bandFrom && m.frequencyHz < bandTo && m.airShare < kStatisticsAirLimit) band.push_back(&m);
    st.bandModes = static_cast<int>(band.size());
    if (band.size() < 10 || !(bandTo > bandFrom)) return st;

    // Dichte: Zaehlung in zehn Stuecken, eine Gerade durch die Mitten (kleinste Quadrate)
    constexpr int kPieces = 10;
    const double width = (bandTo - bandFrom) / kPieces;
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (int i = 0; i < kPieces; ++i)
    {
        const double a = bandFrom + i * width, b = a + width;
        const double number = static_cast<double>(std::count_if(band.begin(), band.end(), [&](const ModeInBody* m) {
            return m->frequencyHz >= a && m->frequencyHz < b;
        }));
        const double x = (a + b) / 2.0, y = number / width;
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
    }
    const double denominator = kPieces * sxx - sx * sx;
    const double slope = (kPieces * sxy - sx * sy) / denominator;
    const double intercept = (sy - slope * sx) / kPieces;
    st.rise = std::max(0.0, slope);
    st.density = slope > 0.0 ? intercept + slope * fromHz : sy / kPieces;

    // Streuung je Stegpunkt und Betrag je Hoerort, quadratisch gemittelt
    const std::size_t ns = band.front()->atBridgePoint.size(), nh = band.front()->radiation.size();
    st.bridgeSpread.assign(ns, 0.0);
    st.listeningMagnitude.assign(nh, 0.0);
    for (const ModeInBody* m : band)
    {
        for (std::size_t j = 0; j < ns; ++j) st.bridgeSpread[j] += m->atBridgePoint[j] * m->atBridgePoint[j];
        for (std::size_t h = 0; h < nh; ++h) st.listeningMagnitude[h] += std::norm(m->radiation[h]);
    }
    for (double& v : st.bridgeSpread) v = std::sqrt(v / static_cast<double>(band.size()));
    for (double& v : st.listeningMagnitude) v = std::sqrt(v / static_cast<double>(band.size()));

    // Anteile je Werkstoff (DM1 a): das Mittel im Band, wenn jede Mode dort welche traegt
    const std::size_t nw = band.front()->materialShare.size();
    if (nw > 0 && std::all_of(band.begin(), band.end(), [nw](const ModeInBody* m) { return m->materialShare.size() == nw; }))
    {
        st.materialShare.assign(nw, 0.0);
        for (const ModeInBody* m : band)
            for (std::size_t w = 0; w < nw; ++w) st.materialShare[w] += m->materialShare[w];
        for (double& v : st.materialShare) v /= static_cast<double>(band.size());
    }
    return st;
}

/// Zieht die Moden des statistischen Teils, aufsteigend, in [vonHz, bisHz). Derselbe Teil gibt
/// immer dieselben Moden. `hauptPunkte` (S304): so viele Stegpunkte liegen auf dem Hauptsteg; die dahinter (ein weiterer
/// Steg) ziehen ihre Formwerte aus einer eigenen Folge — sonst verschoebe jeder neue Punkt alle folgenden Moden.
[[nodiscard]] inline std::vector<ModeInBody> drawModes(const StatisticalPart& st,
                                                      std::size_t mainPoints = std::numeric_limits<std::size_t>::max())
{
    std::vector<ModeInBody> modes;
    if (!(st.density > 0.0) || !(st.toHz > st.fromHz)) return modes;
    Random random(st.seed), furtherRandom(st.seed ^ 0x5DEECE66D1CE4E5Bull);
    double f = st.fromHz;
    for (;;)
    {
        f += random.rayleigh() / st.densityAt(f);
        if (f >= st.toHz) break;
        ModeInBody m;
        m.frequencyHz = f;
        m.materialShare = st.materialShare;
        m.lossFactor = lossFactorFromShares(st.damping, f, st.materialShare, st.materialLoss);
        for (std::size_t j = 0; j < st.bridgeSpread.size(); ++j)
            m.atBridgePoint.push_back(st.bridgeSpread[j] * (j < mainPoints ? random : furtherRandom).normal());
        for (const double b : st.listeningMagnitude)
        {
            const double phase = 2.0 * std::numbers::pi * random.uniform();
            m.radiation.push_back(std::polar(b, phase));
        }
        // KQ35-2 a: die Richtung am Steg, Vorzeichen gezogen — nur mit einem Winkel, sonst bleibt die Folge wie vorher
        if (st.bridgeAngleDegrees != 0.0) m.bridgeAngleDegrees = random.uniform() < 0.5 ? st.bridgeAngleDegrees : -st.bridgeAngleDegrees;
        modes.push_back(std::move(m));
    }
    if (!(st.parallelShare > 0.0) || modes.size() < 2) return modes;
    // KQ35-1 a: je Mode eine zweite nur parallel zur Decke, auf halbem Weg zur naechsten; nichts wird dafuer gezogen
    std::vector<ModeInBody> all;
    all.reserve(2 * modes.size() - 1);
    for (std::size_t i = 0; i < modes.size(); ++i)
    {
        all.push_back(modes[i]);
        if (i + 1 == modes.size()) break;
        ModeInBody p;
        p.frequencyHz = 0.5 * (modes[i].frequencyHz + modes[i + 1].frequencyHz);
        p.lossFactor = modes[i].lossFactor;
        p.materialShare = modes[i].materialShare;
        for (std::size_t j = 0; j < modes[i].atBridgePoint.size(); ++j) p.atBridgePoint.push_back(st.parallelShare * modes[i].verticalAt(j));
        p.radiation.assign(modes[i].radiation.size(), std::complex<double>{0.0, 0.0});
        p.bridgeAngleDegrees = 90.0;
        all.push_back(std::move(p));
    }
    return all;
}

}  // namespace lumi::koerper
