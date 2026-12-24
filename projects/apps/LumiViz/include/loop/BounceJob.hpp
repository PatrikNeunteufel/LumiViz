/**
 * @file BounceJob.hpp
 * @brief Loop: compute a clip for *Bounce*, without an interface (stage 15k-2; decision WV7 a)
 *
 * Like a clip in `FreezeJob`: on a thread of its own the tones through a `ToneJob`
 * (from the tone cache or computed), then the waveform with its tail (`computeClip`, F3 a).
 * Whoever holds it polls `finished` and then takes the `waveform`; the holder stores the file itself
 * (on the interface thread, `saveRecording`).
 *
 * Lifecycle (Bootstrap_Integration.md §6.7): the decoder uses the engine — the destructor
 * cancels and waits for the thread.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ToneJob.hpp"
#include "loop/Waveform.hpp"

#include <QString>
#include <QStringList>

#include <atomic>
#include <mutex>
#include <optional>
#include <thread>

namespace lumi::loop
{

class BounceJob
{
public:
    /// Starts immediately. `loop` sanitized; `place` the drum or instrument clip in it.
    BounceJob(Loop loop, ClipPlace place, int rate, Decoder decoder);
    ~BounceJob();
    BounceJob(const BounceJob&) = delete;
    BounceJob& operator=(const BounceJob&) = delete;

    void abort();
    void wait();
    [[nodiscard]] bool finished() const { return m_finished.load(); }
    /// 0 … 1: tones up to 0.5, computing up to 1.
    [[nodiscard]] double share() const;
    /// Only once `finished`: the waveform; empty = failed or cancelled.
    [[nodiscard]] std::optional<Waveform> waveform() const;
    [[nodiscard]] QStringList report() const;
    /// The loop that was used for computing, and the clip in it.
    [[nodiscard]] const Loop& loop() const { return m_loop; }
    [[nodiscard]] ClipPlace place() const { return m_place; }

private:
    void work();

    Loop m_loop;
    ClipPlace m_place;
    int m_rate = 0;
    Decoder m_decoder;
    std::atomic<bool> m_cancel{false};
    std::atomic<bool> m_finished{false};
    std::atomic<double> m_share{0.0};
    mutable std::mutex m_lock;  ///< for result, report and the tone job
    std::optional<Waveform> m_waveform;
    QStringList m_report;
    ToneJob* m_tones = nullptr;  ///< while it is loading (under the lock)
    std::thread m_thread;
};

}  // namespace lumi::loop
