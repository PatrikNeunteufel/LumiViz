/**
 * @file Einmal.hpp
 * @brief Loop: ein Ergebnis je Schluessel einmal rechnen und merken — verlangen es mehrere Threads zugleich, rechnet der erste,
 *        die anderen warten auf ihn (S304)
 *
 * Fuer Vorbereitungen, die viel teurer sind als ein Ton (der Kern eines Instruments, das Modell des Mitschwingens, ein
 * Koerper). Vorher rechnete jeder Thread selbst, bis der erste fertig war: das Alphorn 2,6 s allein, 16,5 s mit 15 Threads.
 * Klaenge merkt der Tonspeicher (`rechneEinmal`).
 *
 * `rechne` laeuft ohne Sperre; es darf andere Schluessel und andere `EinmalJe` verlangen, nie denselben Schluessel.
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

    /// Hoechstens so viele Ergebnisse bleiben gemerkt; sind es mehr, fallen alle fertigen weg (0 = ohne Grenze).
    explicit OncePer(std::size_t maximum = 0) : m_maximum(maximum) {}

    /// Das gemerkte Ergebnis oder das von `rechne()`. Ein leeres (nullptr) und eine Ausnahme gehen an alle, die warten, und
    /// bleiben nicht gemerkt: der naechste Aufruf rechnet wieder.
    template <class Compute>
    [[nodiscard]] Pointer hole(const Key& key, Compute&& compute)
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
