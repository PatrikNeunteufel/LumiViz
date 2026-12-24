/**
 ****************************************************************************************
 * @file   LevenbergMarquardt.hpp
 * @brief  7.5.10 (SM4 b): Levenberg–Marquardt mit Grenzen fuer das Setzen der Hammer-Saite an den Stuetzpunkten
 *         (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S156/S157: ZF6 a, SP2 a)
 *
 * @details
 * Reines C++ ohne Qt und ohne Eigen — die Normalgleichungen sind klein (rund 200 Parameter). Je Iteration wird die
 * Jacobi-Matrix J am Punkt x einmal gebildet; der Schritt loest (JᵀJ + λ·diag(JᵀJ))·δ = −Jᵀr (Marquardt-Skalierung,
 * Gauss mit Spaltenpivot). Ein Schritt mit kleinerem Rest Σr² wird genommen und λ durch `lambdaFaktor` geteilt, ein
 * schlechterer verworfen und λ mit ihm malgenommen (bis `versucheHoechstens` Versuche je Iteration). Die Grenzen
 * wirken durch Abschneiden nach dem Schritt. Ende, wenn jeder Schritt unter `LmRaum::ende` liegt — seit ME4 a (S177, wie
 * IC `setzen`) wird auch dieser letzte kleine Schritt ausgewertet und genommen, wenn er den Rest senkt (der Auftrag 7.5.10:
 * 1 % der Groesse — log 0,01, linear 1 % des Bereichs), wenn kein Versuch den Rest senkt, oder nach
 * `iterationenHoechstens`. Die Jacobi-Matrix je Gruppe (`jacobiJeGruppe`) lenkt alle Parameter einer Gruppe zugleich
 * aus — gueltig, wenn jeder Parameter der Gruppe nur auf seine eigenen Zeilen wirkt (Lesart Claude S161: ein
 * Stuetzpunkt wirkt nur auf den Ton seiner Taste).
 *
 * 7.5.12 (V2 a, A2 und A3): `levenbergMarquardtJeBlock` fuehrt dieselbe Suche je Block (je Taste) mit eigenem λ,
 * eigener Annahme und eigenem Ende; die Bloecke sind disjunkt und haben eigene Residuen. Alle aktiven Bloecke werden
 * zusammen ausgewertet: der Rueckruf `LmResiduenBloecke(punkte, bloecke)` gibt eine flache Liste zurueck, Eintrag
 * `p · bloecke.size() + k` sind die Residuen des Blocks `bloecke[k]` am Punkt `punkte[p]`. Die Jacobi-Matrix entsteht
 * aus einer Auswertung je Gruppe (alle Parameter der Gruppe in allen aktiven Bloecken ausgelenkt), die Versuchsschritte
 * aller noch nicht entschiedenen Bloecke liegen in einem gemeinsamen Punkt. Ein beendeter Block wird nicht mehr
 * ausgewertet. A3: ein Parameter, dessen Wirkung √diag(JᵀJ) · Bereich am aktuellen Punkt unter `wirkungMindestens`
 * Toleranzen liegt, bekommt keinen Schritt (`lmSchritt` mit Maske) — die Entscheidung faellt je Iteration neu.
 ****************************************************************************************
 */

#pragma once

#include "InstrumentCore/LeastSquares.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace lumi::measure
{

/// Eine dichte Matrix, zeilenweise; und a·x = b nach Gauss mit Spaltenpivot (eine Spalte ohne Pivot bekommt x = 0) —
/// seit 0.8.0 in `InstrumentCore/Ausgleich` (Core 0.10.0; der Kern `pluckedString` rechnet zur Laufzeit damit, 34k-7d-4).
using core_models::Matrix;
using core_models::solve;

double sumOfSquares(const std::vector<double>& r);

/// Die Diagonale von JᵀJ — je Parameter, wie stark die Residuen auf ihn antworten.
std::vector<double> diagonalJtJ(const Matrix& j);

/// Der Schritt δ aus (JᵀJ + λ·diag(JᵀJ))·δ = −Jᵀr; eine Diagonale von null wird fuer die Daempfung auf ein Billionstel
/// der groessten gehoben (sonst bliebe die Matrix bei einem Parameter ohne Wirkung singulaer).
std::vector<double> lmStep(const Matrix& j, const std::vector<double>& r, double lambda);

/// Der Schritt nur fuer die Parameter mit `frei[p]` (A3): die uebrigen fallen aus dem Gleichungssystem (Spalte
/// gestrichen) und bekommen 0. Sind alle frei, bitgleich `lmSchritt(j, r, lambda)`.
std::vector<double> lmStep(const Matrix& j, const std::vector<double>& r, double lambda, const std::vector<bool>& free);

/// Grenzen und Ende je Parameter (in der Koordinate der Suche).
struct LmSpace
{
    std::vector<double> bottom;
    std::vector<double> top;
    /// Ein Schritt darunter gilt als klein; sind alle klein, endet die Suche.
    std::vector<double> end;
};

struct LmSettings
{
    double lambdaStart = 1e-3;
    double lambdaFactor = 10.0;
    int maxIterations = 20;
    int maxAttempts = 10;
    /// A3 (nur `levenbergMarquardtJeBlock`): ein Parameter mit weniger Wirkung √diag(JᵀJ) · Bereich (in Toleranzen)
    /// bekommt keinen Schritt (SP3 a, Lesart Claude S162; Wert aus 7.5.10 `kNichtAufgeloest`).
    double minEffect = 0.1;
};

/// Was eine Iteration getan hat (fuer Bericht und Dateien).
struct LmIteration
{
    int index = 0;
    std::vector<double> x;    ///< nach der Iteration
    std::vector<double> r;
    double rest = 0.0;
    double residualBefore = 0.0;
    double lambdaBefore = 0.0;
    double lambda = 0.0;      ///< nach der Iteration
    int attempts = 0;         ///< ausgewertete Schritte
    int discarded = 0;
    bool accepted = false;
    double stepShare = 0.0;  ///< groesster |Schritt| / ende ueber die Parameter (< 1: klein)
    std::vector<double> diagonal;  ///< von JᵀJ am Punkt vor dem Schritt
    std::vector<std::size_t> atLimit;
    int residualEvaluations = 0;
    std::string end;  ///< leer, solange die Suche weiterlaeuft
};

struct LmResult
{
    std::vector<double> x;
    std::vector<double> r;
    double rest = 0.0;
    double lambda = 0.0;
    int iterations = 0;
    int evaluations = 0;  ///< Auswertungen der Residuen (ohne die der Jacobi-Matrix)
    std::vector<std::size_t> atLimit;
    std::string end;
};

/// Wo die Suche beginnt: am Punkt `x` mit `lambda`, nach `iteration` schon gelaufenen Iterationen; `r` (wenn nicht leer)
/// sind die Residuen dort — dann wird x nicht neu ausgewertet (Wiederaufnahme).
struct LmStart
{
    LmStart() = default;
    LmStart(std::vector<double> x_, double lambda_ = 1e-3, int iteration_ = 0, std::vector<double> r_ = {})
        : x(std::move(x_)), lambda(lambda_), iteration(iteration_), r(std::move(r_))
    {
    }

    std::vector<double> x;
    double lambda = 1e-3;
    int iteration = 0;
    std::vector<double> r;
};

using LmResiduals = std::function<std::vector<double>(const std::vector<double>&)>;
using LmJacobi = std::function<Matrix(const std::vector<double>& x, const std::vector<double>& r)>;
using LmObserver = std::function<void(const LmIteration&)>;

std::vector<double> clampInto(const LmSpace& space, std::vector<double> x);

std::vector<std::size_t> atLimitIn(const LmSpace& space, const std::vector<double>& x);

/// Levenberg–Marquardt mit Grenzen (s. Dateikopf).
LmResult levenbergMarquardt(const LmResiduals& residuals, const LmJacobi& jacobi, const LmStart& start, const LmSpace& space,
                                     const LmSettings& settings = {}, const LmObserver& observer = {});

/// Viele Punkte auf einmal ausgewertet (die Toene eines Aufrufs teilen sich einen Pool).
using LmResidualsMany = std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)>;

/// Der Schritt der finiten Differenz je Parameter: `mass[j]`, nach unten gerichtet, wo der Schritt nach oben die Grenze
/// ueberschritte.
std::vector<double> differenceSteps(const LmSpace& space, const std::vector<double>& x, const std::vector<double>& mass);

/// Die Jacobi-Matrix je Gruppe: je Gruppe eine Auswertung mit allen ihren Parametern um h ausgelenkt; die Spalte eines
/// Parameters traegt nur seine Zeilen (`zeilen[j]`), sonst null. Alle Gruppen in einem Aufruf von `viele`.
Matrix jacobiPerGroup(const LmResidualsMany& many, const std::vector<double>& x, const std::vector<double>& r,
                             const std::vector<std::vector<std::size_t>>& groups, const std::vector<double>& h,
                             const std::vector<std::vector<std::size_t>>& rows);

/// Die Jacobi-Matrix einzeln: je Parameter eine Auswertung, alle Zeilen (zum Vergleich mit `jacobiJeGruppe`).
Matrix jacobiSingly(const LmResidualsMany& many, const std::vector<double>& x, const std::vector<double>& r, const std::vector<double>& h);

// ---- 7.5.12 (A2, A3): je Block ----------------------------------------------------------------------------------

/// Ein Block: die Parameter einer Taste (Indizes in x, in der Reihenfolge der Spalten seiner Jacobi-Matrix).
struct LmBlock
{
    std::vector<std::size_t> parameter;
};

/// Die Residuen der Bloecke `bloecke` an jedem der `punkte`, flach: Eintrag p · bloecke.size() + k gehoert zu
/// `punkte[p]` und `bloecke[k]`.
using LmResidualsBlocks =
    std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>& points, const std::vector<std::size_t>& blocks)>;

/// Was ein Block in einer Iteration getan hat.
struct LmBlockStep
{
    bool active = false;  ///< in dieser Iteration gerechnet
    double residualBefore = 0.0;
    double rest = 0.0;
    double lambdaBefore = 0.0;
    double lambda = 0.0;
    int attempts = 0;
    int discarded = 0;
    bool accepted = false;
    double stepShare = 0.0;
    std::vector<double> diagonal;         ///< von JᵀJ des Blocks, je Parameter des Blocks
    std::vector<std::size_t> withoutEffect;  ///< Parameter (Indizes in x) ohne Schritt nach A3
    std::string end;                      ///< leer, solange der Block weiterlaeuft
};

/// Was eine Iteration ueber alle Bloecke getan hat.
struct LmIterationBlocks
{
    int index = 0;
    std::vector<double> x;  ///< nach der Iteration
    std::vector<LmBlockStep> blocks;
    int evaluations = 0;  ///< Punkte × Bloecke dieser Iteration, mit denen der Jacobi-Matrix
};

/// Der Stand eines Blocks.
struct LmBlockStatus
{
    std::vector<double> r;
    double rest = 0.0;
    double lambda = 0.0;
    int iterations = 0;
    int evaluations = 0;  ///< wie `LmErgebnis::auswertungen`: Residuen dieses Blocks ohne die der Jacobi-Matrix
    std::string end;
    std::vector<double> diagonal;         ///< aus der letzten Iteration
    std::vector<std::size_t> withoutEffect;  ///< aus der letzten Iteration
};

struct LmResultBlocks
{
    std::vector<double> x;
    std::vector<LmBlockStatus> blocks;
    int iterations = 0;   ///< gemeinsame Iterationen (die Nummer der Dateien)
    int evaluations = 0;  ///< Punkte × Bloecke, mit denen der Jacobi-Matrix
    std::vector<std::size_t> atLimit;
};

/// Wo die Suche je Block beginnt (Wiederaufnahme): leere Listen heissen `lambdaStart`, 0 Iterationen, aktiv.
struct LmStartBlocks
{
    LmStartBlocks() = default;
    LmStartBlocks(std::vector<double> x_) : x(std::move(x_)) {}

    std::vector<double> x;
    int index = 0;  ///< gemeinsame Iterationen schon gelaufen
    std::vector<double> lambda;
    std::vector<int> iteration;
    std::vector<std::string> end;
};

using LmObserverBlocks = std::function<void(const LmIterationBlocks&)>;

/// Levenberg–Marquardt je Block (s. Dateikopf): `gruppen` sind die Gruppen der finiten Differenz (in jedem Block
/// hoechstens ein Parameter je Gruppe), `differenz` der Schritt je Parameter (`differenzSchritte`).
LmResultBlocks levenbergMarquardtJeBlock(const LmResidualsBlocks& residuals, const std::vector<LmBlock>& blocks,
                                                   const std::vector<std::vector<std::size_t>>& groups, const std::vector<double>& difference,
                                                   const LmStartBlocks& start, const LmSpace& space, const LmSettings& settings = {},
                                                   const LmObserverBlocks& observer = {});

}  // namespace lumi::messung
