/**
 * @file Cancellation.cpp
 * @brief InstrumentMeasure: stopping a long calculation (derivation in the header of `Cancellation.hpp`)
 */
#include "InstrumentMeasure/Cancellation.hpp"

#include "InstrumentCore/Pool.hpp"

namespace lumi::measure
{

namespace
{
thread_local const std::atomic<bool>* t_signal = nullptr;
}  // namespace

CancelScope::CancelScope(const std::atomic<bool>* signal) : m_before(t_signal)
{
    t_signal = signal;
}

CancelScope::~CancelScope()
{
    t_signal = m_before;
}

const std::atomic<bool>* cancelSignal()
{
    return t_signal;
}

void checkCancel()
{
    if (t_signal != nullptr && t_signal->load(std::memory_order_relaxed)) throw Cancelled{};
}

void parallelCancellable(std::size_t count, const std::function<void(std::size_t)>& task, unsigned threads)
{
    const std::atomic<bool>* signal = t_signal;
    if (signal == nullptr)
    {
        core_models::parallelPer(count, task, threads);
        return;
    }
    // the pool rethrows the first exception only after all threads have ended; the remaining tasks end at their first line
    core_models::parallelPer(
        count,
        [&](std::size_t i) {
            const CancelScope scope(signal);
            checkCancel();
            task(i);
        },
        threads);
}

}  // namespace lumi::measure
