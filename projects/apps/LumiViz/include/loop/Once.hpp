/**
 * @file Once.hpp
 * @brief Loop: compute a result once per key and remember it — when several threads request it at the same time, the
 *        first one computes and the others wait for it (S304)
 *
 * For preparations that cost far more than a tone (the core of an instrument, the model of the sympathetic resonance, a
 * body). Before, every thread computed for itself until the first was done: the alphorn took 2.6 s alone, 16.5 s with
 * 15 threads. Sounds are remembered by the tone cache (`computeOnce`).
 *
 * `compute` runs without a lock; it may request other keys and other `OncePer`, never the same key.
 */
#pragma once

#include <chrono>
#include <cstddef>
#include <exception>
#include <future>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

namespace lumi::loop
{

template <class Key, class Value>
class OncePer
{
public:
    using Pointer = std::shared_ptr<const Value>;

    /// At most this many results stay remembered; beyond that all finished ones are dropped (0 = no limit).
    explicit OncePer(std::size_t maximum = 0) : m_maximum(maximum) {}

    /// The remembered result or the one from `compute()`. An empty one (nullptr) and an exception go to everyone
    /// waiting and are not remembered: the next call computes again.
    template <class Compute>
    [[nodiscard]] Pointer fetch(const Key& key, Compute&& compute)
    {
        std::promise<Pointer> promised;
        {
            std::unique_lock<std::mutex> lock(m_mutex);
            if (const auto place = m_remembered.find(key); place != m_remembered.end())
            {
                const std::shared_future<Pointer> pending = place->second;
                lock.unlock();
                return pending.get();
            }
            if (m_maximum > 0 && m_remembered.size() >= m_maximum)
                std::erase_if(m_remembered, [](const auto& e) { return e.second.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
            m_remembered.emplace(key, promised.get_future().share());
        }
        Pointer result;
        try
        {
            result = std::forward<Compute>(compute)();
        }
        catch (...)
        {
            forget(key);
            promised.set_exception(std::current_exception());
            throw;
        }
        if (result == nullptr) forget(key);
        promised.set_value(result);
        return result;
    }

private:
    void forget(const Key& key)
    {
        const std::lock_guard<std::mutex> lock(m_mutex);
        m_remembered.erase(key);
    }

    std::size_t m_maximum;
    std::mutex m_mutex;
    std::map<Key, std::shared_future<Pointer>> m_remembered;
};

}  // namespace lumi::loop
