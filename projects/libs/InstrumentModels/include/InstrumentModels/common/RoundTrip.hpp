/**
 * @file Umlauf.hpp
 * @brief InstrumentModels, gemeinsam: der Umlauf der Saite im Takt — das Ziel (die Saite als Welle) und das Filter, das
 *        ihn nachbildet (Instrumente_IC_Konzept.md UL1 a–UL3-1 a, ZK1 a; Herleitung `docs/modellierung/gezupfte-saite/
 *        2026-11-18_S205_herleitung.md` §2, §9; Teilplan 34k-7c)
 *
 * **Das Ziel.** Eine Welle laeuft vom Steg zum Sattel und zurueck: E(ω) = exp(−2 i k L) mit der Wellenzahl der steifen,
 * gedaempften Saite (Pruefstand S199 `saite_wellen`, `saiten_eta`):
 *
 * - k² = (−T + √(T² + 4 EI m ω²)) / (2 EI), k ← k · (1 − i η / 2)
 * - η nach Valette (Woodhouse u. a. 2012 Gl. 4): T (η_F + η_A / ω) / (T + EI k²) + EI η_B k² / (T + EI k²);
 * - monofil (Durchmesser > 0): die Luft nach Stokes mit dem Zuschlag (d + 0,2 mm) und die Biegung (Woodhouse &
 *   Lynch-Aird 2019 Gl. 11, 12, 14, 15), die Frequenz der Luft mindestens 20 Hz.
 *
 * Betrag |E| = exp(2 L Im k) (Im k < 0), Phase (positiv, waechst) 2 L Re k.
 *
 * **Das Filter** (UL3 a, UL3-1 a): H(z) = z^(−N) · Glied(D) · Kette(z) · Verlust(z) — ganzzahliger Verzug N, ein
 * Thiran-Allpass fuer den gebrochenen Verzug D (Ordnung 5, D in [4,5 ; 5,5)), eine Kette von Biquad-Allpaessen
 *
 *   A(z) = (r² − 2 r cos θ z⁻¹ + z⁻²) / (1 − 2 r cos θ z⁻¹ + r² z⁻²)
 *
 * und ein Verlust b(z) / a(z) (a₀ = 1, |H| ≤ 1). Der Thiran-Allpass: a_k = (−1)^k C(N,k) Π_{n=0..N} (D − N + n) /
 * (D − N + k + n), der Zaehler ist der Nenner gespiegelt.
 *
 * Phase heisst hier ueberall der **Verzug** −arg H (positiv, laengs ω stetig); Frequenzen ω in rad je Takt.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include <complex>
#include <cstddef>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>
#include <cmath>
#include <vector>

namespace lumi::core_models::roundtrip
{

/// Die Werte einer Saite (SI). Durchmesser > 0: monofil (Luft nach Stokes), sonst Valette mit η_F und η_A.
struct StringValues
{
    double tension = 0.0;             ///< T, N
    double mass = 0.0;           ///< m, kg/m
    double bendingStiffness = 0.0;     ///< EI, N m²
    double lossBending = 0.0;  ///< η_B
    double lossInner = 0.0;    ///< η_F (Valette)
    double lossAir = 0.0;     ///< η_A (Valette), 1/s
    double diameter = 0.0;     ///< m; > 0: monofil
    double density = 0.0;          ///< kg/m³ (monofil)

    [[nodiscard]] bool operator==(const StringValues&) const = default;
};

/// Die Wellenzahl k(ω) der Saite mit der schwingenden Laenge `laenge` bei der Kreisfrequenz ω (rad/s, > 0) — kausal
/// (VL7 a, siehe `KausalerVerlust`): Re k = k′(ω) + Δk(ω), Im k wie `wellenzahlOhneDispersion`.
[[nodiscard]] std::complex<double> wavenumber(const StringValues& string, double length, double omega);

/// Die Wellenzahl bis S224: k = √k² (1 − i η / 2) — der Verlust ohne die Dispersion, die nach Kramers–Kronig zu ihm
/// gehoert (akausal: an Laute und Oud lag der Zupf bis −68 dB vor dem Loslassen, `proben/2026-11-27_S224_*`).
[[nodiscard]] std::complex<double> wavenumberWithoutDispersion(const StringValues& string, double omega);

/// √k² der verlustfreien steifen Saite mit Zug `zug` und Biegesteife `steife` (ω auch komplex).
[[nodiscard]] std::complex<double> wavenumberLossless(double tension, double mass, double stiffness, std::complex<double> omega);

/// VL7 a: der Verlust der Saite kausal. Der Betrag des Umlaufs bleibt e^(−α x) (α = −Im k ohne Dispersion), die Phase
/// bekommt die Dispersion Δk, die nach Kramers–Kronig zu ihm gehoert (minimalphasig: das reelle Cepstrum von Im k auf
/// kVerlustFein Werten der reellen Achse bei kVerlustRate, gefaltet; Δk = −Im FFT(gefaltet)) — je Satz Saitenwerte einmal.
/// Damit die Teiltoene bleiben, wo die Quellen sie messen (E_B kommt aus den gemessenen Obertoenen: Lynch-Aird & Woodhouse
/// 2017 Gl. 17, 18), werden Zug und Biegesteife der verlustfreien Wellenzahl k′ je Saite und Laenge neu angepasst
/// (`kausalAngepasst`): die Teiltoene 2 L (Re k′(ω_n) + Δk(ω_n)) = 2π n gleich denen der Vorgabe, f_n = √((T q² + EI q⁴) / m)
/// / 2π mit q = n π / L, n = 1 … 30 bis 20 kHz, in Cent (Gauss-Newton in (T′/T, EI′/EI), Differenzen 10⁻⁷, 30 Schritte;
/// die Teiltoene des neuen Modells je n mit 60 Halbierungen in [0,9 ; 1,1] ω_n). Ueber die Laenge gemeinsam reichen zwei
/// Werte nicht: an der Darmsaite der Laute 38 blieben 10,6 Cent (S224). Die Saitenwerte selbst bleiben.
struct CausalLoss
{
    double step = 0.0;       ///< Hz zwischen den Werten von `dk`
    std::vector<double> dk;     ///< Δk ab 0 Hz, 1/m

    /// Δk bei ω (rad/s, Betrag), linear zwischen den Werten.
    [[nodiscard]] double at(double omega) const;
};
/// Der Takt, in dem der kausale Verlust gerechnet wird: sein Band (Kramers–Kronig ueber 0 … 24 kHz) ist Teil des Modells
/// wie im Bezug (`kausal_verlust` mit FS 48 kHz) — er wandert nicht mit dem Takt der Schleife (SU1 a, S225).
inline constexpr double kLossRate = 48000.0;
inline constexpr std::size_t kLossFine = std::size_t{1} << 20;  ///< das Raster des Cepstrums (21,8 s bei kVerlustRate)
inline constexpr std::size_t kLossStoreStride = 16;                   ///< jeder 16. Wert wird gemerkt (0,73 Hz)

/// Der kausale Verlust einer Saite; je Satz Saitenwerte einmal gerechnet und geteilt (von mehreren Threads benutzbar).
[[nodiscard]] std::shared_ptr<const CausalLoss> causalLoss(const StringValues& string);

/// Der kausale Verlust auf der Geraden ω − i s₀ (die Quelle und der Bezug rechnen dort): Δk + i Im k als eine analytische
/// Funktion fortgesetzt. Das gefaltete Cepstrum c von Im k (siehe `KausalerVerlust`) ist kausal; G(ω) = FFT(c) traegt auf
/// der reellen Achse Im k − i Δk, also Δk + i Im k = i G. Auf der Geraden ist G(ω − i s₀) = FFT(c · e^(−s₀ q / kVerlustRate)),
/// genau. Bis S224 nahm die Quelle Δk an |Re ω| und fuegte es zur fortgesetzten Wellenzahl k′(ω − i s₀): auf der Geraden
/// fehlte −i s₀ dΔk/dω gegen den Anteil des angepassten Zugs, im Bezug klang die Laute 38 (T′/T 1,041) so rund 10 %
/// langsamer ab (`proben/2026-11-28_S224_laute38_kopplung.txt`). Auf der reellen Achse (s₀ = 0) Δk + i Im k mit Im k
/// am Raster (ab 1 Hz), linear zwischen den Werten.
struct CausalLossOnStraightLine
{
    double s0 = 0.0;                         ///< 1/s
    double step = 0.0;                    ///< Hz zwischen den Werten
    std::vector<std::complex<double>> value;  ///< Δk + i Im k bei ω − i s₀ ab 0 Hz, 1/m

    /// Der Wert bei ω − i s₀ (ω in rad/s, Betrag), linear zwischen den Werten.
    [[nodiscard]] std::complex<double> at(double omega) const;
};
/// Je Satz Saitenwerte und s₀ einmal gerechnet und geteilt.
[[nodiscard]] std::shared_ptr<const CausalLossOnStraightLine> causalLossOn(const StringValues& string, double s0);

/// Zug und Biegesteife der verlustfreien Wellenzahl, je Saite und Laenge angepasst (siehe `KausalerVerlust`).
struct CausallyFitted
{
    double tensionFactor = 1.0;     ///< T′ / T
    double stiffnessFactor = 1.0;  ///< EI′ / EI
    double restCent = 0.0;      ///< der groesste Betrag der Teiltoene gegen die Vorgabe nach der Anpassung
};
[[nodiscard]] CausallyFitted causallyFitted(const StringValues& string, double length);

/// Betrag und Verzug des Umlaufs exp(−2 i k L) bei `hz`.
struct RoundTripValue
{
    double magnitude = 1.0;
    double delay = 0.0;  ///< rad, positiv
};
[[nodiscard]] RoundTripValue roundTripOfString(const StringValues& string, double length, double hz);

/// Ein Biquad-Allpass mit Polradius r und Polwinkel θ.
struct Biquad
{
    double radius = 0.0;
    double angle = 0.0;

    [[nodiscard]] bool operator==(const Biquad&) const = default;
};

/// Der Verzug der Kette bei ω (stetig, positiv): Σ 2ω + 2 atan2(r sin(ω − θ), 1 − r cos(ω − θ)) + 2 atan2(r sin(ω + θ),
/// 1 − r cos(ω + θ)).
[[nodiscard]] double chainDelay(const std::vector<Biquad>& chain, double omega);

/// Die Antwort b(e^{iω}) / a(e^{iω}) = Σ b_k e^{−ikω} / Σ a_k e^{−ikω}.
[[nodiscard]] std::complex<double> response(const std::vector<double>& b, const std::vector<double>& a, double omega);

/// Ein Abschnitt des Verlusts: (1 + b1 z⁻¹ + b2 z⁻²) / (1 + a1 z⁻¹ + a2 z⁻²).
struct LossSection
{
    double b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

    [[nodiscard]] bool operator==(const LossSection&) const = default;
};

/// Der Verlust je Umlauf (VF1 a, S225): eine Verstaerkung und Abschnitte zweiter Ordnung. Bis S225 stand er in Direktform
/// 8. Ordnung — mit Polen um 0,997 bei 96 kHz hebt sich deren Nenner bei tiefen Frequenzen bis auf wenige Stellen weg.
struct Loss
{
    double gain = 1.0;
    std::vector<LossSection> sections;

    [[nodiscard]] std::complex<double> response(double omega) const;
    [[nodiscard]] bool operator==(const Loss&) const = default;
};

/// Pole und Nullstellen eines Abschnitts aus zwei freien Werten: c2 = tanh q, c1 = (1 + c2) tanh p (das Stabilitaetsdreieck).
[[nodiscard]] inline std::pair<double, double> sectionFrom(double p, double q)
{
    const double c2 = std::tanh(q);
    return {(1.0 + c2) * std::tanh(p), c2};
}

/// Der Nenner des Thiran-Allpasses der Ordnung `ordnung` fuer den Verzug `verzug` (a₀ = 1); der Zaehler ist er gespiegelt.
[[nodiscard]] std::vector<double> thiranDenominator(double delay, int order);

/// Der Verzug des Thiran-Allpasses bei ω, stetig von ω → 0 an (wie die Vorlage: von 10⁻⁶ an abgewickelt).
[[nodiscard]] double delayThiran(double delay, int order, double omega);

/// Die untere Grenze des gebrochenen Verzugs: Thiran der Ordnung N nimmt D in [N − ½ ; N + ½).
[[nodiscard]] inline double delayLowerLimit(int order) { return order - 0.5; }

/// Der Takt der Saitenschleife und die Vorgabe des Entwurfs (SU1 a, S225: 96 kHz — der Steg „genau fuer stueckweise
/// lineare Kraft“ nahm bei 48 kHz ueber 8 kHz 0,5–1,2 dB zu wenig ab). Ein Filter und eine Tafel tragen ihren Takt
/// (`rate`); der Entwurf rechnet in jedem (`EntwurfOptionen::rate`), die Proben S205 bei 48 kHz.
inline constexpr double kRate = 96000.0;

/// Das Umlauffilter einer Stelle (einer Taste, oder einer Lage auf einer Saite).
struct RoundTripFilter
{
    double rate = kRate;        ///< der Takt, fuer den es entworfen ist, Hz
    int delayWhole = 0;         ///< N
    int termOrder = 5;       ///< Thiran
    double termDelay = 4.5;   ///< D
    std::vector<Biquad> chain;
    Loss loss;

    /// Die Antwort ohne z^(−N).
    [[nodiscard]] std::complex<double> response(double omega) const;

    [[nodiscard]] bool operator==(const RoundTripFilter&) const = default;
};

/// Stimmt das Glied: `sollVerzug` ist der Verzug, den Glied und ganzzahliger Verzug bei `omega1` (dem Grundton)
/// zusammen tragen sollen (Ziel minus Verlust minus Kette). Setzt N = ⌊soll/ω₁ − (Ordnung − ½)⌋ und D mit acht
/// Newton-Schritten an der genauen Phase des Glieds (wie die Vorlage). Falsch, wenn kein Platz bleibt
/// (soll/ω₁ < Ordnung + ½) — dann bleibt das Filter unveraendert.
bool tuneTerm(RoundTripFilter& filter, double omega1, double targetDelay);

// ---------------------------------------------------------------- zur Laufzeit (seit 0.9.0, 34k-7d-3)
// Was der Kern braucht, um ein Filter aus der gestimmten Tafel zu bilden: das Glied am Grundton stimmen und die gebundene
// Tafel einer Saite an einer Lage lesen. Der Entwurf (`InstrumentMeasure/UmlaufEntwurf`) rechnet mit denselben Funktionen.

/// Das Raster des Entwurfs: 1 … 20 000 Hz in 0,5 Hz (in jedem Takt dasselbe).
inline constexpr std::size_t kGrid = 39999;
/// Die Frequenz der Stelle `i` des Rasters.
[[nodiscard]] inline double gridHz(std::size_t i) { return 1.0 + 0.5 * static_cast<double>(i); }
/// Hz in rad je Takt bei `rate`.
[[nodiscard]] inline double omegaOf(double hz, double rate) { return 2.0 * std::numbers::pi * hz / rate; }

/// Der Verzug −unwrap(arg h) laengs einer Folge von Antworten (wie numpy; die Folge auf dem Raster).
[[nodiscard]] std::vector<double> delayOf(const std::vector<std::complex<double>>& h);

/// Der Grundton der Saite aus ihrem Umlauf: die Stelle, an der der Verzug 2π erreicht, auf dem Raster linear (wie der
/// Entwurf, `np.interp`). 0, wenn der Verzug bis 20 kHz 2π nicht erreicht.
[[nodiscard]] double fundamentalOfString(const StringValues& string, double length);

/// Stimmt das Glied eines Filters am Grundton der Saite, wie der Entwurf es nach jeder Anpassung tut: Soll ist der Verzug
/// des Ziels minus der des Verlusts (abgewickelt auf dem Raster) minus der der Kette, je auf dem Raster bei f₁ linear.
/// Falsch, wenn die Saite keinen Grundton bis 20 kHz hat oder das Glied nicht passt (`stimmeGlied`). Im Takt des Filters.
bool tuneAtFundamental(RoundTripFilter& filter, const StringValues& string, double length);

/// Was `stimmeAmGrundton` dem Glied vorgibt (seit 0.26.0, 34k-8c): der Grundton ω₁ (rad je Takt) und der Verzug, den Glied und
/// ganzzahliger Verzug dort tragen sollen. `stimmeAmGrundton` ist `stimmeGlied(filter, omega, soll)` damit, Bit fuer Bit.
struct TermTarget
{
    double omega = 0.0;
    double target = 0.0;
};
[[nodiscard]] std::optional<TermTarget> termTargetAtFundamental(const RoundTripFilter& filter, const StringValues& string, double length);

/// Die obere Grenze des Polradius der Kette.
inline constexpr double kRadiusMax = 0.99;
/// Jenseits dieser Grenze ist sigmoid konstant (die Logit-Parameter der Kette, TK2 a).
inline constexpr double kLogitLimit = 40.0;
[[nodiscard]] double sigmoid(double x);
/// Die Legendre-Polynome P₀ … P_grad bei t.
[[nodiscard]] std::vector<double> legendre(double t, int degree);

/// Die Tafel einer Saite, gebunden ueber die Lage (Gitarre, Laute, Oud; UL3-1 a): je Biquad die Beiwerte von
/// logit(r / kRadiusMax) und logit(θ / π) als Legendre-Reihe in 2 u / buende − 1, ebenso der Verlust (VF1 a): ln der
/// Verstaerkung und je Abschnitt die vier freien Werte (`abschnittAus`). Das Glied stimmt der Kern an der Lage selbst
/// (`filterAn`).
struct StringTable
{
    double rate = kRate;  ///< der Takt, fuer den sie entworfen ist, Hz (SU1 a)
    int frets = 0;
    double scaleLength = 0.0;
    int degree = 3;
    std::vector<std::vector<double>> radiusSeries, angleSeries;
    struct LossSeries
    {
        std::vector<double> numeratorP, numeratorQ, denominatorP, denominatorQ;

        [[nodiscard]] bool operator==(const LossSeries&) const = default;
    };
    std::vector<double> lossLevel;  ///< ln der Verstaerkung, Legendre-Reihe
    std::vector<LossSeries> loss;  ///< je Abschnitt

    /// Die Kette an der Lage `lage` (Buende, gebrochen).
    [[nodiscard]] std::vector<Biquad> chainAt(double placement) const;
    /// Der Verlust an der Lage.
    [[nodiscard]] Loss lossAt(double placement) const;

    [[nodiscard]] bool operator==(const StringTable&) const = default;
};

/// Das Filter einer Saite an der Lage `lage` (Buende, gebrochen; die Laenge ist mensur · 2^(−lage/12)): Kette und Verlust
/// aus der Tafel, das Glied (Thiran 5) am Grundton gestimmt. `std::nullopt`, wenn es nicht passt.
[[nodiscard]] std::optional<RoundTripFilter> filterAn(const StringTable& table, const StringValues& string, double placement);

/// Ein IIR in transponierter Direktform II (a₀ = 1), doppelt genau.
class Iir
{
public:
    Iir() = default;
    Iir(std::vector<double> b, std::vector<double> a);
    double step(double x);
    void clear();
    /// Seit 0.26.0 (34k-8c): neue Beiwerte, der Zustand bleibt (gleiche Ordnung; sonst beginnt er leer).
    void setCoefficients(std::vector<double> b, std::vector<double> a);
    /// Dasselbe fuer einen Abschnitt zweiter Ordnung mit a₀ = 1, ohne neuen Speicher (nur, wenn er schon zweiter Ordnung ist).
    void setSecondOrder(double b0, double b1, double b2, double a1, double a2);

private:
    std::vector<double> m_b, m_a, m_z;
};

/// Ein IIR in Direktform I (a₀ = 1), doppelt genau (seit 0.28.0, GW5 a): sein Zustand sind die eigenen letzten Ein- und
/// Ausgaenge — Signale, keine mit den Beiwerten gewichteten Mischungen. Bekommt er neue Beiwerte, laeuft er an denselben
/// Signalen weiter; die transponierte Direktform II (`Iir`) gibt dann je Umstimmen einen Stoss, der sich im Ring einer Saite
/// mit wechselnder Lage aufsummiert (S237: Bend 200 Cent hin und zurueck +1,4 dB, Vibrato 30 Cent in 0,6 s +6,1 dB).
class IirSignal
{
public:
    IirSignal() = default;
    IirSignal(std::vector<double> b, std::vector<double> a);
    double step(double x);
    /// Die Eingaenge liest er im Ring: x[t − k] = ring[lese − k] (rueckwaerts um den Ring). Springt `lese`, ruecken sie mit —
    /// der eigene Zustand sind nur die letzten Ausgaenge. Der Ring muss `ordnung()` Takte hinter `lese` noch tragen.
    double stepAtRing(const std::vector<double>& ring, std::size_t readIndex);
    void clear();
    /// Neue Beiwerte, die Signale bleiben (gleiche Ordnung; sonst beginnt er leer).
    void setCoefficients(std::vector<double> b, std::vector<double> a);
    /// Dasselbe fuer einen Abschnitt zweiter Ordnung mit a₀ = 1, ohne neuen Speicher (nur, wenn er schon zweiter Ordnung ist).
    void setSecondOrder(double b0, double b1, double b2, double a1, double a2);
    [[nodiscard]] std::size_t order() const { return m_b.empty() ? 0 : m_b.size() - 1; }

private:
    std::vector<double> m_b, m_a, m_x, m_y;  // m_x, m_y: juengster zuerst
};

/// Wie viele Takte hinter dem Lesezeiger der Ring einer Saite mit wechselnder Lage noch tragen muss (das Glied, Thiran 5,
/// liest dort seine Eingaenge; GW5 a).
inline constexpr std::size_t kTermTapsAtRing = 5;

/// Das Umlauffilter im Takt, ohne den ganzzahligen Verzug: Verlust, Kette, Glied hintereinander.
class RoundTripRunner
{
public:
    RoundTripRunner() = default;
    explicit RoundTripRunner(const RoundTripFilter& filter);
    /// Seit 0.28.0 (GW5 a): `amRing` — fuer eine Saite mit wechselnder Lage. Alle Teile in Direktform I (`IirSignal`), das
    /// Glied vorn: es liest im Ring (`schrittAmRing`), dahinter Verlust und Kette. Dieselben Filter wie ohne `amRing`, im
    /// eingeschwungenen Zustand derselbe Ausgang bis auf Rundung; `schritt` gilt dann nicht.
    RoundTripRunner(const RoundTripFilter& filter, bool amRing);
    double step(double x);
    /// Nur mit `amRing`: ein Takt, der Eingang ist ring[lese].
    double stepAtRing(const std::vector<double>& ring, std::size_t readIndex);
    [[nodiscard]] bool amRing() const { return m_amRing; }
    void clear();
    /// Seit 0.26.0 (34k-8c, eine Saite mit wechselnder Lage): die Beiwerte eines anderen Filters derselben Gestalt (Zahl der
    /// Abschnitte, der Biquads und Ordnung des Glieds), der Zustand jedes Glieds bleibt.
    void set(const RoundTripFilter& filter);

private:
    double m_gain = 1.0;
    std::vector<Iir> m_loss;
    std::vector<Iir> m_chain;
    Iir m_term;
    bool m_amRing = false;
    std::vector<IirSignal> m_lossS;
    std::vector<IirSignal> m_chainS;
    IirSignal m_termS;
};

}  // namespace lumi::kern::umlauf
