/**
 * @file ModeStep.hpp
 * @brief InstrumentModels, core `pluckedString`: the modes of the bridge one sample further — scalar or with AVX, selected
 *        at runtime (RK2 a, S232)
 *
 * For each sample the loop (`zupf/Schleife`) computes all modes of the body file: recursion, projection onto the
 * directions at the bridge points, and after the force the way back to the modes. This makes up almost the whole
 * compute time of a string on the body (RK1, report S230 §5). Here are two paths for the same calculation:
 *
 * - **scalar**: loops over non-overlapping pointers, which the compiler vectorizes for SSE2 (RK1 a);
 * - **AVX**: the same calculation with 256-bit intrinsics, four modes per step — every calculation in the same order,
 *   without FMA; the four fixed tracks of the projection are the four lanes. Bit for bit like scalar (test "RK2 a").
 *
 * LS3-2 a (S254): a row can be shorter (`ModeFields::length`, the sympathetic strings couple only to the modes
 * up to a limit); both paths then compute only its front part — in the same order per mode, equal bit for
 * bit, and with full length bit for bit as before.
 *
 * The selection is made once: AVX if the processor supports it and the operating system saves the registers (CPUID,
 * XGETBV); otherwise scalar. Tests force a path with `setModePath`.
 */
#pragma once

#include "InstrumentModels/common/Avx.hpp"

#include <cstddef>

namespace lumi::core_models::pluck
{

/// The arrays of the modes (N values per array; `e` D rows of N, row d the shape values of direction d).
struct ModeFields
{
    double* zR = nullptr;
    double* zI = nullptr;
    double* ef = nullptr;  ///< the force per mode from the last sample
    const double* polR = nullptr;
    const double* polI = nullptr;
    const double* b0R = nullptr;
    const double* b0I = nullptr;
    const double* b1R = nullptr;
    const double* b1I = nullptr;
    const double* e = nullptr;
    std::size_t N = 0, D = 0;
    /// LS3-2 a (S254): this many modes at the front per row (a multiple of 4 up to N & ~3, or N); behind them the shape
    /// values of the row are zero and are skipped. `nullptr` = every row N (bit for bit as before).
    const std::size_t* length = nullptr;
};

/// A path: `before` — the modes one sample further, the motion per direction to `uf` (D values, summed in four fixed
/// tracks); `back` — the force per direction (D values) to the modes (`ef`) and into the states.
struct ModePath
{
    void (*before)(const ModeFields&, double* uf) = nullptr;
    void (*back)(const ModeFields&, const double* force) = nullptr;
    const char* name = "";
};

/// The selection of the path (since S270 the shared selection from `gemeinsam/Avx`).
using ModeSelection = SimdSelection;

/// The path according to the selection (default: automatic).
[[nodiscard]] const ModePath& modePath();
/// Can this machine compute the AVX path?
[[nodiscard]] bool modesAvxPossible();
/// For tests: force a path (applies from the next call of `Loop::advance`).
void setModePath(ModeSelection choice);

}  // namespace lumi::core_models::pluck
