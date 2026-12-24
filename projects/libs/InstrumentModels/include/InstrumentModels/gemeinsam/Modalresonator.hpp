/**
 * @file Modalresonator.hpp
 * @brief Gemeinsam: der modale Resonator der Rechenfassung 2 (Klasse 7, Alphorn; 34m-7a nach LR23 a, LR24 a) — Pole aus
 *        der Uebertragung 1/(C·Z_L + D), komplexe Residuen fuer die Eingangsimpedanz, eine Bank von Moden fuer den
 *        abgestrahlten Druck
 *
 * **Pole** (`docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §10.2, Probe `…_S252_alphorn_pole.cpp`): die
 * Eingangsimpedanz Z = (A·Z_L + B)/(C·Z_L + D) und die Uebertragung zum Ende H = 1/(C·Z_L + D) haben denselben Nenner.
 * Je Spitze von |H| auf einem Raster ein Pol aus einer lokalen rationalen Anpassung H ≈ R/(s − p) + c (komplexe kleinste
 * Quadrate im Fenster um die Spitze: 0,35 mal der Abstand zum naechsten Nachbarn, hoechstens 12 Hz). Die Gueten aus der
 * Halbwertsbreite von |Z| (`impedanzModen`) waren ab rund 1 kHz falsch (Guete 1,1–1,7 statt 66–92).
 *
 * **Residuen** (§10.2, Probe `…_S252_alphorn_komplex.cpp`): die abgetastete Form
 * Z_d(f) = Δt·Σ [g_n/(1 − e^{p_n Δt}·z⁻¹) + konj.], z = e^{iωΔt}, mit komplexen Gewichten g_n, angepasst an ein Ziel
 * (kleinste Quadrate, relativ gewichtet 1/|Ziel|, Schritt 1 Hz). Fuer die Eingangsimpedanz 32 Pole, angepasst bis zum
 * letzten Pol: passiv (kleinster Realteil bis 24 kHz +0,16 MΩ), Spitzen 1–22 ≤ 1,4 Cent und −8,5 %, Schwelle B/A
 * 1,03–1,20; mehr Pole sind entweder nicht passiv oder ungenauer.
 *
 * **Im Zeitschritt** (§10.2): z_n[k] = e^{p_nΔt}·z_n[k−1] + Δt·u[k], p[k] = Σ 2·Re(g_n·z_n[k]); also
 * p = vorher + D·u mit vorher = Σ 2·Re(g_n·e^{p_nΔt}·z_n[k−1]) und dem Durchgriff D = Δt·Σ 2·Re g_n (dieselbe
 * Schnittstelle wie `Wellenschleife` und `RohrKern`). Der Ausgang rechnet ohne Rueckwirkung auf die Lippe (der
 * abgestrahlte Druck haengt nur am Fluss der Lippe): nach LR27 a eine Bank zu den Polen bis 6 kHz und ein FIR mit 1024
 * Takten, gemeinsam angepasst bis 20 kHz an den Druck aus der Leistung nach LR26 a (`Ausgangsfilter`, `Rohrausgang`).
 *
 * Reines C++ ohne Qt, deterministisch.
 */
#pragma once

#include "InstrumentModels/gemeinsam/Polbank.hpp"
#include "InstrumentModels/gemeinsam/Rohr.hpp"
#include "InstrumentModels/gemeinsam/Rohrschleife.hpp"

#include <functional>
#include <vector>

namespace lumi::core_models
{

/// Ein Pol der Uebertragung.
struct UebertragungsPol
{
    double hz = 0.0;           ///< |s|/2π
    double q = 0.0;            ///< −|s|/(2·Re s)
    Complex s{0.0, 0.0};       ///< rad/s
};

/// Die Uebertragung zum Ende H = 1/(C·Z_L + D) bei f.
[[nodiscard]] Complex uebertragungZumEnde(const Bohrung& b, double hz, const Luft& luft = {});

/// Die Pole aus den Spitzen von |H| bis `bisHz` (Raster `rasterHz` ab 15 Hz, siehe Kopf).
[[nodiscard]] std::vector<UebertragungsPol> poleAusUebertragung(const Bohrung& b, double bisHz, double rasterHz = 0.25,
                                                                const Luft& luft = {});

/// Eine Summe von Moden in der abgetasteten Form.
struct Modensumme
{
    int rate = 48000;
    std::vector<Complex> pol;      ///< e^{p·Δt}
    std::vector<Complex> gewicht;  ///< g_n

    /// Z_d(f).
    [[nodiscard]] Complex bei(double hz) const;
    /// D = Δt·Σ 2·Re g_n.
    [[nodiscard]] double durchgriff() const;
};

/// Die komplexen Gewichte zu den Polen `pole`, angepasst an `ziel` von `vonHz` bis `bisHz` (siehe Kopf).
[[nodiscard]] Modensumme passeResiduen(const std::vector<UebertragungsPol>& pole, const std::function<Complex(double)>& ziel,
                                       double vonHz, double bisHz, int rate, double schrittHz = 1.0);

/// Das Mittel von Re `ziel` von `vonHz` bis `bisHz` auf dem Raster `schrittHz`.
[[nodiscard]] double mittlererRealteil(const std::function<Complex(double)>& ziel, double vonHz, double bisHz, double schrittHz = 5.0);

/// Der Hochpass K·s/(s + ω_c) = K − K·ω_c/(s + ω_c) in der abgetasteten Form: K als Pol 0 (ohne Gedaechtnis) und ein
/// reeller Pol e^{−ω_c·Δt} mit dem Gewicht −K·ω_c/2 (impulsinvariant). Realteil K·ω²/(ω² + ω_c²) ≥ 0.
[[nodiscard]] Modensumme hochpassUeberDemBand(double k, double fcHz, int rate);

/// RT3 e (Patrik S274): wie `passeResiduen`, dazu ueber dem Band der Pole ein Hochpass (`hochpassUeberDemBand`) mit der
/// Ecke `fcHz`, K so, dass der Realteil von Z_d von 200 Hz ueber `bisHz` bis 20 kHz im Mittel bei jeder Rate `restOhm` ist —
/// sonst bliebe dort der Rest der Abtastung Δt·Σ Re g (bei 48 kHz 0,51 MΩ am Alphorn, bei 96 kHz die Haelfte). Die
/// Residuen werden an Z − H angepasst (vier Durchgaenge). Ein fester Rest statt des Hochpasses (RT3 a, RT3 d) machte die
/// Summe nicht passiv: er wirkt auch in den Taelern unter dem Band, wo die genaue Re Z viel kleiner ist (Proben
/// `docs/modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md` §4). `kOut`: K.
[[nodiscard]] Modensumme passeResiduenMitHochpass(const std::vector<UebertragungsPol>& pole, const std::function<Complex(double)>& ziel,
                                                  double vonHz, double bisHz, int rate, double restOhm, double fcHz, double* kOut = nullptr);

/// Der kleinste Realteil von Z_d auf dem Raster `vonHz` … `bisHz` (Passivitaet: ≥ 0); `wo` die Frequenz.
[[nodiscard]] double kleinsterRealteil(const Modensumme& m, double vonHz, double bisHz, double schrittHz = 2.0, double* wo = nullptr);

/// Der Resonator im Zeitschritt (Eingangsimpedanz).
class ModalKern
{
public:
    ModalKern() = default;
    explicit ModalKern(const Modensumme& m);

    /// Der Druck aus der Vergangenheit (ohne den Fluss dieses Takts).
    [[nodiscard]] double vorher() const { return m_vorher; }
    /// So viel Druck je m³/s Fluss in diesem Takt.
    [[nodiscard]] double durchgriff() const { return m_durchgriff; }
    /// Den Fluss dieses Takts eintragen und einen Takt weiter.
    void nachher(double fluss);

private:
    Polbank m_bank;  ///< Gewicht = Residuum · Pol (34m-7c: `gemeinsam/Polbank`)
    double m_dt = 1.0 / 48000.0;
    double m_durchgriff = 0.0;
    double m_vorher = 0.0;
};

/// Der Druck in 1 m je Fluss am Eingang einer Bohrung: iωρ/(4π)·H(f) mal dem Faktor der Abstrahlung nach LR26 a
/// (`abstrahlFaktor`, zwischen den Bins linear).
class AbstrahlungJeFluss
{
public:
    AbstrahlungJeFluss(const Bohrung& b, int rate, const Luft& luft = {});
    [[nodiscard]] Complex operator()(double hz) const;

private:
    Bohrung m_bohrung;
    Luft m_luft;
    int m_rate;
    std::vector<Complex> m_faktor;
};

/// Der Ausgang einer Bohrung ohne Rueckwirkung (LR27 a, Patrik S269): eine Bank von Moden zu den Polen der Uebertragung
/// und ein FIR, gemeinsam angepasst — mit dem Abschluss nach Silva strahlt der Becher ueber rund 2 kHz breitbandig ab;
/// die Bank allein verfehlte das um 2,2–3,8 dB, Bank (113 Pole bis 6 kHz) und FIR 1024 treffen 0,18 dB bis 12 kHz und
/// 0,02 dB bis 20 kHz (`docs/modellierung/lippe-rohr/proben/2026-12-13_S269_messfall_34m7a.md` §2, §5).
struct Ausgangsfilter
{
    Modensumme bank;
    std::vector<double> fir;
    /// Die Antwort bei f (abgetastete Form der Bank plus FIR).
    [[nodiscard]] Complex bei(double hz) const;
};

/// Bank und FIR (`firTakte`) gemeinsam an `ziel` angepasst, kleinste Quadrate relativ gewichtet: 30 Hz–2 kHz in 1 Hz,
/// darueber bis `bisHz` in 5 Hz (mit √5 gewichtet, damit jedes Hertz gleich zaehlt).
[[nodiscard]] Ausgangsfilter passeAusgang(const std::vector<UebertragungsPol>& pole, const std::function<Complex(double)>& ziel,
                                          std::size_t firTakte, int rate, double bisHz = 20000.0);

/// Der Ausgang im Zeitschritt.
class Rohrausgang
{
public:
    Rohrausgang() = default;
    explicit Rohrausgang(const Ausgangsfilter& f);
    /// Den Fluss dieses Takts eintragen; liefert den Ausgang dieses Takts.
    double schritt(double fluss);

private:
    Polbank m_bank;  ///< 34m-7c: `gemeinsam/Polbank`
    std::vector<double> m_fir;
    Verlauf m_fluss;
    double m_dt = 1.0 / 48000.0;
};

}  // namespace lumi::kern
