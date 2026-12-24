/**
 * @file Tube.hpp
 * @brief Common: the tube core for classes 7, 8, 9 and the resonator of class 4 — input impedance from
 *        a bore (transfer matrices with wall losses, radiation at the open end), modes of the
 *        input impedance per fingering, coupling to an exciter in the time domain (FRAGEN_KONSOLIDIERT T5 a, decision
 *        Patrik 2026-10-29; `gemeinsam/rohr.md` §3)
 *
 * **Bore → impedance** (`gemeinsam/rohr.md` §3 item 1): per section a truncated cone (cylinder as a special case);
 * the matrix of a cone in spherical waves after Benade/Fletcher & Rossing (textbook, equation from memory —
 * **open**: not checked against a source in the repo; verified on the closed cases cylinder open/closed
 * and cone), the wall losses as a complex wavenumber
 * Γ = (iω/c)·[1 + (1 − i)/(√2·r_v)·(1 + (γ − 1)/√Pr)], r_v = a·√(ωρ/η) (first-order approximation for large r_v,
 * Keefe 1984 / Chaigne & Kergomard 2016 — **from memory only, open**), for the cone with the mean radius;
 * at the open end the unflanged radiation after Levine–Schwinger in the small-ka approximation:
 * Z_r = Z_c·[(ka)²/4 + i·0.6133·ka] (open as above; valid for ka < 1 — `gueltigBisHz` holds that limit).
 *
 * **Impedance → modes** (F-R1 a: "modes of the input impedance per fingering"): per peak of |Z| (reed, lip:
 * closed input) or of |Y| (jet: open input) a second-order resonance
 * Z_n(s) = C_n·s / (s² + (ω_n/Q_n)·s + ω_n²), ω_n and Q_n from the peak and its half-power width, C_n = Z_n,max·ω_n/Q_n.
 *
 * **Coupling in the time domain** (F-R6 a: "coupling to the exciter via traveling waves … as in Maestre 2018"):
 * per mode one complex state with impulse invariance; the pressure at the input is p[n] = p_before[n] + D·u[n] — the part
 * from the past and the pass-through D = ½·Σ C_n·Δt of the current flow (the impulse response jumps at t = 0
 * to Σ C_n; the sampled jump counts half, otherwise the core lies about 10 % too high between the peaks). The exciter
 * thus solves its equation u = F(p) within the same sample (without a delay of one sample), then `after(u)` enters the
 * flow. **Deviation from the design (with reason):** Maestre 2018 couples via the reflection (traveling waves) instead
 * of via the impedance; both describe the same linear tube, and the form with pass-through solves the delay-free
 * loop just as well (the exciter sees p⁻ or p_before as known). The waveguide pieces (slide, brassiness,
 * vocal tract, jet) attach to this core in classes 7–9 (`step` with variable delay).
 *
 * Taken from IC `rechnung/gemeinsam/` (original under `harvest/`), the calculation verbatim; changed
 * (Instrumente_IC_Konzept.md 34m-2, port journal J92): namespace and includes.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentCore/Modal.hpp"

#include <functional>
#include <string>
#include <vector>

namespace lumi::core_models
{

/// The air (20 °C, sea level) — textbook values, evidence level "calculation": ρ = 1.2041 kg/m³, c = 343.2 m/s,
/// η = 1.8205·10⁻⁵ Pa·s, γ = 1.4, Pr = 0.71 (open: from memory).
struct Air
{
    double density = 1.2041;
    double speedOfSound = 343.2;
    double viscosity = 1.8205e-5;
    double gamma = 1.4;
    double prandtl = 0.71;
};

/// Dry air at `celsius` after Benade / Keefe (Harrison-Harsley 2018 Tab. 2.4; with ΔT = T − 26.85 °C:
/// c = 347.23·(1 + 0.00166·ΔT) m/s, ρ = 1.1769·(1 − 0.00335·ΔT) kg/m³, η = 1.846·10⁻⁵·(1 + 0.0025·ΔT) Pa·s,
/// √Pr = 0.8410·(1 − 0.0002·ΔT), γ = 1.4017·(1 − 0.00002·ΔT); valid within ±10 K). 34m-10g-2a (LF1 a, S287): the air in
/// the played bore is `airAt(26.85)`; the default `Air{}` (20 °C, textbook values) stays as it is.
[[nodiscard]] Air airAt(double celsius);

/// A section of the bore: length and radius at the start and at the end (truncated cone; equal = cylinder).
struct Section
{
    double lengthM = 0.1;
    double radiusInM = 0.01;
    double radiusOutM = 0.01;
};

enum class Termination
{
    Open,        ///< Unflanged radiation, small-ka approximation (Levine–Schwinger, see header)
    Closed,  ///< rigid (resonator of the bar percussion instruments at the bottom)
    Ideal,        ///< Pressure 0 (without radiation, for analytical tests)
    /// Unflanged radiation over the whole range (34m-7a, LR20 a): R = −|R|·e^(−2ik·l) with the rational
    /// approximations of |R| and l/a after Silva, Guillemain, Kergomard, Mallaroni & Norris 2009 (J. Sound Vib. 322,
    /// Tab. 1; checked against the source in S253), x = (ka)²:
    /// |R| = (1 + 0.800·x) / (1 + 1.300·x + 0.266·x² + 0.0263·x³),
    /// l/a = 0.6133·(1 + 0.0599·x) / (1 + 0.238·x − 0.0153·x² + 0.00150·x³); Z_L = Z_c·(1 + R)/(1 − R).
    /// Equal to `Open` for small ka, for large ka Z_L approaches Z_c (derivation S250 §9.7 item 3).
    Unflanged,
};

/// A bore from the input (mouthpiece) to the end.
struct Bore
{
    std::vector<Section> sections;
    Termination end = Termination::Open;
    bool losses = true;
    /// A mute at the open end (class 7, T3b a): a Helmholtz resonator parallel to the radiation of the
    /// remaining area — Z_D = Z_c·(1/Q + i(ω/ω_D − ω_D/ω)); 0 Hz = without.
    double muteHz = 0.0;
    double muteQ = 5.0;
    double muteRemainder = 1.0;
    /// The cutoff frequency of a lattice of open tone holes behind the end (Benade; class 8 with the effective length
    /// per fingering): below it the end reflects like an open one, above it the wave travels on — Z_L → Z_c with the
    /// weight x⁸/(1 + x⁸), x = f/f_c (the shape of the transition is open; with x⁴ the resistance already damped the
    /// low modes); 0 Hz = without.
    double latticeLimitHz = 0.0;
    std::string origin;
};

/// The total length.
[[nodiscard]] double length(const Bore& b);

/// The chain matrix [p_in; U_in] = [[a, b], [c, d]]·[p_out; U_out] of the sections (without termination) at f.
struct ChainMatrix
{
    Complex a{1.0, 0.0}, b{0.0, 0.0}, c{0.0, 0.0}, d{1.0, 0.0};
};
[[nodiscard]] ChainMatrix chainMatrix(const Bore& b, double hz, const Air& air = {});

/// The termination impedance at the end (open: Levine–Schwinger approximated; unflanged: Silva et al. 2009; closed:
/// infinite → 1e300; ideal: 0).
[[nodiscard]] Complex terminationImpedance(const Bore& b, double hz, const Air& air = {});

/// The wavenumber Γ of a cylinder with radius r at f (with wall losses if `losses`).
[[nodiscard]] Complex wavenumber(double radiusM, double hz, const Air& air = {}, bool losses = true);

/// The input impedance Z = p/U [Pa·s/m³] at f.
[[nodiscard]] Complex inputImpedance(const Bore& b, double hz, const Air& air = {});

/// The wave impedance ρc/S at the input.
[[nodiscard]] double waveImpedance(const Bore& b, const Air& air = {});

/// A mode of the impedance.
struct ImpedanceMode
{
    double hz = 0.0;
    double q = 10.0;
    double peak = 0.0;  ///< |Z| or |Y| at the peak
};

/// The peaks of the input impedance (`admittance` = false) or input admittance (true) up to `toHz`, from a grid
/// with `stepHz` and refinement (golden section to 10⁻⁶ Hz), Q from the half-power width (−3 dB).
[[nodiscard]] std::vector<ImpedanceMode> impedanceModes(const Bore& b, double toHz, bool admittance = false,
                                                      double stepHz = 0.5, const Air& air = {});

/// The pass-through D = ½·Σ C_n / rate.
[[nodiscard]] double passThroughFrom(const std::vector<ImpedanceMode>& modes, double rate);

/// The same for an arbitrary magnitude curve (such as the impedance with a mouthpiece in parallel) from `fromHz` to `toHz`.
/// `maximum` > 0: the search ends after that many modes.
[[nodiscard]] std::vector<ImpedanceMode> modesFromMagnitude(const std::function<double(double)>& magnitude, double fromHz, double toHz,
                                                       double stepHz = 0.5, std::size_t maximum = 0);

/// The tube core in the time domain: modes of the impedance, p = p_before + D·u.
class TubeCore
{
public:
    TubeCore() = default;
    TubeCore(const std::vector<ImpedanceMode>& modes, double rate);

    /// The pressure from the past (without the flow of this sample).
    [[nodiscard]] double previous() const;
    /// The pass-through: this much pressure per m³/s of flow in this sample.
    [[nodiscard]] double passThrough() const { return m_passThrough; }
    /// Enter the flow of this sample and advance by one sample.
    void after(double flow);
    /// The modes.
    [[nodiscard]] std::size_t count() const { return m_pol.size(); }
    /// An output from the modes with complex weights per mode: Σ 2·Re(g_n·z_n) (such as the radiated pressure, if
    /// g_n is the ratio p_radiation/p_input at the mode).
    [[nodiscard]] double output(const std::vector<Complex>& weights) const;
    /// Crossfade the modes (fingering change, Maestre 2018): the states stay, pole and weight move linearly to the new ones
    /// in `steps` samples. Requires an equal number of modes, otherwise immediate.
    void fadeTo(const std::vector<ImpedanceMode>& modes, int steps);

private:
    void set(const std::vector<ImpedanceMode>& modes, std::vector<Complex>& pol, std::vector<Complex>& weight) const;
    double m_rate = 48000.0;
    std::vector<Complex> m_state;
    std::vector<Complex> m_pol;
    std::vector<Complex> m_weight;  // C·r: what u·Δt contributes
    std::vector<Complex> m_targetPole;
    std::vector<Complex> m_targetWeight;
    std::vector<Complex> m_polStart;
    std::vector<Complex> m_startWeight;
    int m_fade = 0;
    int m_fadeSteps = 0;
    double m_passThrough = 0.0;
};

/// The closed cases (for tests): a lossless cylinder of length L, ideally open at the end (p = 0),
/// has, with a closed input, peaks of Z at f_n = (2n − 1)·c/(4L); closed at the end at f_n = n·c/(2L).
[[nodiscard]] double cylinderPeakHz(double lengthM, int n, bool openEnd, const Air& air = {});

}  // namespace lumi::core_models
