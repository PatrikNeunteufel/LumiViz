/**
 * @file Begrenzer.cpp
 * @brief Limiter fuer den Mixer des Composers (Composer_Konzept §9g, L4 a, L2-1 b)
 */

#include "audio/Limiter.hpp"

#include <algorithm>
#include <cmath>

MasterLimiter::MasterLimiter(int sampleRate)
    : m_n(std::max<std::size_t>(1, static_cast<std::size_t>(std::lround(kLookaheadMs * std::max(1, sampleRate) / 1000.0))))
    , m_returnShare(1.0 - std::exp(-1000.0 / (kReleaseMs * static_cast<double>(std::max(1, sampleRate)))))
    , m_delay(2 * m_n)
    , m_targets(m_n)
    , m_minFrame(m_n)
    , m_minValue(m_n)
{
    reset();
}

void MasterLimiter::reset()
{
    m_frame = 0;
    std::fill(m_delay.begin(), m_delay.end(), 0.0f);
    std::fill(m_targets.begin(), m_targets.end(), 1.0);
    m_sum = static_cast<double>(m_n);
    m_belowOne = 0;
    m_target = 1.0;
    m_gain = 1.0;
    m_minHead = 0;
    m_minCount = 0;
}

void MasterLimiter::process(float* stereo, std::size_t frames)
{
    std::size_t limited = 0;
    for (std::size_t i = 0; i < frames; ++i)
    {
        float& left = stereo[2 * i];
        float& right = stereo[2 * i + 1];
        const std::uint64_t t = m_frame++;

        // --- was dieser Frame braucht, ins gleitende Minimum
        const double peak = std::max(std::abs(left), std::abs(right));
        const double needed = peak > kCeiling ? kCeiling / peak : 1.0;
        while (m_minCount > 0 && m_minValue[(m_minHead + m_minCount - 1) % m_n] >= needed) --m_minCount;
        const std::size_t back = (m_minHead + m_minCount) % m_n;
        m_minFrame[back] = t;
        m_minValue[back] = needed;
        ++m_minCount;
        // das Fenster reicht vom Frame t − (n − 1) bis t
        while (m_minFrame[m_minHead] + (m_n - 1) < t)
        {
            m_minHead = (m_minHead + 1) % m_n;
            --m_minCount;
        }
        const double lookahead = m_minValue[m_minHead];

        // --- Ziel-Verstaerkung: weich zurueck nach 1 (die letzten Reste auf genau
        //     1), nie ueber dem, was die Vorschau verlangt
        if (m_target < 1.0)
        {
            m_target += (1.0 - m_target) * m_returnShare;
            if (1.0 - m_target < 1e-6) m_target = 1.0;
        }
        m_target = std::min(m_target, lookahead);

        // --- die Verstaerkung: Mittel der letzten n Ziele (gleitender Anlauf)
        const std::size_t slot = static_cast<std::size_t>(t % m_n);
        const double old = m_targets[slot];
        if (old < 1.0) --m_belowOne;
        if (m_target < 1.0) ++m_belowOne;
        m_targets[slot] = m_target;
        m_sum += m_target - old;
        if (slot == m_n - 1)  // einmal je Umlauf genau nachrechnen, gegen Rundungsdrift
        {
            m_sum = 0.0;
            for (const double z : m_targets) m_sum += z;
        }
        m_gain = m_belowOne == 0 ? 1.0 : std::min(1.0, m_sum / static_cast<double>(m_n));

        // --- verzoegern: den Frame ablegen, den von vor n − 1 Frames ausgeben
        m_delay[2 * slot] = left;
        m_delay[2 * slot + 1] = right;
        const std::size_t out = static_cast<std::size_t>((t + 1) % m_n);
        left = m_delay[2 * out];
        right = m_delay[2 * out + 1];
        if (m_gain < 1.0)
        {
            left = static_cast<float>(left * m_gain);
            right = static_cast<float>(right * m_gain);
            ++limited;
        }
    }
    if (limited > 0) m_limited.fetch_add(limited, std::memory_order_relaxed);
}
