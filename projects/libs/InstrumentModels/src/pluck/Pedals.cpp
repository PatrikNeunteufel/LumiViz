/**
 * @file Pedals.cpp
 * @brief InstrumentModels, family 2: the pedals of the harp (K2 F-6 a) — diagram, strings, suggestion from the notes,
 *        lane, glissando, bisbigliando (derivation in the header of `Pedals.hpp`)
 */
#include "InstrumentModels/pluck/Pedals.hpp"

#include <algorithm>

namespace lumi::core_models::pluck
{

namespace
{

/// The pitch class of the natural notes C D E F G A B.
constexpr std::array<int, 7> kNaturalNotes = {0, 2, 4, 5, 7, 9, 11};

int naturalIndex(int note)
{
    const int k = ((note % 12) + 12) % 12;
    for (int i = 0; i < 7; ++i)
        if (kNaturalNotes[static_cast<std::size_t>(i)] == k) return i;
    return -1;
}

}  // namespace

bool isNaturalNote(int note)
{
    return naturalIndex(note) >= 0;
}

int pedalOf(int naturalNote, const Pedals& p)
{
    const int i = naturalIndex(naturalNote);
    return i < 0 ? 0 : std::clamp(p[static_cast<std::size_t>(i)], -1, 1);
}

std::vector<int> harpStrings(int noteMin, int noteMax, const Pedals& p)
{
    std::vector<int> strings;
    for (int n = noteMin; n <= noteMax; ++n)
    {
        const int i = naturalIndex(n);
        if (i >= 0) strings.push_back(n + std::clamp(p[static_cast<std::size_t>(i)], -1, 1));
    }
    return strings;
}

std::vector<int> stringsFor(int note, const Pedals& p)
{
    std::vector<int> s;
    const int k = ((note % 12) + 12) % 12;
    for (int i = 0; i < 7; ++i)
        if (((kNaturalNotes[static_cast<std::size_t>(i)] + std::clamp(p[static_cast<std::size_t>(i)], -1, 1)) % 12 + 12) % 12 == k) s.push_back(i);
    return s;
}

bool playable(int note, const Pedals& p)
{
    return !stringsFor(note, p).empty();
}

int playedNaturalNote(int note, const Pedals& p, int noteMin, int noteMax)
{
    for (const int pedal : {0, 1, -1})  // PD3 a
    {
        const int naturalNote = note - pedal;
        if (naturalNote >= noteMin && naturalNote <= noteMax && isNaturalNote(naturalNote) && pedalOf(naturalNote, p) == pedal) return naturalNote;
    }
    if (isNaturalNote(note)) return note;  // KQ22 a: the string of the key
    return note <= noteMin ? note + 1 : note - 1;
}

std::vector<int> glissandoNotes(int noteMin, int noteMax, int from, int to, const Pedals& p)
{
    std::vector<int> all = harpStrings(noteMin, noteMax, p);
    std::vector<int> g;
    const int lo = std::min(from, to), hi = std::max(from, to);
    for (const int n : all)
        if (n >= lo && n <= hi) g.push_back(n);
    std::sort(g.begin(), g.end());
    if (to < from) std::reverse(g.begin(), g.end());
    return g;
}

Pedals suggestedPedals(const std::vector<int>& notes, bool* ok)
{
    // all 3^7 diagrams (order per pedal ♮, ♯, ♭): the most playable notes, then the fewest pedals other than ♮
    std::vector<int> pitchClasses;
    for (const int n : notes) pitchClasses.push_back(((n % 12) + 12) % 12);
    std::sort(pitchClasses.begin(), pitchClasses.end());
    pitchClasses.erase(std::unique(pitchClasses.begin(), pitchClasses.end()), pitchClasses.end());
    constexpr std::array<int, 3> pedalPosition = {0, 1, -1};
    Pedals best{0, 0, 0, 0, 0, 0, 0};
    int bestCount = -1, bestOff = 99;
    for (int code = 0; code < 2187; ++code)
    {
        Pedals p{};
        int c = code, out = 0;
        for (int i = 0; i < 7; ++i)
        {
            p[static_cast<std::size_t>(i)] = pedalPosition[static_cast<std::size_t>(c % 3)];
            out += p[static_cast<std::size_t>(i)] != 0;
            c /= 3;
        }
        int number = 0;
        for (const int k : pitchClasses) number += playable(k, p);
        if (number > bestCount || (number == bestCount && out < bestOff))
        {
            best = p;
            bestCount = number;
            bestOff = out;
        }
    }
    if (ok != nullptr) *ok = bestCount == static_cast<int>(pitchClasses.size());
    return best;
}

std::vector<PedalPoint> suggestedPedalLane(const std::vector<PedalNote>& notes)
{
    std::vector<const PedalNote*> sequence;
    for (const PedalNote& n : notes) sequence.push_back(&n);
    std::stable_sort(sequence.begin(), sequence.end(), [](const PedalNote* a, const PedalNote* b) { return a->fromS < b->fromS; });
    std::vector<int> all;
    for (const PedalNote* n : sequence) all.push_back(n->note);
    bool ok = false;
    std::vector<PedalPoint> lane{{0.0, suggestedPedals(all, &ok)}};
    if (ok) return lane;
    // otherwise in sequence: the diagram of the first notes as long as it carries; at a note it does not carry, the pedal
    // changes whose string has not been needed since the last switching position
    std::vector<int> since;
    lane.clear();
    for (std::size_t i = 0; i < sequence.size(); ++i)
    {
        const int note = sequence[i]->note;
        if (lane.empty())
        {
            std::vector<int> front;
            for (std::size_t k = i; k < sequence.size(); ++k)
            {
                front.push_back(sequence[k]->note);
                bool carries = false;
                (void)suggestedPedals(front, &carries);
                if (!carries)
                {
                    front.pop_back();
                    break;
                }
            }
            lane.push_back({sequence[i]->fromS, suggestedPedals(front)});
        }
        Pedals p = lane.back().pedals;
        if (!playable(note, p))
        {
            const int k = ((note % 12) + 12) % 12;
            int choice = -1, value = 0;
            for (int s = 0; s < 7 && choice < 0; ++s)
                for (const int v : {0, 1, -1})
                {
                    if ((kNaturalNotes[static_cast<std::size_t>(s)] + v + 12) % 12 != k) continue;
                    bool used = false;
                    for (const int old : since)
                        for (const int si : stringsFor(old, p))
                            if (si == s) used = true;
                    if (!used)
                    {
                        choice = s;
                        value = v;
                        break;
                    }
                }
            if (choice < 0)  // every string for this pitch class is occupied: the first one that fits
                for (int s = 0; s < 7 && choice < 0; ++s)
                    for (const int v : {0, 1, -1})
                        if ((kNaturalNotes[static_cast<std::size_t>(s)] + v + 12) % 12 == k)
                        {
                            choice = s;
                            value = v;
                            break;
                        }
            p[static_cast<std::size_t>(choice)] = value;
            lane.push_back({sequence[i]->fromS, p});
            since.clear();
        }
        since.push_back(note);
    }
    return lane;
}


}  // namespace lumi::core_models::pluck
