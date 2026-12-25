/**
 * @file Level.cpp
 * @brief Loop: the standard probe and its measurement (Loop_Konzept §4n, stage 27b)
 */

#include "loop/Level.hpp"

#include "loop/Freeze.hpp"  // kSoundRevision
#include "loop/Sample.hpp"
#include "loop/ToneCache.hpp"  // instrumentFingerprint

#include <QByteArray>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>
#include <mutex>

namespace lumi::loop
{

namespace
{

constexpr int kSteps[] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24};
constexpr int kChord[] = {0, 4, 7, 12};
constexpr int kBars = 4;  // three bars of probe, one of release tail

}  // namespace

Loop standardProbe(const QString& instrument, const QString& kind)
{
    const int reason = kind == QLatin1String("bass") ? 36 : 60;
    Pattern m;
    m.name = QStringLiteral("Probe");
    m.kind = PatternKind::Instrument;
    m.instrument = instrument;
    m.bars = kBars;
    int step = 0;
    for (const int velocityLevel : kSteps)
    {
        m.notes.push_back({step, 2, reason + velocityLevel, 0.9});
        step += 2;
    }
    step += 2;
    for (const int velocityLevel : kChord) m.notes.push_back({step, 16, reason + velocityLevel, 0.7});

    Loop loop;
    loop.loudness = 1.0;
    loop.pattern = {m};
    loop.channels = {{QStringLiteral("Probe"), true, {{QStringLiteral("Probe"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

std::vector<float> computeStandardProbe(const Instrument& instrument, int rate)
{
    const QString name = instrument.name.isEmpty() ? QStringLiteral("probe") : instrument.name;
    const Loop probe = standardProbe(name, instrument.kind);
    const InstrumentInfo info = infoOf(instrument);
    const InstrumentLookup infoByName = [info](const QString&) { return info; };
    const Procedure procedure = plane(probe, rate, infoByName);
    // the instrument as it is right now (also unsaved): computed without the tone cache
    Sounds sounds;
    sounds.reserve(static_cast<std::size_t>(procedure.soundNames.size()));
    for (const QString& soundName : procedure.soundNames)
    {
        ToneSpec tone;
        sounds.push_back(parseTone(soundName, tone) ? std::make_shared<const Sound>(renderTone(instrument, tone, rate)) : nullptr);
    }
    const auto frames = static_cast<int>(procedure.passFrames);
    std::vector<float> out(static_cast<std::size_t>(std::max(0, frames)) * 2);
    if (frames > 0) compute(procedure, sounds, 0, frames, out.data());
    return out;
}

audio::Loudness measureInstrument(const Instrument& instrument, int rate)
{
    return audio::measureLoudness(computeStandardProbe(instrument, rate), rate);
}

bool levelMeasurable(const Instrument& instrument)
{
    if (instrument.kind == QLatin1String("drums")) return false;
    for (const Layer& layer : instrument.layers)
        if (layer.on && layer.oscillation == Oscillation::Sample && sampleData(layer.sample) == nullptr)
            return false;
    return true;
}

std::optional<double> distanceToReference(const Instrument& instrument, int rate)
{
    if (!levelMeasurable(instrument)) return std::nullopt;
    const double value = measureInstrument(instrument, rate).shortTermMaxLufs;
    if (value <= audio::kLufsSilence) return std::nullopt;
    return value - kInstrumentReferenceLufs;
}

namespace
{

// IP1 a: the remembered distances, for the whole program
std::mutex& distanceMutex()
{
    static std::mutex lockIcon;
    return lockIcon;
}

std::map<QByteArray, std::optional<double>>& rememberedDistances()
{
    static std::map<QByteArray, std::optional<double>> remembered;
    return remembered;
}

std::atomic<int>& distanceMeasurements()
{
    static std::atomic<int> number{0};
    return number;
}

QByteArray distanceKey(const Instrument& instrument, int rate)
{
    return instrumentFingerprint(instrument) + '|' + QByteArray::number(kSoundRevision) + '|' + QByteArray::number(rate);
}

}  // namespace

std::optional<std::optional<double>> rememberedDistance(const Instrument& instrument, int rate)
{
    const QByteArray key = distanceKey(instrument, rate);
    const std::lock_guard<std::mutex> hold(distanceMutex());
    const auto place = rememberedDistances().find(key);
    if (place == rememberedDistances().end()) return std::nullopt;
    return place->second;
}

std::optional<double> rememberedDistanceToReference(const Instrument& instrument, int rate)
{
    if (!levelMeasurable(instrument)) return std::nullopt;
    const QByteArray key = distanceKey(instrument, rate);
    {
        const std::lock_guard<std::mutex> hold(distanceMutex());
        const auto place = rememberedDistances().find(key);
        if (place != rememberedDistances().end()) return place->second;
    }
    // measured outside the lock: two threads may measure the same thing, the result is the same
    const std::optional<double> distance = distanceToReference(instrument, rate);
    ++distanceMeasurements();
    const std::lock_guard<std::mutex> hold(distanceMutex());
    rememberedDistances()[key] = distance;
    return distance;
}

int measuredDistanceCount()
{
    return distanceMeasurements().load();
}

void forgetRememberedDistances()
{
    const std::lock_guard<std::mutex> hold(distanceMutex());
    rememberedDistances().clear();
}

std::optional<double> volumeAtReference(const Instrument& instrument, int rate)
{
    const std::optional<double> distance = distanceToReference(instrument, rate);
    if (!distance) return std::nullopt;
    return std::clamp(instrument.loudness * std::pow(10.0, -*distance / 20.0), 0.0, kInstrumentLoudnessMax);
}

audio::Loudness measureStrike(const Sound& sound, int rate)
{
    std::vector<float> tone = sound.data;
    tone.resize(tone.size() + 2 * static_cast<std::size_t>(std::max(1, rate)), 0.0f);
    return audio::measureLoudness(tone, rate);
}

audio::Loudness measureDrumInstrument(const Instrument& instrument, int rate)
{
    return measureStrike(renderTone(instrument, 36, kTrackDurationMs, rate), rate);
}

std::vector<float> computeDrumProbe(const Sound& strike, int rate)
{
    Pattern m;
    m.name = QStringLiteral("Probe");
    m.kind = PatternKind::Drumkit;
    m.bars = 3;  // two bars of probe, one of release tail
    m.lanes = {Track(QStringLiteral("Probe"), QStringLiteral("kit:probe"), 1.0, 0.0)};
    m.rows = {std::vector<double>(static_cast<std::size_t>(3 * 16), 0.0)};
    for (int step = 0; step < 2 * 16; step += 4) m.rows[0][static_cast<std::size_t>(step)] = 1.0;
    Loop probe;
    probe.loudness = 1.0;
    probe.pattern = {m};
    probe.channels = {{QStringLiteral("Probe"), true, {{QStringLiteral("Probe"), 0, 1}}}};
    probe.sanitize();
    const Procedure procedure = plane(probe, rate);
    const Sounds sounds(static_cast<std::size_t>(procedure.soundNames.size()), std::make_shared<const Sound>(strike));
    const auto frames = static_cast<int>(procedure.passFrames);
    std::vector<float> out(static_cast<std::size_t>(std::max(0, frames)) * 2);
    if (frames > 0) compute(procedure, sounds, 0, frames, out.data());
    return out;
}

audio::Loudness measureDrumProbe(const Sound& strike, int rate)
{
    return audio::measureLoudness(computeDrumProbe(strike, rate), rate);
}

}  // namespace lumi::loop
