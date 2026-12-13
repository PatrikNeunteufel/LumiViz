/**
 * @file Rohrschleife.hpp
 * @brief Gemeinsam: die Schleife eines Blechblasinstruments mit Wanderwellen — Kessel des Mundstuecks, ein
 *        zylindrisches Stueck als Verzoegerung (veraenderlich: Posaunenzug; druckabhaengig: Schmettern), der Rest der
 *        Bohrung als Reflexion und Abstrahlung aus der Uebertragungsmatrix (FRAGEN_KONSOLIDIERT T5 a, Entscheid Patrik
 *        2026-10-29: „der zylindrische Zug der Posaune als veränderliche Verzögerung, das Schmettern als
 *        druckabhängige Verzögerung im Zylinder innerhalb der Schleife (Cooper & Abel 2010) — es gehört zum Kern“)
 *
 * **Aufbau** (vom Mund zum Schallstueck):
 * 1. *Kessel* mit Volumen V (Nachgiebigkeit C = V/(ρc²)): ṗ_k = (U_Lippe − U_aus)/C, U_aus = (p_k − 2·p⁻)/Z_c — die
 *    Welle in den Zylinder ist p⁺ = p_k − p⁻ (der Kessel als konzentriertes Glied am Eingang; Hals und Seele offen).
 * 2. *Zylinder* der Laenge L_z (Radius r_z): p⁺ laeuft hin mit der Geschwindigkeit c + β·p⁺/(ρc) (β = (γ + 1)/2 —
 *    die Ausbreitung endlicher Amplitude nach Burgers, wie bei Cooper & Abel 2010 als druckabhaengige Verzoegerung;
 *    Lehrbuch, offen); ueberholt ein spaeterer Wert einen frueheren, verschmelzen sie (Stoss). Die Laenge kann sich je
 *    Takt aendern (Zug), die Verzoegerung wird gebrochen interpoliert. Zurueck laeuft die Welle linear.
 * 3. *Rest* (Bohrung hinter dem Zylinder bis zur Abstrahlung): die Reflexion R(ω) = (Z − Z_c)/(Z + Z_c) und die
 *    Abstrahlung (Druck im Abstand 1 m, Monopol ρ/(4π)·dU_Ende/dt) je ankommender Welle aus der Uebertragungsmatrix
 *    (`gemeinsam/Rohr`), dazu die Wandverluste des Zylinders (hin und zurueck, e^(−2(Γ − ik)L_z)); beides als FIR durch
 *    die inverse FFT, gefenstert, bis 99,99 % der Energie.
 *
 * **Abweichung vom Entwurf (begruendet):** T5 a nennt „Moden der Eingangsimpedanz je Griff, gekoppelt ueber
 * Wanderwellen wie bei Maestre 2018“; Maestre stellt die Reflexion modal dar, hier ist sie die abgetastete
 * Impulsantwort derselben linearen Bohrung (FIR) — gleichwertig fuer den Klang, ohne Anpassung von Polen an eine
 * glatte Reflexion. Die Moden der Eingangsimpedanz bleiben fuer die Vorhersage der Register (`impedanzModen`).
 *
 * Uebernommen aus IC `rechnung/gemeinsam/` (Vorlage unter `harvest/`), die Rechnung wortgleich; geaendert
 * (Instrumente_IC_Konzept.md 34m-2, Uebernahme-Journal J92): Namensraum und Includes.
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentModels/gemeinsam/Rohr.hpp"

#include <deque>
#include <vector>

namespace lumi::kern
{

/// Die linearen Teile einer Schleife, vorab je Griff: Reflexion und Abstrahlung als FIR.
struct SchleifenFilter
{
    std::vector<double> reflexion;   ///< p⁻ am Zylinderende je p⁺ dort (inkl. Wandverluste des Zylinders hin und zurueck)
    std::vector<double> abstrahlung; ///< Druck in 1 m je p⁺ am Zylinderende
    double zylinderZc = 0.0;
};

/// Die Filter fuer einen Rest `rest` hinter einem Zylinder mit Radius `zylinderRadiusM` und Laenge `zylinderLaengeM`
/// (die Verluste des Zylinders gehen mit dieser Laenge ein). `laengeMax` Takte hoechstens.
[[nodiscard]] SchleifenFilter schleifenFilter(const Bohrung& rest, double zylinderRadiusM, double zylinderLaengeM, int rate,
                                              const Luft& luft = {}, std::size_t laengeMax = 8192);

/// Ein Skalarprodukt in vier Teilsummen fester Reihenfolge (E1 a: dieselbe Reihenfolge bei jedem Aufruf, ohne
/// fast-math parallel rechenbar) — dasselbe, das die Schleife rechnet.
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

/// Die Filter der Rechenfassung 2 (34m-7a): wie `schleifenFilter`, aber mit fester Laenge (Herleitung S250 §2.2 und §9.6:
/// die Kuerzung auf 99,99 % der Energie kostete bis 17 % Hoehe und 8 Cent; Reflexion 2048 Takte haelt ±5 Cent, ±10 %) und
/// die Abstrahlung mit `abstrahlFaktor` (LR26 a; 512 Takte treffen das Ziel an den Teiltoenen bis 7 kHz auf 0,23 dB an der
/// Posaune, 0,28 dB an der Trompete).
[[nodiscard]] SchleifenFilter schleifenFilterFest(const Bohrung& rest, double zylinderRadiusM, double zylinderLaengeM, int rate,
                                                  std::size_t reflexionTakte = 2048, std::size_t abstrahlungTakte = 512,
                                                  const Luft& luft = {});

/// Die Schleife im Zeitbereich.
class Rohrschleife
{
public:
    Rohrschleife(SchleifenFilter filter, double kesselVolumenM3, double zylinderLaengeM, int rate, const Luft& luft = {});

    /// Der Druck im Kessel (bekannt vor dem Fluss dieses Takts).
    [[nodiscard]] double kesselDruck() const { return m_pk; }
    /// Den Fluss der Lippe in diesem Takt eintragen und einen Takt weiter; liefert den abgestrahlten Druck.
    double schritt(double flussLippe);
    /// Die Laenge des Zylinders ab dem naechsten Takt (Zug); haelt sie in [kleinste, groesste] der Puffer.
    void setzeZylinderLaenge(double laengeM);
    /// Das Schmettern an/aus (β = 0: lineare Ausbreitung).
    void setzeNichtlinear(double beta) { m_beta = beta; }
    /// Ein zweiter Satz Filter (vor dem ersten Takt), zwischen denen `setzeMischung` linear mischt — die Reflexion und
    /// Abstrahlung einer Bohrung, deren Ende sich in der Note aendert (Wah-Wah: die Hand am Harmon, T3b a). Die Mischung
    /// der Impulsantworten ist die Impulsantwort der gemischten Uebertragung (linear), nicht die einer Zwischenstellung
    /// der Hand (Naeherung, offen).
    void setzeZweitFilter(SchleifenFilter zweit);
    /// 0 = der erste Satz, 1 = der zweite.
    void setzeMischung(double w) { m_mischung = w; }

private:
    SchleifenFilter m_f;
    SchleifenFilter m_zweit;
    bool m_mitZweit = false;
    double m_mischung = 0.0;
    Luft m_luft;
    double m_rate;
    double m_c;         // Nachgiebigkeit des Kessels
    double m_kesselPol = 0.0;
    double m_pk = 0.0;  // Druck im Kessel
    double m_laenge;
    double m_beta = 1.2;
    double m_zeit = 0.0;
    // die Welle hin: (Ankunftszeit am Ende in Takten, Wert); die Ankunftszeiten sind nicht fallend
    std::deque<std::pair<double, double>> m_hin;
    double m_letzteAnkunft = -1e300;
    std::vector<double> m_historie;  // p⁺ am Zylinderende, rueckwaerts, doppelt (zusammenhaengend lesbar)
    std::size_t m_kopf = 0;
    std::vector<double> m_zurueck;  // p⁻ auf dem Rueckweg (Ring, feste Verzoegerung L/c gerechnet beim Eintragen)
    std::size_t m_pos = 0;
};

}  // namespace lumi::kern
