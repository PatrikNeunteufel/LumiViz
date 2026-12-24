/**
 * @file AirCavity.hpp
 * @brief The air cavity behind the plate: the modes of the plate and the air in the holes, coupled
 *        through the single pressure of a cavity (docs/audio/Instrumente_IC_Konzept.md §6: F-K1 a,
 *        GZ4 a, decision Patrik S196: KQ8 a; stage 34k-5)
 *
 * **Model** like the IC template `harvest/instruments-calculation/rechnung/gemeinsam/Koerper` (there after
 * Wright 1996, eq. A.12–A.28, the pattern of the guitar body): every mode of the plate acts as a piston
 * with the volume per displacement a_k = ∫ φ_k dS, the air in the holes as one piston with the
 * acoustic mass M_a; all are coupled only through the pressure P = −α (Σ a_k q_k + u),
 * α = ρ c² / V. Unlike there, the modes here come from the calculation of the plate **without air**
 * (in vacuum, M-orthonormal: modal mass 1) — so the stiffness per mode is ω_k², without deduction.
 *
 *     q̈_k + ω_k² q_k = a_k P + φ_k(bridge) F        (per mode of the plate)
 *     M_a ü          = P                             (the air of all holes, u in m³ outwards)
 *
 * **Several holes** lie in parallel at the same pressure: per hole the mass ρ A_j L_j with
 * L_j = plate thickness + end correction · radius (circle of equal area); together
 * 1/M_a = Σ A_j / (ρ L_j). Their volume flow divides in the ratio A_j / L_j. (One piston per hole
 * would give the same modes plus modes of frequency 0 — air that flows in through one hole and out through
 * the other without changing the pressure.)
 *
 * **Computed** is the undamped system, exactly: with y = (q, √M_a u) the stiffness is
 * diag(ω_k², 0) + α z zᵀ, z = (a_k, 1/√M_a) — a diagonal plus rank 1. Its eigenvalues are the
 * zeros of the secular equation 1 + α Σ z_i² / (d_i − λ) = 0, one each between two
 * neighboring d_i (and one above the largest); the eigenvectors v_i ∝ z_i / (d_i − λ). No
 * third-party library. Modes without volume (a_k = 0: left and right in opposition) stay as they are.
 *
 * **Limits:** only the pressure of the cavity as a whole (Helmholtz) — no higher modes of the air in the
 * box; the walls other than the plate rigid; the air in front of the plate only as an end correction.
 *
 * **The tube** (since build plan version 10; KQ59 a, KQ61 a–KQ65 a, S215; derivation and probe
 * `docs/modellierung/gezupfte-saite/proben/2026-11-23_S214_harfe_rohr.py`, harp report §22–§23): if the cavity is
 * long compared to the wavelength (harp: 1.3 m, first longitudinal mode with closed openings around 150 Hz), the
 * pressure depends on y. Then S/(ρc²) p_tt − (S p_y)_y / ρ = −(source per length), expanded in the modes ψ_j of the
 * tube closed at both ends with the cross-section S(y) (ψ_0 = 1, Σ S ψ² Δy = V). Per tube mode j ≥ 1 an auxiliary quantity
 * s_j with the mass α/ω_j²; per hole and opening an air plug u_i with its mass ρ L_i / A_i at its place y_i:
 *
 *     P_j = −α (D_j − s_j),   D_j = Σ_k B_jk q_k + Σ_i ψ_j(y_i) u_i,   B_jk = ∫ φ_k ψ_j(y) dS     (s_0 = 0)
 *     U = ½ Σ ω_k² q_k² + ½ α Σ_j (D_j − s_j)²,   T = ½ Σ q̇_k² + ½ Σ M_i u̇_i² + ½ Σ (α/ω_j²) ṡ_j²
 *
 * With j = 0 alone this is the single pressure above (there the holes merged into one plug). What is computed is
 * the dense symmetric eigenproblem with `core::decomposeSymmetric` from `InstrumentCore` (KQ65 a); the tube modes
 * from finite volumes along y (`kTubeSectionsPerWave` per wavelength at the upper limit), all up to the upper
 * limit of the window (KQ62 a). Modes of frequency 0 (air that flows in through one hole and out through another
 * without changing the pressure) are dropped. The loss (KQ63 a): share of the air in the plugs / `Cavity::qFactor`
 * plus share of the air along the tube / `Tube::qFactor`. **Limits of the tube:** no transverse modes (the wavelength
 * large compared to the width), the pressure at a hole is that at its centroid; with all openings of the harp the
 * longitudinal modes A2–A4 lie 9–13 % below Bell 1988 ch. 4 (cause open, KQ64 a).
 *
 * **The openings from their geometry** (since build plan version 11; KQ71 a, S218; harp report §24.2, §25.6; probe
 * `proben/2026-11-23_S218_harfe_matrix_koerper.py`): instead of end correction and Q factors every opening is a rectangle
 * (length along y, area / length transverse). The co-moving air outside is a matrix M_ij = κ ρ ∬∬ dS dS′/|r − r′| /
 * (2π A_i A_j) — the openings load each other —, plus per opening the lip and its own correction inside; the
 * pressure at the plug averaged over the length of the opening. The loss per mode to first order: radiation
 * uᵀ R(ω) u / ω with the radiation resistance as a matrix R_ij = ρ c k² / 2π · sin(k d)/(k d) (wall; in free space half)
 * plus share of the air × inner loss, the latter from measured Q factors without the radiation of the openings open in that
 * case (`tubeQuantities`). The first order hits the complex eigenvalues to within a few percent, except where two
 * undamped modes almost coincide. With all openings of the harp this hits, without a fitted value, Bell's
 * Helmholtz mode (192 versus 190 Hz) and the 36 positions to rms 6.1 %.
 *
 * Pure C++ without Qt; the eigendecomposition from `InstrumentCore`.
 */
#pragma once

#include "InstrumentBody/Evaluation.hpp"
#include "InstrumentBody/BuildPlan.hpp"
#include "InstrumentBody/EigenSolver.hpp"
#include "InstrumentCore/EigenDecomposition.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>
#include <utility>
#include <vector>

namespace lumi::body
{

// --- diagonal plus rank 1 ------------------------------------------------------------

/// Eigenvalues and eigenvectors of diag(d) + alpha · z zᵀ (alpha > 0).
struct RankOne
{
    std::vector<double> values;                 ///< ascending
    std::vector<std::vector<double>> vectors;  ///< per eigenvalue one vector of length n, norm 1
};

[[nodiscard]] inline RankOne eigenRankOne(const std::vector<double>& d, const std::vector<double>& z, double alpha)
{
    const std::size_t n = d.size();
    RankOne out;
    if (n == 0 || z.size() != n) return out;

    // one slot = one basis vector from the original axes (after merging equal d
    // a mixture of two axes)
    struct Slot
    {
        double d = 0.0;
        double z = 0.0;
        std::vector<std::pair<std::size_t, double>> basis;
    };
    std::vector<Slot> slotList(n);
    double largest = 0.0, zz = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        slotList[i] = {d[i], z[i], {{i, 1.0}}};
        largest = std::max(largest, std::abs(d[i]));
        zz += z[i] * z[i];
    }
    std::stable_sort(slotList.begin(), slotList.end(), [](const Slot& a, const Slot& b) { return a.d < b.d; });
    const double tolerance = 1e-14 * std::max(largest, alpha * zz);

    // merge equal d: (z_i e_i + z_j e_j)/r couples with r, (z_j e_i − z_i e_j)/r not at all
    std::vector<Slot> done;  // without coupling: eigenvalue d, eigenvector the basis
    std::vector<Slot> active;
    for (Slot& p : slotList)
    {
        if (alpha * p.z * p.z <= tolerance)
        {
            done.push_back(std::move(p));
            continue;
        }
        if (!active.empty() && p.d - active.back().d <= tolerance)
        {
            Slot& a = active.back();
            const double r = std::hypot(a.z, p.z);
            Slot free;
            free.d = p.d;
            for (const auto& [i, c] : a.basis) free.basis.push_back({i, c * p.z / r});
            for (const auto& [i, c] : p.basis) free.basis.push_back({i, -c * a.z / r});
            std::vector<std::pair<std::size_t, double>> fresh;
            for (const auto& [i, c] : a.basis) fresh.push_back({i, c * a.z / r});
            for (const auto& [i, c] : p.basis) fresh.push_back({i, c * p.z / r});
            a.basis = std::move(fresh);
            a.z = r;
            done.push_back(std::move(free));
            continue;
        }
        active.push_back(std::move(p));
    }

    struct Pair
    {
        double value = 0.0;
        std::vector<double> vector;
    };
    std::vector<Pair> pairs;
    for (const Slot& p : done)
    {
        Pair e{p.d, std::vector<double>(n, 0.0)};
        for (const auto& [i, c] : p.basis) e.vector[i] += c;
        pairs.push_back(std::move(e));
    }

    const std::size_t m = active.size();
    double zzActive = 0.0;
    for (const Slot& p : active) zzActive += p.z * p.z;
    for (std::size_t k = 0; k < m; ++k)
    {
        // the zero between d_k and d_{k+1} (the last one: up to d_m + alpha·Σz²)
        const double gap = k + 1 < m ? active[k + 1].d - active[k].d : alpha * zzActive;
        // f(λ) = 1 + alpha Σ z_j² / (d_j − λ), with λ = d_reference + offset; the differences d_j − d_reference exact
        const auto f = [&](std::size_t reference, double offset) {
            double sum = 1.0;
            for (std::size_t j = 0; j < m; ++j) sum += alpha * active[j].z * active[j].z / ((active[j].d - active[reference].d) - offset);
            return sum;
        };
        // count from the pole the zero is closer to (f grows in the gap from −∞ to +∞)
        const bool fromBelow = k + 1 >= m || f(k, gap / 2.0) > 0.0;
        const std::size_t reference = fromBelow ? k : k + 1;
        double lo = fromBelow ? 0.0 : -gap / 2.0, hi = fromBelow ? (k + 1 < m ? gap / 2.0 : gap) : 0.0;
        for (int i = 0; i < 200; ++i)
        {
            const double center = (lo + hi) / 2.0;
            if (center == lo || center == hi) break;
            if (f(reference, center) > 0.0) hi = center;
            else lo = center;
        }
        const double offset = (lo + hi) / 2.0;
        Pair e{active[reference].d + offset, std::vector<double>(n, 0.0)};
        std::vector<double> v(m);
        double norm = 0.0;
        for (std::size_t j = 0; j < m; ++j)
        {
            v[j] = active[j].z / ((active[j].d - active[reference].d) - offset);
            norm += v[j] * v[j];
        }
        norm = std::sqrt(norm);
        for (std::size_t j = 0; j < m; ++j)
            for (const auto& [i, c] : active[j].basis) e.vector[i] += c * v[j] / norm;
        pairs.push_back(std::move(e));
    }
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.value < b.value; });
    for (Pair& p : pairs)
    {
        out.values.push_back(p.value);
        out.vectors.push_back(std::move(p.vector));
    }
    return out;
}

// --- the cavity from the build plan --------------------------------------------------

/// The air in a hole.
struct HoleAir
{
    Point2 center;           ///< centroid of the hole
    double area = 0.0;   ///< m²
    double length = 0.0;    ///< m: plate thickness + end correction · radius
    double share = 0.0;    ///< its share of the volume flow of all holes (A/L, together 1)
    /// Height above the plate in m; 0 = a hole in the plate. An opening outside the plate (KQ17 a)
    /// carries its position here.
    double height = 0.0;
    /// A hole in the plate lies in the baffle of the plate and radiates into the half-space (ρ/2π); an
    /// opening outside radiates freely into the full space (ρ/4π) — the shell casts no shadow.
    bool free = false;
    /// m: extent along y (build plan version 11, KQ71 a); in the tube the pressure averaged over this length then applies.
    /// 0 = the pressure at its place.
    double longitudinal = 0.0;
    /// Factor on the sound at the listening points (KQ71 a): in the model `Geometry` with a wall √2 — a piston in the wall
    /// radiates twice the power, the direction is unknown, hence uniform; otherwise 1.
    double field = 1.0;
};

/// What the coupling needs: α = ρ c² / V and the acoustic mass of the holes together.
struct AirCavityQuantities
{
    double alpha = 0.0;            ///< Pa/m³
    double acousticMass = 0.0;  ///< kg/m⁴; 0 = no hole (the cavity is closed)
    std::vector<HoleAir> holes;
    // the loss of the air (KQ63 a; with `Geometry` KQ71 a)
    double qFactor = 0.0;      ///< of the air in the holes (`Cavity::qFactor`); 0 = no loss
    double tubeQFactor = 0.0;  ///< of the air along the tube (`Tube::qFactor`); 0 = no loss
    /// KQ71 a: the openings from their geometry — mass matrix, radiation resistance as a matrix, inner loss
    bool geometry = false;
    std::vector<double> masses;        ///< kg/m⁴, per pair of openings (row by row); empty = ρ L / A per hole
    double radiationFactor = 1.0;            ///< factor on ρ c k² / 2π (wall 1, free 1/2)
    std::vector<double> innerHz;       ///< the inner loss: nodes
    std::vector<double> innerReciprocal; ///< 1/Q per node (linear over f, held at the ends)
    double density = 0.0;
    double speedOfSound = 0.0;

    /// 1/Q of the inner loss at f; 0 without a table.
    [[nodiscard]] double innerAt(double hz) const
    {
        if (innerHz.empty()) return 0.0;
        if (hz <= innerHz.front()) return innerReciprocal.front();
        for (std::size_t k = 1; k < innerHz.size(); ++k)
            if (hz <= innerHz[k])
                return innerReciprocal[k - 1] + (hz - innerHz[k - 1]) / (innerHz[k] - innerHz[k - 1]) * (innerReciprocal[k] - innerReciprocal[k - 1]);
        return innerReciprocal.back();
    }

    /// The Helmholtz frequency with rigid walls in Hz; 0 without a hole.
    [[nodiscard]] double helmholtzHz() const
    {
        return acousticMass > 0.0 ? std::sqrt(alpha / acousticMass) / (2.0 * std::numbers::pi) : 0.0;
    }
};

/// The centroid of a closed outline.
[[nodiscard]] inline Point2 centroid(const std::vector<Point2>& outline)
{
    double doubled = 0.0, sx = 0.0, sy = 0.0;
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        const double cross = a.x * b.y - b.x * a.y;
        doubled += cross;
        sx += (a.x + b.x) * cross;
        sy += (a.y + b.y) * cross;
    }
    if (doubled == 0.0) return n > 0 ? outline[0] : Point2{};
    return {sx / (3.0 * doubled), sy / (3.0 * doubled)};
}

// --- the openings from their geometry (KQ71 a) ----------------------------------------------

/// Side length of the cells an opening is divided into for the area integrals (m).
inline constexpr double kOpeningCell = 0.005;
/// ∬∬ dS dS′ / |r − r′| over the unit square: 4 ln(1 + √2) − 4 (√2 − 1) / 3.
inline const double kSelfSquare = 4.0 * std::log(1.0 + std::numbers::sqrt2) - 4.0 * (std::numbers::sqrt2 - 1.0) / 3.0;
/// The co-moving air outside in free space (without a baffle) versus that in the wall: circular piston 0.6133 r versus
/// 0.8488 r (Levine & Schwinger 1948; Kinsler et al.) — 0.72.
inline constexpr double kOuterFreeVersusWall = 0.72;

/// G_ij = ∬∬ dS dS′ / |r − r′| over the openings i and j, each as a rectangle `length` (along y) × `area` /
/// `length` (transverse x) around its place, all in one plane (the position `height` and the curvature of the shell are not
/// modelled — like the probe S216). In cells of `kOpeningCell`; the cell with itself in closed form.
[[nodiscard]] inline std::vector<double> openingIntegrals(const std::vector<Opening>& openings)
{
    struct Cells
    {
        std::vector<Point2> center;
        double area = 0.0, hx = 0.0, hy = 0.0;
    };
    std::vector<Cells> z;
    for (const Opening& o : openings)
    {
        Cells c;
        const double br = o.area / o.length;
        const int ny = std::max(1, static_cast<int>(std::lround(o.length / kOpeningCell)));
        const int nx = std::max(1, static_cast<int>(std::lround(br / kOpeningCell)));
        c.hy = o.length / ny;
        c.hx = br / nx;
        c.area = c.hx * c.hy;
        for (int j = 0; j < ny; ++j)
            for (int i = 0; i < nx; ++i)
                c.center.push_back({o.place.x - br / 2.0 + (i + 0.5) * c.hx, o.place.y - o.length / 2.0 + (j + 0.5) * c.hy});
        z.push_back(std::move(c));
    }
    const std::size_t n = z.size();
    std::vector<double> g(n * n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i; j < n; ++j)
        {
            double s = 0.0;
            for (std::size_t a = 0; a < z[i].center.size(); ++a)
                for (std::size_t b = 0; b < z[j].center.size(); ++b)
                {
                    if (i == j && a == b) continue;
                    s += 1.0 / std::hypot(z[i].center[a].x - z[j].center[b].x, z[i].center[a].y - z[j].center[b].y);
                }
            s *= z[i].area * z[j].area;
            if (i == j)
            {
                const double h = std::sqrt(z[i].hx * z[i].hy);
                s += static_cast<double>(z[i].center.size()) * kSelfSquare * h * h * h;
            }
            g[i * n + j] = g[j * n + i] = s;
        }
    return g;
}

/// The mass matrix of the air in the openings (kg/m⁴; volume outwards as the coordinate; harp report §24.2):
/// M_ii = ρ lip / A_i + inside ρ G_ii / (2π A_i²) + outside the same (free × 0.72), M_ij = κ ρ G_ij / (2π A_i A_j) with
/// κ = 1 in the wall, 1/2 in free space. Inside, the tube itself carries the interaction along y; as the near field
/// each opening keeps its own correction.
[[nodiscard]] inline std::vector<double> openingMasses(const std::vector<Opening>& openings, OpeningEnvironment environment, double density)
{
    const std::vector<double> g = openingIntegrals(openings);
    const std::size_t n = openings.size();
    const bool free = environment == OpeningEnvironment::Free;
    const double kappa = free ? 0.5 : 1.0, outer = free ? kOuterFreeVersusWall : 1.0;
    std::vector<double> m(n * n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i; j < n; ++j)  // computed for the upper part, mirrored: exactly symmetric
        {
            const double part = density * g[i * n + j] / (2.0 * std::numbers::pi * openings[i].area * openings[j].area);
            m[i * n + j] = m[j * n + i] = i == j ? density * openings[i].lip / openings[i].area + (1.0 + outer) * part : kappa * part;
        }
    return m;
}

[[nodiscard]] inline AirCavityQuantities airCavityQuantities(const BuildPlan& plan, double density, double speedOfSound)
{
    AirCavityQuantities g;
    if (!plan.cavity.on()) return g;
    g.alpha = density * speedOfSound * speedOfSound / plan.cavity.volumeM3;
    g.density = density;
    g.speedOfSound = speedOfSound;
    g.qFactor = plan.cavity.qFactor;
    g.tubeQFactor = plan.cavity.asTube() ? plan.cavity.tube.qFactor : 0.0;
    if (plan.cavity.fromGeometry())
    {
        // KQ71 a: the openings from their geometry; the inner loss comes with `tubeQuantities`
        const Cavity& h = plan.cavity;
        g.geometry = true;
        g.masses = openingMasses(h.openings, h.environment, density);
        g.radiationFactor = h.environment == OpeningEnvironment::Free ? 0.5 : 1.0;
        const std::size_t n = h.openings.size();
        double conductance = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            const Opening& o = h.openings[i];
            HoleAir l;
            l.center = o.place;
            l.height = o.height;
            l.free = true;
            l.area = o.area;
            l.longitudinal = o.length;
            l.field = h.environment == OpeningEnvironment::Free ? 1.0 : std::numbers::sqrt2;
            l.length = g.masses[i * n + i] * o.area / density;  // its own mass as an effective length
            l.share = l.area / l.length;
            conductance += l.area / (density * l.length);
            g.holes.push_back(l);
        }
        double sum = 0.0;
        for (const HoleAir& l : g.holes) sum += l.share;
        for (HoleAir& l : g.holes) l.share /= sum;
        g.acousticMass = conductance > 0.0 ? 1.0 / conductance : 0.0;
        return g;
    }
    double conductance = 0.0;  // Σ A / (ρ L)
    for (const auto& hole : plan.plate.holes)
    {
        HoleAir l;
        l.center = centroid(hole);
        l.area = area(hole);
        const double radius = std::sqrt(l.area / std::numbers::pi);
        l.length = plan.plate.thicknessAt(l.center) + plan.cavity.mouthOpening * radius;
        if (l.area <= 0.0 || l.length <= 0.0) continue;
        l.share = l.area / l.length;
        conductance += l.area / (density * l.length);
        g.holes.push_back(l);
    }
    // since version 5 (KQ17 a): openings outside the plate, parallel to the holes
    for (const Opening& o : plan.cavity.openings)
    {
        HoleAir l;
        l.center = o.place;
        l.height = o.height;
        l.free = true;
        l.area = o.area;
        const double radius = std::sqrt(std::max(0.0, l.area) / std::numbers::pi);
        l.length = o.lip + plan.cavity.mouthOpening * radius;
        l.longitudinal = o.length;
        if (l.area <= 0.0 || l.length <= 0.0) continue;
        l.share = l.area / l.length;
        conductance += l.area / (density * l.length);
        g.holes.push_back(l);
    }
    double sum = 0.0;
    for (const HoleAir& l : g.holes) sum += l.share;
    for (HoleAir& l : g.holes) l.share /= sum;
    g.acousticMass = conductance > 0.0 ? 1.0 / conductance : 0.0;
    return g;
}

// --- the coupling ----------------------------------------------------------------------

/// A mode of the coupled system.
struct AirCavityMode
{
    double frequencyHz = 0.0;
    std::vector<double> plate;  ///< per mode of the plate its share (the shape is Σ plate_k · shape_k)
    double opening = 0.0;       ///< u per unit of the mode: the volume that passes to the outside through all holes
    double airShare = 0.0;     ///< share of the kinetic energy in the air (holes and, in the tube, along it), 0 … 1
    /// The loss factor the air gives the mode (KQ63 a: shares / Q factors; KQ71 a: radiation of the openings
    /// uᵀ R u / ω plus share of the air × inner loss) — η of the mode = (1 − airShare) η of the plate + airLoss.
    double airLoss = 0.0;
    // only in the tube (KQ59 a):
    double tubeShare = 0.0;          ///< of that, the share of the air along the tube
    std::vector<double> perOpening;   ///< u_i per hole and opening (order of `AirCavityQuantities::holes`)
    std::vector<double> pressure;        ///< P_j per tube mode in Pa per unit of the mode; p(y) = Σ_j P_j ψ_j(y)
};

/// Couples the modes of the plate (frequencies in vacuum, `volumeM3` a_k = ∫ φ_k dS with M-orthonormal
/// shapes) through the cavity. Returns as many modes as went in, with a hole one more; ascending.
[[nodiscard]] inline std::vector<AirCavityMode> coupleAirCavity(const std::vector<double>& frequenciesHz, const std::vector<double>& volumeM3,
                                                              const AirCavityQuantities& g)
{
    std::vector<AirCavityMode> out;
    const std::size_t n = frequenciesHz.size();
    if (volumeM3.size() != n || g.alpha <= 0.0) return out;
    const bool open = g.acousticMass > 0.0;
    std::vector<double> d, z;
    for (std::size_t k = 0; k < n; ++k)
    {
        const double omega = 2.0 * std::numbers::pi * frequenciesHz[k];
        d.push_back(omega * omega);
        z.push_back(volumeM3[k]);
    }
    if (open)
    {
        d.push_back(0.0);
        z.push_back(1.0 / std::sqrt(g.acousticMass));
    }
    const RankOne e = eigenRankOne(d, z, g.alpha);
    for (std::size_t m = 0; m < e.values.size(); ++m)
    {
        AirCavityMode mode;
        mode.frequencyHz = std::sqrt(std::max(0.0, e.values[m])) / (2.0 * std::numbers::pi);
        mode.plate.assign(e.vectors[m].begin(), e.vectors[m].begin() + static_cast<std::ptrdiff_t>(n));
        if (open)
        {
            const double y = e.vectors[m][n];
            mode.opening = y / std::sqrt(g.acousticMass);
            mode.airShare = y * y;
            mode.airLoss = g.qFactor > 0.0 ? mode.airShare / g.qFactor : 0.0;
        }
        out.push_back(std::move(mode));
    }
    return out;
}

// --- the tube (KQ59 a) ------------------------------------------------------------------

/// Sections per wavelength at the upper limit of the window (the tube modes lie about 0.4 % too low there, below that
/// less with the square of the frequency) and the limits of their number (the eigendecomposition is dense).
inline constexpr int kTubeSectionsPerWave = 20;
inline constexpr int kTubeSectionsMin = 64;
inline constexpr int kTubeSectionsMax = 600;

/// The modes of the tube closed at both ends, with rigid walls.
struct TubeModes
{
    double from = 0.0;      ///< y at the start of the first section
    double step = 0.0;  ///< m, length of a section
    int sections = 0;
    std::vector<double> area;            ///< S per section in m², adjusted so that Σ S Δy = V
    std::vector<double> omega;              ///< je Rohrmode ω in 1/s; omega[0] = 0
    std::vector<std::vector<double>> psi;   ///< per tube mode per section; psi[0] = 1, Σ S ψ_j² Δy = V
    bool complete = true;               ///< the eigendecomposition has converged

    [[nodiscard]] int sectionAt(double y) const
    {
        if (sections <= 0 || !(step > 0.0)) return 0;
        return std::clamp(static_cast<int>(std::floor((y - from) / step)), 0, sections - 1);
    }
    /// ω of tube mode j in Hz
    [[nodiscard]] double hz(std::size_t j) const { return omega[j] / (2.0 * std::numbers::pi); }
};

/// The tube modes up to `toHz` (KQ62 a) from finite volumes along y.
[[nodiscard]] inline TubeModes tubeModes(const Tube& tube, double volumeM3, double speedOfSound, double toHz)
{
    TubeModes r;
    if (tube.crossSections.size() < 2 || !(volumeM3 > 0.0) || !(speedOfSound > 0.0)) return r;
    r.from = tube.crossSections.front().y;
    const double length = tube.crossSections.back().y - r.from;
    if (!(length > 0.0)) return r;
    const double perWave = static_cast<double>(kTubeSectionsPerWave) * std::max(toHz, 0.0) / speedOfSound;
    r.sections = std::clamp(static_cast<int>(std::ceil(length * perWave)), kTubeSectionsMin, kTubeSectionsMax);
    const int n = r.sections;
    r.step = length / n;
    r.area.resize(static_cast<std::size_t>(n));
    double v = 0.0;
    for (int z = 0; z < n; ++z)
    {
        r.area[static_cast<std::size_t>(z)] = tube.areaAt(r.from + (z + 0.5) * r.step);
        v += r.area[static_cast<std::size_t>(z)] * r.step;
    }
    for (double& s : r.area) s *= volumeM3 / v;

    // K p = ω² m p: between two sections the conductance S_boundary / Δy, the mass S Δy / c²
    std::vector<double> mass(static_cast<std::size_t>(n));
    for (int z = 0; z < n; ++z) mass[static_cast<std::size_t>(z)] = r.area[static_cast<std::size_t>(z)] * r.step / (speedOfSound * speedOfSound);
    std::vector<double> a(static_cast<std::size_t>(n) * static_cast<std::size_t>(n), 0.0);
    const auto at = [&](int i, int j) -> double& { return a[static_cast<std::size_t>(i) * static_cast<std::size_t>(n) + static_cast<std::size_t>(j)]; };
    for (int z = 0; z + 1 < n; ++z)
    {
        const double g = std::sqrt(r.area[static_cast<std::size_t>(z)] * r.area[static_cast<std::size_t>(z + 1)]) / r.step;
        const double mz = mass[static_cast<std::size_t>(z)], mn = mass[static_cast<std::size_t>(z + 1)];
        at(z, z) += g / mz;
        at(z + 1, z + 1) += g / mn;
        at(z, z + 1) -= g / std::sqrt(mz * mn);
        at(z + 1, z) -= g / std::sqrt(mz * mn);
    }
    const core_models::SymmetricDecomposition e = core_models::decomposeSymmetric(n, std::move(a));
    r.complete = e.complete;
    r.omega.push_back(0.0);
    r.psi.emplace_back(static_cast<std::size_t>(n), 1.0);
    const double limit = 2.0 * std::numbers::pi * toHz;
    for (int j = 1; j < n; ++j)
    {
        const double w = std::sqrt(std::max(0.0, e.values[static_cast<std::size_t>(j)]));
        if (w > limit) break;
        std::vector<double> psi(static_cast<std::size_t>(n));
        double norm = 0.0;
        for (int z = 0; z < n; ++z)
        {
            const double v = e.vectors[static_cast<std::size_t>(z) * static_cast<std::size_t>(n) + static_cast<std::size_t>(j)] /
                             std::sqrt(mass[static_cast<std::size_t>(z)]);
            psi[static_cast<std::size_t>(z)] = v;
            norm += r.area[static_cast<std::size_t>(z)] * r.step * v * v;
        }
        const double factor = (psi[0] < 0.0 ? -1.0 : 1.0) * std::sqrt(volumeM3 / norm);  // positive at the start
        for (double& v : psi) v *= factor;
        r.omega.push_back(w);
        r.psi.push_back(std::move(psi));
    }
    return r;
}

/// Below this frequency a coupled mode of the tube counts as through-flow without pressure (frequency 0) and is dropped.
inline constexpr double kTubeThroughFlowHz = 1.0;

/// Couples the modes of the plate (in vacuum, M-orthonormal; `volumeAlongTube` per mode its volume per section of the
/// tube) through the tube with its holes and openings (`g.holes`, each on its own). Without plate modes the
/// tube with rigid walls. Returned ascending, without the modes of frequency 0.
[[nodiscard]] inline std::vector<AirCavityMode> coupleTube(const std::vector<double>& frequenciesHz,
                                                          const std::vector<std::vector<double>>& volumeAlongTube,
                                                          const AirCavityQuantities& g, const TubeModes& r, double density)
{
    std::vector<AirCavityMode> out;
    const std::size_t n = frequenciesHz.size();
    if (volumeAlongTube.size() != n || g.alpha <= 0.0 || r.psi.empty()) return out;
    const std::size_t no = g.holes.size();
    const std::size_t nj = r.psi.size();  // tube modes including j = 0
    const std::size_t ns = nj - 1;        // auxiliary quantities s_j, j ≥ 1
    const std::size_t total = n + no + ns;

    // B_jk = Σ_z b_k(z) ψ_j(z), ψ_j at the holes
    std::vector<std::vector<double>> b(nj, std::vector<double>(n, 0.0));
    for (std::size_t k = 0; k < n; ++k)
        for (std::size_t j = 0; j < nj; ++j)
        {
            double s = 0.0;
            for (std::size_t z = 0; z < volumeAlongTube[k].size() && z < r.psi[j].size(); ++z) s += volumeAlongTube[k][z] * r.psi[j][z];
            b[j][k] = s;
        }
    std::vector<std::vector<double>> psiHole(nj, std::vector<double>(no, 0.0));
    std::vector<double> mass(total, 1.0);
    for (std::size_t i = 0; i < no; ++i)
    {
        const HoleAir& l = g.holes[i];
        if (l.longitudinal > 0.0)
        {
            // KQ71 a: the pressure averaged over the length of the opening (the sections whose center lies within it)
            int count = 0;
            for (int z = 0; z < r.sections; ++z)
            {
                if (std::abs(r.from + (z + 0.5) * r.step - l.center.y) > l.longitudinal / 2.0 + 1e-12) continue;
                ++count;
                for (std::size_t j = 0; j < nj; ++j) psiHole[j][i] += r.psi[j][static_cast<std::size_t>(z)];
            }
            if (count > 0)
                for (std::size_t j = 0; j < nj; ++j) psiHole[j][i] /= count;
            else
                for (std::size_t j = 0; j < nj; ++j) psiHole[j][i] = r.psi[j][static_cast<std::size_t>(r.sectionAt(l.center.y))];
        }
        else
        {
            const int z = r.sectionAt(l.center.y);
            for (std::size_t j = 0; j < nj; ++j) psiHole[j][i] = r.psi[j][static_cast<std::size_t>(z)];
        }
        mass[n + i] = density * l.length / l.area;
    }
    for (std::size_t j = 1; j < nj; ++j) mass[n + no + j - 1] = g.alpha / (r.omega[j] * r.omega[j]);

    // the mass of the plugs: per hole ρ L / A or (KQ71 a) the matrix; factorized M_o = L Lᵀ (Cholesky). For a
    // diagonal L_ii = √M_ii — bit for bit as up to version 10.
    std::vector<double> chol(no * no, 0.0);
    {
        std::vector<double> mo(no * no, 0.0);
        const bool matrix = g.masses.size() == no * no;
        for (std::size_t i = 0; i < no; ++i)
            for (std::size_t k = 0; k < no; ++k) mo[i * no + k] = matrix ? g.masses[i * no + k] : (i == k ? mass[n + i] : 0.0);
        for (std::size_t i = 0; i < no; ++i)
        {
            for (std::size_t k = 0; k <= i; ++k)
            {
                double s = mo[i * no + k];
                for (std::size_t p = 0; p < k; ++p) s -= chol[i * no + p] * chol[k * no + p];
                chol[i * no + k] = i == k ? std::sqrt(std::max(s, 0.0)) : s / chol[k * no + k];
            }
        }
    }
    // L⁻¹ v (forward) and L⁻ᵀ v (backward)
    const auto forward = [&](std::vector<double> v) {
        for (std::size_t i = 0; i < no; ++i)
        {
            double s = v[i];
            for (std::size_t p = 0; p < i; ++p) s -= chol[i * no + p] * v[p];
            v[i] = s / chol[i * no + i];
        }
        return v;
    };
    const auto backward = [&](std::vector<double> v) {
        for (std::size_t i = no; i-- > 0;)
        {
            double s = v[i];
            for (std::size_t p = i + 1; p < no; ++p) s -= chol[p * no + i] * v[p];
            v[i] = s / chol[i * no + i];
        }
        return v;
    };

    // A = M^{-1/2} (diag(ω_k²) + α Σ_j c_j c_jᵀ) M^{-1/2}; for the plugs M^{-1/2} = L⁻¹
    std::vector<double> root(total);
    for (std::size_t i = 0; i < total; ++i) root[i] = std::sqrt(mass[i]);
    std::vector<std::vector<double>> c(nj, std::vector<double>(total, 0.0));
    for (std::size_t j = 0; j < nj; ++j)
    {
        for (std::size_t k = 0; k < n; ++k) c[j][k] = b[j][k] / root[k];
        const std::vector<double> cp = forward(psiHole[j]);
        for (std::size_t i = 0; i < no; ++i) c[j][n + i] = cp[i];
        if (j >= 1) c[j][n + no + j - 1] = -1.0 / root[n + no + j - 1];
    }
    const int dim = static_cast<int>(total);
    std::vector<double> a(total * total, 0.0);
    for (std::size_t k = 0; k < n; ++k)
    {
        const double w = 2.0 * std::numbers::pi * frequenciesHz[k];
        a[k * total + k] = w * w;
    }
    for (std::size_t j = 0; j < nj; ++j)
        for (std::size_t p = 0; p < total; ++p)
        {
            if (c[j][p] == 0.0) continue;
            const double cp = g.alpha * c[j][p];
            for (std::size_t q = 0; q < total; ++q) a[p * total + q] += cp * c[j][q];
        }
    const core_models::SymmetricDecomposition e = core_models::decomposeSymmetric(dim, std::move(a));

    for (std::size_t m = 0; m < total; ++m)
    {
        AirCavityMode mode;
        mode.frequencyHz = std::sqrt(std::max(0.0, e.values[m])) / (2.0 * std::numbers::pi);
        if (mode.frequencyHz < kTubeThroughFlowHz) continue;
        std::vector<double> y(total), x(total);
        for (std::size_t i = 0; i < total; ++i)
        {
            y[i] = e.vectors[i * total + m];
            x[i] = y[i] / root[i];
        }
        {
            const std::vector<double> u = backward(std::vector<double>(y.begin() + static_cast<std::ptrdiff_t>(n),
                                                                          y.begin() + static_cast<std::ptrdiff_t>(n + no)));
            for (std::size_t i = 0; i < no; ++i) x[n + i] = u[i];
        }
        mode.plate.assign(y.begin(), y.begin() + static_cast<std::ptrdiff_t>(n));
        double plug = 0.0, longitudinal = 0.0;
        for (std::size_t i = 0; i < no; ++i)
        {
            plug += y[n + i] * y[n + i];
            mode.perOpening.push_back(x[n + i]);
            mode.opening += x[n + i];
        }
        for (std::size_t s = 0; s < ns; ++s) longitudinal += y[n + no + s] * y[n + no + s];
        mode.airShare = plug + longitudinal;
        mode.tubeShare = longitudinal;
        if (g.geometry)
        {
            // KQ71 a: radiation of the openings to first order, uᵀ R u / ω with R_ij = ρ c k² / 2π · sin(k d) / (k d)
            // (wall; in free space half), plus the inner loss with the share of the air
            const double omega = 2.0 * std::numbers::pi * mode.frequencyHz;
            const double k = omega / g.speedOfSound;
            const double r0 = g.radiationFactor * g.density * g.speedOfSound * k * k / (2.0 * std::numbers::pi);
            double radiation = 0.0;
            for (std::size_t i = 0; i < no; ++i)
                for (std::size_t q = 0; q < no; ++q)
                {
                    const HoleAir& a = g.holes[i];
                    const HoleAir& bq = g.holes[q];
                    const double d = std::sqrt((a.center.x - bq.center.x) * (a.center.x - bq.center.x) + (a.center.y - bq.center.y) * (a.center.y - bq.center.y) +
                                               (a.height - bq.height) * (a.height - bq.height));
                    const double kd = k * d;
                    radiation += x[n + i] * x[n + q] * r0 * (kd > 1e-12 ? std::sin(kd) / kd : 1.0);
                }
            mode.airLoss = radiation / omega + mode.airShare * g.innerAt(mode.frequencyHz);
        }
        else
            // KQ63 a, in the same calculation as up to version 10 (bit for bit)
            mode.airLoss = (g.qFactor > 0.0 ? (mode.airShare - mode.tubeShare) / g.qFactor : 0.0) +
                               (g.tubeQFactor > 0.0 ? mode.tubeShare / g.tubeQFactor : 0.0);
        for (std::size_t j = 0; j < nj; ++j)
        {
            double d = 0.0;
            for (std::size_t k = 0; k < n; ++k) d += b[j][k] * x[k];
            for (std::size_t i = 0; i < no; ++i) d += psiHole[j][i] * x[n + i];
            if (j >= 1) d -= x[n + no + j - 1];
            mode.pressure.push_back(-g.alpha * d);
        }
        out.push_back(std::move(mode));
    }
    return out;
}

/// Like `holeRadiation`, but with its own volume per hole (`perHole`, order of `g.holes`) — for the tube.
[[nodiscard]] inline std::vector<std::complex<double>> holeRadiationPerHole(const AirCavityQuantities& g, const std::vector<ListeningPoint>& listeningPoints,
                                                                             Air air, double frequencyHz, const std::vector<double>& perHole)
{
    std::vector<std::complex<double>> out(listeningPoints.size(), {0.0, 0.0});
    const double k = 2.0 * std::numbers::pi * frequencyHz / air.speedOfSound;
    for (std::size_t h = 0; h < listeningPoints.size(); ++h)
    {
        const ListeningPoint& o = listeningPoints[h];
        for (std::size_t i = 0; i < g.holes.size() && i < perHole.size(); ++i)
        {
            const HoleAir& l = g.holes[i];
            const double dz = l.free ? o.height - l.height : o.height;
            const double r = std::sqrt((l.center.x - o.place.x) * (l.center.x - o.place.x) + (l.center.y - o.place.y) * (l.center.y - o.place.y) + dz * dz);
            // a hole in the plate radiates into the half-space (ρ/2π), an opening outside into the full space (ρ/4π);
            // KQ71 a: in the wall with √2 (`HoleAir::field`) so that the power matches the radiation resistance
            const double factor = air.density / ((l.free ? 4.0 : 2.0) * std::numbers::pi) * l.field;
            out[h] += factor * perHole[i] / r * std::complex<double>(std::cos(-k * r), std::sin(-k * r));
        }
    }
    return out;
}

/// The quantities for the tube: like `airCavityQuantities`, in the model `Geometry` (KQ71 a) plus the inner loss. It
/// comes from the measured Q factors with only the openings `Cavity::inner.open` open: the tube with these and rigid
/// walls, per measured point the mode of nearest frequency, 1/Q_inner = 1/Q_measured − its radiation (not below 0).
[[nodiscard]] inline AirCavityQuantities tubeQuantities(const BuildPlan& plan, Air air, const TubeModes& r)
{
    AirCavityQuantities g = airCavityQuantities(plan, air.density, air.speedOfSound);
    if (!g.geometry) return g;
    const InnerLoss& v = plan.cavity.inner;
    BuildPlan part = plan;
    part.cavity.openings.clear();
    for (const int i : v.open) part.cavity.openings.push_back(plan.cavity.openings[static_cast<std::size_t>(i)]);
    const AirCavityQuantities gt = airCavityQuantities(part, air.density, air.speedOfSound);  // without inner loss
    const std::vector<AirCavityMode> modes = coupleTube({}, {}, gt, r, air.density);
    for (const QFactorPoint& p : v.points)
    {
        double radiation = 0.0, distance = -1.0;
        for (const AirCavityMode& m : modes)
            if (distance < 0.0 || std::abs(m.frequencyHz - p.hz) < distance)
            {
                distance = std::abs(m.frequencyHz - p.hz);
                radiation = m.airLoss;
            }
        g.innerHz.push_back(p.hz);
        g.innerReciprocal.push_back(std::max(0.0, 1.0 / p.q - radiation));
    }
    return g;
}

// --- the body with an air cavity -------------------------------------------------------

/// What the holes contribute at a listening point when the volume `opening` (per unit of the
/// mode) passes to the outside through them: per hole a small source at its centroid, in the same notation
/// as the Rayleigh integral of the plate, ρ/(2π) · u_j · e^{−ikR}/R.
[[nodiscard]] inline std::vector<std::complex<double>> holeRadiation(const AirCavityQuantities& g, const std::vector<ListeningPoint>& listeningPoints,
                                                                       Air air, double frequencyHz, double opening)
{
    std::vector<std::complex<double>> out(listeningPoints.size(), {0.0, 0.0});
    const double k = 2.0 * std::numbers::pi * frequencyHz / air.speedOfSound;
    for (std::size_t h = 0; h < listeningPoints.size(); ++h)
    {
        const ListeningPoint& o = listeningPoints[h];
        for (const HoleAir& l : g.holes)
        {
            if (!l.free)
            {
                // a hole in the plate — unchanged (bit for bit as up to version 4)
                const double r = std::sqrt((l.center.x - o.place.x) * (l.center.x - o.place.x) + (l.center.y - o.place.y) * (l.center.y - o.place.y) + o.height * o.height);
                out[h] += air.density / (2.0 * std::numbers::pi) * opening * l.share / r * std::complex<double>(std::cos(-k * r), std::sin(-k * r));
                continue;
            }
            // an opening outside the plate (KQ17 a): point source in free space at its place
            const double dz = o.height - l.height;
            const double r = std::sqrt((l.center.x - o.place.x) * (l.center.x - o.place.x) + (l.center.y - o.place.y) * (l.center.y - o.place.y) + dz * dz);
            out[h] += air.density / (4.0 * std::numbers::pi) * opening * l.share / r * std::complex<double>(std::cos(-k * r), std::sin(-k * r));
        }
    }
    return out;
}

/// The modes of a body with an air cavity.
struct WithAirCavity
{
    std::vector<ModeInBody> modes;  ///< ascending
    std::vector<Mode> shapes;          ///< the same modes as a shape of the plate (without the air), same order
    std::vector<double> airShare;    ///< per mode the share of the kinetic energy in the air
    std::vector<double> tubeShare;    ///< of that, along the tube (KQ59 a); empty with a single pressure
    int tubeModes = 0;                 ///< the number of tube modes j ≥ 1 (KQ62 a); 0 with a single pressure
};

/// The body with a tube (KQ59 a): like `withAirCavity`, the air along y.
[[nodiscard]] inline WithAirCavity withAirCavityTube(const Evaluation& evaluation, const BuildPlan& plan, Air air, const std::vector<Mode>& plate,
                                                 double toHz)
{
    WithAirCavity out;
    double to = toHz;
    if (!(to > 0.0))
        for (const Mode& m : plate) to = std::max(to, m.frequencyHz);
    const TubeModes r = tubeModes(plan.cavity.tube, plan.cavity.volumeM3, air.speedOfSound, to);
    const AirCavityQuantities g = tubeQuantities(plan, air, r);
    out.tubeModes = static_cast<int>(r.omega.size()) - 1;
    std::vector<double> hz;
    std::vector<std::vector<double>> longitudinal;
    for (const Mode& m : plate)
    {
        hz.push_back(m.frequencyHz);
        longitudinal.push_back(evaluation.volumeAlongTube(m.shape, r.from, r.step, r.sections));
    }
    for (const AirCavityMode& lm : coupleTube(hz, longitudinal, g, r, air.density))
    {
        Mode mode;
        mode.frequencyHz = lm.frequencyHz;
        mode.shape.assign(plate.empty() ? 0 : plate[0].shape.size(), 0.0);
        for (std::size_t k = 0; k < plate.size(); ++k)
        {
            const double c = lm.plate[k];
            if (std::abs(c) < 1e-14) continue;
            for (std::size_t i = 0; i < mode.shape.size(); ++i) mode.shape[i] += c * plate[k].shape[i];
        }
        ModeInBody mk = evaluation.values(mode);
        // KQ63 a: the air in the plugs carries the Q factor of the openings, the air along the tube that of the tube;
        // KQ71 a: radiation of the openings and inner loss (`AirCavityMode::airLoss`)
        mk.lossFactor = (1.0 - lm.airShare) * mk.lossFactor + lm.airLoss;
        mk.airShare = lm.airShare;
        mk.tubeShare = lm.tubeShare;
        mk.airLoss = lm.airLoss;
        const auto hole = holeRadiationPerHole(g, plan.listeningPoints, air, lm.frequencyHz, lm.perOpening);
        for (std::size_t h = 0; h < mk.radiation.size() && h < hole.size(); ++h) mk.radiation[h] += hole[h];
        out.modes.push_back(std::move(mk));
        out.shapes.push_back(std::move(mode));
        out.airShare.push_back(lm.airShare);
        out.tubeShare.push_back(lm.tubeShare);
    }
    return out;
}

/// Couples the computed modes of the plate (in vacuum, M-orthonormal) through the cavity of the build plan
/// and evaluates every coupled mode: value at the bridge points and radiation of the plate from the
/// mixed shape (`Evaluation::values` at the new frequency), plus the holes as sources; the
/// loss factor is that of the plate times its share plus share of the air / Q factor. If the cavity is a tube
/// (KQ59 a), `withAirCavityTube` computes with all tube modes up to `toHz` (0 = up to the highest plate mode).
[[nodiscard]] inline WithAirCavity withAirCavity(const Evaluation& evaluation, const BuildPlan& plan, Air air, const std::vector<Mode>& plate,
                                             double toHz = 0.0)
{
    if (plan.cavity.asTube()) return withAirCavityTube(evaluation, plan, air, plate, toHz);
    WithAirCavity out;
    const AirCavityQuantities g = airCavityQuantities(plan, air.density, air.speedOfSound);
    std::vector<double> hz, volumeM3;
    for (const Mode& m : plate)
    {
        hz.push_back(m.frequencyHz);
        volumeM3.push_back(evaluation.volumeM3(m.shape));
    }
    for (const AirCavityMode& lm : coupleAirCavity(hz, volumeM3, g))
    {
        Mode mode;
        mode.frequencyHz = lm.frequencyHz;
        mode.shape.assign(plate.empty() ? 0 : plate[0].shape.size(), 0.0);
        for (std::size_t k = 0; k < plate.size(); ++k)
        {
            const double c = lm.plate[k];
            if (std::abs(c) < 1e-14) continue;
            for (std::size_t i = 0; i < mode.shape.size(); ++i) mode.shape[i] += c * plate[k].shape[i];
        }
        ModeInBody mk = evaluation.values(mode);
        mk.lossFactor = (1.0 - lm.airShare) * mk.lossFactor + lm.airLoss;
        mk.airShare = lm.airShare;
        mk.airLoss = lm.airLoss;
        const auto hole = holeRadiation(g, plan.listeningPoints, air, lm.frequencyHz, lm.opening);
        for (std::size_t h = 0; h < mk.radiation.size() && h < hole.size(); ++h) mk.radiation[h] += hole[h];
        out.modes.push_back(std::move(mk));
        out.shapes.push_back(std::move(mode));
        out.airShare.push_back(lm.airShare);
    }
    return out;
}

}  // namespace lumi::body
