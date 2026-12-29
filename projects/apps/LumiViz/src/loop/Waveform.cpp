/**
 * @file Waveform.cpp
 * @brief Loop: a clip as a waveform (stage 30a; the whole loop since 30c)
 */

#include "loop/Waveform.hpp"

#include "audio/Limiter.hpp"
#include "loop/SympatheticResonance.hpp"  // the windows of the clip in the whole loop (31e-2)
#include "loop/PedalPlan.hpp"  // seedBase (34m-10d-1)
#include "loop/StringPlan.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumi::loop
{

namespace
{

/// The name of the empty pattern that extends the pass — one that the loop does not have.
QString freeName(const Loop& loop)
{
    QString name = QStringLiteral("~tail");
    while (loop.findPattern(name) != nullptr) name += QLatin1Char('~');
    return name;
}

/// After `fromBar` room for the longest tail: a channel that is switched off counts in the
/// pass, a pattern without tracks makes no sound.
void makeRoomForTail(Loop& version, const Loop& model, int fromBar)
{
    // SPT-3: with a tempo lane by the slowest tempo — the tail then needs the most bars
    double bpm = model.bpm;
    for (const TempoPoint& p : model.tempo) bpm = std::min(bpm, p.bpm);
    const double msPerBar = 60000.0 / bpm * model.beatsPerBar;
    const int slot = static_cast<int>(std::ceil(kTailMaxMs / msPerBar)) + 1;
    Pattern empty;
    empty.name = freeName(version);
    empty.bars = 1;
    version.pattern.push_back(empty);
    Channel end;
    end.name = empty.name;
    end.on = false;
    end.clips = {LoopClip{empty.name, fromBar + slot, 1}};
    version.channels.push_back(std::move(end));
}

/// Compute and append `frames` samples from the set position, in blocks as in the
/// mixer. `advance` sees every block (start in frames, number of frames) and says whether to
/// continue.
template <typename Advance>
void computeBlocks(SoundGenerator& generator, std::int64_t frames, std::vector<float>& samples, Advance&& advance)
{
    samples.reserve(samples.size() + 2 * static_cast<std::size_t>(frames));
    std::int64_t computed = 0;
    while (computed < frames)
    {
        const int n = static_cast<int>(std::min<std::int64_t>(kEffectFrames, frames - computed));
        const std::size_t start = samples.size();
        samples.resize(start + 2 * static_cast<std::size_t>(n));
        generator.render(samples.data() + start, n);
        computed += n;
        if (!advance(start / 2, n)) return;
    }
}

/// Compute the clip (its lead and `clipFrames`) and its tail from `start`: the tail ends when the
/// sum stays below `kTailSilenceDb` for `kTailSilenceMs`, otherwise after
/// `kTailMaxMs`. false = cancelled.
bool computeWithTail(const std::shared_ptr<const Program>& program, std::int64_t start, Waveform& waveform,
                        const Progress& progress)
{
    const int rate = waveform.rate;
    const std::int64_t clipEnd = waveform.sound.lead + waveform.clipFrames;
    const std::int64_t maximum = clipEnd + std::int64_t{kTailMaxMs} * rate / 1000;
    const std::int64_t silenceFrames = std::int64_t{kTailSilenceMs} * rate / 1000;
    const float limit = static_cast<float>(std::pow(10.0, kTailSilenceDb / 20.0));

    SoundGenerator generator;
    generator.setProgram(program);
    generator.setPosition(start);
    std::int64_t silentSince = -1;  // since when everything after the end has been below the limit
    std::int64_t silent = -1;      // where the tail ends
    bool cancelled = false;
    computeBlocks(generator, maximum, waveform.sound.data, [&](std::size_t from, int n) {
        const float* values = waveform.sound.data.data() + 2 * from;
        for (int i = 0; i < n; ++i)
        {
            const auto frame = static_cast<std::int64_t>(from) + i;
            if (frame < clipEnd) continue;
            if (std::abs(values[2 * i]) < limit && std::abs(values[2 * i + 1]) < limit)
            {
                if (silentSince < 0) silentSince = frame;
                if (frame + 1 - silentSince >= silenceFrames)
                {
                    silent = silentSince;
                    return false;
                }
            }
            else
                silentSince = -1;
        }
        if (progress && !progress(static_cast<double>(from + n) / static_cast<double>(maximum)))
        {
            cancelled = true;
            return false;
        }
        return true;
    });
    if (cancelled) return false;
    waveform.tailTruncated = silent < 0;
    waveform.sound.data.resize(2 * static_cast<std::size_t>(silent < 0 ? maximum : silent));
    return true;
}

/// Apply the limiter of the loop over everything, as in the panel (27e-3). It delays by
/// `delayFrames()`: this many frames of silence are added at the end, the same number is dropped at the front.
void limitPeaks(std::vector<float>& samples, int rate, std::size_t postRoll = 0)
{
    MasterLimiter limiter(rate);
    const std::size_t delay = limiter.delayFrames();
    const std::size_t frames = samples.size() / 2;
    if (postRoll < delay) samples.resize(samples.size() + 2 * (delay - postRoll), 0.0f);
    limiter.process(samples.data(), samples.size() / 2);
    samples.erase(samples.begin(), samples.begin() + static_cast<std::ptrdiff_t>(2 * delay));
    samples.resize(2 * (frames - postRoll));
}

}  // namespace

std::optional<Loop> clipVersion(const Loop& loop, ClipPlace place, const InstrumentLookup& strings)
{
    const int nr = findClip(loop, place);
    if (nr < 0) return std::nullopt;
    const Channel& channel = loop.channels[static_cast<std::size_t>(place.channel)];
    LoopClip clip = channel.clips[static_cast<std::size_t>(nr)];
    const Pattern* pattern = loop.findPattern(clip.pattern);
    if (pattern == nullptr || loop.bpm <= 0.0) return std::nullopt;
    // FZ8 a (S259): the tones of its strings as they lie in the whole loop — alone, the strings would ring across the seam
    // of the pass and beyond the strokes of the other clips in the channel
    if (strings && !clip.stringsInLoop)
    {
        std::vector<ClipTones> tones = tonesInChannel(loop, static_cast<std::size_t>(place.channel), strings);
        if (static_cast<std::size_t>(nr) < tones.size() && !tones[static_cast<std::size_t>(nr)].empty())
            clip.stringsInLoop = std::make_shared<const ClipTones>(std::move(tones[static_cast<std::size_t>(nr)]));
    }
    // 34m-10d-1 (SA1 a), like FZ8 a: the base of the seed from the whole loop — the version sets id and start anew
    if (!clip.seedInLoop) clip.seedInLoop = seedBase(channel.id, clip.startBar);
    // 31e-2 (MS1 a), like FZ8 a: the windows of the sympathetic resonance that start with a tone of this clip in the
    // whole loop
    if (strings && !clip.sympatheticResonanceInLoop)
    {
        std::vector<std::pair<QString, std::int64_t>> window;
        for (const PlannedSympatheticResonance& g : sympatheticResonanceInChannel(loop, static_cast<std::size_t>(place.channel), strings))
            if (g.clip == static_cast<std::size_t>(nr)) window.emplace_back(g.name, g.bar);
        if (!window.empty()) clip.sympatheticResonanceInLoop = std::make_shared<const std::vector<std::pair<QString, std::int64_t>>>(std::move(window));
    }

    Loop version = loop;
    version.loudness = 1.0;  // after the effects, stays live (WX5 a)
    version.pattern = {*pattern};
    Channel own = channel;
    own.on = true;
    own.gainDb = 0.0;  // the fader stays live (F3 a)
    own.clips = {clip};
    version.channels = {std::move(own)};
    // Stage 15l (WV5 a): the channels that its effect blocks name as control signals are included,
    // switched off — they control but do not sound; their patterns come along
    for (const int source : controlSources(loop, place.channel, clip))
    {
        Channel named = loop.channels[static_cast<std::size_t>(source)];
        named.on = false;
        named.gainDb = 0.0;  // tapped before the fader: it does not count
        for (const LoopClip& c : named.clips)
            if (version.findPattern(c.pattern) == nullptr)
                if (const Pattern* m = loop.findPattern(c.pattern)) version.pattern.push_back(*m);
        version.channels.push_back(std::move(named));
    }
    makeRoomForTail(version, loop, clip.startBar + loop.clipBars(clip));
    return version;
}

std::optional<Waveform> computeClip(const Loop& loop, ClipPlace place, int rate, std::shared_ptr<const Sounds> sounds,
                                     const InstrumentLookup& strings, const Progress& progress, ClipStart start)
{
    const std::optional<Loop> version = clipVersion(loop, place, strings);
    if (!version || rate <= 0) return std::nullopt;
    const LoopClip& clip = version->channels.front().clips.front();
    const std::shared_ptr<const Program> program = buildProgram(*version, rate, std::move(sounds), strings);
    const double perBar = version->stepsPerBar();
    // the same position as live: the clip stays at its bar — SPT-3 via the tempo map, without a
    // tempo lane `bar * perBar * stepFrames`
    const TempoMap axis = version->timeline();
    std::int64_t from = std::llround(axis.frameAt(clip.startBar * perBar, rate));
    const std::int64_t end = std::llround(axis.frameAt((clip.startBar + version->clipBars(clip)) * perBar, rate));

    Waveform waveform;
    waveform.rate = rate;
    waveform.clipFrames = end - from;
    if (start == ClipStart::WithLead)
        for (const Voice& voice : program->procedure.voices) waveform.sound.lead = std::max(waveform.sound.lead, voice.lead);
    // the second pass, whose first beat has its lead whole — before sample 0 nothing plays
    if (waveform.sound.lead > 0) from += program->procedure.passFrames - waveform.sound.lead;
    if (!computeWithTail(program, from, waveform, progress)) return std::nullopt;
    if (progress) (void)progress(1.0);
    return waveform;
}

std::optional<Loop> loopVersion(const Loop& loop, int passes)
{
    if (loop.bpm <= 0.0) return std::nullopt;
    const bool clips = std::any_of(loop.channels.begin(), loop.channels.end(), [](const Channel& k) { return !k.clips.empty(); });
    if (!clips) return std::nullopt;
    const int times = std::clamp(passes, 1, kPassesMax);
    const int bars = loop.passBars();
    Loop version = loop;
    // SPT-3 (TP1-6 a): every pass plays the tempo lane from the beginning
    version.tempo = tempoForPasses(loop.tempo, loop.bpm, loop.stepsPerBeat,
                                         static_cast<double>(bars) * loop.stepsPerBar(), times);
    for (Channel& channel : version.channels)
    {
        const std::vector<LoopClip> single = channel.clips;
        for (int round = 1; round < times; ++round)
            for (LoopClip clip : single)
            {
                clip.startBar += round * bars;
                channel.clips.push_back(std::move(clip));
            }
    }
    makeRoomForTail(version, loop, times * bars);
    return version;
}

QStringList loopSoundNames(const Loop& loop, LoopEnd end, int passes, const InstrumentLookup& strings)
{
    if (end == LoopEnd::Seamless) return loop.soundNames(strings);
    const std::optional<Loop> version = loopVersion(loop, passes);
    return version ? version->soundNames(strings) : QStringList{};
}

std::optional<Waveform> computeLoop(const Loop& loop, LoopEnd end, int passes, int rate,
                                     std::shared_ptr<const Sounds> sounds, const InstrumentLookup& strings,
                                     const Progress& progress)
{
    if (rate <= 0) return std::nullopt;
    const int times = std::clamp(passes, 1, kPassesMax);
    Waveform waveform;
    waveform.rate = rate;

    if (end == LoopEnd::Tail)
    {
        const std::optional<Loop> version = loopVersion(loop, times);
        if (!version) return std::nullopt;
        const std::shared_ptr<const Program> program = buildProgram(*version, rate, std::move(sounds), strings);
        waveform.clipFrames =
            std::llround(version->timeline().frameAt(static_cast<double>(times * loop.passSteps()), rate));
        if (!computeWithTail(program, 0, waveform, progress)) return std::nullopt;
        if (loop.limiter) limitPeaks(waveform.sound.data, rate);
        if (progress) (void)progress(1.0);
        return waveform;
    }

    // seamless: the first pass gives effects and limiter their memory and is dropped
    const std::shared_ptr<const Program> program = buildProgram(loop, rate, std::move(sounds), strings);
    const std::int64_t pass = program->procedure.passFrames;
    if (pass <= 0) return std::nullopt;
    const std::size_t delay = loop.limiter ? MasterLimiter(rate).delayFrames() : 0;
    const std::int64_t all = pass * (times + 1) + static_cast<std::int64_t>(delay);
    SoundGenerator generator;
    generator.setProgram(program);
    generator.setPosition(0);
    bool cancelled = false;
    computeBlocks(generator, all, waveform.sound.data, [&](std::size_t from, int n) {
        if (progress && !progress(static_cast<double>(from + n) / static_cast<double>(all)))
        {
            cancelled = true;
            return false;
        }
        return true;
    });
    if (cancelled) return std::nullopt;
    if (loop.limiter) limitPeaks(waveform.sound.data, rate, delay);
    waveform.sound.data.erase(waveform.sound.data.begin(), waveform.sound.data.begin() + 2 * pass);
    waveform.clipFrames = pass * times;
    waveform.sound.data.resize(2 * static_cast<std::size_t>(waveform.clipFrames));
    if (progress) (void)progress(1.0);
    return waveform;
}

std::optional<Waveform> computeExcerpt(const Loop& loop, double offsetMs, double lengthMs, int rate,
                                           std::shared_ptr<const Sounds> sounds, const InstrumentLookup& strings,
                                           const Progress& progress)
{
    if (rate <= 0) return std::nullopt;
    const std::shared_ptr<const Program> program = buildProgram(loop, rate, std::move(sounds), strings);
    const std::int64_t pass = program->procedure.passFrames;
    const auto frames = static_cast<std::int64_t>(std::llround(lengthMs * rate / 1000.0));
    if (pass <= 0 || frames <= 0) return std::nullopt;
    // like the audio routing: the position in the pass, it repeats
    const double passMs = 1000.0 * static_cast<double>(pass) / rate;
    double rest = std::fmod(offsetMs, passMs);
    if (rest < 0.0) rest += passMs;

    Waveform waveform;
    waveform.rate = rate;
    waveform.clipFrames = frames;
    SoundGenerator generator;
    generator.setProgram(program);
    generator.setPosition(std::llround(rest * rate / 1000.0));
    bool cancelled = false;
    computeBlocks(generator, frames, waveform.sound.data, [&](std::size_t from, int n) {
        if (progress && !progress(static_cast<double>(from + n) / static_cast<double>(frames)))
        {
            cancelled = true;
            return false;
        }
        return true;
    });
    if (cancelled) return std::nullopt;
    if (progress) (void)progress(1.0);
    return waveform;
}

}  // namespace lumi::loop
