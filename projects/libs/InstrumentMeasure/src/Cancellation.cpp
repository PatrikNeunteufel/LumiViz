/**
 * @file Abbruch.cpp
 * @brief InstrumentMeasure: eine lange Rechnung anhalten (Herleitung im Kopf von `Abbruch.hpp`)
 */
#include "InstrumentMeasure/Cancellation.hpp"

#include "InstrumentCore/Pool.hpp"

namespace lumi::messung
{

namespace
{
thread_local const std::atomic<bool>* t_signal = nullptr;
}  // namespace

AbbruchBereich::AbbruchBereich(const std::atomic<bool>* signal) : m_vorher(t_signal)
{
    t_signal = signal;
}

AbbruchBereich::~AbbruchBereich()
{
    t_signal = m_vorher;
}

const std::atomic<bool>* abbruchSignal()
{
    return t_signal;
}

void pruefeAbbruch()
{
    if (t_signal != nullptr && t_signal->load(std::memory_order_relaxed)) throw Abgebrochen{};
}

void parallelAbbrechbar(std::size_t anzahl, const std::function<void(std::size_t)>& aufgabe, unsigned threads)
{
    const std::atomic<bool>* signal = t_signal;
    if (signal == nullptr)
    {
        core_models::parallelJe(anzahl, aufgabe, threads);
        return;
    }
    // der Pool wirft die erste Ausnahme erst nach dem Ende aller Threads weiter; die uebrigen Aufgaben enden an der ersten Zeile
    core_models::parallelJe(
        anzahl,
        [&](std::size_t i) {
            const AbbruchBereich bereich(signal);
            pruefeAbbruch();
            aufgabe(i);
        },
        threads);
}

}  // namespace lumi::messung
