/**
 * @file Cancellation.hpp
 * @brief InstrumentMeasure: stopping a long calculation — the caller's signal in every task (stage 31g)
 *
 * A tuner computes for seconds (tone bar) up to more than an hour (round-trip filter of the plucked string). Whoever
 * runs it on a thread of its own must be able to stop it: on closing, a window waits for its thread
 * (`Bootstrap_Integration.md` §6). The caller opens a `CancelScope` with its signal; until the scope ends, the signal
 * applies on this thread and — through `parallelCancellable` — in every task of the pool, nested ones included. The
 * calculation calls `checkCancel()` at its steps; if the signal is set, it throws `Cancelled` up to the caller.
 *
 * Without a scope (or without a signal) none of this changes anything: `checkCancel` reads one pointer,
 * `parallelCancellable` is `core::parallelJe`.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>

namespace lumi::measure
{

/// Thrown by `checkCancel`. Deliberately **not** a `std::exception`: the design of the round-trip filter catches those per
/// start (a start that cannot be evaluated does not count) and would otherwise carry on after the cancellation.
struct Cancelled
{
};

/// While it lives, `signal` applies on this thread (nullptr = none); afterwards the previous one.
class CancelScope
{
public:
    explicit CancelScope(const std::atomic<bool>* signal);
    ~CancelScope();
    CancelScope(const CancelScope&) = delete;
    CancelScope& operator=(const CancelScope&) = delete;

private:
    const std::atomic<bool>* m_before;
};

/// The signal of this thread, nullptr = none.
[[nodiscard]] const std::atomic<bool>* cancelSignal();

/// Throw `Cancelled` if the signal of this thread is set.
void checkCancel();

/// Like `core::parallelJe`, but the calling thread's signal applies in every task; once it is set, no further task
/// starts and `Cancelled` reaches the caller after all threads have ended.
void parallelCancellable(std::size_t count, const std::function<void(std::size_t)>& task, unsigned threads = 0);

}  // namespace lumi::measure
