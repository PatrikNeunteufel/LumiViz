/**
 * @file Section.cpp
 * @brief InstrumentModels: a section of bowed strings as one tone (36-9b, 36-9c)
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
constexpr std::uint64_t kOnsetSalt = 0x4F4E534554ull;  // "ONSET"
constexpr double kSlowestVibrato = 0.5;                // Hz, the least the table of the core allows

/// Shifts and scales to mean 0 and standard deviation 1.
void standardize(std::vector<double>& x)
{
    double mean = 0.0, square = 0.0;
    for (const double v : x) mean += v;
    mean /= static_cast<double>(x.size());
    for (double& v : x)
    {
        v -= mean;
        square += v * v;
    }
    const double sd = std::sqrt(square / static_cast<double>(x.size() - 1));
    if (sd > 0.0)
        for (double& v : x) v /= sd;
}

/// Adds the forces of a voice to those at the same bridge point of the same body, `at` frames into a sum of `length`.
void add(std::vector<BridgeForce>& sum, const std::vector<BridgeForce>& voice, std::size_t at, std::size_t length, int body)
{
    for (const BridgeForce& f : voice)
    {
        auto place = std::find_if(sum.begin(), sum.end(), [&](const BridgeForce& s) { return s.key == f.key && s.bridge == f.bridge && s.body == body; });
        if (place == sum.end())
        {
            BridgeForce fresh;
            fresh.key = f.key, fresh.bridge = f.bridge, fresh.body = body;
            fresh.force.assign(length, 0.0f);
            place = sum.insert(sum.end(), std::move(fresh));
        }
        for (std::size_t i = 0; i < f.force.size() && at + i < length; ++i) place->force[at + i] += f.force[i];
    }
}

void scale(std::vector<float>& x, std::size_t voices)
{
    if (voices < 2) return;
    const auto factor = static_cast<float>(1.0 / std::sqrt(static_cast<double>(voices)));
    for (float& v : x) v *= factor;
}

/// A voice as it runs.
struct RunningVoice
{
    std::unique_ptr<BridgeCalculation> run;
    Frames wait = 0;  ///< frames until it begins
    int body = 0;
};

class SectionCalculation final : public BridgeCalculation
{
public:
    explicit SectionCalculation(std::vector<RunningVoice> voices) : m_voices(std::move(voices)) {}

    void advance(Frames frames, std::vector<BridgeForce>& forces) override
    {
        forces.clear();
        for (RunningVoice& v : m_voices)
        {
            // a voice that still waits names its bridge points with an empty force
            const Frames waits = std::min(v.wait, frames);
            v.wait -= waits;
            v.run->advance(frames - waits, m_next);
            add(forces, m_next, static_cast<std::size_t>(waits), static_cast<std::size_t>(frames), v.body);
        }
        for (BridgeForce& f : forces) scale(f.force, m_voices.size());
    }

private:
    std::vector<RunningVoice> m_voices;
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
    : SectionCore(std::vector<std::shared_ptr<const ToneCore>>{std::move(player)}, vibratoRate, values)
{
}

SectionCore::SectionCore(std::vector<std::shared_ptr<const ToneCore>> players, double vibratoRate, SectionValues values)
    : m_players(std::move(players)), m_values(values), m_seats(seatsOf(values, vibratoRate))
{
}

std::vector<ToneJob> SectionCore::voicesOf(const ToneJob& job) const
{
    if (m_seats.size() < 2) return {job};
    std::vector<ToneJob> voices;
    voices.reserve(m_seats.size());
    for (std::size_t i = 0; i < m_seats.size(); ++i)
    {
        ToneJob v = voiceJob(job, m_values, m_seats[i], static_cast<int>(i));
        if (const auto body = static_cast<std::size_t>(bodyOf(static_cast<int>(i))); body > 0)
            v.bridge = body <= job.otherBridges.size() ? job.otherBridges[body - 1] : nullptr;
        v.otherBridges.clear();
        voices.push_back(std::move(v));
    }
    return voices;
}

Frames SectionCore::lead(const ToneJob& job) const
{
    return m_seats.size() < 2 || m_values.onsetMs <= 0.0 ? 0 : static_cast<Frames>(std::llround(kSectionLeadS * job.rate));
}

std::vector<Frames> SectionCore::onsetsOf(const ToneJob& job) const
{
    std::vector<Frames> onsets(m_seats.size(), 0);
    if (lead(job) == 0) return onsets;
    const double sd = 0.001 * m_values.onsetMs;
    for (std::size_t i = 0; i < onsets.size(); ++i)
    {
        RandomSequence random((static_cast<std::uint64_t>(job.seed) << 32) ^ (static_cast<std::uint64_t>(i + 1) << 48) ^ kOnsetSalt);
        // drawn again beyond the limit, so that the voices do not pile up there
        double s = sd * random.normal();
        for (int again = 0; again < 100 && std::abs(s) > kSectionLeadS; ++again) s = sd * random.normal();
        onsets[i] = static_cast<Frames>(std::llround(std::clamp(s, -kSectionLeadS, kSectionLeadS) * job.rate));
    }
    return onsets;
}

Frames SectionCore::tail(const ToneJob& job, Frames maximum) const
{
    const std::vector<ToneJob> voices = voicesOf(job);
    const std::vector<Frames> onsets = onsetsOf(job);
    const Frames before = lead(job);
    Frames longest = 0;
    for (std::size_t i = 0; i < voices.size(); ++i) longest = std::max(longest, before + onsets[i] + playerOf(i).tail(voices[i], maximum));
    return std::min(longest, maximum);
}

void SectionCore::compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities) const
{
    std::vector<BridgeForce> forces;
    computeAtBridge(job, forces, innerQuantities);
    // the players may be at different strings and bodies: here all of them in one
    tone.assign(static_cast<std::size_t>(std::max<Frames>(0, job.frames)), 0.0f);
    for (const BridgeForce& f : forces)
        for (std::size_t i = 0; i < tone.size(); ++i) tone[i] += f.force[i];
}

void SectionCore::computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities) const
{
    std::vector<ToneJob> voices = voicesOf(job);
    const std::vector<Frames> onsets = onsetsOf(job);
    const Frames before = lead(job), frames = std::max<Frames>(0, job.frames);
    forces.clear();
    std::vector<BridgeForce> next;
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        const Frames waits = std::min(before + onsets[i], frames);
        voices[i].frames = frames - waits;
        playerOf(i).computeAtBridge(voices[i], next, i == 0 ? innerQuantities : nullptr);
        add(forces, next, static_cast<std::size_t>(waits), static_cast<std::size_t>(frames), bodyOf(static_cast<int>(i)));
    }
    for (BridgeForce& f : forces) scale(f.force, voices.size());
}

std::unique_ptr<BridgeCalculation> SectionCore::beginAtBridge(const ToneJob& job) const
{
    const std::vector<ToneJob> voices = voicesOf(job);
    const std::vector<Frames> onsets = onsetsOf(job);
    const Frames before = lead(job);
    std::vector<RunningVoice> running;
    for (std::size_t i = 0; i < voices.size(); ++i)
    {
        running.push_back({playerOf(i).beginAtBridge(voices[i]), before + onsets[i], bodyOf(static_cast<int>(i))});
        if (!running.back().run) return nullptr;  // the core computes only in one go
    }
    return std::make_unique<SectionCalculation>(std::move(running));
}

}  // namespace lumi::core_models::bow
