/**
 * @file ThermalFriction.hpp
 * @brief InstrumentModels, family 3 (bow and string): the friction of the rosin, thermal and elasto-plastic
 *        (Instrumente_IC_Konzept.md stage 36-7, BO6 a)
 *
 * After van Walstijn et al. 2026 Eq. (8) to (32), constants Tab. 1 (a cello G string; chosen there, not measured), one
 * contact point, implicit per tick. The equations are those of the test bench of 36-3
 * (`docs/modellierung/bogen-saite/2026-12-26_S312_pruefstand_reibung.md`); what is new is how they are solved:
 *
 * - **State**: x = σ₀ z, the friction force over the bow force (z the bristle deflection), and the contact temperature τ.
 * - **Steady friction** µ_str(v) needs the steady temperature τ_ss, the root of (b √(v / F′) + c) τ = µ_ss(τ) v. With
 *   w = v / (b √(v / F′) + c) that is τ / µ_ss(τ) = w: µ_str depends on w alone. One table over w therefore holds for every
 *   bow force and speed, and nothing has to be prepared per note or while the force changes.
 * - **One tick**: string, hair and bristle are linear in x, so the relative velocity is v = c − K x and one unknown is left.
 *   Newton from the x of the last tick; where that does not settle, the root next to it in a bracket. Two passes: the first
 *   with the old temperature, the second with the new one.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <memory>
#include <vector>

namespace lumi::core_models::bow
{

/// The constants of the friction and of the bow hair.
struct FrictionValues
{
    double muStatic = 1.05;         ///< µ_s, cold rosin
    double muDynamic = 0.3;         ///< µ_d, hot rosin
    double stiffness = 1.0e6;       ///< σ₀, 1/m (bristle force over bow force and deflection)
    double softening = 25.0;        ///< τ_g, K: the temperature at which the rosin softens
    double shearFloor = 0.4;        ///< y_a: what is left of the shear strength of hot rosin
    double breakaway = 0.5;         ///< χ: the elastic share of the deflection
    double heatCapacity = 1.0e-6;   ///< a_T
    double heatByMotion = 0.22;     ///< b_T: heat carried off by the moving string
    double heatLoss = 1.0e-4;       ///< c_T: heat lost at rest
    double hairWidth = 0.01;        ///< width of the hair on the string, m
    double hairMass = 0.62;         ///< per m of width, kg/m
    double hairStiffness = 11.0e6;  ///< per m of width, N/m²
    double hairDamping = 1000.0;    ///< per m of width, N s/m²

    [[nodiscard]] bool operator==(const FrictionValues&) const = default;
};

/// µ_str over w (see header), once per set of constants.
class SteadyFriction
{
public:
    explicit SteadyFriction(const FrictionValues& values);
    /// µ_str at `w` ≥ 0; `slope` receives dµ/dw.
    [[nodiscard]] double at(double w, double& slope) const
    {
        const double u = w / (w + kHalf), place = u * kNodes;
        int i = static_cast<int>(place);
        if (i > kNodes - 1) i = kNodes - 1;
        const double step = m_table[static_cast<std::size_t>(i) + 1] - m_table[static_cast<std::size_t>(i)];
        const double back = kHalf / ((w + kHalf) * (w + kHalf));
        slope = step * kNodes * back;
        return m_table[static_cast<std::size_t>(i)] + (place - i) * step;
    }

private:
    static constexpr int kNodes = 4096;
    static constexpr double kHalf = 40.0;  ///< the table is even in w / (w + kHalf); the rosin softens around it
    std::vector<double> m_table;
};

class ThermalFriction
{
public:
    ThermalFriction(const FrictionValues& values, std::shared_ptr<const SteadyFriction> steady, double rate);

    /// One tick: `bow` the speed of the bow stick, `free` the string surface without the force of this tick (m/s),
    /// `admittance` the velocity of the string per force of the same tick, `normal` the bow force (N). Gives the force on
    /// the string, N.
    double step(double bow, double free, double admittance, double normal);

    /// Hair against string after the last tick, m/s: about 0 while the string sticks.
    [[nodiscard]] double relative() const { return m_relative; }
    [[nodiscard]] double temperature() const { return m_temperature; }
    /// How often the bracket was needed (for measurements).
    [[nodiscard]] long searches() const { return m_searches; }

private:
    /// What does not change within a pass.
    struct Pass
    {
        double c = 0.0, k = 0.0;       ///< v = c − k x
        double shear = 1.0;            ///< y(τ)
        double elastic = 0.0;          ///< σ₀ z_ba: below it the bristle only bends
        double perRoot = 0.0;          ///< b_T / √F′
    };
    double residual(const Pass& p, double x, double* slope) const;
    double solve(const Pass& p, double start);

    FrictionValues m_values;
    std::shared_ptr<const SteadyFriction> m_steady;
    double m_dt;
    double m_x = 0.0, m_temperature = 0.0, m_hair = 0.0, m_hairSpeed = 0.0, m_relative = 0.0;
    long m_searches = 0;
};

}  // namespace lumi::core_models::bow
