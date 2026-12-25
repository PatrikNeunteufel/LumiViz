/**
 * @file Plate.hpp
 * @brief The plate of the instrument body: Reissner-Mindlin, orthotropic, thickness per
 *        point; stiffness and mass matrix from triangles with Lagrange shape functions
 *        of freely selectable order (docs/audio/Spielweisen_Konzept.md §4.1; decisions
 *        Patrik S147: BM1 a, EL1 a; stage 31c-3)
 *
 * **Model** as in Chabassier, Joly & Chaigne 2013 and MAESSTRO: a heterogeneous
 * orthotropic plate, ribs and bridges as thicker spots with their own
 * material and their grain (RT-0425 §2.1: "each point belonging to a rib or not,
 * and to a bridge or not"). Quantities per point: displacement w and the rotations φx,
 * φy of the normal. Curvature κ = (φx,x; φy,y; φx,y + φy,x), transverse shear
 * γ = (w,x − φx; w,y − φy).
 *
 *     U = ½ ∫ κᵀ D κ + γᵀ S γ,   T = ½ ∫ ρh ẇ² + ρh³/12 (φ̇x² + φ̇y²)
 *
 * with D = h³/12 · Q̄ (the in-plane stiffness, rotated by the grain) and
 * S = κs h Ḡ (transverse shear, κs = 5/6).
 *
 * **Element (EL1 a)** behind the small interface `PlateElement`: the first
 * implementation `LagrangeTriangle` with order k, full integration (Gauss on the
 * collapsed square, k + 2 points per direction).
 *
 * **Support:** clamped at the rim (w = φx = φy = 0; the soundboard in the grand piano, BM1 a)
 * or — for test plates with axis-parallel rims — hinged (w = 0 and the
 * rotation along the rim = 0; the Navier solution). The rim of a hole
 * (`Mesh::holeEdges`, KQ7 a) is always free.
 *
 * Pure C++ without Qt and without any third-party library; K and M come as
 * `SparseMatrix` (BM5-1 a).
 */
#pragma once

#include "InstrumentBody/BuildPlan.hpp"
#include "InstrumentBody/SparseMatrix.hpp"
#include "InstrumentBody/Mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace lumi::body
{

inline constexpr double kShearCorrection = 5.0 / 6.0;

// --- material at a point ----------------------------------------------------------

/// What the plate carries at a point.
struct Stiffness
{
    double h = 0.0;                 ///< total thickness, m
    double rho = 0.0;               ///< kg/m³
    std::array<double, 6> q{};      ///< Q̄ symmetric: 11, 12, 16, 22, 26, 66 (Pa)
    std::array<double, 3> g{};      ///< Ḡ symmetric: xz, (xz,yz), yz (Pa)
    int material = -1;             ///< slot in `BuildPlan::materials`; −1 = unknown (DM1 a)
};

/// The slot of a material in `plan.materials`; −1 = not there.
[[nodiscard]] inline int materialSlot(const BuildPlan& plan, const Material* m)
{
    if (m == nullptr || plan.materials.empty()) return -1;
    const auto slot = m - plan.materials.data();
    return slot >= 0 && slot < static_cast<std::ptrdiff_t>(plan.materials.size()) ? static_cast<int>(slot) : -1;
}

/// The in-plane stiffness and the transverse shear of a material, rotated by `angleDegrees` against
/// the x axis (the grain = axis 1). Formulas from R. M. Jones, *Mechanics of
/// Composite Materials* (Q̄ of the lamina).
[[nodiscard]] inline Stiffness rotated(const Material& material, double angleDegrees)
{
    const Material m = completed(material);
    const double nu21 = m.nuxy * m.ey / m.ex;
    const double denominator = 1.0 - m.nuxy * nu21;
    const double q11 = m.ex / denominator, q22 = m.ey / denominator, q12 = m.nuxy * m.ey / denominator, q66 = m.gxy;
    const double w = angleDegrees * std::numbers::pi / 180.0;
    const double c = std::cos(w), s = std::sin(w);
    const double c2 = c * c, s2 = s * s, c4 = c2 * c2, s4 = s2 * s2, sc = s * c;
    Stiffness st;
    st.rho = m.density;
    st.q[0] = q11 * c4 + 2.0 * (q12 + 2.0 * q66) * s2 * c2 + q22 * s4;                     // 11
    st.q[1] = (q11 + q22 - 4.0 * q66) * s2 * c2 + q12 * (s4 + c4);                          // 12
    st.q[2] = (q11 - q12 - 2.0 * q66) * sc * c2 + (q12 - q22 + 2.0 * q66) * sc * s2;        // 16
    st.q[3] = q11 * s4 + 2.0 * (q12 + 2.0 * q66) * s2 * c2 + q22 * c4;                     // 22
    st.q[4] = (q11 - q12 - 2.0 * q66) * sc * s2 + (q12 - q22 + 2.0 * q66) * sc * c2;        // 26
    st.q[5] = (q11 + q22 - 2.0 * q12 - 2.0 * q66) * s2 * c2 + q66 * (s4 + c4);             // 66
    // Ḡ = R diag(G13, G23) Rᵀ, R the rotation by w
    st.g[0] = m.gxz * c2 + m.gyz * s2;
    st.g[1] = (m.gxz - m.gyz) * sc;
    st.g[2] = m.gxz * s2 + m.gyz * c2;
    return st;
}

/// Where a point lies on a bar: height and direction there; `isOnRib` = within its width.
struct OnRib
{
    bool isOnRib = false;
    double height = 0.0;
    double directionDegrees = 0.0;
};

[[nodiscard]] inline OnRib onRib(const Rib& l, Point2 p)
{
    OnRib best;
    double bestDistance = std::numeric_limits<double>::infinity();
    for (std::size_t k = 0; k + 1 < l.line.size(); ++k)
    {
        const Point2 a = l.line[k], b = l.line[k + 1];
        const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
        if (l2 <= 0.0) continue;
        const double t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l2, 0.0, 1.0);
        const double d = std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
        if (d >= bestDistance) continue;
        const double width = l.width[k] + t * (l.width[k + 1] - l.width[k]);
        bestDistance = d;
        best.isOnRib = d <= width / 2.0;
        best.height = l.height[k] + t * (l.height[k + 1] - l.height[k]);
        best.directionDegrees = std::atan2(dy, dx) * 180.0 / std::numbers::pi;
    }
    return best;
}

/// What the plate carries at point `p`: on a bridge its material with the grain
/// along the bridge, on a rib likewise, otherwise the plate with its grain; the
/// thickness is that of the plate plus the height of the bar (the bridge takes precedence). If several
/// bars lie on top of each other at `p`, `plan.ribStacking` decides (KQ31-1 a): only the first counts, or
/// the heights of all add up with material and direction of the first.
[[nodiscard]] inline Stiffness stiffnessAt(const BuildPlan& plan, Point2 p)
{
    const double plate = plan.plate.thicknessAt(p);
    const bool addUp = plan.ribStacking == RibStacking::Add;
    bool found = false;
    Stiffness s;
    for (const auto* ribList : {&plan.bridges, &plan.ribs})
    {
        for (const Rib& l : *ribList)
        {
            const OnRib a = onRib(l, p);
            if (!a.isOnRib) continue;
            const Material* m = findMaterial(plan, l.material);
            if (!m) continue;
            if (found)
            {
                s.h += a.height;
                continue;
            }
            s = rotated(*m, a.directionDegrees);
            s.h = plate + a.height;
            s.material = materialSlot(plan, m);
            if (!addUp) return s;
            found = true;
        }
    }
    if (found) return s;
    const Material* m = findMaterial(plan, plan.plate.material);
    s = m ? rotated(*m, plan.plate.grainAngleDegrees) : Stiffness{};
    s.h = plate;
    s.material = materialSlot(plan, m);
    return s;
}

/// Two bars that overlap (KQ31-1 a): `top` is the first one of the build plan at that position (bridges
/// before ribs), `bottom` another one there. With `OnlyFirst`, `volumeM3` is missing from the calculation, with
/// `Add` it counts with the material of `top`.
struct Overlay
{
    std::string top;
    std::string bottom;
    double area = 0.0;  ///< m² on which both lie
    double volumeM3 = 0.0;  ///< m³ of `bottom` on this area
    bool sameMaterial = true;

    [[nodiscard]] bool operator==(const Overlay&) const = default;
};

/// Where bars lie on top of each other in the build plan: every bar is sampled along its line (`longitudinal`
/// metres along, `transverse` metres across); counted is where it is the first one and another bar with a height
/// lies there. Empty = no bar lies on another. The areas are accurate to the grid.
[[nodiscard]] inline std::vector<Overlay> overlays(const BuildPlan& plan, double longitudinal = 0.002, double transverse = 0.001)
{
    std::vector<const Rib*> all;
    for (const auto* ribList : {&plan.bridges, &plan.ribs})
        for (const Rib& l : *ribList)
            if (l.height.size() == l.line.size() && l.width.size() == l.line.size()) all.push_back(&l);
    std::vector<Overlay> out;
    if (longitudinal <= 0.0 || transverse <= 0.0) return out;
    const double cellArea = longitudinal * transverse;
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        const Rib& l = *all[i];
        std::vector<Overlay> pairs(all.size());
        for (std::size_t k = 0; k + 1 < l.line.size(); ++k)
        {
            const Point2 a = l.line[k], b = l.line[k + 1];
            const double longLength = std::hypot(b.x - a.x, b.y - a.y);
            if (longLength <= 0.0) continue;
            const double ex = (b.x - a.x) / longLength, ey = (b.y - a.y) / longLength;
            for (double s = longitudinal / 2.0; s < longLength; s += longitudinal)
            {
                const double w = l.width[k] + s / longLength * (l.width[k + 1] - l.width[k]);
                for (double q = -w / 2.0 + transverse / 2.0; q < w / 2.0; q += transverse)
                {
                    const Point2 p{a.x + s * ex - q * ey, a.y + s * ey + q * ex};
                    // only where `l` itself applies here (nearest piece of its line) and no earlier one lies before it
                    if (!onRib(l, p).isOnRib) continue;
                    bool covered = false;
                    for (std::size_t v = 0; v < i && !covered; ++v) covered = onRib(*all[v], p).isOnRib;
                    if (covered) continue;
                    for (std::size_t j = i + 1; j < all.size(); ++j)
                    {
                        const OnRib u = onRib(*all[j], p);
                        if (!u.isOnRib || u.height <= 0.0) continue;
                        pairs[j].area += cellArea;
                        pairs[j].volumeM3 += cellArea * u.height;
                    }
                }
            }
        }
        for (std::size_t j = i + 1; j < all.size(); ++j)
        {
            if (pairs[j].area <= 0.0) continue;
            pairs[j].top = l.name;
            pairs[j].bottom = all[j]->name;
            pairs[j].sameMaterial = l.material == all[j]->material;
            out.push_back(std::move(pairs[j]));
        }
    }
    return out;
}

// --- Integration -----------------------------------------------------------------

/// Gauss-Legendre on [0, 1]: positions and weights, n points (Newton on P_n).
[[nodiscard]] inline std::vector<std::pair<double, double>> gaussLegendre01(int n)
{
    std::vector<std::pair<double, double>> out;
    for (int i = 1; i <= n; ++i)
    {
        double x = std::cos(std::numbers::pi * (i - 0.25) / (n + 0.5));
        double dp = 0.0;
        for (int it = 0; it < 100; ++it)
        {
            double p0 = 1.0, p1 = x;
            for (int k = 2; k <= n; ++k)
            {
                const double p2 = ((2.0 * k - 1.0) * x * p1 - (k - 1.0) * p0) / k;
                p0 = p1;
                p1 = p2;
            }
            if (n == 1) p0 = 1.0;
            dp = n * (x * p1 - p0) / (x * x - 1.0);
            const double dx = p1 / dp;
            x -= dx;
            if (std::abs(dx) < 1e-15) break;
        }
        out.push_back({(1.0 + x) / 2.0, 1.0 / ((1.0 - x * x) * dp * dp)});  // weight on [0,1]: 2/(…)/2
    }
    return out;
}

/// Points (ξ, η, weight) on the reference triangle (0,0), (1,0), (0,1) — Gauss on the
/// collapsed square; exact for polynomials up to degree 2n − 2.
[[nodiscard]] inline std::vector<std::array<double, 3>> trianglePoints(int n)
{
    const auto g = gaussLegendre01(n);
    std::vector<std::array<double, 3>> out;
    for (const auto& [u, wu] : g)
        for (const auto& [v, wv] : g) out.push_back({u, v * (1.0 - u), wu * wv * (1.0 - u)});
    return out;
}

// --- elements ----------------------------------------------------------------------

/// The small interface for the design of an element (EL1 a). The nodes of an
/// element in fixed order: first the three corners, then per edge (0–1, 1–2, 2–0)
/// its inner nodes from the first to the second corner, then those in the interior.
class PlateElement
{
public:
    virtual ~PlateElement() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual int order() const = 0;
    /// Nodes per edge without the corners, and in the interior.
    [[nodiscard]] int nodesPerEdge() const { return order() - 1; }
    [[nodiscard]] int innerNodes() const { return (order() - 1) * (order() - 2) / 2; }
    [[nodiscard]] int nodes() const { return 3 + 3 * nodesPerEdge() + innerNodes(); }
    /// Position of the nodes in reference coordinates (ξ, η), in the order above.
    [[nodiscard]] virtual std::vector<std::array<double, 2>> placement() const = 0;
    /// The shape functions and their derivatives with respect to ξ and η at (ξ, η), per node in the order above.
    virtual void basis(double xi, double eta, std::vector<double>& n, std::vector<double>& dxi, std::vector<double>& deta) const = 0;
    /// Element stiffness and mass (each (3·nodes())², row by row; quantities per node
    /// w, φx, φy) of a triangle with these corners; `stiffness` provides the material at
    /// a point. Returns the mass ∫ρh of the element.
    virtual double matrices(const std::array<Point2, 3>& corners, const std::function<Stiffness(Point2)>& stiffness,
                            std::vector<double>& k, std::vector<double>& m) const = 0;
    /// The integration points of `matrices` in the reference triangle: (ξ, η, weight).
    [[nodiscard]] virtual const std::vector<std::array<double, 3>>& integrationPoints() const = 0;
};

/// Lagrange triangle of order k (1 … 6) for w, φx and φy (EL1 a).
class LagrangeTriangle final : public PlateElement
{
public:
    explicit LagrangeTriangle(int order) : m_k(std::clamp(order, 1, 6))
    {
        // the nodes as a multi-index (a, b, c), a + b + c = k, in the order of the interface
        const int k = m_k;
        m_index = {{k, 0, 0}, {0, k, 0}, {0, 0, k}};
        for (int i = 1; i < k; ++i) m_index.push_back({k - i, i, 0});  // edge 0–1
        for (int i = 1; i < k; ++i) m_index.push_back({0, k - i, i});  // edge 1–2
        for (int i = 1; i < k; ++i) m_index.push_back({i, 0, k - i});  // edge 2–0
        for (int b = 1; b < k; ++b)
            for (int c = 1; b + c < k; ++c) m_index.push_back({k - b - c, b, c});
        m_points = trianglePoints(k + 2);
    }

    [[nodiscard]] std::string name() const override { return "Lagrange P" + std::to_string(m_k); }
    [[nodiscard]] int order() const override { return m_k; }

    [[nodiscard]] std::vector<std::array<double, 2>> placement() const override
    {
        std::vector<std::array<double, 2>> out;
        for (const auto& i : m_index) out.push_back({static_cast<double>(i[1]) / m_k, static_cast<double>(i[2]) / m_k});
        return out;
    }

    void basis(double xi, double eta, std::vector<double>& n, std::vector<double>& dxi, std::vector<double>& deta) const override
    {
        const double l[3] = {1.0 - xi - eta, xi, eta};
        const double dl[3][2] = {{-1.0, -1.0}, {1.0, 0.0}, {0.0, 1.0}};
        const std::size_t z = m_index.size();
        n.assign(z, 0.0);
        dxi.assign(z, 0.0);
        deta.assign(z, 0.0);
        for (std::size_t i = 0; i < z; ++i)
        {
            double f[3], df[3];
            for (int r = 0; r < 3; ++r) factor(m_index[i][r], l[r], f[r], df[r]);
            n[i] = f[0] * f[1] * f[2];
            for (int r = 0; r < 3; ++r)
            {
                const double rest = f[(r + 1) % 3] * f[(r + 2) % 3];
                dxi[i] += df[r] * dl[r][0] * rest;
                deta[i] += df[r] * dl[r][1] * rest;
            }
        }
    }

    double matrices(const std::array<Point2, 3>& e, const std::function<Stiffness(Point2)>& stiffness, std::vector<double>& k,
                    std::vector<double>& m) const override
    {
        const int nk = nodes(), nd = 3 * nk;
        k.assign(static_cast<std::size_t>(nd) * nd, 0.0);
        m.assign(static_cast<std::size_t>(nd) * nd, 0.0);
        // affine: x = e0 + J (ξ, η)
        const double j11 = e[1].x - e[0].x, j12 = e[2].x - e[0].x, j21 = e[1].y - e[0].y, j22 = e[2].y - e[0].y;
        const double det = j11 * j22 - j12 * j21;
        const double i11 = j22 / det, i12 = -j12 / det, i21 = -j21 / det, i22 = j11 / det;  // J⁻¹
        std::vector<double> n, dxi, deta, nx(static_cast<std::size_t>(nk)), ny(static_cast<std::size_t>(nk));
        double mass = 0.0;
        for (const auto& [xi, eta, gw] : m_points)
        {
            basis(xi, eta, n, dxi, deta);
            for (int i = 0; i < nk; ++i)
            {
                nx[i] = dxi[i] * i11 + deta[i] * i21;  // ∂N/∂x = ∂N/∂ξ·∂ξ/∂x + ∂N/∂η·∂η/∂x
                ny[i] = dxi[i] * i12 + deta[i] * i22;
            }
            const Point2 p{e[0].x + j11 * xi + j12 * eta, e[0].y + j21 * xi + j22 * eta};
            const Stiffness s = stiffness(p);
            const double w = gw * std::abs(det);
            const double h3 = s.h * s.h * s.h / 12.0;
            const double d11 = h3 * s.q[0], d12 = h3 * s.q[1], d16 = h3 * s.q[2], d22 = h3 * s.q[3], d26 = h3 * s.q[4], d66 = h3 * s.q[5];
            const double s11 = kShearCorrection * s.h * s.g[0], s12 = kShearCorrection * s.h * s.g[1], s22 = kShearCorrection * s.h * s.g[2];
            const double mw = s.rho * s.h, mr = s.rho * h3;
            mass += mw * w;
            for (int a = 0; a < nk; ++a)
            {
                // B columns of node a: curvature (κ1, κ2, κ6) and shear (γx, γy) per quantity (w, φx, φy)
                const double ka[3][3] = {{0.0, nx[a], 0.0}, {0.0, 0.0, ny[a]}, {0.0, ny[a], nx[a]}};
                const double ga[2][3] = {{nx[a], -n[a], 0.0}, {ny[a], 0.0, -n[a]}};
                for (int b = 0; b < nk; ++b)
                {
                    const double kb[3][3] = {{0.0, nx[b], 0.0}, {0.0, 0.0, ny[b]}, {0.0, ny[b], nx[b]}};
                    const double gb[2][3] = {{nx[b], -n[b], 0.0}, {ny[b], 0.0, -n[b]}};
                    for (int u = 0; u < 3; ++u)
                    {
                        // D·κ_b(v) and S·γ_b(v) row by row
                        for (int v = 0; v < 3; ++v)
                        {
                            const double db0 = d11 * kb[0][v] + d12 * kb[1][v] + d16 * kb[2][v];
                            const double db1 = d12 * kb[0][v] + d22 * kb[1][v] + d26 * kb[2][v];
                            const double db2 = d16 * kb[0][v] + d26 * kb[1][v] + d66 * kb[2][v];
                            const double sb0 = s11 * gb[0][v] + s12 * gb[1][v];
                            const double sb1 = s12 * gb[0][v] + s22 * gb[1][v];
                            const double value = ka[0][u] * db0 + ka[1][u] * db1 + ka[2][u] * db2 + ga[0][u] * sb0 + ga[1][u] * sb1;
                            k[static_cast<std::size_t>(3 * a + u) * nd + 3 * b + v] += w * value;
                        }
                    }
                    const double nn = n[a] * n[b] * w;
                    m[static_cast<std::size_t>(3 * a) * nd + 3 * b] += mw * nn;
                    m[static_cast<std::size_t>(3 * a + 1) * nd + 3 * b + 1] += mr * nn;
                    m[static_cast<std::size_t>(3 * a + 2) * nd + 3 * b + 2] += mr * nn;
                }
            }
        }
        return mass;
    }

    [[nodiscard]] const std::vector<std::array<double, 3>>& integrationPoints() const override { return m_points; }

private:
    /// f(L) = Π_{m<a} (kL − m)/(m + 1) and f'(L).
    void factor(int a, double l, double& f, double& df) const
    {
        f = 1.0;
        df = 0.0;
        for (int mm = 0; mm < a; ++mm)
        {
            const double g = (m_k * l - mm) / (mm + 1.0);
            const double dg = m_k / (mm + 1.0);
            df = df * g + f * dg;
            f *= g;
        }
    }

    int m_k;
    std::vector<std::array<int, 3>> m_index;
    std::vector<std::array<double, 3>> m_points;
};

// --- the system ---------------------------------------------------------------------

enum class SupportType : int
{
    Clamped = 0,       ///< w = φx = φy = 0 on the whole rim
    HingedAxisParallel,  ///< w = 0, rotation along the rim = 0; only axis-parallel rims
    Free,                  ///< nothing held (K then has rigid-body modes; for checks of the evaluation)
    /// w = 0 on the whole rim, both rotations free ("softly hinged"; S197) — for rims in any orientation;
    /// the lower bound to `Clamped` when the rim of a soundboard gives way. So far only as a probe in the tool.
    Supported,
};

/// Stiffness and mass of the plate, only the free unknowns.
struct PlateSystem
{
    std::string element;              ///< name of the design
    int order = 0;
    std::vector<Point2> nodes;       ///< all nodes of the system (corners, edges, interior)
    std::vector<int> free;            ///< per unknown (3 per node: w, φx, φy) its slot in K and M; −1 = held
    /// per triangle of the mesh (same order) its nodes in the order of `PlateElement` —
    /// the first three are the corners
    std::vector<std::vector<int>> elements;
    SparseMatrix k, m;
    double mass = 0.0;               ///< ∫ ρh over the whole plate, kg
    std::string errorText;
};

/// The springs of a rim section (KQ20 a): against w in N/m², against the rotation about the rim line in N.
struct RimSprings
{
    double displacement = 0.0;
    double rotation = 0.0;
};

/// Gauss-Legendre on [0, 1]: `count` points (place, weight), exact up to degree 2·count − 1.
[[nodiscard]] inline std::vector<std::array<double, 2>> gaussOnStretch(int count)
{
    std::vector<std::array<double, 2>> out;
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < count; ++i)
    {
        double x = std::cos(pi * (i + 0.75) / (count + 0.5));  // start value of the zero of P_count on [−1, 1]
        double dp = 1.0;
        for (int step = 0; step < 50; ++step)
        {
            double p0 = 1.0, p1 = x;
            for (int n = 2; n <= count; ++n)
            {
                const double p2 = ((2.0 * n - 1.0) * x * p1 - (n - 1.0) * p0) / n;
                p0 = p1;
                p1 = p2;
            }
            dp = count * (x * p1 - p0) / (x * x - 1.0);
            const double dx = p1 / dp;
            x -= dx;
            if (std::abs(dx) < 1e-15) break;
        }
        out.push_back({0.5 * (x + 1.0), 1.0 / ((1.0 - x * x) * dp * dp)});
    }
    return out;
}

/// Builds K and M of a plate on a mesh. `stiffness` provides the material per point.
///
/// `torsionSpringAtRim` (KQ18 a, S198): torsion spring per length of rim in N (= N m/rad per m) at the place on the
/// rim, against the rotation about the rim line (φ_n = φ_x n_x + φ_y n_y): K gets ∫ k_d φ_n² ds over the outer rim. It
/// acts where the support leaves the rotations free (`Supported`, `Free`): 0 is then the supported rim, a
/// very large spring approaches `Clamped`. Empty = no spring. The rim of a hole carries none.
///
/// `sectionAtRim` (KQ20 a, S198): queried per rim edge with its center; if it returns springs, the edge belongs to
/// a section with its own support — its displacement is not held, K gets ∫ k_w w² ds + ∫ k_d φ_n² ds.
/// A node that also lies on a rim edge outside the sections is held like that edge. Empty = no
/// sections.
[[nodiscard]] inline PlateSystem buildSystem(const Mesh& mesh, const PlateElement& element,
                                              const std::function<Stiffness(Point2)>& stiffness, SupportType supportType,
                                              const std::function<double(Point2)>& torsionSpringAtRim = {},
                                              const std::function<std::optional<RimSprings>(Point2)>& sectionAtRim = {})
{
    PlateSystem sys;
    sys.element = element.name();
    sys.order = element.order();
    if (mesh.triangles.empty())
    {
        sys.errorText = "no triangles";
        return sys;
    }
    const int k = element.order(), perEdge = element.nodesPerEdge(), inner = element.innerNodes(), nk = element.nodes();
    const int nv = static_cast<int>(mesh.nodes.size());

    // count edges: once = rim
    std::map<std::pair<int, int>, int> edges;  // (smaller, larger) → number of triangles
    for (const auto& d : mesh.triangles)
        for (int r = 0; r < 3; ++r) ++edges[{std::min(d[r], d[(r + 1) % 3]), std::max(d[r], d[(r + 1) % 3])}];
    std::map<std::pair<int, int>, int> edgeBase;
    int next = nv;
    for (auto& [edge, count] : edges)
    {
        edgeBase[edge] = next;
        next += perEdge;
    }
    const int innerBase = next;
    const int totalNodes = innerBase + inner * static_cast<int>(mesh.triangles.size());

    // per element the nodes of the system and their position
    sys.nodes.assign(static_cast<std::size_t>(totalNodes), {});
    for (int v = 0; v < nv; ++v) sys.nodes[v] = mesh.nodes[v];
    const auto placement = element.placement();
    std::vector<std::vector<int>> elementNodes(mesh.triangles.size());
    std::vector<char> atRim(static_cast<std::size_t>(totalNodes), 0);
    std::vector<char> rimHorizontal(static_cast<std::size_t>(totalNodes), 0), rimVertical(static_cast<std::size_t>(totalNodes), 0);
    std::vector<std::array<int, 2>> rimEdges;  // (triangle, edge r) of the outer rim — for the torsion spring
    struct SectionEdge
    {
        int triangle = 0, edge = 0;
        RimSprings springs;
    };
    std::vector<SectionEdge> sectionEdges;  // rim edges with their own support (KQ20 a)
    for (std::size_t t = 0; t < mesh.triangles.size(); ++t)
    {
        const auto& d = mesh.triangles[t];
        auto& ek = elementNodes[t];
        ek.assign(d.begin(), d.end());
        for (int r = 0; r < 3; ++r)
        {
            const int a = d[r], b = d[(r + 1) % 3];
            const auto key = std::make_pair(std::min(a, b), std::max(a, b));
            const int basis = edgeBase[key];
            for (int i = 1; i < k; ++i)
                ek.push_back(basis + (a < b ? i - 1 : k - i - 1));  // counted from the smaller node
        }
        for (int i = 0; i < inner; ++i) ek.push_back(innerBase + static_cast<int>(t) * inner + i);
        const Point2 e0 = mesh.nodes[d[0]], e1 = mesh.nodes[d[1]], e2 = mesh.nodes[d[2]];
        for (int i = 0; i < nk; ++i)
        {
            const double xi = placement[i][0], eta = placement[i][1];
            sys.nodes[ek[i]] = {e0.x + (e1.x - e0.x) * xi + (e2.x - e0.x) * eta, e0.y + (e1.y - e0.y) * xi + (e2.y - e0.y) * eta};
        }
        // rim nodes: the corners and edge nodes of an edge that has only one triangle
        for (int r = 0; r < 3; ++r)
        {
            const int a = d[r], b = d[(r + 1) % 3];
            if (edges[{std::min(a, b), std::max(a, b)}] != 1) continue;
            // the rim of a hole is free (KQ7 a): no support holds it
            if (!mesh.holeEdges.empty() &&
                std::binary_search(mesh.holeEdges.begin(), mesh.holeEdges.end(), std::array<int, 2>{std::min(a, b), std::max(a, b)}))
                continue;
            const Point2 pa = mesh.nodes[a], pb = mesh.nodes[b];
            const bool horizontal = std::abs(pa.y - pb.y) <= 1e-12 * (1.0 + std::abs(pa.x - pb.x));
            const bool vertical = std::abs(pa.x - pb.x) <= 1e-12 * (1.0 + std::abs(pa.y - pb.y));
            if (supportType == SupportType::HingedAxisParallel && !horizontal && !vertical)
            {
                sys.errorText = "simply supported needs axis-parallel edges";
                return sys;
            }
            if (sectionAtRim)
            {
                if (const auto springs = sectionAtRim({0.5 * (pa.x + pb.x), 0.5 * (pa.y + pb.y)}))
                {
                    sectionEdges.push_back({static_cast<int>(t), r, *springs});
                    continue;  // not held; a node that also lies on the remaining rim is held there
                }
            }
            rimEdges.push_back({static_cast<int>(t), r});
            std::vector<int> onEdge = {a, b};
            for (int i = 0; i < perEdge; ++i) onEdge.push_back(ek[3 + r * perEdge + i]);
            for (const int q : onEdge)
            {
                atRim[q] = 1;
                if (horizontal) rimHorizontal[q] = 1;
                if (vertical) rimVertical[q] = 1;
            }
        }
    }

    // free unknowns
    sys.free.assign(static_cast<std::size_t>(3 * totalNodes), -1);
    int freeCount = 0;
    for (int q = 0; q < totalNodes; ++q)
    {
        for (int g = 0; g < 3; ++g)
        {
            bool held = false;
            if (atRim[q] && supportType != SupportType::Free)
            {
                if (supportType == SupportType::Clamped) held = true;
                else if (supportType == SupportType::Supported) held = (g == 0);  // only w, both rotations free
                else if (g == 0) held = true;                       // w
                else if (g == 1 && rimHorizontal[q]) held = true;   // φx along a horizontal rim
                else if (g == 2 && rimVertical[q]) held = true;   // φy along a vertical rim
            }
            if (!held) sys.free[static_cast<std::size_t>(3 * q + g)] = freeCount++;
        }
    }

    // pattern
    {
        std::vector<std::vector<int>> rows(static_cast<std::size_t>(freeCount));
        for (const auto& ek : elementNodes)
        {
            std::vector<int> f;
            for (const int q : ek)
                for (int g = 0; g < 3; ++g)
                    if (const int i = sys.free[static_cast<std::size_t>(3 * q + g)]; i >= 0) f.push_back(i);
            for (const int i : f)
                for (const int j : f)
                    if (j >= i) rows[static_cast<std::size_t>(i)].push_back(j);
        }
        std::vector<std::vector<int>> copy = rows;
        sys.k.setPattern(freeCount, rows);
        sys.m.setPattern(freeCount, copy);
    }

    // values
    std::vector<double> ke, me;
    for (std::size_t t = 0; t < mesh.triangles.size(); ++t)
    {
        const auto& d = mesh.triangles[t];
        sys.mass += element.matrices({mesh.nodes[d[0]], mesh.nodes[d[1]], mesh.nodes[d[2]]}, stiffness, ke, me);
        const auto& ek = elementNodes[t];
        const int nd = 3 * nk;
        for (int a = 0; a < nd; ++a)
        {
            const int i = sys.free[static_cast<std::size_t>(3 * ek[a / 3] + a % 3)];
            if (i < 0) continue;
            for (int b = 0; b < nd; ++b)
            {
                const int j = sys.free[static_cast<std::size_t>(3 * ek[b / 3] + b % 3)];
                if (j < i) continue;
                sys.k.add(i, j, ke[static_cast<std::size_t>(a) * nd + b]);
                sys.m.add(i, j, me[static_cast<std::size_t>(a) * nd + b]);
            }
        }
    }
    // the torsion spring at the outer rim (KQ18 a): ∫ k_d φ_n² ds per rim edge, with the shape functions of the element
    if (torsionSpringAtRim)
    {
        const double corner[3][2] = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}};
        const auto points = gaussOnStretch(k + 2);
        std::vector<double> n, dxi, deta;
        for (const auto& [t, r] : rimEdges)
        {
            const auto& d = mesh.triangles[static_cast<std::size_t>(t)];
            const auto& ek = elementNodes[static_cast<std::size_t>(t)];
            const Point2 pa = mesh.nodes[d[r]], pb = mesh.nodes[d[(r + 1) % 3]];
            const double longLength = std::hypot(pb.x - pa.x, pb.y - pa.y);
            if (longLength <= 0.0) continue;
            const double normal[2] = {(pb.y - pa.y) / longLength, -(pb.x - pa.x) / longLength};
            for (const auto& [s, weight] : points)
            {
                const double xi = corner[r][0] + (corner[(r + 1) % 3][0] - corner[r][0]) * s;
                const double eta = corner[r][1] + (corner[(r + 1) % 3][1] - corner[r][1]) * s;
                element.basis(xi, eta, n, dxi, deta);
                const double spring = torsionSpringAtRim({pa.x + (pb.x - pa.x) * s, pa.y + (pb.y - pa.y) * s});
                if (!(spring > 0.0)) continue;
                const double w = spring * weight * longLength;
                for (int a = 0; a < nk; ++a)
                {
                    if (n[a] == 0.0) continue;
                    for (int u = 0; u < 2; ++u)
                    {
                        const int i = sys.free[static_cast<std::size_t>(3 * ek[a] + 1 + u)];
                        if (i < 0) continue;
                        for (int b = 0; b < nk; ++b)
                            for (int v = 0; v < 2; ++v)
                            {
                                const int j = sys.free[static_cast<std::size_t>(3 * ek[b] + 1 + v)];
                                if (j < i) continue;
                                sys.k.add(i, j, w * n[a] * normal[u] * n[b] * normal[v]);
                            }
                    }
                }
            }
        }
    }
    // the sections of the rim (KQ20 a): ∫ k_w w² ds + ∫ k_d φ_n² ds per edge
    if (!sectionEdges.empty())
    {
        const double corner[3][2] = {{0.0, 0.0}, {1.0, 0.0}, {0.0, 1.0}};
        const auto points = gaussOnStretch(k + 2);
        std::vector<double> n, dxi, deta;
        for (const SectionEdge& ak : sectionEdges)
        {
            const int r = ak.edge;
            const auto& d = mesh.triangles[static_cast<std::size_t>(ak.triangle)];
            const auto& ek = elementNodes[static_cast<std::size_t>(ak.triangle)];
            const Point2 pa = mesh.nodes[d[r]], pb = mesh.nodes[d[(r + 1) % 3]];
            const double longLength = std::hypot(pb.x - pa.x, pb.y - pa.y);
            if (longLength <= 0.0) continue;
            const double normal[2] = {(pb.y - pa.y) / longLength, -(pb.x - pa.x) / longLength};
            for (const auto& [s, weight] : points)
            {
                const double xi = corner[r][0] + (corner[(r + 1) % 3][0] - corner[r][0]) * s;
                const double eta = corner[r][1] + (corner[(r + 1) % 3][1] - corner[r][1]) * s;
                element.basis(xi, eta, n, dxi, deta);
                const double ww = ak.springs.displacement * weight * longLength, wd = ak.springs.rotation * weight * longLength;
                for (int a = 0; a < nk; ++a)
                {
                    if (n[a] == 0.0) continue;
                    if (ww > 0.0)
                    {
                        const int i = sys.free[static_cast<std::size_t>(3 * ek[a])];
                        if (i >= 0)
                            for (int b = 0; b < nk; ++b)
                            {
                                const int j = sys.free[static_cast<std::size_t>(3 * ek[b])];
                                if (j >= i) sys.k.add(i, j, ww * n[a] * n[b]);
                            }
                    }
                    if (!(wd > 0.0)) continue;
                    for (int u = 0; u < 2; ++u)
                    {
                        const int i = sys.free[static_cast<std::size_t>(3 * ek[a] + 1 + u)];
                        if (i < 0) continue;
                        for (int b = 0; b < nk; ++b)
                            for (int v = 0; v < 2; ++v)
                            {
                                const int j = sys.free[static_cast<std::size_t>(3 * ek[b] + 1 + v)];
                                if (j < i) continue;
                                sys.k.add(i, j, wd * n[a] * normal[u] * n[b] * normal[v]);
                            }
                    }
                }
            }
        }
    }
    sys.elements = std::move(elementNodes);
    return sys;
}

// --- a point in the system -----------------------------------------------------------

/// Where a point lies in the system: which free unknowns w carry it with which weight.
struct Sampling
{
    int element = -1;            ///< −1 = no element
    bool inMesh = false;         ///< false = outside, clamped to the nearest element
    double distance = 0.0;        ///< m, from the point to the mesh (0 inside the mesh)
    std::vector<int> sizes;   ///< slots in K and M (only w, only free ones)
    std::vector<double> weights;
};

/// The position of `p` in the triangle with these corners in reference coordinates (ξ, η).
[[nodiscard]] inline std::array<double, 2> reference(const std::array<Point2, 3>& e, Point2 p)
{
    const double j11 = e[1].x - e[0].x, j12 = e[2].x - e[0].x, j21 = e[1].y - e[0].y, j22 = e[2].y - e[0].y;
    const double det = j11 * j22 - j12 * j21;
    const double dx = p.x - e[0].x, dy = p.y - e[0].y;
    return {(j22 * dx - j12 * dy) / det, (-j21 * dx + j11 * dy) / det};
}

/// How `p` follows from the free unknowns w of the system. If `p` lies in no element, the
/// nearest one applies (the point clamped to its rim; `inMesh` = false, `distance` > 0).
[[nodiscard]] inline Sampling sampling(const PlateSystem& s, const PlateElement& element, Point2 p)
{
    Sampling a;
    double bestDistance = std::numeric_limits<double>::infinity();
    std::array<double, 2> bestXiEta{};
    for (std::size_t t = 0; t < s.elements.size(); ++t)
    {
        const auto& ek = s.elements[t];
        const std::array<Point2, 3> e{s.nodes[ek[0]], s.nodes[ek[1]], s.nodes[ek[2]]};
        auto [xi, eta] = reference(e, p);
        constexpr double kSlack = 1e-12;
        if (xi >= -kSlack && eta >= -kSlack && xi + eta <= 1.0 + kSlack)
        {
            a.element = static_cast<int>(t);
            bestDistance = 0.0;
            bestXiEta = {xi, eta};
            break;
        }
        // clamped into the triangle, then the distance
        xi = std::max(0.0, xi);
        eta = std::max(0.0, eta);
        if (xi + eta > 1.0)
        {
            const double sum = xi + eta;
            xi /= sum;
            eta /= sum;
        }
        const Point2 q{e[0].x + (e[1].x - e[0].x) * xi + (e[2].x - e[0].x) * eta,
                       e[0].y + (e[1].y - e[0].y) * xi + (e[2].y - e[0].y) * eta};
        const double d = std::hypot(q.x - p.x, q.y - p.y);
        if (d < bestDistance)
        {
            bestDistance = d;
            bestXiEta = {xi, eta};
            a.element = static_cast<int>(t);
        }
    }
    if (a.element < 0) return a;
    a.inMesh = bestDistance == 0.0;
    a.distance = bestDistance;
    std::vector<double> n, dxi, deta;
    element.basis(bestXiEta[0], bestXiEta[1], n, dxi, deta);
    const auto& ek = s.elements[static_cast<std::size_t>(a.element)];
    for (std::size_t i = 0; i < ek.size(); ++i)
    {
        const int g = s.free[static_cast<std::size_t>(3 * ek[i])];  // w of the node
        if (g < 0 || n[i] == 0.0) continue;
        a.sizes.push_back(g);
        a.weights.push_back(n[i]);
    }
    return a;
}

/// The value of a shape (numbered like K and M) at the sampled position.
[[nodiscard]] inline double valueAt(const Sampling& a, const std::vector<double>& shape)
{
    double w = 0.0;
    for (std::size_t i = 0; i < a.sizes.size(); ++i) w += a.weights[i] * shape[static_cast<std::size_t>(a.sizes[i])];
    return w;
}

/// Adds point springs to K (KQ46 a, S210): per spring k · N Nᵀ on the w unknowns of the element that contains the
/// point (N = the shape function values there, `sampling`) — the energy ½ k w(p)² with the w of the approximation. A point
/// outside the mesh is taken at the nearest element. The slots already exist in the pattern of K (an element couples
/// all its unknowns). A spring on held unknowns has no effect.
///
/// On a shear-deformable plate (Reissner-Mindlin) a point force causes a displacement beneath it that grows slowly
/// with a finer mesh: the spring becomes a little softer with the mesh. On the meshes of the bodies this is
/// small (the KQ46 test for point springs measures it against the calculation in modal space).
inline void setPointSprings(PlateSystem& s, const PlateElement& element, const std::vector<PointSpring>& springs)
{
    for (const PointSpring& f : springs)
    {
        if (!(f.stiffness > 0.0)) continue;
        const Sampling a = sampling(s, element, f.place);
        for (std::size_t i = 0; i < a.sizes.size(); ++i)
            for (std::size_t j = 0; j < a.sizes.size(); ++j)
                if (a.sizes[j] >= a.sizes[i]) s.k.add(a.sizes[i], a.sizes[j], f.stiffness * a.weights[i] * a.weights[j]);
    }
}

[[nodiscard]] inline PlateSystem buildSystemWithoutPointSprings(const Mesh& mesh, const PlateElement& element, const BuildPlan& plan);

/// K and M of the plate of a build plan, with its rim (`BuildPlan::rim`, KQ18 a): clamped, or held in w
/// with the torsion spring of the build plan; the sections of the rim (KQ20 a) with their own springs; plus
/// the point springs (`BuildPlan::pointSprings`, KQ46 a).
[[nodiscard]] inline PlateSystem buildSystem(const Mesh& mesh, const PlateElement& element, const BuildPlan& plan)
{
    PlateSystem sys = buildSystemWithoutPointSprings(mesh, element, plan);
    if (sys.errorText.empty() && !plan.pointSprings.empty()) setPointSprings(sys, element, plan.pointSprings);
    return sys;
}

/// Like `buildSystem(mesh, element, plan)`, without the point springs — for comparisons and probes.
[[nodiscard]] inline PlateSystem buildSystemWithoutPointSprings(const Mesh& mesh, const PlateElement& element, const BuildPlan& plan)
{
    const auto stiffness = [&plan](Point2 p) { return stiffnessAt(plan, p); };
    std::function<std::optional<RimSprings>(Point2)> section;
    if (!plan.rim.sections.empty())
        section = [&plan](Point2 center) -> std::optional<RimSprings> {
            const RimSection* a = sectionOfEdge(plan.rim, nearestOutlineEdge(plan.plate.outline, center));
            if (a == nullptr) return std::nullopt;
            return RimSprings{a->translationSpring, a->torsionSpring};
        };
    if (!plan.rim.isElastic()) return buildSystem(mesh, element, stiffness, SupportType::Clamped, {}, section);
    const double spring = plan.rim.torsionSpring;
    return buildSystem(mesh, element, stiffness, SupportType::Supported,
                      spring > 0.0 ? std::function<double(Point2)>([spring](Point2) { return spring; }) : std::function<double(Point2)>(),
                      section);
}

}  // namespace lumi::body
