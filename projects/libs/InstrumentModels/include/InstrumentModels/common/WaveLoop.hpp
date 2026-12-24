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
 * **Laufstrecke im Zylinder (Rechenfassung 3, SS1 a, S277; Herleitung
 * `docs/modellierung/lippe-rohr/2026-12-14_S275_herleitung_ff_periodisch.md` §3, Weg C):** die verlustfreie Ausbreitung
 * mit amplitudenabhaengiger Laufzeit ist die Burgers-Gleichung; ihre Loesung mit Stoessen (Entropieloesung,
 * Flaechenregel: der Stoss laeuft mit dem Mittel der Geschwindigkeiten vor und hinter ihm, Hamilton & Blackstock
 * Gl. 4.162) ist die **obere konkave Huelle** der Punkte (j, Φ_j − j²/2), Φ_j = Σ s, s_j = −L_j/c_j·f_s (Bec & Khanin
 * 2007 §3.1.3): je Takt kommt ein Punkt hinten an, Punkte darunter fallen weg. Eine Kante zwischen Nachbarn ist eine
 * Welle (Ankunft = −Steigung, Wert = Mittel der beiden), eine Kante ueber eine Luecke ein Stoss (Zeit = −Steigung, Sprung
 * = Differenz der Enden). Das Mittel an der Kante daempft im linearen Fall je Umlauf bis cos²(πf/f_s) (an der Trompete
 * 0,93 dB gegen die lineare Analyse, S277); ein Linienzug durch die Charakteristiken der Eckpunkte waere dort genau, setzt
 * aber auf der diskreten Huelle den Stoss an den Fuss der Front zurueck (Gegenprobe S277: 39 Faelle ueber −40 dB am
 * Waechter 34m-K1). Der Linienzug am Ende wird **bandbegrenzt** abgetastet: jeder Sprung als BLEP, jeder Knick, an
 * dem ein Stueck kuerzer als ein halber Takt ist (eine zusammengeschobene Front), als BLAMP (Kaiser-Sinc ±16 Takte,
 * 70 dB, Durchlass bis 0,365 · Rate; Stilson & Smith 1996, Esqueda u. a. 2016); der Vorgriff von 24 Takten liegt in der
 * Laufzeit des Zylinders. Bis Rechenfassung 2 setzte eine ueberholende Ankunft den Stoss an den Fuss der Front und wurde
 * am Takt abgetastet (Faltung und eine zweite Schwingung im ff, Befund K1).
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

#include "InstrumentModels/common/TubeLoop.hpp"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace lumi::core_models
{

/// Eine Bohrung, geteilt fuer die Schleife: Eingangsglied (Lippe bis Anfang des Zylinders), Zylinder, Rest.
struct SplitBore
{
    Bore input;
    double cylinderRadiusM = 0.006;
    double cylinderLengthM = 0.5;  ///< ohne Zug und Ventile
    Bore rest;
    std::string origin;
};

/// Die ganze Bohrung (fuer die genaue Eingangsimpedanz), der Zylinder um `zusatzM` verlaengert.
[[nodiscard]] Bore wholeBore(const SplitBore& g, double extraM = 0.0);

/// Das Eingangsglied als vier FIR.
struct InputTerm
{
    std::vector<double> zz;  ///< Druck an der Lippe je Fluss der Lippe (zz[0] = Durchgriff)
    std::vector<double> zr;  ///< Druck an der Lippe je p⁻ am Anfang des Zylinders
    std::vector<double> tu;  ///< p⁺ je Fluss der Lippe
    std::vector<double> rr;  ///< p⁺ je p⁻ (Reflexion des Glieds von hinten)
    double cylinderZc = 0.0;
};

/// Das Eingangsglied aus der Bohrung `eingang` vor einem Zylinder mit Radius `zylinderRadiusM`, `takte` lang.
[[nodiscard]] InputTerm inputTerm(const Bore& input, double cylinderRadiusM, int rate, std::size_t taps = 512,
                                          const Air& air = {});

/// Die Eingangsimpedanz, die die Lippe an der Schleife sieht, im Frequenzbereich an den abgetasteten Filtern:
/// Z = H_zz + H_zr·G·H_tu/(1 − H_rr·G), G = R(ω)·e^(−2iωL/c), R gemischt (1 − w)·R_a + w·R_b (§2.2). `b` darf leer sein.
[[nodiscard]] Complex loopImpedance(const InputTerm& term, const LoopFilter& a, const LoopFilter& b, double w,
                                        double cylinderLengthM, double hz, int rate, const Air& air = {});

/// Die Antwort eines FIR bei f.
[[nodiscard]] Complex firResponse(const std::vector<double>& h, double hz, int rate);

/// Die Schleife im Zeitbereich.
class WaveLoop
{
public:
    WaveLoop(InputTerm term, LoopFilter filterSet, double cylinderLengthM, int rate, const Air& air = {});

    /// Der zweite Satz (vor dem ersten Takt), zwischen denen `setzeMischung` linear mischt (Zug, Ventile).
    void setSecondSet(LoopFilter second);
    /// Zwei Saetze bei geschlossener Hand am Daempfer (Wah-Wah, vor dem ersten Takt): zum ersten bzw. zweiten Satz.
    /// Gemischt wird bilinear: (1 − h)·[(1 − w)·A + w·B] + h·[(1 − w)·C + w·D].
    void setHandSets(LoopFilter zuA, LoopFilter zuB);
    /// w: 0 = der erste Satz, 1 = der zweite.
    void setMix(double w) { m_mix = w; }
    /// h: 0 = Hand offen, 1 = Hand zu.
    void setHand(double h) { m_hand = h; }
    /// Die Laenge des Zylinders ab dem naechsten Takt (Zug, Ventile).
    void setCylinderLength(double lengthM);
    /// Das Schmettern nach LR12 a: die Welle laeuft hin mit c + β·(p⁺ − p⁺₀)/(ρc), p⁺₀ der Gleichanteil (Tiefpass erster
    /// Ordnung `eckHz`; Herleitung S250 §7.1 — der Gleichanteil des mittleren Flusses verschob sonst den Ton). β = 0 linear
    /// (Vorgabe).
    void setNonlinear(double beta, double cornerHz = 2.0);

    /// Der Druck an der Lippe aus der Vergangenheit (ohne den Fluss dieses Takts).
    [[nodiscard]] double previous() const { return m_before; }
    /// So viel Druck je m³/s Fluss in diesem Takt.
    [[nodiscard]] double passThrough() const { return m_term.zz.empty() ? 0.0 : m_term.zz.front(); }
    /// Den Fluss dieses Takts eintragen und einen Takt weiter; liefert den abgestrahlten Druck dieses Takts.
    double after(double flow);

    /// So viele Spruenge bzw. Knicke kamen zu spaet fuer ihren ganzen bandbegrenzten Beitrag (der Vorgriff reichte nicht;
    /// 0 im Betrieb, fuer Tests).
    [[nodiscard]] std::size_t discarded() const { return m_discarded; }
    /// So viele Stoesse hat die Laufstrecke bisher ausgegeben (fuer Tests).
    [[nodiscard]] std::size_t shocks() const { return m_shocks; }

private:
    void prepare();

    /// Rechenfassung 3: ein Punkt der konkaven Huelle (Takt, p⁺, Φ bis zum Takt).
    struct Node
    {
        std::int64_t j;
        double p, phi;
    };
    [[nodiscard]] static double slope(const Node& a, const Node& b);
    /// Den Wert p⁺ am Ende zum Takt n (die Kanten der Huelle bis zum Vorgriff abgearbeitet, bandbegrenzt).
    [[nodiscard]] double atEndTo(std::int64_t n);
    /// Der Stuetzpunkt (t, v) des Linienzugs am Ende: ganze Takte bis t linear fuellen, steile Knicke bandbegrenzt.
    void addNode(double t, double v, std::int64_t n);
    void blep(double t, double jump, std::int64_t n);
    void blamp(double t, double kink, std::int64_t n);

    void updateEndQuantity();
    /// 34m-7c: Reflexion und Abstrahlung am Ende aus der Geschichte `h`, nach Zug und Hand gemischt (linear, dasselbe
    /// Modell auf jedem Weg). Der Zug in Bewegung (Mischung anders als im Takt davor): die Ausgaenge der Saetze gemischt
    /// wie bis S269, bis zu vier Skalarprodukte je Art. Der Zug in Ruhe: die Saetze einmal nach dem Zug gemischt; bewegt
    /// sich die Hand, zwei Skalarprodukte je Art und die Ausgaenge gemischt, steht auch sie, die Filter einmal nach der Hand
    /// gemischt und ein Skalarprodukt je Art.
    void reflectionAndRadiation(const double* h, double& refl, double& radiated);
    /// Die Saetze nach dem Zug gemischt (`m_offen`, `m_zu`), neu nur fuer ein neues w.
    void afterSlide(double w);
    static void mixSet(const LoopFilter& a, const LoopFilter& b, double x, LoopFilter& out);

    LoopFilter m_open, m_zu;  ///< nach dem Zug gemischt: Hand offen, Hand zu
    LoopFilter m_mixed;     ///< dazu nach der Hand
    double m_slideFor = -1.0, m_handFor = -1.0;    ///< wofuer `m_offen` / `m_zu` und `m_gemischt` gelten
    double m_lastW = -1.0, m_lastHand = -1.0;  ///< Mischung und Hand im Takt davor

    InputTerm m_term;
    LoopFilter m_a;
    LoopFilter m_b;
    LoopFilter m_c;
    LoopFilter m_d;
    bool m_withB = false;
    bool m_withHand = false;
    double m_mix = 0.0;
    double m_hand = 0.0;
    Air m_air;
    double m_rate;
    double m_length;
    double m_beta = 0.0;
    double m_dcPole = 0.0;
    double m_dc = 0.0;
    double m_time = 0.0;
    double m_before = 0.0;
    double m_radiated = 0.0;
    History m_flow;
    History m_returnAtInput;
    History m_atEnd;
    // Rechenfassung 3: die Laufstrecke als konkave Huelle mit bandbegrenzter Ausgabe
    std::deque<Node> m_envelope;
    std::vector<double> m_out;  // Ring: p⁺ am Ende je Takt (Linienzug und bandbegrenzte Beitraege)
    std::int64_t m_n = 0;       // Takte in der Laufstrecke
    double m_endPhi = 0.0, m_lastS = 0.0;
    bool m_hasLast = false;
    double m_tS = 0.0, m_vS = 0.0, m_previousSlope = 0.0, m_previousDuration = 1.0;  // letzter Stuetzpunkt, Steigung und Dauer davor
    bool m_hasNode = false;
    std::int64_t m_fillIndex = 0;  // der erste noch nicht gefuellte Takt
    std::size_t m_discarded = 0, m_shocks = 0;
    std::vector<double> m_returnRing;  // Ring: Reflexion am Ende, je Takt
    std::size_t m_pos = 0;
};

}  // namespace lumi::kern
