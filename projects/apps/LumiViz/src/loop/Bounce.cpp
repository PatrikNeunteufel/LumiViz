/**
 * @file Bounce.cpp
 * @brief Loop: *Bounce to wave clip* — change and check the loop (stage 15k-2, S170)
 */

#include "loop/Bounce.hpp"

#include "loop/Exchange.hpp"  // clipFile

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

/// "<prefix>", otherwise "<prefix> 2", "<prefix> 3" … — the first name the loop does not have.
QString freePatternName(const Loop& loop, const QString& prefix)
{
    if (loop.findPattern(prefix) == nullptr) return prefix;
    for (int n = 2;; ++n)
    {
        const QString name = prefix + QLatin1Char(' ') + QString::number(n);
        if (loop.findPattern(name) == nullptr) return name;
    }
}

/// So much of the waveform lies before the first beat, s (36-9d).
double leadSeconds(const Waveform& waveform)
{
    return waveform.rate > 0 ? static_cast<double>(waveform.sound.lead) / waveform.rate : 0.0;
}

/// The original clip of the origin (from bar 0) and its pattern; nullptr = no origin.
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
    return m != nullptr && m->kind != PatternKind::Wave;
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
    // SPT-3: the bars the waveform needs from the clip on; without a tempo lane seconds divided by bar length
    const double neededBars =
        waveform.rate > 0 ? loop.barsForSeconds(c.startBar, static_cast<double>(waveform.sound.frames()) / waveform.rate - leadSeconds(waveform)) : 0.0;
    if (neededBars > 0.0) bars = std::max(clipBars, static_cast<int>(std::ceil(neededBars - 1e-9)));
    // at most up to the start of the next clip in the channel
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
    wave.kind = PatternKind::Wave;
    wave.bars = bars;
    wave.wave.file = soundRef;
    wave.wave.leadS = leadSeconds(waveform);
    wave.wave.referenceBpm = loop.bpm;  // WV7 a: the tempo of the loop, Follow tempo off
    wave.wave.followsTempo = false;
    if (cutOff) wave.wave.fadeOutMs = kBounceFadeMs;
    wave.wave.origin = Origin(*origin);

    // the clip in its place: one repeat, no effects, no expression (included in the computation)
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
        if (m.name == wave && m.kind == PatternKind::Wave) target = &m;
    const int clip = findClip(source, place);
    if (target == nullptr || clip < 0 || soundRef.isEmpty()) return false;
    const std::optional<Loop> origin = clipFile(source, place.channel, clip);
    if (!origin) return false;
    bool cutOff = false;
    const int bars = bounceBars(source, place, waveform, &cutOff);
    target->wave.file = soundRef;
    target->wave.leadS = leadSeconds(waveform);
    target->wave.origin = Origin(*origin);
    target->wave.fadeOutMs = cutOff ? kBounceFadeMs : 0.0;
    const bool longer = bars != target->bars;
    loop.sanitize();
    // the length in the usual way: clips behind it move if necessary
    return !longer || setPatternBars(loop, wave, bars);
}

bool hasSource(const Pattern& wave)
{
    return wave.kind == PatternKind::Wave && originClip(wave) != nullptr;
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
    // the current pattern of the same name, otherwise that of the origin — first check whether there is enough room
    const Pattern* present = loop.findPattern(originPattern.name);
    const int bars = (present != nullptr ? present->bars : originPattern.bars) * std::max(1, original.repeats);
    if (!isFree(loop, place.channel, place.startBar, bars, clip)) return false;
    if (present == nullptr) loop.pattern.push_back(originPattern);
    loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(clip)] = std::move(original);
    loop.sanitize();
    return true;
}

}  // namespace lumi::loop
