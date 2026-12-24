/**
 * @file Auswertung.hpp
 * @brief Was der Koerper je Mode traegt: der Wert der Form an jedem Stegpunkt, die
 *        Daempfung und je Hoerort das Abstrahlgewicht nach Rayleigh
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S146–S148: KB1 a, BM6 a,
 *        PL31c-5 a; Stufe 31c-5b)
 *
 * **Am Stegpunkt** der Wert φ(x) der Form (Auslenkung w, bezueglich M normiert, 1/√kg): die
 * modale Masse dort ist 1/φ², das Vorzeichen sagt, wie zwei Stegpunkte zueinander schwingen.
 * Gerechnet ueber die Ansatzfunktionen des Elements, in dem der Punkt liegt (`abtastung`).
 *
 * **Daempfung** je Werkstoff nach dem Anteil der Verformungsenergie (DM1 a, `Verformungsenergie.hpp`);
 * ein Werkstoff ohne eigenen Verlustfaktor — und jeder, wenn keine Anteile gerechnet sind — folgt
 * dem Gesetz des Koerpers, modal wie Chabassier, Joly & Chaigne 2013 Gl. 17 (Ẍ + α(f) Ẋ + (2πf)² X = F),
 * α(f) = a f² + b f + c in 1/s mit f in Hz, a, b, c nach RT-0425 Gl. 1. Gelesen als Polynom in f:
 * so trifft der Verlustfaktor η = α/(2πf) die gemessenen 1–3 % (in ω gelesen gaeben dieselben
 * Zahlen 8–70 %). Die Form αλ + β√λ + γ in λ = ω² steht bei Chabassier, Duruflé & Joly 2015
 * Teil 2, S. 6.
 *
 * **Abstrahlung** nach Rayleigh, die Platte in einer Schallwand (BM6 a): Druck am Hoerort
 * p(t) = ρa/(2π) ∫ ẅ(x, t − R/c)/R dS. Fuer die Mode n mit w = φ q ist p = q̈ · G, mit
 * G = ρa/(2π) ∫ φ e^{−iωR/c}/R dS bei ihrer Frequenz — ueber die schmale Bandbreite einer Mode
 * aendert sich das Integral kaum (PL31c-5 a). Einheit √kg/m² (Pa je modaler Beschleunigung).
 * Integriert ueber die Gauss-Punkte aller Elemente (k + 1 je Richtung); R von der Mittelflaeche
 * der Platte (z = 0) zum Hoerort. Luft nach RT-0425 §2.2.
 *
 * Reines C++ ohne Qt und ohne fremde Bibliothek.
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

/// Die Luft (RT-0425 §2.2).
struct Air
{
    double density = 1.29;   ///< kg/m³
    double speedOfSound = 340.0;  ///< m/s

    [[nodiscard]] bool operator==(const Air&) const = default;
};

// `Daempfung` (das Gesetz α(f) = a f² + b f + c) steht seit HU4-1 a (S160) im Bauplan: `Bauplan.hpp`.

/// Der Verlustfaktor einer Mode aus ihren Anteilen der Verformungsenergie je Werkstoff (DM1 a):
/// ein Werkstoff mit eigenem Verlustfaktor (> 0) traegt ihn, einer ohne (0) das Gesetz des
/// Koerpers. Gerechnet als η = η_Gesetz + Σ_{η_m > 0} a_m (η_m − η_Gesetz) — ohne eigene
/// Verlustfaktoren genau das Gesetz, Bit fuer Bit. Ohne Anteile ebenso.
[[nodiscard]] inline double lossFactorFromShares(const Damping& law, double frequencyHz, const std::vector<double>& shares,
                                                     const std::vector<double>& materialLoss)
{
    const double eta = law.lossFactor(frequencyHz);
    double out = eta;
    for (std::size_t m = 0; m < shares.size() && m < materialLoss.size(); ++m)
        if (materialLoss[m] > 0.0) out += shares[m] * (materialLoss[m] - eta);
    return out;
}

// `Abtastung`, `bezug`, `abtastung` und `wertBei` stehen seit KQ46 a (S210) in `Platte.hpp`: auch die Punktfedern
// des Bauplans brauchen sie.

/// Was der Koerper je Mode traegt (KB1 a).
struct ModeInBody
{
    double frequencyHz = 0.0;
    double lossFactor = 0.0;                      ///< η
    double airShare = 0.0;                         ///< Anteil der Bewegungsenergie in der Luft (F-K1 a); 0 = ohne Hohlraum
    /// Davon der Anteil der Luft laengs im Rohr (KQ59 a, KQ63 a, S215); 0 = ein Druck. Der Rest von `luftAnteil` ist
    /// die Luft in den Loechern und Oeffnungen. Seit Fassung 7 der Koerperdatei dort als `tubeShare`.
    double tubeShare = 0.0;
    /// Der Verlustfaktor, den die Luft der Mode gibt (KQ71 a, S218): η = (1 − luftAnteil) · η der Platte + luftVerlust.
    /// Seit Fassung 8 der Koerperdatei dort als `airLoss`; 0 = ohne Hohlraum.
    double airLoss = 0.0;
    std::vector<double> materialShare;            ///< U_m / U je Werkstoff (Reihenfolge des Bauplans), DM1 a; leer = nicht gerechnet
    /// Anteil der Verformungsenergie in den Federn an Punkten (KQ49 a, S210), 0 … 1; 0 = keine Federn. Seit Fassung 6
    /// der Koerperdatei dort als `springShare` (KQ53 a, S211). `werkstoffAnteil` bleibt auf die Werkstoffe normiert
    /// (Summe 1).
    double springShare = 0.0;
    std::vector<double> atBridgePoint;                 ///< φ je Stegpunkt (Reihenfolge des Bauplans), 1/√kg
    std::vector<std::complex<double>> radiation;  ///< G je Hoerort (Reihenfolge des Bauplans), √kg/m²
    /// KQ35-2 a (S206): die Richtung, in der die Mode den Steg bewegt — Winkel gegen die Senkrechte der Decke in Grad,
    /// in der Ebene quer zu den Saiten; 0 = senkrecht (jeder Koerper aus einem Bauplan), ±90 = nur parallel zur Decke.
    /// `amStegpunkt` ist der Formwert laengs dieser Richtung: senkrecht φ·cos, parallel φ·sin.
    double bridgeAngleDegrees = 0.0;

    /// Der Formwert senkrecht zur Decke am Stegpunkt `i` — was eine Kraft senkrecht zur Decke anregt. Bei Winkel 0
    /// Bit fuer Bit `amStegpunkt[i]`.
    [[nodiscard]] double verticalAt(std::size_t i) const
    {
        return bridgeAngleDegrees == 0.0 ? atBridgePoint[i] : atBridgePoint[i] * std::cos(bridgeAngleDegrees * std::numbers::pi / 180.0);
    }
    /// Der Formwert parallel zur Decke (quer zu den Saiten) am Stegpunkt `i`.
    [[nodiscard]] double parallelAm(std::size_t i) const
    {
        return bridgeAngleDegrees == 0.0 ? 0.0 : atBridgePoint[i] * std::sin(bridgeAngleDegrees * std::numbers::pi / 180.0);
    }

    [[nodiscard]] bool operator==(const ModeInBody&) const = default;
};

/// Bereitet die Auswertung einmal vor (Abtastung der Stegpunkte, Gauss-Punkte mit ihrem Abstand
/// zu jedem Hoerort) und wertet dann jede Mode aus. Mit `energie` (DM1 a) bekommt jede Mode ihre
/// Anteile der Verformungsenergie je Werkstoff und daraus ihren Verlustfaktor
/// (`verlustfaktorAusAnteilen` mit `werkstoffVerlust` je Werkstoff, 0 = das Gesetz).
class Evaluation
{
public:
    /// Mit `rueckseite.an()` und einem Umriss (dem der Platte) traegt jeder Gauss-Punkt zusaetzlich die
    /// Rueckseite: Weg zum naechsten Randpunkt, zweimal die Randtiefe, dann zum Hoerort; umgekehrtes
    /// Vorzeichen, in `werte` oberhalb `schattenHz` abgeschattet (HU4 a). Ohne sie wie bisher, Bit fuer Bit.
    Evaluation(const PlateSystem& s, const PlateElement& element, const std::vector<BridgePoint>& bridgePoints,
               const std::vector<ListeningPoint>& listeningPoints, Air air = {}, Damping damping = {},
               const DeformationEnergy* energy = nullptr, std::vector<double> materialLoss = {},
               const std::vector<Point2>& outline = {}, BackSide backSide = {})
        : m_air(air), m_damping(damping), m_energy(energy), m_materialLoss(std::move(materialLoss)),
          m_nk(element.nodes()), m_backSide(backSide), m_hasBack(backSide.an() && outline.size() >= 3)
    {
        for (const BridgePoint& sp : bridgePoints) m_bridge.push_back(sampling(s, element, sp.place));

        // Gauss-Punkte: je Punkt die w-Groessen der Knoten (−1 = gehalten) und ihre Ansatzwerte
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

    /// Die Federn an Punkten des Bauplans (KQ49 a, S210): danach traegt jede Mode `federAnteil`, und ihr
    /// Verlustfaktor ist η = (1 − Σ a_f) · η_Platte + Σ a_f η_f, mit a_f = U_f / (U_Platte + Σ U_f) und
    /// U_f = ½ k w(p)². U_Platte kommt aus `energie`; ohne sie gilt ½ (2πf)² abzueglich der Federn — das stimmt
    /// nur fuer eine bezueglich M normierte Form der Platte allein. Ohne Federn rechnet `werte` wie bisher,
    /// Bit fuer Bit.
    void setPointSprings(const PlateSystem& s, const PlateElement& element, const std::vector<PointSpring>& springs)
    {
        m_springs.clear();
        for (const PointSpring& f : springs)
            if (f.stiffness > 0.0) m_springs.push_back({sampling(s, element, f.place), f.stiffness, f.lossFactor});
    }

    /// Die Abtastung jedes Stegpunkts (Reihenfolge des Bauplans) — zur Pruefung, ob er im Netz liegt.
    [[nodiscard]] const std::vector<Sampling>& bridgePoints() const { return m_bridge; }

    /// Das Volumen, das eine Form verdraengt: ∫ w dS ueber die Platte (fuer den Luftraum, `Luftraum.hpp`).
    [[nodiscard]] double volumeM3(const std::vector<double>& form) const
    {
        double sum = 0.0;
        for (std::size_t p = 0; p < m_area.size(); ++p)
        {
            double w = 0.0;
            const std::size_t basis = p * static_cast<std::size_t>(m_nk);
            for (int i = 0; i < m_nk; ++i)
            {
                const int g = m_dofIndex[basis + static_cast<std::size_t>(i)];
                if (g >= 0) w += m_shapeValues[basis + static_cast<std::size_t>(i)] * form[static_cast<std::size_t>(g)];
            }
            sum += w * m_area[p];
        }
        return sum;
    }

    /// Das Volumen einer Form je Abschnitt laengs y (KQ59 a, fuer das Rohr in `Luftraum.hpp`): Abschnitt z reicht
    /// von `von` + z · `schritt` bis eins weiter; ein Gauss-Punkt davor oder dahinter zaehlt zum ersten bzw. letzten.
    /// Die Summe ist `volumen(form)` bis auf die Rundung.
    [[nodiscard]] std::vector<double> volumeAlongTube(const std::vector<double>& form, double from, double step, int sections) const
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
                if (g >= 0) w += m_shapeValues[basis + static_cast<std::size_t>(i)] * form[static_cast<std::size_t>(g)];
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
        if (m_energy != nullptr) out.materialShare = m_energy->shares(mode.form);
        out.lossFactor = lossFactorFromShares(m_damping, mode.frequencyHz, out.materialShare, m_materialLoss);
        if (!m_springs.empty())
        {
            // KQ49 a: die Energie in den Federn traegt deren Verlustfaktor, der Rest den der Platte
            double uSprings = 0.0, loss = 0.0;
            for (const Spring& f : m_springs)
            {
                const double w = valueAt(f.place, mode.form);
                const double u = 0.5 * f.stiffness * w * w;
                uSprings += u;
                loss += u * f.lossFactor;
            }
            double uPlate = 0.0;
            if (m_energy != nullptr)
                for (const double u : m_energy->perMaterial(mode.form)) uPlate += u;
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
        for (const Sampling& a : m_bridge) out.atBridgePoint.push_back(valueAt(a, mode.form));

        const double k = 2.0 * std::numbers::pi * mode.frequencyHz / m_air.speedOfSound;
        // die Rueckseite: umgekehrtes Vorzeichen, oberhalb schattenHz mit erster Ordnung abgeschattet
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
                if (g >= 0) w += m_shapeValues[basis + static_cast<std::size_t>(i)] * mode.form[static_cast<std::size_t>(g)];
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
    std::vector<Spring> m_springs;                ///< die Federn an Punkten (KQ49 a); leer = keine
    std::vector<int> m_dofIndex;                ///< je Gauss-Punkt nk Plaetze von w (−1 = gehalten)
    std::vector<double> m_shapeValues;               ///< je Gauss-Punkt nk Ansatzwerte
    std::vector<double> m_area;              ///< je Gauss-Punkt Gewicht · |det J| (seine Flaeche)
    std::vector<double> m_y;                    ///< je Gauss-Punkt seine Lage y (KQ59 a: das Rohr laengs y)
    std::vector<std::vector<double>> m_distance;  ///< je Hoerort je Gauss-Punkt R
    std::vector<std::vector<double>> m_weight;  ///< je Hoerort je Gauss-Punkt Gewicht · |det J| / R
    BackSide m_backSide;
    bool m_hasBack = false;                             ///< Rueckseite an und ein Umriss da
    std::vector<std::vector<double>> m_distanceBack;  ///< je Hoerort je Gauss-Punkt R' ueber den Rand
    std::vector<std::vector<double>> m_weightBack;  ///< je Hoerort je Gauss-Punkt Gewicht · |det J| / R'
};

}  // namespace lumi::koerper
