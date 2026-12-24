/**
 * @file Setzen.hpp
 * @note Uebernommen aus IC `rechnung/setzen/Setzen.hpp` (bb7e6d6, IC Session 5; Instrumente_IC_Konzept.md 34e-4,
 *       ME3 a, Journal J24). Geaendert: Namensraum `lumi::messung::setzen`; innen das LM je Block aus LumiViz
 *       (`levenbergMarquardtJeBlock`, 7.5.12 A2/A3) statt des eigenen LM je Gruppe; dazu Schritt und Ende je
 *       Parameter, ein Beobachter je Iteration und ein Startzustand fuer die Wiederaufnahme (ME3 a).
 * @brief Das Setz-Werkzeug (AUFTRAG_BAU §6, Schritt 5): Levenberg–Marquardt mit Grenzen nach dem Vorbild
 *        (`messung/LevenbergMarquardt.hpp`), aber **mit den Lehren L8–L15** (`VORBILD_FLUEGEL.md`)
 *
 * - **L8** — unabhaengige Gruppen (je Note): je Gruppe eigenes λ, eigene Annahme, eigenes Ende; die Auswertung aller
 *   Gruppen (Jacobi-Spalten, Versuchsschritte) je in **einem** Pool-Aufruf. In LumiViz rechnet das LM je Block
 *   (`InstrumentMeasure/LevenbergMarquardt.hpp`, eine Gruppe = ein Block) — mit **A3**: ein Parameter, dessen Wirkung
 *   √diag(JᵀJ) im normierten Raum unter `Einstellung::wirkungMindestens` Toleranzen liegt, bekommt in dieser Iteration
 *   keinen Schritt (die Entscheidung faellt je Iteration neu; L9 setzt die ganz wirkungslosen vorab fest).
 * - **L9** — die Wirkung je Parameter vor dem Lauf (Diagonale von JᵀJ): wirkungslose bleiben fest und stehen im Bericht.
 * - **L11** — verrauschte Spalten (die Jacobi-Spalte mit h und h/2 verschieden) als Warnung.
 * - **L12** — wellige Groessen zuerst eindimensional durch das Modell (Raster, dann goldener Schnitt), danach der Rest.
 * - **L16** (berichtigt L12) — tragen zwei freie Parameter dieselbe Wahrnehmung (`traegt`, z. B. die Schwebung aus
 *   Chor-Verstimmung und Polarisation), wird keiner von ihnen allein gestaffelt; sie stehen im Bericht als „nicht
 *   gestaffelt“. Die Glaette des **Ziels** je Parameter prueft `welligkeit` vor dem Plan.
 * - **L18** — das Ergebnis ist ein Vorschlag; gesetzt ist erst, was die Probe bestanden hat und gehoert wurde.
 * - **L7, L14** — Bericht mit Treffern **und** Rest, Diagonale, Grenzbefund; je Iteration eine Datei, die Wiederaufnahme
 *   liest die letzte; der Schnitt je Parameter und LM je Gruppe allein als Werkzeuge.
 * - **L13 mit HW1 a/HW2 a** (IC-A2) — die Hoerschwellen stehen je Groessenname in `werte/hoerschwellen.txt`
 *   (`messung/Hoerschwellen.hpp`, Skalen Faktor, dB, Ewert, unsymmetrisch); „hoerbar getroffen“ ist |d| ≤ max(τ, S).
 * - **HW2 a bis HW4 a** (IC-A3) — mehrere Startpunkte, der beste je Gruppe (A5), eindeutig ueber die Startpunkte, die
 *   Glaette je Parameter (ZF8 a (2)), die Probe (HW3 a) und systematische Groessen (`messung/Probe.hpp`).
 *
 * Gesucht wird im normierten Raum u ∈ [0, 1] je Parameter (linear oder logarithmisch zwischen den Grenzen); der Rest
 * ist r_i = (Messung_i − Ziel_i)/Toleranz_i, bei Skala Faktor ln(Messung_i/Ziel_i)/Toleranz_i (wie `Zielsumme`).
 * Deterministisch: die Reihenfolge der Gruppen und Spalten ist fest, der Pool aendert nur die Verteilung (`parallelJe`).
 */
#pragma once

#include "InstrumentMeasure/HearingThresholds.hpp"
#include "InstrumentMeasure/Probe.hpp"

#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace lumi::measure::fitting
{

enum class Scale
{
    Linear,
    Log,
};

struct Parameter
{
    std::string name;
    double value = 0.0;
    double bottom = 0.0, top = 1.0;
    Scale scale = Scale::Linear;
    bool wavy = false;  ///< L12: zuerst eindimensional
    bool fixed = false;    ///< nicht gesucht (von Hand oder nach L9)
    std::string carries{}; ///< L16: die Wahrnehmung, die er traegt (leer = keine geteilte)
    bool limitSourced = false;  ///< HW3 a (3): die Grenzen haben eine Quelle; endet er dort, ist die Gruppe nicht erreichbar
    double step = 0.0;       ///< ME3 a: Differenz der Jacobi-Matrix im normierten Raum (0 = `Einstellung::schrittH`)
    double end = 0.0;          ///< ME3 a: Schritt im normierten Raum, darunter klein (0 = `Einstellung::ende`)
};

struct MeasuredQuantity
{
    std::string name;  ///< auch der Schluessel in `werte/hoerschwellen.txt` (laengstes passendes Praefix)
    double target = 0.0;
    double tolerance = 1.0;  ///< in der Skala: bei Faktor in ln, sonst in der Einheit der Groesse
    measure::Scale scale = measure::Scale::Decibel;  ///< Faktor: r = ln(m/z)/τ; Dezibel und Cent: r = (m − z)/τ
};

/// Eine unabhaengige Gruppe (eine Note): ihre Parameter wirken nur auf ihre Messgroessen.
struct Group
{
    std::string name;
    std::vector<Parameter> parameter;
    std::vector<MeasuredQuantity> targets;
};

/// Das Modell: die Messgroessen der Gruppe `gruppe` bei den Werten `werte` (in Parameter-Einheiten).
using Model = std::function<std::vector<double>(std::size_t group, const std::vector<double>& values)>;

/// ME3 a: was eine Iteration je Gruppe getan hat (fuer Dateien des Aufrufers).
struct GroupStep
{
    bool active = false;  ///< in dieser Iteration gerechnet
    bool accepted = false;
    double residualBefore = 0.0, rest = 0.0;  ///< Σ r²
    double lambdaBefore = 0.0, lambda = 0.0;
    int attempts = 0, discarded = 0;
    int iterations = 0;                ///< so oft war die Gruppe aktiv
    std::vector<double> values;          ///< nach der Iteration, in Parameter-Einheiten
    std::vector<double> diagonal;      ///< von JᵀJ im normierten Raum je Parameter (0: nicht frei), vor dem Schritt
    std::vector<std::size_t> withoutEffect;  ///< A3: Parameter (Index in der Gruppe) ohne Schritt
    std::string end;                   ///< leer, solange die Gruppe weiterlaeuft
};

struct Iteration
{
    int number = 0;
    std::vector<GroupStep> groups;
    int evaluations = 0;  ///< Auswertungen des Modells (Gruppe × Punkt) dieser Iteration
};

using Observer = std::function<void(const Iteration&)>;

/// ME3 a: wo die Suche wieder aufnimmt (die Werte stehen in den Gruppen); leere Listen heissen λ-Start, 0 Iterationen,
/// aktiv. Geht vor `Einstellung::protokoll`.
struct Start
{
    int number = 0;  ///< Iterationen schon gelaufen
    std::vector<double> lambda;
    std::vector<int> iteration;
    std::vector<std::string> end;
};

struct Settings
{
    int maxIterations = 40;
    int maxAttempts = 8;
    double lambdaStart = 1e-2;
    double lambdaFactor = 10.0;
    double end = 0.001;          ///< Schritt im normierten Raum (je Parameter), darunter fertig
    double stepH = 1e-3;       ///< Differenz fuer die Jacobi-Matrix (normiert)
    double effectMin = 1e-8;     ///< L9: Diagonale unter wirkungMin·max — wirkungslos
    double noiseLimit = 0.3;    ///< L11: relative Abweichung der Spalte mit h und h/2
    double minEffect = 0.1;  ///< A3 (LumiViz 7.5.12, SP3 a): darunter kein Schritt in dieser Iteration (Toleranzen)
    int wavinessGrid = 41;        ///< L12
    std::string logFolder;        ///< L7: Ordner fuer die Dateien je Iteration (leer = keine)
    bool resume = true;
    unsigned threads = 0;
    const measure::HearingThresholds* hearingThresholds = nullptr;  ///< HW1 a; ohne: hoerbar getroffen = getroffen
    Observer observer{};      ///< ME3 a: nach jeder Iteration
    std::optional<Start> start{}; ///< ME3 a: Wiederaufnahme durch den Aufrufer
};

struct GroupReport
{
    std::string name;
    std::vector<double> values;
    double residualStart = 0.0, rest = 0.0;  ///< Σ r²
    int hitCount = 0;                      ///< |r| ≤ 1 (ZF1 a)
    int audiblyHit = 0;             ///< HW2 a: |d| ≤ max(τ, S)
    std::vector<measure::Deviation> quantitiesStart, quantities;  ///< je Messgroesse am Start und am Ende
    std::vector<double> diagonal;        ///< von JᵀJ am Ende
    std::vector<std::string> atLimit, ineffective, noisy, notStaggered;  ///< nichtGestaffelt: L16
    std::vector<std::string> withoutEffect;  ///< A3: in der letzten Iteration ohne Schritt
    double lambda = 0.0;                   ///< am Ende
    int iterations = 0;
    std::string end;
};

struct Report
{
    std::vector<GroupReport> groups;
    int firstIteration = 0;  ///< > 0: aus der Wiederaufnahme
    [[nodiscard]] std::string text() const;
};

/// Setzt alle Gruppen (die Werte stehen danach in `gruppen`).
Report set(std::vector<Group>& groups, const Model& model, const Settings& e = {});

/// L14: der Schnitt je Parameter — `punkte` Werte ueber den Bereich, je Wert die Messgroessen.
[[nodiscard]] std::vector<std::pair<double, std::vector<double>>> cut(const Group& g, std::size_t group, std::size_t parameter,
                                                                          const Model& model, int points = 15);

/// L16: die Glaette des Ziels in einem Parameter — je Messgroesse die Zahl der inneren Minima von |r| auf dem Schnitt
/// (`punkte` Werte). Mehr als eins: das Ziel ist in diesem Parameter wellig; dann die Messgroesse aendern, nicht die Suche.
[[nodiscard]] std::vector<int> waviness(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points = 41);

/// Je Messgroesse der Gruppe Modell, Ziel und r bei den Werten `werte` (Parameter-Einheiten) — wie `Zielsumme`.
[[nodiscard]] std::vector<measure::Deviation> deviations(const Group& g, std::size_t group, const Model& model,
                                                            const std::vector<double>& values);

/// ZF8 a (2), HW3 a (2): die Glaette von Σ r² in einem Parameter — Schnitt mit `punkte` Werten ueber seinen Bereich, die
/// anderen auf ihren Werten in `g`. Glatt: hoechstens ein Minimum (die Raender zaehlen mit) und kein Schritt ueber das
/// Dreifache des mittleren (wie LumiViz `test_LoopSalamanderSuche.cpp`, Werkzeug `…_SCHNITT_X`).
struct Smoothness
{
    int minima = 0;
    double largestStep = 0.0, meanStep = 0.0;
    [[nodiscard]] bool smooth() const { return minima <= 1 && largestStep <= 3.0 * meanStep; }
};
[[nodiscard]] Smoothness smoothness(const Group& g, std::size_t group, std::size_t parameter, const Model& model, int points = 15);

/// HW2 a, A5: dieselben Gruppen von mehreren Startpunkten gesetzt (`starts[s][g]`: die Werte der Gruppe g am Start s;
/// je Start ein eigener Unterordner `start_<s>` fuer das Protokoll), dazu je Gruppe der beste Lauf (kleinstes Σ r², bei
/// Gleichstand der fruehere).
struct MultiStart
{
    std::vector<Report> runs;
    std::vector<std::vector<Group>> groupsPerRun;
    std::vector<std::size_t> origin;  ///< je Gruppe der Index des besten Laufs
    std::vector<Group> best;
    Report bestReport;
};
[[nodiscard]] MultiStart fitMultiStart(const std::vector<Group>& groups, const std::vector<std::vector<std::vector<double>>>& starts,
                                     const Model& model, const Settings& e = {});

/// HW2 a: je Messgroesse der Gruppe, ob die Startpunkte an ihr hoechstens max(τ, S) auseinander enden.
[[nodiscard]] std::vector<bool> unique(const MultiStart& m, std::size_t group, const measure::HearingThresholds& thresholds);

/// Die Gruppen eines Berichts als „Tasten“ der Messkette (midi = Index der Gruppe) — fuer `messung::systematik` (HW4 a)
/// und `messung::hoerZahlen`.
[[nodiscard]] std::vector<measure::KeySum> asKeys(const Report& b, bool atStart = false);

/// HW3 a: die Probe. Besteht, wenn (2) die Glaette an mindestens 5/6 der Gruppen haelt (alle nicht festen Parameter am
/// besten Punkt glatt), (3) mindestens 5/6 der Messgroessen eindeutig sind (Gruppen, die nach ZF1 a nicht erreichbar
/// sind — ein Parameter mit belegter Grenze endet am Rand —, zaehlen nicht) und am besten Punkt mehr Groessen hoerbar
/// getroffen sind als an der Vorgabe (den Werten in `vorgabe`).
struct Probe
{
    int groups = 0, smooth = 0;
    int measurable = 0, unique = 0;
    int audibleBest = 0, audibleDefault = 0;
    std::vector<std::string> notReachable, notSmooth;
    [[nodiscard]] bool smoothnessHolds() const { return groups > 0 && 6 * smooth >= 5 * groups; }
    [[nodiscard]] bool uniqueEnough() const { return measurable > 0 && 6 * unique >= 5 * measurable; }
    [[nodiscard]] bool betterThanDefault() const { return audibleBest > audibleDefault; }
    [[nodiscard]] bool passed() const { return smoothnessHolds() && uniqueEnough() && betterThanDefault(); }
    [[nodiscard]] std::string text() const;
};
[[nodiscard]] Probe probe(const std::vector<Group>& defaultValue, const MultiStart& m, const Model& model, const measure::HearingThresholds& thresholds,
                          int smoothPoints = 15);

}  // namespace lumi::messung::setzen
