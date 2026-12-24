/**
 * @file Pool.hpp
 * @brief InstrumentCore: independent tasks on threads (`parallelJe`; Instrumente_IC_Konzept.md IK2-2 a, KN2 a)
 *
 * From IC `rechnung/gemeinsam/Werkzeug.hpp` (`bb7e6d6`); until S174 there was a separate version with swapped
 * parameters in the tests (`ModelTone.hpp`, `modeltest::parallelJe`). Every task writes only its own
 * result, the order of the threads changes nothing (IC AUFTRAG_BAU §8).
 *
 * **Difference from IC:** an exception in a task does not terminate the program (`std::terminate` from the thread);
 * instead the first one is rethrown after all threads have ended; the remaining tasks run to completion
 * (adoption journal).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <cstddef>
#include <functional>

namespace lumi::core_models
{

/// At most this many threads compute (LumiViz S156, IC L7: more get slower on the project's computer —
/// thermal limit).
inline constexpr unsigned kPoolMax = 11;

/// Since 0.9.0 (S222): a limit for the whole process, 1 … `kPoolMax` — a tool sets it for long
/// runs (the project's computer crashed during a design on 11 threads); it then also applies to an explicit number.
/// 0 lifts it (as before 0.9.0). The results do not depend on the number of threads.
void setPoolMax(unsigned threads);
/// The current limit (`kPoolMax` if none is set).
[[nodiscard]] unsigned poolMax();

/// The number of threads if none is given: number of CPU cores, 1 … `poolMax()`.
[[nodiscard]] unsigned poolThreads();

/// Computes `task(i)` for i = 0 … count − 1 on up to `threads` threads (0 = `poolThreads()`; with a limit set,
/// an explicit number is capped to it too), at most as many as tasks; with one thread one after another on the calling
/// one. Every task must compute on its own.
void parallelPer(std::size_t count, const std::function<void(std::size_t)>& task, unsigned threads = 0);

}  // namespace lumi::core_models
