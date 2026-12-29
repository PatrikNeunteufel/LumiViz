/**
 * @file WavePattern.cpp
 * @brief Loop: the specs of a wave pattern (stage 15b, S169)
 */

#include "loop/WavePattern.hpp"

#include "loop/Loop.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lumi::loop
{

namespace
{

double inLimits(double value, double from, double to, double fallback)
{
    return std::isfinite(value) ? std::clamp(value, from, to) : fallback;
}

double fromZero(double value)
{
    return std::isfinite(value) ? std::max(0.0, value) : 0.0;
}

}  // namespace

Origin::Origin(Loop clip)
    : m_clip(std::make_shared<const Loop>(std::move(clip)))
{
}

bool Origin::operator==(const Origin& other) const
{
    if (m_clip == other.m_clip) return true;  // the same one or both empty
    if (!m_clip || !other.m_clip) return false;
    return *m_clip == *other.m_clip;
}

void sanitizeAutotune(Autotune& autotune)
{
    autotune.rootNote = std::clamp(autotune.rootNote, 0, 11);
    const int scale = static_cast<int>(autotune.scale);
    if (scale < static_cast<int>(Scale::Chromatic) || scale > static_cast<int>(Scale::Minor))
        autotune.scale = Scale::Chromatic;
    autotune.strength = inLimits(autotune.strength, 0.0, 1.0, 1.0);
    autotune.speedMs = inLimits(autotune.speedMs, 0.0, kAutotuneSpeedMaxMs, 20.0);

    std::vector<AutotuneSection>& list = autotune.sections;
    for (AutotuneSection& a : list)
    {
        a.start = fromZero(a.start);
        a.end = fromZero(a.end);
        a.targetPitch = std::clamp(a.targetPitch, 0, 127);
        a.targetCent = std::clamp(a.targetCent, -kAutotuneCentMax, kAutotuneCentMax);
        a.strength = inLimits(a.strength, 0.0, 1.0, autotune.strength);
        a.speedMs = inLimits(a.speedMs, 0.0, kAutotuneSpeedMaxMs, autotune.speedMs);
    }
    std::stable_sort(list.begin(), list.end(),
                     [](const AutotuneSection& a, const AutotuneSection& b) { return a.start < b.start; });
    // Overlap: the later one starts where the earlier one ends; what then has no length is removed
    double free = 0.0;
    for (AutotuneSection& a : list)
    {
        a.start = std::max(a.start, free);
        if (a.end > a.start) free = a.end;
    }
    list.erase(std::remove_if(list.begin(), list.end(),
                               [](const AutotuneSection& a) { return !(a.end > a.start); }),
                list.end());
    if (list.size() > static_cast<std::size_t>(kAutotuneSectionsMax))
        list.resize(static_cast<std::size_t>(kAutotuneSectionsMax));
}

double waveTempoFactor(const WaveSpec& wave, double loopBpm)
{
    if (!wave.followsTempo || !(wave.referenceBpm > 0.0) || !(loopBpm > 0.0)) return 1.0;
    return loopBpm / wave.referenceBpm;
}

void sanitizeWave(WaveSpec& wave, double steps)
{
    wave.file = wave.file.trimmed();
    wave.start = fromZero(wave.start);
    wave.end = fromZero(wave.end);
    if (wave.end > 0.0 && wave.end <= wave.start) wave.end = 0.0;  // an empty excerpt: to the end
    const double farEnd = std::max(0.0, steps);
    wave.offset = inLimits(wave.offset, -farEnd, farEnd, 0.0);
    wave.leadS = inLimits(wave.leadS, 0.0, kWaveLeadMaxS, 0.0);
    wave.gainDb = inLimits(wave.gainDb, kWaveGainMinDb, kWaveGainMaxDb, 0.0);
    wave.fadeInMs = inLimits(wave.fadeInMs, 0.0, kWaveFadeMaxMs, 0.0);
    wave.fadeOutMs = inLimits(wave.fadeOutMs, 0.0, kWaveFadeMaxMs, 0.0);
    wave.referenceBpm = inLimits(wave.referenceBpm, kBpmMin, kBpmMax, 120.0);
    const int kind = static_cast<int>(wave.pitchKind);
    if (kind < static_cast<int>(PitchKind::General) || kind > static_cast<int>(PitchKind::Voice))
        wave.pitchKind = PitchKind::General;
    sanitizeAutotune(wave.autotune);
}

QString pitchKindName(PitchKind kind)
{
    return kind == PitchKind::Voice ? QStringLiteral("voice") : QStringLiteral("general");
}

PitchKind pitchKindFromName(const QString& name)
{
    return name == QLatin1String("voice") ? PitchKind::Voice : PitchKind::General;
}

QString scaleName(Scale scale)
{
    switch (scale)
    {
    case Scale::Dur: return QStringLiteral("major");
    case Scale::Minor: return QStringLiteral("minor");
    case Scale::Chromatic: break;
    }
    return QStringLiteral("chromatic");
}

Scale scaleFromName(const QString& name)
{
    if (name == QLatin1String("major")) return Scale::Dur;
    if (name == QLatin1String("minor")) return Scale::Minor;
    return Scale::Chromatic;
}

}  // namespace lumi::loop
