/**
 * @file BowedString.hpp
 * @brief InstrumentModels, family 3 (bow and string): the bowed string as the sum of its modes
 *        (Instrumente_IC_Konzept.md stage 36-4, BO10 a; report
 *        `docs/modellierung/bogen-saite/2026-12-27_S314_bauart_schleife.md`)
 *
 * The string between bridge (x = 0) and finger or nut (x = L), hinged at both ends, with the bow at one point:
 *
 * - **Transverse modes** sin(n π x / L), modal mass m L / 2, ω_n² = (T k² + EI k⁴) / m with k = n π / L, decay after
 *   Valette σ_n = (T (η_F ω + η_A) + EI η_B k² ω) / (2 (T + EI k²)) — the quality per partial as Mansour 2016 gives it.
 * - **Finger** (BO17 a): a stopped note has a higher η_F than the open string, see `Finger`. The finger rests on the string
 *   whenever the length is shorter than the open one.
 * - **Torsion** likewise: fundamental c_R / (2 L), wave impedance Z_R, one quality for all modes. The bow drives both with
 *   the same force; the velocity of the string surface is their sum.
 * - **One tick**: each mode is a rotating complex state z, velocity Re z, displacement Re(z / λ), driven "exact for
 *   piecewise linear force" like the bridge modes of the plucked string. `approach` turns the modes by one tick and gives
 *   the velocity v_h at the bow without the force of this tick; the friction law solves v = v_h + G f with
 *   `admittance()`; `apply` puts f in. The bow needs no travel time of its own: every place works at every length.
 * - **Mute** (36-8c): a mass m at the bridge takes the force m dv/dt; the acceleration from three velocities (BDF2), which
 *   takes no energy from nothing at any frequency. The body gets, and radiates, what is left.
 * - **Band**: modes up to `kBandStop`, from `kBandPass` on they fade out (cos²) at bow and bridge alike, so a mode that
 *   leaves the band in a glide does so without a step.
 * - **Gliding length** (`glideTo`; vibrato, slide): frequency, decay and shape follow, each mode keeps E / ω (slow change
 *   of a length: Pakarinen et al. 2005, like ZG8 a) — there and back changes no level (GW5 a).
 * - **Jump of the length** (`jumpTo`; legato): displacement and velocity of the old shape are projected onto the modes of
 *   the new length. Longer: the new piece is at rest. Shorter: the finger holds the string where it takes it; its static
 *   triangle is taken out. What sounded only beyond the finger is lost, as on the instrument. Energy is never added: the
 *   kink at the finger would cost a stiff string a little bending energy, the state is scaled back by that.
 * - **Bridge**: rigid, or a body as modes at the bridge point. A moving bridge drives the fixed-end modes with its
 *   acceleration (y = w + y_s (1 − x / L)); force and velocity at the bridge are solved in the same tick.
 *
 * The step runs in four fixed lanes, scalar or with AVX without FMA (`common/Avx`, `tickWithAvx`): the same bits.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/common/RoundTrip.hpp"

#include <cstddef>
#include <vector>

namespace lumi::core_models::bow
{

/// The torsion of a string.
struct Torsion
{
    double speedRatio = 0.0;      ///< c_R / c_T (torsion against transverse wave); 0 = no torsion
    double impedanceRatio = 0.0;  ///< Z_R / Z_T
    double quality = 45.0;        ///< Q, the same for all modes

    [[nodiscard]] bool operator==(const Torsion&) const = default;
};

/// What the finger takes from a stopped note: added to η_F, `loss` · (open length / length)^`place`. The same for violin,
/// viola, cello and double bass, fitted to the plucked notes of Iowa up to partial 24
/// (`docs/modellierung/bogen-saite/2026-12-28_S317_abklingen_finger.md`, BO17 a).
struct Finger
{
    double loss = 3.66e-3;
    double place = 0.52;
};

/// The values of the string at this length: η_F with the finger if `length` is shorter than the open string.
[[nodiscard]] roundtrip::StringValues stoppedValues(const roundtrip::StringValues& string, double openLength, double length, const Finger& finger = {});
/// ω_n of the transverse mode `n` at the length `length`, rad/s.
[[nodiscard]] double modeOmega(const roundtrip::StringValues& string, double length, int n);
/// The decay rate σ_n of the transverse mode `n`, 1/s (amplitude e^(−σ t)); for a stopped note with `stoppedValues`.
[[nodiscard]] double modeDecay(const roundtrip::StringValues& string, double length, int n);

/// A mode of the body at the bridge point, in the direction of the bow.
struct BodyMode
{
    double hz = 0.0;
    double loss = 0.0;   ///< loss factor η = 1 / Q
    double shape = 0.0;  ///< shape value at the bridge point, 1/√kg
};

class BowedString
{
public:
    static constexpr double kBandPass = 18000.0;
    static constexpr double kBandStop = 20000.0;

    /// `longest` is the greatest length that will occur, m (the open string); the string starts at it. `bowPlace` is the
    /// distance of the bow from the bridge, m. Without `body` the bridge is rigid. Throws `std::invalid_argument` if a
    /// value is not usable (rate below 40 kHz, tension, mass or length not positive).
    BowedString(const roundtrip::StringValues& string, const Torsion& torsion, double longest, double bowPlace, double rate,
                const std::vector<BodyMode>& body = {}, const Finger& finger = {});

    /// One tick on: the velocity of the string surface at the bow without the bow force of this tick, m/s.
    [[nodiscard]] double approach();
    /// G: the velocity per bow force of the same tick, m/(N s).
    [[nodiscard]] double admittance() const { return m_admittance; }
    /// Puts the bow force of this tick in (N, on the string) and gives the force on the bridge, N.
    double apply(double force);

    /// The velocity of the bridge in this tick, m/s (0 if rigid).
    [[nodiscard]] double bridgeVelocity() const { return m_bridgeVelocity; }

    /// A mute of this mass (kg) sits on the bridge; `apply` then gives the force that is left for the body. Without a
    /// body nothing changes. To be set before the first tick.
    void setMute(double mass) { m_mute = mass; }

    /// The length changes slowly (vibrato, slide); at most `longest`.
    void glideTo(double length);
    /// The length jumps (legato); at most `longest`.
    void jumpTo(double length);
    /// The bow moves to this distance from the bridge, m.
    void setBowPlace(double bowPlace);

    [[nodiscard]] double length() const { return m_length; }
    /// The energy of the string, J (without the body).
    [[nodiscard]] double energy() const;
    /// The energy of the transverse mode `n` (from 1), J.
    [[nodiscard]] double modeEnergy(int n) const;
    /// How many transverse modes lie in the band at the present length.
    [[nodiscard]] int transverseModes() const { return m_transverse.inBand; }
    [[nodiscard]] int torsionModes() const { return m_torsional.inBand; }

private:
    /// One family of modes, field by field; the first `inBand` of them sound, the others are silent.
    struct Modes
    {
        std::vector<double> omega, lambdaR, lambdaI, poleR, poleI, b0R, b0I, b1R, b1I, zR, zI;
        std::vector<double> weight, shape;                 ///< fade of the band; sin(n π x / L) · weight / root
        std::vector<double> forceR, forceI, kickR, kickI;  ///< transverse only: bridge force per z, drive per change of v_s
        double root = 1.0;                                 ///< √ of the modal mass, the same for all modes
        int inBand = 0;

        void resize(std::size_t n);
        [[nodiscard]] std::size_t size() const { return zR.size(); }
        [[nodiscard]] std::size_t sounding() const { return static_cast<std::size_t>(inBand); }
        /// The modes that are computed: whole groups of four, the ones past `inBand` are zero.
        [[nodiscard]] std::size_t computed() const { return (sounding() + 3) & ~std::size_t{3}; }
    };

    void tune(Modes& m, bool transverse, bool gliding);
    void place(Modes& m);
    void updateAdmittance();
    void tuneAll(bool gliding);

    roundtrip::StringValues m_string;
    Torsion m_torsion;
    Finger m_finger;
    double m_longest = 0.0;
    double m_length = 0.0;
    double m_bowPlace = 0.0;
    double m_dt = 0.0;
    Modes m_transverse, m_torsional;
    double m_admittance = 0.0;
    double m_force = 0.0;

    Modes m_body;                ///< the body at the bridge; `inBand` its modes
    double m_bodyThrough = 0.0;  ///< its velocity per force of the same tick
    double m_kick = 0.0;  ///< the bridge force that a change of the bridge velocity takes away in the same tick
    double m_bridgeForce = 0.0, m_bridgeVelocity = 0.0, m_bridgeDisplacement = 0.0;
    double m_mute = 0.0, m_olderVelocity = 0.0;  ///< the mass of the mute, the bridge velocity two ticks ago
};

}  // namespace lumi::core_models::bow
