/**
 * @file Auswahl.cpp
 * @brief Loop: mehrere Schritte oder Noten eines Musters zugleich
 */

#include "loop/Selection.hpp"

#include <algorithm>

namespace lumi::loop
{

namespace
{

/// Der Wert des Schritts zum Aendern; nullptr = diese Stelle gibt es nicht.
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

/// Jeden Ort einmal, in der Reihenfolge des ersten Auftretens.
template <typename Place>
std::vector<Place> uniquePlaces(const std::vector<Place>& places)
{
    std::vector<Place> withoutDuplicates;
    for (const Place& place : places)
        if (std::find(withoutDuplicates.begin(), withoutDuplicates.end(), place) == withoutDuplicates.end()) withoutDuplicates.push_back(place);
    return withoutDuplicates;
}

/// Wie `Loop::richte` die Noten ordnet: nach Schritt, dann Tonhoehe.
void sortNotes(Pattern& pattern)
{
    std::stable_sort(pattern.notes.begin(), pattern.notes.end(), [](const Note& a, const Note& b) {
        return a.step != b.step ? a.step < b.step : a.height < b.height;
    });
}

}  // namespace

// --- Schritte ----------------------------------------------------------------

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
    // erst pruefen: jeder muss es geben, und jeder muss am Ziel Platz im Muster haben
    for (const StepPlace& place : sources)
        if (stepIn(pattern, place) == nullptr ||
            stepIn(pattern, {place.lane + trackOffset, place.step + stepOffset}) == nullptr)
            return false;
    // herausnehmen, dann schreiben — so stoert es nicht, wenn Quelle und Ziel sich ueberdecken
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

// --- Noten -------------------------------------------------------------------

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
    if (timeSpan) first = std::min(first, timeSpan->first);  // B3 a: der Rahmen beginnt, wo er beginnt
    for (Note& note : copy.notes)
    {
        // die Abweichung des Akkords geht mit (S-W4 a) — einmal je Schritt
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
        // je Schritt und Tonhoehe gibt es eine Note: die neue ersetzt die alte
        const NotePlace place{note.step, note.height};
        if (const int slot = findNote(pattern, place); slot >= 0)
            pattern.notes[static_cast<std::size_t>(slot)] = note;
        else
            pattern.notes.push_back(note);
        if (inserted != nullptr) inserted->push_back(place);
    }
    // die Abweichungen der Akkorde der Kopie ersetzen die an ihrem Ziel (S-W4 a)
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
    sanitizeStrokes(pattern);  // ein Akkord ohne Noten hat keine Abweichung mehr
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
    // was bleibt: ein Eintrag, an dessen Schritt eine nicht bewegte Note anschlaegt
    for (const Stroke& stroke : previous.strokes)
        if (std::any_of(previous.notes.begin(), previous.notes.end(), [&](const Note& note) {
                return note.step == stroke.step && !moved(note);
            }))
            fresh.push_back(stroke);
    pattern.strokes = std::move(fresh);
    // was mitgeht: der Eintrag des alten Schritts an den neuen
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
    // erst pruefen: keine darf ueber einen Rand geraten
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
            pattern.notes[static_cast<std::size_t>(slot)] = note;  // eine nicht markierte dort wird ersetzt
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
