/**
 * @file UmlaufEntwurf.hpp
 * @brief Der Entwurf des Umlauf-Filters der gezupften Saite: die Tafel je Taste (Harfe, Cembalo) und je Saite gebunden
 *        (Gitarre, Laute, Oud) — Instrumente_IC_Konzept.md UL1 a, UL2 a, UL3 a, UL3-1 a (mit der Nachschaerfung S205),
 *        ZK1 a; Herleitung `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md` §9; Teilplan 34k-7c
 *
 * Uebertragen aus den Proben S204 / S205 (`proben/2026-11-17_S204_umlauf_umfang.py`, `…_dispersion_biquads.py`,
 * `2026-11-18_S205_gebunden_stuetzstellen.py`, `…_tafel_je_taste.py`) und den Rechnungen der Research-Werkbank, auf
 * denen sie aufbauen (`recherche/2026-11-16_S202_umlauf_filter_grundlagen_werkbank/umlauf_entwurf.py`,
 * `recherche/2026-11-17_S203_umlauf_filter_nacharbeit_werkbank/bank_voll.py`, `weg2.py`):
 *
 * - **Ziel** auf dem Raster 1 … 20 000 Hz in 0,5 Hz bei 48 kHz: Betrag und Verzug von exp(−2 i k L)
 *   (`kern::umlauf::umlaufDerSaite`); Teiltoene, wo der Verzug 2πn ist, Abklingrate σ = −ln|E| / τ_g.
 * - **Zaehlend** (UL1 a): σ ≤ 100 1/s; angepasst wird bis zur 1,5-fachen Grenze (die Zugabe nur bis 19,5 kHz).
 * - **Verlust** (VF1 a, S225; ersetzt den Entwurf nach Bank & Vaelimaeki aus UL3 a): vier Abschnitte (Ordnung 8, mit
 *   weniger als 17 Teiltoenen zwei; unter 64 Teiltoenen auch an Zwischenstellen angepasst) und eine Verstaerkung, direkt an ln|H| / ln|E| je Teilton bis 20 kHz
 *   angepasst (kleinste Quadrate, `trf`), Teiltoene mit σ ≤ 150 1/s mit Gewicht 1, die uebrigen 0,3, |H| ≤ 1 als Strafe
 *   auf einem Raster; neun Starts (reelle Pole und Nullstellen logarithmisch verschraenkt, dieselben gestoert, der
 *   Entwurf nach Bank & Vaelimaeki). Je Saite gebunden: jeder freie Wert eine Legendre-Reihe 3. Grades in der Lage,
 *   gestartet aus Ketten von Einzelloesungen (`proben/2026-11-29_S225_verlust_direkt`).
 * - **Kette** (UL3 a): Start nach Abel & Smith an der Restphase (β 0,85), danach kleinste Quadrate wie scipy
 *   `least_squares(method="trf", x_scale="jac")` ueber logit(r / 0,99) und logit(θ / π), Fehler je Teilton in Cent, der
 *   Grundton zehnfach.
 * - **Glied** (UL3-1 a): Thiran 5 (je Taste der Reihe nach 5, 3, 1 — das erste, das die Schwelle haelt), in der
 *   zweiten Stufe der Anpassung mit seiner genauen Phase; ausgewertet am Grundton nachgestimmt.
 * - **Schwelle** (UL2 a): Lage 3 Cent je zaehlendem Teilton, Abklingrate −30,1 … +26,2 %. Je Taste sucht der Entwurf
 *   weiter bis 0,3 Cent, mit Ketten bis 60 Biquads (CE1 a, S225: ein um 1 Cent verstimmter Teilton neben einer Koerpermode
 *   klingt anders aus, Harfe 45 −0,28 dB); der Verlust nimmt die beste Loesung ohne verstecktes Paar aus Pol und Nullstelle
 *   (Laufzeit bis ein Viertel des Umlaufs).
 *
 * Abweichungen von der Vorlage: die SVD ist eine eigene (einseitiges Jacobi-Verfahren), die zufaelligen Starts kommen
 * aus einem eigenen Generator, und die Nebenbedingung |H| ≤ 1 gilt auch zwischen den 4097 Stellen (Austausch; in der
 * Vorlage haengt der Spektralfaktor dort an Rundungen, S220 Harfe T104). Laeuft ein Logit-Parameter der Kette an seine
 * Grenze (θ = π, eine Spalte von J exakt null), nimmt der Schritt im Vertrauensbereich bei Rangverlust α ≥ 0 (den Schritt
 * kleinster Norm), und die Logit-Parameter werden auf ±40 gehalten, wo sigmoid ohnehin klemmt (TK2 a; scipy rechnet dort
 * mit α < 0, und erst Rundungen von LAPACK halten den Abbruch nach xtol offen — S220 Cembalo T73). Die Zahlen sind daher
 * nicht Bit fuer Bit die der Proben, sie werden an denselben Schwellen gemessen. Fuer die Gegenprobe laesst sich TK2 a
 * mit `EntwurfOptionen::rangverlust = Rangverlust::WieScipy` abschalten; jeder Entwurf traegt seinen `Rechenaufwand`
 * (RZ2 a, S221).
 *
 * Ohne Qt.
 */
#pragma once

#include "InstrumentModels/common/RoundTrip.hpp"

#include <limits>
#include <optional>
#include <vector>

namespace lumi::measure::roundtrip
{

using core_models::roundtrip::Biquad;
using core_models::roundtrip::StringValues;
using core_models::roundtrip::RoundTripFilter;

using core_models::roundtrip::StringTable;

/// Der Takt (die Vorgabe des Entwurfs) und die Grenze des Polradius stehen seit 0.7.0 in `InstrumentModels/gemeinsam/Umlauf`
/// (der Kern braucht sie).
/// UL1 a: zaehlend ist ein Teilton bis zu dieser Abklingrate am starren Steg, 1/s.
inline constexpr double kLimitDecay = 100.0;
/// UL3-1 a nachgeschaerft (a): angepasst wird bis zu diesem Vielfachen der Grenze.
inline constexpr double kExtra = 1.5;
inline constexpr double kRadiusMax = core_models::roundtrip::kRadiusMax;
/// UL2 a.
inline constexpr double kCentThreshold = 3.0;
/// CE1 a (S225): so genau sucht der Entwurf je Taste die Lage, mit Ketten bis zu so vielen Biquads.
inline constexpr double kCentTarget = 0.3;
inline constexpr int kChainTarget = 60;
inline constexpr double kDecayLowerLimit = 100.0 * (1.0 / 1.4309 - 1.0);  ///< −30,1 %
inline constexpr double kDecayUpperLimit = 100.0 * (1.0 / 0.7923 - 1.0);   ///< +26,2 %

/// Wie gut ein Filter den Umlauf trifft, ueber die zaehlenden Teiltoene.
struct Rating
{
    bool evaluable = false;
    double centLargest = std::numeric_limits<double>::quiet_NaN();
    double decayLargest = std::numeric_limits<double>::quiet_NaN();  ///< |%|
    double fundamentalCent = std::numeric_limits<double>::quiet_NaN();
    int counting = 0;
    int withinThreshold = 0;  ///< zaehlende Teiltoene mit dem Abklingen in der Schwelle

    [[nodiscard]] bool decayHolds() const { return evaluable && withinThreshold == counting; }
    [[nodiscard]] bool holds() const { return decayHolds() && centLargest <= kCentThreshold; }
};

/// Was die Anpassung bei Rangverlust im Vertrauensbereich tut (RZ2 a, S221: Schalter fuer die Gegenprobe).
enum class RankLoss
{
    SmallestNorm,  ///< TK2 a: Schritt kleinster Norm mit α = 0, Logit-Parameter auf ±40 gehalten (Vorgabe)
    LikeScipy,      ///< wie scipy `solve_lsq_trust_region`: α aus der Wurzel von φ, auch < 0; Logit-Parameter frei
};

struct DesignOptions
{
    RankLoss rankLoss = RankLoss::SmallestNorm;
    /// der Takt des Entwurfs, Hz (SU1 a): die Vorgabe der Takt der Saitenschleife; die Proben S205 rechnen bei 48 kHz
    double rate = core_models::roundtrip::kRate;
};

/// Rechenaufwand eines Entwurfs (RZ2 a): Zaehler und Zeiten der Anpassung, die Zeit der Stellen und Bewertungen ist der
/// Rest von `sekundenGesamt`.
struct ComputeEffort
{
    int fits = 0;   ///< Laeufe von trf
    int steps = 0;      ///< angenommene Schritte
    int discarded = 0;     ///< verworfene Schritte (Radius verkleinert)
    int evaluations = 0;  ///< Residuen
    int derivatives = 0;   ///< Jacobi-Matrizen
    int decompositions = 0;   ///< SVD
    int rankLosses = 0;  ///< Schritte, deren SVD nicht vollen Rang hatte
    double secondsResiduals = 0.0;
    double secondsDerivatives = 0.0;
    double decompositionSeconds = 0.0;
    double secondsFitting = 0.0;  ///< in trf insgesamt
    double secondsTotal = 0.0;     ///< der ganze Entwurf
};

/// Misst ein Filter am Umlauf der Saite der Laenge `laenge` (wie die Vorlage `werte`: das Glied am Grundton nachgestimmt
/// — `filter` wird dafuer gestimmt), im Takt des Filters.
[[nodiscard]] Rating rate(const StringValues& string, double length, RoundTripFilter& filter);

/// Die Tafel einer Taste (Harfe, Cembalo).
struct TableKey
{
    RoundTripFilter filter;
    Rating rating;
    double fundamentalHz = 0.0;
    int countingWithExtra = 0;
    int abelSmith = 0;  ///< so viele Biquads platziert Abel & Smith
    ComputeEffort effort;
};

/// Entwirft das Filter einer Taste (`tafel_je_taste.py`): Glieder Thiran 5, 3, 1, Biquads der Reihe nach, bis CE1 a
/// erfuellt ist; sonst das beste. `std::nullopt`, wenn die Saite zu wenige Teiltoene traegt oder kein Glied in den Umlauf passt.
[[nodiscard]] std::optional<TableKey> designPerKey(const StringValues& string, double length, const DesignOptions& options = {});

/// Die Tafel einer Saite, gebunden ueber die Lage (Gitarre, Laute, Oud; UL3-1 a): die Tafel selbst (`Saitentafel`, seit
/// 0.7.0 in `InstrumentModels`, der Kern liest sie; der Verlust als Reihen, VF1 a) und was der Entwurf
/// ueber sie weiss.
struct TableString : StringTable
{
    double startFactor = 0.0;  ///< der gewaehlte Start (Abel & Smith bis zu diesem Vielfachen der Grenze)
    double damping = 0.0;    ///< die gewaehlte Daempfung der Beiwerte ab Grad 1
    /// groesster Fehler je Gruppe von Stellen: an den Buenden, auf halbem Weg, an Achteln, an ungeraden Sechzehnteln
    /// (die weder Anpassung noch Auswahl kennt)
    Rating fretsRating, halfRating, eighthRating, foreignRating;
    ComputeEffort effort;
};

/// Entwirft die Tafel einer Saite (`gebunden_stuetzstellen.py` mit `glied=T5 grad=3 rand=1.5 verlust=halb starts=4`).
[[nodiscard]] std::optional<TableString> designPerString(const StringValues& string, double scaleLength, int frets,
                                                     const DesignOptions& options = {});

/// Das Filter einer Saite an der Lage `lage`: Kette und Verlust aus der Tafel, das Glied am Grundton gestimmt; misst es
/// zugleich (`bewertung`, wenn nicht `nullptr`).
[[nodiscard]] std::optional<RoundTripFilter> filterAn(const TableString& table, const StringValues& string, double placement,
                                                   Rating* rating = nullptr);

}  // namespace lumi::messung::umlauf
