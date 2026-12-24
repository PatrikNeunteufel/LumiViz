/**
 * @file Polbank.hpp
 * @brief Common: a bank of complex poles in the time step — scalar or with AVX, selected at runtime (34m-7c, S270)
 *
 * Per pole p_n and weight g_n one state z_n; per sample with the input e:
 *
 *     z_n ← p_n · z_n + e,     output = Σ 2 · Re(g_n · z_n)   (with the new z_n)
 *
 * This is the sample step of the modal resonator (`ModalCore`: e = U·Δt, g = residue · pole) and of the bank in the
 * output of the alphorn (`TubeOutput`: e = U·Δt, g = weight; LR23 a, LR27 a). The complex multiplication is written out
 * (Re = p_r z_r − p_i z_i, Im = p_r z_i + p_i z_r, like `std::complex` for finite values), poles and weights as separate
 * arrays (real and imaginary part), padded to a multiple of 4 with zero poles and weights.
 *
 * - **scalar**: the sum in four partial sums of fixed order (pole 4m + k in partial sum k), at the end (s0 + s1) + (s2
 *   + s3);
 * - **AVX**: the same four partial sums as the four lanes — every calculation in the same order, without FMA. Bit for bit
 *   like scalar (test "34m-7c").
 *
 * Until S270 `ModalCore` and `TubeOutput` computed with `std::complex` and one sum in sequence; the states are
 * the same, the sum rounds differently in the new order at the level of single bits.
 *
 * Selected by `tickWithAvx()` (`gemeinsam/Avx`).
 */
#pragma once

#include "InstrumentCore/Modal.hpp"
#include "InstrumentModels/common/Avx.hpp"

#include <cstddef>
#include <vector>

namespace lumi::core_models
{

class PoleBank
{
public:
    PoleBank() = default;
    /// One weight per pole (equally many).
    PoleBank(const std::vector<Complex>& pol, const std::vector<Complex>& weight);

    /// Enter the input of this sample; returns Σ 2 · Re(g · z) with the new states.
    double step(double input);

    /// The number of poles (without the padding ones).
    [[nodiscard]] std::size_t size() const { return m_real; }

private:
    std::vector<double> m_pr, m_pi, m_gr, m_gi, m_zr, m_zi;
    std::size_t m_real = 0;
};

}  // namespace lumi::core_models
