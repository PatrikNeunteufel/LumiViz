/**
 * @file Matching.cpp
 * @brief Composer: model of the Match loudness dialog (§9g, G5)
 */

#include "composer/Matching.hpp"

#include <QFileInfo>

#include <algorithm>
#include <cmath>

namespace lumi::composer
{

QString MatchingRow::name() const
{
    return QFileInfo(file).completeBaseName();
}

std::vector<MatchingRow> Matching::read(const Composition& composition)
{
    std::vector<MatchingRow> rows;
    for (std::size_t k = 0; k < composition.channels.size(); ++k)
    {
        const Channel& channel = composition.channels[k];
        if (channel.kind != ChannelKind::Audio) continue;
        for (std::size_t c = 0; c < channel.clips.size(); ++c)
        {
            const Clip& clip = channel.clips[c];
            MatchingRow z;
            z.channel = static_cast<int>(k);
            z.clip = static_cast<int>(c);
            z.file = clip.file;
            z.loop = isLoop(clip.file);
            // a loop: one pass, no matter where the clip starts (L3b a)
            z.onsetMs = z.loop ? 0 : clip.onsetMs;
            z.durationMs = z.loop ? 0 : clip.durationMs();
            z.channelName = channel.name;
            z.color = channel.color;
            z.isPlaying = channel.on && clip.on;
            z.gainBeforeDb = clip.gainDb;
            z.gainDb = clip.gainDb;
            rows.push_back(std::move(z));
        }
    }
    return rows;
}

Matching::Matching(const Composition& composition) : m_rows(read(composition)) {}

int Matching::rowOf(int channel, int clip) const
{
    for (std::size_t i = 0; i < m_rows.size(); ++i)
        if (m_rows[i].channel == channel && m_rows[i].clip == clip) return static_cast<int>(i);
    return -1;
}

void Matching::setTarget(int row)
{
    m_target = row >= 0 && row < static_cast<int>(m_rows.size()) ? row : -1;
}

int Matching::loudest() const
{
    int best = -1;
    for (std::size_t i = 0; i < m_rows.size(); ++i)
    {
        const auto& m = m_rows[i].measurement;
        if (!m.has_value() || m->silence) continue;
        if (best < 0 || m->lufs > m_rows[static_cast<std::size_t>(best)].measurement->lufs) best = static_cast<int>(i);
    }
    return best;
}

std::optional<double> Matching::suggestion(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_rows.size())) return std::nullopt;
    const auto& own = m_rows[static_cast<std::size_t>(row)].measurement;
    if (!own.has_value() || own->silence) return std::nullopt;
    double reference = m_fixedLufs;
    if (m_target >= 0)
    {
        if (row == m_target) return 0.0;  // the reference clip gets 0 dB
        const auto& z = m_rows[static_cast<std::size_t>(m_target)].measurement;
        if (!z.has_value() || z->silence) return std::nullopt;
        reference = z->lufs;
    }
    const double raw = reference - own->lufs;
    // to one tenth, like the Gain field
    return std::clamp(std::round(raw * 10.0) / 10.0, kGainMinDb, kGainMaxDb);
}

std::optional<double> Matching::peakWithSuggestion(int row) const
{
    const std::optional<double> v = suggestion(row);
    if (!v.has_value()) return std::nullopt;
    return m_rows[static_cast<std::size_t>(row)].measurement->peakDb + *v;
}

int Matching::applySuggestions()
{
    int different = 0;
    for (std::size_t i = 0; i < m_rows.size(); ++i)
    {
        const std::optional<double> v = suggestion(static_cast<int>(i));
        if (!v.has_value() || m_rows[i].gainDb == *v) continue;
        m_rows[i].gainDb = *v;
        ++different;
    }
    return different;
}

Composition Matching::withGains(const Composition& in, bool inDialog) const
{
    Composition out = in;
    for (const MatchingRow& z : m_rows)
    {
        if (z.channel < 0 || z.channel >= static_cast<int>(out.channels.size())) continue;
        auto& clips = out.channels[static_cast<std::size_t>(z.channel)].clips;
        if (z.clip < 0 || z.clip >= static_cast<int>(clips.size())) continue;
        clips[static_cast<std::size_t>(z.clip)].gainDb = inDialog ? z.gainDb : z.gainBeforeDb;
    }
    return out;
}

bool Matching::changed() const
{
    return std::any_of(m_rows.begin(), m_rows.end(),
                       [](const MatchingRow& z) { return z.gainDb != z.gainBeforeDb; });
}

std::vector<int> Matching::reread(const Composition& fresh)
{
    const MatchingRow* targetBefore = m_target >= 0 ? &m_rows[static_cast<std::size_t>(m_target)] : nullptr;
    const MatchingRow targetCopy = targetBefore != nullptr ? *targetBefore : MatchingRow{};
    std::vector<MatchingRow> newOnes = read(fresh);
    std::vector<bool> taken(m_rows.size(), false);
    std::vector<int> toMeasure;
    for (std::size_t i = 0; i < newOnes.size(); ++i)
    {
        MatchingRow& n = newOnes[i];
        // the same clip: first in the same slot, otherwise the first free one
        int matches = -1;
        for (std::size_t j = 0; j < m_rows.size(); ++j)
        {
            if (taken[j] || !m_rows[j].isSameClip(n)) continue;
            if (matches < 0 || (m_rows[j].channel == n.channel && m_rows[j].clip == n.clip)) matches = static_cast<int>(j);
        }
        if (matches < 0)
        {
            toMeasure.push_back(static_cast<int>(i));
            continue;
        }
        taken[static_cast<std::size_t>(matches)] = true;
        const MatchingRow& old = m_rows[static_cast<std::size_t>(matches)];
        // "before" is what the composition says now (e.g. after Ctrl+Z); what
        // was changed in the dialog stays in the dialog
        if (old.gainDb != old.gainBeforeDb) n.gainDb = old.gainDb;
        n.measurement = old.measurement;
        n.measurementFailed = old.measurementFailed;
        if (!n.measurement.has_value() && !n.measurementFailed) toMeasure.push_back(static_cast<int>(i));
    }
    m_rows = std::move(newOnes);
    m_target = -1;
    if (targetBefore != nullptr)
    {
        for (std::size_t i = 0; i < m_rows.size(); ++i)
            if (m_rows[i].isSameClip(targetCopy)) { m_target = static_cast<int>(i); break; }
        if (m_target < 0) m_target = loudest();
    }
    return toMeasure;
}

}  // namespace lumi::composer
