/**
 * @file Wellenschleife.hpp
 * @brief Gemeinsam: die Schleife der Rechenfassung 2 fuer Blechblasinstrumente (Klasse 7, 34m-7a) — Mundstueck und
 *        Mundrohr als Eingangsglied vor dem Zylinder, im selben Takt mit der Lippe geloest; der Zylinder als
 *        Verzoegerung (Zug, Schmettern); der Rest der Bohrung als Reflexion und Abstrahlung fester Laenge, je zwei
 *        Saetze nach Zuglaenge bzw. Griff gemischt (LR20 a)
 *
 * **Herleitung** (`docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §2.1): das Eingangsglied ist ein
 * Zweitor mit der Kettenmatrix [p₁; U₁] = [[A, B], [C, D]]·[p₂; U₂] aus `gemeinsam/Rohr` — Tor 1 an der Lippe, Tor 2 am
 * Anfang des Zylinders mit der Wellenimpedanz Z_c, dort p₂ = p⁺ + p⁻, U₂ = (p⁺ − p⁻)/Z_c. Daraus (det = 1)
 *
 * - p⁺ = H_tu·U + H_rr·p⁻ mit H_tu = Z_c/(Z_c·C + D), H_rr = (D − Z_c·C)/(D + Z_c·C)
 * - p_Lippe = H_zz·U + H_zr·p⁻ mit H_zz = (Z_c·A + B)/(Z_c·C + D), H_zr = 2/(Z_c·C + D)
 *
 * Die vier Antworten sind die des Glieds mit reflexionsfreiem Abschluss Z_c, also kurz; als FIR fester Laenge aus der
 * inversen FFT (512 Takte, §2.2: die Resonanz von Kessel und Engnis klingt gegen Z_c nur langsam ab). h_zz[0] ist der
 * **Durchgriff** des laufenden Flusses: der Druck an der Lippe ist p = `vorher()` + `durchgriff()`·U, die Lippe loest
 * ihre Gleichung im selben Takt (dieselbe Schnittstelle wie `RohrKern` und `ModalKern`).
 *
 * **Je Takt n:** vorher = Σ_{k≥1} h_zz[k]·U[n−k] + Σ_{k≥0} h_zr[k]·p⁻[n−k]; die Lippe gibt U[n];
 * p⁺[n] = Σ h_tu[k]·U[n−k] + Σ h_rr[k]·p⁻[n−k] laeuft in den Zylinder (Geschwindigkeit c + β·p⁺/(ρc) wie in
 * `Rohrschleife`, β = 0 linear); am Ende des Zylinders Reflexion und Abstrahlung als FIR ueber die Geschichte am Ende;
 * die reflektierte Welle kommt nach L/c (gebrochen gelesen) als p⁻ am Eingang an.
 *
 * **Abstrahlung** nach LR26 a (Patrik S269): der Druck in 1 m aus der Leistung ueber alle Richtungen (`abstrahlFaktor`).
 *
 * **Mischung** (§2.2 Punkt 3, §9.6): die Verluste des Zylinders folgen dem Zug. Zwei Saetze (Zug zu / ganz, Griff
 * offen / alle Ventile) werden linear gemischt — die Mischung der Impulsantworten ist die Impulsantwort der gemischten
 * Uebertragung (wie `Rohrschleife::setzeZweitFilter`).
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentModels/gemeinsam/Rohrschleife.hpp"

#include <algorithm>
#include <deque>
#include <string>
#include <vector>

namespace lumi::kern
{

/// Eine Bohrung, geteilt fuer die Schleife: Eingangsglied (Lippe bis Anfang des Zylinders), Zylinder, Rest.
struct GeteilteBohrung
{
    Bohrung eingang;
    double zylinderRadiusM = 0.006;
    double zylinderLaengeM = 0.5;  ///< ohne Zug und Ventile
    Bohrung rest;
    std::string herkunft;
};

/// Die ganze Bohrung (fuer die genaue Eingangsimpedanz), der Zylinder um `zusatzM` verlaengert.
[[nodiscard]] Bohrung ganzeBohrung(const GeteilteBohrung& g, double zusatzM = 0.0);

/// Das Eingangsglied als vier FIR.
struct Eingangsglied
{
    std::vector<double> zz;  ///< Druck an der Lippe je Fluss der Lippe (zz[0] = Durchgriff)
    std::vector<double> zr;  ///< Druck an der Lippe je p⁻ am Anfang des Zylinders
    std::vector<double> tu;  ///< p⁺ je Fluss der Lippe
    std::vector<double> rr;  ///< p⁺ je p⁻ (Reflexion des Glieds von hinten)
    double zylinderZc = 0.0;
};

/// Das Eingangsglied aus der Bohrung `eingang` vor einem Zylinder mit Radius `zylinderRadiusM`, `takte` lang.
[[nodiscard]] Eingangsglied eingangsglied(const Bohrung& eingang, double zylinderRadiusM, int rate, std::size_t takte = 512,
                                          const Luft& luft = {});

/// Die Eingangsimpedanz, die die Lippe an der Schleife sieht, im Frequenzbereich an den abgetasteten Filtern:
/// Z = H_zz + H_zr·G·H_tu/(1 − H_rr·G), G = R(ω)·e^(−2iωL/c), R gemischt (1 − w)·R_a + w·R_b (§2.2). `b` darf leer sein.
[[nodiscard]] Komplex schleifenImpedanz(const Eingangsglied& glied, const SchleifenFilter& a, const SchleifenFilter& b, double w,
                                        double zylinderLaengeM, double hz, int rate, const Luft& luft = {});

/// Die Antwort eines FIR bei f.
[[nodiscard]] Komplex firAntwort(const std::vector<double>& h, double hz, int rate);

/// Die Schleife im Zeitbereich.
class Wellenschleife
{
public:
    Wellenschleife(Eingangsglied glied, SchleifenFilter satz, double zylinderLaengeM, int rate, const Luft& luft = {});

    /// Der zweite Satz (vor dem ersten Takt), zwischen denen `setzeMischung` linear mischt (Zug, Ventile).
    void setzeZweitSatz(SchleifenFilter zweit);
    /// Zwei Saetze bei geschlossener Hand am Daempfer (Wah-Wah, vor dem ersten Takt): zum ersten bzw. zweiten Satz.
    /// Gemischt wird bilinear: (1 − h)·[(1 − w)·A + w·B] + h·[(1 − w)·C + w·D].
    void setzeHandSaetze(SchleifenFilter zuA, SchleifenFilter zuB);
    /// w: 0 = der erste Satz, 1 = der zweite.
    void setzeMischung(double w) { m_mischung = w; }
    /// h: 0 = Hand offen, 1 = Hand zu.
    void setzeHand(double h) { m_hand = h; }
    /// Die Laenge des Zylinders ab dem naechsten Takt (Zug, Ventile).
    void setzeZylinderLaenge(double laengeM);
    /// Das Schmettern nach LR12 a: die Welle laeuft hin mit c + β·(p⁺ − p⁺₀)/(ρc), p⁺₀ der Gleichanteil (Tiefpass erster
    /// Ordnung `eckHz`; Herleitung S250 §7.1 — der Gleichanteil des mittleren Flusses verschob sonst den Ton). β = 0 linear
    /// (Vorgabe).
    void setzeNichtlinear(double beta, double eckHz = 2.0);

    /// Der Druck an der Lippe aus der Vergangenheit (ohne den Fluss dieses Takts).
    [[nodiscard]] double vorher() const { return m_vorher; }
    /// So viel Druck je m³/s Fluss in diesem Takt.
    [[nodiscard]] double durchgriff() const { return m_glied.zz.empty() ? 0.0 : m_glied.zz.front(); }
    /// Den Fluss dieses Takts eintragen und einen Takt weiter; liefert den abgestrahlten Druck dieses Takts.
    double nachher(double fluss);

private:
    void bereite();

    void groesseAmEnde();
    /// 34m-7c: Reflexion und Abstrahlung am Ende aus der Geschichte `h`, nach Zug und Hand gemischt (linear, dasselbe
    /// Modell auf jedem Weg). Der Zug in Bewegung (Mischung anders als im Takt davor): die Ausgaenge der Saetze gemischt
    /// wie bis S269, bis zu vier Skalarprodukte je Art. Der Zug in Ruhe: die Saetze einmal nach dem Zug gemischt; bewegt
    /// sich die Hand, zwei Skalarprodukte je Art und die Ausgaenge gemischt, steht auch sie, die Filter einmal nach der Hand
    /// gemischt und ein Skalarprodukt je Art.
    void reflexionUndAbstrahlung(const double* h, double& refl, double& abstr);
    /// Die Saetze nach dem Zug gemischt (`m_offen`, `m_zu`), neu nur fuer ein neues w.
    void nachDemZug(double w);
    static void mischeSatz(const SchleifenFilter& a, const SchleifenFilter& b, double x, SchleifenFilter& aus);

    SchleifenFilter m_offen, m_zu;  ///< nach dem Zug gemischt: Hand offen, Hand zu
    SchleifenFilter m_gemischt;     ///< dazu nach der Hand
    double m_zugFuer = -1.0, m_handFuer = -1.0;    ///< wofuer `m_offen` / `m_zu` und `m_gemischt` gelten
    double m_letzteW = -1.0, m_letzteHand = -1.0;  ///< Mischung und Hand im Takt davor

    Eingangsglied m_glied;
    SchleifenFilter m_a;
    SchleifenFilter m_b;
    SchleifenFilter m_c;
    SchleifenFilter m_d;
    bool m_mitB = false;
    bool m_mitHand = false;
    double m_mischung = 0.0;
    double m_hand = 0.0;
    Luft m_luft;
    double m_rate;
    double m_laenge;
    double m_beta = 0.0;
    double m_gleichPol = 0.0;
    double m_gleich = 0.0;
    double m_zeit = 0.0;
    double m_vorher = 0.0;
    double m_abgestrahlt = 0.0;
    Verlauf m_fluss;
    Verlauf m_zurueckAmEingang;
    Verlauf m_amEnde;
    std::deque<std::pair<double, double>> m_hin;  // (Ankunft am Ende in Takten, p⁺)
    double m_letzteAnkunft = -1e300;
    std::vector<double> m_zurueck;  // Ring: Reflexion am Ende, je Takt
    std::size_t m_pos = 0;
};

}  // namespace lumi::kern
