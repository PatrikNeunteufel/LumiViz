/**
 * @file HandPath.cpp
 * @brief InstrumentCore: the path of the fretting hand (ZG3 b; the calculation verbatim from `loop/Instrument.cpp`,
 *        stages 25c, 28c-1b)
 */
#include "InstrumentCore/HandPath.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <numbers>

namespace lumi::core_models
{

HandPath::HandPath(double rate, int headTone, const std::vector<HandChange>& changes, std::vector<std::pair<std::int64_t, double>> bend,
                 bool fretless, double msPerSemitone)
    : m_fretless(fretless), m_headPitch(headTone), m_bend(std::move(bend))
{
    const double perSemitone = std::clamp(msPerSemitone, kGlideMsMin, kGlideMsMax);
    int previous = headTone;
    std::int64_t previousChange = 0;
    for (const HandChange& w : changes)
    {
        const int tone = w.tone;
        Section from;
        from.arrival = std::max<std::int64_t>(previousChange, w.arrival);
        from.from = previous;
        from.to = tone;
        from.glides = w.glides;
        from.start = from.arrival;
        if (w.glides)
        {
            const auto duration = std::llround(std::abs(tone - previous) * perSemitone * rate / 1000.0);
            from.start = std::max<std::int64_t>(previousChange, from.arrival - duration);
        }
        m_sections.push_back(from);
        previous = tone;
        previousChange = from.arrival;
    }
}

void HandPath::setLanes(double rate, std::vector<std::pair<std::int64_t, double>> pitch,
                          const std::vector<std::pair<std::int64_t, double>>& vibratoCent, double vibratoHz, double onsetMs)
{
    for (auto& p : pitch) m_pitchLane.push_back(p);
    for (const auto& [frame, cent] : vibratoCent) m_vibratoLane.push_back({frame, std::max(0.0, cent)});
    m_vibratoStep = 2.0 * std::numbers::pi * vibratoHz / rate;
    m_vibratoOnset = std::max(1.0, onsetMs * rate / 1000.0);
}

std::size_t HandPath::begun(std::int64_t t) const
{
    std::size_t k = 0;
    while (k < m_sections.size() && m_sections[k].start <= t) ++k;
    return k;
}

double HandPath::share(const Section& from, std::int64_t t)
{
    return static_cast<double>(t - from.start) / static_cast<double>(from.arrival - from.start);
}

double HandPath::toneAt(std::int64_t t) const
{
    const std::size_t k = begun(t);
    if (k == 0) return m_headPitch;
    const Section& from = m_sections[k - 1];
    return t < from.arrival ? glide(from.from, from.to, share(from, t)) : from.to;
}

double HandPath::bendAt(std::int64_t t) const
{
    if (m_bend.empty()) return 0.0;
    if (t <= m_bend.front().first) return m_bend.front().second;
    for (std::size_t i = 1; i < m_bend.size(); ++i)
    {
        const auto& [ta, ha] = m_bend[i - 1];
        const auto& [tb, hb] = m_bend[i];
        if (t < tb) return tb > ta ? ha + (hb - ha) * static_cast<double>(t - ta) / static_cast<double>(tb - ta) : hb;
    }
    return m_bend.back().second;
}

double HandPath::ratio(std::int64_t t) const
{
    return std::exp2((toneAt(t) + bendAt(t) + laneAt(t) - m_headPitch) / 12.0);
}

double HandPath::laneAt(std::int64_t t) const
{
    double cent = 0.0;
    if (!m_vibratoLane.empty())
    {
        const double depth = linear(m_vibratoLane, t) * std::min(1.0, static_cast<double>(t) / m_vibratoOnset);
        cent = depth * std::sin(m_vibratoStep * static_cast<double>(t));
    }
    return linear(m_pitchLane, t) + cent / 100.0;
}

double HandPath::highest() const
{
    double tone = m_headPitch;
    for (const Section& from : m_sections) tone = std::max(tone, static_cast<double>(from.to));
    double bend = 0.0;
    for (const auto& point : m_bend) bend = std::max(bend, point.second);
    double lane = 0.0;
    for (const auto& point : m_pitchLane) lane = std::max(lane, point.second);
    double vibrato = 0.0;
    for (const auto& point : m_vibratoLane) vibrato = std::max(vibrato, point.second);
    return std::exp2((tone + bend + lane - m_headPitch) / 12.0 + vibrato / 1200.0);
}

double HandPath::lowest() const
{
    double tone = m_headPitch;
    for (const Section& from : m_sections) tone = std::min(tone, static_cast<double>(from.to));
    double bend = 0.0;
    for (const auto& point : m_bend) bend = std::min(bend, point.second);
    double lane = 0.0;
    for (const auto& point : m_pitchLane) lane = std::min(lane, point.second);
    double vibrato = 0.0;
    for (const auto& point : m_vibratoLane) vibrato = std::max(vibrato, point.second);
    return std::exp2((tone + bend + lane - m_headPitch) / 12.0 - vibrato / 1200.0);
}

double HandPath::glide(int from, int to, double w) const
{
    const int steps = std::abs(to - from);
    if (m_fretless || steps == 0) return from + (to - from) * w;
    const double direction = to > from ? 1.0 : -1.0;
    const double position = std::clamp(w, 0.0, 1.0) * steps;
    const double fret = std::min(std::floor(position), static_cast<double>(steps - 1));
    const double inner = position - fret;
    const double further = inner < kFretHold ? 0.0 : (inner - kFretHold) / (1.0 - kFretHold);
    return from + direction * (fret + further);
}

double HandPath::linear(const std::vector<std::pair<std::int64_t, double>>& points, std::int64_t t)
{
    if (points.empty()) return 0.0;
    if (t <= points.front().first) return points.front().second;
    for (std::size_t i = 1; i < points.size(); ++i)
    {
        const auto& [ta, wa] = points[i - 1];
        const auto& [tb, wb] = points[i];
        if (t < tb) return tb > ta ? wa + (wb - wa) * static_cast<double>(t - ta) / static_cast<double>(tb - ta) : wb;
    }
    return points.back().second;
}

}  // namespace lumi::core_models
