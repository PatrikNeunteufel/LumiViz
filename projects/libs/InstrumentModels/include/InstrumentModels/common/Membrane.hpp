/**
 * @file Membrane.hpp
 * @brief InstrumentModels, common: the modes of circular membranes with air load and kettle — computed in advance (class 5,
 *        IC `klassen/Klasse 5 - Membran/modell-entwurf.md` §2 items 1–2)
 *
 * Taken from IC `rechnung/gemeinsam/Membrane.hpp`/`.cpp` (`bb7e6d6`) verbatim except for namespace and header; the membrane
 * takes the symmetric eigensolver `decomposeSymmetric` from the core (`InstrumentCore/EigenDecomposition.hpp`,
 * ME2 a) instead of from the beam (Instrumente_IC_Konzept.md 34h-1, port journal).
 *
 * **Method** (Galerkin, own derivation): per order m (nodal diameters) the ideal modes J_m(j_mn·r/a) as
 * basis; the stiffness T·∫∇φ·∇φ, the mass ∫σ(r)·φφ (also non-uniform, tabla); plus the **air load** of one side as a
 * Rayleigh integral in wavenumber space (the membrane in a baffle — approximation): M_air[n,n′] = A_m·∫ ρ/√(κ² − k₀²)·
 * W_n(κ)·W_n′(κ)·κ dκ for κ > k₀ and the radiation resistance R[n,n′] = A_m·∫ ρω/√(k₀² − κ²)·W_n·W_n′·κ dκ for
 * κ < k₀, with W_n the Hankel transform of the basis, A_m = 2π (m = 0) or π; frequency-dependent, iterated per mode
 * until it settles (like Christian et al. 1984 and Packer 1993 Eq. 4.36 — report only). The **kettle** as an air spring on
 * the modes m = 0: K = ρc²/V·g_i·g_j with g = ∫φ dA; two membranes (tom, snare) coupled through the same volume. The
 * inner air mass is not built (open).
 *
 * **Damping** per mode: σ = (d₁ + d₃·k²)/(2σ_F) (Avanzini & Marogna 2010 — report only) plus the radiation R/(2M).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <functional>
#include <vector>

namespace lumi::core_models
{

/// A membrane.
struct Fell
{
    double radiusM = 0.32;
    double tensionNm = 5360.0;   ///< T in N/m
    double densityKgM2 = 0.262;    ///< σ of the area (without padding)
    /// Padding (tabla: syahi): density relative to the membrane over r/a; empty = uniform
    std::function<double(double)> padding;
    double d1 = 1.25;             ///< kg/(m²·s) (Avanzini & Marogna, report only)
    double d3 = 5e-4;             ///< kg/s (dto.)
    bool radiation = true;      ///< one side radiates into the room (air load); false: without air
    /// Share of the air mass on the inner side (kettle, drum) relative to that of a half-space: 0 = without, 1 = as outside
    /// (approximation — the kettle is not a half-space; open)
    double innerAir = 0.0;
};

/// A computed mode of a membrane (or of a coupled pair, then `fell` = 0/1 of the largest share).
struct FellMode
{
    int m = 0;            ///< Nodal diameters
    int n = 1;            ///< Order in r (1 = no nodal circles)
    double hz = 0.0;
    double t60S = 1.0;
    double massKg = 1.0; ///< modal mass (shape at the position of the largest magnitude set to 1 — see `form`)
    /// The shape over r/a per membrane: coefficients in the basis J_m(j_mk·r/a) (membrane 0, then membrane 1)
    std::vector<double> coefficients;
    std::vector<double> zeros;  ///< j_mk of the basis (for `formAn`)
    int membranes = 1;
    /// The far-field strength at 45° (Hankel transform at k₀·sin 45°, times (−i)^m — as a signed magnitude)
    double radiation = 0.0;
};

struct Kettle
{
    double volumeM3 = 0.0;  ///< 0 = without (open or without kettle)
};

/// The modes up to `toHz` (the air load up to `airToHz`, above without air mass); per m as many functions in r as
/// ideal modes lie below 1.3·`toHz`, + 2, at most `basis`. One membrane, or two coupled through the kettle.
[[nodiscard]] std::vector<FellMode> membraneModes(const std::vector<Fell>& membranes, const Kettle& kettle, double toHz, double airToHz = 1000.0,
                                              int basis = 30);

/// The displacement of the mode at r/a (angle 0) on membrane `fell`.
[[nodiscard]] double shapeAt(const FellMode& mode, double rRel, int fell = 0);

/// The k-th zero (k ≥ 1) of J_m.
[[nodiscard]] double besselNull(int m, int k);

}  // namespace lumi::core_models
