#include "loop/BridgeTone.hpp"

#include "InstrumentCore/Fft.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"  // kHammerKraftBezug, kSchalldruckBezug
#include "loop/ToneState.hpp"

#include <algorithm>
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

/// Die Antwort eines Stegpunkts im Spektrum, links und rechts.
struct PointResponse
{
    Spectrum side[2];
};

}  // namespace

BridgeTone computeBridgeTone(const core_models::ToneCore& core, core_models::ToneJob job, const SoundboardInSound& noiseFloor, std::int64_t maximum, bool upToLimit)
{
    BridgeTone tone;
    const int rate = static_cast<int>(job.rate);
    if (maximum <= 0 || rate <= 0 || job.notes.empty()) return tone;
    const std::int64_t noteEnd = job.notes.front().end;
    const std::int64_t before = static_cast<std::int64_t>(soundboardPreRoll(rate));
    const std::int64_t block = std::max<std::int64_t>(1, std::llround(kBridgeToneBlockS * rate));

    const std::unique_ptr<core_models::BridgeCalculation> run = core.beginAtBridge(job);
    std::vector<core_models::BridgeForce> am;  // am Stueck, wenn der Kern nicht in Stuecken rechnet
    if (!run)
    {
        job.frames = maximum + before;
        core.computeAtBridge(job, am);
    }

    const core_models::Fft& fft = core_models::fft();
    std::size_t longestFrames = 0;  // Laenge der Antworten mit Vorlauf
    std::size_t n = 0;
    std::map<std::pair<int, int>, std::shared_ptr<const PointResponse>> responses;  // je Steg und Taste
    std::vector<double> time;
    const auto responseFor = [&](int key, int bridge) -> const PointResponse* {
        const std::pair<int, int> place{bridge, key};
        const auto da = responses.find(place);
        if (da != responses.end()) return da->second.get();
        const std::shared_ptr<const Sound> sound = key >= 0 ? soundboardResponseFor(noiseFloor, key, rate, bridge) : nullptr;
        if (!sound) return responses.emplace(place, nullptr).first->second.get();
        if (n == 0)
        {
            longestFrames = static_cast<std::size_t>(sound->frames());
            n = core_models::powerOfTwoFrom(static_cast<std::size_t>(block) + longestFrames - 1);
            time.assign(n, 0.0);
        }
        auto p = std::make_shared<PointResponse>();
        for (std::size_t s = 0; s < 2; ++s)
        {
            std::fill(time.begin(), time.end(), 0.0);
            for (std::size_t i = 0; i < longestFrames; ++i) time[i] = sound->data[2 * i + s];
            p->side[s].resize(n / 2 + 1);
            fft.forward(time, p->side[s]);
        }
        return responses.emplace(place, std::move(p)).first->second.get();
    };

    // der Druck ab dem Vorlauf der Antwort; was davor faellt, faellt weg (VB1 a)
    std::vector<double> pressure[2];
    std::int64_t done = 0;       // so viele Frames des Tons stehen fest
    std::int64_t computed = 0;    // so viele Frames Kraft
    const std::int64_t window = std::max<std::int64_t>(2, std::llround(kBridgeToneWindowS * rate));
    const std::int64_t step = window / 2;
    std::int64_t next = 0;    // Beginn des naechsten Fensters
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
            for (const core_models::BridgeForce& k : am)
            {
                core_models::BridgeForce s;
                s.key = k.key;
                s.bridge = k.bridge;
                s.force.assign(static_cast<std::size_t>(block), 0.0f);
                for (std::int64_t i = 0; i < block && computed + i < static_cast<std::int64_t>(k.force.size()); ++i)
                    s.force[static_cast<std::size_t>(i)] = k.force[static_cast<std::size_t>(computed + i)];
                piece.push_back(std::move(s));
            }
        tone.points = static_cast<int>(piece.size());
        for (const core_models::BridgeForce& k : piece) (void)responseFor(k.key, k.bridge);
        const std::size_t back = n == 0 ? static_cast<std::size_t>(block) : static_cast<std::size_t>(block) + longestFrames - 1;
        for (auto& d : pressure) d.resize(static_cast<std::size_t>(computed) + back, 0.0);
        if (n > 0)
        {
            Spectrum sum[2] = {Spectrum(n / 2 + 1), Spectrum(n / 2 + 1)}, f(n / 2 + 1);
            for (const core_models::BridgeForce& k : piece)
            {
                const PointResponse* a = responseFor(k.key, k.bridge);
                if (a == nullptr) continue;  // ohne Stegpunkt im Koerper: kein Weg zum Hoerort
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
        // LS1 a: der Stand gegen die obere Grenze des Tons; ist der Auftrag abgebrochen, gilt der Ton nicht mehr
        reportToneShare(static_cast<double>(computed) / static_cast<double>(maximum + before));
        if (toneCancelled()) return BridgeTone{};
        // Der Druck des Frames t steht an t + vor; fest ist er, wenn alle Kraft bis dorthin gerechnet ist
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
                tone.still = true;
                break;
            }
            next += step;
        }
        if (n == 0) break;  // kein Stegpunkt mit Antwort: still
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

}  // namespace lumi::loop
