/**
 * @file Beam.hpp
 * @brief InstrumentModels, common: modes of a beam with variable cross-section (tone bar, reed, cantilever)
 *        from finite elements (classes 4 and 10)
 *
 * Taken from IC `rechnung/gemeinsam/Beam.hpp`/`.cpp` (`bb7e6d6`) verbatim except for namespace and header; the
 * symmetric eigensolver `decomposeSymmetric` has been in the core since 34e (`InstrumentCore/EigenDecomposition.hpp`,
 * ME2 a), the beam uses it from there (Instrumente_IC_Konzept.md 34g-1, port journal).
 *
 * Euler–Bernoulli beam, two nodes per element with displacement and slope (third-order Hermite polynomials), the
 * stiffness EI and the mass ρA per element from the cross-section at the element center (rectangle b × h: I = b·h³/12);
 * plus, on request, the rotary inertia after Rayleigh (ρI, the consistent matrix of the slope). Support per end: free,
 * hinged, clamped. The generalized problem K·φ = ω²·M·φ is brought to a symmetric one with Cholesky (M = L·Lᵀ)
 * and solved with Jacobi rotations (cyclic, until the off-diagonal lies below 10⁻¹⁴ of the diagonal — slow, but
 * exact and deterministic; up to about 300 degrees of freedom).
 *
 * **Not included (open):** shear (Timoshenko) — in thick bars it lowers the upper modes by a few percent
 * (estimate); for the defaults of class 4 the ratios of the modes are given as curves from the
 * literature anyway, the beam serves the mode shapes, the analytical test (free–free 1 : 2.757 : 5.404) and the
 * build-plan path. Torsion (Rucz & Ulveczki 2021, p. 7) is in class 4 as a mode list with its own curve, not here.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <functional>
#include <vector>

namespace lumi::core_models
{

/// How an end is supported.
enum class Support
{
    Free,
    Hinged,
    Clamped,
};

/// Default width in m, uniform over x. Named functions instead of lambdas in the member default: MSVC
/// numbers such lambdas per translation unit, and the linker confused width and height (S306).
[[nodiscard]] inline double defaultBeamWidth(double) { return 0.05; }
/// Default height in m, uniform over x.
[[nodiscard]] inline double defaultBeamHeight(double) { return 0.02; }

/// A beam: length, material, cross-section over x (0 … length).
struct Beam
{
    double lengthM = 0.5;
    double youngModulusPa = 1e10;
    double densityKgM3 = 1000.0;
    std::function<double(double)> widthM = defaultBeamWidth;
    std::function<double(double)> heightM = defaultBeamHeight;
    Support left = Support::Free;
    Support right = Support::Free;
    int elements = 60;
    bool rotaryInertia = false;  ///< Rayleigh: ρI in the mass matrix
};

/// A mode of the beam: angular frequency and the shape at the nodes (displacement per node), M-normalized
/// (Σ φᵀMφ = 1 kg, so the modal mass is also 1 kg in these units).
struct BeamMode
{
    double hz = 0.0;
    std::vector<double> displacement;  ///< per node (elements + 1), x_i = i·L/elements
};

/// The lowest `count` bending modes (rigid-body modes of a free beam are dropped: frequency below 10⁻³ of the
/// first elastic one).
[[nodiscard]] std::vector<BeamMode> bendingModes(const Beam& beam, int count);

/// The shape of a mode at position x (linear between the nodes).
[[nodiscard]] double shapeAt(const BeamMode& mode, const Beam& beam, double x);

/// The free–free ratios f_n/f_1 of a uniform Euler–Bernoulli beam from (β_n L)²: 4.7300;
/// 7.8532; 10.9956; 14.1372; then (2n + 1)π/2 (textbook: cos βL · cosh βL = 1).
[[nodiscard]] std::vector<double> freeFreeRatios(int count);

/// β_n L of a cantilever (clamped–free): cos βL · cosh βL = −1 → 1.8751; 4.6941; 7.8548; 10.9955; …
[[nodiscard]] std::vector<double> cantileverBetaL(int count);

}  // namespace lumi::core_models
