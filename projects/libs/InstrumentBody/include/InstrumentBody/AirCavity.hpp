/**
 * @file Luftraum.hpp
 * @brief Der Luftraum hinter der Platte: die Moden der Platte und die Luft in den Loechern, gekoppelt
 *        ueber den einen Druck eines Hohlraums (docs/audio/Instrumente_IC_Konzept.md §6: F-K1 a,
 *        GZ4 a, Entscheid Patrik S196: KQ8 a; Stufe 34k-5)
 *
 * **Modell** wie die IC-Vorlage `harvest/instruments-calculation/rechnung/gemeinsam/Koerper` (dort nach
 * Wright 1996, Gl. A.12–A.28, dem Muster des Gitarrenkorpus): jede Mode der Platte wirkt als Kolben
 * mit dem Volumen je Auslenkung a_k = ∫ φ_k dS, die Luft in den Loechern als ein Kolben mit der
 * akustischen Masse M_a; alle haengen nur ueber den Druck P = −α (Σ a_k q_k + u) zusammen,
 * α = ρ c² / V. Anders als dort kommen die Moden hier aus der Rechnung der Platte **ohne Luft**
 * (im Vakuum, M-orthonormal: modale Masse 1) — die Steife je Mode ist also ω_k², ohne Abzug.
 *
 *     q̈_k + ω_k² q_k = a_k P + φ_k(Steg) F          (je Mode der Platte)
 *     M_a ü          = P                             (die Luft aller Loecher, u in m³ nach aussen)
 *
 * **Mehrere Loecher** liegen parallel am selben Druck: je Loch die Masse ρ A_j L_j mit
 * L_j = Plattendicke + Muendungskorrektur · Radius (flaechengleicher Kreis); zusammen
 * 1/M_a = Σ A_j / (ρ L_j). Ihr Volumenfluss teilt sich im Verhaeltnis A_j / L_j. (Ein Kolben je Loch
 * gaebe dieselben Moden und dazu Moden der Frequenz 0 — Luft, die durch ein Loch hinein und durch
 * das andere hinaus stroemt, ohne den Druck zu aendern.)
 *
 * **Gerechnet** wird das ungedaempfte System genau: mit y = (q, √M_a u) ist die Steifigkeit
 * diag(ω_k², 0) + α z zᵀ, z = (a_k, 1/√M_a) — eine Diagonale plus Rang 1. Ihre Eigenwerte sind die
 * Nullstellen der Saekulargleichung 1 + α Σ z_i² / (d_i − λ) = 0, je eine zwischen zwei
 * benachbarten d_i (und eine ueber dem groessten); die Eigenvektoren v_i ∝ z_i / (d_i − λ). Keine
 * fremde Bibliothek. Moden ohne Volumen (a_k = 0: links und rechts gegengleich) bleiben, wie sie sind.
 *
 * **Grenzen:** nur der Druck des Hohlraums als Ganzes (Helmholtz) — keine hoeheren Moden der Luft im
 * Kasten; die Waende ausser der Platte starr; die Luft vor der Platte nur als Muendungskorrektur.
 *
 * **Das Rohr** (seit Bauplan-Fassung 10; KQ59 a, KQ61 a–KQ65 a, S215; Herleitung und Probe
 * `docs/modellierung/gezupfte-saite/proben/2026-11-23_S214_harfe_rohr.py`, Harfenbericht §22–§23): ist der Hohlraum
 * lang gegen die Wellenlaenge (Harfe: 1,3 m, erste Laengsmode bei geschlossenen Oeffnungen um 150 Hz), haengt der
 * Druck von y ab. Dann gilt S/(ρc²) p_tt − (S p_y)_y / ρ = −(Quelle je Laenge), entwickelt nach den Moden ψ_j des
 * beidseitig geschlossenen Rohrs mit dem Querschnitt S(y) (ψ_0 = 1, Σ S ψ² Δy = V). Je Rohrmode j ≥ 1 eine Hilfsgroesse
 * s_j mit der Masse α/ω_j²; je Loch und Oeffnung ein Luftpfropfen u_i mit seiner Masse ρ L_i / A_i an seinem Ort y_i:
 *
 *     P_j = −α (D_j − s_j),   D_j = Σ_k B_jk q_k + Σ_i ψ_j(y_i) u_i,   B_jk = ∫ φ_k ψ_j(y) dS     (s_0 = 0)
 *     U = ½ Σ ω_k² q_k² + ½ α Σ_j (D_j − s_j)²,   T = ½ Σ q̇_k² + ½ Σ M_i u̇_i² + ½ Σ (α/ω_j²) ṡ_j²
 *
 * Mit j = 0 allein ist das der eine Druck oben (dort die Loecher zu einem Pfropfen zusammengelegt). Gerechnet wird
 * die dichte symmetrische Eigenaufgabe mit `kern::zerlegeSymmetrisch` aus `InstrumentCore` (KQ65 a); die Rohrmoden
 * aus finiten Volumen laengs y (`kRohrAbschnitteJeWelle` je Wellenlaenge an der oberen Grenze), alle bis zur oberen
 * Grenze des Fensters (KQ62 a). Moden der Frequenz 0 (Luft, die durch ein Loch hinein und ein anderes hinaus stroemt,
 * ohne den Druck zu aendern) fallen weg. Der Verlust (KQ63 a): Anteil der Luft in den Pfropfen / `Hohlraum::guete`
 * plus Anteil der Luft laengs / `Rohr::guete`. **Grenzen des Rohrs:** keine Quermoden (die Wellenlaenge gross gegen
 * die Breite), der Druck an einem Loch der an seinem Schwerpunkt; mit allen Oeffnungen der Harfe liegen die
 * Laengsmoden A2–A4 um 9–13 % unter Bell 1988 Kap. 4 (Ursache offen, KQ64 a).
 *
 * **Die Oeffnungen aus ihrer Geometrie** (seit Bauplan-Fassung 11; KQ71 a, S218; Harfenbericht §24.2, §25.6; Probe
 * `proben/2026-11-23_S218_harfe_matrix_koerper.py`): statt Muendungskorrektur und Gueten ist jede Oeffnung ein Rechteck
 * (Laenge laengs y, Flaeche / Laenge quer). Die mitbewegte Luft aussen ist eine Matrix M_ij = κ ρ ∬∬ dS dS′/|r − r′| /
 * (2π A_i A_j) — die Oeffnungen belasten sich gegenseitig —, dazu je Oeffnung Lippe und eigene Korrektur innen; der
 * Druck am Pfropfen ueber die Laenge der Oeffnung gemittelt. Der Verlust je Mode in erster Ordnung: Abstrahlung
 * uᵀ R(ω) u / ω mit dem Strahlungswiderstand als Matrix R_ij = ρ c k² / 2π · sin(k d)/(k d) (Wand; frei die Haelfte)
 * plus Anteil der Luft × innerer Verlust, dieser aus gemessenen Gueten ohne die Abstrahlung der dabei offenen
 * Oeffnungen (`rohrGroessen`). Die erste Ordnung trifft die komplexen Eigenwerte auf wenige Prozent, ausser wo zwei
 * ungedaempfte Moden fast aufeinanderliegen. Mit allen Oeffnungen der Harfe trifft das ohne angepassten Wert Bells
 * Helmholtz-Mode (192 gegen 190 Hz) und die 36 Lagen auf rms 6,1 %.
 *
 * Reines C++ ohne Qt; die Eigenzerlegung aus `InstrumentCore`.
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

// --- Diagonale plus Rang 1 -----------------------------------------------------------

/// Eigenwerte und Eigenvektoren von diag(d) + alpha · z zᵀ (alpha > 0).
struct RankOne
{
    std::vector<double> values;                 ///< aufsteigend
    std::vector<std::vector<double>> vectors;  ///< je Eigenwert ein Vektor der Laenge n, Norm 1
};

[[nodiscard]] inline RankOne eigenRankOne(const std::vector<double>& d, const std::vector<double>& z, double alpha)
{
    const std::size_t n = d.size();
    RankOne out;
    if (n == 0 || z.size() != n) return out;

    // ein Platz = ein Basisvektor aus den urspruenglichen Achsen (nach dem Zusammenlegen gleicher d
    // eine Mischung zweier Achsen)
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

    // gleiche d zusammenlegen: (z_i e_i + z_j e_j)/r koppelt mit r, (z_j e_i − z_i e_j)/r gar nicht
    std::vector<Slot> done;  // ohne Kopplung: Eigenwert d, Eigenvektor die Basis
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
        // die Nullstelle zwischen d_k und d_{k+1} (die letzte: bis d_m + alpha·Σz²)
        const double gap = k + 1 < m ? active[k + 1].d - active[k].d : alpha * zzActive;
        // f(λ) = 1 + alpha Σ z_j² / (d_j − λ), mit λ = d_bezug + versatz; die Differenzen d_j − d_bezug genau
        const auto f = [&](std::size_t reference, double offset) {
            double sum = 1.0;
            for (std::size_t j = 0; j < m; ++j) sum += alpha * active[j].z * active[j].z / ((active[j].d - active[reference].d) - offset);
            return sum;
        };
        // von dem Pol aus zaehlen, dem die Nullstelle naeher liegt (f waechst in der Luecke von −∞ nach +∞)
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

// --- der Hohlraum aus dem Bauplan ----------------------------------------------------

/// Die Luft in einem Loch.
struct HoleAir
{
    Point2 center;           ///< Schwerpunkt des Lochs
    double area = 0.0;   ///< m²
    double length = 0.0;    ///< m: Plattendicke + Muendungskorrektur · Radius
    double share = 0.0;    ///< ihr Anteil am Volumenfluss aller Loecher (A/L, zusammen 1)
    /// Hoehe ueber der Platte in m; 0 = ein Loch der Platte. Eine Oeffnung ausserhalb der Platte (KQ17 a)
    /// traegt hier ihre Lage.
    double height = 0.0;
    /// Ein Loch der Platte liegt in der Schallwand der Platte und strahlt in den Halbraum (ρ/2π); eine
    /// Oeffnung ausserhalb strahlt frei in den ganzen Raum (ρ/4π) — die Schale schattet nicht ab.
    bool free = false;
    /// m: Ausdehnung laengs y (Bauplan-Fassung 11, KQ71 a); im Rohr gilt der Druck dann gemittelt ueber diese Laenge.
    /// 0 = der Druck an ihrem Ort.
    double longitudinal = 0.0;
    /// Faktor auf den Schall an den Hoerorten (KQ71 a): im Modell `Geometrie` mit Wand √2 — ein Kolben in der Wand
    /// strahlt die doppelte Leistung, die Richtung ist unbekannt, also gleichmaessig; sonst 1.
    double field = 1.0;
};

/// Was die Kopplung braucht: α = ρ c² / V und die akustische Masse der Loecher zusammen.
struct AirCavityQuantities
{
    double alpha = 0.0;            ///< Pa/m³
    double acousticMass = 0.0;  ///< kg/m⁴; 0 = kein Loch (der Hohlraum ist zu)
    std::vector<HoleAir> holes;
    // der Verlust der Luft (KQ63 a; mit `Geometrie` KQ71 a)
    double qFactor = 0.0;      ///< der Luft in den Loechern (`Hohlraum::guete`); 0 = kein Verlust
    double tubeQFactor = 0.0;  ///< der Luft laengs (`Rohr::guete`); 0 = kein Verlust
    /// KQ71 a: die Oeffnungen aus ihrer Geometrie — Massenmatrix, Strahlungswiderstand als Matrix, innerer Verlust
    bool geometry = false;
    std::vector<double> masses;        ///< kg/m⁴, je Paar von Oeffnungen (zeilenweise); leer = je Loch ρ L / A
    double radiationFactor = 1.0;            ///< Faktor auf ρ c k² / 2π (Wand 1, frei 1/2)
    std::vector<double> innerHz;       ///< der innere Verlust: Stuetzstellen
    std::vector<double> innerReciprocal; ///< 1/Q je Stuetzstelle (linear ueber f, an den Enden gehalten)
    double density = 0.0;
    double speedOfSound = 0.0;

    /// 1/Q des inneren Verlusts bei f; 0 ohne Tafel.
    [[nodiscard]] double innerAt(double hz) const
    {
        if (innerHz.empty()) return 0.0;
        if (hz <= innerHz.front()) return innerReciprocal.front();
        for (std::size_t k = 1; k < innerHz.size(); ++k)
            if (hz <= innerHz[k])
                return innerReciprocal[k - 1] + (hz - innerHz[k - 1]) / (innerHz[k] - innerHz[k - 1]) * (innerReciprocal[k] - innerReciprocal[k - 1]);
        return innerReciprocal.back();
    }

    /// Die Helmholtz-Frequenz bei starren Waenden in Hz; 0 ohne Loch.
    [[nodiscard]] double helmholtzHz() const
    {
        return acousticMass > 0.0 ? std::sqrt(alpha / acousticMass) / (2.0 * std::numbers::pi) : 0.0;
    }
};

/// Der Schwerpunkt eines geschlossenen Umrisses.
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

// --- die Oeffnungen aus ihrer Geometrie (KQ71 a) --------------------------------------------

/// Seitenlaenge der Zellen, in die eine Oeffnung fuer die Flaechenintegrale geteilt wird (m).
inline constexpr double kOpeningCell = 0.005;
/// ∬∬ dS dS′ / |r − r′| ueber das Einheitsquadrat: 4 ln(1 + √2) − 4 (√2 − 1) / 3.
inline const double kSelfSquare = 4.0 * std::log(1.0 + std::numbers::sqrt2) - 4.0 * (std::numbers::sqrt2 - 1.0) / 3.0;
/// Die mitbewegte Luft aussen im freien Raum (ohne Schallwand) gegen die in der Wand: Kreiskolben 0,6133 r gegen
/// 0,8488 r (Levine & Schwinger 1948; Kinsler et al.) — 0,72.
inline constexpr double kOuterFreeVersusWall = 0.72;

/// G_ij = ∬∬ dS dS′ / |r − r′| ueber die Oeffnungen i und j, je als Rechteck `laenge` (laengs y) × `flaeche` /
/// `laenge` (quer x) um ihren Ort, alle in einer Ebene (die Lage `hoehe` und die Kruemmung der Schale sind nicht
/// nachgebildet — wie die Probe S216). In Zellen von `kOeffnungZelle`; die Zelle mit sich selbst geschlossen.
[[nodiscard]] inline std::vector<double> openingIntegrals(const std::vector<Opening>& oe)
{
    struct Cells
    {
        std::vector<Point2> center;
        double area = 0.0, hx = 0.0, hy = 0.0;
    };
    std::vector<Cells> z;
    for (const Opening& o : oe)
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

/// Die Massenmatrix der Luft in den Oeffnungen (kg/m⁴; Volumen nach aussen als Koordinate; Harfenbericht §24.2):
/// M_ii = ρ Lippe / A_i + innen ρ G_ii / (2π A_i²) + aussen dasselbe (frei × 0,72), M_ij = κ ρ G_ij / (2π A_i A_j) mit
/// κ = 1 in der Wand, 1/2 im freien Raum. Innen traegt die Wechselwirkung laengs das Rohr selbst; als Nahfeld bleibt
/// je Oeffnung ihre eigene Korrektur.
[[nodiscard]] inline std::vector<double> openingMasses(const std::vector<Opening>& oe, OpeningEnvironment environment, double density)
{
    const std::vector<double> g = openingIntegrals(oe);
    const std::size_t n = oe.size();
    const bool free = environment == OpeningEnvironment::Free;
    const double kappa = free ? 0.5 : 1.0, outer = free ? kOuterFreeVersusWall : 1.0;
    std::vector<double> m(n * n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t j = i; j < n; ++j)  // oben gerechnet, gespiegelt: genau symmetrisch
        {
            const double part = density * g[i * n + j] / (2.0 * std::numbers::pi * oe[i].area * oe[j].area);
            m[i * n + j] = m[j * n + i] = i == j ? density * oe[i].lip / oe[i].area + (1.0 + outer) * part : kappa * part;
        }
    return m;
}

[[nodiscard]] inline AirCavityQuantities airCavityQuantities(const BuildPlan& plan, double density, double speedOfSound)
{
    AirCavityQuantities g;
    if (!plan.cavity.an()) return g;
    g.alpha = density * speedOfSound * speedOfSound / plan.cavity.volumeM3;
    g.density = density;
    g.speedOfSound = speedOfSound;
    g.qFactor = plan.cavity.qFactor;
    g.tubeQFactor = plan.cavity.asTube() ? plan.cavity.tube.qFactor : 0.0;
    if (plan.cavity.fromGeometry())
    {
        // KQ71 a: die Oeffnungen aus ihrer Geometrie; der innere Verlust kommt mit `rohrGroessen`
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
            l.length = g.masses[i * n + i] * o.area / density;  // die eigene Masse als wirksame Laenge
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
    // seit Fassung 5 (KQ17 a): Oeffnungen ausserhalb der Platte, parallel zu den Loechern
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

// --- die Kopplung -----------------------------------------------------------------------

/// Eine Mode des gekoppelten Systems.
struct AirCavityMode
{
    double frequencyHz = 0.0;
    std::vector<double> plate;  ///< je Mode der Platte ihr Anteil (die Form ist Σ platte_k · Form_k)
    double opening = 0.0;       ///< u je Einheit der Mode: das Volumen, das durch alle Loecher nach aussen tritt
    double airShare = 0.0;     ///< Anteil der Bewegungsenergie in der Luft (Loecher und, im Rohr, laengs), 0 … 1
    /// Der Verlustfaktor, den die Luft der Mode gibt (KQ63 a: Anteile / Gueten; KQ71 a: Abstrahlung der Oeffnungen
    /// uᵀ R u / ω plus Anteil der Luft × innerer Verlust) — η der Mode = (1 − luftAnteil) η der Platte + luftVerlust.
    double airLoss = 0.0;
    // nur im Rohr (KQ59 a):
    double tubeShare = 0.0;          ///< davon der Anteil der Luft laengs
    std::vector<double> perOpening;   ///< u_i je Loch und Oeffnung (Reihenfolge `LuftraumGroessen::loecher`)
    std::vector<double> pressure;        ///< P_j je Rohrmode in Pa je Einheit der Mode; p(y) = Σ_j P_j ψ_j(y)
};

/// Koppelt die Moden der Platte (Frequenzen im Vakuum, `volumen` a_k = ∫ φ_k dS mit M-orthonormalen
/// Formen) ueber den Hohlraum. Zurueck so viele Moden wie hinein, mit einem Loch eine mehr; aufsteigend.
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

// --- das Rohr (KQ59 a) ------------------------------------------------------------------

/// Abschnitte je Wellenlaenge an der oberen Grenze des Fensters (die Rohrmoden liegen dort rund 0,4 % zu tief, darunter
/// mit dem Quadrat der Frequenz weniger) und die Grenzen ihrer Zahl (die Eigenzerlegung ist dicht).
inline constexpr int kTubeSectionsPerWave = 20;
inline constexpr int kTubeSectionsMin = 64;
inline constexpr int kTubeSectionsMax = 600;

/// Die Moden des beidseitig geschlossenen Rohrs bei starren Waenden.
struct TubeModes
{
    double from = 0.0;      ///< y am Anfang des ersten Abschnitts
    double step = 0.0;  ///< m, Laenge eines Abschnitts
    int sections = 0;
    std::vector<double> area;            ///< S je Abschnitt in m², so gestellt, dass Σ S Δy = V
    std::vector<double> omega;              ///< je Rohrmode ω in 1/s; omega[0] = 0
    std::vector<std::vector<double>> psi;   ///< je Rohrmode je Abschnitt; psi[0] = 1, Σ S ψ_j² Δy = V
    bool complete = true;               ///< die Eigenzerlegung ist zusammengelaufen

    [[nodiscard]] int sectionAt(double y) const
    {
        if (sections <= 0 || !(step > 0.0)) return 0;
        return std::clamp(static_cast<int>(std::floor((y - from) / step)), 0, sections - 1);
    }
    /// ω der Rohrmode j in Hz
    [[nodiscard]] double hz(std::size_t j) const { return omega[j] / (2.0 * std::numbers::pi); }
};

/// Die Rohrmoden bis `bisHz` (KQ62 a) aus finiten Volumen laengs y.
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

    // K p = ω² m p: zwischen zwei Abschnitten der Leitwert S_grenz / Δy, die Masse S Δy / c²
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
        const double factor = (psi[0] < 0.0 ? -1.0 : 1.0) * std::sqrt(volumeM3 / norm);  // am Anfang positiv
        for (double& v : psi) v *= factor;
        r.omega.push_back(w);
        r.psi.push_back(std::move(psi));
    }
    return r;
}

/// Unter dieser Frequenz gilt eine gekoppelte Mode des Rohrs als Durchfluss ohne Druck (Frequenz 0) und faellt weg.
inline constexpr double kTubeThroughFlowHz = 1.0;

/// Koppelt die Moden der Platte (im Vakuum, M-orthonormal; `volumenLaengs` je Mode ihr Volumen je Abschnitt des
/// Rohrs) ueber das Rohr mit seinen Loechern und Oeffnungen (`g.loecher`, jedes fuer sich). Ohne Plattenmoden das
/// Rohr bei starren Waenden. Zurueck aufsteigend, ohne die Moden der Frequenz 0.
[[nodiscard]] inline std::vector<AirCavityMode> coupleTube(const std::vector<double>& frequenciesHz,
                                                          const std::vector<std::vector<double>>& volumeAlongTube,
                                                          const AirCavityQuantities& g, const TubeModes& r, double density)
{
    std::vector<AirCavityMode> out;
    const std::size_t n = frequenciesHz.size();
    if (volumeAlongTube.size() != n || g.alpha <= 0.0 || r.psi.empty()) return out;
    const std::size_t no = g.holes.size();
    const std::size_t nj = r.psi.size();  // Rohrmoden mit j = 0
    const std::size_t ns = nj - 1;        // Hilfsgroessen s_j, j ≥ 1
    const std::size_t total = n + no + ns;

    // B_jk = Σ_z b_k(z) ψ_j(z), ψ_j an den Loechern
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
            // KQ71 a: der Druck ueber die Laenge der Oeffnung gemittelt (die Abschnitte, deren Mitte darin liegt)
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

    // die Masse der Pfropfen: je Loch ρ L / A oder (KQ71 a) die Matrix; zerlegt M_o = L Lᵀ (Cholesky). Fuer eine
    // Diagonale ist L_ii = √M_ii — Bit fuer Bit wie bis Fassung 10.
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
    // L⁻¹ v (vorwaerts) und L⁻ᵀ v (rueckwaerts)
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

    // A = M^{-1/2} (diag(ω_k²) + α Σ_j c_j c_jᵀ) M^{-1/2}; fuer die Pfropfen M^{-1/2} = L⁻¹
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
            // KQ71 a: Abstrahlung der Oeffnungen in erster Ordnung, uᵀ R u / ω mit R_ij = ρ c k² / 2π · sin(k d) / (k d)
            // (Wand; frei die Haelfte), dazu der innere Verlust mit dem Anteil der Luft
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
            // KQ63 a, in derselben Rechnung wie bis Fassung 10 (Bit fuer Bit)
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

/// Wie `lochAbstrahlung`, aber je Loch sein eigenes Volumen (`jeLoch`, Reihenfolge `g.loecher`) — fuer das Rohr.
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
            // ein Loch der Platte strahlt in den Halbraum (ρ/2π), eine Oeffnung ausserhalb in den ganzen Raum (ρ/4π);
            // KQ71 a: in der Wand mit √2 (`LochLuft::feld`), damit die Leistung zum Strahlungswiderstand passt
            const double factor = air.density / ((l.free ? 4.0 : 2.0) * std::numbers::pi) * l.field;
            out[h] += factor * perHole[i] / r * std::complex<double>(std::cos(-k * r), std::sin(-k * r));
        }
    }
    return out;
}

/// Die Groessen fuer das Rohr: wie `luftraumGroessen`, im Modell `Geometrie` (KQ71 a) dazu der innere Verlust. Er
/// kommt aus den gemessenen Gueten mit nur den Oeffnungen `Hohlraum::innen.offen` offen: das Rohr mit diesen bei starren
/// Waenden, je Messpunkt die Mode naechster Frequenz, 1/Q_innen = 1/Q_gemessen − ihre Abstrahlung (nicht unter 0).
[[nodiscard]] inline AirCavityQuantities tubeQuantities(const BuildPlan& plan, Air air, const TubeModes& r)
{
    AirCavityQuantities g = airCavityQuantities(plan, air.density, air.speedOfSound);
    if (!g.geometry) return g;
    const InnerLoss& v = plan.cavity.inner;
    BuildPlan part = plan;
    part.cavity.openings.clear();
    for (const int i : v.open) part.cavity.openings.push_back(plan.cavity.openings[static_cast<std::size_t>(i)]);
    const AirCavityQuantities gt = airCavityQuantities(part, air.density, air.speedOfSound);  // ohne inneren Verlust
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

// --- der Koerper mit Luftraum ----------------------------------------------------------

/// Was die Loecher an einem Hoerort beitragen, wenn durch sie das Volumen `oeffnung` (je Einheit der
/// Mode) nach aussen tritt: je Loch eine kleine Quelle in seinem Schwerpunkt, in derselben Schreibweise
/// wie das Rayleigh-Integral der Platte, ρ/(2π) · u_j · e^{−ikR}/R.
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
                // ein Loch der Platte — unveraendert (Bit fuer Bit wie bis Fassung 4)
                const double r = std::sqrt((l.center.x - o.place.x) * (l.center.x - o.place.x) + (l.center.y - o.place.y) * (l.center.y - o.place.y) + o.height * o.height);
                out[h] += air.density / (2.0 * std::numbers::pi) * opening * l.share / r * std::complex<double>(std::cos(-k * r), std::sin(-k * r));
                continue;
            }
            // eine Oeffnung ausserhalb der Platte (KQ17 a): Punktquelle im freien Raum an ihrem Ort
            const double dz = o.height - l.height;
            const double r = std::sqrt((l.center.x - o.place.x) * (l.center.x - o.place.x) + (l.center.y - o.place.y) * (l.center.y - o.place.y) + dz * dz);
            out[h] += air.density / (4.0 * std::numbers::pi) * opening * l.share / r * std::complex<double>(std::cos(-k * r), std::sin(-k * r));
        }
    }
    return out;
}

/// Die Moden eines Koerpers mit Luftraum.
struct WithAirCavity
{
    std::vector<ModeInBody> modes;  ///< aufsteigend
    std::vector<Mode> shapes;          ///< dieselben Moden als Form der Platte (ohne die Luft), gleiche Reihenfolge
    std::vector<double> airShare;    ///< je Mode der Anteil der Bewegungsenergie in der Luft
    std::vector<double> tubeShare;    ///< davon laengs im Rohr (KQ59 a); leer bei einem Druck
    int tubeModes = 0;                 ///< die Zahl der Rohrmoden j ≥ 1 (KQ62 a); 0 bei einem Druck
};

/// Der Koerper mit Rohr (KQ59 a): wie `mitLuftraum`, die Luft laengs y.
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
        longitudinal.push_back(evaluation.volumeAlongTube(m.form, r.from, r.step, r.sections));
    }
    for (const AirCavityMode& lm : coupleTube(hz, longitudinal, g, r, air.density))
    {
        Mode mode;
        mode.frequencyHz = lm.frequencyHz;
        mode.form.assign(plate.empty() ? 0 : plate[0].form.size(), 0.0);
        for (std::size_t k = 0; k < plate.size(); ++k)
        {
            const double c = lm.plate[k];
            if (std::abs(c) < 1e-14) continue;
            for (std::size_t i = 0; i < mode.form.size(); ++i) mode.form[i] += c * plate[k].form[i];
        }
        ModeInBody mk = evaluation.values(mode);
        // KQ63 a: die Luft in den Pfropfen traegt die Guete der Oeffnungen, die Luft laengs die des Rohrs; KQ71 a:
        // Abstrahlung der Oeffnungen und innerer Verlust (`LuftraumMode::luftVerlust`)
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

/// Koppelt die gerechneten Moden der Platte (im Vakuum, M-orthonormal) ueber den Hohlraum des Bauplans
/// und wertet jede gekoppelte Mode aus: Wert an den Stegpunkten und Abstrahlung der Platte aus der
/// gemischten Form (`Auswertung::werte` bei der neuen Frequenz), dazu die Loecher als Quellen; der
/// Verlustfaktor ist der der Platte mal ihrem Anteil plus Anteil der Luft / Guete. Ist der Hohlraum ein Rohr
/// (KQ59 a), rechnet `mitLuftraumRohr` mit allen Rohrmoden bis `bisHz` (0 = bis zur hoechsten Plattenmode).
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
        volumeM3.push_back(evaluation.volumeM3(m.form));
    }
    for (const AirCavityMode& lm : coupleAirCavity(hz, volumeM3, g))
    {
        Mode mode;
        mode.frequencyHz = lm.frequencyHz;
        mode.form.assign(plate.empty() ? 0 : plate[0].form.size(), 0.0);
        for (std::size_t k = 0; k < plate.size(); ++k)
        {
            const double c = lm.plate[k];
            if (std::abs(c) < 1e-14) continue;
            for (std::size_t i = 0; i < mode.form.size(); ++i) mode.form[i] += c * plate[k].form[i];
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

}  // namespace lumi::koerper
