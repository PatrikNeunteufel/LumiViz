/**
 ****************************************************************************************
 * @file test_LoopOnce.cpp
 * @brief Compute one result per key once (loop/Once.hpp, S304). Without a Qt application.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Once.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using lumi::loop::OncePer;

TEST_SUITE("LoopOnce")
{
    TEST_CASE("Loop once S304: many threads at the same time — one computes and all get the same")
    {
        OncePer<std::string, int> per;
        std::atomic<int> computed{0};
        std::vector<std::shared_ptr<const int>> result(12);
        std::vector<std::thread> threads;
        for (std::size_t t = 0; t < result.size(); ++t)
            threads.emplace_back([&, t] {
                result[t] = per.fetch("a", [&] {
                    ++computed;
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    return std::make_shared<const int>(7);
                });
            });
        for (std::thread& t : threads) t.join();
        CHECK(computed == 1);
        for (const auto& e : result)
        {
            REQUIRE(e != nullptr);
            CHECK(e == result.front());
        }
        CHECK(per.fetch("a", [] { return std::make_shared<const int>(8); }) == result.front());  // remembered
        CHECK(*per.fetch("b", [] { return std::make_shared<const int>(9); }) == 9);
    }

    TEST_CASE("Loop once S304: empty and exception are not remembered; the limit throws finished ones away")
    {
        OncePer<int, int> per(2);
        CHECK(per.fetch(1, [] { return std::shared_ptr<const int>(); }) == nullptr);
        CHECK(*per.fetch(1, [] { return std::make_shared<const int>(1); }) == 1);
        CHECK_THROWS_AS((void)per.fetch(2, []() -> std::shared_ptr<const int> { throw std::runtime_error("no"); }), std::runtime_error);
        CHECK(*per.fetch(2, [] { return std::make_shared<const int>(2); }) == 2);
        // two are remembered; the third throws them away
        CHECK(*per.fetch(3, [] { return std::make_shared<const int>(3); }) == 3);
        CHECK(*per.fetch(1, [] { return std::make_shared<const int>(10); }) == 10);
        CHECK(*per.fetch(3, [] { return std::make_shared<const int>(30); }) == 3);
        // one result may request another
        CHECK(*per.fetch(4, [&] { return std::make_shared<const int>(*per.fetch(5, [] { return std::make_shared<const int>(5); }) + 1); }) == 6);
    }
}
