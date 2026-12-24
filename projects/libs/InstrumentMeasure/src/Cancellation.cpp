/**
 * @file Abbruch.cpp
 * @brief InstrumentMeasure: eine lange Rechnung anhalten (Herleitung im Kopf von `Abbruch.hpp`)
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
        core_models::parallelJe(count, task, threads);
        return;
    }
    // der Pool wirft die erste Ausnahme erst nach dem Ende aller Threads weiter; die uebrigen Aufgaben enden an der ersten Zeile
    core_models::parallelJe(
        count,
        [&](std::size_t i) {
            const CancelScope scope(signal);
            checkCancel();
            task(i);
        },
        threads);
}

}  // namespace lumi::messung
