/**
 * @file Pool.cpp
 * @brief InstrumentCore: `parallelJe` (from IC `rechnung/gemeinsam/Werkzeug.cpp` `bb7e6d6`, plus the exception)
 */
#include "InstrumentCore/Pool.hpp"

#include <algorithm>
#include <atomic>
#include <exception>
#include <mutex>
#include <thread>
#include <vector>

namespace lumi::core_models
{

namespace
{
// 0 = no limit set (then `kPoolMax` applies only if no number is given, as before 0.9.0)
std::atomic<unsigned>& limit()
{
    static std::atomic<unsigned> g{0};
    return g;
}
}  // namespace

void setPoolMax(unsigned threads)
{
    limit() = threads == 0 ? 0u : std::clamp(threads, 1u, kPoolMax);
}

unsigned poolMax()
{
    const unsigned g = limit();
    return g == 0 ? kPoolMax : g;
}

unsigned poolThreads()
{
    return std::clamp(std::thread::hardware_concurrency(), 1u, poolMax());
}

void parallelPer(std::size_t count, const std::function<void(std::size_t)>& task, unsigned threads)
{
    if (count == 0) return;
    if (threads == 0) threads = poolThreads();
    if (const unsigned g = limit(); g != 0) threads = std::min(threads, g);
    threads = static_cast<unsigned>(std::min<std::size_t>(threads, count));
    if (threads <= 1)
    {
        for (std::size_t i = 0; i < count; ++i) task(i);
        return;
    }
    std::atomic<std::size_t> next{0};
    std::mutex guard;
    std::exception_ptr first;
    std::vector<std::thread> pool;
    pool.reserve(threads);
    for (unsigned t = 0; t < threads; ++t)
        pool.emplace_back([&] {
            for (std::size_t i = next++; i < count; i = next++)
            {
                try
                {
                    task(i);
                }
                catch (...)
                {
                    const std::lock_guard<std::mutex> lock(guard);
                    if (!first) first = std::current_exception();
                }
            }
        });
    for (std::thread& t : pool) t.join();
    if (first) std::rethrow_exception(first);
}

}  // namespace lumi::core_models
