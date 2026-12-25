/**
 * @file StringPlan.cpp
 * @brief Loop: string choice and damping during planning (stage 23b)
 */

#include "loop/StringPlan.hpp"

#include "loop/PedalPlan.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <tuple>
#include <utility>

namespace lumi::loop
{

namespace
{

/// The search checks at most this many possibilities per stroke; after that the
/// best one so far applies. With six notes on six strings there are 720 — the
/// limit only takes effect with very many strings and notes at once.
constexpr long kAttemptsMax = 200000;

/// What a possibility costs — smaller is better, position by position: not
/// reachable, flageolets (stage 24b), distance of the frets, travel of the hand, sum
/// of the frets. Without notes with *Harmonic* the second position is always 0 — the
/// choice is the same as up to stage 23.
using Cost = std::tuple<int, int, int, int, int>;

/// What a flageolet costs (S-W7 a): a natural one its n, an artificial one
/// more than any natural one.
int flageoletCost(const Flageolet& f)
{
    return f.artificial ? kFlageoletPartialMax + 1 : f.partial;
}

bool isFlageolet(const Note& note)
{
    return (note.articulations & kHarmonic) != 0;
}

/// Is `note` playable on `stringIndex` — fretted, or with *Harmonic* as a flageolet?
bool playableOn(const StringSet& strings, int stringIndex, const Note& note)
{
    return isFlageolet(note) ? flageoletOn(strings, stringIndex, note.height).partial > 0
                               : grabbableOn(strings, stringIndex, note.height);
}

/// The grip of a playable note on `stringIndex`.
Handle gripOn(const StringSet& strings, int stringIndex, const Note& note)
{
    if (isFlageolet(note))
    {
        const Flageolet f = flageoletOn(strings, stringIndex, note.height);
        return Handle{stringIndex, f.fret, true, f.partial};
    }
    return Handle{stringIndex, fretOn(strings, stringIndex, note.height), true};
}

/// The next best string for a note that is not freely reachable anywhere: the one with
/// the shortest travel into the reachable range, the first one on a tie.
int nextBestString(const StringSet& strings, int height)
{
    int best = 0;
    int bestPath = std::numeric_limits<int>::max();
    for (int s = 0; s < strings.count(); ++s)
    {
        const int fret = fretOn(strings, s, height);
        const int limit = highestFret(strings);  // 34k-8e: the limit of the instrument
        const int path = fret < 0 ? -fret : fret > limit ? fret - limit : 0;
        if (path < bestPath)
        {
            bestPath = path;
            best = s;
        }
    }
    return best;
}

/// The previous note of a note with *Legato* or *Slide* (stage 25b, S-L1 a): the
/// last one that, before its stroke (`a`, the first slot of its stroke), was struck on a
/// string on which both are playable — with a string that is set, only on
/// that one. Among several the latest, then the nearest in pitch, then
/// the lower string (chosen by Claude). A rest in between does not separate them: the
/// string keeps ringing. −1 = none.
int previousNote(const std::vector<Note>& notes, const std::vector<Handle>& grips, const StringSet& strings,
               std::size_t i, std::size_t a)
{
    const Note& note = notes[i];
    const bool isSet = note.stringIndex >= 0 && note.stringIndex < strings.count();
    int best = -1;
    for (std::size_t j = 0; j < a; ++j)
    {
        const Handle& g = grips[j];
        if (!g.playable || g.stringIndex < 0) continue;
        if (isSet && g.stringIndex != note.stringIndex) continue;
        if (!playableOn(strings, g.stringIndex, note)) continue;
        // the last one on its string before the stroke?
        bool later = false;
        for (std::size_t k = j + 1; k < a && !later; ++k)
            later = grips[k].playable && grips[k].stringIndex == g.stringIndex;
        if (later) continue;
        if (best < 0)
        {
            best = static_cast<int>(j);
            continue;
        }
        const Note& soFar = notes[static_cast<std::size_t>(best)];
        const Note& candidate = notes[j];
        const int distanceSoFar = std::abs(soFar.height - note.height);
        const int candidateDistance = std::abs(candidate.height - note.height);
        if (std::tie(candidate.step, distanceSoFar, grips[static_cast<std::size_t>(best)].stringIndex) >
            std::tie(soFar.step, candidateDistance, g.stringIndex))
            best = static_cast<int>(j);
    }
    return best;
}

}  // namespace

std::vector<Handle> gripNotes(const Pattern& pattern, const StringSet& strings)
{
    const std::vector<Note>& notes = pattern.notes;
    std::vector<Handle> grips(notes.size());
    if (!strings.isStringInstrument()) return grips;
    const int count = strings.count();
    const bool hand = pattern.stringChoice == StringChoice::Hand;
    int previousPlacement = -1;  // the placement of the previous stroke; −1 = none yet

    for (std::size_t a = 0; a < notes.size();)
    {
        // one stroke: the notes that start on the same step (sanitized: sorted by step)
        std::size_t b = a;
        while (b < notes.size() && notes[b].step == notes[a].step) ++b;
        const int step = notes[a].step;

        // occupied: strings of notes that are still held
        std::vector<bool> occupied(static_cast<std::size_t>(count), false);
        for (std::size_t i = 0; i < a; ++i)
            if (grips[i].playable && notes[i].step + notes[i].length > step)
                occupied[static_cast<std::size_t>(grips[i].stringIndex)] = true;

        // a note with a reachable string keeps it (S-M2 a); two on the same one: the first
        std::vector<std::size_t> open;
        std::vector<bool> inStroke(static_cast<std::size_t>(count), false);
        std::vector<int> fixedFrets;
        std::vector<bool> missing(b - a, false);
        for (std::size_t i = a; i < b; ++i)
        {
            const Note& note = notes[i];
            // Stage 25b (S-L1 a): Legato or Slide — onto the string of the previous note; it is occupied by
            // that note, but that note goes on sounding in this one
            if ((note.articulations & kConnected) != 0)
            {
                const int previous = previousNote(notes, grips, strings, i, a);
                if (previous >= 0)
                {
                    const int s = grips[static_cast<std::size_t>(previous)].stringIndex;
                    if (!inStroke[static_cast<std::size_t>(s)])
                    {
                        inStroke[static_cast<std::size_t>(s)] = true;
                        grips[i] = gripOn(strings, s, note);
                        grips[i].previous = previous;
                        fixedFrets.push_back(grips[i].fret);
                        continue;
                    }
                }
                missing[i - a] = true;
            }
            if (playableOn(strings, note.stringIndex, note) && !inStroke[static_cast<std::size_t>(note.stringIndex)])
            {
                inStroke[static_cast<std::size_t>(note.stringIndex)] = true;
                grips[i] = gripOn(strings, note.stringIndex, note);
                fixedFrets.push_back(grips[i].fret);
            }
            else
                open.push_back(i);
        }

        // the remaining ones: all possibilities on free strings, the best by `Cost`
        std::vector<int> choice(open.size(), -1);
        std::vector<int> best(open.size(), -1);
        Cost bestCost{std::numeric_limits<int>::max(), 0, 0, 0, 0};
        long attempts = 0;
        const auto rate = [&]() {
            int unplayable = 0;
            int flageolets = 0;
            int low = std::numeric_limits<int>::max();
            int high = -1;
            int sum = 0;
            const auto countFret = [&](int fret) {
                sum += fret;
                if (fret > 0)
                {
                    low = std::min(low, fret);
                    high = std::max(high, fret);
                }
            };
            for (const int fret : fixedFrets) countFret(fret);
            for (std::size_t k = 0; k < open.size(); ++k)
            {
                if (choice[k] < 0)
                {
                    ++unplayable;
                    continue;
                }
                const Note& note = notes[open[k]];
                if (isFlageolet(note))
                {
                    const Flageolet f = flageoletOn(strings, choice[k], note.height);
                    flageolets += flageoletCost(f);
                    countFret(f.fret);  // a natural one does not fret
                }
                else
                    countFret(fretOn(strings, choice[k], note.height));
            }
            const int distance = high >= 0 ? high - low : 0;
            const int path = hand && previousPlacement >= 0 && high >= 0 ? std::abs(low - previousPlacement) : 0;
            return Cost{unplayable, flageolets, distance, path, sum};
        };
        const std::function<void(std::size_t)> search = [&](std::size_t k) {
            if (attempts >= kAttemptsMax) return;
            if (k == open.size())
            {
                ++attempts;
                const Cost cost = rate();
                if (cost < bestCost)
                {
                    bestCost = cost;
                    best = choice;
                }
                return;
            }
            const Note& note = notes[open[k]];
            for (int s = 0; s < count; ++s)
            {
                const auto slot = static_cast<std::size_t>(s);
                if (occupied[slot] || inStroke[slot] || !playableOn(strings, s, note)) continue;
                inStroke[slot] = true;
                choice[k] = s;
                search(k + 1);
                inStroke[slot] = false;
            }
            choice[k] = -1;  // carry on even without a string: one note too many does not block the others
            search(k + 1);
        };
        search(0);

        int placement = std::numeric_limits<int>::max();
        for (std::size_t k = 0; k < open.size(); ++k)
        {
            Handle& grip = grips[open[k]];
            const int height = notes[open[k]].height;
            if (best[k] >= 0)
                grip = gripOn(strings, best[k], notes[open[k]]);
            else
            {
                const int s = nextBestString(strings, height);
                grip = Handle{s, fretOn(strings, s, height), false};
            }
        }
        for (std::size_t i = a; i < b; ++i)
        {
            if (grips[i].playable && grips[i].fret > 0) placement = std::min(placement, grips[i].fret);
            grips[i].connectionMissing = missing[i - a];
        }
        if (placement != std::numeric_limits<int>::max()) previousPlacement = placement;  // only open strings: the hand stays
        a = b;
    }
    return grips;
}

std::vector<StrokePlan> planStrokes(const Pattern& pattern, const StringSet& strings, const std::vector<Handle>& grips,
                                    int beatsPerBar, int stepsPerBeat)
{
    const std::vector<Note>& notes = pattern.notes;
    std::vector<StrokePlan> plan(notes.size());
    if (!strings.isStringInstrument() || grips.size() != notes.size()) return plan;
    for (std::size_t a = 0; a < notes.size();)
    {
        // a chord: the notes struck on the same step (sanitized: sorted by step)
        std::size_t b = a;
        while (b < notes.size() && notes[b].step == notes[a].step) ++b;
        const int step = notes[a].step;
        const Stroke* deviation = strokeAt(pattern, step);
        const StrokeKind kind = deviation != nullptr ? deviation->kind : StrokeKind::Hand;
        const double spreadMs =
            deviation != nullptr && deviation->spreadMs >= 0.0 ? deviation->spreadMs : pattern.strum.spreadMs;
        Direction direction = Direction::Down;  // with Together too
        if (kind == StrokeKind::Up)
            direction = Direction::Up;
        else if (kind == StrokeKind::Hand)
            direction = directionAtPosition(pattern.strum,
                                        handPositionOf(pattern.strum.grid, step, beatsPerBar, stepsPerBeat));

        int first = std::numeric_limits<int>::max();
        int last = -1;
        for (std::size_t i = a; i < b; ++i)
            if (grips[i].stringIndex >= 0)
            {
                first = std::min(first, grips[i].stringIndex);
                last = std::max(last, grips[i].stringIndex);
            }
        for (std::size_t i = a; i < b; ++i)
        {
            plan[i].direction = direction;
            const int stringIndex = grips[i].stringIndex;
            if (kind == StrokeKind::Together || stringIndex < 0) continue;
            // Down: the first string on the instrument first, Up: the last one — later by Spread for each string
            // of the way up to here (S-W12 a)
            const int path = direction == Direction::Down ? stringIndex - first : last - stringIndex;
            plan[i].offsetMs = spreadMs * path;
        }
        a = b;
    }
    return plan;
}

std::vector<ClipTones> tonesInChannel(const Loop& loop, std::size_t channelIndex, const InstrumentLookup& stringsOf)
{
    std::vector<ClipTones> tones;
    if (channelIndex >= loop.channels.size()) return tones;
    const Channel& channel = loop.channels[channelIndex];
    tones.resize(channel.clips.size());
    if (!stringsOf || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return tones;

    // the same position as `plane`, in milliseconds — SPT-3 via the tempo map; without a tempo lane
    // `step * stepMs` with `stepMs = 60000 / bpm / stepsPerBeat`
    const TempoMap axis = loop.timeline();
    // Stage 15a (RS1-1 a): the swing per pattern, as in `plane`, in the length of the step at that position
    const auto swingMsAt = [&](const Pattern& m, double step) { return swingOf(loop, m) * 0.5 * axis.stepMsAt(step); };
    const int perBar = loop.stepsPerBar();
    const double passMs = loop.passMs();

    struct Fretted
    {
        StringSet strings;
        std::vector<Handle> grips;
        std::vector<StrokePlan> stroke;
        /// Stage 25c: per note its chain, if the note is the chain's head and the chain has links; otherwise −1
        std::vector<int> chain;
        std::vector<Chain> chains;
        /// S244 (34k-10): a core with a string set carries the velocity level in the tone like a hammer string (for it
        /// `plane` computes only the rest as level) — guitar, lute, oud on `pluckedString`
        bool velocityLevelInName = false;
        /// GS-5-1 (GS12 a): set the switches of the core, the switch lanes of the pattern
        std::vector<CoreSwitch> switchControl;
    };
    std::map<const Pattern*, Fretted> fretted;
    struct Occurrence
    {
        std::size_t clip;
        std::size_t round;
        std::size_t note;
        double startMs;
        const Pattern* pattern;
        int stringIndex;
        bool extra = false;   ///< the end applies to the string tone of a chain (stage 25c)
        bool letRing = false;   ///< Let ring: for a chain that of its last note
    };
    std::vector<Occurrence> occurrences;
    // per pattern and string the strokes in the pass (S-M3 a: the same channel, the same pattern)
    std::map<std::pair<const Pattern*, int>, std::vector<double>> strokes;

    for (std::size_t c = 0; c < channel.clips.size(); ++c)
    {
        const LoopClip& clip = channel.clips[c];
        // FZ8 a (S259): a clip in its version brings its tones from the whole loop — they apply, and its
        // strokes damp nothing here (it is the only one in the channel)
        if (clip.stringsInLoop)
        {
            tones[c] = *clip.stringsInLoop;
            continue;
        }
        const Pattern* pattern = loop.findPattern(clip.pattern);
        if (pattern == nullptr || pattern->kind != PatternKind::Instrument) continue;
        auto place = fretted.find(pattern);
        if (place == fretted.end())
        {
            Fretted fresh;
            const InstrumentInfo info = stringsOf(pattern->instrument);
            fresh.strings = info.strings;
            fresh.velocityLevelInName = info.velocityLevelInName;
            fresh.switchControl = info.switches;
            sanitizeStrings(fresh.strings);
            fresh.grips = gripNotes(*pattern, fresh.strings);
            fresh.stroke = planStrokes(*pattern, fresh.strings, fresh.grips, loop.beatsPerBar, loop.stepsPerBeat);
            fresh.chains = chainsInPattern(*pattern, fresh.grips);
            fresh.chain.assign(pattern->notes.size(), -1);
            for (std::size_t k = 0; k < fresh.chains.size(); ++k)
                if (!fresh.chains[k].members.empty()) fresh.chain[fresh.chains[k].header] = static_cast<int>(k);
            place = fretted.emplace(pattern, std::move(fresh)).first;
        }
        const Fretted& g = place->second;
        if (!g.strings.isStringInstrument()) continue;
        const TimeInClip time = loop.timeInClip(clip.startBar);
        const double patternSteps = static_cast<double>(pattern->bars) * perBar;

        const auto rounds = static_cast<std::size_t>(std::max(1, clip.repeats));
        tones[c].assign(rounds, std::vector<PlannedTone>(pattern->notes.size()));
        for (std::size_t r = 0; r < rounds; ++r)
        {
            const std::int64_t stepBefore =
                static_cast<std::int64_t>(clip.startBar + static_cast<int>(r) * pattern->bars) * perBar;
            for (std::size_t i = 0; i < pattern->notes.size(); ++i)
            {
                const Note& note = pattern->notes[i];
                const Handle& grip = g.grips[i];
                PlannedTone& tone = tones[c][r][i];
                tone.instrument = pattern->instrument;
                tone.height = note.height;
                // SPT-3: the duration at the position of the note; without a tempo lane `Loop::noteMs`
                // 34m-10f-2 (AZ1 a): a breath mark shortens the note
                tone.durationMs = noteMsWithBreath(time, *pattern, patternSteps, static_cast<int>(r), note);
                tone.stringIndex = grip.stringIndex;
                // Stage 24b: direction and offset of the chord, the articulations, the flageolet
                tone.direction = g.stroke[i].direction;
                tone.offsetMs = g.stroke[i].offsetMs;
                tone.articulations = note.articulations & (kPalmMute | kTapping);
                tone.partial = grip.playable ? grip.partial : 1;
                // S244 (34k-10): the velocity level as without strings (`Loop::soundNames`, `plane`); without a core 0
                tone.velocityLevel = velocityLevelOfNote(note, g.velocityLevelInName);
                // GS-5-1 (GS12 a): the switches at the onset, passed to the core with the tone
                tone.coreTracks = switchesAtOnset(*pattern, i, g.switchControl);
                // Stage 25c (S-L1 a, S-L12 a): a link of a chain does not strike the string — it
                // plays only its layers with Own note, does not damp and is not damped
                // Stage 28b (SF6 a, SF7 a): the string has no pedal — the pedals hold only the
                // layers with Own note; those that follow the string sound along with it
                const int held = heldMs(loop, *pattern, clip.repeats, static_cast<int>(r), i, clip.startBar);
                // Stage 28c-2a: the Pitch and Vibrato lanes over every tone, from its note and
                // for as long as it is held (which layer takes them is decided by the instrument)
                const auto lanes = [&](ToneSpec& t, std::size_t fromNote) {
                    setLanes(t, loop, *pattern, clip.repeats, static_cast<int>(r), fromNote, clip.startBar);
                };
                if (grip.previous >= 0)
                {
                    tone.part = TonePart::Own;
                    tone.offsetMs = 0.0;
                    tone.durationMs = std::max(tone.durationMs, held);
                    lanes(tone, i);
                    continue;
                }
                bool extra = false;
                bool letRing = (note.articulations & kLetRing) != 0;
                if (const int k = g.chain[i]; k >= 0)
                {
                    // the head: the string (and what follows it) as one tone across the chain, the
                    // layers with Own note as usual
                    const Chain& chain = g.chains[static_cast<std::size_t>(k)];
                    ToneSpec stringIndex = tone;
                    stringIndex.part = TonePart::Following;
                    setChain(stringIndex, loop, *pattern, chain, clip.startBar, static_cast<int>(r));
                    lanes(stringIndex, i);  // across the whole chain, from the head
                    tone.extra.push_back(std::move(stringIndex));
                    tone.part = TonePart::Own;
                    extra = true;
                    letRing = (pattern->notes[chain.members.back()].articulations & kLetRing) != 0;
                    tone.durationMs = std::max(tone.durationMs, held);  // the layers with Own note
                    lanes(tone, i);
                }
                else
                {
                    if (!note.bend.empty())  // a bend alone: in the tone itself
                        setChain(tone, loop, *pattern, Chain{i, {}}, clip.startBar, static_cast<int>(r));
                    lanes(tone, i);
                    if (held > tone.durationMs)
                    {
                        // held: the string and what follows it as without a pedal, the layers with
                        // Own note as a tone of their own, for as long as the pedal holds
                        ToneSpec own = tone;
                        own.part = TonePart::Own;
                        own.durationMs = held;
                        lanes(own, i);
                        tone.part = TonePart::Following;
                        tone.extra.push_back(std::move(own));
                    }
                }
                if (!grip.playable) continue;  // an unreachable note does not damp and is not damped
                const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
                const double step = static_cast<double>(stepBefore + note.step);
                const double startMs = axis.msAt(step) + (shifted ? swingMsAt(*pattern, step) : 0.0) + tone.offsetMs;
                occurrences.push_back({c, r, i, startMs, pattern, grip.stringIndex, extra, letRing});
                strokes[{pattern, grip.stringIndex}].push_back(startMs);
            }
        }
    }
    for (auto& [key, positions] : strokes) std::sort(positions.begin(), positions.end());

    // the end: where the next note is struck on the same string — after the
    // last one the first in the next pass
    for (const Occurrence& v : occurrences)
    {
        if (passMs <= 0.0) break;
        const std::vector<double>& positions = strokes[{v.pattern, v.stringIndex}];
        const auto after = std::upper_bound(positions.begin(), positions.end(), v.startMs);
        const double next = after != positions.end() ? *after : positions.front() + passMs;
        PlannedTone& planned = tones[v.clip][v.round][v.note];
        // for a chain the end applies to the string tone (stage 25c), the other layers ring out
        ToneSpec& tone = v.extra ? planned.extra.front() : static_cast<ToneSpec&>(planned);
        tone.endMs = std::max(1, static_cast<int>(std::lround(next - v.startMs)));
        // Let ring (S-W6 a): held until the next note on the same string damps it
        if (v.letRing) tone.durationMs = std::max(tone.durationMs, tone.endMs);
    }

    // Stage 28c-2b (SK12 a): the expression over every tone, from its onset (with swing and
    // strum) to the end of the clip or its own — only now, because the end is now known
    for (std::size_t c = 0; c < tones.size(); ++c)
    {
        if (tones[c].empty()) continue;
        const LoopClip& clip = channel.clips[c];
        if (clip.stringsInLoop) continue;  // FZ8 a: already set in the whole loop with the expression
        const Pattern* pattern = loop.findPattern(clip.pattern);
        if (pattern == nullptr) continue;
        if (pattern->timeLanes.from(ControlLane::Expression).empty() && clip.expression.empty()) continue;
        for (std::size_t r = 0; r < tones[c].size(); ++r)
            for (std::size_t i = 0; i < tones[c][r].size(); ++i)
            {
                const Note& note = pattern->notes[i];
                PlannedTone& tone = tones[c][r][i];
                const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
                const double step =
                    static_cast<double>(static_cast<std::int64_t>(clip.startBar + static_cast<int>(r) * pattern->bars) * perBar +
                                        note.step);
                const double offsetMs = (shifted ? swingMsAt(*pattern, step) : 0.0) + tone.offsetMs;
                setExpression(tone, loop, *pattern, clip, static_cast<int>(r), i, offsetMs);
                for (ToneSpec& extra : tone.extra) setExpression(extra, loop, *pattern, clip, static_cast<int>(r), i, offsetMs);
            }
    }
    return tones;
}

std::vector<Chain> chainsInPattern(const Pattern& pattern, const std::vector<Handle>& grips)
{
    std::vector<Chain> chains;
    const std::size_t n = pattern.notes.size();
    if (grips.size() != n) return chains;
    // per note the chain it belongs to: the previous one always comes earlier in the pattern
    std::vector<std::size_t> slot(n, 0);
    for (std::size_t i = 0; i < n; ++i)
    {
        const int previous = grips[i].previous;
        if (previous >= 0 && static_cast<std::size_t>(previous) < i)
        {
            slot[i] = slot[static_cast<std::size_t>(previous)];
            chains[slot[i]].members.push_back(i);
        }
        else
        {
            slot[i] = chains.size();
            chains.push_back(Chain{i, {}});
        }
    }
    return chains;
}

void setChain(ToneSpec& tone, const Loop& loop, const Pattern& pattern, const Chain& chain, int startBar, int round)
{
    tone.contour.clear();
    tone.bend.clear();
    if (chain.header >= pattern.notes.size() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return;
    // the same positions as `tonesInChannel`: steps times step length, with swing — SPT-3 at the position
    // of repeat `round` in the clip from `startBar`; without a tempo lane `note.step * stepMs`
    const TimeInClip time = loop.timeInClip(startBar);
    const double before = static_cast<double>(round) * pattern.bars * loop.stepsPerBar();
    const auto startMs = [&](const Note& note) {
        const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
        const double position = before + note.step;
        return time.ms(before, position) + (shifted ? swingOf(loop, pattern) * 0.5 * time.stepMsAt(position) : 0.0);
    };
    // 34m-10f-2 (AZ1 a): with the breath marks like every note
    const double patternSteps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const auto durationMs = [&](const Note& note) { return noteMsWithBreath(time, pattern, patternSteps, round, note); };
    const Note& header = pattern.notes[chain.header];
    const double nullMs = startMs(header);

    std::vector<std::size_t> all{chain.header};
    all.insert(all.end(), chain.members.begin(), chain.members.end());
    double endMs = static_cast<double>(durationMs(header));
    for (const std::size_t g : chain.members)
    {
        const Note& note = pattern.notes[g];
        const double from = startMs(note) - nullMs;
        tone.contour.push_back(ToneChange{static_cast<int>(std::lround(from)), note.height, (note.articulations & kSlide) != 0});
        endMs = std::max(endMs, from + durationMs(note));
    }
    tone.durationMs = std::max(tone.durationMs, static_cast<int>(std::lround(endMs)));

    // the bend: per note its bend on its time; in between it holds until the next note
    // without a bend releases it with a jump (S-L2 a)
    const auto set = [&tone](int ms, int quarter) {
        if (!tone.bend.empty() && tone.bend.back() == ToneBend{ms, quarter}) return;
        tone.bend.push_back(ToneBend{ms, quarter});
    };
    for (const std::size_t i : all)
    {
        const Note& note = pattern.notes[i];
        const int from = static_cast<int>(std::lround(startMs(note) - nullMs));
        const int length = durationMs(note);
        if (!tone.bend.empty() && tone.bend.back().ms < from) set(from, tone.bend.back().quarter);
        if (note.bend.empty())
        {
            if (!tone.bend.empty() && tone.bend.back().quarter != 0) set(from, 0);
            continue;
        }
        if (tone.bend.empty() && from > 0)
        {
            set(0, 0);
            set(from, 0);
        }
        for (const BendPoint& p : note.bend)
            set(from + static_cast<int>(std::lround(p.time * length)), static_cast<int>(std::lround(p.semitones / kBendGrid)));
    }
}

}  // namespace lumi::loop
