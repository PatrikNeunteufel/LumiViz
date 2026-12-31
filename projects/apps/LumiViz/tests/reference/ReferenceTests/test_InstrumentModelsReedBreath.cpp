/**
 ****************************************************************************************
 * @file   test_InstrumentModelsReedBreath.cpp
 * @brief  Stage 37-7e: fluctuation and breath noise of the core `reedPipe` against the recordings;
 *         docs/modellierung/rohrblatt-rohr/2026-12-30_S326_schwankung_atem.md
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * The targets are medians over the notes of a collection (Iowa MIS, TinySOL, VCSL), the collections averaged; the core is measured with the
 * same chain (`InstrumentMeasure/SustainedTone`), over the whole range of every instrument. Without a seed most tuned tones are calm: a
 * steady pitch and level, nothing between the partials (37-7f).
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Pool.hpp"
#include "InstrumentMeasure/SustainedTone.hpp"
#include "ReedPipeTuned.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace lumi::core_models;
namespace wood = lumi::core_models::woodwind;

namespace
{

constexpr int kRate = 48000;

struct Target
{
    const char* instrument;
    double strength;
    double cent[2];   ///< fluctuation of the pitch, 0–2 and 2–8 Hz; 0 = not measured (the tenor was tuned afterwards)
    double db[2];     ///< of the level
    double noise[2];  ///< against the whole tone, 1–2 and 2–4 kHz; 0 = below the floor of the recordings
};
const Target kTargets[] = {
    {"clarinet", 0.0, {1.55, 0.53}, {0.65, 0.22}, {-48, -47}},
    {"clarinet", 0.5, {1.76, 0.66}, {0.42, 0.11}, {-46, -45}},
    {"clarinet", 1.0, {2.14, 0.71}, {0.57, 0.13}, {-43, -44}},
    {"soprano_saxophone", 0.0, {1.61, 0.53}, {0.56, 0.29}, {-51, -50}},
    {"soprano_saxophone", 0.5, {2.72, 0.77}, {0.28, 0.10}, {-50, -46}},
    {"soprano_saxophone", 1.0, {2.82, 0.75}, {0.42, 0.12}, {-47, -46}},
    {"alto_saxophone", 0.0, {1.35, 0.40}, {0.89, 0.27}, {-49, -48}},
    {"alto_saxophone", 0.5, {1.55, 0.45}, {0.42, 0.11}, {-43, -41}},
    {"alto_saxophone", 1.0, {1.71, 0.63}, {0.41, 0.13}, {-42, -43}},
    {"tenor_saxophone", 0.5, {0.00, 0.00}, {0.56, 0.19}, {-41, -37}},
    {"tenor_saxophone", 1.0, {0.00, 0.00}, {0.50, 0.14}, {-45, -44}},
    {"oboe", 0.0, {1.69, 0.88}, {0.60, 0.27}, {-42, -40}},
    {"oboe", 0.5, {1.44, 0.85}, {0.43, 0.20}, {-46, -47}},
    {"oboe", 1.0, {1.52, 1.15}, {0.30, 0.13}, {-41, -46}},
    {"bassoon", 0.0, {2.04, 1.75}, {0.67, 0.30}, {-45, -52}},
    {"bassoon", 0.5, {1.21, 1.16}, {0.42, 0.14}, {-50, -56}},
    {"bassoon", 1.0, {1.44, 0.71}, {0.29, 0.09}, {-46, -53}},
};
constexpr int kKeys = 12, kSeeds = 2;
constexpr double kFactor = 2.0, kNoiseDb = 8.0;  // as on brass (34m-10d-3)

double median(std::vector<double> x)
{
    std::sort(x.begin(), x.end());
    return x[x.size() / 2];
}

struct Tone
{
    const Target* target;
    int key;
    std::uint32_t seed;
    lumi::measure::SustainedTone m;
    /// Without randomness: a steady pitch and level, nothing between the partials (at pp the level still settles).
    [[nodiscard]] bool calm() const
    {
        if (!m.valid) return false;  // the lists are empty
        const auto most = std::max_element(m.octaves.againstToneDb.begin(), m.octaves.againstToneDb.begin() + 6);
        return m.centBand[0] + m.centBand[1] + m.centBand[2] < 0.5 &&
               m.dbBand[0] + m.dbBand[1] + m.dbBand[2] < (target->strength > 0.0 ? 0.1 : 0.5) && *most < -65.0;
    }
};

}  // namespace

TEST_CASE("InstrumentModels 37-7e guard: fluctuation and noise of the reeds against the recordings")
{
    std::map<std::string, wood::ReedPipePerformance> play;
    std::map<std::string, std::unique_ptr<wood::PipeSet>> pipes;
    std::vector<Tone> still, tones;
    for (const Target& t : kTargets)
    {
        const std::string name = t.instrument;
        if (play.count(name) == 0)
        {
            play[name] = reedpipe::performance(name);
            pipes[name] = std::make_unique<wood::PipeSet>(play[name].instrument, airAt(play[name].airC));
        }
        const auto& all = play[name].instrument.fingerings;
        std::vector<int> keys;
        for (std::size_t k = 0; k < kKeys; ++k) keys.push_back(all[(2 * k + 1) * all.size() / (2 * kKeys)].key);
        pipes[name]->prepare(keys);
        for (const int key : keys) still.push_back({&t, key, 0, {}});
    }
    const auto measure = [&](Tone& x) {
        wood::ReedPipeStroke a;
        a.note = x.key, a.hz = 440.0 * std::exp2((x.key - 69) / 12.0), a.holdS = 2.8, a.strength.value = x.target->strength, a.seed = x.seed;
        std::vector<float> y;
        wood::computeReedPipe(play.at(x.target->instrument), *pipes.at(x.target->instrument), a, static_cast<Frames>(2.8 * kRate), y);
        const std::vector<double> channel(y.begin(), y.end());
        std::vector<double> power;
        for (const double v : channel) power.push_back(v * v);
        x.m = lumi::measure::measureSustainedTone(channel, power, static_cast<std::size_t>(0.5 * kRate), static_cast<std::size_t>(2.7 * kRate), kRate, a.hz);
    };
    parallelPer(still.size(), [&](std::size_t i) { measure(still[i]); });
    int calm = 0;
    std::string restless;
    for (const Target& t : kTargets)
    {
        for (const Tone& x : still)
            if (x.target == &t)
            {
                calm += x.calm();
                if (!x.calm()) restless += " " + std::string(t.instrument).substr(0, 3) + std::to_string(x.key) + "@" + std::to_string(t.strength).substr(0, 3);
                for (std::uint32_t seed = 1; seed <= kSeeds; ++seed) tones.push_back({&t, x.key, seed * 7919 + static_cast<std::uint32_t>(x.key), {}});
            }
    }
    std::fprintf(stderr, "calm without a seed %d of %d; not:%s\n", calm, static_cast<int>(still.size()), restless.c_str());
    CHECK(calm * 100 >= 85 * static_cast<int>(still.size()));
    parallelPer(tones.size(), [&](std::size_t i) { measure(tones[i]); });
    for (const Target& t : kTargets)
    {
        CAPTURE(std::string(t.instrument));
        CAPTURE(t.strength);
        const auto of = [&](auto value) {
            std::vector<double> x;
            for (const Tone& tone : tones)
                if (tone.target == &t && tone.m.valid) x.push_back(value(tone.m));
            REQUIRE(x.size() * 4 >= static_cast<std::size_t>(3 * kKeys * kSeeds));
            return median(x);
        };
        for (std::size_t b = 0; b < 2; ++b)
        {
            CAPTURE(b);
            const double cent = of([&](const auto& m) { return m.centBand[b]; }), level = of([&](const auto& m) { return m.dbBand[b]; }),
                         noise = of([&](const auto& m) { return m.octaves.againstToneDb[3 + b]; });
            std::fprintf(stderr, "%-18s %.1f band %d: %5.2f (%5.2f) cent  %5.2f (%5.2f) dB  noise %6.1f (%5.1f) dB\n", t.instrument, t.strength, static_cast<int>(b), cent,
                         t.cent[b], level, t.db[b], noise, t.noise[b]);
            if (t.cent[b] > 0.0) CHECK_MESSAGE(std::abs(std::log(cent / t.cent[b])) < std::log(kFactor), cent << " cent against " << t.cent[b]);
            CHECK_MESSAGE(std::abs(std::log(level / t.db[b])) < std::log(kFactor), level << " dB against " << t.db[b]);
            if (t.noise[b] < 0.0) CHECK_MESSAGE(std::abs(noise - t.noise[b]) < kNoiseDb, noise << " dB noise against " << t.noise[b]);
        }
    }
}
