/**
 * @file BowPlan.cpp
 * @brief Loop: strings, strokes, double stops and broken chords of a bowed instrument (see header)
 */

#include "loop/BowPlan.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <tuple>

namespace lumi::loop
{

namespace
{

constexpr double kSame = 1e-9;
/// The search checks at most this many ways to spread the notes of an onset over the strings (like `gripNotes`).
constexpr long kAttemptsMax = 200000;

/// Does a lane move the pitch between two positions of the pattern?
bool moves(const std::vector<LanePoint>& lane, double from, double to)
{
    if (lane.empty()) return false;
    return curveAt(lane, from, 0.0) != 0.0 || curveAt(lane, to, 0.0) != 0.0 ||
           std::any_of(lane.begin(), lane.end(), [&](const LanePoint& p) { return p.position > from && p.position < to && p.value != 0.0; });
}

/// A chain of slurred notes (or a single one) from its first note on.
struct Slurred
{
    unsigned strings = 0;  ///< bit per string that plays all of it
    double end = 0.0;      ///< steps
    int lowest = 127;
    bool shakes = false;
};

/// A string that is still played at a later onset.
struct Held
{
    int stringIndex = -1;
    double end = 0.0;
    bool bowed = false;
};

}  // namespace

BowPlan planBow(const Loop& loop, const Pattern& pattern, const InstrumentInfo& info)
{
    BowPlan plan;
    if (!info.bow || info.bow->strings.empty()) return plan;
    const std::vector<core_models::BowedStringRange>& strings = info.bow->strings;
    const int count = std::min(static_cast<int>(strings.size()), 31);
    const std::vector<Note>& notes = pattern.notes;
    const std::size_t n = notes.size();
    plan.notes.assign(n, BowNote{});
    plan.previous.assign(n, -1);
    plan.successors.assign(n, -1);
    plan.firstOnString.assign(static_cast<std::size_t>(count), -1);

    // the strings that play a note; a string set at the note applies if it is one of them
    const auto stringsOf = [&](std::size_t i) {
        unsigned mask = 0;
        for (int s = 0; s < count; ++s)
        {
            const core_models::BowedStringRange& x = strings[static_cast<std::size_t>(s)];
            if (notes[i].height >= x.openNote && notes[i].height <= x.openNote + x.highest) mask |= 1u << s;
        }
        const int set = notes[i].stringIndex;
        return set >= 0 && set < count && (mask & (1u << set)) != 0 ? 1u << set : mask;
    };

    std::vector<std::size_t> sequence(n);
    for (std::size_t i = 0; i < n; ++i) sequence[i] = i;
    std::stable_sort(sequence.begin(), sequence.end(), [&](std::size_t a, std::size_t b) { return noteStart(notes[a]) < noteStart(notes[b]); });

    // the slurs: which note comes from which one as on brass (voice, rest), then what a bow and one string allow
    {
        Pattern slurred = pattern;
        for (Note& x : slurred.notes) x.articulations &= ~(kSoft | kFall | kDoit);  // these belong to brass
        const Slurs slurs = slursWithReason(loop, slurred, info);
        std::vector<unsigned> chain(n, 0);
        for (const std::size_t i : sequence)
        {
            chain[i] = stringsOf(i);
            if (slurs.previous.size() != n) continue;
            plan.notes[i].slur = slurs.obstacle[i];
            const int p = slurs.previous[i];
            if (p < 0) continue;
            const auto before = static_cast<std::size_t>(p);
            if (bowStyleOf(notes[i]) != 0 || bowStyleOf(notes[before]) != 0)
                plan.notes[i].obstacle = BowObstacle::SlurStyle;
            else if ((chain[before] & chain[i]) == 0)
                plan.notes[i].obstacle = BowObstacle::SlurString;
            else
            {
                chain[i] &= chain[before];
                plan.previous[i] = p;
                plan.successors[before] = static_cast<int>(i);
            }
        }
    }
    const auto chainFrom = [&](std::size_t head) {
        Slurred c;
        c.strings = ~0u;
        for (int i = static_cast<int>(head); i >= 0; i = plan.successors[static_cast<std::size_t>(i)])
        {
            const auto k = static_cast<std::size_t>(i);
            c.strings &= stringsOf(k);
            c.end = std::max(c.end, noteStart(notes[k]) + noteDuration(notes[k]));
            c.lowest = std::min(c.lowest, notes[k].height);
        }
        c.shakes = moves(pattern.timeLanes.from(ControlLane::Vibrato), noteStart(notes[head]), c.end) ||
                   moves(pattern.timeLanes.from(ControlLane::Pitch), noteStart(notes[head]), c.end);
        return c;
    };

    std::vector<Held> held;
    std::vector<int> last(static_cast<std::size_t>(count), -1);  // per string the last note that started on it
    Direction direction = Direction::Up;                         // the stroke before the first one: that is a down bow
    for (std::size_t a = 0; a < n;)
    {
        // one onset: the notes that start at the same place
        const double start = noteStart(notes[sequence[a]]);
        std::size_t b = a;
        while (b < n && noteStart(notes[sequence[b]]) - start < kSame) ++b;
        // a string is taken as long as its note reaches at least one step into this onset; less is a blurred end
        std::erase_if(held, [&](const Held& h) { return h.end - start < 1.0 - kSame; });

        std::vector<std::size_t> fresh;
        for (std::size_t k = a; k < b; ++k)
        {
            const std::size_t i = sequence[k];
            BowNote& x = plan.notes[i];
            if (const int p = plan.previous[i]; p >= 0)
            {
                const BowNote& before = plan.notes[static_cast<std::size_t>(p)];
                if (!before.cut)
                {
                    x.stringIndex = before.stringIndex;
                    x.direction = before.direction;
                    continue;
                }
                plan.previous[i] = -1;
                plan.successors[static_cast<std::size_t>(p)] = -1;
                x.obstacle = BowObstacle::SlurBroken;
            }
            fresh.push_back(i);
        }
        std::vector<Slurred> chains;
        std::vector<bool> bowed;
        for (const std::size_t i : fresh)
        {
            chains.push_back(chainFrom(i));
            bowed.push_back(bowStyleOf(notes[i]) != kPizzicato);
        }

        // spread them over the free strings: as many as possible, neighbours for the bow, close together for the hand, no
        // shaking open string, and then the high strings, as the core chooses for a single note
        using Cost = std::tuple<int, int, int, int, int>;
        std::vector<int> choice(fresh.size(), -1), best(fresh.size(), -1);
        Cost least{std::numeric_limits<int>::max(), 0, 0, 0, 0};
        unsigned taken = 0, bowHeld = 0;
        for (const Held& h : held)
        {
            taken |= 1u << h.stringIndex;
            if (h.bowed) bowHeld |= 1u << h.stringIndex;
        }
        const auto gaps = [&](unsigned mask) {
            int low = count, high = -1, number = 0;
            for (int s = 0; s < count; ++s)
                if ((mask & (1u << s)) != 0) low = std::min(low, s), high = s, ++number;
            return number == 0 ? 0 : high - low + 1 - number;
        };
        long attempts = 0;
        const std::function<void(std::size_t, unsigned)> search = [&](std::size_t k, unsigned used) {
            if (attempts >= kAttemptsMax) return;
            if (k == fresh.size())
            {
                ++attempts;
                int missing = 0, open = 0, sum = 0, low = std::numeric_limits<int>::max(), high = -1;
                unsigned onBow = bowHeld;
                for (std::size_t j = 0; j < fresh.size(); ++j)
                {
                    if (choice[j] < 0)
                    {
                        ++missing;
                        continue;
                    }
                    if (bowed[j]) onBow |= 1u << choice[j];
                    sum += choice[j];
                    const int placement = notes[fresh[j]].height - strings[static_cast<std::size_t>(choice[j])].openNote;
                    if (placement > 0) low = std::min(low, placement), high = std::max(high, placement);
                    if (chains[j].shakes && chains[j].lowest == strings[static_cast<std::size_t>(choice[j])].openNote) ++open;
                }
                const Cost cost{missing, gaps(onBow), high >= 0 ? high - low : 0, open, -sum};
                if (cost < least) least = cost, best = choice;
                return;
            }
            for (int s = 0; s < count; ++s)
            {
                if ((used & (1u << s)) != 0 || (chains[k].strings & (1u << s)) == 0) continue;
                choice[k] = s;
                search(k + 1, used | (1u << s));
            }
            choice[k] = -1;
            search(k + 1, used);
        };
        search(0, taken);

        std::vector<std::size_t> onBow;  // positions in `fresh`, from the low string to the high one
        for (std::size_t j = 0; j < fresh.size(); ++j)
        {
            BowNote& x = plan.notes[fresh[j]];
            x.stringIndex = best[j];
            if (best[j] < 0) x.obstacle = stringsOf(fresh[j]) == 0 ? BowObstacle::Range : BowObstacle::NoString;
            else if (bowed[j]) onBow.push_back(j);
        }
        std::sort(onBow.begin(), onBow.end(), [&](std::size_t x, std::size_t y) { return best[x] < best[y]; });
        const std::size_t number = onBow.size();
        const auto neighbours = [&](std::size_t from, std::size_t to) {
            for (std::size_t j = from + 1; j < to; ++j)
                if (best[onBow[j]] != best[onBow[j - 1]] + 1) return false;
            return true;
        };
        unsigned mask = bowHeld;
        for (const std::size_t j : onBow) mask |= 1u << best[j];
        const int together = static_cast<int>(number) + static_cast<int>(std::count_if(held.begin(), held.end(), [](const Held& h) { return h.bowed; }));
        if (bowHeld == 0 && (number == 3 || number == 4) && neighbours(0, number - 2) && neighbours(number - 2, number))
        {
            double most = std::numeric_limits<double>::max();
            for (const std::size_t j : onBow)
            {
                const std::size_t i = fresh[j];
                most = std::min(most, noteDuration(notes[i]) / 2.0);
                if (const int s = plan.successors[i]; s >= 0) most = std::min(most, (noteStart(notes[static_cast<std::size_t>(s)]) - start) / 2.0);
            }
            for (std::size_t k = 0; k < number; ++k)
            {
                BowNote& x = plan.notes[fresh[onBow[k]]];
                (k + 2 < number ? x.cut : x.late) = true;
                x.breakMost = most;
            }
        }
        else if (number > 0 && (together > 2 || gaps(mask) > 0))
            for (const std::size_t j : onBow)
                if (BowNote& x = plan.notes[fresh[j]]; x.obstacle == BowObstacle::Nothing) x.obstacle = BowObstacle::Reach;

        // the stroke: a direction set at one of the notes, otherwise the other way than before
        int set = 0;
        bool strokes = false;
        for (std::size_t j = 0; j < fresh.size(); ++j)
            if (bowed[j])
            {
                strokes = true;
                if (set == 0) set = notes[fresh[j]].articulations & kBowDirections;
            }
        if (strokes) direction = set != 0 ? (set == kUpBow ? Direction::Up : Direction::Down) : direction == Direction::Up ? Direction::Down : Direction::Up;
        for (std::size_t j = 0; j < fresh.size(); ++j)
        {
            BowNote& x = plan.notes[fresh[j]];
            x.stroke = bowed[j];
            if (bowed[j]) x.direction = direction;
            if (best[j] < 0) continue;
            const auto s = static_cast<std::size_t>(best[j]);
            if (last[s] >= 0) plan.notes[static_cast<std::size_t>(last[s])].next = static_cast<int>(fresh[j]);
            else plan.firstOnString[s] = static_cast<int>(fresh[j]);
            last[s] = static_cast<int>(fresh[j]);
            if (!x.cut) held.push_back({best[j], chains[j].end, bowed[j]});
        }
        a = b;
    }
    // a slurred note ends where its chain ends
    for (const std::size_t i : sequence)
        if (const int p = plan.previous[i]; p >= 0) plan.notes[i].next = plan.notes[static_cast<std::size_t>(p)].next;
    return plan;
}

BowedClip bowedClip(const Loop& loop, const Pattern& pattern, int repeats, int startBar, const InstrumentInfo& info)
{
    BowedClip clip;
    if (!info.bow || info.bow->strings.empty() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return clip;
    clip.plan = planBow(loop, pattern, info);
    const bool breaks = std::any_of(clip.plan.notes.begin(), clip.plan.notes.end(), [](const BowNote& x) { return x.late; });
    const TimeInClip time = loop.timeInClip(startBar);
    const double steps = static_cast<double>(pattern.bars) * loop.stepsPerBar();
    const int rounds = breaks && !loop.tempo.empty() ? std::max(1, repeats) : 1;
    for (int r = 0; r < rounds; ++r)
    {
        Pattern played = pattern;
        played.timeLanes.from(ControlLane::Sustain).clear();  // a bowed string has no pedal
        played.timeLanes.from(ControlLane::Sostenuto).clear();
        for (std::size_t i = 0; breaks && i < played.notes.size(); ++i)
        {
            const BowNote& x = clip.plan.notes[i];
            if (!x.cut && !x.late) continue;
            Note& note = played.notes[i];
            const double delay = std::min(x.breakMost, kBowBreakMs / time.stepMsAt(r * steps + noteStart(note)));
            if (x.cut)
                note.endOffset = delay - note.length;
            else
            {
                note.startOffset += delay;
                note.endOffset -= delay;
            }
        }
        clip.rounds.push_back(std::move(played));
    }
    return clip;
}

}  // namespace lumi::loop
