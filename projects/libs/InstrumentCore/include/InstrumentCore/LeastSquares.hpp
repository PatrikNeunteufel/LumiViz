/**
 * @file LeastSquares.hpp
 * @brief InstrumentCore: small dense least-squares calculation — matrix, Gauss, Householder QR, least squares, NNLS
 *        (since 0.10.0, 34k-7d-4; before that in `InstrumentMeasure`: `Matrix` and `solve` in `LevenbergMarquardt`, `Qr`,
 *        `leastSquares` and `nnls` anonymous in the design of the round-trip filter — moved verbatim, identical bit for
 *        bit)
 *
 * The core `pluckedString` fits the weights of its damper above 5 kHz with `nnls` at runtime (GZ5-1 a: seven
 * wide modes, φ² ≥ 0); the design of the round-trip filter (`InstrumentMeasure/RoundTripDesign`) computes with the same
 * functions, `InstrumentMeasure` takes `Matrix` and `solve` into its namespace via `using`.
 *
 * Pure C++ without Qt, without Eigen — the systems are small (up to a few hundred unknowns).
 */
#pragma once

#include <cstddef>
#include <vector>

namespace lumi::core_models
{

/// A dense matrix, row by row.
struct Matrix
{
    std::size_t rows = 0;
    std::size_t columns = 0;
    std::vector<double> values;

    Matrix() = default;
    Matrix(std::size_t z, std::size_t s) : rows(z), columns(s), values(z * s, 0.0) {}
    double& operator()(std::size_t i, std::size_t j) { return values[i * columns + j]; }
    [[nodiscard]] double operator()(std::size_t i, std::size_t j) const { return values[i * columns + j]; }
    [[nodiscard]] bool operator==(const Matrix&) const = default;
};

/// Solves a·x = b (Gauss with column pivoting); a column without a pivot (singular) gets x = 0.
std::vector<double> solve(Matrix a, std::vector<double> b);

/// Householder QR of a matrix (rows ≥ columns): R in the upper triangle, Qᵀ applied to right-hand sides.
struct Qr
{
    std::size_t m = 0, n = 0;
    std::vector<double> a;     ///< row by row, after the factorization R in the upper triangle
    std::vector<double> beta;  ///< per reflection
    std::vector<std::vector<double>> v;

    explicit Qr(const Matrix& A);
    /// b ← Qᵀ b
    void qtTimes(std::vector<double>& b) const;
    [[nodiscard]] double r(std::size_t i, std::size_t j) const { return a[i * n + j]; }
    /// R x = c (upper triangle, n × n); a pivot of zero gives 0
    [[nodiscard]] std::vector<double> back(const std::vector<double>& c) const;
};

/// min ||A x − b|| (rows ≥ columns), via `Qr`.
std::vector<double> leastSquares(const Matrix& A, std::vector<double> b);

/// NNLS after Lawson & Hanson 1974 (ch. 23): min ||A x − b||, x ≥ 0; bound like scipy `nnls`
/// (10 · max(m, n) · ε). `ldpLength`: in the LDP of an LSI the length every column was normalized to — a
/// column then counts as done if the violation of its constraint (w_j · length / |r_n|) is below 10⁻⁹ (S220).
std::vector<double> nnls(const Matrix& A, const std::vector<double>& b, const std::vector<double>* ldpLength = nullptr);

}  // namespace lumi::core_models
