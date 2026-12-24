/**
 * @file Anblasschwelle.hpp
 * @brief Pruefstand Anblasschwelle am Kern `lipReed` (Klasse 7; Instrumente_IC_Konzept.md 34m-4): die lineare
 *        Stabilitaetsanalyse an einer Eingangsimpedanz, die Impedanz, die die Lippe im Kern sieht, und die Schwelle des
 *        Kerns im Zeitbereich
 *
 * **Analyse** (aus `docs/modellierung/lippe-rohr/proben/2026-12-06_S246_schwelle_linear.cpp`, Modell wie die Vorlage und
 * wie Mattéoli u. a. 2021, arXiv 2112.08751, Gl. 1–3): Lippe ÿ + (ω_L/Q)·ẏ + ω_L²·(h − H) = Δp/µ, Fluss
 * u = w·h·√(2Δp/ρ), p = Z·U. Um das Gleichgewicht linearisiert gilt an der Schwelle 1/Z + A·G + B = 0 mit
 * A = w·√(2Δp₀/ρ), B = w·h₀/√(2ρΔp₀), G = (1/µ)/(ω_L² − Ω² + iΩω_L/Q). Je Ω gibt der Imaginaerteil A (also Δp₀), der
 * Realteil den Rest; seine Nullstellen sind Schwellen. Gegen die Probe erweitert: ein Gleichanteil Z₀ der Impedanz (die
 * Schleife des Kerns traegt einen, weil das gekuerzte Filter bei 0 Hz nicht genau −1 reflektiert) — das Gleichgewicht
 * haengt dann am Druck ueber der Lippe Δp₀, der Blasdruck ist P = Δp₀ + Z₀·U₀. Mit Z₀ = 0 rechnet die Analyse wie die
 * Probe (das Raster ohne aufsummierte Schritte).
 *
 * **Die Impedanz im Kern** (`schleifenImpedanz`; seit 34m-7b nach LR28 a an der Rechenfassung 2): das Rohr des Kerns
 * (die Schleife mit Eingangsglied, linear, bzw. der modale Resonator) mit einem Fluss-Impuls angestossen; der Druck an
 * der Lippe p = vorher + D·U durch die FFT. Lippe und Rohr loesen im selben Takt — die Verschiebung um einen Takt der
 * Rechenfassung 1 (`ohneTakt`) entfaellt.
 *
 * **Die Schwelle im Kern** (`kernSchwelle`): der Kern mit fester Lippe und festem Druck, der Druck in 0,1 s angehoben
 * (der Knick am Ende stoesst die Schwingung klein an); ueber der Schwelle waechst der Druck im Kessel zwischen den
 * Fenstern 0,30–0,60 s und 1,20–1,50 s (je um die Ausgleichsgerade, weil sich der Gleichdruck langsam setzt; am Alphorn
 * waechst die Schwingung knapp ueber der Schwelle nur mit σ ≈ 1–3 1/s) oder steht schon gross (Spitze–Spitze ueber
 * 10 % des Blasdrucks). Gesucht auf
 * einem Raster von 13 Punkten in ln P (ueber der Schwelle kann das Schwingen bei hohem Druck wieder verloeschen), dann
 * gehalbiert zwischen dem letzten Punkt darunter und dem ersten darueber; der Ton aus den Nulldurchgaengen des Kessels im
 * zweiten Fenster beim kleinsten Druck darueber. Dazu das Mass des Stimmers (`stimmerSchwelle`: Schwankung ≥ 0,3 nach
 * 0,4 s, Anblasen der Vorgabe), ebenso gesucht.
 *
 * Ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentModels/brass/Brass.hpp"

#include <functional>
#include <vector>

namespace lumi::measure
{

/// Die Lippe fuer die Analyse.
struct LipLinear
{
    double massPerArea = 1.3;  ///< µ, kg/m²
    /// 34m-10g-2b (S288): µ(f_L) = µ · (f_L / masseBeiHz)^masseExponent; 0 Hz = fest
    double massAtHz = 0.0;
    double massExponent = 0.0;
    double qFactor = 5.0;
    double widthM = 0.01;
    double gapM = 2.9e-4;       ///< Ruhespalt H (fest, wenn `spaltMalHz` 0)
    double gapTimesHz = 0.0;      ///< > 0: H = spaltMalHz / f_L (Mattéoli u. a. 2021 nach Elliott & Bowsher 1982)
    /// Mit `spaltMalHz`: H = spaltMalHz · f_L^(−spaltExponent) (Trompete und Alphorn nach Doc u. a. 2023 Tab. II,
    /// Herleitung S250 §3.2, §3.3: 0,333 bzw. 0,608); 1 = wie oben.
    double gapExponent = 1.0;
    /// 34m-10g (LB1-1 a): die zweite Schwingung nach innen (Cullen u. a. 2000) — K = K1 − a2 · K2 mit w2 = Verhaeltnis · w_L;
    /// Staerke 0 = ohne (die Analyse rechnet wie mit einer Schwingung)
    double transverseStrength = 0.0;
    double transverseRatio = 1.18;
    double transverseQFactor = 24.0;
    /// 34m-10g-2e (LQ1 a, S291): a2 als Gesetz ueber der Lippenfrequenz, a2 · (f_L / `querBeiHz`)^Exponent, hoechstens
    /// `querHoechstens`; 0 Hz = fest
    double transverseAtHz = 0.0;
    double transverseExponent = 0.0;
    double transverseMax = 5.0;
    double transverseRounding = 0.0;  ///< 34m-10g-2d (S292): `BlechSpiel::lippeQuerRundung`; 0 = harter Knick
    /// 34m-10g-2a (LF1 a, S287): die Luft am Spalt (Dichte in der Stroemung nach Bernoulli); `lippeAus` nimmt die des Spiels
    core_models::Air air;
};

/// Die Lippe eines Spiels.
[[nodiscard]] LipLinear lipFrom(const core_models::brass::BrassPerformance& s);

/// Die Admittanz Y = 1/Z auf einem Raster (vonHz + i·schrittHz) und der Gleichanteil der Impedanz.
struct AdmittanceGrid
{
    double fromHz = 15.0;
    double stepHz = 0.1;
    std::vector<core_models::Complex> y;
    double dcZ = 0.0;  ///< Z bei 0 Hz, Pa·s/m³ (die genaue Bohrung: 0)
};

/// Das Raster aus einer Impedanz z(f) (mit allem, was die Lippe sieht).
[[nodiscard]] AdmittanceGrid gridFrom(const std::function<core_models::Complex(double)>& z, double fromHz, double toHz,
                                        double stepHz = 0.1, double dcZ = 0.0);

/// Das Raster der genauen Bohrung eines Spiels bei Zusatzlaenge `zusatzM` (das Mundstueck ist Teil der Bohrung).
[[nodiscard]] AdmittanceGrid gridOfBore(const core_models::brass::BrassPerformance& s, double extraM, double toHz = 1400.0,
                                               double stepHz = 0.1);

/// Eine Spitze von |Z|.
struct ImpedancePeak
{
    double hz = 0.0;
    double magnitude = 0.0;  ///< |Z|, Pa·s/m³
};

/// Die Spitzen von |Z| auf dem Raster (parabolisch nachgeschaerft).
[[nodiscard]] std::vector<ImpedancePeak> peaksFrom(const AdmittanceGrid& r);

/// Eine Schwelle; `druckPa` 0: keine.
struct Threshold
{
    double pressurePa = 0.0;   ///< Blasdruck P = Δp₀ + Z₀·U₀
    double hz = 0.0;        ///< Ton an der Schwelle
    double lipHz = 0.0;
    double gapM = 0.0;    ///< h₀ im Gleichgewicht
};

/// Die kleinste Schwelle bei Lippenfrequenz `lippeHz` (Ton zwischen f_L und 2,5·f_L).
[[nodiscard]] Threshold thresholdAt(const AdmittanceGrid& r, const LipLinear& l, double lipHz);

/// Je Spitze die kleinste Schwelle ueber f_L (das Tal der U-Kurve), f_L von `lippeVonHz` in Schritten von 0,5 % bis
/// `lippeBisHz`; zugeordnet der Spitze unter dem Ton.
struct PeakThreshold
{
    ImpedancePeak peak;
    Threshold threshold;
};
[[nodiscard]] std::vector<PeakThreshold> thresholdPerPeak(const AdmittanceGrid& r, const LipLinear& l,
                                                              double lipFromHz = 30.0, double lipToHz = 1100.0);

/// Die Impedanz, die die Lippe im Kern sieht (siehe Kopf), auf `rate` Hz.
struct LoopImpedance
{
    std::vector<core_models::Complex> z;  ///< je Bin der FFT
    double binHz = 0.0;
    double dcZ = 0.0;          ///< Z bei 0 Hz (die Summe der Antwort)
    bool hasDecayed = true;       ///< falsch: die Antwort klingt in der Messzeit nicht ab (die Schleife allein ist nicht passiv)
    int rate = 48000;
    /// Z bei f (linear zwischen den Bins)
    [[nodiscard]] core_models::Complex at(double hz) const;
};
[[nodiscard]] LoopImpedance loopImpedance(const core_models::brass::BrassPerformance& s, double extraM, int rate = 48000);

/// Die Schwelle des Kerns im Zeitbereich bei Lippenfrequenz `lippeHz` (siehe Kopf), gesucht zwischen `vonPa` und `bisPa`.
struct CoreThreshold
{
    double pressurePa = 0.0;  ///< 0: bis `bisPa` keine
    double hz = 0.0;       ///< Ton knapp ueber der Schwelle (Nulldurchgaenge im Kessel)
    bool belowFrom = false; ///< schon bei `vonPa` ueber der Schwelle
};
[[nodiscard]] CoreThreshold coreThreshold(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double fromPa,
                                        double toPa, int steps = 10);

/// Dasselbe nach dem Mass des Stimmers (Schwankung ≥ 0,3 nach 0,4 s); ohne Ton.
[[nodiscard]] CoreThreshold tunerThreshold(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double fromPa,
                                           double toPa, int steps = 10);

/// Ein Lauf des Kerns bei festem Druck (fuer Messfaelle): Wachstum σ (1/s) zwischen den Fenstern, Spitze–Spitze im
/// zweiten Fenster ueber dem Blasdruck, Ton aus den Nulldurchgaengen, Druck im Kessel gemittelt.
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

/// Der Druck im Kessel je Frame bei festem Druck wie in `kernLauf` (fuer Bilder in Messfaellen), `dauerS` lang.
[[nodiscard]] std::vector<double> cupContour(const core_models::brass::BrassPerformance& s, double lipHz, double extraM, double pressurePa,
                                                double durationS);

}  // namespace lumi::messung
