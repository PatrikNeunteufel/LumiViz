/**
 * @file Modal.hpp
 * @brief InstrumentCore: the modal core — modes as complex poles with a share from the exciter to the pickup,
 *        impulse invariance, sum of the modes as the tone, tail from the weakest damping; plus the
 *        exciter interface for an impulse (hammer, mallet, stick) in the time domain against the displacement of the
 *        core (IC AUFTRAG_BAU §3)
 *
 * Adopted from IC `rechnung/gemeinsam/Modal.hpp` (`bb7e6d6`); only namespace and this header changed
 * (Instrumente_IC_Konzept.md IK2-2 a, KN2 a; adoption journal). Without users in LumiViz until 34d — the hammer tone
 * computes its modes itself (`src/loop/HammerTone.cpp`, stays verbatim, IK2-2 a); the users are the cores of
 * classes 4 and 5 (34g, 34h).
 *
 * Modelled on `HammerTone.cpp` of the app (Bank, Zambon & Fontana 2010): one state z (complex) per mode, the displacement
 * is Im(z), one step is z ← p·(z + e·F·Δt) with p = e^(λΔt) — the mode sees the force only in the next
 * step (impulse invariance, Bank 2010 eq. 10), no delay-free loop with the exciter. During the
 * contact the impulse is computed `oversampling` times finer (original: eight times; Rucz & Ulveczki 2021 name for the
 * mallet "an oversampling of 100–200 times" — the class chooses).
 *
 * **One mode** (units): a force F [N] at the excitation point drives the modal coordinate q with
 * q̈ + 2σq̇ + ω²q = φ_in·F/m. With λ = −σ + iω_d the impulse response of the displacement at the pickup is
 * h(t) = (φ_in·φ_out / (m·ω_d))·e^(−σt)·sin(ω_d t) = Im(e·e^(λt))·φ_out with e = φ_in/(m·ω_d). The output of a
 * mode is `out`·Im(z) — displacement, force at the bridge or radiation weight, depending on the class.
 *
 * The contact (`ImpulseExciter`): a mass m_A with velocity v0 against the displacement y(x_s) = Σ φ_n q_n; the
 * force from the compression δ = y_A − y(x_s) [mm] after Stulov (hysteresis, like the hammer of the original, HU3-1 c):
 * F = F0·[φ − (ε/τ)·∫φ·e^(−(t−ξ)/τ)dξ], φ = δ₊^p, F0 = Q0/(1 − ε); with ε = 0 the Hertz spring F = Q0·δ^p (mallet after
 * Rucz & Ulveczki 2021 eq. 6: p = 3/2). Below zero the felt does not pull. A second form after Hunt–Crossley
 * F = k·δ^α·(1 + λ_HC·δ̇) is available as a switch (felt/neoprene in the Rhodes, Pfeifle 2017 — report only).
 *
 * The same call gives the same values (fixed order, E1 a). Pure C++.
 */
#pragma once

#include <array>
#include <complex>
#include <cstdint>
#include <vector>

namespace lumi::core_models
{

using Complex = std::complex<double>;

/// −60 dB: e^(−σ·T60) = 1/1000.
inline constexpr double kLn1000 = 6.907755278982137;

/// σ from a decay time T60 in s.
[[nodiscard]] inline double sigmaFromT60(double t60S) { return kLn1000 / t60S; }

/// A mode during the calculation.
struct Mode
{
    Complex lambda;            ///< −σ + iω_d in 1/s
    Complex input;           ///< what a force impulse of 1 N·s at the excitation point yields (φ_in/(m·ω_d), or complex)
    double pickupPoint = 0.0;      ///< φ at the contact point: the displacement there per unit of Im(z)
    /// weight at the output: the output is Im(out·z) — real for the displacement (pickup, bridge), λ·g for the
    /// velocity, λ²·g for the acceleration (radiation) of a freely oscillating mode
    Complex out{0.0, 0.0};
    Complex state{0.0, 0.0};
};

/// What the output of a mode is.
enum class Output
{
    Displacement,
    Velocity,
    Acceleration,
};

/// A mode from its real quantities: frequency f [Hz] (damped), decay time T60 [s], modal mass m [kg],
/// shape value at the excitation point, at the contact point (usually the same) and weight at the output (times λ or λ²).
[[nodiscard]] Mode modeFrom(double hz, double t60S, double massKg, double phiIn, double phiContact, double weightOut,
                           Output output = Output::Displacement);

/// A bank of modes with impulse invariance.
class ModalBank
{
public:
    ModalBank() = default;
    ModalBank(std::vector<Mode> modes, double rate);

    [[nodiscard]] const std::vector<Mode>& modes() const { return m_modes; }
    [[nodiscard]] std::vector<Mode>& modes() { return m_modes; }
    [[nodiscard]] double rate() const { return m_rate; }

    /// The displacement at the contact point: Σ pickup·Im(z).
    [[nodiscard]] double displacement() const;
    /// The output: Σ Im(out·z).
    [[nodiscard]] double output() const;
    /// One step of length Δt = 1/(rate·division) with the force F [N] at the excitation point.
    void step(double force, int division = 1);
    /// One step without force.
    void stepFree();
    /// Raise the damping of every mode to at least `sigma` (damper: it shortens, it never lengthens; Bank 2010
    /// p. 12). With `sigma` ≤ 0 the original one.
    void damp(double sigma);

    /// Let the modes ring out freely, one phasor per mode (as in the original): adds
    /// `frames − ab` values of the output into `sum` from `ab` on; a damper acts from `damperStart` on with
    /// `sigmaDamper` (≤ 0: none). A mode ends when it lies 140 dB below the whole.
    void ringOut(std::vector<double>& sum, std::int64_t from, std::int64_t frames, std::int64_t damperStart = -1,
                   double sigmaDamper = 0.0) const;

private:
    void setUpPoles();
    std::vector<Mode> m_modes;
    std::vector<Complex> m_pol;
    std::vector<Complex> m_poleFine;
    std::vector<Complex> m_poleDamper;
    int m_divisionFine = 0;
    double m_rate = 48000.0;
};

/// The impulse response of the output to a force impulse of 1 N·s, `frames` values (without contact).
[[nodiscard]] std::vector<double> impulseResponse(const std::vector<Mode>& modes, double rate, std::int64_t frames);

/// This many samples until the least damped mode has fallen by `db` (at most `maxFrames`).
[[nodiscard]] std::int64_t tailFrames(const std::vector<Mode>& modes, double rate, double db, std::int64_t maxFrames);

// --- a coupled pair (rotating-wave approximation) ------------------------------------------------------------

/// The exact exponential matrix of a pair ż = M·z with M = [[λ_a, −iκ], [−iκ, λ_b]] over Δt (row by row
/// e00, e01, e10, e11). Two modes of almost equal frequency, coupled through κ [1/s] (resonator, tonebar, bridge of the
/// hammered dulcimer); the eigenvalues (λ_a + λ_b)/2 ± √(((λ_a − λ_b)/2)² − κ²). At κ = |σ_a − σ_b|/2 they coincide
/// (degeneracy, L11) — the closed form stays continuous there.
[[nodiscard]] std::array<Complex, 4> pairStep(Complex lambdaA, Complex lambdaB, double kappa, double dt);
/// The same with an arbitrary (symmetric) coupling c on the off-diagonal: M = [[λ_a, c], [c, λ_b]] — e.g. the
/// loss at the bridge c = −σ_V between two strings as in the course of the original.
[[nodiscard]] std::array<Complex, 4> pairStepWith(Complex lambdaA, Complex lambdaB, Complex c, double dt);

// --- the impulse ----------------------------------------------------------------------------------------------

/// The quantities of a striking exciter (hammer, mallet, stick).
struct ImpulseExciter
{
    double massKg = 0.025;  ///< the mass of the head
    double q0 = 1.0;         ///< stiffness in N/mm^p (under slow load)
    double p = 1.5;          ///< Exponent
    double eps = 0.0;        ///< hysteresis ε (Stulov), 0 … 0.999
    double tauS = 0.0;       ///< Relaxation τ in s
    bool huntCrossley = false;  ///< instead of Stulov: F = q0·δ^p·(1 + lambdaHc·δ̇[mm/s])
    double lambdaHc = 0.0;   ///< s/mm
};

/// What happened during the impulse.
struct ImpulseMeasurement
{
    double contactS = 0.0;      ///< from the first to the last pressure
    double forcePeakN = 0.0;
    std::int64_t frames = 0;    ///< this many samples the impulse computed (output in `sum`)
    int contacts = 0;           ///< how many times the head made contact anew (double strike ≥ 2)
};

/// Compute the impulse: the head hits the bank at the contact point with `tempo` [m/s]; per coarse sample the output
/// goes into `sum` (from 0 on), computed more finely with `oversampling`; ends when the head has been free for `freeS`
/// and moves away, at the latest after `maxS`. The bank keeps its state (then `ringOut`).
ImpulseMeasurement applyImpulse(ModalBank& bank, const ImpulseExciter& exciter, double tempo, std::vector<double>& sum, int oversampling,
                    double maxS = 0.03, double freeS = 0.001);

}  // namespace lumi::core_models
