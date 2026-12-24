/**
 * @file Selection.cpp
 * @brief Loop: several steps or notes of a pattern at once
 */

#include "loop/Selection.hpp"

#include <algorithm>

namespace lumi::loop
{

namespace
{

/// The value of the step for changing it; nullptr = this position does not exist.
double* stepIn(Pattern& pattern, StepPlace place)
{
    if (place.lane < 0 || place.lane >= static_cast<int>(pattern.rows.size())) return nullptr;
    std::vector<double>& row = pattern.rows[static_cast<std::size_t>(place.lane)];
    if (place.step < 0 || place.step >= static_cast<int>(row.size())) return nullptr;
    return &row[static_cast<std::size_t>(place.step)];
}

const double* stepIn(const Pattern& pattern, StepPlace place)
{
    return stepIn(const_cast<Pattern&>(pattern), place);
}

/// Every place once, in the order of its first appearance.
template <typename Place>
std::vector<Place> uniquePlaces(const std::vector<Place>& places)
{
    std::vector<Place> withoutDuplicates;
    for (const Place& place : places)
        if (std::find(withoutDuplicates.begin(), withoutDuplicates.end(), place) == withoutDuplicates.end()) withoutDuplicates.push_back(place);
    return withoutDuplicates;
}

/// How `Loop::sanitize` orders the notes: by step, then pitch.
void sortNotes(Pattern& pattern)
{
    std::stable_sort(pattern.notes.begin(), pattern.notes.end(), [](const Note& a, const Note& b) {
        return a.step != b.step ? a.step < b.step : a.height < b.height;
    });
}

}  // namespace

// --- Steps -------------------------------------------------------------------

StepPlace startOf(const std::vector<StepPlace>& places)
{
    if (places.empty()) return {};
    StepPlace start = places.front();
    for (const StepPlace& place : places)
    {
        start.lane = std::min(start.lane, place.lane);
        start.step = std::min(start.step, place.step);
    }
    return start;
}

StepCopy copySteps(const Pattern& pattern, const std::vector<StepPlace>& places)
{
    std::vector<StepPlace> valid;
    for (const StepPlace& place : uniquePlaces(places))
        if (stepIn(pattern, place) != nullptr) valid.push_back(place);
    StepCopy copy;
    if (valid.empty()) return copy;
    const StepPlace start = startOf(valid);
    for (const StepPlace& place : valid)
    {
        copy.parts.push_back({place.lane - start.lane, place.step - start.step, *stepIn(pattern, place)});
        copy.lanes = std::max(copy.lanes, place.lane - start.lane + 1);
        copy.steps = std::max(copy.steps, place.step - start.step + 1);
    }
    return copy;
}

int insertSteps(Pattern& pattern, const StepCopy& copy, StepPlace target, bool replace,
                     std::vector<StepPlace>* inserted)
{
    int withoutRoom = 0;
    if (inserted != nullptr) inserted->clear();
    for (const StepCopy::Part& part : copy.parts)
    {
        const StepPlace place{target.lane + part.lane, target.step + part.step};
        double* value = stepIn(pattern, place);
        if (value == nullptr)
        {
            if (part.value > 0.0) ++withoutRoom;
            continue;
        }
        if (replace)
            *value = part.value;
        else if (part.value > 0.0 && *value <= 0.0)
            *value = part.value;
        if (inserted != nullptr) inserted->push_back(place);
    }
    return withoutRoom;
}

bool clearSteps(Pattern& pattern, const std::vector<StepPlace>& places)
{
    bool changed = false;
    for (const StepPlace& place : places)
        if (double* value = stepIn(pattern, place); value != nullptr && *value > 0.0)
        {
            *value = 0.0;
            changed = true;
        }
    return changed;
}

bool shiftSteps(Pattern& pattern, std::vector<StepPlace>& places, int trackOffset, int stepOffset)
{
    if (trackOffset == 0 && stepOffset == 0) return false;
    const std::vector<StepPlace> sources = uniquePlaces(places);
    if (sources.empty()) return false;
    // check first: each one must exist, and each one must have room in the pattern at the target
    for (const StepPlace& place : sources)
        if (stepIn(pattern, place) == nullptr ||
            stepIn(pattern, {place.lane + trackOffset, place.step + stepOffset}) == nullptr)
            return false;
    // take out, then write — so it does no harm if source and target overlap
    std::vector<double> values;
    values.reserve(sources.size());
    for (const StepPlace& place : sources)
    {
        double* value = stepIn(pattern, place);
        values.push_back(*value);
        *value = 0.0;
    }
    std::vector<StepPlace> targets = sources;
    for (std::size_t i = 0; i < targets.size(); ++i)
    {
        targets[i].lane += trackOffset;
        targets[i].step += stepOffset;
        *stepIn(pattern, targets[i]) = values[i];
    }
    places = std::move(targets);
    return true;
}

bool rotateSteps(Pattern& pattern, std::vector<StepPlace>& places, int stepOffset, int stepsInPattern)
{
    if (stepsInPattern <= 0) return false;
    const int offset = ((stepOffset % stepsInPattern) + stepsInPattern) % stepsInPattern;
    if (offset == 0) return false;
    const std::vector<StepPlace> sources = uniquePlaces(places);
    if (sources.empty()) return false;
    for (const StepPlace& place : sources)
        if (stepIn(pattern, place) == nullptr || place.step >= stepsInPattern) return false;
    std::vector<double> values;
    for (const StepPlace& place : sources)
    {
        double* value = stepIn(pattern, place);
        values.push_back(*value);
        *value = 0.0;
    }
    std::vector<StepPlace> targets = sources;
    for (std::size_t i = 0; i < targets.size(); ++i)
    {
        targets[i].step = (targets[i].step + offset) % stepsInPattern;
        if (double* value = stepIn(pattern, targets[i])) *value = values[i];
    }
    places = std::move(targets);
    return true;
}

// --- Notes -------------------------------------------------------------------

int findNote(const Pattern& pattern, NotePlace place)
{
    for (std::size_t i = 0; i < pattern.notes.size(); ++i)
        if (pattern.notes[i].step == place.step && pattern.notes[i].height == place.height) return static_cast<int>(i);
    return -1;
}

NoteCopy copyNotes(const Pattern& pattern, const std::vector<NotePlace>& places,
                        std::optional<std::pair<int, int>> timeSpan)
{
    NoteCopy copy;
    for (const NotePlace& place : uniquePlaces(places))
        if (const int slot = findNote(pattern, place); slot >= 0)
            copy.notes.push_back(pattern.notes[static_cast<std::size_t>(slot)]);
    if (copy.notes.empty()) return copy;
    int first = copy.notes.front().step;
    for (const Note& note : copy.notes) first = std::min(first, note.step);
    if (timeSpan) first = std::min(first, timeSpan->first);  // B3 a: the frame starts where it starts
    for (Note& note : copy.notes)
    {
        // the deviation of the chord goes along (S-W4 a) — once per step
        if (const Stroke* stroke = strokeAt(pattern, note.step);
            stroke != nullptr && std::none_of(copy.strokes.begin(), copy.strokes.end(),
                                                [&](const Stroke& a) { return a.step == note.step - first; }))
        {
            Stroke withStroke = *stroke;
            withStroke.step -= first;
            copy.strokes.push_back(withStroke);
        }
        note.step -= first;
        copy.steps = std::max(copy.steps, note.step + note.length);
    }
    std::stable_sort(copy.strokes.begin(), copy.strokes.end(),
                     [](const Stroke& a, const Stroke& b) { return a.step < b.step; });
    if (timeSpan) copy.steps = std::max(copy.steps, timeSpan->second - first);
    std::stable_sort(copy.notes.begin(), copy.notes.end(), [](const Note& a, const Note& b) {
        return a.step != b.step ? a.step < b.step : a.height < b.height;
    });
    return copy;
}

NoteRemainder insertNotes(Pattern& pattern, const NoteCopy& copy, int step, int stepsInPattern,
                        std::vector<NotePlace>* inserted)
{
    NoteRemainder rest;
    if (inserted != nullptr) inserted->clear();
    for (Note note : copy.notes)
    {
        note.step += step;
        if (note.step < 0 || note.step >= stepsInPattern)
        {
            ++rest.path;
            continue;
        }
        if (note.step + note.length > stepsInPattern)
        {
            note.length = stepsInPattern - note.step;
            ++rest.shortened;
        }
        // there is one note per step and pitch: the new one replaces the old one
        const NotePlace place{note.step, note.height};
        if (const int slot = findNote(pattern, place); slot >= 0)
            pattern.notes[static_cast<std::size_t>(slot)] = note;
        else
            pattern.notes.push_back(note);
        if (inserted != nullptr) inserted->push_back(place);
    }
    // the deviations of the chords of the copy replace those at their target (S-W4 a)
    for (Stroke stroke : copy.strokes)
    {
        stroke.step += step;
        if (stroke.step >= 0 && stroke.step < stepsInPattern) setStroke(pattern, stroke);
    }
    sortNotes(pattern);
    sanitizeStrokes(pattern);
    return rest;
}

bool deleteNotes(Pattern& pattern, const std::vector<NotePlace>& places)
{
    const auto previous = pattern.notes.size();
    pattern.notes.erase(std::remove_if(pattern.notes.begin(), pattern.notes.end(),
                                      [&places](const Note& note) {
                                          return std::find(places.begin(), places.end(), NotePlace{note.step, note.height}) !=
                                                 places.end();
                                      }),
                       pattern.notes.end());
    sanitizeStrokes(pattern);  // a chord without notes no longer has a deviation
    return pattern.notes.size() != previous;
}

void carryStrokesAlong(Pattern& pattern, const Pattern& previous, const std::vector<std::pair<NotePlace, int>>& moves)
{
    const auto moved = [&moves](const Note& note) {
        return std::any_of(moves.begin(), moves.end(), [&note](const std::pair<NotePlace, int>& path) {
            return path.first == NotePlace{note.step, note.height};
        });
    };
    std::vector<Stroke> fresh;
    // what stays: an entry at whose step a note that was not moved starts
    for (const Stroke& stroke : previous.strokes)
        if (std::any_of(previous.notes.begin(), previous.notes.end(), [&](const Note& note) {
                return note.step == stroke.step && !moved(note);
            }))
            fresh.push_back(stroke);
    pattern.strokes = std::move(fresh);
    // what goes along: the entry of the old step to the new one
    for (const auto& [place, to] : moves)
        if (const Stroke* stroke = strokeAt(previous, place.step); stroke != nullptr)
        {
            Stroke withStroke = *stroke;
            withStroke.step = to;
            pattern.strokes.erase(std::remove_if(pattern.strokes.begin(), pattern.strokes.end(),
                                                   [to](const Stroke& a) { return a.step == to; }),
                                    pattern.strokes.end());
            pattern.strokes.push_back(withStroke);
        }
    sanitizeStrokes(pattern);
}

bool shiftNotes(Pattern& pattern, std::vector<NotePlace>& places, int stepOffset, int pitchOffset,
                   int stepsInPattern)
{
    if (stepOffset == 0 && pitchOffset == 0) return false;
    const std::vector<NotePlace> sources = uniquePlaces(places);
    if (sources.empty()) return false;
    // check first: none may go beyond an edge
    std::vector<Note> moved;
    for (const NotePlace& place : sources)
    {
        const int slot = findNote(pattern, place);
        if (slot < 0) return false;
        Note note = pattern.notes[static_cast<std::size_t>(slot)];
        note.step += stepOffset;
        note.height += pitchOffset;
        if (note.step < 0 || note.step + note.length > stepsInPattern || note.height < kPitchMin ||
            note.height > kPitchMax)
            return false;
        moved.push_back(note);
    }
    const Pattern previous = pattern;
    std::vector<std::pair<NotePlace, int>> moves;
    for (std::size_t i = 0; i < sources.size(); ++i) moves.emplace_back(sources[i], moved[i].step);
    (void)deleteNotes(pattern, sources);
    std::vector<NotePlace> targets;
    for (const Note& note : moved)
    {
        const NotePlace place{note.step, note.height};
        if (const int slot = findNote(pattern, place); slot >= 0)
            pattern.notes[static_cast<std::size_t>(slot)] = note;  // an unmarked one there is replaced
        else
            pattern.notes.push_back(note);
        targets.push_back(place);
    }
    sortNotes(pattern);
    carryStrokesAlong(pattern, previous, moves);
    places = std::move(targets);
    return true;
}

bool rotateNotes(Pattern& pattern, std::vector<NotePlace>& places, int stepOffset, int stepsInPattern, int* shortened)
{
    if (shortened != nullptr) *shortened = 0;
    if (stepsInPattern <= 0) return false;
    const int offset = ((stepOffset % stepsInPattern) + stepsInPattern) % stepsInPattern;
    if (offset == 0) return false;
    const std::vector<NotePlace> sources = uniquePlaces(places);
    if (sources.empty()) return false;
    std::vector<Note> moved;
    for (const NotePlace& place : sources)
    {
        const int slot = findNote(pattern, place);
        if (slot < 0) return false;
        Note note = pattern.notes[static_cast<std::size_t>(slot)];
        note.step = (note.step + offset) % stepsInPattern;
        if (note.step + note.length > stepsInPattern)
        {
            note.length = stepsInPattern - note.step;
            if (shortened != nullptr) ++*shortened;
        }
        moved.push_back(note);
    }
    const Pattern previous = pattern;
    std::vector<std::pair<NotePlace, int>> moves;
    for (std::size_t i = 0; i < sources.size(); ++i) moves.emplace_back(sources[i], moved[i].step);
    (void)deleteNotes(pattern, sources);
    std::vector<NotePlace> targets;
    for (const Note& note : moved)
    {
        const NotePlace place{note.step, note.height};
        if (const int slot = findNote(pattern, place); slot >= 0)
            pattern.notes[static_cast<std::size_t>(slot)] = note;
        else
            pattern.notes.push_back(note);
        targets.push_back(place);
    }
    sortNotes(pattern);
    carryStrokesAlong(pattern, previous, moves);
    places = std::move(targets);
    return true;
}

}  // namespace lumi::loop
