/**
 * @file Saitenplan.cpp
 * @brief Loop: Saitenwahl und Abdaempfen beim Planen (Stufe 23b)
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

/// So viele Moeglichkeiten prueft die Suche je Anschlag hoechstens; danach gilt
/// die beste bis dahin. Bei sechs Noten auf sechs Saiten sind es 720 — die
/// Grenze greift erst bei sehr vielen Saiten und Noten zugleich.
constexpr long kAttemptsMax = 200000;

/// Was eine Moeglichkeit kostet — kleiner ist besser, Stelle fuer Stelle: nicht
/// greifbar, Flageoletts (Stufe 24b), Abstand der Buende, Weg der Hand, Summe
/// der Buende. Ohne Noten mit *Harmonic* ist die zweite Stelle immer 0 — die
/// Wahl ist dieselbe wie bis Stufe 23.
using Cost = std::tuple<int, int, int, int, int>;

/// Was ein Flageolett kostet (S-W7 a): ein natuerliches sein n, ein kuenstliches
/// mehr als jedes natuerliche.
int flageoletCost(const Flageolet& f)
{
    return f.artificial ? kFlageoletPartialMax + 1 : f.partial;
}

bool isFlageolet(const Note& note)
{
    return (note.articulations & kHarmonic) != 0;
}

/// Ist `note` auf `saite` spielbar — gegriffen, oder bei *Harmonic* als Flageolett?
bool playableOn(const StringSet& strings, int stringIndex, const Note& note)
{
    return isFlageolet(note) ? flageoletOn(strings, stringIndex, note.height).partial > 0
                               : grabbableOn(strings, stringIndex, note.height);
}

/// Der Griff einer spielbaren Note auf `saite`.
Handle gripOn(const StringSet& strings, int stringIndex, const Note& note)
{
    if (isFlageolet(note))
    {
        const Flageolet f = flageoletOn(strings, stringIndex, note.height);
        return Handle{stringIndex, f.fret, true, f.partial};
    }
    return Handle{stringIndex, fretOn(strings, stringIndex, note.height), true};
}

/// Die naechstbeste Saite einer Note, die nirgends frei greifbar ist: die mit
/// dem kleinsten Weg bis in den greifbaren Bereich, bei Gleichstand die erste.
int nextBestString(const StringSet& strings, int height)
{
    int best = 0;
    int bestPath = std::numeric_limits<int>::max();
    for (int s = 0; s < strings.count(); ++s)
    {
        const int fret = fretOn(strings, s, height);
        const int limit = highestFret(strings);  // 34k-8e: die Grenze des Instruments
        const int path = fret < 0 ? -fret : fret > limit ? fret - limit : 0;
        if (path < bestPath)
        {
            bestPath = path;
            best = s;
        }
    }
    return best;
}

/// Die vorige Note einer Note mit *Legato* oder *Slide* (Stufe 25b, S-L1 a): die
/// letzte, die vor ihrem Anschlag (`a`, der erste Platz ihres Anschlags) auf einer
/// Saite anschlug, auf der beide spielbar sind — bei einer gesetzten Saite nur auf
/// dieser. Unter mehreren die spaeteste, dann die naechste in der Tonhoehe, dann
/// die tiefere Saite (von Claude gesetzt). Eine Pause dazwischen trennt nicht: die
/// Saite klingt nach. −1 = keine.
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
        // die letzte auf ihrer Saite vor dem Anschlag?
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
    int previousPlacement = -1;  // die Lage des vorigen Anschlags; −1 = noch keine

    for (std::size_t a = 0; a < notes.size();)
    {
        // ein Anschlag: die Noten, die am selben Schritt beginnen (gerichtet: nach Schritt sortiert)
        std::size_t b = a;
        while (b < notes.size() && notes[b].step == notes[a].step) ++b;
        const int step = notes[a].step;

        // belegt: Saiten von Noten, die noch gehalten werden
        std::vector<bool> occupied(static_cast<std::size_t>(count), false);
        for (std::size_t i = 0; i < a; ++i)
            if (grips[i].playable && notes[i].step + notes[i].length > step)
                occupied[static_cast<std::size_t>(grips[i].stringIndex)] = true;

        // eine Note mit greifbarer Saite behaelt sie (S-M2 a); zwei auf derselben: die erste
        std::vector<std::size_t> open;
        std::vector<bool> inStroke(static_cast<std::size_t>(count), false);
        std::vector<int> fixedFrets;
        std::vector<bool> missing(b - a, false);
        for (std::size_t i = a; i < b; ++i)
        {
            const Note& note = notes[i];
            // Stufe 25b (S-L1 a): Legato oder Slide — auf die Saite der vorigen Note; die ist von ihr
            // belegt, aber sie klingt in dieser weiter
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

        // die uebrigen: alle Moeglichkeiten auf freien Saiten, die beste nach `Kosten`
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
                    countFret(f.fret);  // ein natuerliches greift nicht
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
            choice[k] = -1;  // auch ohne Saite weiter: eine Note zu viel verhindert die anderen nicht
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
        if (placement != std::numeric_limits<int>::max()) previousPlacement = placement;  // nur leere Saiten: die Hand bleibt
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
        // ein Akkord: die Noten, die am selben Schritt anschlagen (gerichtet: nach Schritt sortiert)
        std::size_t b = a;
        while (b < notes.size() && notes[b].step == notes[a].step) ++b;
        const int step = notes[a].step;
        const Stroke* deviation = strokeAt(pattern, step);
        const StrokeKind art = deviation != nullptr ? deviation->art : StrokeKind::Hand;
        const double spreadMs =
            deviation != nullptr && deviation->spreadMs >= 0.0 ? deviation->spreadMs : pattern.strum.spreadMs;
        Direction direction = Direction::Ab;  // auch bei Together
        if (art == StrokeKind::Up)
            direction = Direction::Up;
        else if (art == StrokeKind::Hand)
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
            if (art == StrokeKind::Together || stringIndex < 0) continue;
            // Down: die erste Saite am Instrument zuerst, Up: die letzte — je Saite des Wegs bis hierher
            // um Spread spaeter (S-W12 a)
            const int path = direction == Direction::Ab ? stringIndex - first : last - stringIndex;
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

    // dieselbe Stelle wie `plane`, in Millisekunden — SPT-3 ueber die Tempoachse; ohne Tempo-Spur
    // `schritt * schrittMs` mit `schrittMs = 60000 / bpm / schritteJeSchlag`
    const TempoMap axis = loop.timeline();
    // Stufe 15a (RS1-1 a): der Swing je Muster, wie in `plane`, in der Laenge des Schritts an der Stelle
    const auto swingMsAt = [&](const Pattern& m, double step) { return swingOf(loop, m) * 0.5 * axis.stepMsAt(step); };
    const int perBar = loop.stepsPerBar();
    const double passMs = loop.passMs();

    struct Fretted
    {
        StringSet strings;
        std::vector<Handle> grips;
        std::vector<StrokePlan> stroke;
        /// Stufe 25c: je Note ihre Kette, wenn sie deren Kopf ist und Glieder hat; sonst −1
        std::vector<int> chain;
        std::vector<Chain> chains;
        /// S244 (34k-10): ein Kern mit Saitensatz traegt die Anschlagstufe im Ton wie eine Hammer-Saite (`plane` rechnet
        /// fuer ihn nur den Rest als Pegel) — Gitarre, Laute, Oud auf `pluckedString`
        bool velocityLevelInName = false;
        /// GS-5-1 (GS12 a): die Schalter des Kerns, die Schalter-Spuren des Musters setzen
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
        bool extra = false;   ///< das Ende gilt dem Ton der Saite einer Kette (Stufe 25c)
        bool letRing = false;   ///< Let ring: bei einer Kette das ihrer letzten Note
    };
    std::vector<Occurrence> occurrences;
    // je Muster und Saite die Anschlaege im Durchlauf (S-M3 a: derselbe Kanal, dasselbe Muster)
    std::map<std::pair<const Pattern*, int>, std::vector<double>> strokes;

    for (std::size_t c = 0; c < channel.clips.size(); ++c)
    {
        const LoopClip& clip = channel.clips[c];
        // FZ8 a (S259): ein Clip in seiner Fassung bringt seine Toene aus dem ganzen Loop mit — sie gelten, und seine
        // Anschlaege daempfen hier nichts (er ist der einzige im Kanal)
        if (clip.stringsInLoop)
        {
            tones[c] = *clip.stringsInLoop;
            continue;
        }
        const Pattern* pattern = loop.findPattern(clip.pattern);
        if (pattern == nullptr || pattern->art != PatternKind::Instrument) continue;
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
                // SPT-3: die Dauer an der Stelle der Note; ohne Tempo-Spur `Loop::notenMs`
                // 34m-10f-2 (AZ1 a): ein Atemzeichen kuerzt die Note
                tone.durationMs = noteMsWithBreath(time, *pattern, patternSteps, static_cast<int>(r), note);
                tone.stringIndex = grip.stringIndex;
                // Stufe 24b: Richtung und Versatz des Akkords, die Artikulationen, das Flageolett
                tone.direction = g.stroke[i].direction;
                tone.offsetMs = g.stroke[i].offsetMs;
                tone.articulations = note.articulations & (kPalmMute | kTapping);
                tone.partial = grip.playable ? grip.partial : 1;
                // S244 (34k-10): die Anschlagstufe wie ohne Saiten (`Loop::klangNamen`, `plane`); ohne Kern 0
                tone.velocityLevel = velocityLevelOfNote(note, g.velocityLevelInName);
                // GS-5-1 (GS12 a): die Schalter am Anschlag, mit dem Ton an den Kern
                tone.coreTracks = switchesAtOnset(*pattern, i, g.switchControl);
                // Stufe 25c (S-L1 a, S-L12 a): ein Glied einer Kette schlaegt die Saite nicht an — es
                // spielt nur seine Schichten mit Own note, daempft nicht und wird nicht gedaempft
                // Stufe 28b (SF6 a, SF7 a): die Saite hat kein Pedal — die Pedale halten nur die
                // Schichten mit Own note; die der Saite folgen, klingen mit ihr
                const int held = heldMs(loop, *pattern, clip.repeats, static_cast<int>(r), i, clip.startBar);
                // Stufe 28c-2a: die Spuren Pitch und Vibrato ueber jedem Ton, ab seiner Note und
                // so lange er gehalten wird (welche Schicht sie nimmt, entscheidet das Instrument)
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
                    // der Kopf: die Saite (und was ihr folgt) als ein Ton ueber die Kette, die
                    // Schichten mit Own note wie gewohnt
                    const Chain& chain = g.chains[static_cast<std::size_t>(k)];
                    ToneSpec stringIndex = tone;
                    stringIndex.part = TonePart::Following;
                    setChain(stringIndex, loop, *pattern, chain, clip.startBar, static_cast<int>(r));
                    lanes(stringIndex, i);  // ueber die ganze Kette, ab dem Kopf
                    tone.extra.push_back(std::move(stringIndex));
                    tone.part = TonePart::Own;
                    extra = true;
                    letRing = (pattern->notes[chain.members.back()].articulations & kLetRing) != 0;
                    tone.durationMs = std::max(tone.durationMs, held);  // die Schichten mit Own note
                    lanes(tone, i);
                }
                else
                {
                    if (!note.bend.empty())  // ein Bend allein: im Ton selbst
                        setChain(tone, loop, *pattern, Chain{i, {}}, clip.startBar, static_cast<int>(r));
                    lanes(tone, i);
                    if (held > tone.durationMs)
                    {
                        // gehalten: die Saite und was ihr folgt wie ohne Pedal, die Schichten mit
                        // Own note als eigener Ton, so lange das Pedal haelt
                        ToneSpec own = tone;
                        own.part = TonePart::Own;
                        own.durationMs = held;
                        lanes(own, i);
                        tone.part = TonePart::Following;
                        tone.extra.push_back(std::move(own));
                    }
                }
                if (!grip.playable) continue;  // eine nicht greifbare Note daempft nicht und wird nicht gedaempft
                const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
                const double step = static_cast<double>(stepBefore + note.step);
                const double startMs = axis.msAt(step) + (shifted ? swingMsAt(*pattern, step) : 0.0) + tone.offsetMs;
                occurrences.push_back({c, r, i, startMs, pattern, grip.stringIndex, extra, letRing});
                strokes[{pattern, grip.stringIndex}].push_back(startMs);
            }
        }
    }
    for (auto& [key, positions] : strokes) std::sort(positions.begin(), positions.end());

    // das Ende: wo die naechste Note auf derselben Saite anschlaegt — nach dem
    // letzten die erste im naechsten Durchlauf
    for (const Occurrence& v : occurrences)
    {
        if (passMs <= 0.0) break;
        const std::vector<double>& positions = strokes[{v.pattern, v.stringIndex}];
        const auto after = std::upper_bound(positions.begin(), positions.end(), v.startMs);
        const double next = after != positions.end() ? *after : positions.front() + passMs;
        PlannedTone& planned = tones[v.clip][v.round][v.note];
        // bei einer Kette gilt das Ende dem Ton der Saite (Stufe 25c), die uebrigen Schichten klingen aus
        ToneSpec& tone = v.extra ? planned.extra.front() : static_cast<ToneSpec&>(planned);
        tone.endMs = std::max(1, static_cast<int>(std::lround(next - v.startMs)));
        // Let ring (S-W6 a): gehalten, bis die naechste Note auf derselben Saite sie abdaempft
        if (v.letRing) tone.durationMs = std::max(tone.durationMs, tone.endMs);
    }

    // Stufe 28c-2b (SK12 a): die Expression ueber jedem Ton, ab seinem Anschlag (mit Swing und
    // Strum) bis zum Ende des Clips oder seinem eigenen — erst jetzt, da das Ende feststeht
    for (std::size_t c = 0; c < tones.size(); ++c)
    {
        if (tones[c].empty()) continue;
        const LoopClip& clip = channel.clips[c];
        if (clip.stringsInLoop) continue;  // FZ8 a: mit der Expression schon im ganzen Loop gesetzt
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
    // je Note die Kette, zu der sie gehoert: die vorige liegt im Muster immer davor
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
    // dieselben Stellen wie `toeneImKanal`: Schritte mal Schrittlaenge, mit Swing — SPT-3 an der Stelle
    // der Wiederholung `runde` im Clip ab `startTakt`; ohne Tempo-Spur `note.schritt * schrittMs`
    const TimeInClip time = loop.timeInClip(startBar);
    const double before = static_cast<double>(round) * pattern.bars * loop.stepsPerBar();
    const auto startMs = [&](const Note& note) {
        const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
        const double position = before + note.step;
        return time.ms(before, position) + (shifted ? swingOf(loop, pattern) * 0.5 * time.stepMsAt(position) : 0.0);
    };
    // 34m-10f-2 (AZ1 a): mit den Atemzeichen wie jede Note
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
        const double ab = startMs(note) - nullMs;
        tone.contour.push_back(ToneChange{static_cast<int>(std::lround(ab)), note.height, (note.articulations & kSlide) != 0});
        endMs = std::max(endMs, ab + durationMs(note));
    }
    tone.durationMs = std::max(tone.durationMs, static_cast<int>(std::lround(endMs)));

    // die Biegung: je Note ihr Bend auf ihrer Zeit; dazwischen haelt sie, bis die naechste Note
    // ohne Bend sie springend loest (S-L2 a)
    const auto set = [&tone](int ms, int quarter) {
        if (!tone.bend.empty() && tone.bend.back() == ToneBend{ms, quarter}) return;
        tone.bend.push_back(ToneBend{ms, quarter});
    };
    for (const std::size_t i : all)
    {
        const Note& note = pattern.notes[i];
        const int ab = static_cast<int>(std::lround(startMs(note) - nullMs));
        const int length = durationMs(note);
        if (!tone.bend.empty() && tone.bend.back().ms < ab) set(ab, tone.bend.back().quarter);
        if (note.bend.empty())
        {
            if (!tone.bend.empty() && tone.bend.back().quarter != 0) set(ab, 0);
            continue;
        }
        if (tone.bend.empty() && ab > 0)
        {
            set(0, 0);
            set(ab, 0);
        }
        for (const BendPoint& p : note.bend)
            set(ab + static_cast<int>(std::lround(p.time * length)), static_cast<int>(std::lround(p.semitones / kBendGrid)));
    }
}

}  // namespace lumi::loop
