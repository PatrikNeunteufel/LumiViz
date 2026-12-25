/**
 ****************************************************************************************
 * @file   LevenbergMarquardt.hpp
 * @brief  7.5.10 (SM4 b): Levenberg–Marquardt with limits for setting the hammer string at the control points
 *         (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S156/S157: ZF6 a, SP2 a)
 *
 * @details
 * Pure C++ without Qt and without Eigen — the normal equations are small (around 200 parameters). In each iteration the
 * Jacobian J is formed once at the point x; the step solves (JᵀJ + λ·diag(JᵀJ))·δ = −Jᵀr (Marquardt scaling,
 * Gauss with column pivoting). A step with a smaller residual Σr² is taken and λ divided by `lambdaFactor`, a
 * worse one is discarded and λ multiplied by it (up to `maxAttempts` attempts per iteration). The limits
 * act by clipping after the step. It ends when every step is below `LmSpace::end` — since ME4 a (S177, like
 * IC `fitting`) this last small step is evaluated as well and taken if it lowers the residual (job 7.5.10:
 * 1 % of the quantity — log 0.01, linear 1 % of the range) — when no attempt lowers the residual, or after
 * `maxIterations`. The Jacobian per group (`jacobiPerGroup`) displaces all parameters of a group at the same
 * time — valid if each parameter of the group only affects its own rows (Claude's reading S161: a
 * control point only affects the tone of its key).
 *
 * 7.5.12 (V2 a, A2 and A3): `levenbergMarquardtJeBlock` runs the same search per block (per key) with its own λ,
 * its own acceptance and its own end; the blocks are disjoint and have their own residuals. All active blocks are
 * evaluated together: the callback `LmResidualsBlocks(points, blocks)` returns a flat list, entry
 * `p · blocks.size() + k` holds the residuals of block `blocks[k]` at point `points[p]`. The Jacobian comes
 * from one evaluation per group (all parameters of the group displaced in all active blocks), the trial steps
 * of all blocks still undecided lie in one common point. A finished block is no longer
 * evaluated. A3: a parameter whose effect √diag(JᵀJ) · range at the current point is below `minEffect`
 * tolerances gets no step (`lmStep` with a mask) — this is decided anew in each iteration.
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

/// A dense matrix, row-major; and a·x = b by Gauss with column pivoting (a column without a pivot gets x = 0) —
/// since 0.8.0 in `InstrumentCore/LeastSquares` (Core 0.10.0; the `pluckedString` core uses it at runtime, 34k-7d-4).
using core_models::Matrix;
using core_models::solve;

double sumOfSquares(const std::vector<double>& r);

/// The diagonal of JᵀJ — per parameter, how strongly the residuals respond to it.
std::vector<double> diagonalJtJ(const Matrix& j);

/// The step δ from (JᵀJ + λ·diag(JᵀJ))·δ = −Jᵀr; for the damping, a diagonal entry of zero is raised to one trillionth
/// of the largest (otherwise the matrix would stay singular with a parameter that has no effect).
std::vector<double> lmStep(const Matrix& j, const std::vector<double>& r, double lambda);

/// The step only for the parameters with `free[p]` (A3): the others drop out of the system of equations (column
/// removed) and get 0. If all are free, bit-identical to `lmStep(j, r, lambda)`.
std::vector<double> lmStep(const Matrix& j, const std::vector<double>& r, double lambda, const std::vector<bool>& free);

/// Limits and end per parameter (in the coordinate of the search).
struct LmSpace
{
    std::vector<double> bottom;
    std::vector<double> top;
    /// A step below this counts as small; if all are small, the search ends.
    std::vector<double> end;
};

struct LmSettings
{
    double lambdaStart = 1e-3;
    double lambdaFactor = 10.0;
    int maxIterations = 20;
    int maxAttempts = 10;
    /// A3 (only `levenbergMarquardtJeBlock`): a parameter with less effect √diag(JᵀJ) · range (in tolerances)
    /// gets no step (SP3 a, Claude's reading S162; value from 7.5.10 `kUnresolved`).
    double minEffect = 0.1;
};

/// What an iteration has done (for report and files).
struct LmIteration
{
    int index = 0;
    std::vector<double> x;    ///< after the iteration
    std::vector<double> r;
    double rest = 0.0;
    double residualBefore = 0.0;
    double lambdaBefore = 0.0;
    double lambda = 0.0;      ///< after the iteration
    int attempts = 0;         ///< evaluated steps
    int discarded = 0;
    bool accepted = false;
    double stepShare = 0.0;  ///< largest |step| / end over the parameters (< 1: small)
    std::vector<double> diagonal;  ///< of JᵀJ at the point before the step
    std::vector<std::size_t> atLimit;
    int residualEvaluations = 0;
    std::string end;  ///< empty as long as the search goes on
};

struct LmResult
{
    std::vector<double> x;
    std::vector<double> r;
    double rest = 0.0;
    double lambda = 0.0;
    int iterations = 0;
    int evaluations = 0;  ///< evaluations of the residuals (without those of the Jacobian)
    std::vector<std::size_t> atLimit;
    std::string end;
};

/// Where the search starts: at the point `x` with `lambda`, after `iteration` iterations already done; `r` (if not empty)
/// holds the residuals there — x is then not evaluated again (resume).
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

/// Levenberg–Marquardt with limits (see file header).
LmResult levenbergMarquardt(const LmResiduals& residuals, const LmJacobi& jacobi, const LmStart& start, const LmSpace& space,
                                     const LmSettings& settings = {}, const LmObserver& observer = {});

/// Many points evaluated at once (the tones of one call share a pool).
using LmResidualsMany = std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>&)>;

/// The finite-difference step per parameter: `mass[j]`, directed downwards where the upward step would exceed
/// the limit.
std::vector<double> differenceSteps(const LmSpace& space, const std::vector<double>& x, const std::vector<double>& mass);

/// The Jacobian per group: one evaluation per group with all its parameters displaced by h; the column of a
/// parameter only carries its own rows (`rows[j]`), otherwise zero. All groups in one call of `many`.
Matrix jacobiPerGroup(const LmResidualsMany& many, const std::vector<double>& x, const std::vector<double>& r,
                             const std::vector<std::vector<std::size_t>>& groups, const std::vector<double>& h,
                             const std::vector<std::vector<std::size_t>>& rows);

/// The Jacobian one by one: one evaluation per parameter, all rows (for comparison with `jacobiPerGroup`).
Matrix jacobiSingly(const LmResidualsMany& many, const std::vector<double>& x, const std::vector<double>& r, const std::vector<double>& h);

// ---- 7.5.12 (A2, A3): per block ----------------------------------------------------------------------------------

/// A block: the parameters of one key (indices into x, in the order of the columns of its Jacobian).
struct LmBlock
{
    std::vector<std::size_t> parameter;
};

/// The residuals of the blocks `blocks` at each of the `points`, flat: entry p · blocks.size() + k belongs to
/// `points[p]` and `blocks[k]`.
using LmResidualsBlocks =
    std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>& points, const std::vector<std::size_t>& blocks)>;

/// What a block has done in one iteration.
struct LmBlockStep
{
    bool active = false;  ///< computed in this iteration
    double residualBefore = 0.0;
    double rest = 0.0;
    double lambdaBefore = 0.0;
    double lambda = 0.0;
    int attempts = 0;
    int discarded = 0;
    bool accepted = false;
    double stepShare = 0.0;
    std::vector<double> diagonal;         ///< of the block's JᵀJ, per parameter of the block
    std::vector<std::size_t> withoutEffect;  ///< parameters (indices into x) without a step by A3
    std::string end;                      ///< empty as long as the block goes on
};

/// What an iteration has done over all blocks.
struct LmIterationBlocks
{
    int index = 0;
    std::vector<double> x;  ///< after the iteration
    std::vector<LmBlockStep> blocks;
    int evaluations = 0;  ///< points × blocks of this iteration, including those of the Jacobian
};

/// The state of a block.
struct LmBlockStatus
{
    std::vector<double> r;
    double rest = 0.0;
    double lambda = 0.0;
    int iterations = 0;
    int evaluations = 0;  ///< like `LmResult::evaluations`: residuals of this block without those of the Jacobian
    std::string end;
    std::vector<double> diagonal;         ///< from the last iteration
    std::vector<std::size_t> withoutEffect;  ///< from the last iteration
};

struct LmResultBlocks
{
    std::vector<double> x;
    std::vector<LmBlockStatus> blocks;
    int iterations = 0;   ///< common iterations (the number of the files)
    int evaluations = 0;  ///< points × blocks, including those of the Jacobian
    std::vector<std::size_t> atLimit;
};

/// Where the search per block starts (resume): empty lists mean `lambdaStart`, 0 iterations, active.
struct LmStartBlocks
{
    LmStartBlocks() = default;
    LmStartBlocks(std::vector<double> x_) : x(std::move(x_)) {}

    std::vector<double> x;
    int index = 0;  ///< common iterations already done
    std::vector<double> lambda;
    std::vector<int> iteration;
    std::vector<std::string> end;
};

using LmObserverBlocks = std::function<void(const LmIterationBlocks&)>;

/// Levenberg–Marquardt per block (see file header): `groups` are the groups of the finite difference (in each block
/// at most one parameter per group), `difference` the step per parameter (`differenceSteps`).
LmResultBlocks levenbergMarquardtPerBlock(const LmResidualsBlocks& residuals, const std::vector<LmBlock>& blocks,
                                                   const std::vector<std::vector<std::size_t>>& groups, const std::vector<double>& difference,
                                                   const LmStartBlocks& start, const LmSpace& space, const LmSettings& settings = {},
                                                   const LmObserverBlocks& observer = {});

}  // namespace lumi::measure
