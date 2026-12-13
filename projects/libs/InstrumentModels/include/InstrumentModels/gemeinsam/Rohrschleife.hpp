/**
 * @file Rohrschleife.hpp
 * @brief Gemeinsam: die linearen Teile der Schleife eines Blechblasinstruments — Reflexion und Abstrahlung des Rests der
 *        Bohrung hinter dem Zylinder als FIR fester Laenge (Rechenfassung 2, 34m-7a; die Schleife selbst ist
 *        `gemeinsam/Wellenschleife`)
 *
 * **Rest** (Bohrung hinter dem Zylinder bis zur Abstrahlung): die Reflexion R(ω) = (Z − Z_c)/(Z + Z_c) mit den
 * Wandverlusten des Zylinders hin und zurueck, e^(−2(Γ − ik)L_z), und der Druck in 1 m je ankommender Welle aus der
 * Uebertragungsmatrix (`gemeinsam/Rohr`); beides als FIR durch die inverse FFT, fest gekuerzt, das letzte Fuenftel
 * weich ausgeblendet (Herleitung `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §2.2, §9.6: Reflexion
 * 2048 Takte, Abstrahlung 512). Die Abstrahlung aus der Leistung ueber alle Richtungen (LR26 a, `abstrahlFaktor`).
 *
 * **Bis 34m-7b** stand hier auch die Schleife der Rechenfassung 1 (Kessel als Volumen, `Rohrschleife`, Filter auf 99,99 %
 * der Energie gekuerzt; IC T5 a) — mit LR28 a entfernt (Rechenfassung 2 ersetzt 1; die Uebernahme ist mit S247 belegt).
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentModels/gemeinsam/Rohr.hpp"

#include <vector>

namespace lumi::kern
{

/// Die linearen Teile einer Schleife: Reflexion und Abstrahlung als FIR.
struct SchleifenFilter
{
    std::vector<double> reflexion;   ///< p⁻ am Zylinderende je p⁺ dort (inkl. Wandverluste des Zylinders hin und zurueck)
    std::vector<double> abstrahlung; ///< Druck in 1 m je p⁺ am Zylinderende
    double zylinderZc = 0.0;
};

/// Ein Skalarprodukt in vier Teilsummen fester Reihenfolge (E1 a: dieselbe Reihenfolge bei jedem Aufruf, ohne
/// fast-math parallel rechenbar).
[[nodiscard]] double skalarprodukt(const double* a, const double* b, std::size_t n);

/// Eine Geschichte rueckwaerts und doppelt geschrieben: `daten()[k]` ist der Wert vor k Eintraegen, zusammenhaengend
/// (das Skalarprodukt mit einem FIR laeuft ohne Modulo).
class Verlauf
{
public:
    explicit Verlauf(std::size_t n = 1) : m_n(n < 1 ? 1 : n), m_w(2 * m_n, 0.0) {}
    void schiebe(double x)
    {
        m_kopf = m_kopf == 0 ? m_n - 1 : m_kopf - 1;
        m_w[m_kopf] = x;
        m_w[m_kopf + m_n] = x;
    }
    [[nodiscard]] const double* daten() const { return m_w.data() + m_kopf; }

private:
    std::size_t m_n;
    std::vector<double> m_w;
    std::size_t m_kopf = 0;
};

/// Die Laenge der FFT, aus der die Filter fester Laenge entstehen (Aufloesung 2,9 Hz bei 48 kHz).
inline constexpr std::size_t kFestFft = std::size_t{1} << 14;

/// Ein FIR fester Laenge aus seinem Spektrum (n/2 + 1 Werte): die ersten `laenge` Werte der inversen FFT, das letzte
/// Fuenftel weich ausgeblendet, ohne Kuerzung nach der Energie.
[[nodiscard]] std::vector<double> firFest(const std::vector<Komplex>& spektrum, std::size_t n, std::size_t laenge);

/// Der Faktor der Abstrahlung ueber ka = 1 (LR26 a, Patrik S269): der Druck in 1 m aus der Leistung ueber alle
/// Richtungen, |p| = |U_Ende|·√(ρc·Re Z_L/(4π)), statt des Monopols ωρ|U_Ende|/(4π) — als Faktor auf den Monopol mit dem
/// Betrag √(4πc·Re Z_L/(ρω²)), minimalphasig (reelles Cepstrum), auf n/2 + 1 Bins. Fuer kleine ka 1; mit Daempfer die
/// Restflaeche als Oeffnung; geschlossen oder ideal ueberall 1. Begruendung und Zahlen:
/// `docs/modellierung/lippe-rohr/proben/2026-12-13_S269_messfall_34m7a.md` §3, §4.
[[nodiscard]] std::vector<Komplex> abstrahlFaktor(const Bohrung& b, int rate, std::size_t n = kFestFft, const Luft& luft = {});

/// Die Filter fuer einen Rest `rest` hinter einem Zylinder mit Radius `zylinderRadiusM` je Zylinderlaenge in `laengen`
/// (die Verluste des Zylinders gehen mit der Laenge ein; die Uebertragung des Rests wird je Frequenz einmal gerechnet,
/// auf Threads — das Ergebnis haengt nicht an der Zahl der Threads). Reflexion 2048 und Abstrahlung 512 Takte treffen die
/// Zielgroessen (§2.2: ±5 Cent, ±10 %; Abstrahlung an den Teiltoenen bis 7 kHz 0,23 dB an der Posaune, 0,28 dB an der
/// Trompete).
[[nodiscard]] std::vector<SchleifenFilter> schleifenFilterFestJe(const Bohrung& rest, double zylinderRadiusM,
                                                                 const std::vector<double>& laengen, int rate,
                                                                 std::size_t reflexionTakte = 2048, std::size_t abstrahlungTakte = 512,
                                                                 const Luft& luft = {});

/// Dasselbe fuer eine Laenge.
[[nodiscard]] SchleifenFilter schleifenFilterFest(const Bohrung& rest, double zylinderRadiusM, double zylinderLaengeM, int rate,
                                                  std::size_t reflexionTakte = 2048, std::size_t abstrahlungTakte = 512,
                                                  const Luft& luft = {});

}  // namespace lumi::kern
