/**
 * @file TimeLane.cpp
 * @brief Loop: the lanes over time (stage 28a)
 */

#include "loop/TimeLane.hpp"

#include <QJsonValue>

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

double laneMin(ControlLane lane)
{
    return lane == ControlLane::Pitch ? -kPitchSemitonesMax : 0.0;
}

double laneMax(ControlLane lane)
{
    switch (lane)
    {
    case ControlLane::Vibrato: return kVibratoCentMax;
    case ControlLane::Pitch: return kPitchSemitonesMax;
    case ControlLane::Sustain:
    case ControlLane::Sostenuto:
    case ControlLane::Expression: break;
    }
    return 1.0;
}

double laneDefault(ControlLane lane)
{
    switch (lane)
    {
    case ControlLane::Expression: return 1.0;
    case ControlLane::Vibrato: return kVibratoOfLayer;
    case ControlLane::Sustain:
    case ControlLane::Sostenuto:
    case ControlLane::Pitch: break;
    }
    return 0.0;
}

QLatin1String controlLaneName(ControlLane lane)
{
    switch (lane)
    {
    case ControlLane::Sustain: return QLatin1String("sustain");
    case ControlLane::Sostenuto: return QLatin1String("sostenuto");
    case ControlLane::Expression: return QLatin1String("expression");
    case ControlLane::Vibrato: return QLatin1String("vibrato");
    case ControlLane::Pitch: return QLatin1String("pitch");
    }
    return QLatin1String("sustain");
}

bool TimeLanes::empty() const
{
    return std::all_of(controller.begin(), controller.end(), [](const std::vector<LanePoint>& p) { return p.empty(); }) &&
           std::all_of(switchControl.begin(), switchControl.end(), [](const SwitchLane& s) { return s.points.empty(); }) &&
           std::all_of(lines.begin(), lines.end(), [](const LineLane& l) { return l.points.empty(); }) && breath.empty();
}

void sanitizeBreath(std::vector<BreathMark>& breath, double steps)
{
    std::vector<BreathMark> sanitized;
    sanitized.reserve(breath.size());
    for (BreathMark a : breath)
    {
        if (!std::isfinite(a.position)) continue;
        if (steps > 0.0)
        {
            a.position = std::max(0.0, a.position);
            if (a.position >= steps) continue;
        }
        a.duration = std::isfinite(a.duration) ? std::clamp(a.duration, kBreathDurationMinS, kBreathDurationMaxS) : kDefaultBreathDurationS;
        a.amount = std::isfinite(a.amount) ? std::clamp(a.amount, kBreathAmountMin, 1.0) : 1.0;
        sanitized.push_back(a);
    }
    std::stable_sort(sanitized.begin(), sanitized.end(), [](const BreathMark& x, const BreathMark& y) { return x.position < y.position; });
    std::vector<BreathMark> single;
    for (const BreathMark& a : sanitized)
        if (!single.empty() && single.back().position == a.position)
            single.back() = a;  // one per position: the later one applies
        else
            single.push_back(a);
    if (single.size() > static_cast<std::size_t>(kTimeLanePointsMax)) single.resize(static_cast<std::size_t>(kTimeLanePointsMax));
    breath = std::move(single);
}

void sanitizePoints(std::vector<LanePoint>& points, double min, double max, double end, LaneKind kind)
{
    std::vector<LanePoint> sanitized;
    sanitized.reserve(points.size());
    for (LanePoint p : points)
    {
        if (!std::isfinite(p.position)) continue;
        if (end > 0.0)
        {
            // in the pattern: from 0 to before the end, like notes
            p.position = std::max(0.0, p.position);
            if (p.position >= end) continue;
        }
        p.value = std::isfinite(p.value) ? std::clamp(p.value, min, max) : min;
        sanitized.push_back(p);
    }
    std::stable_sort(sanitized.begin(), sanitized.end(),
                     [](const LanePoint& a, const LanePoint& b) { return a.position < b.position; });
    std::vector<LanePoint> single;
    for (std::size_t i = 0; i < sanitized.size();)
    {
        // all points at this position: [i, j)
        std::size_t j = i + 1;
        while (j < sanitized.size() && sanitized[j].position == sanitized[i].position) ++j;
        if (kind == LaneKind::Step || sanitized[j - 1].value == sanitized[i].value)
            single.push_back(sanitized[j - 1]);  // one point: the later one applies (as for the bend)
        else
        {
            single.push_back(sanitized[i]);  // a jump: from the first to the last (SV2 a)
            single.push_back(sanitized[j - 1]);
        }
        i = j;
    }
    if (single.size() > static_cast<std::size_t>(kTimeLanePointsMax))
        single.resize(static_cast<std::size_t>(kTimeLanePointsMax));
    points = std::move(single);
}

void sanitizeTimeLanes(TimeLanes& lanes, double steps)
{
    for (const ControlLane lane : kAllControlLanes) sanitizePoints(lanes.from(lane), laneMin(lane), laneMax(lane), steps);
    std::vector<SwitchLane> sanitized;
    for (SwitchLane& s : lanes.switchControl)
    {
        s.kind = s.kind.trimmed();
        if (s.kind.isEmpty()) continue;
        if (std::any_of(sanitized.begin(), sanitized.end(), [&s](const SwitchLane& g) { return g.kind == s.kind; }))
            continue;  // the first one per name stays
        // SR2 a (S273): a switch keeps its value (the steps of `mute` 0 … 3, `wah` in hundredths); it is rounded and
        // clamped when read according to the core (`switchesAtOnset`, `stepsInTone`, `harpDiagramAt`, editor)
        sanitizePoints(s.points, kSwitchMin, kSwitchMax, steps, LaneKind::Step);  // SPT1-1 a: switches are steps
        sanitized.push_back(std::move(s));
    }
    // by name — this is also how it is in the file (a JSON object sorts its keys)
    std::sort(sanitized.begin(), sanitized.end(), [](const SwitchLane& a, const SwitchLane& b) { return a.kind < b.kind; });
    lanes.switchControl = std::move(sanitized);
    // 34m-10e (AT3-1 a): the lines of the core by name like the switches, but as a line; clamped according to the core
    // when read
    std::vector<LineLane> lines;
    for (LineLane& l : lanes.lines)
    {
        l.name = l.name.trimmed();
        if (l.name.isEmpty()) continue;
        if (std::any_of(lines.begin(), lines.end(), [&l](const LineLane& g) { return g.name == l.name; })) continue;
        sanitizePoints(l.points, kLineMin, kLineMax, steps, LaneKind::Line);
        lines.push_back(std::move(l));
    }
    std::sort(lines.begin(), lines.end(), [](const LineLane& a, const LineLane& b) { return a.name < b.name; });
    lanes.lines = std::move(lines);
    // 34m-10f-2 (AZ1 a): one breath mark per position (the later one applies), the duration within its limits
    sanitizeBreath(lanes.breath, steps);
}

double levelAt(const std::vector<LanePoint>& points, double position, double previous)
{
    double value = previous;
    for (const LanePoint& p : points)
    {
        if (p.position > position) break;
        value = p.value;
    }
    return value;
}

double curveAt(const std::vector<LanePoint>& points, double position, double defaultValue)
{
    // SV1 a: before the first point the default
    if (points.empty() || position < points.front().position) return defaultValue;
    // the last point at or before the position — at a jump the second (SV2 a)
    std::size_t i = 0;
    while (i + 1 < points.size() && points[i + 1].position <= position) ++i;
    if (i + 1 == points.size()) return points.back().value;
    const LanePoint& a = points[i];
    const LanePoint& b = points[i + 1];  // b.position > position >= a.position
    return a.value + (b.value - a.value) * (position - a.position) / (b.position - a.position);
}

namespace
{

void sortByPosition(std::vector<LanePoint>& points)
{
    std::stable_sort(points.begin(), points.end(), [](const LanePoint& a, const LanePoint& b) { return a.position < b.position; });
}

}  // namespace

void completeStart(std::vector<LanePoint>& points)
{
    if (points.empty()) return;
    sortByPosition(points);
    if (points.front().position > 0.0) points.insert(points.begin(), LanePoint{0.0, points.front().value});
}

void stepToLine(std::vector<LanePoint>& points, double previous)
{
    sortByPosition(points);
    // up to version 18: one point per position, the later one applies
    std::vector<LanePoint> steps;
    for (const LanePoint& p : points)
    {
        if (!steps.empty() && steps.back().position == p.position)
            steps.back() = p;
        else
            steps.push_back(p);
    }
    std::vector<LanePoint> line;
    double before = previous;
    for (const LanePoint& p : steps)
    {
        // before the first point the default applies (SV1 a) — no point with it is needed there
        if (!line.empty() && p.value != before) line.push_back(LanePoint{p.position, before});
        line.push_back(p);
        before = p.value;
    }
    points = std::move(line);
}

void timeLanesBeforeVersion19(TimeLanes& lanes)
{
    for (const ControlLane lane : kAllControlLanes)
    {
        if (lane == ControlLane::Sustain || lane == ControlLane::Sostenuto)
            stepToLine(lanes.from(lane), laneDefault(lane));
        else
            completeStart(lanes.from(lane));
    }
}

QJsonArray pointsToJson(const std::vector<LanePoint>& points)
{
    QJsonArray values;
    for (const LanePoint& p : points) values.append(QJsonArray{p.position, p.value});
    return values;
}

std::vector<LanePoint> pointsFromJson(const QJsonArray& values)
{
    std::vector<LanePoint> points;
    for (const QJsonValue& v : values)
    {
        const QJsonArray pair = v.toArray();
        if (pair.size() < 2) continue;
        points.push_back(LanePoint{pair[0].toDouble(0.0), pair[1].toDouble(0.0)});
    }
    return points;
}

QJsonObject timeLanesToJson(const TimeLanes& lanes)
{
    QJsonObject o;
    // always all five (always write file fields): an empty lane is the default
    for (const ControlLane lane : kAllControlLanes) o[controlLaneName(lane)] = pointsToJson(lanes.from(lane));
    QJsonObject switchControl;
    for (const SwitchLane& s : lanes.switchControl) switchControl[s.kind] = pointsToJson(s.points);
    o[QStringLiteral("switches")] = switchControl;
    QJsonObject lines;  // 34m-10e: always written, even when empty
    for (const LineLane& l : lanes.lines) lines[l.name] = pointsToJson(l.points);
    o[QStringLiteral("lines")] = lines;
    // 34m-10f-2: always written, even when empty; since version 23 (34m-10f-8, EA1 a) as a triple [step, duration, amount]
    QJsonArray breath;
    for (const BreathMark& a : lanes.breath) breath.append(QJsonArray{a.position, a.duration, a.amount});
    o[QStringLiteral("breaths")] = breath;
    return o;
}

TimeLanes timeLanesFromJson(const QJsonObject& o)
{
    TimeLanes lanes;
    for (const ControlLane lane : kAllControlLanes) lanes.from(lane) = pointsFromJson(o.value(controlLaneName(lane)).toArray());
    const QJsonObject switchControl = o.value(QStringLiteral("switches")).toObject();
    for (auto it = switchControl.begin(); it != switchControl.end(); ++it)
        lanes.switchControl.push_back(SwitchLane{it.key(), pointsFromJson(it.value().toArray())});
    const QJsonObject lines = o.value(QStringLiteral("lines")).toObject();  // since version 21
    for (auto it = lines.begin(); it != lines.end(); ++it)
        lanes.lines.push_back(LineLane{it.key(), pointsFromJson(it.value().toArray())});
    // since version 22; a pair (version 22) breathes in fully, a triple carries the amount (version 23)
    for (const QJsonValue& v : o.value(QStringLiteral("breaths")).toArray())
    {
        const QJsonArray t = v.toArray();
        if (t.size() < 2) continue;
        lanes.breath.push_back(BreathMark{t[0].toDouble(0.0), t[1].toDouble(kDefaultBreathDurationS), t.size() >= 3 ? t[2].toDouble(1.0) : 1.0});
    }
    return lanes;
}

}  // namespace lumi::loop
