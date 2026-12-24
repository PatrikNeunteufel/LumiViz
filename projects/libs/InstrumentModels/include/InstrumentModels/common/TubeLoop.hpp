/**
 * @file TubeLoop.hpp
 * @brief Common: the linear parts of the loop of a brass instrument — reflection and radiation of the rest of the
 *        bore behind the cylinder as FIR of fixed length (algorithm version 2, 34m-7a; the loop itself is
 *        `gemeinsam/Wellenschleife`)
 *
 * **Rest** (bore behind the cylinder up to the radiation): the reflection R(ω) = (Z − Z_c)/(Z + Z_c) with the
 * wall losses of the cylinder there and back, e^(−2(Γ − ik)L_z), and the pressure at 1 m per arriving wave from the
 * transfer matrix (`gemeinsam/Rohr`); both as FIR via the inverse FFT, truncated to a fixed length, the last fifth
 * faded out smoothly (derivation `docs/modellierung/lippe-rohr/2026-12-07_S250_herleitung.md` §2.2, §9.6: reflection
 * 2048 samples, radiation 512). The radiation from the power over all directions (LR26 a, `radiationFactor`).
 *
 * **Until 34m-7b** the loop of algorithm version 1 was also here (cup as a volume, `Rohrschleife`, filters truncated to
 * 99.99 % of the energy; IC T5 a) — removed with LR28 a (algorithm version 2 replaces 1; the port is evidenced by S247).
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/common/DotProduct.hpp"

#include <vector>

namespace lumi::core_models
{

/// The linear parts of a loop: reflection and radiation as FIR.
struct LoopFilter
{
    std::vector<double> reflection;   ///< p⁻ at the cylinder end per p⁺ there (including the wall losses of the
                                      ///< cylinder there and back)
    std::vector<double> radiation; ///< pressure at 1 m per p⁺ at the cylinder end
    double cylinderZc = 0.0;
};

/// A history written backwards and twice: `data()[k]` is the value k entries ago, contiguous
/// (the dot product with an FIR runs without modulo).
class History
{
public:
    explicit History(std::size_t n = 1) : m_n(n < 1 ? 1 : n), m_w(2 * m_n, 0.0) {}
    void push(double x)
    {
        m_head = m_head == 0 ? m_n - 1 : m_head - 1;
        m_w[m_head] = x;
        m_w[m_head + m_n] = x;
    }
    [[nodiscard]] const double* data() const { return m_w.data() + m_head; }

private:
    std::size_t m_n;
    std::vector<double> m_w;
    std::size_t m_head = 0;
};

/// The length of the FFT from which the fixed-length filters are made (resolution 2.9 Hz at 48 kHz).
inline constexpr std::size_t kFixedFft = std::size_t{1} << 14;

/// An FIR of fixed length from its spectrum (n/2 + 1 values): the first `length` values of the inverse FFT, the last
/// fifth faded out smoothly, without truncation by energy.
[[nodiscard]] std::vector<double> fixedFir(const std::vector<Complex>& spectrum, std::size_t n, std::size_t length);

/// The radiation factor beyond ka = 1 (LR26 a, Patrik S269): the pressure at 1 m from the power over all
/// directions, |p| = |U_end|·√(ρc·Re Z_L/(4π)), instead of the monopole ωρ|U_end|/(4π) — as a factor on the monopole with the
/// magnitude √(4πc·Re Z_L/(ρω²)), minimum-phase (real cepstrum), on n/2 + 1 bins. 1 for small ka; with a mute the
/// remaining area as the opening; closed or ideal 1 everywhere. Reasoning and numbers:
/// `docs/modellierung/lippe-rohr/proben/2026-12-13_S269_messfall_34m7a.md` §3, §4.
[[nodiscard]] std::vector<Complex> radiationFactor(const Bore& b, int rate, std::size_t n = kFixedFft, const Air& air = {});

/// The filters for a rest `rest` behind a cylinder of radius `cylinderRadiusM`, per cylinder length in `lengths`
/// (the losses of the cylinder depend on the length; the transfer of the rest is computed once per frequency,
/// on threads — the result does not depend on the number of threads). Reflection 2048 and radiation 512 samples meet the
/// target quantities (§2.2: ±5 cents, ±10 %; radiation at the partials up to 7 kHz 0.23 dB on the trombone, 0.28 dB on the
/// trumpet).
[[nodiscard]] std::vector<LoopFilter> fixedLoopFiltersPerLength(const Bore& rest, double cylinderRadiusM,
                                                                 const std::vector<double>& lengths, int rate,
                                                                 std::size_t reflectionTaps = 2048, std::size_t radiationTaps = 512,
                                                                 const Air& air = {});

/// The same for one length.
[[nodiscard]] LoopFilter fixedLoopFilter(const Bore& rest, double cylinderRadiusM, double cylinderLengthM, int rate,
                                                  std::size_t reflectionTaps = 2048, std::size_t radiationTaps = 512,
                                                  const Air& air = {});

}  // namespace lumi::core_models
