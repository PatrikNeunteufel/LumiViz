/**
 * @file Clock.hpp
 * @brief Composer: the clock with a transport of its own (concept §4, decision C2 a)
 *
 * Without an audio channel the time of the Composer runs by the wall clock:
 * start, stop, to the start, jump. The position on the timeline determines the
 * image — not the elapsed time. At the end of the composition the clock holds;
 * in the loop (Loop, C2b) it starts over there.
 *
 * The time source is replaceable (test); the default is a steady clock.
 * No Qt object, no thread: whoever draws asks for `positionMs()`.
 */
#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>

namespace lumi::composer
{

class Clock
{
public:
    using TimeSource = std::function<std::int64_t()>;  ///< milliseconds, steadily increasing

    Clock() : m_source(&Clock::wallClockMs) {}
    explicit Clock(TimeSource source) : m_source(std::move(source)) {}

    /// Length of the composition; 0 = no end. A position beyond it is clamped.
    void setLengthMs(std::int64_t lengthMs)
    {
        const std::int64_t position = returnMs();
        m_lengthMs = std::max<std::int64_t>(0, lengthMs);
        setPosition(position);
    }
    [[nodiscard]] std::int64_t lengthMs() const { return m_lengthMs; }

    /// Overlap in the loop (decisions Patrik S99, concept §4): the start begins this
    /// much time before the end — one round takes the length minus the overlap, and
    /// in the window two positions run at the same time (`positionMs` in front,
    /// `secondPositionMs` in the rear). Without the loop it has no effect.
    void setOverlapMs(std::int64_t overlapMs)
    {
        const std::int64_t position = returnMs();
        const bool wasRunning = running();
        m_overlapMs = std::max<std::int64_t>(0, overlapMs);
        m_running = wasRunning;
        setPosition(position);
    }
    /// The overlap that takes effect: at most half the length.
    [[nodiscard]] std::int64_t overlapMs() const { return std::min(m_overlapMs, m_lengthMs / 2); }
    /// The duration of one round of the loop.
    [[nodiscard]] std::int64_t roundTripMs() const { return m_lengthMs - overlapMs(); }

    void start()
    {
        if (running()) return;
        std::int64_t position = returnMs();
        // arrived at the end: from the beginning
        if (m_lengthMs > 0 && position >= m_lengthMs) position = 0;
        m_positionMs = position;
        m_anchorMs = m_source();
        m_running = true;
    }
    void stop()
    {
        // in the window remember the rear position: after the hold both run again
        m_positionMs = returnMs();
        m_running = false;
    }
    void toStart() { jumpTo(0); }
    /// Jump to a position; whether the clock is running stays unchanged.
    void jumpTo(std::int64_t position) { setPosition(position); }

    /// Loop (C2b, Loop button): at the end the clock starts over instead of
    /// holding. Without a length there is no end, and so no loop either.
    void setLoop(bool an)
    {
        if (an == m_loop) return;
        // record the position: without the loop the raw time counts in full again
        // — and whether it is running: a clock standing at the end does not start running
        // — in the window the rear one: without the loop the composition plays out its end
        const std::int64_t position = returnMs();
        const bool wasRunning = running();
        m_loop = an;
        m_running = wasRunning;
        setPosition(position);
    }
    [[nodiscard]] bool loop() const { return m_loop; }

    /// Is the clock running? At the end of the composition it holds by itself —
    /// except in the loop.
    [[nodiscard]] bool running() const
    {
        return m_running && (loops() || !(m_lengthMs > 0 && raw() >= m_lengthMs));
    }
    /// Started and come to a stop at the end by itself (not stopped by a call).
    [[nodiscard]] bool atEnd() const { return m_running && !running(); }
    [[nodiscard]] std::int64_t positionMs() const
    {
        const std::int64_t s = raw();
        if (m_lengthMs <= 0) return s;
        if (!loops()) return std::min(s, m_lengthMs);
        const std::int64_t roundTrip = roundTripMs();
        if (m_running) return s % roundTrip;
        // stopped: the position stays where it is — in the rear window it shows the front one
        const std::int64_t position = std::min(s, m_lengthMs);
        return overlapMs() > 0 && position >= roundTrip ? position - roundTrip : position;
    }
    /// The position in the rear window that runs in the loop at the same time as
    /// `positionMs`; -1 = none. It exists only if there already is an end that plays
    /// into it: not in the first round and not after a jump into the front window. A
    /// jump into the rear window, on the other hand, shows both.
    [[nodiscard]] std::int64_t secondPositionMs() const
    {
        if (!loops() || overlapMs() <= 0) return -1;
        const std::int64_t s = raw();
        const std::int64_t roundTrip = roundTripMs();
        if (s < roundTrip) return -1;
        const std::int64_t front = m_running ? s % roundTrip : std::min(s, m_lengthMs) - roundTrip;
        return front < overlapMs() ? front + roundTrip : -1;
    }
    /// The position to which a `jumpTo` restores the current state: in the window
    /// the rear one (then both run again), otherwise `positionMs`.
    [[nodiscard]] std::int64_t returnMs() const
    {
        const std::int64_t second = secondPositionMs();
        return second >= 0 ? second : positionMs();
    }
    /// Has the loop already wrapped around once (or is the clock beyond the round)?
    /// Then in the front window the end plays into it.
    [[nodiscard]] bool wrapped() const { return loops() && raw() >= roundTripMs(); }

private:
    static std::int64_t wallClockMs()
    {
        using namespace std::chrono;
        return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
    [[nodiscard]] bool loops() const { return m_loop && m_lengthMs > 0; }
    [[nodiscard]] std::int64_t raw() const
    {
        return m_running ? m_positionMs + (m_source() - m_anchorMs) : m_positionMs;
    }
    void setPosition(std::int64_t position)
    {
        position = std::max<std::int64_t>(0, position);
        if (m_lengthMs > 0) position = std::min(position, m_lengthMs);
        m_positionMs = position;
        if (m_running) m_anchorMs = m_source();
    }

    TimeSource m_source;
    std::int64_t m_positionMs = 0;  ///< position at the last start / stop / jump
    std::int64_t m_anchorMs = 0;   ///< time of the source at this event
    std::int64_t m_lengthMs = 0;
    std::int64_t m_overlapMs = 0;  ///< configured; what takes effect is given by `overlapMs()`
    bool m_running = false;
    bool m_loop = false;
};

}  // namespace lumi::composer
