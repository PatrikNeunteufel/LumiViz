/**
 * @file Noises.cpp
 * @brief Loop: release and pedal noises of the grand piano (S303, GR2 a)
 */

#include "loop/Noises.hpp"

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"

#include <algorithm>
#include <cmath>

namespace lumi::loop
{

namespace
{

const QLatin1String kPrefix("noise:");

// the SFZ of Salamander (Alexander Holm, CC BY 3.0)
constexpr double kReleaseDb = -37.0;       // volume=-37
constexpr double kReleasePerSecond = 2.0;  // rt_decay=2
constexpr double kReleaseTracking = 0.82;     // amp_veltrack=82
constexpr double kPedalFromDb = -20.0;
constexpr double kPedalUpDb = -19.0;
// the reference to our grand piano (measured S303, see header)
constexpr double kReferenceDb = -3.85;
constexpr double kReferenceLevel = 4.7215;

double factorFrom(const NoiseInfo& a, double db)
{
    return a.loudness / kReferenceLevel * std::pow(10.0, (kReferenceDb + db) / 20.0);
}

}  // namespace

bool isNoiseSound(const QString& sound)
{
    return sound.startsWith(kPrefix);
}

QString noiseName(const QString& sound)
{
    if (!isNoiseSound(sound)) return {};
    const QString name = sound.mid(kPrefix.size());
    const bool allowed = std::all_of(name.begin(), name.end(), [](QChar z) {
        return (z >= QLatin1Char('a') && z <= QLatin1Char('z')) || (z >= QLatin1Char('0') && z <= QLatin1Char('9')) ||
               z == QLatin1Char('_');
    });
    return allowed ? name : QString();
}

std::optional<NoiseInfo> noiseInfo(const Instrument& instrument)
{
    if (!instrument.keyboard || instrument.keyboard->noises == KeyNoises::None) return std::nullopt;
    return NoiseInfo{instrument.keyboard->noises, std::clamp(instrument.loudness, 0.0, kInstrumentLoudnessMax)};
}

double releaseFactor(const NoiseInfo& info, double loudness, double holdS)
{
    if (loudness <= 0.0) return 0.0;
    return factorFrom(info, kReleaseDb - kReleasePerSecond * std::max(0.0, holdS)) * std::pow(loudness, kReleaseTracking);
}

double pedalFactor(const NoiseInfo& info, bool from)
{
    return factorFrom(info, from ? kPedalFromDb : kPedalUpDb);
}

std::vector<PlannedNoise> noisesInChannel(const Loop& loop, std::size_t channelIndex, const InstrumentLookup& strings,
                                                  const Frozen& frozen)
{
    std::vector<PlannedNoise> plan;
    if (!strings || channelIndex >= loop.channels.size() || loop.bpm <= 0.0 || loop.stepsPerBeat <= 0) return plan;
    const Channel& channel = loop.channels[channelIndex];
    const TempoMap axis = loop.timeline();
    const int perBar = loop.stepsPerBar();
    for (std::size_t clipNr = 0; clipNr < channel.clips.size(); ++clipNr)
    {
        const LoopClip& clip = channel.clips[clipNr];
        if (frozen.contains({static_cast<int>(channelIndex), clip.startBar})) continue;
        const Pattern* pattern = loop.findPattern(clip.pattern);
        if (pattern == nullptr || pattern->kind != PatternKind::Instrument || pattern->muted) continue;
        const std::optional<NoiseInfo> info = strings(pattern->instrument).noises;
        if (!info) continue;
        const QString set = kPrefix + noisesName(info->set);
        const double clipStep = static_cast<double>(clip.startBar) * perBar;

        // the sustain pedal: every press and release, alternating between the two recordings
        const std::vector<std::pair<double, double>> pressed = sustainPressed(loop, *pattern, clip.repeats);
        for (std::size_t i = 0; i < pressed.size(); ++i)
        {
            const QString nr = QString::number(1 + static_cast<int>(i % 2));
            plan.push_back({set + QStringLiteral("_pedal_down_") + nr, clipStep + pressed[i].first,
                            pedalFactor(*info, true) * pattern->loudness, clipNr});
            plan.push_back({set + QStringLiteral("_pedal_up_") + nr, clipStep + pressed[i].second,
                            pedalFactor(*info, false) * pattern->loudness, clipNr});
        }

        // per note the release of the key, at the position where `plane` lets it end — without the pedal
        const double swing = swingOf(loop, *pattern);
        for (int round = 0; round < clip.repeats; ++round)
        {
            const double before = clipStep + static_cast<double>(round * pattern->bars) * perBar;
            for (const Note& note : pattern->notes)
            {
                if (note.loudness <= 0.0 || note.height < kKeyboardMin || note.height > kKeyboardMax) continue;
                const bool offBeat = (note.step % loop.stepsPerBeat) % 2 == 1;
                const double start = before + noteStart(note) + (offBeat ? swing * 0.5 : 0.0);
                const double hold = axis.durationMs(start, noteDuration(note)) / 1000.0;
                plan.push_back({set + QStringLiteral("_rel_%1").arg(note.height, 3, 10, QLatin1Char('0')), start + noteDuration(note),
                                releaseFactor(*info, note.loudness, hold) * pattern->loudness, clipNr});
            }
        }
    }
    std::stable_sort(plan.begin(), plan.end(), [](const PlannedNoise& a, const PlannedNoise& b) { return a.step < b.step; });
    return plan;
}

}  // namespace lumi::loop
