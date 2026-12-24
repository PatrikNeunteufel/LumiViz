/**
 * @file Eigenloeser.hpp
 * @brief Die Schnittstelle des Eigenloesers: K φ = λ M φ in einem Frequenzfenster
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S147/S148: BM5-1 a,
 *        EG1 a; Stufe 31c-4)
 *
 * Hinein K und M als `DuenneMatrix` (symmetrisch, M positiv definit), ein Fenster in Hz;
 * heraus jede Mode im Fenster, aufsteigend, an einen Empfaenger (EG1 a) — der Loeser
 * teilt das Fenster selbst und weiss nicht, was mit einer Form geschieht. Jede Umsetzung
 * zaehlt die Eigenwerte im Fenster nach dem Traegheitssatz von Sylvester (`imFenster`),
 * damit die Vollstaendigkeit auch dort pruefbar ist, wo es keine geschlossene Loesung gibt.
 *
 * Kein Typ einer fremden Bibliothek geht ueber diese Schnittstelle (BM5-1 a); die
 * Umsetzungen stehen in eigenen Dateien (`EigenloeserSpectra.hpp`).
 */
#pragma once

#include "InstrumentBody/SparseMatrix.hpp"

#include <cmath>
#include <functional>
#include <numbers>
#include <string>
#include <vector>

namespace lumi::body
{

/// Eine Mode: die Frequenz und die Form, bezueglich M normiert (φᵀMφ = 1), nummeriert wie
/// K und M (bei der Platte nach `PlattenSystem::frei`). Das Vorzeichen der Form ist frei.
struct Mode
{
    double frequencyHz = 0.0;
    std::vector<double> form;
};

/// Was der Loeser rechnen soll.
struct EigenJob
{
    const SparseMatrix* k = nullptr;
    const SparseMatrix* m = nullptr;
    double fromHz = 0.0;   ///< das Fenster [vonHz, bisHz); 0 = von unten (dann K positiv definit)
    double toHz = 0.0;
    double tolerance = 1e-9;                      ///< relativ, auf den Eigenwert
    std::function<void(const Mode&)> jeMode;      ///< aufsteigend; leer = nur Frequenzen
    std::function<bool(double share)> keepGoing;    ///< Fortschritt 0 … 1; false = abbrechen; leer = weiter
};

/// Was herauskommt.
struct EigenResult
{
    std::vector<double> frequenciesHz;  ///< aufsteigend, alle im Fenster
    int inWindow = -1;                ///< Zahl der Eigenwerte im Fenster, gezaehlt nach Sylvester
    int factorizations = 0;          ///< fuer den Vergleich alt gegen neu
    double largestResidual = 0.0;        ///< max ‖Kφ − λMφ‖ / ‖λMφ‖ ueber die gelieferten Moden
    int refinedCount = 0;            ///< Moden, die erst nachgeschaerft die Grenze des Rests einhielten (RS1 a)
    double seconds = 0.0;
    double decompositionSeconds = 0.0;    ///< davon in Zerlegungen (soweit die Umsetzung zerlegt)
    std::string errorText;                ///< leer = in Ordnung
};

/// Die Schnittstelle (EG1 a). Eine Umsetzung ist zustandslos: zwei Aufrufe mit demselben
/// Auftrag geben dieselben Frequenzen.
class EigenSolver
{
public:
    virtual ~EigenSolver() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual EigenResult solve(const EigenJob& job) const = 0;
};

/// λ = ω² zu einer Frequenz, und zurueck.
[[nodiscard]] inline double eigenvalueOf(double frequencyHz)
{
    const double w = 2.0 * std::numbers::pi * frequencyHz;
    return w * w;
}

[[nodiscard]] inline double frequencyOf(double eigenvalue)
{
    return std::sqrt(eigenvalue > 0.0 ? eigenvalue : 0.0) / (2.0 * std::numbers::pi);
}

/// Was ein Auftrag mindestens braucht; leer = in Ordnung.
[[nodiscard]] inline std::string checkJob(const EigenJob& a)
{
    if (!a.k || !a.m) return "stiffness and mass matrix are needed";
    if (a.k->n <= 0 || a.k->n != a.m->n) return "stiffness and mass matrix need the same, positive size";
    if (!(a.toHz > a.fromHz) || a.fromHz < 0.0) return "the window needs 0 <= from < to";
    if (!(a.tolerance > 0.0)) return "the tolerance must be positive";
    return {};
}

}  // namespace lumi::koerper
