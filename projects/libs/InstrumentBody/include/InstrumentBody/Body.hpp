/**
 * @file Koerper.hpp
 * @brief Ein gerechneter Instrumentkoerper: was die Datei `.lvinstbody` traegt
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S146–S148: KB1 a, BM3 a,
 *        BM5 a, PL31c-5 a, ST1 a; Stufe 31c-5d)
 *
 * Die gerechneten Moden (je Mode Frequenz, Verlustfaktor, Wert der Form je Stegpunkt,
 * Abstrahlgewicht je Hoerort) und darueber der statistische Teil (seine Groessen und der Samen;
 * gezogen wird beim Bilden der Antworten). Dazu, woraus und wie der Koerper entstand: der
 * Abdruck des Bauplans und die Fassung der Rechnung — ein Test meldet einen Koerper, der nicht
 * mehr zu seinem Bauplan oder zur Rechnung passt (BM3 a, Muster des Waechters der Klangfassung).
 *
 * Lesen und schreiben mit Qt-JSON in der App (`loop/Koerper`); hier nur die Daten.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/Statistics.hpp"

#include <string>
#include <vector>

namespace lumi::body
{

/// Die Fassung der Datei `.lvinstbody`, die dieses Programm schreibt; eine hoehere liest es nicht.
/// Fassung 2 (S149, DM1 a): die Werkstoffe mit ihrem Verlustfaktor, je Mode die Anteile der
/// Verformungsenergie je Werkstoff, im statistischen Teil deren Mittel. Fassung 1 bleibt lesbar.
/// Fassung 3 (S196, F-K1 a): je Mode `airShare`, der Anteil der Bewegungsenergie in der Luft der
/// Loecher (immer geschrieben, 0 = ohne Hohlraum) — damit laesst sich die Daempfung einer gekoppelten
/// Mode nachrechnen: η = (1 − Anteil) · η der Platte + Anteil / Guete der Luft. Fassung 2 bleibt lesbar
/// (Anteil 0).
/// Fassung 4 (S199, KQ25 a): `origin` — woraus der Koerper stammt, `plan` (gerechnet aus einem Bauplan) oder
/// `measurement` (Modalfit an einer Messung, etwa die Gitarre nach dem Archiv Mores 2021); dazu `measurement` mit
/// Datei, Abdruck und Fassung des Fits. Beides immer geschrieben. Fassung 3 liest sich als `plan`.
/// Fassung 5 (S206, KQ35-2 a): die Richtung am Steg — je Mode `bridgeAngle` (Winkel gegen die Senkrechte der Decke,
/// Grad; `bridge` ist der Formwert laengs dieser Richtung), im statistischen Teil `bridgeAngle` (Betrag fuer die
/// gezogenen Moden, Vorzeichen gezogen) und `parallelFactor` (KQ35-1 a: Moden nur parallel zur Decke). Alles immer
/// geschrieben; ein Koerper aus einem Bauplan schreibt 0. Fassung 4 liest sich mit 0.
/// Fassung 6 (S211, KQ53 a): je Mode `springShare`, der Anteil der Verformungsenergie in den Federn an Punkten
/// (KQ49 a; immer geschrieben, 0 = ohne Federn) — damit laesst sich die Daempfung eines Koerpers mit Federn
/// nachrechnen. Fassung 5 liest sich mit 0.
/// Fassung 7 (S215, KQ59 a, KQ63 a): je Mode `tubeShare`, der Anteil der Bewegungsenergie in der Luft laengs eines
/// Rohrs (Bauplan-Fassung 10; immer geschrieben, 0 = ein Druck), ein Teil von `airShare` — damit laesst sich die
/// Daempfung nachrechnen: η = (1 − airShare) · η der Platte + (airShare − tubeShare) / Guete der Oeffnungen +
/// tubeShare / Guete des Rohrs. Fassung 6 liest sich mit 0.
/// Fassung 8 (S218, KQ71 a): je Mode `airLoss`, der Verlustfaktor, den die Luft der Mode gibt (immer geschrieben,
/// 0 = ohne Hohlraum): η = (1 − airShare) · η der Platte + airLoss. Mit den Oeffnungen aus ihrer Geometrie
/// (Bauplan-Fassung 11) haengt er an der Abstrahlung je Mode und laesst sich aus den Anteilen nicht nachrechnen.
/// Fassung 7 liest sich mit 0.
/// Fassung 9 (S304, GZ12 a, RG1 a): `bridgePointBridges`, je Stegpunkt der Steg (0 = Hauptsteg, 1 = 4'-Steg; immer geschrieben).
/// Fassung 8 liest sich mit 0.
inline constexpr int kBodyVersion = 9;

/// Die Fassung des Modalfits fuer gemessene Koerper (`asset/loop/instrument_bodies/make_gitarre.py` traegt dieselbe
/// Zahl). Hochzaehlen, wenn sich bei gleicher Messung und gleicher Beschreibung ein anderer Koerper ergaebe.
/// 2 (KQ26 a, S199): ueber den gefitteten Moden ein statistischer Teil, seine Groessen an der Messung bestimmt.
/// 3 (KQ28 a, S201): die Form je Mode laengs des Stegs an Steg- und Schallkurven gemeinsam gestellt.
/// 4 (KQ35-1 a, KQ35-2 a, S206): die Modendichte 2,2–5 kHz und darueber nach Elie 2011 aufgefuellt, die Richtung am
/// Steg je Mode nach Elie 2012 und je Mode eine zweite nur parallel zur Decke.
inline constexpr int kFitVersion = 4;

/// Woraus ein Koerper stammt (KQ25 a).
enum class Origin
{
    BuildPlan,  ///< gerechnet: `bauplan`, `bauplanAbdruck`, `rechnung.fassung` gelten
    Measurement,  ///< Modalfit an einer Messung: `messung`, `messungAbdruck`, `fitFassung` gelten
};

/// Die Fassung der Rechnung (Netz, Platte, Loeser, Auswertung, statistischer Teil). Hochzaehlen,
/// wenn sich bei gleichem Bauplan ein anderer Koerper ergaebe — dann meldet der Waechter jeden
/// mitgelieferten Koerper als veraltet, bis das Werkzeug ihn neu rechnet.
/// 2 (S149, DM1 a): Daempfung je Werkstoff nach der Verformungsenergie.
inline constexpr int kAlgorithmVersion = 2;

/// Wie ein Koerper gerechnet wurde.
struct Calculation
{
    int version = 0;               ///< kRechenFassung beim Rechnen
    std::string meshProvider;         ///< Name der Umsetzung
    std::string solver;            ///< Name der Umsetzung
    int order = 0;               ///< k der Elemente
    double meshForHz = 0.0;       ///< die Elementgroesse nach MAESSTRO Gl. 1 fuer diese Frequenz
    double fromHz = 0.0;            ///< das Fenster der gerechneten Moden
    double toHz = 0.0;
    int freeQuantities = 0;         ///< zur Auskunft
    double seconds = 0.0;         ///< zur Auskunft

    [[nodiscard]] bool operator==(const Calculation&) const = default;
};

struct Body
{
    std::string title;
    std::string description;
    std::string buildPlan;           ///< der Name der Bauplan-Datei, ohne Ordner
    std::string buildPlanFingerprint;    ///< SHA-256 des Bauplans (wie `loop/Koerper` ihn bildet)
    Origin origin = Origin::BuildPlan;
    std::string measurement;           ///< Herkunft Messung: der Name der Beschreibung `.lvinstbodyfit`, ohne Ordner
    std::string measurementFingerprint;    ///< SHA-256 der Beschreibung (`loop/Koerper`: `messungAbdruck`)
    int fitVersion = 0;            ///< kFitFassung beim Fit; 0 bei Herkunft Bauplan
    Calculation calculation;
    std::vector<int> bridgeKeys;   ///< die Stegpunkte in der Reihenfolge der Werte je Mode (MIDI)
    std::vector<int> bridgeIndices;  ///< je Stegpunkt der Steg (Bauplan-Fassung 12); leer = alle auf dem Hauptsteg
    std::vector<std::string> listeningPoints;  ///< die Hoerorte in der Reihenfolge der Gewichte je Mode
    Air air;
    Damping damping;
    std::vector<std::string> materialNames;    ///< Reihenfolge der Anteile je Mode (DM1 a)
    std::vector<double> materialLoss;   ///< je Werkstoff sein Verlustfaktor, 0 = das Gesetz
    std::vector<ModeInBody> modes;   ///< aufsteigend
    StatisticalPart statistics;        ///< dichte = 0: keiner

    /// Der Steg des Stegpunkts `p` (0 = Hauptsteg).
    [[nodiscard]] int bridgeOf(std::size_t p) const { return p < bridgeIndices.size() ? bridgeIndices[p] : 0; }
    /// So viele Stegpunkte liegen auf dem Hauptsteg (sie stehen vorn, S304).
    [[nodiscard]] std::size_t mainPoints() const
    {
        std::size_t p = 0;
        while (p < bridgeKeys.size() && bridgeOf(p) == 0) ++p;
        return p;
    }

    [[nodiscard]] bool operator==(const Body&) const = default;
};

}  // namespace lumi::koerper
