/**
 * @file PedalPlan.cpp
 * @brief Loop: how long sustain and sostenuto hold a note (stage 28b)
 */

#include "loop/PedalPlan.hpp"

#include "loop/BowPlan.hpp"  // 36-8e
#include "loop/Articulation.hpp"  // kHarmonic (GS-5-4), kLetRing (GS-5-5)

#include "InstrumentCore/Strike.hpp"  // velocityLevel (stage 31b, in the library since S175)
#include "InstrumentModels/pluck/Pedals.hpp"  // playedNaturalNote, pedalOf (GS-5-5: the same rule as the core)

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

namespace lumi::loop
{

namespace
{

/// A change of a pedal in the clip: from `position` on (steps from the start of the clip) the value.
struct Change
{
    double position = 0.0;
    double value = 0.0;
};

bool pressed(double value)
{
    return value >= kPedalThreshold;
}

/// The changes of a pedal lane over the whole clip: per pass at the start the value there (up before the first point,
/// SK5 a, SV1 a), then its points; released at the end of the clip. The lane is a line (SV2 a): where a ramp crosses
/// the threshold there is a change (SK6 a; the half pedal of the hammer string: `stepsInClip`); two points at one
/// position are a jump.
std::vector<Change> changesInClip(const std::vector<LanePoint>& lane, double steps, int repeats)
{
    std::vector<Change> changes;
    if (lane.empty()) return changes;
    for (int r = 0; r < repeats; ++r)
    {
        const double before = r * steps;
        changes.push_back({before, curveAt(lane, 0.0, 0.0)});
        for (std::size_t i = 0; i < lane.size(); ++i)
        {
            const LanePoint& p = lane[i];
            if (p.position <= 0.0) continue;  // contained in the value at the start
            // a ramp from the previous point (not to the first point from the default, not across a jump)
            if (i > 0 && lane[i - 1].position < p.position)
            {
                const LanePoint& a = lane[i - 1];
                if (pressed(a.value) != pressed(p.value))
                {
                    const double x = a.position + (kPedalThreshold - a.value) / (p.value - a.value) * (p.position - a.position);
                    changes.push_back({before + x, pressed(p.value) ? 1.0 : 0.0});
                }
            }
            changes.push_back({before + p.position, p.value});
        }
    }
    changes.push_back({repeats * steps, 0.0});
    return changes;
}

/// A change of the damper step in the clip (S306): from `position` on `velocityLevel` applies.
struct StepChange
{
    double position = 0.0;
    int velocityLevel = 0;
};

int stepOf(double value)
{
    return static_cast<int>(std::lround(std::clamp(value, 0.0, 1.0) * core_models::kDamperSteps));
}

/// The steps of a sustain lane over the whole clip, read like `changesInClip`: only the positions where the step
/// changes (the first at 0); a ramp changes where it crosses half a step; 0 at the end of the clip.
std::vector<StepChange> stepsInClip(const std::vector<LanePoint>& lane, double steps, int repeats)
{
    std::vector<StepChange> changes;
    if (lane.empty()) return changes;
    const auto set = [&](double position, int velocityLevel) {
        while (!changes.empty() && changes.back().position >= position) changes.pop_back();  // at one position the last one applies
        if (changes.empty() || changes.back().velocityLevel != velocityLevel) changes.push_back({position, velocityLevel});
    };
    for (int r = 0; r < repeats; ++r)
    {
        const double before = r * steps;
        set(before, stepOf(curveAt(lane, 0.0, 0.0)));
        for (std::size_t i = 0; i < lane.size(); ++i)
        {
            const LanePoint& p = lane[i];
            if (p.position <= 0.0) continue;  // contained in the value at the start
            if (i > 0 && lane[i - 1].position < p.position)
            {
                const LanePoint& a = lane[i - 1];
                const int from = stepOf(a.value), to = stepOf(p.value);
                const int direction = to > from ? 1 : -1;
                for (int s = from; s != to; s += direction)
                {
                    const double limit = (s + 0.5 * direction) / core_models::kDamperSteps;
                    const double x = a.position + (limit - a.value) / (p.value - a.value) * (p.position - a.position);
                    if (x > 0.0) set(before + x, s + direction);
                }
            }
            set(before + p.position, stepOf(p.value));
        }
    }
    set(repeats * steps, 0);
    return changes;
}

/// The value at `position`: that of the last change before it (or at it); up before the first one.
double valueAt(const std::vector<Change>& changes, double position)
{
    double value = 0.0;
    for (const Change& w : changes)
    {
        if (w.position > position) break;
        value = w.value;
    }
    return value;
}

/// The first change after `position` at which the pedal is up (at the latest the end of the clip).
double releasedAfter(const std::vector<Change>& changes, double position)
{
    for (const Change& w : changes)
        if (w.position > position && !pressed(w.value)) return w.position;
    return changes.empty() ? position : changes.back().position;
}

}  // namespace

bool hasPedal(const Pattern& pattern)
{
    return !pattern.timeLanes.from(ControlLane::Sustain).empty() || !pattern.timeLanes.from(ControlLane::Sostenuto).empty();
}

namespace
{

/// `heldUntil`, on request without sustain (S306: the release of the key when the damper follows the pedal continuously).
double held(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note, bool withSustain)
{
    if (note >= pattern.notes.size()) return 0.0;
    const Note& n = pattern.notes[note];
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const int times = std::max(1, repeats);
    // 31d-9 (N1 a): start and duration with offset; without it as up to version 13
    const double stroke = round * steps + noteStart(n);
    const double end = stroke + noteDuration(n);
    if (!hasPedal(pattern)) return end;
    double to = end;

    // sustain: if the end lies within a pressed pedal, it holds until the pedal is released
    const std::vector<Change> sustain =
        withSustain ? changesInClip(pattern.timeLanes.from(ControlLane::Sustain), steps, times) : std::vector<Change>{};
    if (pressed(valueAt(sustain, end))) to = std::max(to, releasedAfter(sustain, end));

    // sostenuto: pressed while the note sounds (also at the moment of its onset)
    const std::vector<Change> sostenuto = changesInClip(pattern.timeLanes.from(ControlLane::Sostenuto), steps, times);
    double previous = 0.0;
    for (const Change& w : sostenuto)
    {
        const bool pressedAt = pressed(w.value) && !pressed(previous);
        previous = w.value;
        if (w.position >= end) break;
        if (pressedAt && w.position >= stroke) to = std::max(to, releasedAfter(sostenuto, w.position));
    }
    // if the pedal was already down before the onset, it does not catch the note (only what sounded when it was pressed)

    // the same tone is struck again in the clip: the held one ends there
    for (int r = 0; r < times; ++r)
        for (const Note& other : pattern.notes)
        {
            if (other.height != n.height) continue;
            const double fresh = r * steps + noteStart(other);
            if (fresh > stroke && fresh < to) to = std::max(end, fresh);
        }
    return std::min(to, times * steps);
}

}  // namespace

double heldUntil(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note)
{
    return held(loop, pattern, repeats, round, note, true);
}

std::vector<SustainStretch> sustainSteps(const Loop& loop, const Pattern& pattern, int repeats)
{
    std::vector<SustainStretch> stretches;
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const std::vector<StepChange> changes = stepsInClip(pattern.timeLanes.from(ControlLane::Sustain), steps, std::max(1, repeats));
    for (std::size_t i = 0; i + 1 < changes.size(); ++i)
        if (changes[i].velocityLevel > 0) stretches.push_back({changes[i].position, changes[i + 1].position, changes[i].velocityLevel});
    return stretches;
}

std::vector<SwitchPoint> damperContour(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                           const DamperInfo& damper, int startBar)
{
    if (note >= pattern.notes.size() || !damper.law || !*damper.law || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return {};
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const int times = std::max(1, repeats);
    const std::vector<StepChange> levelChanges = stepsInClip(pattern.timeLanes.from(ControlLane::Sustain), steps, times);
    const auto between = [](int velocityLevel) { return velocityLevel > 0 && velocityLevel < core_models::kDamperSteps; };
    if (std::none_of(levelChanges.begin(), levelChanges.end(), [&](const StepChange& w) { return between(w.velocityLevel); })) return {};

    const Note& n = pattern.notes[note];
    const TimeInClip time = loop.timeInClip(startBar);
    const double stroke = round * steps + noteStart(n);
    // the key is released: at the end of the note, or where sostenuto lets it go
    const double release = held(loop, pattern, repeats, round, note, false);
    const auto msAt = [&](double position) { return static_cast<int>(std::lround(time.ms(stroke, position))); };
    const int releaseMs = release > stroke + noteDuration(n) ? breathMs(time, pattern, steps, round, n, std::max(1, msAt(release)))
                                                     : noteMsWithBreath(time, pattern, steps, round, n);
    // at the latest there the damper rests fully again: the same tone is struck again, the clip ends, the player breathes
    double closed = times * steps;
    for (int r = 0; r < times; ++r)
        for (const Note& other : pattern.notes)
            if (other.height == n.height)
                if (const double fresh = r * steps + noteStart(other); fresh > stroke) closed = std::min(closed, fresh);
    const int closedMs = breathMs(time, pattern, steps, round, n, std::max(1, msAt(closed)));

    // the step at the release, then every change after it
    std::vector<std::pair<int, int>> points;  // ms, step
    const auto set = [&](int ms, int velocityLevel) {
        while (!points.empty() && points.back().first >= ms) points.pop_back();
        if (points.empty() || points.back().second != velocityLevel) points.emplace_back(ms, velocityLevel);
    };
    int atRelease = 0;
    for (const StepChange& w : levelChanges)
        if (w.position <= release) atRelease = w.velocityLevel;
    if (closedMs <= releaseMs) atRelease = 0;
    set(releaseMs, atRelease);
    if (closedMs > releaseMs)
    {
        for (const StepChange& w : levelChanges)
            if (const int ms = msAt(w.position); w.position > release && ms < closedMs) set(std::max(ms, releaseMs), w.velocityLevel);
        set(closedMs, 0);
    }
    // only as long as the key sounds (60 dB across the steps) — nobody hears what comes after, and the name would
    // otherwise stay different per occurrence
    double rest = 1.0;
    for (std::size_t i = 0; i < points.size(); ++i)
    {
        const double soundingMs = (*damper.law)(n.height, points[i].second) * 1000.0;
        if (soundingMs <= 0.0) return {};  // no damper on this key
        if (i + 1 == points.size()) break;
        const double length = points[i + 1].first - points[i].first;
        if (length >= rest * soundingMs)
        {
            points.resize(i + 1);
            break;
        }
        rest -= length / soundingMs;
    }
    if (std::none_of(points.begin(), points.end(), [&](const std::pair<int, int>& p) { return between(p.second); })) return {};
    std::vector<SwitchPoint> contour;
    for (const auto& [ms, velocityLevel] : points) contour.push_back({ms, static_cast<double>(velocityLevel) / core_models::kDamperSteps});
    return contour;
}

std::vector<std::pair<double, double>> sustainPressed(const Loop& loop, const Pattern& pattern, int repeats)
{
    std::vector<std::pair<double, double>> stretches;
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const std::vector<Change> sustain = changesInClip(pattern.timeLanes.from(ControlLane::Sustain), steps, std::max(1, repeats));
    std::optional<double> pressedAt;
    for (const Change& w : sustain)
    {
        if (pressed(w.value) && !pressedAt)
            pressedAt = w.position;
        else if (!pressed(w.value) && pressedAt)
        {
            if (w.position > *pressedAt) stretches.emplace_back(*pressedAt, w.position);
            pressedAt.reset();
        }
    }
    return stretches;
}

int noteMsAt(const TimeInClip& time, const Note& note, double stroke)
{
    // without a tempo lane exactly `Loop::noteMs`: lround(noteDuration · 60000 / bpm / stepsPerBeat), at least 1
    return std::max(1, static_cast<int>(std::lround(time.durationMs(stroke, noteDuration(note)))));
}

int breathMs(const TimeInClip& time, const Pattern& pattern, double steps, int round, const Note& note, int durationMs)
{
    if (pattern.timeLanes.breath.empty() || steps <= 0.0) return durationMs;
    const double stroke = round * steps + noteStart(note);
    double end = durationMs;
    // a mark at the start of the pattern lies at the end of the previous repeat: the next one counts too
    for (int r = round; r <= round + 1; ++r)
        for (const BreathMark& a : pattern.timeLanes.breath)
        {
            const double position = r * steps + a.position;
            if (position <= stroke) continue;
            const double beforeBreath = time.ms(stroke, position) - a.duration * 1000.0;
            if (end > beforeBreath) end = std::min(end, std::max(static_cast<double>(kBreathNoteMinMs), beforeBreath));
        }
    return std::max(1, static_cast<int>(std::lround(end)));
}

int noteMsWithBreath(const TimeInClip& time, const Pattern& pattern, double steps, int round, const Note& note)
{
    return breathMs(time, pattern, steps, round, note, noteMsAt(time, note, round * steps + noteStart(note)));
}

int heldMs(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note, int startBar)
{
    if (note >= pattern.notes.size()) return 1;
    const Note& n = pattern.notes[note];
    const TimeInClip time = loop.timeInClip(startBar);
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const double stroke = round * steps + noteStart(n);
    // 34m-10f-2: a breath mark shortens the note, held or not
    const int withoutPedal = noteMsWithBreath(time, pattern, steps, round, n);
    if (!hasPedal(pattern) || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return withoutPedal;
    const double to = heldUntil(loop, pattern, repeats, round, note);
    if (to <= stroke + noteDuration(n)) return withoutPedal;  // not held: as without a pedal
    return breathMs(time, pattern, steps, round, n, std::max(withoutPedal, static_cast<int>(std::lround(time.ms(stroke, to)))));
}

bool playsPerOccurrence(const Pattern& pattern)
{
    return hasPedal(pattern) || !pattern.timeLanes.breath.empty() || !pattern.timeLanes.from(ControlLane::Pitch).empty() ||
           !pattern.timeLanes.from(ControlLane::Vibrato).empty() ||
           std::any_of(pattern.timeLanes.switchControl.begin(), pattern.timeLanes.switchControl.end(),
                       [](const SwitchLane& s) { return !s.points.empty(); }) ||
           std::any_of(pattern.timeLanes.lines.begin(), pattern.timeLanes.lines.end(),
                       [](const LineLane& l) { return !l.points.empty(); });  // 34m-10e
}

std::vector<CoreLaneValue> switchesAtOnset(const Pattern& pattern, std::size_t note, const std::vector<CoreSwitch>& switchControl)
{
    std::vector<CoreLaneValue> values;
    if (note >= pattern.notes.size() || switchControl.empty()) return values;
    const double position = noteStart(pattern.notes[note]);
    for (const SwitchLane& lane : pattern.timeLanes.switchControl)
    {
        if (lane.points.empty()) continue;
        const auto k = std::find_if(switchControl.begin(), switchControl.end(), [&](const CoreSwitch& s) { return s.name == lane.kind; });
        if (k == switchControl.end()) continue;
        // before the first point the default of the instrument (the points are ordered by position, `sanitizePoints`)
        const double first =
            std::min_element(lane.points.begin(), lane.points.end(), [](const LanePoint& a, const LanePoint& b) { return a.position < b.position; })
                ->position;
        if (position < first) continue;
        double w = std::clamp(levelAt(lane.points, position), k->from, k->to);
        if (k->integer) w = std::round(w);
        values.push_back({lane.kind, w});
    }
    return sanitizeCoreLanes(std::move(values));
}

bool hasManuals(const std::vector<CoreSwitch>& switchControl)
{
    return std::any_of(switchControl.begin(), switchControl.end(), [](const CoreSwitch& s) { return s.name == QLatin1String("coupler"); });
}

bool registerIsPlaying(const Pattern& pattern, std::size_t note, const std::vector<CoreSwitch>& switchControl)
{
    if (note >= pattern.notes.size() || !hasManuals(switchControl)) return true;
    const std::vector<CoreLaneValue> values = switchesAtOnset(pattern, note, switchControl);
    const auto on = [&](const char* name) {
        if (const auto w = std::find_if(values.begin(), values.end(), [&](const CoreLaneValue& x) { return x.name == QLatin1String(name); });
            w != values.end())
            return w->value >= 0.5;
        const auto k = std::find_if(switchControl.begin(), switchControl.end(), [&](const CoreSwitch& x) { return x.name == QLatin1String(name); });
        return k != switchControl.end() && k->defaultValue >= 0.5;
    };
    if ((pattern.notes[note].articulations & kUpperManual) != 0) return on("eightFront");
    return on("eightBack") || on("fourFoot") || (on("coupler") && on("eightFront"));
}

namespace
{

/// A curve of the lane over the tone: from `stroke` to `to` (steps from the start of the clip), in cents (`perValue` cents
/// per value of the lane); before the first point of a pass the `defaultValue` of the lane (SV1 a).
std::vector<TonePoint> curveInTone(const std::vector<LanePoint>& lane, double defaultValue, double steps, int times, double stroke,
                                 double to, const TimeInClip& time, double perValue)
{
    std::vector<TonePoint> points;
    if (lane.empty()) return points;
    const double clipEnd = times * steps;
    // the value at `x`: in its repeat (`ab` = the pass whose start applies), beyond the clip the value there
    const auto value = [&](double x, int pass) {
        const double inPass = std::min(x, clipEnd) - pass * steps;
        return curveAt(lane, inPass, defaultValue);
    };
    const auto set = [&](double x, double w) {
        // SPT-3: the time from the onset at this position; without a tempo lane `(x - stroke) * stepMs`
        const TonePoint p{static_cast<int>(std::lround(time.ms(stroke, x))), static_cast<int>(std::lround(w * perValue))};
        if (!points.empty() && points.back() == p) return;
        points.push_back(p);
    };
    const auto passOf = [&](double x) { return std::clamp(static_cast<int>(std::floor(x / steps)), 0, times - 1); };
    const int first = passOf(stroke);
    set(stroke, value(stroke, first));
    for (int r = first; r < times; ++r)
    {
        const double before = r * steps;
        if (before >= to) break;
        if (r > first)
        {
            // the seam: the last value of the previous pass, then the first of this one
            set(before, value(before - 1e-9, r - 1));
            set(before, curveAt(lane, 0.0, defaultValue));
        }
        for (std::size_t i = 0; i < lane.size(); ++i)
        {
            const LanePoint& p = lane[i];
            const double x = before + p.position;
            if (x <= stroke || x >= to) continue;
            // the first point after the start: up to it the default, there a jump (SV1 a) — do not glide there
            if (i == 0 && p.position > 0.0) set(x, defaultValue);
            set(x, p.value);
        }
    }
    set(to, value(to, passOf(std::min(to, clipEnd) - 1e-9)));
    return points;
}

/// 34m-10e (AT3-1 a): a line of the core over the tone, from `stroke` to `to` (steps from the start of the clip), like
/// `curveInTone` — before the first point of a pass the default of the core, there a jump (SV1 a), at the seam the last
/// value of the previous pass and the first of this one —, but with values as numbers, clamped to the range of the core.
std::vector<SwitchPoint> lineInTone(const std::vector<LanePoint>& lane, const CoreLineSpec& k, double steps, int times,
                                      double stroke, double to, const TimeInClip& time)
{
    std::vector<SwitchPoint> points;
    if (lane.empty()) return points;
    const double clipEnd = times * steps;
    const auto sanitized = [&](double w) { return std::clamp(w, k.from, k.to); };
    const auto value = [&](double x, int pass) { return sanitized(curveAt(lane, std::min(x, clipEnd) - pass * steps, k.defaultValue)); };
    const auto set = [&](double x, double w) {
        const SwitchPoint p{static_cast<int>(std::lround(time.ms(stroke, x))), w};
        if (!points.empty() && points.back() == p) return;
        points.push_back(p);
    };
    const auto passOf = [&](double x) { return std::clamp(static_cast<int>(std::floor(x / steps)), 0, times - 1); };
    const int first = passOf(stroke);
    set(stroke, value(stroke, first));
    for (int r = first; r < times; ++r)
    {
        const double before = r * steps;
        if (before >= to) break;
        if (r > first)
        {
            set(before, value(before - 1e-9, r - 1));
            set(before, sanitized(curveAt(lane, 0.0, k.defaultValue)));
        }
        for (std::size_t i = 0; i < lane.size(); ++i)
        {
            const LanePoint& p = lane[i];
            const double x = before + p.position;
            if (x <= stroke || x >= to) continue;
            if (i == 0 && p.position > 0.0) set(x, sanitized(k.defaultValue));
            set(x, sanitized(p.value));
        }
    }
    set(to, value(to, passOf(std::min(to, clipEnd) - 1e-9)));
    return points;
}

/// 34m-8 (BW5 a): the steps of a switch lane over the tone, from `stroke` to `to` (steps from the start of the clip), in
/// every repeat before the first point the value without a lane (`CoreSwitch::defaultValue`, like `switchesAtOnset`); at a
/// change two points at the same position.
std::vector<SwitchPoint> stepsInTone(const std::vector<LanePoint>& lane, const CoreSwitch& k, double steps, int times,
                                       double stroke, double to, const TimeInClip& time)
{
    std::vector<SwitchPoint> points;
    if (lane.empty()) return points;
    const double clipEnd = times * steps;
    const auto sanitized = [&](double w) {
        w = std::clamp(w, k.from, k.to);
        return k.integer ? std::round(w) : w;
    };
    const auto value = [&](double x, int pass) {
        return sanitized(levelAt(lane, std::min(x, clipEnd) - pass * steps, k.defaultValue));
    };
    const auto set = [&](double x, double w) {
        const SwitchPoint p{static_cast<int>(std::lround(time.ms(stroke, x))), w};
        if (!points.empty() && points.back() == p) return;
        points.push_back(p);
    };
    const auto passOf = [&](double x) { return std::clamp(static_cast<int>(std::floor(x / steps)), 0, times - 1); };
    const int first = passOf(stroke);
    set(stroke, value(stroke, first));
    for (int r = first; r < times; ++r)
    {
        const double before = r * steps;
        if (before >= to) break;
        if (r > first)
        {
            set(before, value(before - 1e-9, r - 1));
            set(before, sanitized(levelAt(lane, 0.0, k.defaultValue)));
        }
        for (const LanePoint& p : lane)
        {
            const double x = before + p.position;
            if (x <= stroke || x >= to) continue;
            set(x, value(x - 1e-9, r));
            set(x, sanitized(p.value));
        }
    }
    return points;
}

}  // namespace

int velocityLevelOfNote(const Note& note, bool hammer)
{
    return hammer ? core_models::velocityLevelOf(note.loudness) : 0;
}

int partialOfNote(const Note& note, const InstrumentInfo& info)
{
    // GS-5-4 (GS13 a): *Harmonic* on the harp — the note is the sounding pitch, the core plucks the string an octave lower
    return info.harp && (note.articulations & kHarmonic) != 0 ? 2 : 1;
}

bool playsPerOccurrence(const Pattern& pattern, const InstrumentInfo& info)
{
    // GS-5-5 (GS14 a): on the harp the end of *Let ring* depends on the notes after it
    // 34m-10d-1 (SA1 a): a core with randomness sounds different per occurrence
    // 34m-10f-3 (LV1 a): with lungs every tone depends on the notes before it
    // 34m-10f-5 (ST1 a): with *Spread* every occurrence is intoned differently
    // 36-8e: a bowed note depends on the others: string, stroke, double stop
    return playsPerOccurrence(pattern) || info.bow.has_value() || info.randomPerOccurrence || (pattern.lungs.on && info.flow) ||
           (pattern.spread && info.spread) ||
           // 34m-10h-3 (BH1 a): slurred blown notes sound in one tone
           (info.slurs && std::any_of(pattern.notes.begin(), pattern.notes.end(), [](const Note& n) { return (n.articulations & kSlurred) != 0; })) ||
           (info.harp && std::any_of(pattern.notes.begin(), pattern.notes.end(), [](const Note& n) { return (n.articulations & kLetRing) != 0; })) ||
           // S304 (RG2 a): a note on the upper manual sounds different from the same one on the lower
           (hasManuals(info.switches) &&
            std::any_of(pattern.notes.begin(), pattern.notes.end(), [](const Note& n) { return (n.articulations & kUpperManual) != 0; }));
}

std::array<int, 7> harpDiagramAt(const Pattern& pattern, double position, const HarpInfo& harp)
{
    static constexpr std::array<const char*, 7> kNames = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
    std::array<int, 7> diagram = harp.table;
    for (const SwitchLane& lane : pattern.timeLanes.switchControl)
    {
        if (lane.points.empty()) continue;
        for (std::size_t i = 0; i < kNames.size(); ++i)
        {
            if (lane.kind != QLatin1String(kNames[i])) continue;
            // like `switchesAtOnset`: before the first point the table, otherwise the step, rounded to −1 … 1
            const double first =
                std::min_element(lane.points.begin(), lane.points.end(), [](const LanePoint& a, const LanePoint& b) { return a.position < b.position; })
                    ->position;
            if (position >= first) diagram[i] = static_cast<int>(std::round(std::clamp(levelAt(lane.points, position), -1.0, 1.0)));
        }
    }
    return diagram;
}

int harpStringOfNote(const Pattern& pattern, std::size_t note, const HarpInfo& harp)
{
    if (note >= pattern.notes.size()) return -1;
    const Note& n = pattern.notes[note];
    const int pluckedNote = n.height - ((n.articulations & kHarmonic) != 0 ? 12 : 0);  // GS13 a: the string an octave lower
    return core_models::pluck::playedNaturalNote(pluckedNote, harpDiagramAt(pattern, noteStart(n), harp), harp.noteMin, harp.noteMax);
}

double harpPlaysUntil(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note, const HarpInfo& harp)
{
    const std::vector<double> all = harpPlaysUntilAll(loop, pattern, repeats, harp);
    const std::size_t i = static_cast<std::size_t>(std::max(0, round)) * pattern.notes.size() + note;
    return note < pattern.notes.size() && i < all.size() ? all[i] : -1.0;
}

std::vector<double> harpPlaysUntilAll(const Loop& loop, const Pattern& pattern, int repeats, const HarpInfo& harp)
{
    // S259: in one pass — the string of each note once (up to S259 per note the string of every other one: quadratic,
    // loading the whole Faure hung on the window thread for 22 s). The same result as described there (`harpPlaysUntil`).
    const std::size_t n = pattern.notes.size();
    const int times = std::max(1, repeats);
    std::vector<double> to(static_cast<std::size_t>(times) * n, -1.0);
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    if (steps <= 0.0 || std::none_of(pattern.notes.begin(), pattern.notes.end(), [](const Note& x) { return (x.articulations & kLetRing) != 0; }))
        return to;
    const double clipLength = times * steps;

    // the string and the setting of its pedal at the start of each note; per string the starts of its notes, sorted
    std::vector<double> start(n);
    std::vector<int> naturalNote(n), pedal(n);
    std::map<int, std::vector<double>> strokes;
    for (std::size_t j = 0; j < n; ++j)
    {
        const Note& note = pattern.notes[j];
        start[j] = noteStart(note);
        const std::array<int, 7> diagram = harpDiagramAt(pattern, start[j], harp);
        naturalNote[j] = core_models::pluck::playedNaturalNote(note.height - ((note.articulations & kHarmonic) != 0 ? 12 : 0), diagram, harp.noteMin,
                                               harp.noteMax);
        pedal[j] = core_models::pluck::pedalOf(naturalNote[j], diagram);
        strokes[naturalNote[j]].push_back(start[j]);
    }
    for (auto& [s, positions] : strokes) std::sort(positions.begin(), positions.end());

    // per pedal (C … B) the positions in the pass where it changes: the start (before the first point the table
    // applies, versus the end of the previous pass) and every point of a pedal lane at which the setting becomes a
    // different one
    std::vector<double> positions = {0.0};
    for (const SwitchLane& lane : pattern.timeLanes.switchControl)
        for (const LanePoint& p : lane.points)
            if (lane.kind.startsWith(QLatin1String("pedal")) && p.position >= 0.0 && p.position < steps) positions.push_back(p.position);
    std::sort(positions.begin(), positions.end());
    positions.erase(std::unique(positions.begin(), positions.end()), positions.end());
    std::vector<std::array<int, 7>> diagrams;
    for (const double x : positions) diagrams.push_back(harpDiagramAt(pattern, x, harp));
    std::array<std::vector<double>, 7> changes;
    for (std::size_t k = 0; k < positions.size(); ++k)
    {
        const std::array<int, 7>& before = diagrams[k == 0 ? diagrams.size() - 1 : k - 1];
        for (std::size_t i = 0; i < 7; ++i)
            if (diagrams[k][i] != before[i]) changes[i].push_back(positions[k]);
    }

    // the next event strictly after `a` in a sorted list of the pass, across the seam into the next one
    const auto next = [&](const std::vector<double>& list, double a) {
        if (list.empty()) return clipLength;
        const auto after = std::upper_bound(list.begin(), list.end(), a);
        return after != list.end() ? *after - a : steps - a + list.front();
    };
    static constexpr std::array<int, 12> kPedalOfPitchClass = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6};
    for (std::size_t j = 0; j < n; ++j)
    {
        if ((pattern.notes[j].articulations & kLetRing) == 0) continue;
        double distance = std::min(clipLength, next(strokes[naturalNote[j]], start[j]));
        if (const int p = kPedalOfPitchClass[static_cast<std::size_t>(((naturalNote[j] % 12) + 12) % 12)]; p >= 0)
            distance = std::min(distance, next(changes[static_cast<std::size_t>(p)], start[j]));
        for (int r = 0; r < times; ++r) to[static_cast<std::size_t>(r) * n + j] = r * steps + start[j] + distance;
    }
    return to;
}

ToneSpec toneInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note, bool hammer,
                    int startBar)
{
    ToneSpec tone;
    if (note >= pattern.notes.size()) return tone;
    const Note& n = pattern.notes[note];
    tone.instrument = pattern.instrument;
    tone.height = n.height;
    tone.durationMs = heldMs(loop, pattern, repeats, round, note, startBar);
    tone.velocityLevel = velocityLevelOfNote(n, hammer);  // Stage 31b (HK2 a)
    setLanes(tone, loop, pattern, repeats, round, note, startBar);
    return tone;
}

std::vector<int> slursInPattern(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info)
{
    std::vector<int> previous = info.bow ? planBow(loop, pattern, info).previous : slursWithReason(loop, pattern, info).previous;
    if (std::all_of(previous.begin(), previous.end(), [](int v) { return v < 0; })) return {};
    return previous;
}

core_models::Trill trillOfNote(const Note& note, const InstrumentInfo& info)
{
    if (!info.trills || note.trill.semitones <= 0) return {};
    if (!info.soundingKeys.empty() && !std::binary_search(info.soundingKeys.begin(), info.soundingKeys.end(), note.height + note.trill.semitones)) return {};
    return note.trill;
}

Slurs slursWithReason(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info)
{
    const std::vector<Note>& notes = pattern.notes;
    const auto slurred = [](const Note& n) { return (n.articulations & kSlurred) != 0; };
    if (!info.slurs || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0 || std::none_of(notes.begin(), notes.end(), slurred)) return {};
    const auto isPlaying = [&](const Note& n) {
        return info.soundingKeys.empty() || std::binary_search(info.soundingKeys.begin(), info.soundingKeys.end(), n.height);
    };
    // ordered by start, so that an earlier note finds its successor first
    std::vector<std::size_t> sequence(notes.size());
    for (std::size_t i = 0; i < sequence.size(); ++i) sequence[i] = i;
    std::stable_sort(sequence.begin(), sequence.end(), [&](std::size_t a, std::size_t b) { return noteStart(notes[a]) < noteStart(notes[b]); });
    Slurs result;
    result.previous.assign(notes.size(), -1);
    result.obstacle.assign(notes.size(), SlurObstacle::Nothing);
    std::vector<int>& previous = result.previous;
    std::vector<bool> taken(notes.size(), false);
    for (std::size_t p = 0; p < sequence.size(); ++p)
    {
        const Note& n = notes[sequence[p]];
        if (!slurred(n)) continue;
        SlurObstacle& reason = result.obstacle[sequence[p]];
        reason = SlurObstacle::Muted;
        if (!isPlaying(n)) continue;
        const double start = noteStart(n);
        int choice = -1;
        for (std::size_t q = p; q-- > 0;)
        {
            const Note& v = notes[sequence[q]];
            if (noteStart(v) >= start || v.voice != n.voice || taken[sequence[q]]) continue;
            if (choice >= 0 && noteStart(v) < noteStart(notes[static_cast<std::size_t>(choice)])) break;
            if (choice < 0 || std::abs(v.height - n.height) < std::abs(notes[static_cast<std::size_t>(choice)].height - n.height)) choice = static_cast<int>(sequence[q]);
        }
        reason = SlurObstacle::NoPrevious;
        if (choice < 0) continue;
        const Note& v = notes[static_cast<std::size_t>(choice)];
        reason = SlurObstacle::PreviousMuted;
        if (!isPlaying(v)) continue;
        reason = SlurObstacle::EndGesture;
        if ((v.articulations & (kFall | kDoit)) != 0) continue;
        // 37-8e: the core reads a slap on the first note of a chain and staccato on the last
        reason = SlurObstacle::Slap;
        if ((n.articulations & info.blownWays & kSlap) != 0) continue;
        reason = SlurObstacle::Staccato;
        if ((v.articulations & info.blownWays & kStaccato) != 0) continue;
        reason = SlurObstacle::Pause;
        if (start - (noteStart(v) + noteDuration(v)) >= 1.0 - 1e-9) continue;  // a rest
        const bool breathes = std::any_of(pattern.timeLanes.breath.begin(), pattern.timeLanes.breath.end(),
                                       [&](const BreathMark& a) { return a.position > noteStart(v) && a.position <= start + 1e-9; });
        reason = SlurObstacle::Breath;
        if (breathes) continue;
        reason = SlurObstacle::Nothing;
        previous[sequence[p]] = choice;
        taken[static_cast<std::size_t>(choice)] = true;
    }
    return result;
}

namespace
{

/// 34m-10h-3: per note the one slurred to it, otherwise −1 (the inverse of `slursInPattern`).
std::vector<int> successorsOf(const std::vector<int>& slurs)
{
    std::vector<int> r(slurs.size(), -1);
    for (std::size_t i = 0; i < slurs.size(); ++i)
        if (slurs[i] >= 0) r[static_cast<std::size_t>(slurs[i])] = static_cast<int>(i);
    return r;
}

/// The onset of an occurrence in ms from the start of the clip, with swing and offset like `plane`.
double onsetMsIn(const Loop& loop, const Pattern& pattern, const TimeInClip& time, double steps, int round, const Note& note)
{
    const double position = round * steps + noteStart(note);
    const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
    return time.ms(0.0, position) + (shifted ? swingOf(loop, pattern) * 0.5 * time.stepMsAt(position) : 0.0);
}

}  // namespace

bool expressionInTone(const InstrumentInfo& info)
{
    return info.switchesOverTime && !info.strings.isStringInstrument();
}

bool playsExpressionInTone(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info)
{
    if (!expressionInTone(info)) return false;
    if (!pattern.timeLanes.from(ControlLane::Expression).empty()) return true;
    for (const Channel& k : loop.channels)
        for (const LoopClip& c : k.clips)
            if (c.pattern == pattern.name && !c.expression.empty()) return true;
    return false;
}

std::vector<double> harpEndsInClip(const Loop& loop, const Pattern& pattern, int repeats, const InstrumentInfo& info)
{
    if (!info.harp || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return {};
    return harpPlaysUntilAll(loop, pattern, repeats, *info.harp);
}

ToneSpec toneInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                    const InstrumentInfo& info, int startBar)
{
    return toneInClip(loop, pattern, repeats, round, note, info, harpEndsInClip(loop, pattern, repeats, info),
                     startBar);
}

namespace
{

/// 34m-10f-3: the lungs of a clip (see `lungsInClip`); `ends` per occurrence −1, 0 or ms.
std::vector<LungsState> computeLungs(const Loop& loop, const Pattern& pattern, const LoopClip& clip, const InstrumentInfo& info,
                                     std::vector<int>* ends)
{
    if (!pattern.lungs.on || !info.flow || !info.flow->law || !*info.flow->law || pattern.notes.empty() ||
        loop.bpm <= 0.0 || loop.stepsPerBeat <= 0)
        return {};
    const core_models::FlowLaw& law = *info.flow->law;
    const std::size_t n = pattern.notes.size();
    const int times = std::max(1, clip.repeats);
    const int perBar = loop.stepsPerBar();
    const double steps = static_cast<double>(pattern.bars) * perBar;
    const double clipEnd = times * steps;
    const TimeInClip time = loop.timeInClip(clip.startBar);
    const double full = std::clamp(pattern.lungs.airSupplyL, kLungsMinL, kLungsMaxL);
    const auto inPattern = [&](double position) { return position - std::floor(position / steps) * steps; };

    // the breath line of the core (AT3-2 a) with its default; without it only the expression counts
    const std::vector<LanePoint>* breathLine = nullptr;
    double breathDefault = 1.0;
    double breathTo = 1.0;  // SB1 a (S284): the range the core announces (up to 2 on brass, above 1 a push)
    if (!info.flow->breathLine.isEmpty())
    {
        for (const LineLane& l : pattern.timeLanes.lines)
            if (l.name == info.flow->breathLine && !l.points.empty()) breathLine = &l.points;
        for (const CoreLineSpec& k : info.lines)
            if (k.name == info.flow->breathLine)
            {
                breathDefault = k.defaultValue;
                breathTo = std::max(0.0, k.to);
            }
    }
    const std::vector<LanePoint>& expression = pattern.timeLanes.from(ControlLane::Expression);
    const auto factorAt = [&](double position) {
        const double e = std::clamp(curveAt(expression, inPattern(position), laneDefault(ControlLane::Expression)), 0.0, 1.0);
        const double c = clip.expression.empty() ? 1.0 : std::clamp(curveAt(clip.expression, std::min(position, clipEnd) / perBar, 1.0), 0.0, 1.0);
        const double a = breathLine == nullptr ? std::clamp(breathDefault, 0.0, breathTo)
                                              : std::clamp(curveAt(*breathLine, inPattern(position), breathDefault), 0.0, breathTo);
        return e * c * a;
    };
    // the breath marks in the clip in ms, ascending, with duration and amount (34m-10f-8)
    struct Breath
    {
        double ms, durationMs, amount;
    };
    std::vector<Breath> tensions;
    for (int r = 0; r <= times; ++r)
        for (const BreathMark& a : pattern.timeLanes.breath)
            tensions.push_back(Breath{time.ms(0.0, r * steps + a.position), a.duration * 1000.0, std::clamp(a.amount, kBreathAmountMin, 1.0)});
    std::stable_sort(tensions.begin(), tensions.end(), [](const Breath& x, const Breath& y) { return x.ms < y.ms; });

    std::vector<LungsState> states(static_cast<std::size_t>(times) * n);
    if (ends != nullptr) ends->assign(states.size(), -1);
    constexpr double kIntervalMs = 10.0;  // the flow draws on the supply in steps this fine (set by Claude)
    double airSupply = full;
    bool hasPlayed = false;
    double lastEnd = 0.0, lastOnset = 0.0;
    // 34m-10h-3: slurred notes — no breath is taken in between, and one sounds until the next takes over
    const std::vector<int> slurs = slursInPattern(loop, pattern, info);
    const std::vector<int> successors = successorsOf(slurs);
    for (int r = 0; r < times; ++r)
        for (std::size_t i = 0; i < n; ++i)
        {
            const Note& note = pattern.notes[i];
            const double position = r * steps + noteStart(note);
            const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
            const double stroke = time.ms(0.0, position) + (shifted ? swingOf(loop, pattern) * 0.5 * time.stepMsAt(position) : 0.0);
            int duration = heldMs(loop, pattern, times, r, i, clip.startBar);
            if (!successors.empty() && successors[i] >= 0)
                duration = std::max(1, static_cast<int>(std::lround(
                                        onsetMsIn(loop, pattern, time, steps, r, pattern.notes[static_cast<std::size_t>(successors[i])]) - stroke)));
            const bool slurred = !slurs.empty() && slurs[i] >= 0;
            // breathe in: at the breath marks since the previous onset by their amount (EA1 a), without a mark fully
            // after a gap
            bool fresh = !hasPlayed;
            double inhaleFrom = stroke, inhaleTo = stroke;
            if (hasPlayed && !slurred)
            {
                const auto z = std::upper_bound(tensions.begin(), tensions.end(), lastOnset,
                                                [](double ms, const Breath& x) { return ms < x.ms; });
                double amount = 0.0;
                for (auto w = z; w != tensions.end() && w->ms <= stroke; ++w)
                {
                    if (amount == 0.0) inhaleFrom = std::max(lastEnd, w->ms - w->durationMs);
                    inhaleTo = w->ms;
                    amount += w->amount;
                }
                if (amount > 0.0)
                {
                    airSupply = std::min(full, airSupply + amount * full);
                    fresh = true;
                    inhaleFrom = std::min(inhaleFrom, inhaleTo);
                }
                else if (stroke - lastEnd >= kBreathGapS * 1000.0)
                {
                    airSupply = full;
                    fresh = true;
                }
            }
            LungsState& s = states[static_cast<std::size_t>(r) * n + i];
            s.onsetMs = stroke;
            s.inhaleFromMs = inhaleFrom;
            s.inhaleToMs = inhaleTo;
            s.durationMs = duration;
            s.inhaled = fresh;
            s.previous = airSupply;
            if (airSupply <= 0.0)
            {
                if (ends != nullptr) (*ends)[static_cast<std::size_t>(r) * n + i] = 0;
                continue;  // silent: the player does not blow, the gap continues
            }
            const int velocityLevel = velocityLevelOfNote(note, true);
            double end = duration;
            // 37-8e: a subtone has its own flow; in a staccato note the air flows only until the tongue shuts the reed
            const core_models::ReedAirLaws* reed = info.flow->reed.get();
            const core_models::FlowLaw& flow = reed != nullptr && reed->subtone && (note.articulations & info.blownWays & kSubtone) != 0 ? reed->subtone : law;
            const double blowing = reed != nullptr && reed->staccatoS && (note.articulations & info.blownWays & kStaccato) != 0
                                       ? std::min<double>(duration, 1000.0 * reed->staccatoS(duration / 1000.0)) : duration;
            for (double t = 0.0; t < blowing; t += kIntervalMs)
            {
                const double dt = std::min(kIntervalMs, blowing - t);
                const double q = flow(note.height, static_cast<double>(velocityLevel), factorAt(time.stepAfter(position, t + 0.5 * dt)),
                                        pattern.lungs.scaleFactor);  // l/s; FS1-1 a: the level divided by the scale of
                                                                     // the pattern
                const double consumed = q * dt / 1000.0;
                if (consumed >= airSupply && q > 0.0)
                {
                    end = t + airSupply / q * 1000.0;
                    airSupply = 0.0;
                    break;
                }
                airSupply -= consumed;
            }
            if (end < duration && ends != nullptr) (*ends)[static_cast<std::size_t>(r) * n + i] = std::max(1, static_cast<int>(std::lround(end)));
            s.endMs = end;
            s.after = airSupply;
            hasPlayed = true;
            lastOnset = stroke;
            lastEnd = stroke + end;
        }
    return states;
}

}  // namespace

std::vector<int> lungsInClip(const Loop& loop, const Pattern& pattern, const LoopClip& clip, const InstrumentInfo& info)
{
    std::vector<int> ends;
    (void)computeLungs(loop, pattern, clip, info, &ends);
    return ends;
}

std::vector<LungsState> lungsStatesInClip(const Loop& loop, const Pattern& pattern, const LoopClip& clip, const InstrumentInfo& info)
{
    return computeLungs(loop, pattern, clip, info, nullptr);
}

BreathPrefill breathFromNotes(const Loop& loop, const QString& name, const InstrumentInfo& info)
{
    BreathPrefill out;
    const auto place = std::find_if(loop.pattern.begin(), loop.pattern.end(), [&](const Pattern& m) { return m.name == name; });
    if (place == loop.pattern.end()) return out;
    Pattern m = *place;
    out.breath = m.timeLanes.breath;
    if (!info.flow || m.notes.empty() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return out;
    m.lungs.on = true;
    const std::size_t n = m.notes.size();
    const double steps = static_cast<double>(m.bars) * loop.stepsPerBar();
    // the occurrences: every clip of the pattern; without a clip one at the start
    std::vector<LoopClip> clips;
    for (const Channel& k : loop.channels)
        for (const LoopClip& c : k.clips)
            if (c.pattern == name) clips.push_back(c);
    if (clips.empty()) clips.push_back(LoopClip(name, 0, 1));
    const auto sanitize = [&]() {
        m.timeLanes.breath = out.breath;
        sanitizeBreath(m.timeLanes.breath, steps);
        out.breath = m.timeLanes.breath;
    };
    const auto has = [&](double position) {
        return std::any_of(out.breath.begin(), out.breath.end(), [&](const BreathMark& p) { return std::abs(p.position - position) < 1e-9; });
    };

    // (1) at gaps that are at least as long as the breath in every occurrence — no tone changes
    std::vector<bool> gap(n, true);
    for (const LoopClip& c : clips)
    {
        const std::vector<LungsState> st = computeLungs(loop, m, c, info, nullptr);
        if (st.empty()) return out;
        const int times = std::max(1, c.repeats);
        const double clipEnd = loop.timeInClip(c.startBar).ms(0.0, times * steps);
        for (std::size_t k = 0; k < st.size(); ++k)
        {
            const double after = k + 1 < st.size() ? st[k + 1].onsetMs : clipEnd;
            const std::size_t next = (k + 1) % n;
            if (after - (st[k].onsetMs + st[k].durationMs) < kDefaultBreathDurationS * 1000.0) gap[next] = false;
        }
    }
    for (std::size_t i = 0; i < n; ++i)
    {
        const double position = noteStart(m.notes[i]);
        if (!gap[i] || has(position)) continue;
        out.breath.push_back({position, kDefaultBreathDurationS});
        ++out.atGaps;
    }
    sanitize();

    // (2) within phrases, as long as an occurrence runs empty (AZ3 a), by the rule AZ2 a
    std::vector<std::pair<std::size_t, std::size_t>> without;  // (clip, occurrence) that no mark can cure
    const double full = std::clamp(m.lungs.airSupplyL, kLungsMinL, kLungsMaxL);
    for (int rounds = 0; rounds < 4 * static_cast<int>(n) + 16; ++rounds)
    {
        bool isSet = false;
        for (std::size_t c = 0; c < clips.size() && !isSet; ++c)
        {
            std::vector<int> ends;
            const std::vector<LungsState> st = computeLungs(loop, m, clips[c], info, &ends);
            for (std::size_t k = 0; k < ends.size() && !isSet; ++k)
            {
                if (ends[k] < 0) continue;
                if (std::find(without.begin(), without.end(), std::make_pair(c, k)) != without.end()) continue;
                // the group since the last breath
                std::size_t g0 = k;
                while (g0 > 0 && !st[g0].inhaled) --g0;
                if (g0 == k)
                {
                    without.emplace_back(c, k);  // the note alone needs more than the full supply
                    ++out.withoutRemedy;
                    continue;
                }
                std::size_t choice = k - 1;
                double longest = -1.0;
                // 34m-10h-3: a mark breaks a slur — only if no other position works
                const std::vector<int> slurs = slursInPattern(loop, m, info);
                const auto beforeSlur = [&](std::size_t j) { return !slurs.empty() && slurs[(j + 1) % n] >= 0; };
                const auto search = [&](bool alsoSlurred) {
                    for (std::size_t j = g0; j < k; ++j)
                    {
                        if (ends[j] == 0 || (!alsoSlurred && beforeSlur(j))) continue;
                        if (full - st[j].after < 0.5 * full) continue;  // only once half has been used up
                        const double length = ends[j] > 0 ? ends[j] : st[j].durationMs;
                        if (length >= longest)
                        {
                            longest = length;
                            choice = j;
                        }
                    }
                };
                search(false);
                if (longest < 0.0 && !slurs.empty()) search(true);
                const double position = noteStart(m.notes[(choice + 1) % n]);
                if (has(position))
                {
                    without.emplace_back(c, k);  // there is already one there: another one cures nothing
                    ++out.withoutRemedy;
                    continue;
                }
                out.breath.push_back({position, kDefaultBreathDurationS});
                ++out.inPhrases;
                sanitize();
                isSet = true;
            }
        }
        if (!isSet) break;
    }
    return out;
}

namespace
{

/// 34m-10h-3: a link of a chain of blown notes — the note and its start in ms from the onset of the head.
struct ChainLink
{
    std::size_t note = 0;
    int ms = 0;
};

ToneSpec toneWithChain(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                      const InstrumentInfo& info, const std::vector<double>& harpEnds, int startBar, std::uint32_t reason,
                      const std::vector<int>* lungs, const std::vector<ChainLink>& members, int chainMs);

}  // namespace

ToneSpec toneInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                    const InstrumentInfo& info, const std::vector<double>& harpEnds, int startBar, std::uint32_t reason,
                    const std::vector<int>* lungs)
{
    return toneWithChain(loop, pattern, repeats, round, note, info, harpEnds, startBar, reason, lungs, {}, 0);
}

std::vector<ToneSpec> tonesInClip(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                                   const InstrumentInfo& info, const std::vector<double>& harpEnds, int startBar, std::uint32_t reason,
                                   const std::vector<int>& lungs, const std::vector<int>& slurs, const LoopClip* clip, const BowPlan* bow)
{
    // XB1 a (S296): the expression over every tone as long as it is held; in the release tail the last value applies
    // (like pitch and vibrato). The onset lies behind the step by the swing
    if (clip != nullptr && expressionInTone(info) && note < pattern.notes.size() && loop.bpm > 0.0 && loop.stepsPerBeat > 0)
    {
        std::vector<ToneSpec> tones =
            tonesInClip(loop, pattern, repeats, round, note, info, harpEnds, startBar, reason, lungs, slurs, nullptr, bow);
        if (pattern.timeLanes.from(ControlLane::Expression).empty() && clip->expression.empty()) return tones;
        const TimeInClip time = loop.timeInClip(startBar);
        const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
        const Note& n = pattern.notes[note];
        const double offsetMs = onsetMsIn(loop, pattern, time, steps, round, n) - time.ms(0.0, round * steps + noteStart(n));
        for (ToneSpec& tone : tones)
        {
            const int end = tone.endMs;
            tone.endMs = tone.durationMs;
            setExpression(tone, loop, pattern, *clip, round, note, offsetMs);
            tone.endMs = end;
        }
        return tones;
    }
    const auto alone = [&] { return toneInClip(loop, pattern, repeats, round, note, info, harpEnds, startBar, reason, &lungs); };
    const auto whenSounding = [](ToneSpec tone) { return tone.durationMs > 0 ? std::vector<ToneSpec>{std::move(tone)} : std::vector<ToneSpec>{}; };
    // 36-8e: what the bow plan adds to the tone that starts with the note `i`
    const auto withBow = [&](ToneSpec tone, std::size_t i) {
        if (bow == nullptr || i >= bow->notes.size()) return tone;
        const BowNote& x = bow->notes[i];
        tone.stringIndex = x.stringIndex;
        tone.direction = x.direction;
        tone.articulations |= pattern.notes[i].articulations & kBowStyles;
        const bool inNextRound = x.next < 0 && x.stringIndex >= 0 && round + 1 < repeats;
        const int next = inNextRound ? bow->firstOnString[static_cast<std::size_t>(x.stringIndex)] : x.next;
        if (next >= 0)
        {
            const TimeInClip time = loop.timeInClip(startBar);
            const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
            const auto at = [&](std::size_t j, int r) { return onsetMsIn(loop, pattern, time, steps, r, pattern.notes[j]); };
            tone.endMs = std::max(1, static_cast<int>(std::lround(at(static_cast<std::size_t>(next), inNextRound ? round + 1 : round) - at(i, round))));
        }
        return tone;
    };
    const std::vector<int>& slurred = bow != nullptr ? bow->previous : slurs;
    if (note >= slurred.size()) return whenSounding(alone());
    const std::vector<int> successors = bow != nullptr ? bow->successors : successorsOf(slurs);
    // the layers beside a bowed string play a tone of their own: the next note on the string does not end it
    if (slurred[note] < 0 && successors[note] < 0 && (bow == nullptr || !info.ownLayers)) return whenSounding(withBow(alone(), note));

    // the whole chain from the head on, with the onset of each note
    std::size_t header = note;
    while (slurred[header] >= 0) header = static_cast<std::size_t>(slurred[header]);
    const TimeInClip time = loop.timeInClip(startBar);
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const auto onsetMs = [&](std::size_t i) { return onsetMsIn(loop, pattern, time, steps, round, pattern.notes[i]); };
    const auto held = [&](std::size_t i) { return heldMs(loop, pattern, repeats, round, i, startBar); };
    // divided into tones of at most `kChainMaxS`: the part with this note
    std::size_t start = header;
    double startMs = onsetMs(header);
    std::vector<ChainLink> members;
    for (int i = successors[header]; i >= 0; i = successors[static_cast<std::size_t>(i)])
    {
        const auto g = static_cast<std::size_t>(i);
        const double ms = onsetMs(g);
        if (ms - startMs + held(g) > kChainMaxS * 1000.0)
        {
            if (note == start || std::any_of(members.begin(), members.end(), [&](const ChainLink& k) { return k.note == note; })) break;
            start = g;
            startMs = ms;
            members.clear();
            continue;
        }
        members.push_back({g, static_cast<int>(std::lround(ms - startMs))});
    }

    // the layers that do not follow the chain play every note on its own
    std::vector<ToneSpec> tones;
    if (info.ownLayers)
        if (ToneSpec own = alone(); own.durationMs > 0)
        {
            own.part = TonePart::Own;
            tones.push_back(std::move(own));
        }
    if (note != start) return tones;

    // the lungs (34m-10f-3): if the supply ends within a note, the chain ends there
    const auto lungsOf = [&](std::size_t i) {
        const std::size_t v = static_cast<std::size_t>(std::max(0, round)) * pattern.notes.size() + i;
        return v < lungs.size() ? lungs[v] : -1;
    };
    if (lungsOf(start) == 0) return tones;
    int chainMs = members.empty() ? held(start) : members.back().ms + held(members.back().note);
    if (const int l = lungsOf(start); l > 0)
    {
        members.clear();
        chainMs = l;
    }
    for (std::size_t k = 0; k < members.size(); ++k)
        if (const int l = lungsOf(members[k].note); l >= 0)
        {
            chainMs = members[k].ms + l;
            members.resize(l > 0 ? k + 1 : k);
            break;
        }
    ToneSpec tone = withBow(toneWithChain(loop, pattern, repeats, round, start, info, harpEnds, startBar, reason, &lungs, members, chainMs), start);
    if (info.ownLayers) tone.part = TonePart::Following;
    if (tone.durationMs > 0) tones.push_back(std::move(tone));
    return tones;
}

namespace
{

/// `toneInClip` for a note or the head of a chain (34m-10h-3): with links the tone lasts `chainMs`, the lanes run over
/// it, and the spread of the intonation changes per note.
ToneSpec toneWithChain(const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                      const InstrumentInfo& info, const std::vector<double>& harpEnds, int startBar, std::uint32_t reason,
                      const std::vector<int>* lungs, const std::vector<ChainLink>& members, int chainMs)
{
    // 34m-10f-3 (LV1 a): silent without air supply — the tone is dropped
    const std::size_t occurrence = static_cast<std::size_t>(std::max(0, round)) * pattern.notes.size() + note;
    const int lungsMs = lungs != nullptr && occurrence < lungs->size() ? (*lungs)[occurrence] : -1;
    if (lungsMs == 0)
    {
        ToneSpec muted;
        muted.instrument = pattern.instrument;
        muted.height = note < pattern.notes.size() ? pattern.notes[note].height : 60;
        muted.durationMs = 0;
        return muted;
    }
    ToneSpec tone = toneInClip(loop, pattern, repeats, round, note, info.velocityLevelInName, startBar);
    if (!members.empty() && chainMs > 0)
    {
        tone.durationMs = chainMs;
        setLanes(tone, loop, pattern, repeats, round, note, startBar);
        for (const ChainLink& g : members)
        {
            const Note& n = pattern.notes[g.note];
            ToneChange w{g.ms, n.height, (n.articulations & kSlide) != 0, (n.articulations & kSlurred) == kSoft};
            w.velocityLevel = velocityLevelOfNote(n, info.velocityLevelInName);
            const int ways = n.articulations & info.blownWays;
            w.growl = (ways & kGrowl) != 0;
            w.flutter = (ways & kFlutterTongue) != 0;  // 37-8e
            w.subtone = (ways & kSubtone) != 0;
            w.trill = trillOfNote(n, info);
            tone.contour.push_back(w);
        }
    }
    else if (lungsMs > 0 && lungsMs < tone.durationMs)
    {
        // the supply is empty: the player stops blowing — the lanes over the shorter duration
        tone.durationMs = lungsMs;
        setLanes(tone, loop, pattern, repeats, round, note, startBar);
    }
    tone.coreTracks = switchesAtOnset(pattern, note, info.switches);  // GS-5-1 (GS12 a)
    // 34m-10e (AT3-1 a): the lines of the core with their value at the onset (a core with sustained excitation gets
    // them over time below); without points no spec — the core uses its default
    if (note < pattern.notes.size() && !info.lines.empty())
    {
        for (const LineLane& lane : pattern.timeLanes.lines)
        {
            const auto k = std::find_if(info.lines.begin(), info.lines.end(), [&](const CoreLineSpec& l) { return l.name == lane.name; });
            if (lane.points.empty() || k == info.lines.end()) continue;
            tone.coreTracks.push_back({lane.name, std::clamp(curveAt(lane.points, noteStart(pattern.notes[note]), k->defaultValue), k->from, k->to)});
        }
        tone.coreTracks = sanitizeCoreLanes(std::move(tone.coreTracks));
    }
    // 34m-8 (BW1 a, BW2 a), 37-8e (RO24 a, RO25 a): what the core reads of a blown note; *Fall*, *Doit* and *Staccato* belong to the last one of a chain
    if (note < pattern.notes.size())
    {
        const Note& n = pattern.notes[note];
        constexpr int kAtTheEnd = kFall | kDoit | kStaccato;
        tone.articulations |= n.articulations & info.blownWays & ~(members.empty() ? 0 : +kStaccato);
        if (!members.empty()) tone.articulations |= pattern.notes[members.back().note].articulations & info.blownWays & kAtTheEnd;
        tone.trill = trillOfNote(n, info);
    }
    // S304 (RG2 a): the upper manual, only on an instrument with two
    if (note < pattern.notes.size() && hasManuals(info.switches)) tone.articulations |= pattern.notes[note].articulations & kUpperManual;
    // 34m-8 (BW5 a): a core with sustained excitation gets the switch lanes over the whole duration of the tone
    if (info.switchesOverTime && note < pattern.notes.size() && loop.bpm > 0.0 && loop.stepsPerBeat > 0)
    {
        const TimeInClip time = loop.timeInClip(startBar);
        const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
        const double stroke = round * steps + noteStart(pattern.notes[note]);
        const double to = time.stepAfter(stroke, tone.durationMs);
        for (const SwitchLane& lane : pattern.timeLanes.switchControl)
        {
            const auto k = std::find_if(info.switches.begin(), info.switches.end(), [&](const CoreSwitch& s) { return s.name == lane.kind; });
            if (lane.points.empty() || k == info.switches.end()) continue;
            SwitchContour v{lane.kind, stepsInTone(lane.points, *k, steps, std::max(1, repeats), stroke, to, time)};
            if (v.points.empty()) continue;
            std::erase_if(tone.coreTracks, [&](const CoreLaneValue& w) { return w.name == lane.kind; });
            tone.switchContour.push_back(std::move(v));
        }
        // 34m-10e (AT3-1 a): the lines of the core over the whole duration, on the same path as the switches
        for (const LineLane& lane : pattern.timeLanes.lines)
        {
            const auto k = std::find_if(info.lines.begin(), info.lines.end(), [&](const CoreLineSpec& l) { return l.name == lane.name; });
            if (lane.points.empty() || k == info.lines.end()) continue;
            SwitchContour v{lane.name, lineInTone(lane.points, *k, steps, std::max(1, repeats), stroke, to, time)};
            if (v.points.empty()) continue;
            std::erase_if(tone.coreTracks, [&](const CoreLaneValue& w) { return w.name == lane.name; });
            tone.switchContour.push_back(std::move(v));
        }
        std::sort(tone.switchContour.begin(), tone.switchContour.end(),
                  [](const SwitchContour& a, const SwitchContour& b) { return a.name < b.name; });
    }
    // 38-8 (FL38 a): what all tones share needs to know where this one starts — a tremulant that stands still does not
    if (!info.sharedLane.isEmpty() && note < pattern.notes.size() && loop.bpm > 0.0 && loop.stepsPerBeat > 0)
    {
        const auto runs = [&](const SwitchContour& v) {
            return v.name == info.sharedLane && std::any_of(v.points.begin(), v.points.end(), [](const SwitchPoint& p) { return p.value != 0.0; });
        };
        if (std::any_of(tone.switchContour.begin(), tone.switchContour.end(), runs) ||
            std::any_of(tone.coreTracks.begin(), tone.coreTracks.end(), [&](const CoreLaneValue& w) { return w.name == info.sharedLane && w.value != 0.0; }))
        {
            const double position = std::max(0, round) * static_cast<double>(pattern.bars) * loop.stepsPerBar() + noteStart(pattern.notes[note]);
            tone.startMs = std::max(0, static_cast<int>(std::lround(loop.timeInClip(startBar).ms(-static_cast<double>(startBar) * loop.stepsPerBar(), position))));
        }
    }
    // S306 (HP7-3 a): if the pedal is partly pressed while the note sounds, the tone carries the contour of the
    // damper. It is then held only until the key is released — except next to layers without a damper, which the pedal
    // keeps holding from the threshold on
    if (info.damper)
        if (std::vector<SwitchPoint> contour = damperContour(loop, pattern, repeats, round, note, *info.damper, startBar); !contour.empty())
        {
            if (!info.damper->otherLayers && tone.durationMs != contour.front().ms)
            {
                tone.durationMs = contour.front().ms;
                setLanes(tone, loop, pattern, repeats, round, note, startBar);
            }
            tone.switchContour.push_back({info.damper->lane, std::move(contour)});
        }
    // 34m-10f-5 (ST1 a, ST1-1 a): *Spread* — a fixed offset of this occurrence on the line of the core (*lip* on
    // brass), added to its points; without points the default of the line plus offset as the value at the onset
    if (pattern.spread && info.spread && info.spread->law && *info.spread->law && note < pattern.notes.size())
    {
        const QString& name = info.spread->line;
        const auto k = std::find_if(info.lines.begin(), info.lines.end(), [&](const CoreLineSpec& l) { return l.name == name; });
        const auto centOf = [&](std::size_t n) {
            return k == info.lines.end() ? 0.0 : intonationInClip((*info.spread->law)(pattern.notes[n].height), reason, round, n);
        };
        const double cent = centOf(note);
        if (!members.empty() && k != info.lines.end())
        {
            // 34m-10h-3: per note of the chain its offset, a jump at the change — on top of the line as it runs
            std::vector<SwitchPoint> baseline{{0, k->defaultValue}};
            if (const auto v = std::find_if(tone.switchContour.begin(), tone.switchContour.end(), [&](const SwitchContour& x) { return x.name == name; });
                v != tone.switchContour.end())
            {
                baseline = v->points;
                tone.switchContour.erase(v);
            }
            else if (const auto f = std::find_if(tone.coreTracks.begin(), tone.coreTracks.end(), [&](const CoreLaneValue& w) { return w.name == name; });
                     f != tone.coreTracks.end())
            {
                baseline = {{0, f->value}};
                tone.coreTracks.erase(f);
            }
            const auto at = [&](int ms) {  // linear between the points, at a jump the value after it
                const auto b = std::upper_bound(baseline.begin(), baseline.end(), ms, [](int x, const SwitchPoint& p) { return x < p.ms; });
                if (b == baseline.begin()) return baseline.front().value;
                const SwitchPoint& a = *std::prev(b);
                if (b == baseline.end() || a.ms == ms) return a.value;
                return a.value + (b->value - a.value) * (ms - a.ms) / static_cast<double>(b->ms - a.ms);
            };
            SwitchContour fresh{name, {}};
            std::size_t g = 0;
            double offset = cent;
            const auto set = [&](int ms, double value) { fresh.points.push_back({ms, std::clamp(value + offset, k->from, k->to)}); };
            const auto switchUntil = [&](int to) {  // all changes before `to`
                for (; g < members.size() && members[g].ms < to; ++g)
                {
                    set(members[g].ms, at(members[g].ms));
                    offset = centOf(members[g].note);
                    set(members[g].ms, at(members[g].ms));
                }
            };
            if (baseline.front().ms > 0) baseline.insert(baseline.begin(), {0, baseline.front().value});
            for (const SwitchPoint& p : baseline)
            {
                switchUntil(p.ms);
                set(p.ms, p.value);
            }
            switchUntil(std::numeric_limits<int>::max());
            tone.switchContour.push_back(std::move(fresh));
            std::sort(tone.switchContour.begin(), tone.switchContour.end(),
                      [](const SwitchContour& a, const SwitchContour& b) { return a.name < b.name; });
        }
        else if (cent != 0.0)
        {
            const auto cleaned = [&](double value) { return std::clamp(value + cent, k->from, k->to); };
            const auto contour = std::find_if(tone.switchContour.begin(), tone.switchContour.end(),
                                              [&](const SwitchContour& v) { return v.name == name; });
            const auto fixed = std::find_if(tone.coreTracks.begin(), tone.coreTracks.end(), [&](const CoreLaneValue& w) { return w.name == name; });
            if (contour != tone.switchContour.end())
                for (SwitchPoint& p : contour->points) p.value = cleaned(p.value);
            else if (fixed != tone.coreTracks.end())
                fixed->value = cleaned(fixed->value);
            else
            {
                tone.coreTracks.push_back({name, cleaned(k->defaultValue)});
                tone.coreTracks = sanitizeCoreLanes(std::move(tone.coreTracks));
            }
        }
    }
    if (note < pattern.notes.size()) tone.partial = partialOfNote(pattern.notes[note], info);  // GS-5-4 (GS13 a)
    // GS-5-5 (GS14 a): *Let ring* on the harp — held until the next pluck of the same string or until its pedal
    // changes, damped there (like the string plan, S-W6 a); the ends once per clip (`harpEndsInClip`)
    const std::size_t position = static_cast<std::size_t>(std::max(0, round)) * pattern.notes.size() + note;
    if (info.harp && loop.bpm > 0.0 && loop.stepsPerBeat > 0 && note < pattern.notes.size() && position < harpEnds.size())
        if (const double to = harpEnds[position]; to >= 0.0)
        {
            const TimeInClip time = loop.timeInClip(startBar);
            const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
            const double stroke = round * steps + noteStart(pattern.notes[note]);
            tone.endMs = std::max(1, static_cast<int>(std::lround(time.ms(stroke, to))));
            tone.durationMs = std::max(tone.durationMs, tone.endMs);
            setLanes(tone, loop, pattern, repeats, round, note, startBar);  // pitch and vibrato over the whole duration
        }
    // 34m-10d-1 (SA1 a): a core with randomness sounds different per occurrence — the seed from clip, repeat and note
    if (info.randomPerOccurrence) tone.seed = seedInClip(reason, round, note);
    return tone;
}

/// SplitMix64, folded to 32 bits (34m-10d-1)
std::uint32_t mix(std::uint64_t x)
{
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    x ^= x >> 31;
    return static_cast<std::uint32_t>(x ^ (x >> 32));
}

}  // namespace

std::uint32_t seedBase(int id, int startBar)
{
    return mix((static_cast<std::uint64_t>(static_cast<std::uint32_t>(id)) << 32) | static_cast<std::uint32_t>(startBar));
}

std::uint32_t seedBaseOf(const Channel& channel, const LoopClip& clip)
{
    return clip.seedInLoop.value_or(seedBase(channel.id, clip.startBar));
}

std::uint32_t seedInClip(std::uint32_t reason, int round, std::size_t note)
{
    const std::uint32_t s = mix((static_cast<std::uint64_t>(reason) << 32) ^
                                   (static_cast<std::uint64_t>(static_cast<std::uint32_t>(round)) << 20) ^ static_cast<std::uint64_t>(note));
    return s != 0 ? s : 1u;
}

double intonationInClip(double sdCent, std::uint32_t reason, int round, std::size_t note)
{
    if (!(sdCent > 0.0) || !std::isfinite(sdCent)) return 0.0;
    // a sequence of its own beside the seed of the core (fluctuation, white noise): the same place, a different salt
    const std::uint32_t s = seedInClip(reason, round, note);
    const std::uint32_t a = mix((static_cast<std::uint64_t>(s) << 32) | 0x53505244u);  // "SPRD"
    const std::uint32_t b = mix((static_cast<std::uint64_t>(a) << 32) | 0x53505244u);
    // Box–Muller: u1 in (0, 1], u2 in [0, 1)
    const double u1 = (static_cast<double>(a) + 1.0) / 4294967296.0;
    const double u2 = static_cast<double>(b) / 4294967296.0;
    const double z = std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * std::numbers::pi * u2);
    // to a tenth of a cent: the name of the tone stays short, calculation and name agree
    return std::round(sdCent * z * 10.0) / 10.0;
}

void setLanes(ToneSpec& tone, const Loop& loop, const Pattern& pattern, int repeats, int round, std::size_t note,
                 int startBar)
{
    tone.pitch.clear();
    tone.vibrato.clear();
    if (note >= pattern.notes.size() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return;
    const Note& n = pattern.notes[note];
    const TimeInClip time = loop.timeInClip(startBar);
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const int times = std::max(1, repeats);
    const double stroke = round * steps + noteStart(n);  // 31d-9 (N1 a): with offset
    const double to = time.stepAfter(stroke, tone.durationMs);
    tone.pitch = curveInTone(pattern.timeLanes.from(ControlLane::Pitch), laneDefault(ControlLane::Pitch), steps, times,
                              stroke, to, time, 100.0);
    if (std::all_of(tone.pitch.begin(), tone.pitch.end(), [](const TonePoint& p) { return p.cent == 0; }))
        tone.pitch.clear();
    // before the first point `kVibratoOfLayer` (−1 cent): the layer inserts its depth there (SV1 a)
    tone.vibrato = curveInTone(pattern.timeLanes.from(ControlLane::Vibrato), laneDefault(ControlLane::Vibrato), steps, times,
                             stroke, to, time, 1.0);
    if (std::all_of(tone.vibrato.begin(), tone.vibrato.end(), [](const TonePoint& p) { return p.cent < 0; }))
        tone.vibrato.clear();
}

void setExpression(ToneSpec& tone, const Loop& loop, const Pattern& pattern, const LoopClip& clip, int round, std::size_t note,
                   double offsetMs)
{
    tone.patternExpression.clear();
    tone.clipExpression.clear();
    if (note >= pattern.notes.size() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return;
    const TimeInClip time = loop.timeInClip(clip.startBar);
    const int perBar = loop.stepsPerBar();
    const double steps = static_cast<double>(pattern.bars) * perBar;
    const int times = std::max(1, clip.repeats);
    const double clipEnd = times * steps;
    const double stroke = time.stepAfter(round * steps + noteStart(pattern.notes[note]), offsetMs);  // 31d-9: with offset
    // up to the end of the clip, or up to the end of the tone if it has one (it does not sound beyond that)
    double to = clipEnd;
    if (tone.endMs > 0) to = std::min(to, time.stepAfter(stroke, tone.endMs));
    if (to <= stroke) to = stroke;
    const auto full = [](const std::vector<LevelPoint>& points) {
        return std::all_of(points.begin(), points.end(), [](const LevelPoint& p) { return p.thousandths == 1000; });
    };

    // the lane of the pattern, pass by pass like pitch and vibrato
    for (const TonePoint& p : curveInTone(pattern.timeLanes.from(ControlLane::Expression), laneDefault(ControlLane::Expression),
                                        steps, times, stroke, to, time, 1000.0))
        tone.patternExpression.push_back({p.ms, std::clamp(p.cent, 0, 1000)});
    if (full(tone.patternExpression)) tone.patternExpression.clear();

    // the curve of the clip (SK8 a, in bars from the start of the clip); beyond the end of the clip the value there —
    // even if the curve has points beyond it (a shortened clip)
    if (!clip.expression.empty())
    {
        const auto set = [&](double x) {
            const double w = curveAt(clip.expression, std::min(x, clipEnd) / perBar, 1.0);
            const LevelPoint p{static_cast<int>(std::lround(time.ms(stroke, x))),
                               std::clamp(static_cast<int>(std::lround(w * 1000.0)), 0, 1000)};
            if (tone.clipExpression.empty() || !(tone.clipExpression.back() == p)) tone.clipExpression.push_back(p);
        };
        set(stroke);
        for (const LanePoint& p : clip.expression)
            if (const double x = p.position * perBar; x > stroke && x < to) set(x);
        set(to);
        if (full(tone.clipExpression)) tone.clipExpression.clear();
    }
}

}  // namespace lumi::loop
