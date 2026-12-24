/**
 * @file HammerTon.hpp
 * @brief InstrumentModels, Kern `hammerString`: ein Ton der Hammer-Saite — modale Saite, Filzhammer, Chor mit
 *        gekoppelten Moden, Daempfer (docs/audio/Spielweisen_Konzept.md §4.1, Stufe 31b; Entscheide Patrik
 *        S145/S146: HS1 a, HT1 a bis HT3 a; seit S175 hier, Instrumente_IC_Konzept.md 34d)
 *
 * Aufgerufen von der App nur ueber den Adapter `HammerKern` (Tonkern); Tests und Messungen rufen
 * `rechneHammerTon` auch direkt.
 *
 * Nach Bank, Zambon & Fontana 2010: je Teilton k der Saite ein gedaempfter
 * Resonator, angestossen mit b0 = 2/(Lµ) an der Anschlagstelle, abgenommen als
 * Kraft am Steg (w_b,k = kπT0/L); der Hammer eine Masse mit dem Filz nach Stulov
 * (HU3-1 c, S159): F = F0·[Δy^p − (ε/τ)·∫Δy^p·e^(−(t−ξ)/τ)dξ], F0 = Q0/(1 − ε) — mit
 * ε = 0 die Feder F = Q0·Δy^p ohne Hysterese. Die Moden sind komplexe Pole nach der
 * Impulsinvarianz — eine Verzoegerung um einen Takt, keine verzoegerungsfreie
 * Schleife mit dem Hammer. Waehrend des Kontakts laeuft die Rechnung 32-fach
 * feiner (`kHammerUeberabtastung`).
 *
 * Der Chor (HT3 a): je Teilton N ≤ 3 Saiten, jede um ihre Verstimmung
 * versetzt, ueber einen gemeinsamen Steg gekoppelt — die Eigenwerte von
 * A = diag(iω_j − σ_s) − σ_b·J geben Schwebung und zweistufigen Ausklang.
 * Seit 31d-7 (P2 a) schwingt jede Saite in zwei Eigenrichtungen, um γ gegen die
 * Senkrechte gedreht und um δ verstimmt; der Steg nimmt senkrecht σ_V, waagrecht
 * σ_H (`ebenenModen`, zerlegt mit `zerlegeKlein`).
 *
 * Derselbe Aufruf ergibt dieselben Werte. Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentCore/ToneCore.hpp"  // kDaempferStufen

#include <complex>
#include <cstdint>
#include <vector>

namespace lumi::core_models::hammer
{

/// So viel feiner rechnet der Kontakt mit dem Hammer. HS-3 a (S187): 32 — mit ε nahe 1 muss der feine Schritt unter
/// τ0 ≈ 1,7 µs liegen; 8-fach (2,6 µs) lag an C8 um bis 15 dB daneben, 32-fach ist gegen 128-fach konvergiert.
inline constexpr int kHammerOversampling = 32;
/// Teiltoene nur bis zu diesem Anteil der Abtastrate.
inline constexpr double kHammerPartialLimit = 0.45;
/// Hoechstens so viele Teiltoene je Saite.
inline constexpr int kHammerPartialsMax = 400;

// --- das halbe Pedal (S306; HP7-2 a, HP7-3 a; docs/modellierung/hammer-saite/2026-12-23_S305_herleitung_halbes_pedal.md) ---
/// So viele Stufen hat der Daempfer: 0 liegt ganz an, `kDaempferStufen` ist frei; u = Stufe / `kDaempferStufen`.
using core_models::kDamperSteps;
/// Im Nachklingen wirkt vom Verlust des Daempfers der Anteil (1 − u)^`kDaempferExponent`.
inline constexpr double kDamperExponent = 2.5;
/// So lange (s) beruehrt der Daempfer die Saite, wenn er aus der freien Stellung kommt: dort wirkt der Anteil 1 − u
/// (gemessen an G3, Lehtonen u. a. 2009; fuer alle Tasten uebernommen: Annahme).
inline constexpr double kTouchS = 0.16;

/// Ab `abFrame` steht der Daempfer auf `stufe` (0 … `kDaempferStufen`).
struct DamperPoint
{
    std::int64_t abFrame = 0;
    int velocityLevel = 0;

    [[nodiscard]] bool operator==(const DamperPoint&) const = default;
};

/// Der Anteil g am Verlust des Daempfers auf einer Stufe: σ + (max(σ, σ_D) − σ) · g; Stufe 0 gibt genau 1, frei genau 0.
[[nodiscard]] double damperShare(int velocityLevel, bool touch);

/// Was ein Ton der Hammer-Saite braucht.
struct HammerStrike
{
    int key = 60;          ///< MIDI-Nummer — sie waehlt die Werte der Kurven
    double hz = 261.63;      ///< die Tonhoehe des ersten Teiltons
    int velocityLevel = 0;           ///< Anschlagstufe (HK2 a), ≤ 0
    std::int64_t hold = 1; ///< so viele Abtastwerte bis zum Loslassen
    bool damped = true;   ///< hat die Taste einen Daempfer (`undampedFrom`)?
    int rate = 48000;
    // --- aus IC (Klasse 1 Rest, IC Session 4; IK2-2 a): mit den Vorgaben rechnet der Ton Bit fuer Bit wie ohne ---
    /// Pedal *Soft* getreten: die Hammergeschwindigkeit mal `softFactor` der Tafel (1 = wie ohne).
    double tempoFactor = 1.0;
    /// Pedal *Practice* getreten: der Filz des Moderators in Reihe, Q_m in N/mm^p_m (0 = ohne).
    double moderatorStiffness = 0.0;
    double moderatorExponent = 2.0;
    /// Pedal *Una corda* getreten (31f, UF11 a): der Hammer trifft N − 1 Saiten des Chors, die erste bleibt frei und
    /// schwingt ueber den Steg mit; eine Einzelsaite klingt unveraendert. Der Filz bleibt derselbe (kein Zahlenwert in
    /// der Literatur, docs/modellierung/hammer-saite/recherche/2026-12-21_S302_halbpedal_unacorda.md).
    bool unaCorda = false;
    /// Halbes Pedal (S306, HP7-2 a): die Stellung des Daempfers ab dem Loslassen, aufsteigend nach `abFrame`, der erste
    /// Punkt bei `halten` oder davor (sonst gilt seine Stufe schon ab `halten`). Leer = ab `halten` Stufe 0. Ohne Wirkung,
    /// wenn die Taste keinen Daempfer hat (`gedaempft`).
    std::vector<DamperPoint> dampers = {};
    /// Die Bremsung durch den Koerper (31i-8, LT2 a; `rueckwirkung`): je Teilton 1, 2, … so viel mehr verliert er in Gleichlage am
    /// Steg, in 1/s; negativ hoechstens bis auf den inneren Verlust der Saite. Leer = keine (der Ton Bit fuer Bit wie ohne).
    std::vector<double> braking = {};
    /// So viel feiner rechnet der Kontakt (nur fuer Messungen der Konvergenz, HS-1 S186; mit der Vorgabe Bit fuer Bit
    /// wie mit `kHammerUeberabtastung`).
    int oversampling = kHammerOversampling;
};

/// Eine Mode des Chors an einem Teilton (fuer Tests und Messungen): der Eigenwert
/// λ = −α + iΩ in 1/s und ihr Anteil g an der Antwort am Steg (Σ g = 1).
struct CourseMode
{
    std::complex<double> lambda;
    std::complex<double> share;
};

/// Die Moden des Chors an einem Teilton (HT3 a): N Saiten mit den Kreisfrequenzen
/// `omega`, dem Verlust jeder Saite `sigmaSaite` und dem Verlust am Steg
/// `sigmaSteg`. Ohne Verstimmung bleibt nur die Gleichlage.
[[nodiscard]] std::vector<CourseMode> courseModes(const std::vector<double>& omega, double sigmaString, double sigmaBridge);

/// Eine Mode des Chors in zwei Ebenen (31d-7, P2 a): λ, ihr Anteil g = (c·v)(w·b)/N an der Antwort
/// vom Hammer zum Steg (c = b: der senkrechte Anteil jeder Stelle) und `form` — je Stelle 2j + a
/// (Saite j, Eigenrichtung a) die Auslenkung je Einheit des Zustands, der mit g angestossen wird:
/// v_i / (c·v).
struct PlaneMode
{
    std::complex<double> lambda;
    std::complex<double> share;
    std::vector<std::complex<double>> form;
};

/// Unter diesem Anteil (gegen den groessten des Teiltons) faellt eine Mode weg (P6 a) — mit γ = 0
/// die waagrechten.
inline constexpr double kPlaneShareMin = 1e-6;

/// Die Moden eines Teiltons mit N Saiten in je zwei Eigenrichtungen (31d-7, P2 a): `omega` die
/// Kreisfrequenzen der ersten, die zweite um `deltaCent` hoeher; die erste um `gamma` (rad) gegen
/// die Senkrechte des Stegs gedreht; `sigmaSaite` der Verlust jeder Saite, `sigmaV` und `sigmaH`
/// die Verluste senkrecht und waagrecht am Steg auf die Summe. Zerlegt mit `zerlegeKlein`; eine
/// Saite mit γ = 0 rechnet Bit fuer Bit wie `chorModen`. `anregung` (leer = gleich) gewichtet den
/// Stoss des Hammers je Saite, auf das Mittel 1 bezogen (US2 a, `stossJeSaite`).
[[nodiscard]] std::vector<PlaneMode> planeModes(const std::vector<double>& omega, double deltaCent, double gamma,
                                                  double sigmaString, double sigmaV, double sigmaH,
                                                  const std::vector<double>& excitation = {});

/// Die Moden eines Teiltons, wie der Ton sie rechnet (SZ3 a: auch fuer das Setzen am Modell der Moden).
struct PartialModes
{
    int partial = 1;
    double hz = 0.0;     ///< die Frequenz des Teiltons
    double sinus = 0.0;  ///< sin(kπ·x_H): die Anschlagstelle
    std::vector<PlaneMode> modes;
};

/// Je Teilton unter der Grenze von `rechneHammerTon` die Moden des Chors in zwei Ebenen, aus den Kurven der Saite an
/// Taste und Anschlagstufe von `anschlag` — dieselbe Rechnung wie im Ton.
[[nodiscard]] std::vector<PartialModes> hammerPartialModes(const HammerString& stringIndex, const HammerStrike& strike);

/// Der Stoss je Saite eines Chors aus u (US2 a): bei drei Saiten 1 + u : 1 : 1 − u, bei zwei 1 + u : 1 − u;
/// leer bei einer Saite oder u = 0 (gleicher Stoss).
[[nodiscard]] std::vector<double> impulsePerString(int course, double u);

/// Der Stoss je Saite mit *Una corda* (31f, UF11 a): wie `stossJeSaite`, die erste Saite bekommt nichts; leer bei
/// einer Einzelsaite. Welche Saite frei bleibt, traegt das Modell nicht (es kennt die Verstimmung, nicht den Platz) —
/// die erste, die tiefste (von Claude gesetzt).
[[nodiscard]] std::vector<double> impulseUnaCorda(int course, double u);

/// So viel sind die Saiten eines Chors mit *Una corda* wenigstens verstimmt, in Cent: ohne Verstimmung truege eine
/// Gegenlage nichts zum Steg und fiele weg, der Hammer saehe sie dann nicht. Weit unter jeder hoerbaren Schwebung.
inline constexpr double kUnaCordaCentMin = 1e-3;

/// Was der Hammer mit *Una corda* von einer Mode sieht: die mittlere senkrechte Auslenkung der getroffenen Saiten je
/// Einheit des Zustands (`EbenenMode::form`, γ in rad, `chor` ≥ 2). Σ Anteil · diese Zahl = 1/(N − 1): er sieht die
/// Masse von N − 1 Saiten.
[[nodiscard]] std::complex<double> struckDisplacement(const PlaneMode& mode, int course, double gamma);

/// Ein Stueck des freien Klingens mit einem festen Anteil g des Daempfers (`daempferAnteil`), ab `abFrame`.
struct DamperPiece
{
    std::int64_t abFrame = 0;
    double share = 0.0;

    [[nodiscard]] bool operator==(const DamperPiece&) const = default;
};

/// Die Stuecke eines Anschlags: frei bis `halten`, dann nach `daempfer`. Eine Beruehrung (`kBeruehrungS`) beginnt, wo der
/// Daempfer aus der freien Stellung kommt — beim Loslassen und wenn die Stufe von frei auf eine darunter faellt; ein Wechsel
/// zwischen zwei Stufen unter frei beginnt keine. Gleiche Anteile hintereinander sind ein Stueck. Das erste beginnt bei 0.
[[nodiscard]] std::vector<DamperPiece> damperPieces(const HammerStrike& strike);

/// So lange (s) klingt die Taste auf einer Stufe des Daempfers bis −60 dB (zweite Stufe des Grundtons, ohne Beruehrung) — das
/// Mass, mit dem auch `hammerNachklang` rechnet. Die Planung liest damit, wie weit ein Verlauf noch zu hoeren ist.
[[nodiscard]] double damperReleaseTailS(const HammerString& stringIndex, int key, int velocityLevel);

/// So lang klingt der Ton nach dem Loslassen nach, in Abtastwerten: mit Daempfer
/// bis −60 dB unter ihm, ohne bis −60 dB der zweiten Stufe des Grundtons —
/// hoechstens `maxFrames`. Mit einem Verlauf des Daempfers fallen die 60 dB ueber seine Stuecke.
[[nodiscard]] std::int64_t hammerTail(const HammerString& stringIndex, const HammerStrike& strike, std::int64_t maxFrames);

/// Was beim Anschlag geschieht (fuer Tests und Messungen gegen die Literatur).
struct HammerMeasurement
{
    double contactS = 0.0;       ///< so lange lag der Hammer an (vom ersten bis zum letzten Druck)
    double forcePeakN = 0.0;   ///< die groesste Kraft zwischen Hammer und Saite
    /// Die groesste Auslenkung einer Saite in den ersten 30 ms, an neun Stellen
    /// (L/10 … 9L/10) gesucht, in m.
    double displacementPeakM = 0.0;
    /// Nur zum Messen (HS-2, S187): mit `true` wird die Kraft zwischen Hammer und Saite je feinem Schritt
    /// (`1/(rate·ueberabtastung)`) in `kraftN` festgehalten, vom ersten Schritt bis zum Ende des Kontakts.
    bool withForceContour = false;
    std::vector<double> forceN;
};

/// Einen Ton rechnen: `frames` Abtastwerte in eine Seite (Mono), der Wert in
/// Einheiten von `kHammerKraftBezug` Newton am Steg; endet bei null. Mit
/// `messung` wird festgehalten, was beim Anschlag geschieht.
void computeHammerTone(const HammerString& stringIndex, const HammerStrike& strike, std::vector<float>& mono, std::int64_t frames,
                     HammerMeasurement* measurement = nullptr);

/// Die Kraft am Steg, die als 1 ausgegeben wird (von Claude gesetzt; den Pegel
/// des Instruments stimmt Stufe 31h).
inline constexpr double kHammerForceReference = 200.0;

/// Der Schalldruck, der mit Resonanzboden als 1 ausgegeben wird, in Pa (PG1 a, gleich fuer alle
/// Koerper). Gemessen im Messteil von 31c-7 (S150, `test_LoopKoerperKlang`): der lauteste Ton des
/// Steinway D bei Anschlagstufe 0 (Taste 90, eine Sekunde gehalten) erreicht am Hoerort 48,8 Pa
/// Spitze; so liegt er bei −6 dBFS.
inline constexpr double kSoundPressureReference = 97.3;

}  // namespace lumi::kern::hammer
