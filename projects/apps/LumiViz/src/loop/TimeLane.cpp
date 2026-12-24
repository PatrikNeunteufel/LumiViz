/**
 * @file Zeitspur.cpp
 * @brief Loop: die Spuren ueber der Zeit (Stufe 28a)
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
            single.back() = a;  // je Stelle eines: das spaetere gilt
        else
            single.push_back(a);
    if (single.size() > static_cast<std::size_t>(kTimeLanePointsMax)) single.resize(static_cast<std::size_t>(kTimeLanePointsMax));
    breath = std::move(single);
}

void sanitizePoints(std::vector<LanePoint>& points, double min, double max, double end, LaneKind art)
{
    std::vector<LanePoint> sanitized;
    sanitized.reserve(points.size());
    for (LanePoint p : points)
    {
        if (!std::isfinite(p.position)) continue;
        if (end > 0.0)
        {
            // im Muster: von 0 bis vor das Ende, wie Noten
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
        // alle Punkte an dieser Stelle: [i, j)
        std::size_t j = i + 1;
        while (j < sanitized.size() && sanitized[j].position == sanitized[i].position) ++j;
        if (art == LaneKind::Step || sanitized[j - 1].value == sanitized[i].value)
            single.push_back(sanitized[j - 1]);  // ein Punkt: der spaetere gilt (wie beim Bend)
        else
        {
            single.push_back(sanitized[i]);  // ein Sprung: vom ersten zum letzten (SV2 a)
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
        s.art = s.art.trimmed();
        if (s.art.isEmpty()) continue;
        if (std::any_of(sanitized.begin(), sanitized.end(), [&s](const SwitchLane& g) { return g.art == s.art; }))
            continue;  // je Name bleibt der erste
        // SR2 a (S273): ein Schalter behaelt seinen Wert (die Stufen von `mute` 0 … 3, `wah` in Hundertsteln); gerundet und
        // geklemmt wird beim Lesen nach dem Kern (`schalterAmAnschlag`, `stufenImTon`, `harfenDiagrammBei`, Editor)
        sanitizePoints(s.points, kSwitchMin, kSwitchMax, steps, LaneKind::Step);  // SPT1-1 a: Schalter sind Stufen
        sanitized.push_back(std::move(s));
    }
    // nach dem Namen — so steht es auch in der Datei (ein JSON-Objekt sortiert seine Schluessel)
    std::sort(sanitized.begin(), sanitized.end(), [](const SwitchLane& a, const SwitchLane& b) { return a.art < b.art; });
    lanes.switchControl = std::move(sanitized);
    // 34m-10e (AT3-1 a): die Linien des Kerns wie die Schalter beim Namen, aber als Linie; geklemmt nach dem Kern beim Lesen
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
    // 34m-10f-2 (AZ1 a): je Stelle ein Atemzeichen (das spaetere gilt), die Dauer in ihren Grenzen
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
    // SV1 a: vor dem ersten Punkt die Vorgabe
    if (points.empty() || position < points.front().position) return defaultValue;
    // der letzte Punkt an oder vor der Stelle — an einem Sprung der zweite (SV2 a)
    std::size_t i = 0;
    while (i + 1 < points.size() && points[i + 1].position <= position) ++i;
    if (i + 1 == points.size()) return points.back().value;
    const LanePoint& a = points[i];
    const LanePoint& b = points[i + 1];  // b.stelle > stelle >= a.stelle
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
    // bis Fassung 18: je Stelle ein Punkt, der spaetere gilt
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
        // vor dem ersten Punkt gilt die Vorgabe (SV1 a) — dort braucht es keinen Punkt mit ihr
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
    // immer alle fuenf (Datei-Felder immer schreiben): eine leere Spur ist die Vorgabe
    for (const ControlLane lane : kAllControlLanes) o[controlLaneName(lane)] = pointsToJson(lanes.from(lane));
    QJsonObject switchControl;
    for (const SwitchLane& s : lanes.switchControl) switchControl[s.art] = pointsToJson(s.points);
    o[QStringLiteral("switches")] = switchControl;
    QJsonObject lines;  // 34m-10e: immer geschrieben, auch leer
    for (const LineLane& l : lanes.lines) lines[l.name] = pointsToJson(l.points);
    o[QStringLiteral("lines")] = lines;
    // 34m-10f-2: immer geschrieben, auch leer; seit Fassung 23 (34m-10f-8, EA1 a) als Tripel [Schritt, Dauer, Menge]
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
    const QJsonObject lines = o.value(QStringLiteral("lines")).toObject();  // seit Fassung 21
    for (auto it = lines.begin(); it != lines.end(); ++it)
        lanes.lines.push_back(LineLane{it.key(), pointsFromJson(it.value().toArray())});
    // seit Fassung 22; ein Paar (Fassung 22) atmet ganz, ein Tripel traegt die Menge (Fassung 23)
    for (const QJsonValue& v : o.value(QStringLiteral("breaths")).toArray())
    {
        const QJsonArray t = v.toArray();
        if (t.size() < 2) continue;
        lanes.breath.push_back(BreathMark{t[0].toDouble(0.0), t[1].toDouble(kDefaultBreathDurationS), t.size() >= 3 ? t[2].toDouble(1.0) : 1.0});
    }
    return lanes;
}

}  // namespace lumi::loop
