/**
 * @file AirJet.hpp
 * @brief Class 9 (air jet and tube, stage 38): the jet across the mouth and its time step with the tube (38-7b)
 *
 * **Jet.** It leaves slit or lips with the velocity U and the height h and reaches the edge after the way W. The air that swings in the mouth with the
 * velocity v carries it along; at the slit it is held, so a wave starts there against the flow (Fletcher & Thwaites 1979 eqs. 14 to 16, Price et al. 2015
 * eqs. 7, 8). Its displacement at the edge per v is
 *
 *     η/v = (1 − exp(G − iωT)) / (iω),   T = W / (0.35·U),   G = (0.74·(1 − e^(−3κ)) − 0.37·κ) · W/b,   κ = ωT·b/W
 *
 * with the half width b = 0.4·h + 0.08·W there (FL16 a, FL18 a). The response depends on two numbers only, T and b/W: `JetResponses` keeps it on a grid of
 * both and a moving jet is a mixture of neighbours, renewed every millisecond. The growth has no phase of its own, so a part of the response would lie
 * before time 0; it is cut, and the numbers below were set with the response that is left (S327 to S331). Behind the wave a long smooth tail follows, up to a
 * fifth of the whole: from 2.7 ms on, four samples share one coefficient.
 *
 * **Source.** q = K·tanh((0.145·η − y₀)/b) is a momentum in the mouth, K = ρ·(4/π)·√(2hW)·b·V/W with the velocity V = U·√(0.4h/b) that
 * the jet still has. The factor 0.145 stands on the displacement, not on the source (FL21 a: measured loudness and timbre of the flutes).
 *
 * **Mouth.** Mass and radiation (`FlutePipe.hpp`), and behind the edge the loss of the flow that breaks away, ½ρ·(u/A)²/0.36. Mass, loss and tube are
 * solved together in one sample: a square root, no iteration.
 *
 * Pure C++ without Qt, deterministic. Derivation and comparison with recordings: `docs/modellierung/luftstrahl-rohr/`, S327 to S331.
 */
#pragma once

#include "InstrumentModels/common/TubeLoop.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace lumi::core_models::woodwind
{

inline constexpr double kJetWave = 0.35;      ///< velocity of the wave on the jet against U (FL16 a)
inline constexpr double kJetWidening = 0.08;  ///< half width gained per way (FL18 a)
inline constexpr double kJetDrive = 0.145;    ///< on the displacement (FL21 a)
inline constexpr double kEdgeVena = 0.36;     ///< square of the contraction behind the edge (Verge; Terrien et al. 2014 eq. 10)

/// The jet at a moment.
struct AirJet
{
    double velocity = 0.0;   ///< U [m/s]
    double heightM = 1e-3;   ///< h
    double wayM = 5e-3;      ///< W
    double aim = 0.0;        ///< y₀ / b: how far the edge lies beside its middle
    double meets = 1.0;      ///< the share of the mouth's width that it covers
};
[[nodiscard]] double halfWidthAtEdge(const AirJet& jet);

/// η/v as an FIR over T and b/W, each cell computed once on first use; shared by all notes of one rate.
class JetResponses
{
public:
    [[nodiscard]] static const JetResponses& at(int rate);
    /// Samples that share a coefficient in the tail.
    static constexpr std::size_t kShared = 4;
    /// Coefficients for one sample each, and behind them those for `kShared`; whole numbers of 16.
    [[nodiscard]] std::size_t head() const { return m_head; }
    [[nodiscard]] std::size_t tail() const { return m_tail; }
    [[nodiscard]] std::size_t length() const { return m_head + m_tail; }
    /// The response between the cells around `delayS` and `widthPerWay`; `out` and `work` have `length()` values.
    void mix(double delayS, double widthPerWay, std::vector<double>& out, std::vector<double>& work) const;
    /// The response itself (for tests).
    [[nodiscard]] static Complex displacement(double delayS, double widthPerWay, double hz);

private:
    explicit JetResponses(int rate);
    struct Cell
    {
        std::once_flag once;
        std::vector<double> fir;
    };
    [[nodiscard]] const std::vector<double>& cell(int delay, int width) const;

    int m_rate;
    std::size_t m_head, m_tail;
    std::unique_ptr<Cell[]> m_cells;
};

/// The opening between jet and tube.
struct JetMouth
{
    double areaM2 = 1e-4;          ///< open to the flow
    double massPerDensity = 20.0;  ///< in the time step (`lumpedMass`) [1/m]
};

/// Jet, mouth and tube in the time domain.
class JetRun
{
public:
    JetRun(const JetMouth& mouth, const Air& air, Pipe pipe);

    /// Jet and mass (as a factor on that of the mouth) run to these values within the next `samples`; the first call sets them at once.
    /// `areaM2`: open to the flow by then, 0 = that of the mouth.
    void move(const AirJet& jet, double massFactor, std::size_t samples, double areaM2 = 0.0);
    /// One sample; `jumpPa`: pressure of the turbulence over the mouth, `push`: what moves the jet at the edge from outside [half widths].
    /// Returns the forward wave for `soundOutside`.
    double step(double jumpPa = 0.0, double push = 0.0);

    /// The tube of another fingering joins behind the same mouth and the wave turns from the old one (0) to the new one (1), as in `ReedRun` (38-8a).
    void beginChange(Pipe next);
    void turn(double part);
    void endChange();
    [[nodiscard]] bool changing() const { return m_other.has_value(); }
    [[nodiscard]] double nextForward() const { return m_nextForward; }
    [[nodiscard]] double oldGain() const { return m_gain; }
    [[nodiscard]] double nextGain() const { return m_nextGain; }

    [[nodiscard]] double jetVelocity() const { return m_now.velocity + part() * (m_next.velocity - m_now.velocity); }
    /// Flow in the mouth in the last sample [m³/s].
    [[nodiscard]] double mouthFlow() const { return m_flow; }
    /// Displacement of the jet at the edge in the last sample [m].
    [[nodiscard]] double displacement() const { return m_eta; }

private:
    /// What the time step needs of a jet.
    struct State
    {
        double velocity = 0.0, halfWidth = 1e-3, strength = 0.0, offset = 0.0, mass = 0.0;
        double delay = 0.0, widthPerWay = 0.0;
        double area = 1e-4, loss = 0.0;
    };
    [[nodiscard]] State stateOf(const AirJet& jet, double massFactor, double areaM2) const;
    [[nodiscard]] double part() const { return m_samples > 0 ? static_cast<double>(m_at) / static_cast<double>(m_samples) : 1.0; }

    const JetResponses& m_responses;
    Pipe m_pipe;
    std::optional<Pipe> m_other;  // the next one during a change
    double m_gain = 1.0, m_nextGain = 0.0, m_nextForward = 0.0;
    Air m_air;
    double m_step, m_area, m_mass, m_resistance;
    State m_now, m_next;
    std::vector<double> m_firNow, m_firNext, m_work;
    bool m_set = false, m_sameFir = true;
    std::size_t m_samples = 0, m_at = 0;
    [[nodiscard]] double carried(const std::vector<double>& fir) const;
    /// The velocity in the mouth, and its sums over `kShared` samples: every fourth of them in a history of its own.
    History m_velocity;
    std::vector<History> m_sums;
    std::size_t m_phase = 0;
    double m_phi = 0.0, m_edge = 0.0, m_source = 0.0, m_flow = 0.0, m_eta = 0.0;
    std::uint64_t m_seed = 0x9E3779B97F4A7C15ull;  // of the tiny disturbance that a tone grows from
};

}  // namespace lumi::core_models::woodwind
