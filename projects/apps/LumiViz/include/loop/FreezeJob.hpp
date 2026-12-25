/**
 * @file FreezeJob.hpp
 * @brief Loop: freeze clips without the interface — load tones, compute, store
 *        (docs/audio/Spielweisen_Konzept.md §4.4, stage 30g; decisions F2 a, F3 a, FZ4 a)
 *
 * A job runs on a thread of its own and takes the clips one after another: for each
 * clip the tones through a `ToneJob` (from the tone cache or computed, on
 * several CPU cores), the waveform (`computeClip`, F3 a) and the file in the folder
 * `frozen` (`storeFrozen`) under the **current** fingerprint of the clip. If it already
 * exists, nothing is computed. Whoever holds the job polls `status` (for example on each tick
 * of a timer) and can cancel it; afterwards the `result` is available.
 *
 * Life cycle (Bootstrap_Integration.md §6.7): the decoder uses the engine —
 * the destructor cancels and waits for the thread.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"

#include <QByteArray>
#include <QStringList>

#include <atomic>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace lumi::loop
{

struct FreezeStatus
{
    int clip = 0;          ///< the index of the current one, from 0
    int clips = 0;         ///< how many there are
    double share = 0.0;   ///< within the running clip: tones up to 0.5, rendering up to 1
    bool finished = false;
};

struct FreezeResult
{
    bool cancelled = false;
    std::vector<ClipPlace> stored;     ///< clips whose waveform now exists (including those that were already there)
    std::vector<ClipPlace> failed;
    QStringList report;             ///< sounds that could not be loaded; what did not succeed
};

class FreezeJob
{
public:
    /// Starts immediately, on a thread of its own. `loop` sanitized.
    FreezeJob(Loop loop, std::vector<ClipPlace> places, int rate, Decoder decoder);
    ~FreezeJob();
    FreezeJob(const FreezeJob&) = delete;
    FreezeJob& operator=(const FreezeJob&) = delete;

    /// Stop; does not wait. What has already been stored stays.
    void abort();
    /// Wait until the thread is done (for tests).
    void wait();

    [[nodiscard]] FreezeStatus status() const;
    [[nodiscard]] bool finished() const { return m_finished.load(); }
    /// Only once `finished`.
    [[nodiscard]] std::optional<FreezeResult> result() const;
    /// The clips of the job (for the marker "computing…").
    [[nodiscard]] const std::vector<ClipPlace>& places() const { return m_places; }

private:
    void work();
    /// One clip; false = cancelled.
    bool freeze(const ClipPlace& place, FreezeResult& result);

    Loop m_loop;
    std::vector<ClipPlace> m_places;
    int m_rate = 0;
    Decoder m_decoder;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_finished{false};
    std::atomic<int> m_clip{0};
    std::atomic<double> m_share{0.0};
    mutable std::mutex m_lock;           ///< for the result and the tone job
    std::optional<FreezeResult> m_result;
    ToneJob* m_tones = nullptr;         ///< while it is loading (under the lock)
    std::thread m_thread;
};

}  // namespace lumi::loop
