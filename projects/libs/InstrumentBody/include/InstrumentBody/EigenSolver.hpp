/**
 * @file EigenSolver.hpp
 * @brief The interface of the eigensolver: K φ = λ M φ in a frequency window
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S147/S148: BM5-1 a,
 *        EG1 a; stage 31c-4)
 *
 * In go K and M as `SparseMatrix` (symmetric, M positive definite), a window in Hz;
 * out comes every mode in the window, ascending, to a receiver (EG1 a) — the solver
 * divides the window itself and does not know what happens to a shape. Every implementation
 * counts the eigenvalues in the window by Sylvester's law of inertia (`inWindow`),
 * so that completeness can also be checked where there is no closed-form solution.
 *
 * No type of a third-party library passes through this interface (BM5-1 a); the
 * implementations are in their own files (`EigenSolverSpectra.hpp`).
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

/// A mode: the frequency and the shape, normalized with respect to M (φᵀMφ = 1), numbered like
/// K and M (for the plate by `PlateSystem::free`). The sign of the shape is arbitrary.
struct Mode
{
    double frequencyHz = 0.0;
    std::vector<double> shape;
};

/// What the solver is to compute.
struct EigenJob
{
    const SparseMatrix* k = nullptr;
    const SparseMatrix* m = nullptr;
    double fromHz = 0.0;   ///< the window [fromHz, toHz); 0 = from the bottom (then K positive definite)
    double toHz = 0.0;
    double tolerance = 1e-9;                      ///< relative, on the eigenvalue
    std::function<void(const Mode&)> perMode;      ///< ascending; empty = frequencies only
    std::function<bool(double share)> keepGoing;    ///< progress 0 … 1; false = cancel; empty = continue
};

/// What comes out.
struct EigenResult
{
    std::vector<double> frequenciesHz;  ///< ascending, all in the window
    int inWindow = -1;                ///< number of eigenvalues in the window, counted by Sylvester
    int factorizations = 0;          ///< for comparing old against new
    double largestResidual = 0.0;        ///< max ‖Kφ − λMφ‖ / ‖λMφ‖ over the delivered modes
    int refinedCount = 0;            ///< modes that met the residual limit only after refinement (RS1 a)
    double seconds = 0.0;
    double decompositionSeconds = 0.0;    ///< of that, in factorizations (as far as the implementation factorizes)
    std::string errorText;                ///< empty = in order
};

/// The interface (EG1 a). An implementation is stateless: two calls with the same
/// job give the same frequencies.
class EigenSolver
{
public:
    virtual ~EigenSolver() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual EigenResult solve(const EigenJob& job) const = 0;
};

/// λ = ω² for a frequency, and back.
[[nodiscard]] inline double eigenvalueOf(double frequencyHz)
{
    const double w = 2.0 * std::numbers::pi * frequencyHz;
    return w * w;
}

[[nodiscard]] inline double frequencyOf(double eigenvalue)
{
    return std::sqrt(eigenvalue > 0.0 ? eigenvalue : 0.0) / (2.0 * std::numbers::pi);
}

/// What a job needs at least; empty = in order.
[[nodiscard]] inline std::string checkJob(const EigenJob& a)
{
    if (!a.k || !a.m) return "stiffness and mass matrix are needed";
    if (a.k->n <= 0 || a.k->n != a.m->n) return "stiffness and mass matrix need the same, positive size";
    if (!(a.toHz > a.fromHz) || a.fromHz < 0.0) return "the window needs 0 <= from < to";
    if (!(a.tolerance > 0.0)) return "the tolerance must be positive";
    return {};
}

}  // namespace lumi::body
