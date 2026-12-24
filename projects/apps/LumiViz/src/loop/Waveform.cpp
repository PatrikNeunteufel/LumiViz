/**
 * @file Wellenform.cpp
 * @brief Loop: ein Clip als Wellenform (Stufe 30a; der ganze Loop seit 30c)
 */

#include "loop/Waveform.hpp"

#include "audio/Limiter.hpp"
#include "loop/SympatheticResonance.hpp"  // die Fenster des Clips im ganzen Loop (31e-2)
#include "loop/PedalPlan.hpp"  // saatGrund (34m-10d-1)
#include "loop/StringPlan.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace lumi::loop
{

namespace
{

/// Der Name des leeren Musters, das den Durchlauf verlaengert — eines, das der Loop nicht hat.
QString freeName(const Loop& loop)
{
    QString name = QStringLiteral("~tail");
    while (loop.findPattern(name) != nullptr) name += QLatin1Char('~');
    return name;
}

/// Hinter `abTakt` Platz fuer den laengsten Nachklang: ein ausgeschalteter Kanal zaehlt beim
/// Durchlauf mit, ein Muster ohne Spuren klingt nicht.
void makeRoomForTail(Loop& version, const Loop& model, int fromBar)
{
    // SPT-3: mit Tempo-Spur nach dem langsamsten Tempo — der Nachklang braucht dann die meisten Takte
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
    end.an = false;
    end.clips = {LoopClip{empty.name, fromBar + slot, 1}};
    version.channels.push_back(std::move(end));
}

/// `frames` Abtastwerte ab der gesetzten Stelle rechnen und anhaengen, in Bloecken wie im
/// Mixer. `weiter` sieht jeden Block (Anfang in Frames, Zahl der Frames) und sagt, ob es
/// weitergeht.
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

/// Ab `anfang` den Clip (`clipFrames`) und seinen Nachklang rechnen: er endet, wenn die
/// Summe `kNachklangStilleMs` lang unter `kNachklangStilleDb` bleibt, sonst nach
/// `kNachklangHoechstensMs`. false = abgebrochen.
bool computeWithTail(const std::shared_ptr<const Program>& program, std::int64_t start, Waveform& waveform,
                        const Progress& progress)
{
    const int rate = waveform.rate;
    const std::int64_t maximum = waveform.clipFrames + std::int64_t{kTailMaxMs} * rate / 1000;
    const std::int64_t silenceFrames = std::int64_t{kTailSilenceMs} * rate / 1000;
    const float limit = static_cast<float>(std::pow(10.0, kTailSilenceDb / 20.0));

    SoundGenerator generator;
    generator.setProgram(program);
    generator.setPosition(start);
    std::int64_t silentSince = -1;  // seit wann hinter dem Ende alles unter der Grenze liegt
    std::int64_t still = -1;      // wo der Nachklang endet
    bool cancelled = false;
    computeBlocks(generator, maximum, waveform.sound.data, [&](std::size_t ab, int n) {
        const float* values = waveform.sound.data.data() + 2 * ab;
        for (int i = 0; i < n; ++i)
        {
            const auto frame = static_cast<std::int64_t>(ab) + i;
            if (frame < waveform.clipFrames) continue;
            if (std::abs(values[2 * i]) < limit && std::abs(values[2 * i + 1]) < limit)
            {
                if (silentSince < 0) silentSince = frame;
                if (frame + 1 - silentSince >= silenceFrames)
                {
                    still = silentSince;
                    return false;
                }
            }
            else
                silentSince = -1;
        }
        if (progress && !progress(static_cast<double>(ab + n) / static_cast<double>(maximum)))
        {
            cancelled = true;
            return false;
        }
        return true;
    });
    if (cancelled) return false;
    waveform.tailTruncated = still < 0;
    waveform.sound.data.resize(2 * static_cast<std::size_t>(still < 0 ? maximum : still));
    return true;
}

/// Den Limiter des Loops ueber alles legen, wie im Panel (27e-3). Er verzoegert um
/// `verzoegerungFrames()`: so viele Frames Stille kommen hinten dazu, vorn fallen so viele weg.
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
    // FZ8 a (S259): die Toene seiner Saiten, wie sie im ganzen Loop liegen — allein klaengen die Saiten ueber die Naht
    // des Durchlaufs und ueber die Anschlaege der anderen Clips im Kanal hinaus
    if (strings && !clip.stringsInLoop)
    {
        std::vector<ClipTones> tones = tonesInChannel(loop, static_cast<std::size_t>(place.channel), strings);
        if (static_cast<std::size_t>(nr) < tones.size() && !tones[static_cast<std::size_t>(nr)].empty())
            clip.stringsInLoop = std::make_shared<const ClipTones>(std::move(tones[static_cast<std::size_t>(nr)]));
    }
    // 34m-10d-1 (SA1 a), wie FZ8 a: der Grund der Saat aus dem ganzen Loop — die Fassung setzt Kennung und Anfang neu
    if (!clip.seedInLoop) clip.seedInLoop = seedBase(channel.id, clip.startBar);
    // 31e-2 (MS1 a), wie FZ8 a: die Fenster des Mitschwingens, die im ganzen Loop mit einem Ton dieses Clips beginnen
    if (strings && !clip.sympatheticResonanceInLoop)
    {
        std::vector<std::pair<QString, std::int64_t>> window;
        for (const PlannedSympatheticResonance& g : sympatheticResonanceInChannel(loop, static_cast<std::size_t>(place.channel), strings))
            if (g.clip == static_cast<std::size_t>(nr)) window.emplace_back(g.name, g.bar);
        if (!window.empty()) clip.sympatheticResonanceInLoop = std::make_shared<const std::vector<std::pair<QString, std::int64_t>>>(std::move(window));
    }

    Loop version = loop;
    version.loudness = 1.0;  // nach den Effekten, bleibt live (WX5 a)
    version.pattern = {*pattern};
    Channel own = channel;
    own.an = true;
    own.gainDb = 0.0;  // der Fader bleibt live (F3 a)
    own.clips = {clip};
    version.channels = {std::move(own)};
    // Stufe 15l (WV5 a): die Kanaele, die seine Bausteine als Steuersignal nennen, ausgeschaltet
    // dabei — sie steuern, klingen aber nicht; ihre Muster kommen mit
    for (const int source : controlSources(loop, place.channel, clip))
    {
        Channel named = loop.channels[static_cast<std::size_t>(source)];
        named.an = false;
        named.gainDb = 0.0;  // abgegriffen vor dem Fader: er zaehlt nicht
        for (const LoopClip& c : named.clips)
            if (version.findPattern(c.pattern) == nullptr)
                if (const Pattern* m = loop.findPattern(c.pattern)) version.pattern.push_back(*m);
        version.channels.push_back(std::move(named));
    }
    makeRoomForTail(version, loop, clip.startBar + loop.clipBars(clip));
    return version;
}

std::optional<Waveform> computeClip(const Loop& loop, ClipPlace place, int rate, std::shared_ptr<const Sounds> sounds,
                                     const InstrumentLookup& strings, const Progress& progress)
{
    const std::optional<Loop> version = clipVersion(loop, place, strings);
    if (!version || rate <= 0) return std::nullopt;
    const LoopClip& clip = version->channels.front().clips.front();
    const std::shared_ptr<const Program> program = buildProgram(*version, rate, std::move(sounds), strings);
    const double perBar = version->stepsPerBar();
    // dieselbe Stelle wie live: der Clip bleibt an seinem Takt — SPT-3 ueber die Tempoachse, ohne
    // Tempo-Spur `takt * jeTakt * schrittFrames`
    const TempoMap axis = version->timeline();
    const std::int64_t start = std::llround(axis.frameAt(clip.startBar * perBar, rate));
    const std::int64_t end = std::llround(axis.frameAt((clip.startBar + version->clipBars(clip)) * perBar, rate));

    Waveform waveform;
    waveform.rate = rate;
    waveform.clipFrames = end - start;
    if (!computeWithTail(program, start, waveform, progress)) return std::nullopt;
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
    // SPT-3 (TP1-6 a): jeder Durchlauf spielt die Tempo-Spur von vorn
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

    // nahtlos: der erste Durchlauf gibt Effekten und Limiter ihr Gedaechtnis und faellt weg
    const std::shared_ptr<const Program> program = buildProgram(loop, rate, std::move(sounds), strings);
    const std::int64_t pass = program->procedure.passFrames;
    if (pass <= 0) return std::nullopt;
    const std::size_t delay = loop.limiter ? MasterLimiter(rate).delayFrames() : 0;
    const std::int64_t all = pass * (times + 1) + static_cast<std::int64_t>(delay);
    SoundGenerator generator;
    generator.setProgram(program);
    generator.setPosition(0);
    bool cancelled = false;
    computeBlocks(generator, all, waveform.sound.data, [&](std::size_t ab, int n) {
        if (progress && !progress(static_cast<double>(ab + n) / static_cast<double>(all)))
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
    // wie die Tonfuehrung: die Stelle im Durchlauf, er wiederholt sich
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
    computeBlocks(generator, frames, waveform.sound.data, [&](std::size_t ab, int n) {
        if (progress && !progress(static_cast<double>(ab + n) / static_cast<double>(frames)))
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
