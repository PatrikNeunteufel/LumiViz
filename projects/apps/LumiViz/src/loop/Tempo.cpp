/**
 * @file Tempo.cpp
 * @brief Loop: the tempo lane and the tempo map step <-> time (SPT-3, TP1-1 a)
 */
#include "loop/Tempo.hpp"

#include "loop/TimeLane.hpp"  // kTimeLanePointsMax

#include <QJsonObject>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// Below this |w^q - 1| a ramp counts as constant tempo (linear) — otherwise the closed
/// form divides by almost 0.
constexpr double kSameTempo = 1e-12;

}  // namespace

bool sanitizeTempo(std::vector<TempoPoint>& points, double bpmMin, double bpmMax)
{
    const std::vector<TempoPoint> previous = points;
    for (TempoPoint& p : points)
    {
        if (!std::isfinite(p.position) || p.position < 0.0) p.position = 0.0;
        if (!std::isfinite(p.bpm)) p.bpm = bpmMin;
        p.bpm = std::clamp(p.bpm, bpmMin, bpmMax);
        p.q = std::clamp(p.q, kTempoQMin, kTempoQMax);
    }
    std::stable_sort(points.begin(), points.end(),
                     [](const TempoPoint& a, const TempoPoint& b) { return a.position < b.position; });
    // per position the first and the last point (SV2 a); equal values become one
    std::vector<TempoPoint> fresh;
    for (std::size_t i = 0; i < points.size();)
    {
        std::size_t j = i;
        while (j + 1 < points.size() && points[j + 1].position == points[i].position) ++j;
        fresh.push_back(points[i]);
        if (j > i && points[j].bpm != points[i].bpm) fresh.push_back(points[j]);
        else if (j > i) fresh.back().q = points[j].q;  // the ramp from here takes the q of the last one
        i = j + 1;
    }
    if (fresh.size() > static_cast<std::size_t>(kTimeLanePointsMax)) fresh.resize(static_cast<std::size_t>(kTimeLanePointsMax));
    points = std::move(fresh);
    return points != previous;
}

QJsonArray tempoAsJson(const std::vector<TempoPoint>& points)
{
    QJsonArray list;
    for (const TempoPoint& p : points)
    {
        QJsonObject o;
        o[QStringLiteral("position")] = p.position;
        o[QStringLiteral("bpm")] = p.bpm;
        o[QStringLiteral("q")] = p.q;
        list.append(o);
    }
    return list;
}

std::vector<TempoPoint> tempoFromJson(const QJsonArray& list)
{
    std::vector<TempoPoint> points;
    for (const QJsonValue& v : list)
    {
        const QJsonObject o = v.toObject();
        TempoPoint p;
        p.position = o.value(QStringLiteral("position")).toDouble(0.0);
        p.bpm = o.value(QStringLiteral("bpm")).toDouble(p.bpm);
        p.q = o.value(QStringLiteral("q")).toInt(kDefaultTempoQ);
        points.push_back(p);
    }
    return points;
}

TempoMap::TempoMap(double bpm, int stepsPerBeat, std::vector<TempoPoint> points)
    : m_bpm(bpm), m_stepsPerBeat(stepsPerBeat)
{
    m_valid = bpm > 0.0 && stepsPerBeat > 0;
    if (!m_valid) return;
    // exactly the expression used up to version 19 (pedal plan, string plan, panel)
    m_stepMs = 60000.0 / bpm / stepsPerBeat;
    if (points.empty()) return;

    // Pieces: before the first point the default, a ramp for each pair of different positions,
    // after the last point its tempo; a jump (two points at one position) gives no piece
    if (points.front().position > 0.0) m_pieces.push_back(Piece{0.0, 0.0, 0.0, bpm, bpm, kDefaultTempoQ});
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const TempoPoint& p = points[i];
        if (i + 1 < points.size())
        {
            const TempoPoint& n = points[i + 1];
            if (n.position <= p.position) continue;  // Jump: the second applies
            m_pieces.push_back(Piece{p.position, n.position, 0.0, p.bpm, n.bpm, p.q});
        }
        else
            m_pieces.push_back(Piece{p.position, p.position, 0.0, p.bpm, p.bpm, p.q});
    }
    for (std::size_t i = 1; i < m_pieces.size(); ++i)
        m_pieces[i].ms = msInPiece(m_pieces[i - 1], m_pieces[i].from);
}

const TempoMap::Piece* TempoMap::segmentAt(double step) const
{
    // the last piece that starts at or before the position; before that the first
    auto it = std::upper_bound(m_pieces.begin(), m_pieces.end(), step,
                               [](double s, const Piece& st) { return s < st.from; });
    if (it == m_pieces.begin()) return &m_pieces.front();
    return &*(it - 1);
}

double TempoMap::msInPiece(const Piece& s, double step) const
{
    const double c = 60000.0 / (s.startBpm * m_stepsPerBeat);  // ms per step at the start
    const double dx = step - s.from;
    const double length = s.to - s.from;
    if (s.startBpm == s.endBpm || length <= 0.0 || dx <= 0.0) return s.ms + dx * c;
    const double w = s.endBpm / s.startBpm;
    const double k = std::pow(w, s.q) - 1.0;
    const double u = std::min(dx, length) / length;
    double t = 0.0;
    if (std::abs(k) < kSameTempo)
        t = c * length * u;
    else if (s.q == 1)
        t = c * length * std::log1p(k * u) / k;
    else
    {
        const double p = 1.0 - 1.0 / s.q;
        t = c * length * (std::pow(1.0 + k * u, p) - 1.0) / (k * p);
    }
    // beyond the end: continue with the end tempo (while building the pieces; otherwise a
    // ramp ends at the next point)
    if (dx > length) t += (dx - length) * 60000.0 / (s.endBpm * m_stepsPerBeat);
    return s.ms + t;
}

double TempoMap::bpmAt(double step) const
{
    if (!m_valid) return 0.0;
    if (fixed()) return m_bpm;
    const Piece& s = *segmentAt(step);
    const double length = s.to - s.from;
    if (s.startBpm == s.endBpm || length <= 0.0) return s.startBpm;
    const double u = std::clamp((step - s.from) / length, 0.0, 1.0);
    const double w = s.endBpm / s.startBpm;
    const double k = std::pow(w, s.q) - 1.0;
    return s.startBpm * std::pow(1.0 + k * u, 1.0 / s.q);
}

double TempoMap::msAt(double step) const
{
    if (!m_valid) return 0.0;
    if (fixed()) return step * m_stepMs;
    return msInPiece(*segmentAt(step), step);
}

double TempoMap::durationMs(double step, double duration) const
{
    if (!m_valid) return 0.0;
    if (fixed()) return duration * 60000.0 / m_bpm / m_stepsPerBeat;
    return msAt(step + duration) - msAt(step);
}

double TempoMap::stepMsAt(double step) const
{
    if (!m_valid) return 0.0;
    if (fixed()) return m_stepMs;
    return 60000.0 / (bpmAt(step) * m_stepsPerBeat);
}

double TempoMap::stepAtMs(double ms) const
{
    if (!m_valid) return 0.0;
    if (fixed()) return ms / m_stepMs;
    // the last piece that has already started at this time
    auto it = std::upper_bound(m_pieces.begin(), m_pieces.end(), ms,
                               [](double t, const Piece& st) { return t < st.ms; });
    const Piece& s = it == m_pieces.begin() ? m_pieces.front() : *(it - 1);
    const double c = 60000.0 / (s.startBpm * m_stepsPerBeat);
    const double dt = ms - s.ms;
    const double length = s.to - s.from;
    if (s.startBpm == s.endBpm || length <= 0.0 || dt <= 0.0) return s.from + dt / c;
    const double w = s.endBpm / s.startBpm;
    const double k = std::pow(w, s.q) - 1.0;
    const double r = dt / (c * length);  // Time relative to the ramp at the start tempo
    double u = 0.0;
    if (std::abs(k) < kSameTempo)
        u = r;
    else if (s.q == 1)
        u = std::expm1(r * k) / k;
    else
    {
        const double p = 1.0 - 1.0 / s.q;
        u = (std::pow(1.0 + r * k * p, 1.0 / p) - 1.0) / k;
    }
    if (u <= 1.0) return s.from + u * length;
    // after the end of the ramp (impossible only on the last piece): continue with the end tempo
    const double end = msInPiece(s, s.to);
    return s.to + (ms - end) * s.endBpm * m_stepsPerBeat / 60000.0;
}

double TempoMap::frameAt(double step, int rate) const
{
    if (!m_valid || rate <= 0) return 0.0;
    // when fixed, exactly the expression of the compute core up to version 19
    if (fixed()) return step * (rate * 60.0 / m_bpm / m_stepsPerBeat);
    return msAt(step) * rate / 1000.0;
}

double TempoMap::stepFramesAt(double step, int rate) const
{
    if (!m_valid || rate <= 0) return 0.0;
    if (fixed()) return rate * 60.0 / m_bpm / m_stepsPerBeat;
    return stepMsAt(step) * rate / 1000.0;
}

TempoExcerpt tempoExcerpt(const std::vector<TempoPoint>& points, double bpm, int stepsPerBeat, double from,
                                double to)
{
    if (points.empty()) return {bpm, {}};
    const TempoMap tempoMap(bpm, stepsPerBeat, points);
    TempoExcerpt out;
    out.bpm = tempoMap.bpmAt(from);
    // the ramp running at `x`: its start before or (with `atPosition`) at `x`, its end after it;
    // its q, -1 = none
    const auto rampAt = [&](double x, bool atPosition) {
        for (std::size_t i = 0; i + 1 < points.size(); ++i)
        {
            const bool start = atPosition ? points[i].position <= x : points[i].position < x;
            if (start && points[i + 1].position > x && points[i].bpm != points[i + 1].bpm) return points[i].q;
        }
        return -1;
    };
    if (const int q = rampAt(from, true); q > 0) out.points.push_back(TempoPoint{0.0, out.bpm, q});
    // the points after it up to the end — including one exactly at the end: a ramp ends there
    for (const TempoPoint& p : points)
        if (p.position > from && p.position <= to) out.points.push_back(TempoPoint{p.position - from, p.bpm, p.q});
    if (const int q = rampAt(to, false); to > from && q > 0) out.points.push_back(TempoPoint{to - from, tempoMap.bpmAt(to), q});
    return out;
}

std::vector<TempoPoint> tempoForPasses(const std::vector<TempoPoint>& points, double bpm, int stepsPerBeat,
                                             double pass, int times)
{
    if (points.empty() || pass <= 0.0) return {};
    const TempoExcerpt single = tempoExcerpt(points, bpm, stepsPerBeat, 0.0, pass);
    const double atEnd = TempoMap(single.bpm, stepsPerBeat, single.points).bpmAt(pass);
    std::vector<TempoPoint> all = single.points;
    for (int r = 1; r < times; ++r)
    {
        const double seam = r * pass;
        // the seam: from the tempo at the end to the one at the start (without the two points a ramp would run across)
        all.push_back(TempoPoint{seam, atEnd, kDefaultTempoQ});
        all.push_back(TempoPoint{seam, single.bpm, kDefaultTempoQ});
        for (const TempoPoint& p : single.points) all.push_back(TempoPoint{seam + p.position, p.bpm, p.q});
    }
    // per position the first and the last (at the seam: the end and the point of the start)
    sanitizeTempo(all, 0.0, 1e300);
    return all;
}

double TimeInClip::ms(double from, double to) const
{
    if (!m_tempoMap.valid()) return 0.0;
    if (m_tempoMap.fixed()) return (to - from) * m_tempoMap.stepMsAt(0.0);
    return m_tempoMap.msAt(m_clip + to) - m_tempoMap.msAt(m_clip + from);
}

double TimeInClip::durationMs(double from, double duration) const
{
    return m_tempoMap.durationMs(m_clip + from, duration);
}

double TimeInClip::stepAfter(double from, double ms) const
{
    if (!m_tempoMap.valid()) return from;
    if (m_tempoMap.fixed()) return from + ms / m_tempoMap.stepMsAt(0.0);
    return m_tempoMap.stepAtMs(m_tempoMap.msAt(m_clip + from) + ms) - m_clip;
}

}  // namespace lumi::loop
