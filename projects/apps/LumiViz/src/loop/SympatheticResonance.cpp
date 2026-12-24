/**
 * @file SympatheticResonance.cpp
 * @brief Loop: the sympathetic resonance of the undamped strings of the grand piano as a sound per pedal window (31e-2,
 *        MS1 a, MS2 a)
 */

#include "loop/SympatheticResonance.hpp"

#include "loop/Soundboard.hpp"
#include "loop/Once.hpp"
#include "loop/Instrument.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ToneCache.hpp"

#include "InstrumentCore/Strike.hpp"     // velocityRemainder
#include "InstrumentCore/Checksum.hpp"   // the fingerprint of the model
#include "InstrumentCore/Resampler.hpp"     // 6 kHz there and back
#include "InstrumentModels/hammer/HammerCore.hpp"

#include <QStringList>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <map>
#include <tuple>

namespace lumi::loop
{

namespace
{

namespace km = core_models::hammer;

constexpr int kRate = km::kSympatheticRate;
constexpr int kKeyCount = km::kKeyMax - km::kKeyMin + 1;
const QString kPrefix = QStringLiteral("mit:");
const QString kVersion = QStringLiteral("1");
/// The force of a tone can be this much longer than estimated (rounding and resampler), s.
constexpr double kForceMarginS = 0.05;

/// The force of a tone most recently on this thread (`storeForce`) — in case the tone cache discards it right away.
thread_local std::shared_ptr<const Sound> t_lastForce;
/// The fingerprint of the instrument this thread is currently computing (`ForceFingerprintOnThread`); nullptr = build
/// it per tone.
thread_local const QByteArray* t_fingerprint = nullptr;

QString forceKey(const QString& tone, int rate, const QByteArray& fingerprint)
{
    return QStringLiteral("kraft|") + toneKey(tone, rate, fingerprint);
}

/// Merge stretches (sorted, without overlap): where two overlap, the higher damper step applies (S306), neighbours of the
/// same step become one.
std::vector<km::OpenStretch> merge(const std::vector<km::OpenStretch>& s)
{
    struct Rim
    {
        std::int64_t bar = 0;
        int velocityLevel = 0;
        int add = 0;
    };
    std::vector<Rim> edges;
    edges.reserve(2 * s.size());
    for (const km::OpenStretch& x : s)
    {
        if (x.to <= x.from || x.velocityLevel <= 0) continue;
        edges.push_back({x.from, std::min(x.velocityLevel, core_models::kDamperSteps), 1});
        edges.push_back({x.to, std::min(x.velocityLevel, core_models::kDamperSteps), -1});
    }
    std::sort(edges.begin(), edges.end(), [](const Rim& a, const Rim& b) { return a.bar < b.bar; });
    std::vector<km::OpenStretch> out;
    std::array<int, core_models::kDamperSteps + 1> open{};  // this many stretches currently lie on each step
    for (std::size_t i = 0; i < edges.size();)
    {
        const std::int64_t from = edges[i].bar;
        for (; i < edges.size() && edges[i].bar == from; ++i) open[static_cast<std::size_t>(edges[i].velocityLevel)] += edges[i].add;
        if (i == edges.size()) break;
        int velocityLevel = core_models::kDamperSteps;
        while (velocityLevel > 0 && open[static_cast<std::size_t>(velocityLevel)] == 0) --velocityLevel;
        if (velocityLevel == 0) continue;
        if (!out.empty() && out.back().to == from && out.back().velocityLevel == velocityLevel)
            out.back().to = edges[i].bar;
        else
            out.push_back({from, edges[i].bar, velocityLevel});
    }
    return out;
}

}  // namespace

bool isSympatheticSound(const QString& sound)
{
    return sound.startsWith(kPrefix);
}

QString sympatheticSound(const SympatheticWindow& window)
{
    // mit:1|<instrument>|<end>|[B<in>;<out from>;<out>|]T<from>;<to>;<factor>;<tone>|…|O<key>:<from>-<to>[s<step>],…|…  (samples at 6 kHz;
    // s: half pressed, S306)
    QStringList parts;
    parts << kPrefix + kVersion << window.instrument << QString::number(window.end);
    if (window.fadeIn > 0 || window.fadeOut > 0)
        parts << QStringLiteral("B%1;%2;%3").arg(window.fadeIn).arg(window.fadeOutFrom).arg(window.fadeOut);
    for (const SympatheticTone& t : window.tones)
        parts << QStringLiteral("T%1;%2;%3;%4").arg(t.from).arg(t.to).arg(QString::number(t.factor, 'g', 9), t.tone);
    for (const auto& [key, stretches] : window.open)
    {
        QStringList s;
        for (const km::OpenStretch& x : stretches)
            s << QStringLiteral("%1-%2").arg(x.from).arg(x.to) + (x.velocityLevel < core_models::kDamperSteps ? QStringLiteral("s%1").arg(x.velocityLevel) : QString());
        parts << QStringLiteral("O%1:").arg(key) + s.join(QLatin1Char(','));
    }
    return parts.join(QLatin1Char('|'));
}

bool parseSympatheticSound(const QString& sound, SympatheticWindow& window)
{
    if (!isSympatheticSound(sound)) return false;
    const QStringList parts = sound.split(QLatin1Char('|'));
    if (parts.size() < 3 || parts[0] != kPrefix + kVersion) return false;
    SympatheticWindow f;
    f.instrument = parts[1];
    bool good = false;
    f.end = parts[2].toLongLong(&good);
    if (!good || f.instrument.isEmpty()) return false;
    for (qsizetype i = 3; i < parts.size(); ++i)
    {
        const QString& t = parts[i];
        if (t.startsWith(QLatin1Char('B')))
        {
            const QStringList x = t.mid(1).split(QLatin1Char(';'));
            if (x.size() != 3) return false;
            bool a = false, b = false, d = false;
            f.fadeIn = x[0].toLongLong(&a);
            f.fadeOutFrom = x[1].toLongLong(&b);
            f.fadeOut = x[2].toLongLong(&d);
            if (!a || !b || !d) return false;
        }
        else if (t.startsWith(QLatin1Char('T')))
        {
            const QStringList x = t.mid(1).split(QLatin1Char(';'));
            if (x.size() < 4) return false;
            SympatheticTone tone;
            bool a = false, b = false, c = false;
            tone.from = x[0].toLongLong(&a);
            tone.to = x[1].toLongLong(&b);
            tone.factor = x[2].toDouble(&c);
            tone.tone = x.mid(3).join(QLatin1Char(';'));  // a name with ';' stays whole
            if (!a || !b || !c) return false;
            f.tones.push_back(std::move(tone));
        }
        else if (t.startsWith(QLatin1Char('O')))
        {
            const qsizetype doubled = t.indexOf(QLatin1Char(':'));
            if (doubled < 0) return false;
            bool a = false;
            const int key = t.mid(1, doubled - 1).toInt(&a);
            if (!a) return false;
            std::vector<km::OpenStretch> stretches;
            for (const QString& s : t.mid(doubled + 1).split(QLatin1Char(','), Qt::SkipEmptyParts))
            {
                const qsizetype tick = s.indexOf(QLatin1Char('-'));
                if (tick <= 0) return false;
                bool v = false, w = false, u = true;
                const qsizetype velocityLevelFrom = s.indexOf(QLatin1Char('s'), tick);
                km::OpenStretch x{s.left(tick).toLongLong(&v), s.mid(tick + 1, velocityLevelFrom < 0 ? -1 : velocityLevelFrom - tick - 1).toLongLong(&w)};
                if (velocityLevelFrom >= 0) x.velocityLevel = s.mid(velocityLevelFrom + 1).toInt(&u);
                if (!v || !w || !u || x.velocityLevel < 1 || x.velocityLevel > core_models::kDamperSteps) return false;
                stretches.push_back(x);
            }
            f.open.emplace_back(key, std::move(stretches));
        }
        else
            return false;
    }
    window = std::move(f);
    return true;
}

int sympatheticLayer(const Instrument& instrument)
{
    for (std::size_t i = 0; i < instrument.layers.size(); ++i)
    {
        const Layer& s = instrument.layers[i];
        if (!s.on || !isCoreLayer(s) || s.coreName != QLatin1String(km::kCoreName) || s.bodyRef.isEmpty()) continue;
        if (soundboardOf(s.bodyRef) == nullptr) continue;  // "Body not found": the tone sounds without a soundboard,
                                                           // hence also without sympathetic resonance
        return static_cast<int>(i);
    }
    return -1;
}

km::SympatheticBody sympatheticBodyFrom(const SoundboardInSound& noiseFloor)
{
    km::SympatheticBody k;
    // only the main bridge: the grand piano has one point per key (GZ12 a: a second bridge carries the same keys once more)
    std::vector<std::size_t> mainEntries;
    for (std::size_t p = 0; p < noiseFloor.body.bridgeKeys.size(); ++p)
        if (noiseFloor.body.bridgeOf(p) == 0) mainEntries.push_back(p);
    for (const std::size_t p : mainEntries) k.bridgeKeys.push_back(noiseFloor.body.bridgeKeys[p]);
    k.modes.reserve(noiseFloor.body.modes.size());
    for (const body::ModeInBody& m : noiseFloor.body.modes)
    {
        km::SympatheticBody::Mode mode;
        mode.hz = m.frequencyHz;
        mode.loss = m.lossFactor;
        mode.shape.reserve(mainEntries.size());
        for (const std::size_t p : mainEntries) mode.shape.push_back(m.verticalAt(p));
        const auto listeningPoint = [&](int h) {
            return h >= 0 && static_cast<std::size_t>(h) < m.radiation.size() ? m.radiation[static_cast<std::size_t>(h)] : std::complex<double>{};
        };
        mode.radiation = {listeningPoint(noiseFloor.left), listeningPoint(noiseFloor.right)};
        k.modes.push_back(std::move(mode));
    }
    return k;
}

std::shared_ptr<const km::SympatheticResonance> sympatheticModelFor(const Layer& layer)
{
    if (!layer.on || !isCoreLayer(layer) || layer.coreName != QLatin1String(km::kCoreName) || layer.bodyRef.isEmpty())
        return nullptr;
    const std::shared_ptr<const SoundboardInSound> noiseFloor = soundboardFor(layer);  // 31i-8: the strung one
    if (noiseFloor == nullptr) return nullptr;
    // remembered under the fingerprint of the values and of the body (like `toneCoreFor`)
    core_models::Sha256 sha;
    sha.add(layer.coreName.toStdString() + "\n");
    for (const auto& [name, value] : layer.coreValues.fields) sha.add(name + " " + core_models::valueAsText(value) + "\n");
    sha.add("body " + noiseFloor->fingerprint.toStdString() + "\n");
    const std::string fingerprint = sha.finish();
    static OncePer<std::string, km::SympatheticResonance> remembered(64);
    return remembered.fetch(fingerprint, [&]() -> std::shared_ptr<const km::SympatheticResonance> {
        const std::shared_ptr<const core_models::ToneCore> toneCore = toneCoreFor(layer);
        const auto* hammer = dynamic_cast<const km::HammerCore*>(toneCore.get());
        if (hammer == nullptr) return nullptr;
        return std::make_shared<const km::SympatheticResonance>(hammer->stringIndex(), hammer->pedals().undampedFrom, sympatheticBodyFrom(*noiseFloor),
                                                        km::kSympatheticRate, km::kSympatheticLimitHz, true, noiseFloor->bridge.get());
    });
}

std::optional<SympatheticInfo> sympatheticInfo(const Instrument& instrument)
{
    const int slot = sympatheticLayer(instrument);
    if (slot < 0) return std::nullopt;
    const Layer& s = instrument.layers[static_cast<std::size_t>(slot)];
    SympatheticInfo a;
    a.model = sympatheticModelFor(s);
    a.toneCore = toneCoreFor(s);
    if (a.model == nullptr || a.toneCore == nullptr) return std::nullopt;
    a.offset = std::clamp(s.offsetSemitones, -24, 24);
    a.onsetMs = std::clamp(s.onsetMs, 0.0, 1000.0);
    return a;
}

// --- the planning --------------------------------------------------------------------------------------------------

std::vector<PlannedSympatheticResonance> sympatheticResonanceInChannel(const Loop& loop, std::size_t channelIndex, const InstrumentLookup& strings,
                                                       const Frozen& frozen, double horizonDb,
                                                       double maxS)
{
    std::vector<PlannedSympatheticResonance> plan;
    if (!strings || channelIndex >= loop.channels.size() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return plan;
    const Channel& channel = loop.channels[channelIndex];
    // the version of a clip (FZ8 a): its windows as they lie in the whole loop
    if (std::any_of(channel.clips.begin(), channel.clips.end(), [](const LoopClip& c) { return c.sympatheticResonanceInLoop != nullptr; }))
    {
        for (std::size_t c = 0; c < channel.clips.size(); ++c)
            if (channel.clips[c].sympatheticResonanceInLoop)
                for (const auto& [name, bar] : *channel.clips[c].sympatheticResonanceInLoop) plan.push_back({name, bar, c});
        return plan;
    }
    const TempoMap axis = loop.timeline();
    const int perBar = loop.stepsPerBar();
    const auto barAt = [&](double step) { return axis.frameAt(step, kRate); };
    const std::int64_t pass = std::llround(barAt(static_cast<double>(loop.passSteps())));
    if (pass <= 0) return plan;

    struct Entry
    {
        QString tone;
        std::int64_t bar = 0;
        std::int64_t forceUntil = 0;  ///< how long its force acts (estimated, with a margin)
        double factor = 1.0;
        std::size_t clip = 0;
        QString voice;  ///< pattern and tone: who cuts it (like `plane`)
    };
    struct Group
    {
        QString instrument;
        SympatheticInfo info;
        std::vector<Entry> tones;
        std::vector<km::OpenStretch> pedal;
        std::vector<std::vector<km::OpenStretch>> held = std::vector<std::vector<km::OpenStretch>>(kKeyCount);
    };
    std::vector<Group> groups;

    for (std::size_t clipNr = 0; clipNr < channel.clips.size(); ++clipNr)
    {
        // a frozen clip counts too: its tones excite the strings as when live (its own windows are carried by the
        // waveform, they are dropped below)
        const LoopClip& clip = channel.clips[clipNr];
        const Pattern* pattern = loop.findPattern(clip.pattern);
        if (pattern == nullptr || pattern->kind != PatternKind::Instrument || pattern->muted) continue;
        const InstrumentInfo info = strings(pattern->instrument);
        if (!info.sympatheticResonance || info.sympatheticResonance->model == nullptr || info.strings.isStringInstrument()) continue;
        auto group = std::find_if(groups.begin(), groups.end(), [&](const Group& g) { return g.instrument == pattern->instrument; });
        if (group == groups.end())
        {
            groups.push_back({pattern->instrument, *info.sympatheticResonance, {}, {}});
            group = std::prev(groups.end());
        }
        const SympatheticInfo& ma = group->info;
        const int undampedFrom = ma.model->undampedFrom();
        const double clipStep = static_cast<double>(clip.startBar) * perBar;
        const int times = std::max(1, clip.repeats);
        // the sustain pedal: then all strings with a damper are free, half pressed half free (S306, HP7-4 a)
        for (const SustainStretch& s : sustainSteps(loop, *pattern, times))
            group->pedal.push_back({std::llround(barAt(clipStep + s.from)), std::llround(barAt(clipStep + s.to)), s.velocityLevel});
        // held without sustain: the note and what sostenuto catches (like the planning)
        Pattern withoutSustain = *pattern;
        withoutSustain.timeLanes.from(ControlLane::Sustain).clear();
        // the tones like `plane`
        const std::vector<double> harpEnds = harpEndsInClip(loop, *pattern, clip.repeats, info);
        const std::uint32_t reason = seedBaseOf(channel, clip);
        const std::vector<int> lungs = lungsInClip(loop, *pattern, clip, info);
        const std::vector<int> slurs = slursInPattern(loop, *pattern, info);
        const double swing = swingOf(loop, *pattern);
        for (int round = 0; round < clip.repeats; ++round)
        {
            const std::int64_t stepBefore = static_cast<std::int64_t>(clip.startBar + round * pattern->bars) * perBar;
            for (std::size_t noteNr = 0; noteNr < pattern->notes.size(); ++noteNr)
            {
                const Note& note = pattern->notes[noteNr];
                const bool shifted = (note.step % loop.stepsPerBeat) % 2 == 1;
                const double step = static_cast<double>(stepBefore + note.step);
                const double position = barAt(step) + (shifted ? swing * 0.5 * axis.stepFramesAt(step, kRate) : 0.0) +
                                      note.startOffset * axis.stepFramesAt(step, kRate);
                const std::int64_t bar = std::llround(position);
                const double factor =
                    (info.velocityLevelInName ? core_models::velocityRemainder(note.loudness, velocityLevelOfNote(note, true)) : note.loudness) * pattern->loudness;
                for (const ToneSpec& tone : tonesInClip(loop, *pattern, clip.repeats, round, noteNr, info, harpEnds,
                                                        clip.startBar, reason, lungs, slurs, &clip))
                {
                    // how long the force acts: held, then the tail of the core (like `renderTone`, at most 30 s)
                    const int key = std::clamp(tone.height + ma.offset, 0, 127);
                    const auto hold = std::max<std::int64_t>(1, std::llround(std::max(1.0, tone.durationMs - ma.onsetMs) * kRate / 1000.0));
                    const std::int64_t onset = std::llround(ma.onsetMs * kRate / 1000.0);
                    core_models::ToneJob job = core_models::singleNote(key, toneHz(key), tone.velocityLevel, hold, 0, kRate);
                    appendDamper(tone, std::string(km::kLaneMute), kRate, onset, job);  // S306: half pedal
                    const std::int64_t tail = ma.toneCore->tail(job, static_cast<std::int64_t>(kToneMaxSeconds * kRate));
                    const std::int64_t length = std::min<std::int64_t>(onset + hold + tail + std::llround(kForceMarginS * kRate),
                                                                       static_cast<std::int64_t>((kToneMaxSeconds + kForceMarginS) * kRate));
                    group->tones.push_back({toneSound(tone), bar, bar + length, factor, clipNr, pattern->name + QLatin1Char('|') + toneSound(tone)});
                }
                const int key = note.height + ma.offset;
                if (key < km::kKeyMin || key > km::kKeyMax || key >= undampedFrom) continue;
                const double to = heldUntil(loop, withoutSustain, times, round, noteNr);
                const std::int64_t releaseTick = std::llround(barAt(clipStep + to));
                if (releaseTick > bar) group->held[static_cast<std::size_t>(key - km::kKeyMin)].push_back({bar, releaseTick});
            }
        }
    }

    for (Group& g : groups)
    {
        if (g.tones.empty()) continue;
        const km::SympatheticResonance& model = *g.info.model;
        // the cut: the next stroke of the same voice, after the last one the first in the next pass
        std::map<QString, std::vector<std::size_t>> voices;
        for (std::size_t i = 0; i < g.tones.size(); ++i) voices[g.tones[i].voice].push_back(i);
        for (auto& [name, list] : voices)
        {
            std::stable_sort(list.begin(), list.end(), [&](std::size_t a, std::size_t b) { return g.tones[a].bar < g.tones[b].bar; });
            for (std::size_t k = 0; k < list.size(); ++k)
            {
                const std::int64_t cut =
                    k + 1 < list.size() ? g.tones[list[k + 1]].bar : g.tones[list.front()].bar + pass;
                Entry& e = g.tones[list[k]];
                e.forceUntil = std::min(e.forceUntil, std::max(cut, e.bar));
            }
        }
        // per key with a damper the stretches in one pass: pedal or held
        std::vector<std::vector<km::OpenStretch>> open(kKeyCount);
        for (int j = 0; j < kKeyCount; ++j)
        {
            if (km::kKeyMin + j >= model.undampedFrom()) continue;
            std::vector<km::OpenStretch> raw = g.pedal;
            raw.insert(raw.end(), g.held[static_cast<std::size_t>(j)].begin(), g.held[static_cast<std::size_t>(j)].end());
            open[static_cast<std::size_t>(j)] = merge(raw);
        }
        // the limits of the windows: every pedal press and every change between two steps, placed on the grid
        std::vector<std::int64_t> presses{0};
        for (const km::OpenStretch& p : g.pedal)
            presses.push_back(std::max<std::int64_t>(0, (p.from + kSympatheticGrid / 2) / kSympatheticGrid * kSympatheticGrid));
        std::sort(presses.begin(), presses.end());
        presses.erase(std::unique(presses.begin(), presses.end()), presses.end());
        // MS1-4 a: a stretch longer than `maxS` into segments of equal length; at these divisions the neighbours crossfade
        struct Limit
        {
            std::int64_t bar = 0;
            bool soft = false;
        };
        std::vector<Limit> limits;
        for (std::size_t p = 0; p < presses.size(); ++p)
        {
            const std::int64_t from = presses[p];
            const std::int64_t stretch = std::max<std::int64_t>(0, (p + 1 < presses.size() ? presses[p + 1] : pass) - from);
            const std::int64_t parts =
                maxS > 0.0 ? std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil(static_cast<double>(stretch) / (maxS * kRate)))) : 1;
            for (std::int64_t k = 0; k < parts; ++k)
                limits.push_back({from + stretch * k / parts / kSympatheticGrid * kSympatheticGrid, k > 0});
        }
        const auto fade = static_cast<std::int64_t>(std::llround(std::min(kSympatheticFadeS, 0.5 * maxS) * kRate));
        const auto tailMax = static_cast<std::int64_t>(kSympatheticTailMaxS * kRate);
        for (std::size_t w = 0; w < limits.size(); ++w)
        {
            const std::int64_t a = limits[w].bar;
            std::int64_t b = w + 1 < limits.size() ? limits[w + 1].bar : std::numeric_limits<std::int64_t>::max();
            SympatheticWindow window;
            if (limits[w].soft) window.fadeIn = fade;
            if (w + 1 < limits.size() && limits[w + 1].soft)
            {
                window.fadeOutFrom = b - a;
                window.fadeOut = fade;
                b += fade;
            }
            window.instrument = g.instrument;
            std::int64_t forceEnd = 0;
            std::size_t firstClip = 0;
            std::int64_t firstBar = std::numeric_limits<std::int64_t>::max();
            for (const Entry& e : g.tones)
            {
                if (e.bar >= b || e.forceUntil <= a) continue;
                SympatheticTone t;
                t.tone = e.tone;
                t.from = e.bar - a;
                t.to = std::min(e.forceUntil, b) - a;
                t.factor = e.factor;
                forceEnd = std::max(forceEnd, t.to);
                if (e.bar < firstBar)
                {
                    firstBar = e.bar;
                    firstClip = e.clip;
                }
                window.tones.push_back(std::move(t));
            }
            if (window.tones.empty()) continue;
            std::sort(window.tones.begin(), window.tones.end(), [](const SympatheticTone& x, const SympatheticTone& y) {
                return std::tie(x.from, x.tone, x.to) < std::tie(y.from, y.tone, y.to);
            });
            // the stretches from the start of the window as far as it can reach — beyond the end of the pass into the
            // next ones
            const std::int64_t farEnd = forceEnd + tailMax + static_cast<std::int64_t>(std::ceil(model.bodyS() * kRate)) + kRate;
            km::OpenStrings relative(kKeyCount);
            for (int j = 0; j < kKeyCount; ++j)
            {
                const auto J = static_cast<std::size_t>(j);
                for (std::int64_t round = a / pass; round * pass < a + farEnd; ++round)
                    for (const km::OpenStretch& s : open[J])
                    {
                        const std::int64_t from = std::max<std::int64_t>(s.from + round * pass - a, 0);
                        const std::int64_t to = std::min<std::int64_t>(s.to + round * pass - a, farEnd);
                        if (to > from) relative[J].push_back({from, to, s.velocityLevel});
                    }
                relative[J] = merge(relative[J]);
            }
            const km::SympatheticReach r = model.reach(relative, forceEnd, horizonDb);
            window.end = std::min(r.end, forceEnd + tailMax);
            // per string its stretches only until it is silent — what comes after does not change the window
            for (std::size_t i = 0; i < r.keys.size(); ++i)
            {
                const std::int64_t silent = std::min(r.to[i], window.end);
                std::vector<km::OpenStretch> s;
                for (const km::OpenStretch& x : relative[static_cast<std::size_t>(r.keys[i] - km::kKeyMin)])
                    if (x.from < silent) s.push_back({x.from, std::min(x.to, silent), x.velocityLevel});
                if (!s.empty()) window.open.emplace_back(r.keys[i], std::move(s));
            }
            // a window that starts in a frozen clip is contained in its waveform (`clipVersion`)
            if (frozen.contains({static_cast<int>(channelIndex), channel.clips[firstClip].startBar})) continue;
            plan.push_back({sympatheticSound(window), a, firstClip});
        }
    }
    return plan;
}

// --- the calculation -----------------------------------------------------------------------------------------------

void storeForce(const Instrument& instrument, const ToneSpec& tone, int rate, std::span<const float> mono, std::int64_t onset)
{
    if (rate <= 0) return;
    std::vector<float> raw(static_cast<std::size_t>(std::max<std::int64_t>(onset, 0)) + mono.size(), 0.0f);
    std::copy(mono.begin(), mono.end(), raw.begin() + static_cast<std::ptrdiff_t>(raw.size() - mono.size()));
    auto force = std::make_shared<Sound>();
    force->data = core_models::resample(raw, 1, rate, kRate);
    std::shared_ptr<const Sound> shared = std::move(force);
    t_lastForce = shared;
    const QByteArray fingerprint = t_fingerprint != nullptr ? *t_fingerprint : instrumentFingerprint(instrument);
    toneCache().store(forceKey(toneSound(tone), rate, fingerprint), std::move(shared), 0.0);
}

ForceFingerprintOnThread::ForceFingerprintOnThread(const QByteArray& fingerprint) : m_before(t_fingerprint)
{
    t_fingerprint = &fingerprint;
}

ForceFingerprintOnThread::~ForceFingerprintOnThread()
{
    t_fingerprint = m_before;
}

std::shared_ptr<const Sound> forceFor(const Instrument& instrument, const QByteArray& fingerprint, const QString& tone, int rate)
{
    const QString key = forceKey(tone, rate, fingerprint);
    if (std::shared_ptr<const Sound> k = toneCache().fetch(key)) return k;
    ToneSpec spec;
    if (!parseTone(tone, spec)) return nullptr;
    const ForceFingerprintOnThread onThread(fingerprint);
    // the tone itself: computed once (if another thread is computing it, this waits for it) — it stores the force
    const QString toneName = toneKey(tone, rate, fingerprint);
    t_lastForce.reset();
    if (toneCache().fetch(toneName) == nullptr) (void)computeOnce(toneName, [&] { return renderTone(instrument, spec, rate); });
    if (std::shared_ptr<const Sound> k = toneCache().fetch(key)) return k;
    if (t_lastForce) return t_lastForce;
    // the tone was in memory, the force was not (discarded): compute once more
    (void)renderTone(instrument, spec, rate);
    return t_lastForce;
}

Sound renderSympatheticResonance(const Instrument& instrument, const QByteArray& fingerprint, const SympatheticWindow& window, int rate, double silenceDb)
{
    Sound sound;
    const int slot = sympatheticLayer(instrument);
    if (slot < 0 || rate <= 0) return sound;
    const Layer& layer = instrument.layers[static_cast<std::size_t>(slot)];
    const std::shared_ptr<const km::SympatheticResonance> model = sympatheticModelFor(layer);
    if (model == nullptr) return sound;
    const int offset = std::clamp(layer.offsetSemitones, -24, 24);
    std::vector<km::SympatheticSource> sources;
    sources.reserve(window.tones.size());
    for (const SympatheticTone& t : window.tones)
    {
        ToneSpec tone;
        if (!parseTone(t.tone, tone)) continue;
        const std::shared_ptr<const Sound> force = forceFor(instrument, fingerprint, t.tone, rate);
        if (force == nullptr) continue;
        const auto& k = force->data;
        const std::int64_t i0 = std::max<std::int64_t>(0, -t.from);
        const std::int64_t i1 = std::min<std::int64_t>(static_cast<std::int64_t>(k.size()), t.to - t.from);
        if (i1 <= i0) continue;
        km::SympatheticSource q;
        q.key = tone.height + offset;
        q.start = t.from + i0;
        q.force.resize(static_cast<std::size_t>(i1 - i0));
        const auto factor = static_cast<float>(t.factor * km::kHammerForceReference);
        for (std::int64_t i = i0; i < i1; ++i) q.force[static_cast<std::size_t>(i - i0)] = k[static_cast<std::size_t>(i)] * factor;
        if (window.fadeIn > 0 || window.fadeOut > 0)  // MS1-4 a: the weights of the neighbours add up to 1
            for (std::size_t i = 0; i < q.force.size(); ++i)
            {
                const auto bar = static_cast<double>(q.start + static_cast<std::int64_t>(i));
                double weight = 1.0;
                if (window.fadeIn > 0) weight = std::min(weight, bar / static_cast<double>(window.fadeIn));
                if (window.fadeOut > 0)
                    weight = std::min(weight, 1.0 - (bar - static_cast<double>(window.fadeOutFrom)) / static_cast<double>(window.fadeOut));
                q.force[i] *= static_cast<float>(std::max(weight, 0.0));
            }
        sources.push_back(std::move(q));
    }
    km::OpenStrings open(kKeyCount);
    for (const auto& [key, stretches] : window.open)
        if (key >= km::kKeyMin && key <= km::kKeyMax) open[static_cast<std::size_t>(key - km::kKeyMin)] = stretches;
    const std::vector<float> pressure = model->compute(sources, open, window.end, silenceDb);
    if (pressure.empty()) return sound;
    sound.data = core_models::resample(pressure, 2, kRate, rate);
    // in units of `kSoundPressureReference`, times volume of the instrument and pan of the layer (like `renderTone`)
    const double loudness = std::clamp(instrument.loudness, 0.0, kInstrumentLoudnessMax) / km::kSoundPressureReference;
    const double pan = std::clamp(layer.pan, -1.0, 1.0);
    const auto left = static_cast<float>(loudness * std::min(1.0, 1.0 - pan));
    const auto right = static_cast<float>(loudness * std::min(1.0, 1.0 + pan));
    for (std::size_t i = 0; i + 1 < sound.data.size(); i += 2)
    {
        sound.data[i] *= left;
        sound.data[i + 1] *= right;
    }
    return sound;
}

}  // namespace lumi::loop
