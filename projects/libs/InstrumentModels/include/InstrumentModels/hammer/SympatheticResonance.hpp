/**
 * @file Mitschwingen.hpp
 * @brief InstrumentModels, Kern `hammerString`: das Mitschwingen der ungedaempften Saiten des Fluegels ueber den Koerper
 *        (Spielweisen_Konzept.md Stufe 31e-2; Entscheide UF8 a, UF9 a, MS1 a, MS2 a; Prototyp
 *        docs/modellierung/hammer-saite/proben/2026-12-21_S302_mitschwingen_probe.cpp, Messung `…_messung.md`)
 *
 * Einseitig nach Bank, Zambon & Fontana 2010, ohne Rueckwirkung auf die Saiten (UF8 a), mit dem Koerper je Stegpunkt:
 *
 * 1. Die Stegkraft einer Taste (die Toene des Stuecks, in N) regt die Moden des Koerpers an ihrem Stegpunkt an.
 * 2. Die Moden geben die Auslenkung an jedem Stegpunkt. Der Anteil der eigenen Kraft an der eigenen Saite faellt weg — der
 *    Ton traegt ihn schon.
 * 3. Jede offene Saite schwingt mit ihren eigenen Chor-Moden (`hammerTeiltonModen`), angeregt am bewegten Ende. **Falle**:
 *    am bewegten Ende zaehlt je Teilton ω² / (ω_k² − ω²), nicht ω_k² / (ω_k² − ω²) — der statische Teil faellt weg
 *    (`statisch`), sonst laege das Mitschwingen ueber 88 Saiten in gleicher Phase 18 dB ueber dem Stueck.
 * 4. Ihre Stegkraft geht durch dieselben Moden des Koerpers zu den zwei Hoerorten (Druck in Pa).
 *
 * **Kopplung** (MS2 a): je Teilton hoechstens so stark, dass der Verlust ueber den Steg (aus Im der Nachgiebigkeit des
 * Koerpers am Stegpunkt) den ganzen Verlust der ersten Stufe der Kurven nicht uebersteigt (`begrenzt`); vorbereitet fuer
 * die Erweiterung b von UF8 a: der Verlust je Teilton steht je Teilton bereit (`kopplung()`), statt fest aus `decay`.
 *
 * **Rate** (MS2 a): gerechnet wird bei `kMitschwingRate` bis `kMitschwingGrenzeHz` — die Moden des Koerpers und der Saiten
 * darueber fallen weg. Die Kraefte kommen bei dieser Rate herein, der Druck geht bei ihr hinaus; das Umsetzen macht der
 * Aufrufer.
 *
 * **Offen** ist eine Saite in den Strecken, die `rechne` fuer ihre Taste bekommt, und ab `ungedaempftAb` immer; die
 * Wechsel gelten auf den Takt genau. Eine Saite, die `ruhe` lang (zweimal ihre Zeit unter dem Daempfer, −120 dB) zu ist,
 * ruht: ihr Zustand wird null.
 *
 * **Exakt in Fenstern** (MS1 a): Das System ist linear und haengt nur ueber die Strecken an der Zeit, nicht am Signal. Die
 * Antworten auf die Kraefte zweier Zeitabschnitte, je fuer sich mit denselben Strecken gerechnet, ergeben zusammen die
 * Antwort auf beide — bis auf die Schwellen bei −120 dB: der Koerper einer Taste rechnet nach ihrer letzten Kraft noch
 * `koerperS` (−120 dB), eine Rechnung endet, wenn ihr Druck ueber 0,5 s unter −120 dB gegen ihre Spitze bleibt.
 * `reichweite` sagt vor dem Rechnen, wie weit eine Rechnung reicht und welche Saiten sie ueberhaupt anregen kann — nur
 * deren Strecken bestimmen ihr Ergebnis.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kDaempferStufen

#include <array>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace lumi::core_models::hammer
{

/// Die Rate der Rechnung (MS2 a): 6 kHz (48 kHz durch 8).
inline constexpr int kSympatheticRate = 6000;
/// Die Obergrenze der Rechnung (MS2 a): 5 kHz kosten das 2,8-Fache bei gleichem Pegel (−9,3 gegen −9,4 dB).
inline constexpr double kSympatheticLimitHz = 2000.0;
/// Die Schwelle der Rechnung in dB unter dem Anfang (Koerper einer Taste, Ruhe einer Saite, Ende der Rechnung).
inline constexpr double kSympatheticThresholdDb = 120.0;

/// Der Koerper, wie das Mitschwingen ihn braucht: je Mode Frequenz, Verlustfaktor η, der Formwert senkrecht zur Decke an
/// jedem Stegpunkt (Reihenfolge `stegTasten`, 1/√kg) und die Abstrahlung zu zwei Hoerorten (links, rechts; √kg/m²).
struct SympatheticBody
{
    struct Mode
    {
        double hz = 0.0;
        double loss = 0.0;
        std::vector<double> form;
        std::array<std::complex<double>, 2> radiation{};
    };
    std::vector<int> bridgeKeys;  ///< je Stegpunkt die Taste (MIDI)
    std::vector<Mode> modes;      ///< alle Moden der Datei (die Kopplung zaehlt sie alle, gerechnet wird bis zur Grenze)
};

/// Die Kraft einer Taste am Steg: ab `start` (Takte der Rate der Rechnung) je Takt ein Wert in N.
struct SympatheticSource
{
    int key = 60;
    std::int64_t start = 0;
    std::vector<float> force;
};

/// Eine Strecke [von, bis) in Takten, in der eine Saite frei ist — oder halb frei (S306, HP7-4 a): auf Stufe s des Daempfers
/// klingt sie mit σ + (max(σ, σ_D) − σ) · (1 − s/16)^2,5 (`daempferAnteil`), ohne die Beruehrung des Tons (die mitschwingende
/// Saite ist beim Kommen des Daempfers kaum ausgelenkt).
struct OpenStretch
{
    std::int64_t from = 0;
    std::int64_t to = 0;
    int velocityLevel = kDamperSteps;  ///< 1 … `kDaempferStufen` (frei)

    [[nodiscard]] bool operator==(const OpenStretch&) const = default;
};

/// Je Taste (Index taste − `kTasteMin`, 88 Eintraege; fehlende = zu) die Strecken, geordnet und ohne Ueberlappung.
using OpenStrings = std::vector<std::vector<OpenStretch>>;

/// Die Kopplung eines Teiltons am Steg (fuer Berichte und die Erweiterung b von UF8 a), Verluste in 1/s.
struct SympatheticCoupling
{
    int key = 0;
    int partial = 0;
    double hz = 0.0;
    double bridgeLoss = 0.0;   ///< aus Im der Nachgiebigkeit des Koerpers am Stegpunkt, ohne Grenze
    double curveLoss = 0.0;  ///< der ganze Verlust der ersten Stufe (der schnellste Chor-Mode mit Anteil > 0,02)
    double factor = 1.0;        ///< so viel der Kopplung bleibt nach MS2 a (1 = ohne Grenze)
};

/// Wie weit eine Rechnung reicht (MS1 a).
struct SympatheticReach
{
    /// bis hierher (Takte) reicht sie: alle angeregten Saiten unter −120 dB, dazu der Ausklang des Koerpers — die Saiten ohne
    /// Daempfer eingeschlossen (sie klingen nach ihren Kurven aus, ihre Strecken stehen fest)
    std::int64_t end = 0;
    /// die Tasten mit Daempfer, deren Saiten sie anregen kann (offen, solange der Koerper Kraft traegt) — nur ihre Strecken
    /// bestimmen das Ergebnis, und je Taste nur bis `bis`
    std::vector<int> keys;
    /// je Eintrag in `tasten`: bis hierher (Takte) ist ihre Saite still (−120 dB) — danach regt nichts sie mehr an (nach dem
    /// Ende der Kraefte und dem Ausklang des Koerpers traegt der Steg keine Bewegung aus dem Fenster)
    std::vector<std::int64_t> to;
};

/// Der Koerper und die 88 Saiten bei der Rate der Rechnung, bereit fuer beliebig viele Rechnungen (von jedem Thread aus).
class SympatheticResonance
{
public:
    /// `saite` die Kurven des Fluegels, `ungedaempftAb` die erste Taste ohne Daempfer, `koerper` mit 88 Stegpunkten oder
    /// weniger (eine Taste ohne Stegpunkt koppelt nicht). `begrenzt` nach MS2 a (ohne: die Kopplung aus dem Koerper).
    SympatheticResonance(const HammerString& stringIndex, int undampedFrom, const SympatheticBody& body, int rate = kSympatheticRate,
                 double limitHz = kSympatheticLimitHz, bool limited = true, const Bridge* bridge = nullptr);

    /// Der Druck an den zwei Hoerorten (Pa, verschraenkt links/rechts) auf die Kraefte `quellen` mit den Strecken `offen`,
    /// hoechstens `hoechstens` Takte; endet frueher, wenn die Kraefte vorbei sind und der Druck ueber 0,5 s um `stilleDb`
    /// (Vorgabe 120 dB) unter seiner Spitze bleibt. Leer ohne Kraft.
    [[nodiscard]] std::vector<float> compute(const std::vector<SympatheticSource>& sources, const OpenStrings& open,
                                            std::int64_t maximum, double silenceDb = kSympatheticThresholdDb) const;
    /// Gegenprobe: die Kraefte selbst durch die Moden des Koerpers bis zur Grenze zu den Hoerorten (ohne Saiten).
    [[nodiscard]] std::vector<float> throughBody(const std::vector<SympatheticSource>& sources, std::int64_t frames) const;

    /// Wie weit eine Rechnung reicht, deren Kraefte bei `kraftEnde` (Takte) enden, mit den Strecken `offen` (siehe
    /// `MitschwingReichweite`): je angeregter Saite ab dem Ende der Anregung ihr Pegel — offen faellt er mit ihrer Zeit
    /// `klingS`, zu mit der schnelleren von `daempferS` und `klingS`, auf einer Stufe dazwischen — bis `unterDb` (Vorgabe −120 dB); das Spaeteste plus
    /// `koerperS`.
    [[nodiscard]] SympatheticReach reach(const OpenStrings& open, std::int64_t forceEnd,
                                                  double belowDb = kSympatheticThresholdDb) const;

    [[nodiscard]] int rate() const { return m_rate; }
    [[nodiscard]] int undampedFrom() const { return m_undampedFrom; }
    [[nodiscard]] int bodyModes() const { return m_m; }
    [[nodiscard]] std::size_t stringModes() const { return m_sr.size(); }
    /// Die Zeit bis −60 dB unter dem Daempfer (`daempferS` der Kurven), s.
    [[nodiscard]] double damperS(int key) const;
    /// Die Zeit bis −60 dB der offenen Saite (ihr langsamster Chor-Mode mit Anteil > 0,02 bis zur Grenze), s; 0 = ohne Teilton.
    [[nodiscard]] double ringS(int key) const;
    /// Die Zeit bis −120 dB des langsamsten Koerpermodes bis zur Grenze, s.
    [[nodiscard]] double bodyS() const { return m_bodyS; }
    /// Je Teilton bis zur Grenze die Kopplung am Steg.
    [[nodiscard]] const std::vector<SympatheticCoupling>& coupling() const { return m_coupling; }

private:
    /// Die Pole und die Antwort auf eine stehende Auslenkung auf einer Stufe zwischen zu und frei (je Rechnung bei Bedarf).
    struct StepPoles
    {
        std::vector<float> re, im, staticPart;
    };
    [[nodiscard]] StepPoles polesAt(int velocityLevel) const;

    int m_rate = kSympatheticRate;
    int m_undampedFrom = 89;
    int m_m = 0;                       ///< Moden des Koerpers bis zur Grenze
    std::vector<float> m_phi;          ///< [Mode][Taste − 21]
    std::vector<float> m_pr, m_pi, m_in, m_w2;
    std::array<std::vector<float>, 2> m_gr, m_gi;
    std::vector<int> m_ab;             ///< je Saite der Bereich ihrer Moden (89 Eintraege)
    std::vector<float> m_sr, m_si, m_dr, m_di, m_cr, m_ci;
    std::vector<std::complex<double>> m_lambda, m_input;  ///< je Mode λ und die Kopplung genau — fuer `poleBei`
    std::vector<float> m_static;     ///< je Saite die Antwort auf eine stehende Auslenkung (wird abgezogen)
    std::vector<double> m_damperS, m_ringS;
    double m_bodyS = 0.0;
    std::int64_t m_bodyTicks = 0;   ///< `koerperS` in Takten
    std::vector<std::int64_t> m_restTicks;  ///< je Saite: so lange zu, dann ruht sie (2 · `daempferS`)
    std::vector<SympatheticCoupling> m_coupling;
};

}  // namespace lumi::kern::hammer
