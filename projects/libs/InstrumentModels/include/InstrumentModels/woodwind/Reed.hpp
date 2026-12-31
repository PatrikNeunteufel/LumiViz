/**
 * @file Reed.hpp
 * @brief Class 8 (reed and tube, stage 37): the reed under the lip and its time step against the tube (37-7b)
 *
 * Per area, y towards the lay, opening h = H − y (`docs/modellierung/rohrblatt-rohr/2026-12-30_S325_pruefstand_zeitbereich.md` §1,
 * `…_S326_blatt_zeitschritt.md`):
 *   M·y″ + R·y′ + K·y + F_c·(1 + r_c·y′) = Δp + tongue,   Δp = mouth pressure − pressure in the mouthpiece
 *   F_c = k_c·⟨y − (H − y_c)⟩²
 *   u = w·max(h, 0)·√(2|Δp|/ρ)·sign(Δp) + S·y′
 * Volume of mouthpiece and tube in parallel (`Pipe`).
 *
 * **Single reed:** the lip sets spring and mass, the lay is the contact. **Double reed:** h = H·(1 − Δp/p_M)^1.5 (Grothe 2014 p. 85) through a
 * spring with two thirds of p_M/H and a contact from 0.6·H on, at most 5 % of p_M beside it.
 *
 * **Time step:** central differences; spring and opening taken at the known position, damping, contact and tongue implicit. The contact is the
 * difference quotient of its potential, (φ(y⁺) − φ(y⁻))/(y⁺ − y⁻), and therefore neither gains nor loses energy however light the reed
 * is (Chatziioannou & van Walstijn 2015). What is left per sample is one equation for y⁺ − y⁻ that rises strictly; without contact it
 * is solved in closed form, otherwise by Newton's method inside a bracket.
 *
 * **Closing of the slit:** max(h, 0) has a corner, and the partials it makes above half the rate fold back into the hearing range. The opening
 * therefore is the mean of max(h, 0) over the two samples the central difference spans, with the last velocity.
 *
 * **Turbulence (37-7e):** the jet breaks up in the mouthpiece; that is a jump of the pressure between the volume behind the reed and the tube,
 * `step` takes it as `jumpPa`. With 0 no sample changes.
 *
 * **Another fingering (37-8a):** two tubes at the same reed, each behind an ideal transformer: tube i gets the flow g_i·u, the mouthpiece the
 * pressure Σ g_i·p_i, with g₁² + g₂² = 1. The reed sees the impedance g₁²·Z₁ + g₂²·Z₂, the linear cross-fade of Maestre et al. (DAFx-18); and
 * because Σ p_i·g_i·u = p·u at every moment, the change itself neither gives nor takes energy, however fast it is.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <optional>

namespace lumi::core_models::woodwind
{

/// The four quantities the player sets with the lip.
struct Lip
{
    double closingPressurePa = 6000.0;  ///< single reed: without the lay; double reed: closes the slit
    double openingM = 0.5e-3;           ///< at rest
    double resonanceHz = 1500.0;
    double damping = 0.5;               ///< 1/Q
};

/// The reed under a lip, per area (see the file header).
struct Reed
{
    double mass = 0.27;       ///< M [kg/m²]
    double resistance = 1e3;  ///< R [Pa·s/m]
    double stiffness = 5e6;   ///< K [Pa/m]
    double areaM2 = 1e-4;     ///< S
    double openingM = 0.6e-3;  ///< H
    double widthM = 0.012;    ///< w
    double contact = 4e11;    ///< k_c [Pa/m²]
    double contactGapM = 0.04e-3;   ///< y_c
    double contactDamping = 0.0;  ///< r_c [s/m]
};

/// The reed of `shape` under `lip`.
[[nodiscard]] Reed reedUnder(const ReedShape& shape, const Lip& lip);
/// The volume of air with the compliance of the spring.
[[nodiscard]] double equivalentVolume(const Reed& reed, const Air& air);

/// Reed, volume and tube in the time domain.
class ReedRun
{
public:
    /// `volumeM3`: mouthpiece and compliance of the reed together (`Woodwind::playedVolumeM3`); what the reed itself has is taken off.
    ReedRun(const Reed& reed, double volumeM3, const Air& air, Pipe pipe);

    /// Another lip from the next sample on.
    void setReed(const Reed& reed);
    /// The reed lies on the lay at rest (before the first sample of a tongued note).
    void close();
    /// The tongue has pulled the reed this far beyond its rest and lets go (*Slap*).
    void pull(double depthM);
    /// One sample with the pressure in the mouth; the tongue holds the reed at `tongueM` or further towards the lay (≤ 0: away);
    /// it is a stiff spring, held at the full opening it leaves some percent of the slit open.
    /// Returns the forward wave for `soundOutside`.
    double step(double mouthPa, double tongueM = 0.0, double jumpPa = 0.0);

    /// The tube of the next fingering joins, silent and with the gain 0.
    void beginChange(Pipe next);
    /// Turns from the old tube (0) to the new one (1): the gains are cosine and sine of a quarter turn.
    void turn(double part);
    /// The old tube leaves.
    void endChange();
    [[nodiscard]] bool changing() const { return m_next.has_value(); }
    /// During a change: the forward wave of the new tube in the last sample, and the gains of both.
    [[nodiscard]] double nextForward() const { return m_nextForward; }
    [[nodiscard]] double oldGain() const { return m_gain; }
    [[nodiscard]] double nextGain() const { return m_nextGain; }

    [[nodiscard]] double mouthpiecePressure() const { return m_p; }
    [[nodiscard]] double opening() const { return m_reed.openingM - m_y; }  ///< negative inside the lay
    /// The velocity of the jet through the slit in the last sample [m/s], 0 while it is closed or the air flows back.
    [[nodiscard]] double jetVelocity() const;
    /// The air through the slit in the last sample [m³/s], negative while it flows back (37-8d).
    [[nodiscard]] double slitFlow() const;
    /// The most Newton steps a sample has needed so far (for tests).
    [[nodiscard]] int mostSteps() const { return m_mostSteps; }

private:
    Reed m_reed;
    Pipe m_pipe;
    std::optional<Pipe> m_next;
    double m_gain = 1.0, m_nextGain = 0.0, m_nextForward = 0.0;
    Air m_air;
    double m_step, m_volumeM3, m_flowPerRoot = 0.0, m_yVolume = 0.0;
    double m_y = 0.0, m_y1 = 0.0;              // position now and one sample ago
    double m_p = 0.0, m_volumeFlow = 0.0, m_drop = 0.0, m_meanOpening = 0.0;
    int m_mostSteps = 0;
};

}  // namespace lumi::core_models::woodwind
