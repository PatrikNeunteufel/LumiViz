/**
 * @file EigenSolverSpectra.hpp
 * @brief The first implementation of the eigensolver: Spectra 1.2.0 (Lanczos with implicit
 *        restart, generalized, shift-invert) and Eigen 3.4.1 (`SimplicialLDLT`)
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S147/S148: BM5-1 a,
 *        EG1 a, EG2 a; stage 31c-4)
 *
 * **Factorization (EG2 a):** a custom operator for `SymGEigsShiftSolver` factorizes K − σM
 * with `SimplicialLDLT` (AMD ordering, the pattern analyzed once — K and M have the same one).
 * From D it counts the negative entries: that many eigenvalues lie below σ (Sylvester).
 *
 * **Window in partial windows (EG1 a):** from bottom to top, per step the piece [P, σ)
 * between the last shift P and the new σ. The counts at P and σ tell exactly how
 * many eigenvalues lie in it. Spectra fetches the nearest ones around σ; if some are still missing, it
 * runs once more with the shapes already found locked (deflation: the operator projects
 * them out with respect to M). This way both shapes of a double eigenvalue are found too — a
 * Lanczos with one start vector would see only one. A piece is delivered only when the
 * number is right; what has already been found above σ waits for the next piece.
 *
 * **Residual per mode (EG2 a):** ‖Kφ − λMφ‖ / ‖λMφ‖ above `residualLimit` is an error, not
 * a silent mode (`SimplicialLDLT` does not search for a pivot).
 *
 * **Refinement (RS1 a, S151):** the tolerance of Spectra applies to ν = 1/(λ − σ); a mode
 * far below σ carries a residual about σ/λ larger in the actual problem (with the stiff
 * MAESSTRO grand piano MP1 the shifts lie far apart). If the residual is above the limit,
 * the mode is refined by inverse iteration with a shift just below its eigenvalue, the other shapes of the
 * piece locked; only if that is not enough either, an error. A mode below the limit stays
 * as it is — a body without such modes computes bit for bit as before.
 *
 * No type of Eigen or Spectra passes through the interface (BM5-1 a).
 */
#pragma once

#include "InstrumentBody/EigenSolver.hpp"

#include <Eigen/SparseCholesky>
#include <Eigen/SparseCore>
#include <Spectra/MatOp/SparseSymMatProd.h>
#include <Spectra/SymGEigsShiftSolver.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace lumi::body
{

namespace spectra_detail
{

using Sparse = Eigen::SparseMatrix<double, Eigen::ColMajor, int>;

/// The upper triangle row by row is the lower one column by column.
inline Sparse asLowerTriangle(const SparseMatrix& a)
{
    std::vector<int> start(a.start.size());  // fits: `solve` checks beforehand that the entries fit into int
    for (std::size_t i = 0; i < start.size(); ++i) start[i] = static_cast<int>(a.start[i]);
    const Eigen::Map<const Sparse> map(a.n, a.n, static_cast<Eigen::Index>(a.values.size()), start.data(), a.columns.data(),
                                        a.values.data());
    return Sparse(map);
}

/// (K − σM)⁻¹ x for Spectra, with the count of the eigenvalues below σ and locked shapes.
class LdltShiftInvert
{
public:
    using Scalar = double;

    LdltShiftInvert(const Sparse& k, const Sparse& m) : m_k(k), m_m(m), m_a(k)
    {
        const auto start = std::chrono::steady_clock::now();
        m_ldlt.analyzePattern(m_a);
        m_seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    }

    [[nodiscard]] Eigen::Index rows() const { return m_a.rows(); }
    [[nodiscard]] Eigen::Index cols() const { return m_a.cols(); }

    /// Factorizes K − σM (the same shift a second time: nothing to do). Throws if a pivot
    /// is exactly 0 — σ then lies on an eigenvalue.
    void set_shift(double sigma)
    {
        if (m_valid && sigma == m_sigma) return;
        m_valid = false;
        const double* k = m_k.valuePtr();
        const double* m = m_m.valuePtr();
        double* a = m_a.valuePtr();
        for (Eigen::Index i = 0; i < m_a.nonZeros(); ++i) a[i] = k[i] - sigma * m[i];
        const auto start = std::chrono::steady_clock::now();
        m_ldlt.factorize(m_a);
        m_seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        ++m_factorizations;
        if (m_ldlt.info() != Eigen::Success) throw std::runtime_error("factorization failed at a shift");
        m_below = static_cast<int>((m_ldlt.vectorD().array() < 0.0).count());
        m_sigma = sigma;
        m_valid = true;
    }

    /// y = P (K − σM)⁻¹ x with P = I − Φ (MΦ)ᵀ: the locked shapes (M-orthonormal) drop out.
    void perform_op(const double* x, double* y) const
    {
        const Eigen::Map<const Eigen::VectorXd> in(x, rows());
        Eigen::Map<Eigen::VectorXd> out(y, rows());
        out = m_ldlt.solve(in);
        if (m_phi.cols() > 0) out -= m_phi * (m_mphi.transpose() * out);
    }

    /// Locks these shapes (columns, M-orthonormal; `mphi` = M · `phi`); empty = none.
    void lock(Eigen::MatrixXd phi, Eigen::MatrixXd mphi)
    {
        m_phi = std::move(phi);
        m_mphi = std::move(mphi);
    }

    /// Eigenvalues below the last shift.
    [[nodiscard]] int below() const { return m_below; }
    [[nodiscard]] int factorizations() const { return m_factorizations; }
    /// Seconds in factorizations, including the analysis of the pattern.
    [[nodiscard]] double seconds() const { return m_seconds; }

private:
    const Sparse& m_k;
    const Sparse& m_m;
    Sparse m_a;
    Eigen::SimplicialLDLT<Sparse, Eigen::Lower> m_ldlt;
    Eigen::MatrixXd m_phi, m_mphi;
    double m_sigma = 0.0;
    double m_seconds = 0.0;
    bool m_valid = false;
    int m_below = 0;
    int m_factorizations = 0;
};

/// A mode found but not yet delivered (shape M-normalized).
struct Found
{
    double lambda = 0.0;
    Eigen::VectorXd phi;
};

}  // namespace spectra_detail

class EigenSolverSpectra final : public EigenSolver
{
public:
    int modesPerStep = 40;    ///< this many new eigenvalues a shift should have below it (target)
    double residualLimit = 1e-6;   ///< largest allowed residual per mode
    double refineDistance = 1e-6;  ///< refinement (RS1 a): the shift at λ · (1 − this)
    int refineSteps = 10;      ///< at most this many steps of the inverse iteration per mode

    [[nodiscard]] std::string name() const override { return "Spectra 1.2.0 + Eigen SimplicialLDLT"; }

    [[nodiscard]] EigenResult solve(const EigenJob& a) const override
    {
        const auto start = std::chrono::steady_clock::now();
        EigenResult result;
        result.errorText = checkJob(a);
        if (result.errorText.empty() && (a.k->start != a.m->start || a.k->columns != a.m->columns))
            result.errorText = "stiffness and mass matrix need the same pattern";
        if (result.errorText.empty() && a.k->entries() > std::numeric_limits<int>::max())
            result.errorText = "too many entries for this solver";
        if (result.errorText.empty())
        {
            try
            {
                compute(a, result);
            }
            catch (const std::exception& e)
            {
                result.errorText = e.what();
            }
        }
        result.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        return result;
    }

private:
    void compute(const EigenJob& a, EigenResult& result) const
    {
        using namespace spectra_detail;
        using BOp = Spectra::SparseSymMatProd<double, Eigen::Lower, Eigen::ColMajor, int>;
        using Solver = Spectra::SymGEigsShiftSolver<LdltShiftInvert, BOp, Spectra::GEigsMode::ShiftInvert>;

        const Sparse k = asLowerTriangle(*a.k);
        const Sparse m = asLowerTriangle(*a.m);
        const int n = a.k->n;
        LdltShiftInvert op(k, m);
        BOp bop(m);

        // counts the eigenvalues below σ; if σ lies exactly on one, it is shifted slightly
        const auto count = [&](double& sigma) {
            for (int attempt = 0;; ++attempt)
            {
                try
                {
                    op.set_shift(sigma);
                    result.factorizations = op.factorizations(), result.decompositionSeconds = op.seconds();
                    return op.below();
                }
                catch (const std::runtime_error&)
                {
                    result.factorizations = op.factorizations(), result.decompositionSeconds = op.seconds();
                    if (attempt >= 3) throw;
                    sigma *= 1.0 + 1e-9;
                }
            }
        };

        double la = eigenvalueOf(a.fromHz), lb = eigenvalueOf(a.toHz);
        const int nuA = la > 0.0 ? count(la) : 0;  // K positive definite: nothing lies below 0
        const int nuB = count(lb);
        result.inWindow = nuB - nuA;
        if (result.inWindow < 0) throw std::runtime_error("the count below the window exceeds the count above it");
        if (result.inWindow == 0) return;
        if (result.inWindow >= n - 1) throw std::runtime_error("the window holds (nearly) every mode — use a direct solver");

        const int target = std::max(4, modesPerStep);
        double lP = la;   // the last shift: everything below it has been delivered
        int nuP = nuA;
        std::vector<Found> open;  // found above P, not yet delivered, ascending
        double density = result.inWindow / (a.toHz - a.fromHz);  // modes per Hz, roughly uniform for the plate
        int delivered = 0;
        Eigen::VectorXd mphi(n), kphi(n);

        for (int step = 0; delivered < result.inWindow; ++step)
        {
            if (step > 100000) throw std::runtime_error("too many steps");
            const double fP = frequencyOf(lP);
            const int p = static_cast<int>(open.size());

            // the shift: about `target` new eigenvalues between the open ones and σ
            double fS = std::min(a.toHz, fP + (p + target) / std::max(density, 1e-12));
            double sigma = fS >= a.toHz ? lb : eigenvalueOf(fS);
            int nu = 0, c = 0;
            for (int adjustment = 0;; ++adjustment)
            {
                nu = count(sigma);
                c = nu - nuP;
                if (c < 0) throw std::runtime_error("the count went down between two shifts");
                if (c <= p + 2 * target || adjustment >= 20) break;
                fS = fP + (fS - fP) * (p + target) / c;  // too many: move closer
                sigma = eigenvalueOf(fS);
            }
            if (c > p + 2 * target) throw std::runtime_error("could not place a shift");
            const bool last = sigma >= lb;

            // the modes in [P, σ): the open ones, plus runs around σ with locked shapes until the number is right
            std::vector<Found> found = std::move(open);
            open.clear();
            const auto inPiece = [&] {
                return static_cast<int>(std::count_if(found.begin(), found.end(),
                                                      [&](const Found& g) { return g.lambda >= lP && g.lambda < sigma; }));
            };
            int extra = std::max(4, (c + 1) / 2);
            for (int attempt = 0;; ++attempt)
            {
                const int present = inPiece();
                if (present == c) break;
                if (present > c) throw std::runtime_error("more modes between two shifts than counted");
                if (attempt >= 8) throw std::runtime_error("could not find every mode between two shifts");

                const int locked = static_cast<int>(found.size());
                Eigen::MatrixXd phi(n, locked), mphiG(n, locked);
                for (int j = 0; j < locked; ++j)
                {
                    phi.col(j) = found[static_cast<std::size_t>(j)].phi;
                    mphiG.col(j) = m.selfadjointView<Eigen::Lower>() * phi.col(j);
                }
                // the start vector fixed (the same on every compiler), without the locked shapes
                Eigen::VectorXd startVector(n);
                for (int i = 0; i < n; ++i)
                    startVector(i) = static_cast<double>((static_cast<std::uint64_t>(i) * 2654435761u + 12345u) % 1000003u) / 1000003.0 - 0.5;
                if (locked > 0) startVector -= phi * (mphiG.transpose() * startVector);
                op.lock(std::move(phi), std::move(mphiG));
                const int free = n - locked;
                const int nev = std::min(free - 1, c - present + extra);
                if (nev < 1) throw std::runtime_error("no room left for the missing modes");
                const int ncv = std::min(free, std::max(2 * nev + 1, nev + 20));
                Solver solver(op, bop, nev, ncv, sigma);
                solver.init(startVector.data());
                solver.compute(Spectra::SortRule::LargestMagn, 1000, a.tolerance, Spectra::SortRule::SmallestAlge);
                result.factorizations = op.factorizations(), result.decompositionSeconds = op.seconds();
                const Eigen::VectorXd values = solver.eigenvalues();  // only the converged ones
                const Eigen::MatrixXd shapes = solver.eigenvectors();
                int newInPiece = 0;
                for (Eigen::Index i = 0; i < values.size(); ++i)
                {
                    // locked directions would come with ν ≈ 0, i.e. λ far away — only [P, b) counts
                    if (!(values(i) >= lP && values(i) < lb)) continue;
                    Found g;
                    g.lambda = values(i);
                    g.phi = shapes.col(i);
                    mphi = m.selfadjointView<Eigen::Lower>() * g.phi;
                    g.phi /= std::sqrt(g.phi.dot(mphi));
                    if (g.lambda < sigma) ++newInPiece;
                    found.push_back(std::move(g));
                }
                if (newInPiece == 0) extra *= 2;
            }
            op.lock({}, {});
            std::sort(found.begin(), found.end(), [](const Found& x, const Found& y) { return x.lambda < y.lambda; });

            const auto residualOf = [&](const Found& g) {
                mphi = m.selfadjointView<Eigen::Lower>() * g.phi;
                kphi = k.selfadjointView<Eigen::Lower>() * g.phi;
                return (kphi - g.lambda * mphi).norm() / (std::abs(g.lambda) * mphi.norm());
            };
            // RS1 a: inverse iteration with the shift just below λ, the other shapes of the piece locked
            const auto refine = [&](std::size_t i) {
                const int other = static_cast<int>(found.size()) - 1;
                Eigen::MatrixXd phi(n, other), mphiG(n, other);
                for (int j = 0, s = 0; j <= other; ++j)
                {
                    if (static_cast<std::size_t>(j) == i) continue;
                    phi.col(s) = found[static_cast<std::size_t>(j)].phi;
                    mphiG.col(s) = m.selfadjointView<Eigen::Lower>() * phi.col(s);
                    ++s;
                }
                op.lock(std::move(phi), std::move(mphiG));
                Found& g = found[i];
                double shift = g.lambda * (1.0 - refineDistance);
                count(shift);
                double rest = residualOf(g);
                Eigen::VectorXd y(n);
                for (int step = 0; step < refineSteps && !(rest <= residualLimit); ++step)
                {
                    const Eigen::VectorXd in = m.selfadjointView<Eigen::Lower>() * g.phi;
                    op.perform_op(in.data(), y.data());
                    mphi = m.selfadjointView<Eigen::Lower>() * y;
                    g.phi = y / std::sqrt(y.dot(mphi));
                    g.lambda = g.phi.dot(k.selfadjointView<Eigen::Lower>() * g.phi);
                    rest = residualOf(g);
                }
                op.lock({}, {});
                result.factorizations = op.factorizations(), result.decompositionSeconds = op.seconds();
                if (!(g.lambda >= lP && g.lambda < sigma))
                    throw std::runtime_error("a sharpened mode at " + std::to_string(frequencyOf(g.lambda)) + " Hz left its piece");
                ++result.refinedCount;  // if it still does not meet the limit, the delivery reports that
            };

            // first refine what lies above the limit in the piece (the shapes of all still locked), then reorder
            bool refined = false;
            for (std::size_t i = 0; i < found.size(); ++i)
            {
                if (found[i].lambda >= sigma || residualOf(found[i]) <= residualLimit) continue;
                refine(i);
                refined = true;
            }
            if (refined)
                std::sort(found.begin(), found.end(), [](const Found& x, const Found& y) { return x.lambda < y.lambda; });

            // deliver: [P, σ), ascending; the rest waits
            for (auto& g : found)
            {
                if (g.lambda >= sigma)
                {
                    if (!last) open.push_back(std::move(g));
                    continue;
                }
                const double rest = residualOf(g);
                result.largestResidual = std::max(result.largestResidual, rest);
                if (!(rest <= residualLimit))
                {
                    char text[160];
                    std::snprintf(text, sizeof text, "the residual of a mode at %.6f Hz is %.3e, above the limit %.1e", frequencyOf(g.lambda),
                                  rest, residualLimit);
                    throw std::runtime_error(text);
                }
                result.frequenciesHz.push_back(frequencyOf(g.lambda));
                if (a.perMode)
                {
                    Mode mode;
                    mode.frequencyHz = result.frequenciesHz.back();
                    mode.shape.assign(g.phi.data(), g.phi.data() + n);
                    a.perMode(mode);
                }
            }
            delivered += c;

            const double fSigma = frequencyOf(sigma);
            if (fSigma > fP) density = std::max(1e-12, c / (fSigma - fP));
            lP = sigma;
            nuP = nu;
            if (a.keepGoing && !a.keepGoing(static_cast<double>(delivered) / result.inWindow)) throw std::runtime_error("cancelled");
            if (last && delivered != result.inWindow) throw std::runtime_error("the modes do not add up to the count of the window");
        }
    }
};

}  // namespace lumi::body
