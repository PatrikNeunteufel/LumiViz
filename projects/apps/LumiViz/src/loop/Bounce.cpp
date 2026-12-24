/**
 * @file Bounce.cpp
 * @brief Loop: *Bounce to wave clip* — den Loop aendern und pruefen (Stufe 15k-2, S170)
 */

#include "loop/Bounce.hpp"

#include "loop/Exchange.hpp"  // clipDatei

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// „<vorsatz>“, sonst „<vorsatz> 2“, „<vorsatz> 3“ … — der erste Name, den der Loop nicht hat.
QString freePatternName(const Loop& loop, const QString& prefix)
{
    if (loop.findPattern(prefix) == nullptr) return prefix;
    for (int n = 2;; ++n)
    {
        const QString name = prefix + QLatin1Char(' ') + QString::number(n);
        if (loop.findPattern(name) == nullptr) return name;
    }
}

/// Der Ursprungsclip der Herkunft (ab Takt 0) und sein Muster; nullptr = keine Herkunft.
const LoopClip* originClip(const Pattern& wave)
{
    if (wave.wave.origin.empty()) return nullptr;
    const Loop& h = wave.wave.origin.clip();
    if (h.channels.empty() || h.channels.front().clips.empty() || h.pattern.empty()) return nullptr;
    return &h.channels.front().clips.front();
}

}  // namespace

bool bouncePossible(const Loop& loop, ClipPlace place)
{
    const int clip = findClip(loop, place);
    if (clip < 0) return false;
    const LoopClip& c = loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)];
    const Pattern* m = loop.findPattern(c.pattern);
    return m != nullptr && m->art != PatternKind::Wave;
}

int bounceBars(const Loop& loop, ClipPlace place, const Waveform& waveform, bool* cutOff)
{
    if (cutOff != nullptr) *cutOff = false;
    const int clip = findClip(loop, place);
    if (clip < 0) return 0;
    const Channel& k = loop.channels[static_cast<std::size_t>(place.channel)];
    const LoopClip& c = k.clips[static_cast<std::size_t>(clip)];
    const int clipBars = loop.clipBars(c);
    int bars = clipBars;
    // SPT-3: die Takte, die die Wellenform ab dem Clip braucht; ohne Tempo-Spur Sekunden durch Taktlaenge
    const double neededBars =
        waveform.rate > 0 ? loop.barsForSeconds(c.startBar, static_cast<double>(waveform.sound.frames()) / waveform.rate) : 0.0;
    if (neededBars > 0.0) bars = std::max(clipBars, static_cast<int>(std::ceil(neededBars - 1e-9)));
    // hoechstens bis zum Anfang des naechsten Clips im Kanal
    for (const LoopClip& other : k.clips)
        if (other.startBar > c.startBar && other.startBar - c.startBar < bars)
        {
            bars = other.startBar - c.startBar;
            if (cutOff != nullptr) *cutOff = true;
        }
    return std::clamp(bars, kBarsMin, kWaveBarsMax);
}

QString insertBounce(Loop& loop, ClipPlace place, const QString& soundRef, const Waveform& waveform)
{
    if (!bouncePossible(loop, place) || soundRef.isEmpty()) return {};
    const int clip = findClip(loop, place);
    const std::optional<Loop> origin = clipFile(loop, place.channel, clip);
    if (!origin) return {};
    bool cutOff = false;
    const int bars = bounceBars(loop, place, waveform, &cutOff);
    LoopClip& c = loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)];

    Pattern wave;
    wave.name = freePatternName(loop, c.pattern + QStringLiteral(" bounce"));
    wave.art = PatternKind::Wave;
    wave.bars = bars;
    wave.wave.file = soundRef;
    wave.wave.referenceBpm = loop.bpm;  // WV7 a: das Tempo des Loops, Follow tempo aus
    wave.wave.followsTempo = false;
    if (cutOff) wave.wave.fadeOutMs = kBounceFadeMs;
    wave.wave.origin = Origin(*origin);

    // der Clip an seinem Ort: eine Wiederholung, keine Effekte, keine Expression (eingerechnet)
    const QString name = wave.name;
    c = LoopClip(name, c.startBar, 1);
    loop.pattern.push_back(std::move(wave));
    loop.sanitize();
    return name;
}

bool renewBounce(Loop& loop, const QString& wave, const Loop& source, ClipPlace place, const QString& soundRef,
                    const Waveform& waveform)
{
    Pattern* target = nullptr;
    for (Pattern& m : loop.pattern)
        if (m.name == wave && m.art == PatternKind::Wave) target = &m;
    const int clip = findClip(source, place);
    if (target == nullptr || clip < 0 || soundRef.isEmpty()) return false;
    const std::optional<Loop> origin = clipFile(source, place.channel, clip);
    if (!origin) return false;
    bool cutOff = false;
    const int bars = bounceBars(source, place, waveform, &cutOff);
    target->wave.file = soundRef;
    target->wave.origin = Origin(*origin);
    target->wave.fadeOutMs = cutOff ? kBounceFadeMs : 0.0;
    const bool longer = bars != target->bars;
    loop.sanitize();
    // die Laenge ueber den ueblichen Weg: Clips dahinter ruecken, wenn noetig
    return !longer || setPatternBars(loop, wave, bars);
}

bool hasSource(const Pattern& wave)
{
    return wave.art == PatternKind::Wave && originClip(wave) != nullptr;
}

bool sourceChanged(const Loop& loop, const Pattern& wave)
{
    if (!hasSource(wave)) return false;
    const Pattern& original = wave.wave.origin.clip().pattern.front();
    const Pattern* now = loop.findPattern(original.name);
    return now == nullptr || !(*now == original);
}

bool restoreSource(Loop& loop, ClipPlace place)
{
    const int clip = findClip(loop, place);
    if (clip < 0) return false;
    const LoopClip& now = loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)];
    const Pattern* wave = loop.findPattern(now.pattern);
    if (wave == nullptr || !hasSource(*wave)) return false;
    LoopClip original = *originClip(*wave);
    const Pattern originPattern = wave->wave.origin.clip().pattern.front();
    original.startBar = place.startBar;
    // das jetzige gleichnamige Muster, sonst das der Herkunft — erst pruefen, ob der Platz reicht
    const Pattern* present = loop.findPattern(originPattern.name);
    const int bars = (present != nullptr ? present->bars : originPattern.bars) * std::max(1, original.repeats);
    if (!isFree(loop, place.channel, place.startBar, bars, clip)) return false;
    if (present == nullptr) loop.pattern.push_back(originPattern);
    loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)] = std::move(original);
    loop.sanitize();
    return true;
}

}  // namespace lumi::loop
