/**
 * @file EigenDecomposition.hpp
 * @brief InstrumentCore: eigenvalues and eigenvectors of small complex matrices (stage 31d-7, P6 a), reporting
 *        degenerate eigenvalues (IC lesson L11)
 *
 * Adopted from IC `rechnung/gemeinsam/EigenDecomposition.hpp` (`bb7e6d6`), the richer version of the LumiViz file
 * `include/loop/EigenDecomposition.hpp` (until S174); only namespace and this header changed (Instrumente_IC_Konzept.md
 * IK2-2 a, KN2 a; adoption journal).
 *
 * Difference from the LumiViz version: `smallestDistance` and `degenerate` report when two eigenvalues lie so close
 * that the refinement is skipped (distance below 10⁻⁸ of the size of the matrix) — then the eigenvectors of the pair are
 * arbitrary and derivatives with respect to the parameters are noisy (L11, key 84 in S163). The caller avoids this through
 * limits (e.g. δ ≥ 0.01 cent).
 *
 * For the modes of the hammer string per partial: at most two planes per string and three
 * strings, i.e. up to 6 × 6, general complex. Hessenberg form, QR with Wilkinson
 * shift to the Schur form, the eigenvectors from it, isolated ones refined by one step
 * of inverse iteration; the left ones as the inverse of the right ones. A matrix that is already
 * diagonal is taken unchanged (values = diagonal, vectors = identity).
 *
 * Checked against Eigen (`test_LoopKleinEigen`); in IC also against closed-form 2 × 2 cases and A·v = λv.
 * No Qt, no `windows.h` (IK1). The same call gives the same values.
 *
 * Plus `decomposeSymmetric` for real symmetric matrices of any size: cyclic Jacobi rotations until the
 * off-diagonal lies below 10⁻¹⁴ of the diagonal (10⁻²⁸ in the sum of squares), at most 100 rounds — slow,
 * but accurate and deterministic, up to about 300 rows. Adopted from IC `rechnung/gemeinsam/Beam.hpp`/`.cpp`
 * (`bb7e6d6`) verbatim (Instrumente_IC_Konzept.md ME2 a, journal J23); there it is used by the beam (classes 4, 10),
 * the membrane (class 5) and ESPRIT in the measurement (B6).
 */
#pragma once

#include <complex>
#include <cstddef>
#include <vector>

namespace lumi::core_models
{

/// The largest size a matrix may have.
/// Until S174 16 in LumiViz; 32 so that the air cavity with up to 15 pistons (2·(15 + 1) states) fits in.
inline constexpr int kSmallMatrixMax = 32;

/// A small square matrix, row by row.
struct SmallMatrix
{
    int n = 0;
    std::vector<std::complex<double>> values;

    SmallMatrix() = default;
    explicit SmallMatrix(int size) : n(size), values(static_cast<std::size_t>(size) * static_cast<std::size_t>(size)) {}

    [[nodiscard]] std::complex<double>& operator()(int row, int column)
    {
        return values[static_cast<std::size_t>(row) * static_cast<std::size_t>(n) + static_cast<std::size_t>(column)];
    }
    [[nodiscard]] const std::complex<double>& operator()(int row, int column) const
    {
        return values[static_cast<std::size_t>(row) * static_cast<std::size_t>(n) + static_cast<std::size_t>(column)];
    }
};

/// A = right · diag(values) · left.
struct EigenDecomposition
{
    std::vector<std::complex<double>> values;
    /// Column m: the eigenvector for `values[m]`, normalized to Euclidean length 1.
    SmallMatrix right;
    /// Row m: the left eigenvector, such that `left · right` is the identity (the inverse of `right`).
    SmallMatrix left;
    /// False if the QR iteration did not converge or `right` was not invertible (a
    /// defective matrix) — the values are then only approximate.
    bool complete = true;
    /// The smallest distance between two eigenvalues, relative to the size of the matrix (Frobenius norm); infinite for
    /// a diagonal or 1 × 1 matrix.
    double smallestDistance = 0.0;
    /// True if an eigenvalue lies so close to another that the refinement was skipped (L11).
    bool degenerate = false;
};

/// Below this distance (against the size of the matrix) two eigenvalues count as degenerate (as in the original:
/// there the refinement is skipped).
inline constexpr double kDegenerateDistance = 1e-8;

/// The eigendecomposition of `a` (1 … `kSmallMatrixMax`). An empty matrix gives an empty decomposition.
[[nodiscard]] EigenDecomposition decomposeSmall(const SmallMatrix& a);

/// The eigendecomposition of a real symmetric matrix (n × n, row by row): values ascending, column j of
/// `vectors` (row by row n × n) belongs to `values[j]`, normalized to Euclidean length 1.
struct SymmetricDecomposition
{
    std::vector<double> values;
    std::vector<double> vectors;
    bool complete = true;
};
[[nodiscard]] SymmetricDecomposition decomposeSymmetric(int n, std::vector<double> a);

}  // namespace lumi::core_models
