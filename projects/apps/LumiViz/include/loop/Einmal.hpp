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

template <class Schluessel, class Wert>
class EinmalJe
{
public:
    using Zeiger = std::shared_ptr<const Wert>;

    /// Hoechstens so viele Ergebnisse bleiben gemerkt; sind es mehr, fallen alle fertigen weg (0 = ohne Grenze).
    explicit EinmalJe(std::size_t hoechstens = 0) : m_hoechstens(hoechstens) {}

    /// Das gemerkte Ergebnis oder das von `rechne()`. Ein leeres (nullptr) und eine Ausnahme gehen an alle, die warten, und
    /// bleiben nicht gemerkt: der naechste Aufruf rechnet wieder.
    template <class Rechne>
    [[nodiscard]] Zeiger hole(const Schluessel& schluessel, Rechne&& rechne)
    {
        std::promise<Zeiger> versprochen;
        {
            std::unique_lock<std::mutex> sperre(m_schutz);
            if (const auto ort = m_gemerkt.find(schluessel); ort != m_gemerkt.end())
            {
                const std::shared_future<Zeiger> warte = ort->second;
                sperre.unlock();
                return warte.get();
            }
            if (m_hoechstens > 0 && m_gemerkt.size() >= m_hoechstens)
                std::erase_if(m_gemerkt, [](const auto& e) { return e.second.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
            m_gemerkt.emplace(schluessel, versprochen.get_future().share());
        }
        Zeiger ergebnis;
        try
        {
            ergebnis = std::forward<Rechne>(rechne)();
        }
        catch (...)
        {
            vergiss(schluessel);
            versprochen.set_exception(std::current_exception());
            throw;
        }
        if (ergebnis == nullptr) vergiss(schluessel);
        versprochen.set_value(ergebnis);
        return ergebnis;
    }

private:
    void vergiss(const Schluessel& schluessel)
    {
        const std::lock_guard<std::mutex> sperre(m_schutz);
        m_gemerkt.erase(schluessel);
    }

    std::size_t m_hoechstens;
    std::mutex m_schutz;
    std::map<Schluessel, std::shared_future<Zeiger>> m_gemerkt;
};

}  // namespace lumi::loop
