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

#include "InstrumentBody/Auswertung.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <limits>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace lumi::koerper
{

/// Die Groessen des statistischen Teils (was die Koerperdatei traegt).
struct StatistischerTeil
{
    double vonHz = 0.0;   ///< hier beginnt er (die obere Grenze der gerechneten Moden)
    double bisHz = 0.0;   ///< hier endet er
    double dichte = 0.0;  ///< n(vonHz), Moden je Hz
    double anstieg = 0.0;  ///< dn/df, Moden je Hz²; ≥ 0
    Daempfung daempfung;
    std::vector<double> werkstoffAnteil;   ///< Mittel der Anteile je Werkstoff im Band (DM1 a); leer = nur das Gesetz
    std::vector<double> werkstoffVerlust;  ///< je Werkstoff sein Verlustfaktor, 0 = das Gesetz
    std::vector<double> stegStreuung;  ///< je Stegpunkt das quadratische Mittel der Formwerte, 1/√kg
    std::vector<double> hoerBetrag;    ///< je Hoerort das quadratische Mittel von |G|, √kg/m²
    /// KQ35-2 a (S206): der Betrag des Winkels, um den jede gezogene Mode den Steg gegen die Senkrechte bewegt, Grad;
    /// das Vorzeichen wird je Mode gezogen. 0 = senkrecht — dann wird nichts gezogen (Bit fuer Bit wie vorher).
    double stegWinkelGrad = 0.0;
    /// KQ35-1 a (S206): > 0 — zu jeder gezogenen Mode kommt eine zweite, die den Steg nur parallel zur Decke bewegt:
    /// auf halbem Weg zur naechsten gezogenen Mode, Daempfung wie die Mode, ohne Abstrahlung, Formwert = dieser Anteil
    /// mal der senkrechte Formwert der Mode. 0 = keine.
    double parallelAnteil = 0.0;
    std::uint64_t samen = 0;
    double bandVonHz = 0.0;  ///< woraus geschaetzt wurde (zur Auskunft)
    double bandBisHz = 0.0;
    int bandModen = 0;

    [[nodiscard]] double dichteBei(double f) const { return dichte + anstieg * (f - vonHz); }

    [[nodiscard]] bool operator==(const StatistischerTeil&) const = default;
};

/// SplitMix64 (Steele, Lea & Flood 2014) — klein, schnell, auf jedem Compiler gleich.
class Zufall
{
public:
    explicit Zufall(std::uint64_t samen) : m_zustand(samen) {}

    std::uint64_t naechste()
    {
        std::uint64_t z = (m_zustand += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    /// gleichverteilt in (0, 1) — nie genau 0 oder 1
    double gleich() { return (static_cast<double>(naechste() >> 11) + 0.5) * (1.0 / 9007199254740992.0); }

    /// Rayleigh mit Mittel 1 (Boutillon & Ege Gl. 24): Umkehr der Verteilung 1 − exp(−πx²/4)
    double rayleigh() { return std::sqrt(-4.0 * std::log(gleich()) / std::numbers::pi); }

    /// normal verteilt, Mittel 0, Streuung 1 (Box-Muller, je Aufruf ein Paar, eines verworfen); die
    /// beiden Zuege in getrennten Anweisungen — in einem Ausdruck legt C++ ihre Reihenfolge nicht fest
    double normal()
    {
        const double u = gleich();
        const double v = gleich();
        return std::sqrt(-2.0 * std::log(u)) * std::cos(2.0 * std::numbers::pi * v);
    }

private:
    std::uint64_t m_zustand;
};

/// Ab diesem Anteil der Bewegungsenergie in der Luft zaehlt eine Mode nicht zur Schaetzung (KQ66 a, S215): der
/// statistische Teil setzt die Moden des Bodens fort, nicht die Laengsmoden eines Rohrs, das dort nicht mehr gilt.
inline constexpr double kStatistikLuftGrenze = 0.5;

/// Schaetzt die Groessen aus den gerechneten Moden (aufsteigend) im Band [bandVon, bandBis), ohne die Moden mit
/// `luftAnteil` ab `kStatistikLuftGrenze` (KQ66 a); der Teil beginnt bei `vonHz` (der oberen Grenze des gerechneten
/// Fensters) und endet bei `bisHz`. Leer (dichte = 0), wenn im Band weniger als zehn Moden liegen.
[[nodiscard]] inline StatistischerTeil schaetze(const std::vector<ModeImKoerper>& gerechnet, double bandVon, double bandBis,
                                                double vonHz, double bisHz, Daempfung daempfung, std::uint64_t samen,
                                                std::vector<double> werkstoffVerlust = {})
{
    StatistischerTeil st;
    st.vonHz = vonHz;
    st.bisHz = bisHz;
    st.daempfung = daempfung;
    st.werkstoffVerlust = std::move(werkstoffVerlust);
    st.samen = samen;
    st.bandVonHz = bandVon;
    st.bandBisHz = bandBis;
    std::vector<const ModeImKoerper*> band;
    for (const ModeImKoerper& m : gerechnet)
        if (m.frequenzHz >= bandVon && m.frequenzHz < bandBis && m.luftAnteil < kStatistikLuftGrenze) band.push_back(&m);
    st.bandModen = static_cast<int>(band.size());
    if (band.size() < 10 || !(bandBis > bandVon)) return st;

    // Dichte: Zaehlung in zehn Stuecken, eine Gerade durch die Mitten (kleinste Quadrate)
    constexpr int kStuecke = 10;
    const double breite = (bandBis - bandVon) / kStuecke;
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (int i = 0; i < kStuecke; ++i)
    {
        const double a = bandVon + i * breite, b = a + breite;
        const double zahl = static_cast<double>(std::count_if(band.begin(), band.end(), [&](const ModeImKoerper* m) {
            return m->frequenzHz >= a && m->frequenzHz < b;
        }));
        const double x = (a + b) / 2.0, y = zahl / breite;
        sx += x;
        sy += y;
        sxx += x * x;
        sxy += x * y;
    }
    const double nenner = kStuecke * sxx - sx * sx;
    const double steigung = (kStuecke * sxy - sx * sy) / nenner;
    const double achse = (sy - steigung * sx) / kStuecke;
    st.anstieg = std::max(0.0, steigung);
    st.dichte = steigung > 0.0 ? achse + steigung * vonHz : sy / kStuecke;

    // Streuung je Stegpunkt und Betrag je Hoerort, quadratisch gemittelt
    const std::size_t ns = band.front()->amStegpunkt.size(), nh = band.front()->abstrahlung.size();
    st.stegStreuung.assign(ns, 0.0);
    st.hoerBetrag.assign(nh, 0.0);
    for (const ModeImKoerper* m : band)
    {
        for (std::size_t j = 0; j < ns; ++j) st.stegStreuung[j] += m->amStegpunkt[j] * m->amStegpunkt[j];
        for (std::size_t h = 0; h < nh; ++h) st.hoerBetrag[h] += std::norm(m->abstrahlung[h]);
    }
    for (double& v : st.stegStreuung) v = std::sqrt(v / static_cast<double>(band.size()));
    for (double& v : st.hoerBetrag) v = std::sqrt(v / static_cast<double>(band.size()));

    // Anteile je Werkstoff (DM1 a): das Mittel im Band, wenn jede Mode dort welche traegt
    const std::size_t nw = band.front()->werkstoffAnteil.size();
    if (nw > 0 && std::all_of(band.begin(), band.end(), [nw](const ModeImKoerper* m) { return m->werkstoffAnteil.size() == nw; }))
    {
        st.werkstoffAnteil.assign(nw, 0.0);
        for (const ModeImKoerper* m : band)
            for (std::size_t w = 0; w < nw; ++w) st.werkstoffAnteil[w] += m->werkstoffAnteil[w];
        for (double& v : st.werkstoffAnteil) v /= static_cast<double>(band.size());
    }
    return st;
}

/// Zieht die Moden des statistischen Teils, aufsteigend, in [vonHz, bisHz). Derselbe Teil gibt
/// immer dieselben Moden. `hauptPunkte` (S304): so viele Stegpunkte liegen auf dem Hauptsteg; die dahinter (ein weiterer
/// Steg) ziehen ihre Formwerte aus einer eigenen Folge — sonst verschoebe jeder neue Punkt alle folgenden Moden.
[[nodiscard]] inline std::vector<ModeImKoerper> ziehe(const StatistischerTeil& st,
                                                      std::size_t hauptPunkte = std::numeric_limits<std::size_t>::max())
{
    std::vector<ModeImKoerper> moden;
    if (!(st.dichte > 0.0) || !(st.bisHz > st.vonHz)) return moden;
    Zufall zufall(st.samen), weitere(st.samen ^ 0x5DEECE66D1CE4E5Bull);
    double f = st.vonHz;
    for (;;)
    {
        f += zufall.rayleigh() / st.dichteBei(f);
        if (f >= st.bisHz) break;
        ModeImKoerper m;
        m.frequenzHz = f;
        m.werkstoffAnteil = st.werkstoffAnteil;
        m.verlustfaktor = verlustfaktorAusAnteilen(st.daempfung, f, st.werkstoffAnteil, st.werkstoffVerlust);
        for (std::size_t j = 0; j < st.stegStreuung.size(); ++j)
            m.amStegpunkt.push_back(st.stegStreuung[j] * (j < hauptPunkte ? zufall : weitere).normal());
        for (const double b : st.hoerBetrag)
        {
            const double phase = 2.0 * std::numbers::pi * zufall.gleich();
            m.abstrahlung.push_back(std::polar(b, phase));
        }
        // KQ35-2 a: die Richtung am Steg, Vorzeichen gezogen — nur mit einem Winkel, sonst bleibt die Folge wie vorher
        if (st.stegWinkelGrad != 0.0) m.stegWinkelGrad = zufall.gleich() < 0.5 ? st.stegWinkelGrad : -st.stegWinkelGrad;
        moden.push_back(std::move(m));
    }
    if (!(st.parallelAnteil > 0.0) || moden.size() < 2) return moden;
    // KQ35-1 a: je Mode eine zweite nur parallel zur Decke, auf halbem Weg zur naechsten; nichts wird dafuer gezogen
    std::vector<ModeImKoerper> alle;
    alle.reserve(2 * moden.size() - 1);
    for (std::size_t i = 0; i < moden.size(); ++i)
    {
        alle.push_back(moden[i]);
        if (i + 1 == moden.size()) break;
        ModeImKoerper p;
        p.frequenzHz = 0.5 * (moden[i].frequenzHz + moden[i + 1].frequenzHz);
        p.verlustfaktor = moden[i].verlustfaktor;
        p.werkstoffAnteil = moden[i].werkstoffAnteil;
        for (std::size_t j = 0; j < moden[i].amStegpunkt.size(); ++j) p.amStegpunkt.push_back(st.parallelAnteil * moden[i].senkrechtAm(j));
        p.abstrahlung.assign(moden[i].abstrahlung.size(), std::complex<double>{0.0, 0.0});
        p.stegWinkelGrad = 90.0;
        alle.push_back(std::move(p));
    }
    return alle;
}

}  // namespace lumi::koerper
