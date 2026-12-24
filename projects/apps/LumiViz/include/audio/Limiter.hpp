/**
 * @file Limiter.hpp
 * @brief A limiter for stereo floating point: keeps the peaks below a
 *        ceiling instead of clipping them hard (docs/ui/Composer_Konzept.md §9g,
 *        decision Patrik S126, L4 a; look-ahead since S130, L2-1 b)
 *
 * Without engine and without Qt. The engine attaches it to a mixer as a DSP
 * (`IAudioEngine::setMixerLimiter`).
 *
 * How it computes: per frame the larger peak of both channels (both channels
 * alike, so that the stereo image stands still) and from it the gain that would bring this
 * frame exactly to the ceiling. It looks **about 5 ms ahead**: over the look-ahead the
 * gain glides down to what the coming peak needs, and afterwards rises
 * smoothly again (release). In return the sound
 * arrives `delayFrames()` later. Without look-ahead the
 * gain jumped at every peak within one frame — that clicked audibly (Sichttest
 * 11, L2). What never exceeds the ceiling stays the same **bit by bit**, only
 * delayed — the gain is then exactly 1.
 *
 * Why it keeps to the ceiling: the gain of a frame is the mean
 * of the target gains of the last n frames (n = look-ahead); each of them is
 * the minimum over the n frames from it on, so it covers the frame itself and
 * is not above what it needs.
 */
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

class MasterLimiter
{
public:
    /// Ceiling −0.1 dBFS (L4 a).
    static constexpr float kCeiling = 0.98855309f;
    /// This is how long the gain takes after a peak to go about 63 % of the
    /// way back to 1.
    static constexpr double kReleaseMs = 80.0;
    /// This is how far it looks ahead (L2-1 b, S130).
    static constexpr double kLookaheadMs = 5.0;

    explicit MasterLimiter(int sampleRate);

    /// Limit `frames` stereo frames (left, right) in place; what
    /// comes out is delayed by `delayFrames()` (silence at the start).
    void process(float* stereo, std::size_t frames);
    /// Back to the start: gain 1, look-ahead empty (for example after a jump).
    void reset();
    /// The gain of the frame output last, 0…1 (1 = not engaged).
    [[nodiscard]] double gain() const { return m_gain; }
    /// The sound arrives this many frames later.
    [[nodiscard]] std::size_t delayFrames() const { return m_n - 1; }
    /// How many frames have been limited since creation (gain below 1).
    /// May be read from a thread other than the one that computes.
    [[nodiscard]] std::size_t limitedFrames() const { return m_limited.load(std::memory_order_relaxed); }

private:
    std::size_t m_n;    ///< Length of the look-ahead in frames (at least 1)
    double m_returnShare;  ///< Share of the remaining way to 1 per frame

    std::uint64_t m_frame = 0;      ///< Counter of the incoming frames
    std::vector<float> m_delay;    ///< the last n frames, stereo (ring)
    std::vector<double> m_targets;    ///< the last n target gains (ring)
    double m_sum = 0.0;           ///< Sum of m_targets
    std::size_t m_belowOne = 0;    ///< how many of m_targets are below 1
    double m_target = 1.0;            ///< current target gain (with release)
    double m_gain = 1.0;

    // sliding minimum of the required gain over the look-ahead
    // (monotonic queue, ring with n slots)
    std::vector<std::uint64_t> m_minFrame;
    std::vector<double> m_minValue;
    std::size_t m_minHead = 0;
    std::size_t m_minCount = 0;

    std::atomic<std::size_t> m_limited{0};
};
