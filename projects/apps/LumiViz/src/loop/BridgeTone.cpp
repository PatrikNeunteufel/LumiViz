#include "loop/BridgeTone.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kHammerForceReference, kSoundPressureReference
#include "loop/ToneState.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <map>
#include <memory>
#include <utility>

namespace lumi::loop
{

namespace
{

using Spectrum = std::vector<std::complex<double>>;

/// The response of a bridge point in the spectrum, left and right.
struct PointResponse
{
    Spectrum side[2];
};

BridgeTone toneThrough(const core_models::ToneCore& core, core_models::ToneJob job, const std::vector<const SoundboardInSound*>& bodies, std::int64_t maximum, bool upToLimit)
{
    BridgeTone tone;
    const int rate = static_cast<int>(job.rate);
    if (maximum <= 0 || rate <= 0 || job.notes.empty()) return tone;
    tone.lead = core.lead(job);
    // 36-8e: the end of the chain; a quiet link does not end the tone. 36-9c: in the output, for the last player as well
    const std::int64_t noteEnd = job.notes.back().end + 2 * tone.lead;
    const std::int64_t before = static_cast<std::int64_t>(soundboardPreRoll(rate));
    const std::int64_t block = std::max<std::int64_t>(1, std::llround(kBridgeToneBlockS * rate));

    const std::unique_ptr<core_models::BridgeCalculation> run = core.beginAtBridge(job);
    std::vector<core_models::BridgeForce> at;  // in one go if the core does not compute in pieces
    if (!run)
    {
        job.frames = maximum + before;
        core.computeAtBridge(job, at);
    }

    const core_models::Fft& fft = core_models::fft();
    std::size_t longestFrames = 0;  // Length of the responses with pre-roll
    std::size_t n = 0;
    std::map<std::array<int, 3>, std::shared_ptr<const PointResponse>> responses;  // per body, bridge and key
    std::vector<double> time;
    const auto responseFor = [&](const core_models::BridgeForce& k) -> const PointResponse* {
        const int key = k.key, bridge = k.bridge;
        const std::array<int, 3> place{k.body, bridge, key};
        const auto present = responses.find(place);
        if (present != responses.end()) return present->second.get();
        const auto soundOf = [&](const SoundboardInSound& body) { return key >= 0 ? soundboardResponseFor(body, key, rate, bridge) : nullptr; };
        const std::shared_ptr<const Sound> sound =
            k.body >= 0 && static_cast<std::size_t>(k.body) < bodies.size() ? soundOf(*bodies[static_cast<std::size_t>(k.body)]) : nullptr;
        if (!sound) return responses.emplace(place, nullptr).first->second.get();
        if (n == 0)
        {
            longestFrames = static_cast<std::size_t>(sound->frames());
            // the bodies ring for different times
            if (bodies.size() > 1)
                for (const SoundboardInSound* body : bodies)
                    if (const std::shared_ptr<const Sound> other = soundOf(*body)) longestFrames = std::max(longestFrames, static_cast<std::size_t>(other->frames()));
            n = core_models::powerOfTwoFrom(static_cast<std::size_t>(block) + longestFrames - 1);
            time.assign(n, 0.0);
        }
        auto p = std::make_shared<PointResponse>();
        for (std::size_t s = 0; s < 2; ++s)
        {
            std::fill(time.begin(), time.end(), 0.0);
            for (std::size_t i = 0; i < std::min(longestFrames, static_cast<std::size_t>(sound->frames())); ++i) time[i] = sound->data[2 * i + s];
            p->side[s].resize(n / 2 + 1);
            fft.forward(time, p->side[s]);
        }
        return responses.emplace(place, std::move(p)).first->second.get();
    };

    // the pressure from the pre-roll of the response on; what falls before it is dropped (VB1 a)
    std::vector<double> pressure[2];
    std::int64_t done = 0;       // this many frames of the tone are final
    std::int64_t computed = 0;    // this many frames of force
    const std::int64_t window = std::max<std::int64_t>(2, std::llround(kBridgeToneWindowS * rate));
    const std::int64_t step = window / 2;
    std::int64_t next = 0;    // Start of the next window
    double loudest = 0.0;
    std::int64_t end = maximum;
    const double scale = core_models::hammer::kHammerForceReference / core_models::hammer::kSoundPressureReference;
    const double low = std::pow(10.0, -kBridgeToneDepthDb / 10.0);

    while (done < maximum && end == maximum)
    {
        std::vector<core_models::BridgeForce> piece;
        if (run)
            run->advance(block, piece);
        else
            for (const core_models::BridgeForce& k : at)
            {
                core_models::BridgeForce s;
                s.key = k.key;
                s.bridge = k.bridge;
                s.body = k.body;
                s.force.assign(static_cast<std::size_t>(block), 0.0f);
                for (std::int64_t i = 0; i < block && computed + i < static_cast<std::int64_t>(k.force.size()); ++i)
                    s.force[static_cast<std::size_t>(i)] = k.force[static_cast<std::size_t>(computed + i)];
                piece.push_back(std::move(s));
            }
        tone.points = static_cast<int>(piece.size());
        for (const core_models::BridgeForce& k : piece) (void)responseFor(k);
        const std::size_t back = n == 0 ? static_cast<std::size_t>(block) : static_cast<std::size_t>(block) + longestFrames - 1;
        for (auto& d : pressure) d.resize(static_cast<std::size_t>(computed) + back, 0.0);
        if (n > 0)
        {
            Spectrum sum[2] = {Spectrum(n / 2 + 1), Spectrum(n / 2 + 1)}, f(n / 2 + 1);
            for (const core_models::BridgeForce& k : piece)
            {
                const PointResponse* a = responseFor(k);
                if (a == nullptr) continue;  // without a bridge point in the body: no path to the listening point
                std::fill(time.begin(), time.end(), 0.0);
                for (std::size_t i = 0; i < k.force.size(); ++i) time[i] = static_cast<double>(k.force[i]) * scale;
                fft.forward(time, f);
                for (std::size_t s = 0; s < 2; ++s)
                    for (std::size_t q = 0; q < f.size(); ++q) sum[s][q] += f[q] * a->side[s][q];
            }
            for (std::size_t s = 0; s < 2; ++s)
            {
                fft.backward(sum[s], time);
                for (std::size_t i = 0; i < back; ++i) pressure[s][static_cast<std::size_t>(computed) + i] += time[i];
            }
        }
        computed += block;
        // LS1 a: the progress against the upper limit of the tone; if the job is cancelled, the tone is no longer valid
        reportToneShare(static_cast<double>(computed) / static_cast<double>(maximum + before));
        if (toneCancelled()) return BridgeTone{};
        // The pressure of frame t is at t + before; it is final once all force up to there is computed
        done = std::min(maximum, computed - before);
        while (!upToLimit && next + window <= done)
        {
            double power = 0.0;
            for (std::int64_t i = next + before; i < next + before + window; ++i)
                for (const auto& d : pressure) power += d[static_cast<std::size_t>(i)] * d[static_cast<std::size_t>(i)];
            loudest = std::max(loudest, power);
            if (next >= noteEnd && power <= loudest * low)
            {
                end = next + window;
                tone.silent = true;
                break;
            }
            next += step;
        }
        if (n == 0) break;  // no bridge point with a response: silent
    }
    if (n == 0) return tone;

    const std::int64_t frames = std::min(end, maximum);
    tone.stereo.assign(static_cast<std::size_t>(2 * frames), 0.0f);
    const std::int64_t fade = std::min(frames, std::max<std::int64_t>(1, std::llround(kBridgeToneFadeS * rate)));
    for (std::int64_t i = 0; i < frames; ++i)
    {
        const std::int64_t rest = frames - 1 - i;
        const double g = rest < fade ? static_cast<double>(rest) / static_cast<double>(fade) : 1.0;
        for (std::size_t s = 0; s < 2; ++s)
            tone.stereo[static_cast<std::size_t>(2 * i) + s] = static_cast<float>(pressure[s][static_cast<std::size_t>(i + before)] * g);
    }
    return tone;
}

}  // namespace

BridgeTone computeBridgeTone(const core_models::ToneCore& core, core_models::ToneJob job, const SoundboardInSound& noiseFloor, std::int64_t maximum, bool upToLimit)
{
    return toneThrough(core, std::move(job), {&noiseFloor}, maximum, upToLimit);
}

BridgeTone computeBridgeTone(const core_models::ToneCore& core, core_models::ToneJob job, const std::vector<std::shared_ptr<const SoundboardInSound>>& bodies,
                             std::int64_t maximum, bool upToLimit)
{
    std::vector<const SoundboardInSound*> all;
    job.otherBridges.clear();
    for (const auto& body : bodies)
    {
        if (all.empty())
            job.bridge = body->bridge;
        else
            job.otherBridges.push_back(body->bridge);
        all.push_back(body.get());
    }
    if (all.empty()) return {};
    return toneThrough(core, std::move(job), all, maximum, upToLimit);
}

}  // namespace lumi::loop
