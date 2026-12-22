/**
 ****************************************************************************************
 * @file test_LoopEinmal.cpp
 * @brief Ein Ergebnis je Schluessel einmal rechnen (loop/Einmal.hpp, S304). Ohne Qt-Anwendung.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Einmal.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using lumi::loop::EinmalJe;

TEST_SUITE("LoopEinmal")
{
    TEST_CASE("Loop Einmal S304: viele Threads zugleich — einer rechnet, alle bekommen dasselbe")
    {
        EinmalJe<std::string, int> je;
        std::atomic<int> gerechnet{0};
        std::vector<std::shared_ptr<const int>> ergebnis(12);
        std::vector<std::thread> threads;
        for (std::size_t t = 0; t < ergebnis.size(); ++t)
            threads.emplace_back([&, t] {
                ergebnis[t] = je.hole("a", [&] {
                    ++gerechnet;
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    return std::make_shared<const int>(7);
                });
            });
        for (std::thread& t : threads) t.join();
        CHECK(gerechnet == 1);
        for (const auto& e : ergebnis)
        {
            REQUIRE(e != nullptr);
            CHECK(e == ergebnis.front());
        }
        CHECK(je.hole("a", [] { return std::make_shared<const int>(8); }) == ergebnis.front());  // gemerkt
        CHECK(*je.hole("b", [] { return std::make_shared<const int>(9); }) == 9);
    }

    TEST_CASE("Loop Einmal S304: leer und Ausnahme bleiben nicht gemerkt, die Grenze wirft Fertiges weg")
    {
        EinmalJe<int, int> je(2);
        CHECK(je.hole(1, [] { return std::shared_ptr<const int>(); }) == nullptr);
        CHECK(*je.hole(1, [] { return std::make_shared<const int>(1); }) == 1);
        CHECK_THROWS_AS((void)je.hole(2, []() -> std::shared_ptr<const int> { throw std::runtime_error("nein"); }), std::runtime_error);
        CHECK(*je.hole(2, [] { return std::make_shared<const int>(2); }) == 2);
        // zwei sind gemerkt; der dritte wirft sie weg
        CHECK(*je.hole(3, [] { return std::make_shared<const int>(3); }) == 3);
        CHECK(*je.hole(1, [] { return std::make_shared<const int>(10); }) == 10);
        CHECK(*je.hole(3, [] { return std::make_shared<const int>(30); }) == 3);
        // ein Ergebnis darf ein anderes verlangen
        CHECK(*je.hole(4, [&] { return std::make_shared<const int>(*je.hole(5, [] { return std::make_shared<const int>(5); }) + 1); }) == 6);
    }
}
