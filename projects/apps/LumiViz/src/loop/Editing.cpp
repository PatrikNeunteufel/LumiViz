/**
 * @file Bearbeiten.cpp
 * @brief Loop: das Arrangement bearbeiten
 */

#include "loop/Editing.hpp"

#include <QSettings>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

namespace lumi::loop
{

namespace
{

bool hasChannel(const Loop& loop, int channel)
{
    return channel >= 0 && channel < static_cast<int>(loop.channels.size());
}

bool hasClip(const Loop& loop, int channel, int clip)
{
    return hasChannel(loop, channel) &&
           clip >= 0 && clip < static_cast<int>(loop.channels[static_cast<std::size_t>(channel)].clips.size());
}

/// Die Clips des Kanals nach Start sortieren; gibt den Platz des Clips zurueck,
/// der bei `startTakt` beginnt.
int arrange(Channel& channel, int startBar)
{
    std::stable_sort(channel.clips.begin(), channel.clips.end(),
                     [](const LoopClip& a, const LoopClip& b) { return a.startBar < b.startBar; });
    for (std::size_t i = 0; i < channel.clips.size(); ++i)
        if (channel.clips[i].startBar == startBar) return static_cast<int>(i);
    return -1;
}

/// Basen entfernen, die kein Clip mehr spielt.
void cleanUpBases(Loop& loop)
{
    loop.pattern.erase(std::remove_if(loop.pattern.begin(), loop.pattern.end(),
                                     [&loop](const Pattern& m) { return baseUsers(loop, m.name) == 0; }),
                      loop.pattern.end());
}

/// Der erste Name aus `vorsatz` und einer Zahl ab 1, den `vergeben` nicht kennt.
template <typename IsTaken>
QString freeName(const QString& prefix, IsTaken assign)
{
    for (int nr = 1;; ++nr)
    {
        const QString name = QStringLiteral("%1 %2").arg(prefix).arg(nr);
        if (!assign(name)) return name;
    }
}

}  // namespace

bool isFree(const Loop& loop, int channel, int startBar, int bars, int except)
{
    if (!hasChannel(loop, channel) || startBar < 0 || bars <= 0) return false;
    const auto& clips = loop.channels[static_cast<std::size_t>(channel)].clips;
    for (int c = 0; c < static_cast<int>(clips.size()); ++c)
    {
        if (c == except) continue;
        const LoopClip& otherClip = clips[static_cast<std::size_t>(c)];
        if (startBar < otherClip.startBar + loop.clipBars(otherClip) && otherClip.startBar < startBar + bars)
            return false;
    }
    return true;
}

int baseUsers(const Loop& loop, const QString& pattern)
{
    int number = 0;
    for (const Channel& channel : loop.channels)
        for (const LoopClip& clip : channel.clips)
            if (clip.pattern == pattern) ++number;
    return number;
}

QString followBase(const Loop& old, const QString& name, const Loop& fresh)
{
    if (fresh.findPattern(name) != nullptr) return name;
    const Pattern* before = old.findPattern(name);
    if (before == nullptr) return {};
    QString sequence;
    for (const Pattern& m : fresh.pattern)
    {
        if (old.findPattern(m.name) != nullptr) continue;
        Pattern same = m;
        same.name = before->name;
        if (same == *before) sequence = m.name;
    }
    return sequence;
}

std::optional<ClipPlace> newWaveClip(Loop& loop, int channel, int startBar, const QString& soundRef,
                                     const QString& title, double seconds)
{
    if (!hasChannel(loop, channel) || soundRef.isEmpty() || startBar < 0) return std::nullopt;
    Pattern basis;
    const QString prefix = title.trimmed().isEmpty() ? QStringLiteral("Wave") : title.trimmed();
    const auto assign = [&loop](const QString& name) { return loop.findPattern(name) != nullptr; };
    basis.name = assign(prefix) ? freeName(prefix, assign) : prefix;
    basis.art = PatternKind::Wave;
    // WV3 a: die Laenge bei Bezugstempo (= Tempo des Loops), aufgerundet auf Takte; SPT-3 ab der Stelle
    const double bars = loop.barsForSeconds(startBar, seconds);
    basis.bars = seconds > 0.0 && bars > 0.0
                      ? std::clamp(static_cast<int>(std::ceil(bars - 1e-9)), kBarsMin, kWaveBarsMax)
                      : kBarsNew;
    basis.wave.file = soundRef;
    basis.wave.referenceBpm = loop.bpm;
    LoopClip clip;
    clip.pattern = basis.name;
    clip.startBar = startBar;
    if (!isFree(loop, channel, startBar, basis.bars))
    {
        // kein Platz: ein neuer Kanal am Ende, wie beim Import (§4o)
        Channel fresh;
        fresh.name = basis.name;
        fresh.id = freeId(loop);  // Stufe 15l (ST2 a)
        loop.channels.push_back(std::move(fresh));
        channel = static_cast<int>(loop.channels.size()) - 1;
    }
    loop.pattern.push_back(std::move(basis));
    Channel& target = loop.channels[static_cast<std::size_t>(channel)];
    target.clips.push_back(clip);
    (void)arrange(target, startBar);
    loop.sanitize();
    return ClipPlace{channel, startBar};
}

int newClip(Loop& loop, int channel, int startBar, PatternKind art)
{
    if (!isFree(loop, channel, startBar, kBarsNew)) return -1;
    Pattern basis;
    basis.name = freeName(QStringLiteral("Pattern"),
                            [&loop](const QString& name) { return loop.findPattern(name) != nullptr; });
    basis.art = art;
    if (art == PatternKind::Instrument) basis.instrument = instrumentDefault();
    basis.bars = kBarsNew;
    loop.pattern.push_back(basis);
    LoopClip clip;
    clip.pattern = basis.name;
    clip.startBar = startBar;
    Channel& target = loop.channels[static_cast<std::size_t>(channel)];
    target.clips.push_back(clip);
    return arrange(target, startBar);
}

int shiftClip(Loop& loop, int channel, int clip, int targetChannel, int startBar)
{
    if (!hasClip(loop, channel, clip) || !hasChannel(loop, targetChannel)) return -1;
    const LoopClip moved = loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
    const int bars = loop.clipBars(moved);
    const int request = std::max(0, startBar);
    const int except = targetChannel == channel ? clip : -1;

    // der Wunsch selbst — und die Kanten der Clips im Zielkanal, davor und dahinter
    std::vector<int> positions = {request};
    const auto& other = loop.channels[static_cast<std::size_t>(targetChannel)].clips;
    for (int c = 0; c < static_cast<int>(other.size()); ++c)
    {
        if (c == except) continue;
        const LoopClip& otherClip = other[static_cast<std::size_t>(c)];
        positions.push_back(otherClip.startBar + loop.clipBars(otherClip));
        positions.push_back(otherClip.startBar - bars);
    }
    int best = -1;
    for (const int position : positions)
    {
        if (!isFree(loop, targetChannel, position, bars, except)) continue;
        if (best < 0 || std::abs(position - request) < std::abs(best - request)) best = position;
    }
    if (best < 0) return -1;

    auto& source = loop.channels[static_cast<std::size_t>(channel)].clips;
    source.erase(source.begin() + clip);
    LoopClip fresh = moved;
    fresh.startBar = best;
    Channel& target = loop.channels[static_cast<std::size_t>(targetChannel)];
    target.clips.push_back(fresh);
    return arrange(target, best);
}

int setEnd(Loop& loop, int channel, int clip, int endBar)
{
    if (!hasClip(loop, channel, clip)) return -1;
    auto& clips = loop.channels[static_cast<std::size_t>(channel)].clips;
    LoopClip& target = clips[static_cast<std::size_t>(clip)];
    const Pattern* basis = loop.findPattern(target.pattern);
    if (basis == nullptr) return -1;
    const int bars = basis->bars;
    // so oft, dass das Ende moeglichst nah an der Maus liegt
    int times = (endBar - target.startBar + bars / 2) / bars;
    if (clip + 1 < static_cast<int>(clips.size()))
        times = std::min(times, (clips[static_cast<std::size_t>(clip) + 1].startBar - target.startBar) / bars);
    target.repeats = std::max(1, times);
    return clip;
}

int setStart(Loop& loop, int channel, int clip, int startBar)
{
    if (!hasClip(loop, channel, clip)) return -1;
    auto& clips = loop.channels[static_cast<std::size_t>(channel)].clips;
    LoopClip& target = clips[static_cast<std::size_t>(clip)];
    const Pattern* basis = loop.findPattern(target.pattern);
    if (basis == nullptr) return -1;
    const int bars = basis->bars;
    const int end = target.startBar + loop.clipBars(target);
    const int before = clip > 0 ? clips[static_cast<std::size_t>(clip) - 1].startBar +
                                     loop.clipBars(clips[static_cast<std::size_t>(clip) - 1])
                               : 0;
    int times = (end - startBar + bars / 2) / bars;
    times = std::clamp(times, 1, std::max(1, (end - before) / bars));
    target.repeats = times;
    const int oldStart = target.startBar;
    target.startBar = end - times * bars;
    // die Expression bleibt an ihrer Stelle im Arrangement (SK8 a); Punkte vor dem
    // neuen Anfang bleiben, wie die hinter dem Ende
    for (LanePoint& p : target.expression) p.position += oldStart - target.startBar;
    return clip;
}

int duplicate(Loop& loop, int channel, int clip)
{
    if (!hasClip(loop, channel, clip)) return -1;
    Channel& target = loop.channels[static_cast<std::size_t>(channel)];
    const LoopClip templateValue = target.clips[static_cast<std::size_t>(clip)];
    const int bars = loop.clipBars(templateValue);
    // hinter der Vorlage — oder hinter dem ersten spaeteren Clip, nach dem sie passt
    int position = -1;
    for (int c = clip; c < static_cast<int>(target.clips.size()) && position < 0; ++c)
    {
        const LoopClip& to = target.clips[static_cast<std::size_t>(c)];
        const int edge = to.startBar + loop.clipBars(to);
        if (isFree(loop, channel, edge, bars)) position = edge;
    }
    if (position < 0) return -1;
    LoopClip copy = templateValue;
    copy.startBar = position;
    target.clips.push_back(copy);
    return arrange(target, position);
}

bool deleteClip(Loop& loop, int channel, int clip)
{
    if (!hasClip(loop, channel, clip)) return false;
    auto& clips = loop.channels[static_cast<std::size_t>(channel)].clips;
    clips.erase(clips.begin() + clip);
    cleanUpBases(loop);
    return true;
}

int findClip(const Loop& loop, ClipPlace place)
{
    if (!hasChannel(loop, place.channel)) return -1;
    const auto& clips = loop.channels[static_cast<std::size_t>(place.channel)].clips;
    for (std::size_t c = 0; c < clips.size(); ++c)
        if (clips[c].startBar == place.startBar) return static_cast<int>(c);
    return -1;
}

namespace
{

/// Die genannten Clips aus dem Loop nehmen (jeden einmal); false = einen gibt
/// es nicht. `orte` und `clips` laufen danach gleich.
bool takeOut(Loop& loop, std::vector<ClipPlace>& places, std::vector<LoopClip>& clips)
{
    std::vector<ClipPlace> single;
    for (const ClipPlace& place : places)
        if (std::find(single.begin(), single.end(), place) == single.end()) single.push_back(place);
    clips.clear();
    for (const ClipPlace& place : single)
    {
        const int slot = findClip(loop, place);
        if (slot < 0) return false;
        auto& list = loop.channels[static_cast<std::size_t>(place.channel)].clips;
        clips.push_back(list[static_cast<std::size_t>(slot)]);
        list.erase(list.begin() + slot);
    }
    places = std::move(single);
    return true;
}

/// Die Clips an ihre Orte legen; false = an einem ist kein Platz.
bool putIn(Loop& loop, const std::vector<ClipPlace>& places, const std::vector<LoopClip>& clips)
{
    for (std::size_t i = 0; i < places.size(); ++i)
    {
        if (!isFree(loop, places[i].channel, places[i].startBar, loop.clipBars(clips[i]))) return false;
        LoopClip clip = clips[i];
        clip.startBar = places[i].startBar;
        Channel& target = loop.channels[static_cast<std::size_t>(places[i].channel)];
        target.clips.push_back(clip);
        (void)arrange(target, clip.startBar);
    }
    return true;
}

}  // namespace

bool shiftClips(Loop& loop, std::vector<ClipPlace>& places, int channelOffset, int barOffset)
{
    if (places.empty()) return false;
    Loop probe = loop;
    std::vector<ClipPlace> targets = places;
    std::vector<LoopClip> clips;
    if (!takeOut(probe, targets, clips)) return false;
    // der Versatz, so weit er fuer alle geht
    int firstBar = targets.front().startBar;
    int firstChannel = targets.front().channel;
    int lastChannel = targets.front().channel;
    for (const ClipPlace& place : targets)
    {
        firstBar = std::min(firstBar, place.startBar);
        firstChannel = std::min(firstChannel, place.channel);
        lastChannel = std::max(lastChannel, place.channel);
    }
    const int channels = static_cast<int>(loop.channels.size());
    barOffset = std::max(barOffset, -firstBar);
    channelOffset = std::clamp(channelOffset, -firstChannel, channels - 1 - lastChannel);
    if (barOffset == 0 && channelOffset == 0) return false;
    for (ClipPlace& place : targets)
    {
        place.channel += channelOffset;
        place.startBar += barOffset;
    }
    if (!putIn(probe, targets, clips)) return false;
    loop = std::move(probe);
    places = std::move(targets);
    return true;
}

bool duplicateClips(Loop& loop, std::vector<ClipPlace>& places)
{
    if (places.empty()) return false;
    Loop without = loop;
    std::vector<ClipPlace> templates = places;
    std::vector<LoopClip> clips;
    if (!takeOut(without, templates, clips)) return false;
    int start = templates.front().startBar;
    int end = 0;
    for (std::size_t i = 0; i < templates.size(); ++i)
    {
        start = std::min(start, templates[i].startBar);
        end = std::max(end, templates[i].startBar + loop.clipBars(clips[i]));
    }
    // hinter dem Ende des ganzen Loops ist immer Platz: dort endet die Suche
    const int furthest = std::max(end, loop.passBars()) - start;
    for (int offset = end - start; offset <= furthest; ++offset)
    {
        Loop probe = loop;
        std::vector<ClipPlace> copies = templates;
        for (ClipPlace& place : copies) place.startBar += offset;
        if (!putIn(probe, copies, clips)) continue;
        loop = std::move(probe);
        places = std::move(copies);
        return true;
    }
    return false;
}

bool deleteClips(Loop& loop, const std::vector<ClipPlace>& places)
{
    if (places.empty()) return false;
    Loop probe = loop;
    std::vector<ClipPlace> path = places;
    std::vector<LoopClip> clips;
    if (!takeOut(probe, path, clips)) return false;
    cleanUpBases(probe);
    loop = std::move(probe);
    return true;
}

bool renameBase(Loop& loop, const QString& old, const QString& fresh)
{
    const QString name = fresh.trimmed();
    if (name.isEmpty() || name == old || loop.findPattern(name) != nullptr) return false;
    const auto basis =
        std::find_if(loop.pattern.begin(), loop.pattern.end(), [&old](const Pattern& m) { return m.name == old; });
    if (basis == loop.pattern.end()) return false;
    basis->name = name;
    for (Channel& channel : loop.channels)
        for (LoopClip& clip : channel.clips)
            if (clip.pattern == old) clip.pattern = name;
    return true;
}

Pattern* patternIn(Loop& loop, const QString& name)
{
    const auto it =
        std::find_if(loop.pattern.begin(), loop.pattern.end(), [&name](const Pattern& m) { return m.name == name; });
    return it == loop.pattern.end() ? nullptr : &*it;
}

QString newBaseFrom(Loop& loop, int channel, int clip)
{
    if (!hasClip(loop, channel, clip)) return {};
    LoopClip& target = loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)];
    const Pattern* basis = loop.findPattern(target.pattern);
    if (basis == nullptr) return {};
    Pattern copy = *basis;
    copy.name = QString();
    for (int nr = 2; copy.name.isEmpty(); ++nr)
    {
        const QString name = QStringLiteral("%1 %2").arg(basis->name).arg(nr);
        if (loop.findPattern(name) == nullptr) copy.name = name;
    }
    const QString old = target.pattern;
    target.pattern = copy.name;
    loop.pattern.push_back(copy);  // `basis` zeigt ab hier nicht mehr sicher auf das Original
    const QString fresh = loop.pattern.back().name;
    if (baseUsers(loop, old) == 0) cleanUpBases(loop);  // der Clip war der einzige: das Original geht
    return fresh;
}

bool setPatternBars(Loop& loop, const QString& pattern, int bars, bool repeat)
{
    Pattern* target = patternIn(loop, pattern);
    if (target == nullptr) return false;
    const int old = target->bars;
    target->bars = std::clamp(bars, kBarsMin, maxBars(target->art));
    const int fresh = target->bars;
    // Zeilen auf die neue Laenge, und Clips, die jetzt ineinander reichten, ruecken nach hinten
    loop.sanitize();
    if (!repeat || fresh <= old || old <= 0) return true;
    // B2 a: die neuen Takte wiederholen die bisherigen der Reihe nach
    target = patternIn(loop, pattern);
    const int perBar = loop.stepsPerBar();
    const int oldSteps = old * perBar;
    const int newSteps = fresh * perBar;
    for (std::vector<double>& row : target->rows)
        for (int s = oldSteps; s < newSteps && s < static_cast<int>(row.size()); ++s)
            row[static_cast<std::size_t>(s)] = row[static_cast<std::size_t>(s % oldSteps)];
    std::vector<Note> added;
    for (const Note& note : target->notes)
    {
        if (note.step >= oldSteps) continue;
        for (int start = note.step + oldSteps; start < newSteps; start += oldSteps)
        {
            Note copy = note;
            copy.step = start;
            copy.length = std::min(copy.length, newSteps - start);  // endet spaetestens mit dem Muster
            added.push_back(copy);
        }
    }
    target->notes.insert(target->notes.end(), added.begin(), added.end());
    // die Abweichungen der Akkorde wiederholen sich mit (S-W4 a)
    std::vector<Stroke> with;
    for (const Stroke& stroke : target->strokes)
    {
        if (stroke.step >= oldSteps) continue;
        for (int start = stroke.step + oldSteps; start < newSteps; start += oldSteps)
        {
            Stroke copy = stroke;
            copy.step = start;
            with.push_back(copy);
        }
    }
    target->strokes.insert(target->strokes.end(), with.begin(), with.end());
    // die Spuren ueber der Zeit wiederholen sich mit den Noten (Stufe 28a)
    // Punkte und Atemzeichen (34m-10f-8: mit Dauer und Menge) gleich
    const auto repeatPart = [oldSteps, newSteps](auto& points) {
        std::remove_reference_t<decltype(points)> added;
        for (const auto& p : points)
            for (double start = p.position + oldSteps; start < newSteps; start += oldSteps)
            {
                auto copy = p;
                copy.position = start;
                added.push_back(copy);
            }
        points.insert(points.end(), added.begin(), added.end());
    };
    for (std::vector<LanePoint>& points : target->timeLanes.controller) repeatPart(points);
    for (SwitchLane& switchControl : target->timeLanes.switchControl) repeatPart(switchControl.points);
    for (LineLane& line : target->timeLanes.lines) repeatPart(line.points);  // 34m-10e
    repeatPart(target->timeLanes.breath);                                            // 34m-10f-2
    loop.sanitize();
    return true;
}

namespace
{
const char* const kRepeat = "loop/repeatWhenLengthening";  ///< B2 a
}  // namespace

std::optional<ClipPlace> referenceClip(const Loop& loop, const QString& pattern, std::optional<ClipPlace> marked)
{
    if (marked)
    {
        const int clip = findClip(loop, *marked);
        if (clip >= 0 && loop.channels[static_cast<std::size_t>(marked->channel)].clips[static_cast<std::size_t>(clip)].pattern == pattern)
            return marked;
    }
    for (std::size_t k = 0; k < loop.channels.size(); ++k)
        for (const LoopClip& clip : loop.channels[k].clips)
            if (clip.pattern == pattern) return ClipPlace{static_cast<int>(k), clip.startBar};
    return std::nullopt;
}

QString clipText(const Loop& loop, ClipPlace place)
{
    if (place.channel < 0 || place.channel >= static_cast<int>(loop.channels.size())) return {};
    return QStringLiteral("%1, bar %2").arg(loop.channels[static_cast<std::size_t>(place.channel)].name).arg(place.startBar + 1);
}

Loop soloVersion(const Loop& loop, const QString& pattern, std::optional<ClipPlace> marked)
{
    const Pattern* solo = loop.findPattern(pattern);
    if (solo == nullptr) return loop;
    Loop alone = loop;
    alone.pattern = {*solo};
    LoopClip clip{pattern, 0, 1};
    // SPT-3: ohne Clip im Tempo des BPM-Felds, sonst im Tempo an der Stelle des Bezugsclips
    alone.tempo.clear();
    if (const std::optional<ClipPlace> reference = referenceClip(loop, pattern, marked))
    {
        const LoopClip& model =
            loop.channels[static_cast<std::size_t>(reference->channel)].clips[static_cast<std::size_t>(findClip(loop, *reference))];
        clip.effects = model.effects;
        clip.effectsOn = model.effectsOn;
        if (!loop.tempo.empty())
        {
            const double from = static_cast<double>(model.startBar) * loop.stepsPerBar();
            const TempoExcerpt out = tempoExcerpt(loop.tempo, loop.bpm, loop.stepsPerBeat, from,
                                                        from + static_cast<double>(solo->bars) * loop.stepsPerBar());
            alone.bpm = out.bpm;
            alone.tempo = out.points;
        }
    }
    alone.channels = {Channel{QStringLiteral("Solo"), true, {clip}}};
    return alone;
}

bool setEffectsOn(Loop& loop, ClipPlace place, bool an)
{
    const int clip = findClip(loop, place);
    if (clip < 0) return false;
    LoopClip& target = loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)];
    if (target.effectsOn == an) return false;
    target.effectsOn = an;
    return true;
}

bool repeatWhenLengthening()
{
    return QSettings().value(QLatin1String(kRepeat), true).toBool();
}

void setRepeatWhenLengthening(bool an)
{
    QSettings().setValue(QLatin1String(kRepeat), an);
}

bool setGrid(Loop& loop, int beatsPerBar, int stepsPerBeat)
{
    const int beats = std::clamp(beatsPerBar, 1, kGridMax);
    const int steps = std::clamp(stepsPerBeat, 1, kGridMax);
    const int oldBeatsPerBar = loop.beatsPerBar;
    const int oldStepsPerBeat = loop.stepsPerBeat;
    if (beats == oldBeatsPerBar && steps == oldStepsPerBeat) return false;
    for (Pattern& m : loop.pattern)
    {
        // Noten: der Einsatz bleibt an seiner Stelle im Takt, wo das neue Raster
        // sie kennt — sonst geht die Note; die Laenge bleibt dieselbe Zeit, auf
        // ganze Schritte gerundet
        std::vector<Note> notes;
        for (const Note& note : m.notes)
        {
            const int bar = note.step / (oldBeatsPerBar * oldStepsPerBeat);
            const int inBar = note.step % (oldBeatsPerBar * oldStepsPerBeat);
            const int strike = inBar / oldStepsPerBeat;
            const int part = inBar % oldStepsPerBeat;
            if (strike >= beats || (part * steps) % oldStepsPerBeat != 0) continue;
            Note fresh = note;
            fresh.step = (bar * beats + strike) * steps + part * steps / oldStepsPerBeat;
            fresh.length = std::max(1, (note.length * steps + oldStepsPerBeat / 2) / oldStepsPerBeat);
            notes.push_back(fresh);
        }
        m.notes = std::move(notes);
        // die Abweichungen der Akkorde gehen mit ihren Noten — nach derselben Regel (S-W4 a)
        std::vector<Stroke> strokes;
        for (const Stroke& stroke : m.strokes)
        {
            const int bar = stroke.step / (oldBeatsPerBar * oldStepsPerBeat);
            const int inBar = stroke.step % (oldBeatsPerBar * oldStepsPerBeat);
            const int strike = inBar / oldStepsPerBeat;
            const int part = inBar % oldStepsPerBeat;
            if (strike >= beats || (part * steps) % oldStepsPerBeat != 0) continue;
            Stroke fresh = stroke;
            fresh.step = (bar * beats + strike) * steps + part * steps / oldStepsPerBeat;
            strokes.push_back(fresh);
        }
        m.strokes = std::move(strokes);
        // die Spuren ueber der Zeit (Stufe 28a): jeder Punkt bleibt an derselben Stelle
        // im Schlag; einer in einem Schlag, den es nicht mehr gibt, geht
        const auto convert = [=](auto& points) {  // Punkte und Atemzeichen (34m-10f-8) gleich
            std::remove_reference_t<decltype(points)> fresh;
            for (const auto& p : points)
            {
                const double oldBeat = p.position / oldStepsPerBeat;  // Schlaege ab dem Anfang des Musters
                const double bar = std::floor(oldBeat / oldBeatsPerBar);
                const double inBar = oldBeat - bar * oldBeatsPerBar;
                if (inBar >= beats) continue;
                auto copy = p;
                copy.position = (bar * beats + inBar) * steps;
                fresh.push_back(copy);
            }
            points = std::move(fresh);
        };
        for (std::vector<LanePoint>& points : m.timeLanes.controller) convert(points);
        for (SwitchLane& switchControl : m.timeLanes.switchControl) convert(switchControl.points);
        for (LineLane& line : m.timeLanes.lines) convert(line.points);  // 34m-10e
        convert(m.timeLanes.breath);                                            // 34m-10f-2
        for (std::vector<double>& row : m.rows)
        {
            std::vector<double> fresh(static_cast<std::size_t>(m.bars * beats * steps), 0.0);
            for (int bar = 0; bar < m.bars; ++bar)
                for (int strike = 0; strike < std::min(beats, oldBeatsPerBar); ++strike)
                    for (int part = 0; part < steps; ++part)
                    {
                        // derselbe Bruchteil des Schlags — nur, wenn das alte Raster ihn kannte
                        if ((part * oldStepsPerBeat) % steps != 0) continue;
                        const auto old = static_cast<std::size_t>((bar * oldBeatsPerBar + strike) * oldStepsPerBeat +
                                                                  part * oldStepsPerBeat / steps);
                        if (old < row.size())
                            fresh[static_cast<std::size_t>((bar * beats + strike) * steps + part)] = row[old];
                    }
            row = std::move(fresh);
        }
    }
    loop.beatsPerBar = beats;
    loop.stepsPerBeat = steps;
    loop.sanitize();  // eine Note, die jetzt ueber das Ende ihres Musters reichte, wird kuerzer
    return true;
}

bool setSwingOffset(Loop& loop, const QString& pattern, double offset)
{
    Pattern* target = patternIn(loop, pattern);
    if (target == nullptr || !std::isfinite(offset)) return false;
    const double fresh = std::clamp(offset, -kSwingOffsetMax, kSwingOffsetMax);
    if (fresh == target->swingOffset) return false;
    target->swingOffset = fresh;
    return true;
}

int addTrack(Loop& loop, const QString& pattern, const QStringList& kitSounds)
{
    Pattern* target = patternIn(loop, pattern);
    if (target == nullptr) return -1;
    Track lane;
    lane.name = freeName(QStringLiteral("Track"), [target](const QString& name) {
        return std::any_of(target->lanes.begin(), target->lanes.end(), [&name](const Track& s) { return s.name == name; });
    });
    for (const QString& sound : kitSounds)
    {
        const bool assign = std::any_of(target->lanes.begin(), target->lanes.end(),
                                          [&sound](const Track& s) { return s.sound == sound; });
        if (!assign)
        {
            lane.sound = sound;
            break;
        }
    }
    target->lanes.push_back(lane);
    target->rows.resize(target->lanes.size());
    target->rows.back().assign(static_cast<std::size_t>(target->bars * loop.stepsPerBar()), 0.0);
    return static_cast<int>(target->lanes.size()) - 1;
}

bool deleteTrack(Loop& loop, const QString& pattern, int lane)
{
    Pattern* target = patternIn(loop, pattern);
    if (target == nullptr || lane < 0 || lane >= static_cast<int>(target->lanes.size())) return false;
    target->lanes.erase(target->lanes.begin() + lane);
    if (lane < static_cast<int>(target->rows.size())) target->rows.erase(target->rows.begin() + lane);
    return true;
}

int addChannel(Loop& loop)
{
    Channel channel;
    channel.name = freeName(QStringLiteral("Channel"), [&loop](const QString& name) {
        return std::any_of(loop.channels.begin(), loop.channels.end(),
                           [&name](const Channel& k) { return k.name == name; });
    });
    channel.id = freeId(loop);  // Stufe 15l (ST2 a)
    loop.channels.push_back(channel);
    return static_cast<int>(loop.channels.size()) - 1;
}

bool removeChannel(Loop& loop, int channel)
{
    if (!hasChannel(loop, channel)) return false;
    loop.channels.erase(loop.channels.begin() + channel);
    cleanUpBases(loop);
    return true;
}

bool renameChannel(Loop& loop, int channel, const QString& name)
{
    if (!hasChannel(loop, channel) || name.trimmed().isEmpty()) return false;
    loop.channels[static_cast<std::size_t>(channel)].name = name.trimmed();
    return true;
}

bool setChannelOn(Loop& loop, int channel, bool an)
{
    if (!hasChannel(loop, channel)) return false;
    loop.channels[static_cast<std::size_t>(channel)].an = an;
    return true;
}

namespace
{
/// Ein Element von `von` nach `nach` legen; die dazwischen ruecken nach.
template <typename T>
void place(std::vector<T>& list, int from, int to)
{
    T one = std::move(list[static_cast<std::size_t>(from)]);
    list.erase(list.begin() + from);
    list.insert(list.begin() + to, std::move(one));
}
}  // namespace

int slotAfterMove(int slot, int from, int to)
{
    if (slot == from) return to;
    if (from < to && slot > from && slot <= to) return slot - 1;
    if (to < from && slot >= to && slot < from) return slot + 1;
    return slot;
}

bool shiftChannel(Loop& loop, int from, int to)
{
    if (!hasChannel(loop, from) || !hasChannel(loop, to) || from == to) return false;
    place(loop.channels, from, to);
    return true;
}

bool moveTrack(Loop& loop, const QString& pattern, int from, int to)
{
    Pattern* target = patternIn(loop, pattern);
    if (target == nullptr || from == to) return false;
    const int number = static_cast<int>(target->lanes.size());
    if (from < 0 || from >= number || to < 0 || to >= number) return false;
    place(target->lanes, from, to);
    if (static_cast<int>(target->rows.size()) == number) place(target->rows, from, to);
    return true;
}

}  // namespace lumi::loop
