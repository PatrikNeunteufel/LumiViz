/**
 ****************************************************************************************
 * @file   test_LoopSmallEigen.cpp
 * @brief  Loop, stage 31d-7: the small complex eigensolver (`core::decomposeSmall`, InstrumentCore) against
 *         Eigen and against the modes of the course (docs/audio/Spielweisen_Konzept.md §4.1,
 *         decisions Patrik S153: P6 a, P8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without a Qt application, without files. Eigen is linked only here, not to the app.
 *
 * - A diagonal matrix stays bit for bit as it is.
 * - Random matrices 1 … 8: eigenvalues like Eigen, residual, left · right = identity.
 * - The course in one plane: the same eigenvalues and shares as `courseModes`.
 * - Two planes without detuning (coinciding eigenvalues) and closely detuned: the
 *   transfer c·(z − A)⁻¹·b from the modes, the projectors of the isolated eigenvalues like Eigen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/EigenDecomposition.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"

#include <Eigen/Dense>

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <random>
#include <vector>

using namespace lumi::core_models::hammer;
using lumi::core_models::EigenDecomposition;
using lumi::core_models::SmallMatrix;
using lumi::core_models::decomposeSmall;

namespace
{

using Complex = std::complex<double>;

double normF(const SmallMatrix& a)
{
    double sum = 0.0;
    for (const Complex& w : a.values) sum += std::norm(w);
    return std::sqrt(sum);
}

Eigen::MatrixXcd asEigen(const SmallMatrix& a)
{
    Eigen::MatrixXcd m(a.n, a.n);
    for (int z = 0; z < a.n; ++z)
        for (int s = 0; s < a.n; ++s) m(z, s) = a(z, s);
    return m;
}

/// Largest magnitude of A·v − λ·v over all eigenpairs.
double residual(const SmallMatrix& a, const EigenDecomposition& z)
{
    double largest = 0.0;
    for (int m = 0; m < a.n; ++m)
        for (int r = 0; r < a.n; ++r)
        {
            Complex sum(0.0, 0.0);
            for (int s = 0; s < a.n; ++s) sum += a(r, s) * z.right(s, m);
            largest = std::max(largest, std::abs(sum - z.values[static_cast<std::size_t>(m)] * z.right(r, m)));
        }
    return largest;
}

/// Largest deviation of left · right from the identity.
double againstIdentity(const EigenDecomposition& z)
{
    const int n = z.right.n;
    double largest = 0.0;
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < n; ++j)
        {
            Complex sum(0.0, 0.0);
            for (int k = 0; k < n; ++k) sum += z.left(i, k) * z.right(k, j);
            largest = std::max(largest, std::abs(sum - (i == j ? Complex(1.0, 0.0) : Complex(0.0, 0.0))));
        }
    return largest;
}

/// The eigenvalues like Eigen: each of our own assigned to the nearest still free one of Eigen (sorting
/// is no good — with equal imaginary parts the noise swaps the order).
double againstEigenvalues(const SmallMatrix& a, const EigenDecomposition& z)
{
    Eigen::ComplexEigenSolver<Eigen::MatrixXcd> solver(asEigen(a));
    REQUIRE(solver.info() == Eigen::Success);
    std::vector<Complex> reference(solver.eigenvalues().data(), solver.eigenvalues().data() + a.n);
    std::vector<bool> free(reference.size(), true);
    double largest = 0.0;
    for (const Complex& own : z.values)
    {
        std::size_t best = reference.size();
        for (std::size_t i = 0; i < reference.size(); ++i)
            if (free[i] && (best == reference.size() || std::abs(reference[i] - own) < std::abs(reference[best] - own))) best = i;
        REQUIRE(best < reference.size());
        free[best] = false;
        largest = std::max(largest, std::abs(reference[best] - own));
    }
    return largest;
}

/// c·(z − A)⁻¹·b from the modes: Σ (c·v_m)(w_m·b) / (z − λ_m).
Complex transferModal(const EigenDecomposition& decomposition, const std::vector<Complex>& c, const std::vector<Complex>& b, Complex z)
{
    const int n = decomposition.right.n;
    Complex sum(0.0, 0.0);
    for (int m = 0; m < n; ++m)
    {
        Complex out(0.0, 0.0);
        Complex in(0.0, 0.0);
        for (int i = 0; i < n; ++i)
        {
            out += c[static_cast<std::size_t>(i)] * decomposition.right(i, m);
            in += decomposition.left(m, i) * b[static_cast<std::size_t>(i)];
        }
        sum += out * in / (z - decomposition.values[static_cast<std::size_t>(m)]);
    }
    return sum;
}

/// The same solved directly (Eigen).
Complex transferDirect(const SmallMatrix& a, const std::vector<Complex>& c, const std::vector<Complex>& b, Complex z)
{
    const Eigen::MatrixXcd m = Eigen::MatrixXcd::Identity(a.n, a.n) * z - asEigen(a);
    Eigen::VectorXcd bv(a.n);
    Eigen::VectorXcd cv(a.n);
    for (int i = 0; i < a.n; ++i)
    {
        bv(i) = b[static_cast<std::size_t>(i)];
        cv(i) = c[static_cast<std::size_t>(i)];
    }
    const Eigen::VectorXcd x = m.fullPivLu().solve(bv);
    return cv.transpose() * x;
}

/// The matrix of one partial with N strings in two planes (P2 a): string j, plane a = 0, 1 at
/// position 2j + a; the first principal direction rotated by γ against the vertical; the bridge takes
/// σ_V vertically and σ_H horizontally on the sum.
SmallMatrix twoPlanes(const std::vector<double>& omega, double delta, double gamma, double sigmaString, double sigmaV,
                        double sigmaH)
{
    const int n = static_cast<int>(omega.size());
    SmallMatrix a(2 * n);
    std::vector<double> vertical(static_cast<std::size_t>(2 * n));
    std::vector<double> horizontal(static_cast<std::size_t>(2 * n));
    for (int j = 0; j < n; ++j)
    {
        a(2 * j, 2 * j) = Complex(-sigmaString, omega[static_cast<std::size_t>(j)]);
        a(2 * j + 1, 2 * j + 1) = Complex(-sigmaString, omega[static_cast<std::size_t>(j)] * (1.0 + delta));
        vertical[static_cast<std::size_t>(2 * j)] = std::cos(gamma);
        vertical[static_cast<std::size_t>(2 * j + 1)] = -std::sin(gamma);
        horizontal[static_cast<std::size_t>(2 * j)] = std::sin(gamma);
        horizontal[static_cast<std::size_t>(2 * j + 1)] = std::cos(gamma);
    }
    for (int z = 0; z < 2 * n; ++z)
        for (int s = 0; s < 2 * n; ++s)
            a(z, s) -= sigmaV * vertical[static_cast<std::size_t>(z)] * vertical[static_cast<std::size_t>(s)] +
                       sigmaH * horizontal[static_cast<std::size_t>(z)] * horizontal[static_cast<std::size_t>(s)];
    return a;
}

/// The vertical share per position (excitation and pickup at the bridge).
std::vector<Complex> vertical(int strings, double gamma)
{
    std::vector<Complex> v;
    for (int j = 0; j < strings; ++j)
    {
        v.emplace_back(std::cos(gamma), 0.0);
        v.emplace_back(-std::sin(gamma), 0.0);
    }
    return v;
}

}  // namespace

TEST_CASE("Loop SmallEigen 31d-7 a diagonal matrix stays as it is")
{
    SmallMatrix a(3);
    a(0, 0) = Complex(-0.25, 1643.7);
    a(1, 1) = Complex(-0.5, 1644.1);
    a(2, 2) = Complex(-1.0 / 3.0, 1642.9);
    const EigenDecomposition z = decomposeSmall(a);
    REQUIRE(z.values.size() == 3);
    CHECK(z.complete);
    for (int i = 0; i < 3; ++i)
    {
        CHECK(z.values[static_cast<std::size_t>(i)] == a(i, i));  // Bit for bit
        for (int j = 0; j < 3; ++j)
        {
            CHECK(z.right(i, j) == Complex(i == j ? 1.0 : 0.0, 0.0));
            CHECK(z.left(i, j) == Complex(i == j ? 1.0 : 0.0, 0.0));
        }
    }
    CHECK(decomposeSmall(SmallMatrix{}).values.empty());
}

TEST_CASE("Loop SmallEigen 31d-7 random matrices as Eigen")
{
    std::mt19937_64 random(20261025);
    std::uniform_real_distribution<double> same(-1.0, 1.0);
    for (int n = 1; n <= 8; ++n)
        for (int round = 0; round < 20; ++round)
        {
            CAPTURE(n);
            CAPTURE(round);
            SmallMatrix a(n);
            for (Complex& w : a.values) w = Complex(same(random), same(random));
            const EigenDecomposition z = decomposeSmall(a);
            REQUIRE(z.values.size() == static_cast<std::size_t>(n));
            CHECK(z.complete);
            const double size = normF(a);
            CHECK(againstEigenvalues(a, z) < 1e-12 * size);
            CHECK(residual(a, z) < 1e-12 * size);
            CHECK(againstIdentity(z) < 1e-10);
        }
}

TEST_CASE("Loop SmallEigen 31d-7 the course in one plane as courseModes")
{
    const double omega = 2.0 * std::numbers::pi * 261.6;
    const double sigmaString = 0.25;
    const double sigmaBridge = 0.17;
    for (const int n : {2, 3})
        for (const double cent : {0.5, 2.0, 6.0})
        {
            CAPTURE(n);
            CAPTURE(cent);
            std::vector<double> omegas;
            for (int j = 0; j < n; ++j) omegas.push_back(omega * std::exp2((j - (n - 1) / 2.0) * cent / ((n - 1) * 1200.0)));
            SmallMatrix a(n);
            for (int z = 0; z < n; ++z)
                for (int s = 0; s < n; ++s)
                    a(z, s) = Complex(z == s ? -sigmaString : 0.0, z == s ? omegas[static_cast<std::size_t>(z)] : 0.0) - sigmaBridge;
            const EigenDecomposition z = decomposeSmall(a);
            REQUIRE(z.complete);
            const auto modes = courseModes(omegas, sigmaString, sigmaBridge);
            REQUIRE(modes.size() == static_cast<std::size_t>(n));
            const double size = normF(a);
            // per mode of the course the nearest one of the decomposition: the same eigenvalue and share (1·v)(w·1)/N
            for (const CourseMode& m : modes)
            {
                int best = 0;
                for (int k = 1; k < n; ++k)
                    if (std::abs(z.values[static_cast<std::size_t>(k)] - m.lambda) <
                        std::abs(z.values[static_cast<std::size_t>(best)] - m.lambda))
                        best = k;
                CHECK(std::abs(z.values[static_cast<std::size_t>(best)] - m.lambda) < 1e-12 * size);
                Complex out(0.0, 0.0);
                Complex in(0.0, 0.0);
                for (int i = 0; i < n; ++i)
                {
                    out += z.right(i, best);
                    in += z.left(best, i);
                }
                CHECK(std::abs(out * in / static_cast<double>(n) - m.share) < 1e-9);
            }
        }
}

TEST_CASE("Loop SmallEigen 31d-7 two planes: coinciding and closely detuned")
{
    const double omega = 2.0 * std::numbers::pi * 261.6;
    const double gamma = 0.3;
    const auto check = [&](const SmallMatrix& a, int strings) {
        const EigenDecomposition z = decomposeSmall(a);
        REQUIRE(z.values.size() == static_cast<std::size_t>(a.n));
        CHECK(z.complete);
        const double size = normF(a);
        CHECK(againstEigenvalues(a, z) < 1e-12 * size);
        CHECK(residual(a, z) < 1e-12 * size);
        CHECK(againstIdentity(z) < 1e-9);
        // the transfer from the hammer (vertical) to the bridge (vertical) at a few positions near the poles
        const std::vector<Complex> s = vertical(strings, gamma);
        for (const Complex position : {Complex(0.1, omega), Complex(-0.2, omega * 1.0001), Complex(1.0, omega * 0.9999)})
        {
            const Complex direct = transferDirect(a, s, s, position);
            CHECK(std::abs(transferModal(z, s, s, position) - direct) < 1e-9 * std::abs(direct));
        }
        // the projectors v_m·w_m of the isolated eigenvalues as in Eigen
        Eigen::ComplexEigenSolver<Eigen::MatrixXcd> solver(asEigen(a));
        const Eigen::MatrixXcd vEigen = solver.eigenvectors();
        const Eigen::MatrixXcd wEigen = vEigen.inverse();
        for (int m = 0; m < a.n; ++m)
        {
            const Complex lambda = z.values[static_cast<std::size_t>(m)];
            double distance = 1e300;
            for (int k = 0; k < a.n; ++k)
                if (k != m) distance = std::min(distance, std::abs(z.values[static_cast<std::size_t>(k)] - lambda));
            if (distance < 1e-6 * size) continue;
            int e = 0;
            for (int k = 1; k < a.n; ++k)
                if (std::abs(solver.eigenvalues()(k) - lambda) < std::abs(solver.eigenvalues()(e) - lambda)) e = k;
            double largest = 0.0;
            for (int i = 0; i < a.n; ++i)
                for (int j = 0; j < a.n; ++j)
                    largest = std::max(largest, std::abs(z.right(i, m) * z.left(m, j) - vEigen(i, e) * wEigen(e, j)));
            CHECK(largest < 1e-9);
        }
    };
    SUBCASE("three strings without detuning and without δ: four eigenvalues coincide")
    {
        check(twoPlanes({omega, omega, omega}, 0.0, gamma, 0.25, 0.4, 0.02), 3);
    }
    SUBCASE("one string without δ")
    {
        check(twoPlanes({omega}, 0.0, gamma, 0.25, 0.4, 0.02), 1);
    }
    SUBCASE("three strings closely detuned (0.002 cents); δ 0.001 cents")
    {
        const double narrow = std::exp2(0.001 / 1200.0);
        check(twoPlanes({omega / narrow, omega, omega * narrow}, std::exp2(0.001 / 1200.0) - 1.0, gamma, 0.25, 0.4, 0.02), 3);
    }
    SUBCASE("three strings; 2 cents; δ 1.5 cents")
    {
        const double cent = std::exp2(1.0 / 1200.0);
        check(twoPlanes({omega / cent, omega, omega * cent}, std::exp2(1.5 / 1200.0) - 1.0, gamma, 0.25, 0.4, 0.02), 3);
    }
}
