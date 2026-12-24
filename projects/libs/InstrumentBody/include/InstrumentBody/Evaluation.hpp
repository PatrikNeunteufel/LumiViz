/**
 * @file Evaluation.hpp
 * @brief What the body carries per mode: the value of the shape at every bridge point, the
 *        damping and, per listening point, the radiation weight after Rayleigh
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S146–S148: KB1 a, BM6 a,
 *        PL31c-5 a; stage 31c-5b)
 *
 * **At the bridge point** the value φ(x) of the shape (displacement w, normalized with respect to M, 1/√kg): the
 * modal mass there is 1/φ², the sign tells how two bridge points move relative to each other.
 * Computed via the shape functions of the element that contains the point (`sampling`).
 *
 * **Damping** per material by its share of the strain energy (DM1 a, `StrainEnergy.hpp`);
 * a material without its own loss factor — and every one if no shares are computed — follows
 * the law of the body, modal as in Chabassier, Joly & Chaigne 2013 eq. 17 (Ẍ + α(f) Ẋ + (2πf)² X = F),
 * α(f) = a f² + b f + c in 1/s with f in Hz, a, b, c from RT-0425 eq. 1. Read as a polynomial in f:
 * this way the loss factor η = α/(2πf) hits the measured 1–3 % (read in ω the same numbers would
 * give 8–70 %). The form αλ + β√λ + γ in λ = ω² is found in Chabassier, Duruflé & Joly 2015
 * part 2, p. 6.
 *
 * **Radiation** after Rayleigh, the plate in a baffle (BM6 a): pressure at the listening point
 * p(t) = ρa/(2π) ∫ ẅ(x, t − R/c)/R dS. For mode n with w = φ q, p = q̈ · G, with
 * G = ρa/(2π) ∫ φ e^{−iωR/c}/R dS at its frequency — over the narrow bandwidth of a mode
 * the integral hardly changes (PL31c-5 a). Unit √kg/m² (Pa per modal acceleration).
 * Integrated over the Gauss points of all elements (k + 1 per direction); R from the mid-surface
 * of the plate (z = 0) to the listening point. Air from RT-0425 §2.2.
 *
 * Pure C++ without Qt and without any third-party library.
 */
#pragma once

#include "InstrumentBody/BuildPlan.hpp"
#include "InstrumentBody/EigenSolver.hpp"
#include "InstrumentBody/Plate.hpp"
#include "InstrumentBody/StrainEnergy.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <numbers>
#include <utility>
#include <vector>

namespace lumi::body
{

/// The air (RT-0425 §2.2).
struct Air
{
    double density = 1.29;   ///< kg/m³
    double speedOfSound = 340.0;  ///< m/s

    [[nodiscard]] bool operator==(const Air&) const = default;
};

// `Damping` (the law α(f) = a f² + b f + c) has been in the build plan since HU4-1 a (S160): `BuildPlan.hpp`.

/// The loss factor of a mode from its shares of the strain energy per material (DM1 a):
/// a material with its own loss factor (> 0) carries that, one without (0) the law of the
/// body. Computed as η = η_law + Σ_{η_m > 0} a_m (η_m − η_law) — without own
/// loss factors exactly the law, bit for bit. Likewise without shares.
[[nodiscard]] inline double lossFactorFromShares(const Damping& law, double frequencyHz, const std::vector<double>& shares,
                                                     const std::vector<double>& materialLoss)
{
    const double eta = law.lossFactor(frequencyHz);
    double out = eta;
    for (std::size_t m = 0; m < shares.size() && m < materialLoss.size(); ++m)
        if (materialLoss[m] > 0.0) out += shares[m] * (materialLoss[m] - eta);
    return out;
}

// `Sampling`, `reference`, `sampling` and `valueAt` have been in `Plate.hpp` since KQ46 a (S210): the point springs
// of the build plan need them too.

/// What the body carries per mode (KB1 a).
struct ModeInBody
{
    double frequencyHz = 0.0;
    double lossFactor = 0.0;                      ///< η
    double airShare = 0.0;                         ///< share of the kinetic energy in the air (F-K1 a); 0 = without a
                                                   ///< cavity
    /// Of that, the share of the air along the tube (KQ59 a, KQ63 a, S215); 0 = a single pressure. The rest of
    /// `airShare` is the air in the holes and openings. Since version 7 of the body file stored there as `tubeShare`.
    double tubeShare = 0.0;
    /// The loss factor the air gives the mode (KQ71 a, S218): η = (1 − airShare) · η of the plate + airLoss.
    /// Since version 8 of the body file stored there as `airLoss`; 0 = without a cavity.
    double airLoss = 0.0;
    std::vector<double> materialShare;            ///< U_m / U per material (order of the build plan), DM1 a; empty =
                                                  ///< not computed
    /// Share of the strain energy in the point springs (KQ49 a, S210), 0 … 1; 0 = no springs. Since version 6
    /// of the body file stored there as `springShare` (KQ53 a, S211). `materialShare` stays normalized to the materials
    /// (sum 1).
    double springShare = 0.0;
    std::vector<double> atBridgePoint;                 ///< φ per bridge point (order of the build plan), 1/√kg
    std::vector<std::complex<double>> radiation;  ///< G per listening point (order of the build plan), √kg/m²
    /// KQ35-2 a (S206): the direction in which the mode moves the bridge — angle against the normal of the top plate in
    /// degrees, in the plane transverse to the strings; 0 = perpendicular (every body from a build plan), ±90 = only
    /// parallel to the top plate. `atBridgePoint` is the shape value along this direction: perpendicular φ·cos,
    /// parallel φ·sin.
    double bridgeAngleDegrees = 0.0;

    /// The shape value perpendicular to the top plate at bridge point `i` — what a force perpendicular to the top plate
    /// excites. At angle 0 bit for bit `atBridgePoint[i]`.
    [[nodiscard]] double verticalAt(std::size_t i) const
    {
        return bridgeAngleDegrees == 0.0 ? atBridgePoint[i] : atBridgePoint[i] * std::cos(bridgeAngleDegrees * std::numbers::pi / 180.0);
    }
    /// The shape value parallel to the top plate (transverse to the strings) at bridge point `i`.
    [[nodiscard]] double parallelAt(std::size_t i) const
    {
        return bridgeAngleDegrees == 0.0 ? 0.0 : atBridgePoint[i] * std::sin(bridgeAngleDegrees * std::numbers::pi / 180.0);
    }

    [[nodiscard]] bool operator==(const ModeInBody&) const = default;
};

/// Prepares the evaluation once (sampling of the bridge points, Gauss points with their distance
/// to every listening point) and then evaluates every mode. With `energy` (DM1 a) every mode gets its
/// shares of the strain energy per material and from them its loss factor
/// (`lossFactorFromShares` with `materialLoss` per material, 0 = the law).
class Evaluation
{
public:
    /// With `backSide.an()` and an outline (that of the plate) every Gauss point additionally carries the
    /// back side: path to the nearest rim point, twice the rim depth, then to the listening point; reversed
    /// sign, shadowed in `values` above `shadowHz` (HU4 a). Without it as before, bit for bit.
    Evaluation(const PlateSystem& s, const PlateElement& element, const std::vector<BridgePoint>& bridgePoints,
               const std::vector<ListeningPoint>& listeningPoints, Air air = {}, Damping damping = {},
               const DeformationEnergy* energy = nullptr, std::vector<double> materialLoss = {},
               const std::vector<Point2>& outline = {}, BackSide backSide = {})
        : m_air(air), m_damping(damping), m_energy(energy), m_materialLoss(std::move(materialLoss)),
          m_nk(element.nodes()), m_backSide(backSide), m_hasBack(backSide.on() && outline.size() >= 3)
    {
        for (const BridgePoint& sp : bridgePoints) m_bridge.push_back(sampling(s, element, sp.place));

        // Gauss points: per point the w unknowns of the nodes (−1 = held) and their shape function values
        const auto points = trianglePoints(element.order() + 1);
        const std::size_t np = s.elements.size() * points.size();
        m_dofIndex.reserve(np * static_cast<std::size_t>(m_nk));
        m_shapeValues.reserve(np * static_cast<std::size_t>(m_nk));
        m_distance.assign(listeningPoints.size(), {});
        m_weight.assign(listeningPoints.size(), {});
        for (auto& v : m_distance) v.reserve(np);
        for (auto& v : m_weight) v.reserve(np);
        if (m_hasBack)
        {
            m_distanceBack.assign(listeningPoints.size(), {});
            m_weightBack.assign(listeningPoints.size(), {});
            for (auto& v : m_distanceBack) v.reserve(np);
            for (auto& v : m_weightBack) v.reserve(np);
        }
        std::vector<double> n, dxi, deta;
        std::vector<std::vector<double>> shapeValues;
        for (const auto& [xi, eta, w] : points)
        {
            element.basis(xi, eta, n, dxi, deta);
            shapeValues.push_back(n);
        }
        for (const auto& ek : s.elements)
        {
            const Point2 e0 = s.nodes[ek[0]], e1 = s.nodes[ek[1]], e2 = s.nodes[ek[2]];
            const double det = std::abs((e1.x - e0.x) * (e2.y - e0.y) - (e2.x - e0.x) * (e1.y - e0.y));
            for (std::size_t g = 0; g < points.size(); ++g)
            {
                const auto& [xi, eta, w] = points[g];
                for (int i = 0; i < m_nk; ++i)
                {
                    m_dofIndex.push_back(s.free[static_cast<std::size_t>(3 * ek[static_cast<std::size_t>(i)])]);
                    m_shapeValues.push_back(shapeValues[g][static_cast<std::size_t>(i)]);
                }
                const Point2 p{e0.x + (e1.x - e0.x) * xi + (e2.x - e0.x) * eta, e0.y + (e1.y - e0.y) * xi + (e2.y - e0.y) * eta};
                m_area.push_back(w * det);
                m_y.push_back(p.y);
                const RimPoint rim = m_hasBack ? nearestRimPoint(outline, p) : RimPoint{};
                for (std::size_t h = 0; h < listeningPoints.size(); ++h)
                {
                    const ListeningPoint& o = listeningPoints[h];
                    const double r = std::sqrt((p.x - o.place.x) * (p.x - o.place.x) + (p.y - o.place.y) * (p.y - o.place.y) + o.height * o.height);
                    m_distance[h].push_back(r);
                    m_weight[h].push_back(w * det / r);
                    if (m_hasBack)
                    {
                        const Point2& q = rim.point;
                        const double rr = rim.distance + 2.0 * m_backSide.rimDepth +
                                          std::sqrt((q.x - o.place.x) * (q.x - o.place.x) + (q.y - o.place.y) * (q.y - o.place.y) + o.height * o.height);
                        m_distanceBack[h].push_back(rr);
                        m_weightBack[h].push_back(w * det / rr);
                    }
                }
            }
        }
    }

    /// The point springs of the build plan (KQ49 a, S210): after this every mode carries `springShare`, and its
    /// loss factor is η = (1 − Σ a_f) · η_plate + Σ a_f η_f, with a_f = U_f / (U_plate + Σ U_f) and
    /// U_f = ½ k w(p)². U_plate comes from `energy`; without it ½ (2πf)² minus the springs applies — that is
    /// correct only for a shape of the plate alone, normalized with respect to M. Without springs `values` computes as
    /// before, bit for bit.
    void setPointSprings(const PlateSystem& s, const PlateElement& element, const std::vector<PointSpring>& springs)
    {
        m_springs.clear();
        for (const PointSpring& f : springs)
            if (f.stiffness > 0.0) m_springs.push_back({sampling(s, element, f.place), f.stiffness, f.lossFactor});
    }

    /// The sampling of every bridge point (order of the build plan) — to check whether it lies in the mesh.
    [[nodiscard]] const std::vector<Sampling>& bridgePoints() const { return m_bridge; }

    /// The volume a shape displaces: ∫ w dS over the plate (for the air cavity, `AirCavity.hpp`).
    [[nodiscard]] double volumeM3(const std::vector<double>& shape) const
    {
        double sum = 0.0;
        for (std::size_t p = 0; p < m_area.size(); ++p)
        {
            double w = 0.0;
            const std::size_t basis = p * static_cast<std::size_t>(m_nk);
            for (int i = 0; i < m_nk; ++i)
            {
                const int g = m_dofIndex[basis + static_cast<std::size_t>(i)];
                if (g >= 0) w += m_shapeValues[basis + static_cast<std::size_t>(i)] * shape[static_cast<std::size_t>(g)];
            }
            sum += w * m_area[p];
        }
        return sum;
    }

    /// The volume of a shape per section along y (KQ59 a, for the tube in `AirCavity.hpp`): section z reaches
    /// from `from` + z · `step` to one step further; a Gauss point before or behind counts towards the first or last one.
    /// The sum is `volumeM3(form)` except for rounding.
    [[nodiscard]] std::vector<double> volumeAlongTube(const std::vector<double>& shape, double from, double step, int sections) const
    {
        std::vector<double> out(static_cast<std::size_t>(std::max(sections, 0)), 0.0);
        if (out.empty() || !(step > 0.0)) return out;
        for (std::size_t p = 0; p < m_area.size(); ++p)
        {
            double w = 0.0;
            const std::size_t basis = p * static_cast<std::size_t>(m_nk);
            for (int i = 0; i < m_nk; ++i)
            {
                const int g = m_dofIndex[basis + static_cast<std::size_t>(i)];
                if (g >= 0) w += m_shapeValues[basis + static_cast<std::size_t>(i)] * shape[static_cast<std::size_t>(g)];
            }
            const int z = std::clamp(static_cast<int>(std::floor((m_y[p] - from) / step)), 0, sections - 1);
            out[static_cast<std::size_t>(z)] += w * m_area[p];
        }
        return out;
    }

    [[nodiscard]] ModeInBody values(const Mode& mode) const
    {
        ModeInBody out;
        out.frequencyHz = mode.frequencyHz;
        if (m_energy != nullptr) out.materialShare = m_energy->shares(mode.shape);
        out.lossFactor = lossFactorFromShares(m_damping, mode.frequencyHz, out.materialShare, m_materialLoss);
        if (!m_springs.empty())
        {
            // KQ49 a: the energy in the springs carries their loss factor, the rest that of the plate
            double uSprings = 0.0, loss = 0.0;
            for (const Spring& f : m_springs)
            {
                const double w = valueAt(f.place, mode.shape);
                const double u = 0.5 * f.stiffness * w * w;
                uSprings += u;
                loss += u * f.lossFactor;
            }
            double uPlate = 0.0;
            if (m_energy != nullptr)
                for (const double u : m_energy->perMaterial(mode.shape)) uPlate += u;
            else
            {
                const double omega = 2.0 * std::numbers::pi * mode.frequencyHz;
                uPlate = std::max(0.0, 0.5 * omega * omega - uSprings);
            }
            if (const double sum = uPlate + uSprings; sum > 0.0)
            {
                out.springShare = uSprings / sum;
                out.lossFactor = (1.0 - out.springShare) * out.lossFactor + loss / sum;
            }
        }
        for (const Sampling& a : m_bridge) out.atBridgePoint.push_back(valueAt(a, mode.shape));

        const double k = 2.0 * std::numbers::pi * mode.frequencyHz / m_air.speedOfSound;
        // the back side: reversed sign, shadowed first-order above shadowHz
        const std::complex<double> shadow =
            m_backSide.shadowHz > 0.0 ? 1.0 / std::complex<double>(1.0, mode.frequencyHz / m_backSide.shadowHz)
                                          : std::complex<double>(1.0, 0.0);
        std::vector<std::complex<double>> sum(m_distance.size(), {0.0, 0.0});
        const std::size_t np = m_distance.empty() ? 0 : m_distance[0].size();
        for (std::size_t p = 0; p < np; ++p)
        {
            double w = 0.0;
            const std::size_t basis = p * static_cast<std::size_t>(m_nk);
            for (int i = 0; i < m_nk; ++i)
            {
                const int g = m_dofIndex[basis + static_cast<std::size_t>(i)];
                if (g >= 0) w += m_shapeValues[basis + static_cast<std::size_t>(i)] * mode.shape[static_cast<std::size_t>(g)];
            }
            if (w == 0.0) continue;
            for (std::size_t h = 0; h < sum.size(); ++h)
            {
                const double phase = -k * m_distance[h][p];
                sum[h] += w * m_weight[h][p] * std::complex<double>(std::cos(phase), std::sin(phase));
                if (m_hasBack)
                {
                    const double phaseBack = -k * m_distanceBack[h][p];
                    sum[h] -= shadow * (w * m_weightBack[h][p]) * std::complex<double>(std::cos(phaseBack), std::sin(phaseBack));
                }
            }
        }
        const double factor = m_air.density / (2.0 * std::numbers::pi);
        for (const auto& s : sum) out.radiation.push_back(factor * s);
        return out;
    }

private:
    Air m_air;
    Damping m_damping;
    const DeformationEnergy* m_energy = nullptr;
    std::vector<double> m_materialLoss;
    int m_nk = 0;
    std::vector<Sampling> m_bridge;
    struct Spring
    {
        Sampling place;
        double stiffness = 0.0;
        double lossFactor = 0.0;
    };
    std::vector<Spring> m_springs;                ///< the point springs (KQ49 a); empty = none
    std::vector<int> m_dofIndex;                ///< per Gauss point nk slots of w (−1 = held)
    std::vector<double> m_shapeValues;               ///< per Gauss point nk shape function values
    std::vector<double> m_area;              ///< per Gauss point weight · |det J| (its area)
    std::vector<double> m_y;                    ///< per Gauss point its position y (KQ59 a: the tube along y)
    std::vector<std::vector<double>> m_distance;  ///< per listening point per Gauss point R
    std::vector<std::vector<double>> m_weight;  ///< per listening point per Gauss point weight · |det J| / R
    BackSide m_backSide;
    bool m_hasBack = false;                             ///< back side on and an outline present
    std::vector<std::vector<double>> m_distanceBack;  ///< per listening point per Gauss point R' over the rim
    std::vector<std::vector<double>> m_weightBack;  ///< per listening point per Gauss point weight · |det J| / R'
};

}  // namespace lumi::body
