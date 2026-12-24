/**
 * @file ModalResonator.hpp
 * @brief Common: the modal resonator of algorithm version 2 (class 7, alphorn; 34m-7a after LR23 a, LR24 a) — poles from
 *        the transfer 1/(C·Z_L + D), complex residues for the input impedance, a bank of modes for the
 *        radiated pressure
 *
 * **Poles** (`docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §10.2, probe `…_S252_alphorn_pole.cpp`): the
 * input impedance Z = (A·Z_L + B)/(C·Z_L + D) and the transfer to the end H = 1/(C·Z_L + D) have the same denominator.
 * Per peak of |H| on a grid one pole from a local rational fit H ≈ R/(s − p) + c (complex least
 * squares in the window around the peak: 0.35 times the distance to the nearest neighbor, at most 12 Hz). The Q factors
 * from the
 * half-power width of |Z| (`impedanceModes`) were wrong from about 1 kHz on (Q 1.1–1.7 instead of 66–92).
 *
 * **Residues** (§10.2, probe `…_S252_alphorn_komplex.cpp`): the sampled form
 * Z_d(f) = Δt·Σ [g_n/(1 − e^{p_n Δt}·z⁻¹) + conj.], z = e^{iωΔt}, with complex weights g_n, fitted to a target
 * (least squares, relative weighting 1/|target|, step 1 Hz). For the input impedance 32 poles, fitted up to the
 * last pole: passive (smallest real part up to 24 kHz +0.16 MΩ), peaks 1–22 ≤ 1.4 cents and −8.5 %, threshold B/A
 * 1.03–1.20; more poles are either not passive or less accurate.
 *
 * **In the time step** (§10.2): z_n[k] = e^{p_nΔt}·z_n[k−1] + Δt·u[k], p[k] = Σ 2·Re(g_n·z_n[k]); hence
 * p = before + D·u with before = Σ 2·Re(g_n·e^{p_nΔt}·z_n[k−1]) and the pass-through D = Δt·Σ 2·Re g_n (the same
 * interface as `WaveLoop` and `TubeCore`). The output computes without back-reaction on the lip (the
 * radiated pressure depends only on the flow of the lip): after LR27 a a bank for the poles up to 6 kHz and an FIR with
 * 1024 taps, fitted jointly up to 20 kHz to the pressure from the power after LR26 a (`OutputFilter`, `TubeOutput`).
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/Polbank.hpp"
#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/TubeLoop.hpp"

#include <functional>
#include <vector>

namespace lumi::core_models
{

/// A pole of the transfer.
struct TransferPole
{
    double hz = 0.0;           ///< |s|/2π
    double q = 0.0;            ///< −|s|/(2·Re s)
    Complex s{0.0, 0.0};       ///< rad/s
};

/// The transfer to the end H = 1/(C·Z_L + D) at f.
[[nodiscard]] Complex transferToEnd(const Bore& b, double hz, const Air& air = {});

/// The poles from the peaks of |H| up to `toHz` (grid `gridHz` from 15 Hz, see header).
[[nodiscard]] std::vector<TransferPole> polesFromTransfer(const Bore& b, double toHz, double gridHz = 0.25,
                                                                const Air& air = {});

/// A sum of modes in the sampled form.
struct ModeSum
{
    int rate = 48000;
    std::vector<Complex> pol;      ///< e^{p·Δt}
    std::vector<Complex> weight;  ///< g_n

    /// Z_d(f).
    [[nodiscard]] Complex at(double hz) const;
    /// D = Δt·Σ 2·Re g_n.
    [[nodiscard]] double passThrough() const;
};

/// The complex weights for the poles `pole`, fitted to `target` from `fromHz` to `toHz` (see header).
[[nodiscard]] ModeSum fitResiduals(const std::vector<TransferPole>& pole, const std::function<Complex(double)>& target,
                                       double fromHz, double toHz, int rate, double stepHz = 1.0);

/// The mean of Re `target` from `fromHz` to `toHz` on the grid `stepHz`.
[[nodiscard]] double meanRealPart(const std::function<Complex(double)>& target, double fromHz, double toHz, double stepHz = 5.0);

/// The high-pass K·s/(s + ω_c) = K − K·ω_c/(s + ω_c) in the sampled form: K as pole 0 (without memory) and a
/// real pole e^{−ω_c·Δt} with the weight −K·ω_c/2 (impulse-invariant). Real part K·ω²/(ω² + ω_c²) ≥ 0.
[[nodiscard]] ModeSum highPassAboveBand(double k, double fcHz, int rate);

/// RT3 e (Patrik S274): like `fitResiduals`, plus a high-pass above the band of the poles (`highPassAboveBand`) with the
/// corner `fcHz`, K such that the real part of Z_d from 200 Hz past `toHz` up to 20 kHz averages `remainderOhm` at
/// every rate — otherwise the remainder of the sampling Δt·Σ Re g would stay there (at 48 kHz 0.51 MΩ on the alphorn,
/// at 96 kHz half of it). The residues are fitted to Z − H (four passes). A fixed remainder instead of the high-pass
/// (RT3 a, RT3 d) made the sum non-passive: it also acts in the valleys below the band, where the exact Re Z is much
/// smaller (probes `docs/modellierung/lippe-rohr/proben/2026-12-14_S274_zr1.md` §4). `kOut`: K.
[[nodiscard]] ModeSum fitResidualsWithHighPass(const std::vector<TransferPole>& pole, const std::function<Complex(double)>& target,
                                                  double fromHz, double toHz, int rate, double remainderOhm, double fcHz, double* kOut = nullptr);

/// The smallest real part of Z_d on the grid `fromHz` … `toHz` (passivity: ≥ 0); `wo` the frequency.
[[nodiscard]] double smallestRealPart(const ModeSum& m, double fromHz, double toHz, double stepHz = 2.0, double* where = nullptr);

/// The resonator in the time step (input impedance).
class ModalCore
{
public:
    ModalCore() = default;
    explicit ModalCore(const ModeSum& m);

    /// The pressure from the past (without the flow of this sample).
    [[nodiscard]] double previous() const { return m_before; }
    /// This much pressure per m³/s of flow in this sample.
    [[nodiscard]] double passThrough() const { return m_passThrough; }
    /// Enter the flow of this sample and advance by one sample.
    void after(double flow);

private:
    PoleBank m_bank;  ///< Weight = residue · pole (34m-7c: `gemeinsam/Polbank`)
    double m_dt = 1.0 / 48000.0;
    double m_passThrough = 0.0;
    double m_before = 0.0;
};

/// The pressure at 1 m per flow at the input of a bore: iωρ/(4π)·H(f) times the radiation factor after LR26 a
/// (`radiationFactor`, linear between the bins).
class RadiationPerFlow
{
public:
    RadiationPerFlow(const Bore& b, int rate, const Air& air = {});
    [[nodiscard]] Complex operator()(double hz) const;

private:
    Bore m_bore;
    Air m_air;
    int m_rate;
    std::vector<Complex> m_factor;
};

/// The output of a bore without back-reaction (LR27 a, Patrik S269): a bank of modes for the poles of the transfer
/// and an FIR, fitted jointly — with the termination after Silva the bell radiates broadband above about 2 kHz;
/// the bank alone missed that by 2.2–3.8 dB, bank (113 poles up to 6 kHz) and FIR 1024 match to 0.18 dB up to 12 kHz and
/// 0.02 dB up to 20 kHz (`docs/modellierung/lippe-rohr/proben/2026-12-13_S269_messfall_34m7a.md` §2, §5).
struct OutputFilter
{
    ModeSum bank;
    std::vector<double> fir;
    /// The response at f (sampled form of the bank plus FIR).
    [[nodiscard]] Complex at(double hz) const;
};

/// Bank and FIR (`firTaps`) fitted jointly to `target`, least squares with relative weighting: 30 Hz–2 kHz in 1 Hz steps,
/// above that up to `toHz` in 5 Hz steps (weighted by √5 so that every hertz counts the same).
[[nodiscard]] OutputFilter fitOutput(const std::vector<TransferPole>& pole, const std::function<Complex(double)>& target,
                                          std::size_t firTaps, int rate, double toHz = 20000.0);

/// The output in the time step.
class TubeOutput
{
public:
    TubeOutput() = default;
    explicit TubeOutput(const OutputFilter& f);
    /// Enter the flow of this sample; returns the output of this sample.
    double step(double flow);

private:
    PoleBank m_bank;  ///< 34m-7c: `gemeinsam/Polbank`
    std::vector<double> m_fir;
    History m_flow;
    double m_dt = 1.0 / 48000.0;
};

}  // namespace lumi::core_models
