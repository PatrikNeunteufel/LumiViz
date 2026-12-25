/**
 * @file WaveLoop.hpp
 * @brief Common: the loop of algorithm version 2 for brass instruments (class 7, 34m-7a) — mouthpiece and
 *        leadpipe as the input term in front of the cylinder, solved in the same sample with the lip; the cylinder as a
 *        delay (slide, brassiness); the rest of the bore as reflection and radiation of fixed length, two
 *        sets each, mixed by slide length or fingering (LR20 a)
 *
 * **Derivation** (`docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §2.1): the input term is a
 * two-port with the chain matrix [p₁; U₁] = [[A, B], [C, D]]·[p₂; U₂] from `common/Tube` — port 1 at the lip, port 2
 * at the start of the cylinder with the wave impedance Z_c, there p₂ = p⁺ + p⁻, U₂ = (p⁺ − p⁻)/Z_c. Hence (det = 1)
 *
 * - p⁺ = H_tu·U + H_rr·p⁻ with H_tu = Z_c/(Z_c·C + D), H_rr = (D − Z_c·C)/(D + Z_c·C)
 * - p_lip = H_zz·U + H_zr·p⁻ with H_zz = (Z_c·A + B)/(Z_c·C + D), H_zr = 2/(Z_c·C + D)
 *
 * The four responses are those of the term with the reflection-free termination Z_c, hence short; as FIR of fixed
 * length from the inverse FFT (512 samples, §2.2: the resonance of cup and throat decays only slowly against Z_c).
 * h_zz[0] is the **pass-through** of the current flow: the pressure at the lip is p = `previous()` + `passThrough()`·U,
 * the lip solves its equation in the same sample (the same interface as `TubeCore` and `ModalCore`).
 *
 * **Per sample n:** before = Σ_{k≥1} h_zz[k]·U[n−k] + Σ_{k≥0} h_zr[k]·p⁻[n−k]; the lip gives U[n];
 * p⁺[n] = Σ h_tu[k]·U[n−k] + Σ h_rr[k]·p⁻[n−k] runs into the cylinder (velocity c + β·p⁺/(ρc) as in
 * algorithm version 1, β = 0 linear); at the end of the cylinder reflection and radiation as FIR over the history
 * at the end; the reflected wave arrives at the input as p⁻ after L/c (read fractionally).
 *
 * **Propagation stretch in the cylinder (algorithm version 3, SS1 a, S277; derivation
 * `docs/modellierung/lippe-rohr/2026-12-14_S275_herleitung_ff_periodisch.md` §3, path C):** lossless propagation
 * with amplitude-dependent travel time is the Burgers equation; its solution with shocks (entropy solution,
 * equal-area rule: the shock travels with the mean of the velocities ahead of and behind it, Hamilton & Blackstock
 * Eq. 4.162) is the **upper concave hull** of the points (j, Φ_j − j²/2), Φ_j = Σ s, s_j = −L_j/c_j·f_s (Bec & Khanin
 * 2007 §3.1.3): one point is added at the back per sample, points below it are dropped. An edge between neighbors is a
 * wave (arrival = −slope, value = mean of the two), an edge across a gap is a shock (time = −slope, jump
 * = difference of the ends). In the linear case the mean at the edge damps by up to cos²(πf/f_s) per round trip (on the
 * trumpet 0.93 dB against the linear analysis, S277); a polyline through the characteristics of the corner points would
 * be exact there, but on the discrete hull it sets the shock back to the foot of the front (cross-check S277: 39 cases
 * above −40 dB at guard 34m-K1). The polyline at the end is sampled **band-limited**: every jump as BLEP, every kink at
 * which a segment is shorter than half a sample (a compressed front) as BLAMP (Kaiser sinc ±16 samples,
 * 70 dB, passband up to 0.365 · rate; Stilson & Smith 1996, Esqueda et al. 2016); the look-ahead of 24 samples lies
 * within the travel time of the cylinder. Until algorithm version 2 an overtaking arrival put the shock at the foot of
 * the front and was sampled at the sample instant (aliasing and a second oscillation at ff, finding K1).
 *
 * **Radiation** after LR26 a (Patrik S269): the pressure at 1 m from the power over all directions (`radiationFactor`).
 *
 * **Mixing** (§2.2 item 3, §9.6): the losses of the cylinder follow the slide. Two sets (slide closed / fully out,
 * fingering open / all valves) are mixed linearly — the mix of the impulse responses is the impulse response of the mixed
 * transfer (like the second filter of algorithm version 1).
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/TubeLoop.hpp"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace lumi::core_models
{

/// A bore, divided for the loop: input term (lip to start of the cylinder), cylinder, rest.
struct SplitBore
{
    Bore input;
    double cylinderRadiusM = 0.006;
    double cylinderLengthM = 0.5;  ///< without slide and valves
    Bore rest;
    std::string origin;
};

/// The whole bore (for the exact input impedance), the cylinder lengthened by `extraM`.
[[nodiscard]] Bore wholeBore(const SplitBore& g, double extraM = 0.0);

/// The input term as four FIR.
struct InputTerm
{
    std::vector<double> zz;  ///< pressure at the lip per flow of the lip (zz[0] = pass-through)
    std::vector<double> zr;  ///< pressure at the lip per p⁻ at the start of the cylinder
    std::vector<double> tu;  ///< p⁺ per flow of the lip
    std::vector<double> rr;  ///< p⁺ per p⁻ (reflection of the term from behind)
    double cylinderZc = 0.0;
};

/// The input term from the bore `input` in front of a cylinder with radius `cylinderRadiusM`, `taps` long.
[[nodiscard]] InputTerm inputTerm(const Bore& input, double cylinderRadiusM, int rate, std::size_t taps = 512,
                                          const Air& air = {});

/// The input impedance that the lip sees at the loop, in the frequency domain at the sampled filters:
/// Z = H_zz + H_zr·G·H_tu/(1 − H_rr·G), G = R(ω)·e^(−2iωL/c), R mixed (1 − w)·R_a + w·R_b (§2.2). `b` may be empty.
[[nodiscard]] Complex loopImpedance(const InputTerm& term, const LoopFilter& a, const LoopFilter& b, double w,
                                        double cylinderLengthM, double hz, int rate, const Air& air = {});

/// The response of an FIR at f.
[[nodiscard]] Complex firResponse(const std::vector<double>& h, double hz, int rate);

/// The loop in the time domain.
class WaveLoop
{
public:
    WaveLoop(InputTerm term, LoopFilter filterSet, double cylinderLengthM, int rate, const Air& air = {});

    /// The second set (before the first sample), between which and the first `setMix` mixes linearly (slide, valves).
    void setSecondSet(LoopFilter second);
    /// Two sets with the hand closed on the mute (wah-wah, before the first sample): for the first and the second set.
    /// Mixing is bilinear: (1 − h)·[(1 − w)·A + w·B] + h·[(1 − w)·C + w·D].
    void setHandSets(LoopFilter toA, LoopFilter toB);
    /// w: 0 = the first set, 1 = the second.
    void setMix(double w) { m_mix = w; }
    /// h: 0 = hand open, 1 = hand closed.
    void setHand(double h) { m_hand = h; }
    /// The length of the cylinder from the next sample on (slide, valves).
    void setCylinderLength(double lengthM);
    /// The brassiness after LR12 a: the wave travels forward with c + β·(p⁺ − p⁺₀)/(ρc), p⁺₀ the DC component (first-order
    /// low-pass `cornerHz`; derivation S250 §7.1 — otherwise the DC component of the mean flow shifted the tone). β = 0
    /// linear (default).
    void setNonlinear(double beta, double cornerHz = 2.0);

    /// The pressure at the lip from the past (without the flow of this sample).
    [[nodiscard]] double previous() const { return m_before; }
    /// This much pressure per m³/s of flow in this sample.
    [[nodiscard]] double passThrough() const { return m_term.zz.empty() ? 0.0 : m_term.zz.front(); }
    /// Enter the flow of this sample and advance by one sample; returns the radiated pressure of this sample.
    double after(double flow);

    /// This many jumps or kinks came too late for their whole band-limited contribution (the look-ahead was not enough;
    /// 0 in operation, for tests).
    [[nodiscard]] std::size_t discarded() const { return m_discarded; }
    /// This many shocks the propagation stretch has output so far (for tests).
    [[nodiscard]] std::size_t shocks() const { return m_shocks; }

private:
    void prepare();

    /// Algorithm version 3: a point of the concave hull (sample, p⁺, Φ up to the sample).
    struct Node
    {
        std::int64_t j;
        double p, phi;
    };
    [[nodiscard]] static double slope(const Node& a, const Node& b);
    /// The value p⁺ at the end at sample n (the edges of the hull processed up to the look-ahead, band-limited).
    [[nodiscard]] double atEndTo(std::int64_t n);
    /// The control point (t, v) of the polyline at the end: fill whole samples up to t linearly, steep kinks band-limited.
    void addNode(double t, double v, std::int64_t n);
    void blep(double t, double jump, std::int64_t n);
    void blamp(double t, double kink, std::int64_t n);

    void updateEndQuantity();
    /// 34m-7c: reflection and radiation at the end from the history `h`, mixed by slide and hand (linear, the same
    /// model on every path). Slide in motion (mix different from the previous sample): the outputs of the sets mixed
    /// as until S269, up to four dot products per kind. Slide at rest: the sets mixed once by the slide; if
    /// the hand moves, two dot products per kind and the outputs mixed; if it is at rest too, the filters mixed once by
    /// the hand and one dot product per kind.
    void reflectionAndRadiation(const double* h, double& refl, double& radiated);
    /// The sets mixed by the slide (`m_open`, `m_zu`), renewed only for a new w.
    void afterSlide(double w);
    static void mixSet(const LoopFilter& a, const LoopFilter& b, double x, LoopFilter& out);

    LoopFilter m_open, m_closed;  ///< mixed by the slide: hand open, hand closed
    LoopFilter m_mixed;     ///< additionally by the hand
    double m_slideFor = -1.0, m_handFor = -1.0;    ///< what `m_open` / `m_zu` and `m_mixed` are valid for
    double m_lastW = -1.0, m_lastHand = -1.0;  ///< mix and hand in the previous sample

    InputTerm m_term;
    LoopFilter m_a;
    LoopFilter m_b;
    LoopFilter m_c;
    LoopFilter m_d;
    bool m_withB = false;
    bool m_withHand = false;
    double m_mix = 0.0;
    double m_hand = 0.0;
    Air m_air;
    double m_rate;
    double m_length;
    double m_beta = 0.0;
    double m_dcPole = 0.0;
    double m_dc = 0.0;
    double m_time = 0.0;
    double m_before = 0.0;
    double m_radiated = 0.0;
    History m_flow;
    History m_returnAtInput;
    History m_atEnd;
    // Algorithm version 3: the propagation stretch as a concave hull with band-limited output
    std::deque<Node> m_envelope;
    std::vector<double> m_out;  // Ring: p⁺ at the end per sample (polyline and band-limited contributions)
    std::int64_t m_n = 0;       // Samples in the propagation stretch
    double m_endPhi = 0.0, m_lastS = 0.0;
    bool m_hasLast = false;
    double m_tS = 0.0, m_vS = 0.0, m_previousSlope = 0.0, m_previousDuration = 1.0;  // last control point, slope and duration
                                                                                     // before it
    bool m_hasNode = false;
    std::int64_t m_fillIndex = 0;  // the first sample not yet filled
    std::size_t m_discarded = 0, m_shocks = 0;
    std::vector<double> m_returnRing;  // ring: reflection at the end, per sample
    std::size_t m_pos = 0;
};

}  // namespace lumi::core_models
