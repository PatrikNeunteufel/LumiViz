/**
 * @file DotProduct.hpp
 * @brief Common: the dot product of the fixed-length filters (class 7) — scalar or with AVX, selected at runtime
 *        (34m-7c, S270, like RK2 a)
 *
 * The loop of class 7 (`common/WaveLoop`) and the output of the modal resonator (`common/
 * ModalResonator`, `TubeOutput`) compute fixed-length FIR against a history (`History`) for each sample: reflection 2048,
 * radiation 512, the input term four times 512, the output of the alphorn 1024 samples. This makes up the largest part
 * of the compute time of a tone. Two paths for the same calculation:
 *
 * - **scalar**: 16 partial sums of fixed order (E1 a), the terms 16m + k in partial sum k, the remainder (n mod 16) in
 *   sequence in partial sum 0, at the end per k ∈ 0…3 t_k = (s_k + s_{4+k}) + (s_{8+k} + s_{12+k}), then (t0 + t1) +
 *   (t2 + t3);
 * - **AVX**: the same 16 partial sums as four 256-bit registers of four lanes each — every multiplication and addition in
 *   the same order, without FMA. Bit for bit like scalar (test "34m-7c").
 *
 * Until S270 four partial sums: with one register the AVX path is bound by the latency of the addition (one chain per
 * step) and was only 1.13 times faster than scalar; four independent chains remove this limit. This changes the rounding
 * against S269 at the level of single bits (a different fixed order, not a different model).
 *
 * Selected by `tickWithAvx()` (`common/Avx`); tests force a path with `setTickPath`.
 */
#pragma once

#include "InstrumentModels/common/Avx.hpp"

#include <cstddef>

namespace lumi::core_models
{

/// A dot product in 16 partial sums of fixed order (E1 a: the same order in every call and on every
/// path, computable in parallel without fast-math).
[[nodiscard]] double dotProduct(const double* a, const double* b, std::size_t n);

/// Two filters mixed linearly, per term out_j = x_j + a·(y_j − x_j) (slide and hand of the `WaveLoop`, 34m-7c); scalar
/// and AVX equal bit for bit (each term on its own, without FMA). `out` must not be `x` or `y`.
void mixLinear(const double* x, const double* y, double a, double* out, std::size_t n);

/// (re + i·im)[j] += (a + i·b)[j] · (c + i·d)[j] for n terms; the same bits with and without AVX.
void addComplexProduct(const double* a, const double* b, const double* c, const double* d, double* re, double* im, std::size_t n);

}  // namespace lumi::core_models
