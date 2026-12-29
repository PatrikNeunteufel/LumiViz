/**
 * @file Section.cpp
 * @brief InstrumentModels: a section of bowed strings as one tone (36-9b)
 */
#include "InstrumentModels/bow/Section.hpp"

#include "InstrumentModels/common/Fluctuation.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>

namespace lumi::core_models::bow
{

namespace
{

constexpr std::uint64_t kSeatSalt = 0x5345415453ull;   // "SEATS"
constexpr std::uint64_t kVoiceSalt = 0x564F494345ull;  // "VOICE"
constexpr double kSlowestVibrato = 0.5;                // Hz, the least the table of the core allows

/// Shifts and scales to mean 0 and standard deviation 1.
void standardize(std::vector<double>& x)
{
    double mean = 0.0, square = 0.0;
    for (const double v : x) mean += v;
    mean /= static_cast<double>(x.size());
    for (double& v : x) square += (v -= mean) * v;
    const double sd = std::sqrt(square / static_cast<double>(x.size() - 1));
    if (sd > 0.0)
        for (double& v : x) v /= sd;
}

/// Adds the forces of a voice to those at the same bridge point.
void add(std::vector<BridgeForce>& sum, const std::vector<BridgeForce>& voice)
{
    for (const BridgeForce& f : voice)
    {
        const auto at = std::find_if(sum.begin(), sum.end(), [&](const BridgeForce& s) { return s.key == f.key && s.bridge == f.bridge; });
        if (at == sum.end())
        {
            sum.push_back(f);
            continue;
        }
        for (std::size_t i = 0; i < std::min(at->force.size(), f.force.size()); ++i) at->force[i] += f.force[i];
    }
}

void scale(std::vector<float>& x, std::size_t voices)
{
    if (voices < 2) return;
    const auto factor = static_cast<float>(1.0 / std::sqrt(static_cast<double>(voices)));
    for (float& v : x) v *= factor;
}

class SectionCalculation final : public BridgeCalculation
{
public:
    explicit SectionCalculation(std::vector<std::unique_ptr<BridgeCalculation>> voices) : m_voices(std::move(voices)) {}

    void advance(Frames frames, std::vector<BridgeForce>& forces) override
    {
        m_voices.front()->advance(frames, forces);
        for (std::size_t i = 1; i < m_voices.size(); ++i)
        {
            m_voices[i]->advance(frames, m_next);
            add(forces, m_next);
        }
        for (BridgeForce& f : forces) scale(f.force, m_voices.size());
    }

private:
    std::vector<std::unique_ptr<BridgeCalculation>> m_voices;
    std::vector<BridgeForce> m_next;
};

}  // namespace

std::vector<Seat> seatsOf(const SectionValues& values, double vibratoRate)
{
    const auto count = static_cast<std::size_t>(std::clamp(values.voices, 1, kSectionVoicesMax));
    std::vector<Seat> seats(count, Seat{vibratoRate, 1.0});
    if (count < 2) return seats;
    RandomSequence random(kSeatSalt);
    std::vector<double> rate(count), own(count), width(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        rate[i] = random.normal();
        own[i] = random.normal();
    }
    standardize(rate);
    // what the width has of its own must not go with the rate; two players leave no room for it
    double common = 0.0;
    standardize(own);
    for (std::size_t i = 0; i < count; ++i) common += rate[i] * own[i] / static_cast<double>(count - 1);
    for (std::size_t i = 0; i < count; ++i) own[i] -= common * rate[i];
    if (count > 2) standardize(own);
    const double coupling = std::clamp(values.vibratoCoupling, -1.0, 1.0);
    for (std::size_t i = 0; i < count; ++i) width[i] = coupling * rate[i] + std::sqrt(1.0 - coupling * coupling) * (count > 2 ? own[i] : 0.0);
    standardize(width);
    for (std::size_t i = 0; i < count; ++i)
    {
        seats[i].vibratoRate = std::max(kSlowestVibrato, vibratoRate + values.vibratoRateSpread * rate[i]);
        seats[i].vibratoWidth = std::max(0.0, 1.0 + values.vibratoWidthSpread * width[i]);
    }
    return seats;
}

ToneJob voiceJob(const ToneJob& job, const SectionValues& values, const Seat& seat, int voice)
{
    ToneJob own = job;
    RandomSequence random((static_cast<std::uint64_t>(job.seed) << 32) ^ (static_cast<std::uint64_t>(voice + 1) << 48) ^ kVoiceSalt);
    if (job.seed != 0) own.seed = 1u + static_cast<std::uint32_t>(random.uniform() * 4294967294.0);
    own.vibratoRate = seat.vibratoRate;
    own.vibratoPhase = 2.0 * std::numbers::pi * random.uniform();
    for (Lane& l : own.lanes)
        if (l.name == lane::kVibrato)
            for (LanePoint& p : l.points) p.value *= seat.vibratoWidth;
    for (ChainNote& n : own.notes) n.hz *= std::exp2(values.detuneCent * random.normal() / 1200.0);
    return own;
}

SectionCore::SectionCore(std::shared_ptr<const ToneCore> player, double vibratoRate, SectionValues values)
    : m_player(std::move(player)), m_values(values), m_seats(seatsOf(values, vibratoRate))
{
}

std::vector<ToneJob> SectionCore::voicesOf(const ToneJob& job) const
{
    if (m_seats.size() < 2) return {job};
    std::vector<ToneJob> voices;
    voices.reserve(m_seats.size());
    for (std::size_t i = 0; i < m_seats.size(); ++i) voices.push_back(voiceJob(job, m_values, m_seats[i], static_cast<int>(i)));
    return voices;
}

Frames SectionCore::tail(const ToneJob& job, Frames maximum) const
{
    Frames longest = 0;
    for (const ToneJob& v : voicesOf(job)) longest = std::max(longest, m_player->tail(v, maximum));
    return longest;
}

void SectionCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    const std::vector<ToneJob> voices = voicesOf(job);
    m_player->compute(voices.front(), tone, innerQuantities);
    std::vector<float> next;
    for (std::size_t i = 1; i < voices.size(); ++i)
    {
        m_player->compute(voices[i], next);
        for (std::size_t k = 0; k < std::min(tone.size(), next.size()); ++k) tone[k] += next[k];
    }
    scale(tone, voices.size());
}

void SectionCore::computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities) const
{
    const std::vector<ToneJob> voices = voicesOf(job);
    m_player->computeAtBridge(voices.front(), forces, innerQuantities);
    std::vector<BridgeForce> next;
    for (std::size_t i = 1; i < voices.size(); ++i)
    {
        m_player->computeAtBridge(voices[i], next);
        add(forces, next);
    }
    for (BridgeForce& f : forces) scale(f.force, voices.size());
}

std::unique_ptr<BridgeCalculation> SectionCore::beginAtBridge(const ToneJob& job) const
{
    std::vector<std::unique_ptr<BridgeCalculation>> runs;
    for (const ToneJob& v : voicesOf(job))
    {
        runs.push_back(m_player->beginAtBridge(v));
        if (!runs.back()) return nullptr;  // the core computes only in one go
    }
    return std::make_unique<SectionCalculation>(std::move(runs));
}

}  // namespace lumi::core_models::bow
