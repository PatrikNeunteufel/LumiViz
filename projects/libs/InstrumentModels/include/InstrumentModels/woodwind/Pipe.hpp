/**
 * @file Pipe.hpp
 * @brief Class 8 (reed and tube, stage 37): the tube of one fingering in the time domain (37-7a; RO13 a, RO15 a)
 *
 * The tube is what the reed sees at its input: p[n] = `previous()` + `passThrough()`·u[n], solved in the same sample with the reed —
 * the interface of `WaveLoop` and `ModalCore`. Derivation, measurements and the rejected sum of modes:
 * `docs/modellierung/rohrblatt-rohr/2026-12-30_S325_pruefstand_zeitbereich.md` §4 and `…_S325_weg_der_staerke.md` §1.
 *
 * **Whole tube (RO13 a):** the reflection of the whole bore at the input, an FIR of 2048 samples (bassoon 4096: with 2048 its second to
 * fourth resonance lie up to 15 cents off whatever the mass, S326). A cone behaves like a cylinder with
 * a mass in parallel at its input; the mass runs as a state of its own (trapezoidal rule) and the reflection is taken without it —
 * it becomes short. The real part of the impedance does not change, the tube stays passive.
 *
 * **Tube divided at the register hole (RO15 a)** for fingerings on the second or third resonance: above the open hole nearest to the input a
 * two-port (four FIR of 512 samples), below it the reflection of the rest, between them the hole with mass, resistance and the loss
 * of the jet: M·dU/dt + R·U + k·ρ/S²·|U|·U = p, k = K_h/1.2004, K_h = 0.5 for sharp edges (Szwarcberg et al. 2024 eq. 11, after
 * Dalmont et al. 2002). One square root per sample, no iteration. Without this loss the second register of the clarinet stays
 * silent. The small series term of the hole is left out.
 *
 * **Sound outside:** the mean pressure at 1 m (`radiatingFlow`) per forward wave of the reflection as a minimum-phase FIR of 2048
 * samples. In the divided tube this is the wave below the register hole, behind the jet, where the tube is linear; the sound of
 * the register hole itself is left out. `Pipe` only hands out the forward wave; `soundOutside` convolves the whole note with the FFT, because
 * nothing in the time step needs the result.
 *
 * The filters are valid for one rate (their lengths follow it); the core computes at 96 kHz (RO20 a): at 48 kHz the
 * partials of the closing slit fold back audibly. The lengths above are those at 48 kHz. `PipeSet` computes them on demand, once per fingering.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/StreamFir.hpp"
#include "InstrumentModels/common/TubeLoop.hpp"
#include "InstrumentModels/woodwind/Bores.hpp"

#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

namespace lumi::core_models::woodwind
{

/// The rate of the core (RO20 a).
inline constexpr int kPipeRate = 96000;
/// The rate the lengths in `PipeTaps` and `Woodwind::reflectionTaps` are given for.
inline constexpr int kTapsRate = 48000;
/// The loss coefficient of the jet at sharp edges.
inline constexpr double kJetLoss = 0.5;

/// Lengths of the filters in samples at `kTapsRate` (at a higher rate as many times longer), and the step of the cones.
struct PipeTaps
{
    std::size_t reflection = 0;    ///< 0 = as the instrument needs (`Woodwind::reflectionTaps`)
    std::size_t section = 512;     ///< each of the four responses between input and register hole
    std::size_t radiation = 2048;
    std::size_t fft = std::size_t{1} << 13;
    double stepM = 4e-3;  ///< see `Bore::stepM`; against 1 mm the resonances move by at most 0.3 cents
};

/// A reflection against a wave impedance with a mass in parallel.
struct ReflectionFilter
{
    double zc = 0.0;         ///< [Pa·s/m³]
    double inertance = 0.0;  ///< [kg/m⁴], 0 = none
    std::vector<double> reflection;
    std::vector<double> radiation;  ///< mean pressure at 1 m per forward wave
    StreamFilter stream;            ///< the reflection, prepared for the time step
};

/// The part between input and register hole, and the hole.
struct RegisterFilter
{
    double z1 = 0.0, z2 = 0.0;  ///< wave impedances at the input and at the hole
    std::vector<double> s11, s12, s21, s22;
    StreamFilter stream;  ///< the four, prepared for the time step: outputs at the input and at the hole
    double mass = 0.0, resistance = 0.0, areaM2 = 0.0;
};

/// The filters of one fingering.
struct PipeFilter
{
    int rate = kPipeRate;
    double density = 1.2;
    ReflectionFilter end;                   ///< of the whole tube, or of the part below the register hole
    std::optional<RegisterFilter> divided;  ///< set for a tube divided at the register hole
    std::vector<Complex> outside;           ///< spectrum of `end.radiation` for `soundOutside`; empty: it is computed there
};

/// The filters for a fingering: divided if it plays above the first resonance and has an open hole.
[[nodiscard]] PipeFilter pipeFilter(const Woodwind& w, const Fingering& fingering, const Air& air = airAt(26.85), int rate = kPipeRate,
                                    const PipeTaps& taps = {});
/// The hole at which `b` is divided: the open one nearest to the input; `b.holes.size()` without one.
[[nodiscard]] std::size_t registerHole(const Bore& b);
/// The input impedance that the filters have, without the loss of the jet (the linear tube).
[[nodiscard]] Complex pipeImpedance(const PipeFilter& f, double hz);

/// The mean pressure at 1 m from the forward waves of a note (`Pipe::after`), of the same length.
[[nodiscard]] std::vector<double> soundOutside(const PipeFilter& f, std::span<const double> forward);

/// The tube in the time domain. Keeps a reference to nothing: the filters are shared.
class Pipe
{
public:
    explicit Pipe(std::shared_ptr<const PipeFilter> filter, double jetLoss = kJetLoss);

    /// The pressure at the input from the past (without the flow of this sample).
    [[nodiscard]] double previous() const { return m_previous; }
    /// This much pressure per m³/s of flow in this sample.
    [[nodiscard]] double passThrough() const { return m_passThrough; }
    /// Enter the flow of this sample and advance by one sample; returns the forward wave for `soundOutside`.
    double after(double flow);
    [[nodiscard]] int rate() const { return m_f->rate; }
    /// Pressure at the register hole and flow out of it in the last sample (for tests; 0 for a whole tube).
    [[nodiscard]] double holePressure() const { return m_holePressure; }
    [[nodiscard]] double holeFlow() const { return m_holeFlow; }

private:
    /// Reflection with its mass; p = before + d·u.
    class End
    {
    public:
        explicit End(const ReflectionFilter& f, double step);
        [[nodiscard]] double before() const;
        [[nodiscard]] double pass() const { return m_pass; }
        double after(double pressure);  ///< returns the forward wave

    private:
        const ReflectionFilter* m_f;
        StreamFir m_reflection;
        double m_direct, m_yMass, m_pass, m_massFlow = 0.0, m_p = 0.0;
    };

    void renew();

    std::shared_ptr<const PipeFilter> m_f;
    End m_end;
    std::optional<StreamFir> m_above;  // the part above the register hole
    double m_step, m_jet = 0.0;
    double m_previous = 0.0, m_passThrough = 0.0;
    double m_holePressure = 0.0, m_holeFlow = 0.0;  // divided tube
};

/// The filters of an instrument, each fingering computed once on first use; usable from any thread.
class PipeSet
{
public:
    explicit PipeSet(Woodwind instrument, const Air& air = airAt(26.85));

    [[nodiscard]] const Woodwind& instrument() const { return m_instrument; }
    /// The filters of a sounding key, or nullptr if the instrument has no fingering for it.
    [[nodiscard]] std::shared_ptr<const PipeFilter> at(int key) const;
    /// Computes the filters of these keys on the pool (unknown ones are skipped).
    void prepare(std::span<const int> keys) const;

private:
    struct Slot
    {
        std::once_flag once;
        std::shared_ptr<const PipeFilter> filter;
    };
    Woodwind m_instrument;
    Air m_air;
    std::unique_ptr<Slot[]> m_slots;
};

}  // namespace lumi::core_models::woodwind
