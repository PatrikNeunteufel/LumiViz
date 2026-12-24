/**
 * @file Platte.hpp
 * @brief Die Platte des Instrumentkoerpers: Reissner-Mindlin, orthotrop, Dicke je
 *        Punkt; Steifigkeits- und Massenmatrix aus Dreiecken mit Lagrange-Ansaetzen
 *        frei waehlbarer Ordnung (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide
 *        Patrik S147: BM1 a, EL1 a; Stufe 31c-3)
 *
 * **Modell** wie Chabassier, Joly & Chaigne 2013 und MAESSTRO: eine heterogene
 * orthotrope Platte, Rippen und Stege als dickere Stellen mit ihrem eigenen
 * Material und ihrer Faser (RT-0425 §2.1: „each point belonging to a rib or not,
 * and to a bridge or not"). Groessen je Punkt: Auslenkung w und die Drehungen φx,
 * φy der Normalen. Kruemmung κ = (φx,x; φy,y; φx,y + φy,x), Querschub
 * γ = (w,x − φx; w,y − φy).
 *
 *     U = ½ ∫ κᵀ D κ + γᵀ S γ,   T = ½ ∫ ρh ẇ² + ρh³/12 (φ̇x² + φ̇y²)
 *
 * mit D = h³/12 · Q̄ (die ebene Steifigkeit, um die Faser gedreht) und
 * S = κs h Ḡ (Querschub, κs = 5/6).
 *
 * **Element (EL1 a)** hinter der kleinen Schnittstelle `Plattenelement`: die erste
 * Umsetzung `LagrangeDreieck` mit Ordnung k, volle Integration (Gauss auf dem
 * zusammengeklappten Quadrat, k + 2 Punkte je Richtung).
 *
 * **Auflager:** am Rand eingespannt (w = φx = φy = 0; der Boden im Flügel, BM1 a)
 * oder — fuer Pruefplatten mit achsparallelen Raendern — gelenkig (w = 0 und die
 * Drehung laengs des Randes = 0; die Navier-Loesung). Der Rand eines Lochs
 * (`Netz::lochkanten`, KQ7 a) ist immer frei.
 *
 * Reines C++ ohne Qt und ohne fremde Bibliothek; K und M kommen als
 * `DuenneMatrix` (BM5-1 a).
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

// --- Werkstoff am Punkt -----------------------------------------------------------

/// Was die Platte an einem Punkt traegt.
struct Stiffness
{
    double h = 0.0;                 ///< Dicke gesamt, m
    double rho = 0.0;               ///< kg/m³
    std::array<double, 6> q{};      ///< Q̄ symmetrisch: 11, 12, 16, 22, 26, 66 (Pa)
    std::array<double, 3> g{};      ///< Ḡ symmetrisch: xz, (xz,yz), yz (Pa)
    int material = -1;             ///< Platz in `Bauplan::materialien`; −1 = unbekannt (DM1 a)
};

/// Der Platz eines Werkstoffs in `plan.materialien`; −1 = nicht dort.
[[nodiscard]] inline int materialSlot(const BuildPlan& plan, const Material* m)
{
    if (m == nullptr || plan.materials.empty()) return -1;
    const auto slot = m - plan.materials.data();
    return slot >= 0 && slot < static_cast<std::ptrdiff_t>(plan.materials.size()) ? static_cast<int>(slot) : -1;
}

/// Die ebene Steifigkeit und der Querschub eines Werkstoffs, um `winkelGrad` gegen
/// die x-Achse gedreht (die Faser = Achse 1). Formeln nach R. M. Jones, *Mechanics of
/// Composite Materials* (Q̄ der Lamina).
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
    // Ḡ = R diag(G13, G23) Rᵀ, R die Drehung um w
    st.g[0] = m.gxz * c2 + m.gyz * s2;
    st.g[1] = (m.gxz - m.gyz) * sc;
    st.g[2] = m.gxz * s2 + m.gyz * c2;
    return st;
}

/// Wo ein Punkt auf einer Leiste liegt: Hoehe und Richtung dort; `drauf` = in ihrer Breite.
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

/// Was die Platte am Punkt `p` traegt: auf einem Steg dessen Material mit der Faser
/// laengs des Stegs, auf einer Rippe ebenso, sonst die Platte mit ihrer Faser; die
/// Dicke ist die der Platte plus die Hoehe der Leiste (der Steg geht vor). Liegen an `p` mehrere
/// Leisten uebereinander, entscheidet `plan.leistenUebereinander` (KQ31-1 a): nur die erste zaehlt, oder
/// die Hoehen aller zaehlen zusammen mit Werkstoff und Richtung der ersten.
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

/// Zwei Leisten, die sich ueberdecken (KQ31-1 a): `oben` ist an der Stelle die erste des Bauplans (Stege
/// vor Rippen), `unten` eine weitere dort. Mit `NurDieErste` fehlt `volumen` in der Rechnung, mit
/// `Addieren` zaehlt es mit dem Werkstoff von `oben`.
struct Overlay
{
    std::string top;
    std::string bottom;
    double area = 0.0;  ///< m², auf der beide liegen
    double volumeM3 = 0.0;  ///< m³ von `unten` auf dieser Flaeche
    bool sameMaterial = true;

    [[nodiscard]] bool operator==(const Overlay&) const = default;
};

/// Wo im Bauplan Leisten uebereinander liegen: jede Leiste wird laengs ihrer Linie abgetastet (`laengs`
/// Meter laengs, `quer` Meter quer); gezaehlt wird, wo sie die erste ist und eine weitere Leiste mit Hoehe
/// dort liegt. Leer = keine Leiste liegt auf einer anderen. Die Flaechen sind auf das Raster genau.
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
                    // nur wo `l` hier selbst gilt (naechstes Stueck seiner Linie) und keine fruehere davor liegt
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

/// Gauss-Legendre auf [0, 1]: Stellen und Gewichte, n Punkte (Newton auf P_n).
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
        out.push_back({(1.0 + x) / 2.0, 1.0 / ((1.0 - x * x) * dp * dp)});  // Gewicht auf [0,1]: 2/(…)/2
    }
    return out;
}

/// Punkte (ξ, η, Gewicht) auf dem Bezugsdreieck (0,0), (1,0), (0,1) — Gauss auf dem
/// zusammengeklappten Quadrat; genau fuer Polynome bis zum Grad 2n − 2.
[[nodiscard]] inline std::vector<std::array<double, 3>> trianglePoints(int n)
{
    const auto g = gaussLegendre01(n);
    std::vector<std::array<double, 3>> out;
    for (const auto& [u, wu] : g)
        for (const auto& [v, wv] : g) out.push_back({u, v * (1.0 - u), wu * wv * (1.0 - u)});
    return out;
}

// --- Elemente ----------------------------------------------------------------------

/// Die kleine Schnittstelle der Bauart eines Elements (EL1 a). Die Knoten eines
/// Elements in fester Ordnung: zuerst die drei Ecken, dann je Kante (0–1, 1–2, 2–0)
/// ihre inneren Knoten von der ersten zur zweiten Ecke, dann die im Inneren.
class PlateElement
{
public:
    virtual ~PlateElement() = default;
    [[nodiscard]] virtual std::string name() const = 0;
    [[nodiscard]] virtual int order() const = 0;
    /// Knoten je Kante ohne die Ecken, und im Inneren.
    [[nodiscard]] int nodesPerEdge() const { return order() - 1; }
    [[nodiscard]] int innerNodes() const { return (order() - 1) * (order() - 2) / 2; }
    [[nodiscard]] int nodes() const { return 3 + 3 * nodesPerEdge() + innerNodes(); }
    /// Lage der Knoten in Bezugskoordinaten (ξ, η), in der Ordnung oben.
    [[nodiscard]] virtual std::vector<std::array<double, 2>> placement() const = 0;
    /// Die Ansatzfunktionen und ihre Ableitungen nach ξ und η an (ξ, η), je Knoten in der Ordnung oben.
    virtual void basis(double xi, double eta, std::vector<double>& n, std::vector<double>& dxi, std::vector<double>& deta) const = 0;
    /// Element-Steifigkeit und -Masse (je (3·knoten())², zeilenweise; Groessen je Knoten
    /// w, φx, φy) eines Dreiecks mit diesen Ecken; `steife` liefert den Werkstoff an
    /// einem Punkt. Zurueck die Masse ∫ρh des Elements.
    virtual double matrices(const std::array<Point2, 3>& corners, const std::function<Stiffness(Point2)>& stiffness,
                            std::vector<double>& k, std::vector<double>& m) const = 0;
    /// Die Integrationspunkte von `matrizen` im Bezugsdreieck: (ξ, η, Gewicht).
    [[nodiscard]] virtual const std::vector<std::array<double, 3>>& integrationPoints() const = 0;
};

/// Lagrange-Dreieck der Ordnung k (1 … 6) fuer w, φx und φy (EL1 a).
class LagrangeTriangle final : public PlateElement
{
public:
    explicit LagrangeTriangle(int order) : m_k(std::clamp(order, 1, 6))
    {
        // die Knoten als Mehrfachindex (a, b, c), a + b + c = k, in der Ordnung der Schnittstelle
        const int k = m_k;
        m_index = {{k, 0, 0}, {0, k, 0}, {0, 0, k}};
        for (int i = 1; i < k; ++i) m_index.push_back({k - i, i, 0});  // Kante 0–1
        for (int i = 1; i < k; ++i) m_index.push_back({0, k - i, i});  // Kante 1–2
        for (int i = 1; i < k; ++i) m_index.push_back({i, 0, k - i});  // Kante 2–0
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
        // affin: x = e0 + J (ξ, η)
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
                // B-Spalten des Knotens a: Kruemmung (κ1, κ2, κ6) und Schub (γx, γy) je Groesse (w, φx, φy)
                const double ka[3][3] = {{0.0, nx[a], 0.0}, {0.0, 0.0, ny[a]}, {0.0, ny[a], nx[a]}};
                const double ga[2][3] = {{nx[a], -n[a], 0.0}, {ny[a], 0.0, -n[a]}};
                for (int b = 0; b < nk; ++b)
                {
                    const double kb[3][3] = {{0.0, nx[b], 0.0}, {0.0, 0.0, ny[b]}, {0.0, ny[b], nx[b]}};
                    const double gb[2][3] = {{nx[b], -n[b], 0.0}, {ny[b], 0.0, -n[b]}};
                    for (int u = 0; u < 3; ++u)
                    {
                        // D·κ_b(v) und S·γ_b(v) zeilenweise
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
    /// f(L) = Π_{m<a} (kL − m)/(m + 1) und f'(L).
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

// --- das System ---------------------------------------------------------------------

enum class SupportType : int
{
    Clamped = 0,       ///< w = φx = φy = 0 am ganzen Rand
    HingedAxisParallel,  ///< w = 0, Drehung laengs des Randes = 0; nur achsparallele Raender
    Free,                  ///< nichts gehalten (K hat dann Starrkoerpermoden; fuer Pruefungen der Auswertung)
    /// w = 0 am ganzen Rand, beide Drehungen frei („weich gelenkig“; S197) — fuer beliebig liegende Raender;
    /// die untere Schranke zu `Eingespannt`, wenn der Rand eines Bodens nachgibt. Bisher nur als Probe im Werkzeug.
    Supported,
};

/// Steifigkeit und Masse der Platte, nur die freien Groessen.
struct PlateSystem
{
    std::string element;              ///< Name der Bauart
    int order = 0;
    std::vector<Point2> nodes;       ///< alle Knoten des Systems (Ecken, Kanten, Inneres)
    std::vector<int> free;            ///< je Groesse (3 je Knoten: w, φx, φy) ihr Platz in K und M; −1 = gehalten
    /// je Dreieck des Netzes (gleiche Reihenfolge) seine Knoten in der Ordnung von `Plattenelement` —
    /// die ersten drei sind die Ecken
    std::vector<std::vector<int>> elements;
    SparseMatrix k, m;
    double mass = 0.0;               ///< ∫ ρh ueber die ganze Platte, kg
    std::string errorText;
};

/// Die Federn eines Randabschnitts (KQ20 a): gegen w in N/m², gegen die Drehung um die Randlinie in N.
struct RimSprings
{
    double displacement = 0.0;
    double rotation = 0.0;
};

/// Gauss-Legendre auf [0, 1]: `zahl` Punkte (Ort, Gewicht), genau bis zum Grad 2·zahl − 1.
[[nodiscard]] inline std::vector<std::array<double, 2>> gaussOnStretch(int count)
{
    std::vector<std::array<double, 2>> out;
    const double pi = 3.14159265358979323846;
    for (int i = 0; i < count; ++i)
    {
        double x = std::cos(pi * (i + 0.75) / (count + 0.5));  // Startwert der Nullstelle von P_zahl auf [−1, 1]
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

/// Baut K und M einer Platte auf einem Netz. `steife` liefert den Werkstoff je Punkt.
///
/// `drehfederAmRand` (KQ18 a, S198): Drehfeder je Laenge des Rands in N (= N m/rad je m) am Ort des Rands, gegen
/// die Drehung um die Randlinie (φ_n = φ_x n_x + φ_y n_y): K bekommt ∫ k_d φ_n² ds ueber den aeusseren Rand. Sie
/// wirkt, wo das Auflager die Drehungen frei laesst (`Gestuetzt`, `Frei`): 0 ist dann der gestuetzte Rand, eine
/// sehr grosse Feder naehert sich `Eingespannt`. Leer = keine Feder. Der Rand eines Lochs traegt keine.
///
/// `abschnittAmRand` (KQ20 a, S198): gefragt je Randkante mit ihrer Mitte; liefert es Federn, gehoert die Kante zu
/// einem Abschnitt mit eigenem Halt — ihre Auslenkung ist nicht gehalten, K bekommt ∫ k_w w² ds + ∫ k_d φ_n² ds.
/// Ein Knoten, der auch an einer Randkante ausserhalb der Abschnitte liegt, ist gehalten wie diese. Leer = keine
/// Abschnitte.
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

    // Kanten zaehlen: einmal = Rand
    std::map<std::pair<int, int>, int> edges;  // (kleiner, groesser) → Zahl der Dreiecke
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

    // je Element die Knoten des Systems und ihre Lage
    sys.nodes.assign(static_cast<std::size_t>(totalNodes), {});
    for (int v = 0; v < nv; ++v) sys.nodes[v] = mesh.nodes[v];
    const auto placement = element.placement();
    std::vector<std::vector<int>> elementNodes(mesh.triangles.size());
    std::vector<char> atRim(static_cast<std::size_t>(totalNodes), 0);
    std::vector<char> rimHorizontal(static_cast<std::size_t>(totalNodes), 0), rimVertical(static_cast<std::size_t>(totalNodes), 0);
    std::vector<std::array<int, 2>> rimEdges;  // (Dreieck, Kante r) des aeusseren Rands — fuer die Drehfeder
    struct SectionEdge
    {
        int triangle = 0, edge = 0;
        RimSprings springs;
    };
    std::vector<SectionEdge> sectionEdges;  // Randkanten mit eigenem Halt (KQ20 a)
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
                ek.push_back(basis + (a < b ? i - 1 : k - i - 1));  // vom kleineren Knoten aus gezaehlt
        }
        for (int i = 0; i < inner; ++i) ek.push_back(innerBase + static_cast<int>(t) * inner + i);
        const Point2 e0 = mesh.nodes[d[0]], e1 = mesh.nodes[d[1]], e2 = mesh.nodes[d[2]];
        for (int i = 0; i < nk; ++i)
        {
            const double xi = placement[i][0], eta = placement[i][1];
            sys.nodes[ek[i]] = {e0.x + (e1.x - e0.x) * xi + (e2.x - e0.x) * eta, e0.y + (e1.y - e0.y) * xi + (e2.y - e0.y) * eta};
        }
        // Randknoten: die Ecken und Kantenknoten einer Kante, die nur ein Dreieck hat
        for (int r = 0; r < 3; ++r)
        {
            const int a = d[r], b = d[(r + 1) % 3];
            if (edges[{std::min(a, b), std::max(a, b)}] != 1) continue;
            // der Rand eines Lochs ist frei (KQ7 a): kein Auflager haelt ihn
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
                    continue;  // nicht gehalten; ein Knoten, der auch am uebrigen Rand liegt, wird dort gehalten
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

    // freie Groessen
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
                else if (supportType == SupportType::Supported) held = (g == 0);  // nur w, beide Drehungen frei
                else if (g == 0) held = true;                       // w
                else if (g == 1 && rimHorizontal[q]) held = true;   // φx laengs eines waagrechten Randes
                else if (g == 2 && rimVertical[q]) held = true;   // φy laengs eines senkrechten Randes
            }
            if (!held) sys.free[static_cast<std::size_t>(3 * q + g)] = freeCount++;
        }
    }

    // Muster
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

    // Werte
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
    // die Drehfeder am aeusseren Rand (KQ18 a): ∫ k_d φ_n² ds je Randkante, mit den Ansatzfunktionen des Elements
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
    // die Abschnitte des Rands (KQ20 a): ∫ k_w w² ds + ∫ k_d φ_n² ds je Kante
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

// --- ein Punkt im System --------------------------------------------------------------

/// Wo ein Punkt im System liegt: welche freien Groessen w ihn mit welchem Gewicht tragen.
struct Sampling
{
    int element = -1;            ///< −1 = kein Element
    bool inMesh = false;         ///< false = ausserhalb, auf das naechste Element geklemmt
    double distance = 0.0;        ///< m, vom Punkt zum Netz (0 im Netz)
    std::vector<int> sizes;   ///< Plaetze in K und M (nur w, nur freie)
    std::vector<double> weights;
};

/// Die Lage von `p` im Dreieck mit diesen Ecken in Bezugskoordinaten (ξ, η).
[[nodiscard]] inline std::array<double, 2> reference(const std::array<Point2, 3>& e, Point2 p)
{
    const double j11 = e[1].x - e[0].x, j12 = e[2].x - e[0].x, j21 = e[1].y - e[0].y, j22 = e[2].y - e[0].y;
    const double det = j11 * j22 - j12 * j21;
    const double dx = p.x - e[0].x, dy = p.y - e[0].y;
    return {(j22 * dx - j12 * dy) / det, (-j21 * dx + j11 * dy) / det};
}

/// Wie `p` aus den freien Groessen w des Systems folgt. Liegt `p` in keinem Element, gilt das
/// naechste (der Punkt auf seinen Rand geklemmt; `imNetz` = false, `abstand` > 0).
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
        // geklemmt in das Dreieck, dann der Abstand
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
        const int g = s.free[static_cast<std::size_t>(3 * ek[i])];  // w des Knotens
        if (g < 0 || n[i] == 0.0) continue;
        a.sizes.push_back(g);
        a.weights.push_back(n[i]);
    }
    return a;
}

/// Der Wert einer Form (nummeriert wie K und M) an der abgetasteten Stelle.
[[nodiscard]] inline double valueAt(const Sampling& a, const std::vector<double>& form)
{
    double w = 0.0;
    for (std::size_t i = 0; i < a.sizes.size(); ++i) w += a.weights[i] * form[static_cast<std::size_t>(a.sizes[i])];
    return w;
}

/// Setzt Federn an Punkten auf K (KQ46 a, S210): je Feder k · N Nᵀ auf den w-Groessen des Elements, in dem der
/// Punkt liegt (N = die Ansatzwerte dort, `abtastung`) — die Energie ½ k w(p)² mit dem w des Ansatzes. Ein Punkt
/// ausserhalb des Netzes gilt am naechsten Element. Die Plaetze stehen schon im Muster von K (ein Element koppelt
/// alle seine Groessen). Eine Feder an gehaltenen Groessen wirkt nicht.
///
/// An einer schubweichen Platte (Reissner-Mindlin) gibt eine Punktkraft unter sich eine Auslenkung, die mit
/// feinerem Netz langsam waechst: die Feder wird mit dem Netz etwas weicher. An den Netzen der Koerper ist das
/// klein (der Test „KQ46 Punktfedern“ misst es gegen die Rechnung im Modenraum).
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

/// K und M der Platte eines Bauplans, mit seinem Rand (`Bauplan::rand`, KQ18 a): eingespannt, oder in w
/// gehalten mit der Drehfeder des Bauplans; die Abschnitte des Rands (KQ20 a) mit ihren eigenen Federn; dazu
/// die Federn an Punkten (`Bauplan::punktfedern`, KQ46 a).
[[nodiscard]] inline PlateSystem buildSystem(const Mesh& mesh, const PlateElement& element, const BuildPlan& plan)
{
    PlateSystem sys = buildSystemWithoutPointSprings(mesh, element, plan);
    if (sys.errorText.empty() && !plan.pointSprings.empty()) setPointSprings(sys, element, plan.pointSprings);
    return sys;
}

/// Wie `baueSystem(netz, element, plan)`, ohne die Federn an Punkten — fuer Vergleiche und Proben.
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

}  // namespace lumi::koerper
