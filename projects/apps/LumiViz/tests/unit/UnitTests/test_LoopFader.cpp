/**
 ****************************************************************************************
 * @file   test_LoopFader.cpp
 * @brief  Loop, stage 27e-1: the fader per channel in model, file and sound
 *         (docs/audio/Loop_Konzept.md §4n, decisions Patrik S139, LL3 a, LL8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound, without a window, without engine, without files from the repo: the sound of the
 * drum track is a computed sine.
 *
 * - The file: `gain` is always written (even at 0 dB), is read and limited to
 *   `kChannelGainMinDb` … `kChannelGainMaxDb`; if it is missing, 0 dB applies; version 11.
 * - The sound: +6.02 dB is twice as loud, at the lower limit the
 *   channel is silent, 0 dB is bit for bit as without a fader; two channels each with their own fader.
 * - After the effects: on a clip with Distortion the fader scales the
 *   distorted sum — the sound stays the same, only louder (a fader before the
 *   distortion would change it).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// One bar of drums on a channel with fader `gainDb`; with Distortion on the clip if requested.
Loop drumLoop(double gainDb, bool withDistortion = false)
{
    Loop loop;
    loop.loudness = 1.0;
    Pattern m;
    m.name = QStringLiteral("D");
    m.art = PatternKind::Drumkit;
    m.bars = 1;
    m.lanes = {Track(QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0)};
    m.rows = {std::vector<double>(16, 0.0)};
    m.rows[0][0] = 1.0;
    m.rows[0][8] = 0.8;
    loop.pattern = {m};
    ClipEffects fx;
    if (withDistortion) fx.series = {ClipDistortion{true, 0.8, 0.5, 1.0}};
    Channel k{QStringLiteral("K"), true, {LoopClip(QStringLiteral("D"), 0, 1, fx)}, gainDb};
    loop.channels = {k};
    loop.sanitize();
    return loop;
}

/// Per sound name of the procedure a sine of 50 ms at 220 Hz, peak 0.5.
Sounds sineSounds(const Procedure& procedure)
{
    Sound k;
    const int frames = kRate / 20;
    for (int i = 0; i < frames; ++i)
    {
        const auto x = static_cast<float>(0.5 * std::sin(2.0 * std::numbers::pi * 220.0 * i / kRate));
        k.data.push_back(x);
        k.data.push_back(x);
    }
    return Sounds(static_cast<std::size_t>(procedure.soundNames.size()), std::make_shared<const Sound>(std::move(k)));
}

std::vector<float> computeWithoutEffects(const Loop& loop)
{
    const Procedure procedure = plane(loop, kRate);
    std::vector<float> out(static_cast<std::size_t>(procedure.passFrames) * 2);
    compute(procedure, sineSounds(procedure), 0, static_cast<int>(procedure.passFrames), out.data());
    return out;
}

/// Through the sound generator, with the effects of the clips.
std::vector<float> computeWithEffects(const Loop& loop)
{
    const Procedure procedure = plane(loop, kRate);
    const auto sounds = std::make_shared<const Sounds>(sineSounds(procedure));
    SoundGenerator generator;
    generator.setProgram(buildProgram(loop, kRate, sounds));
    const int frames = static_cast<int>(procedure.passFrames);
    std::vector<float> out(static_cast<std::size_t>(frames) * 2);
    for (int position = 0; position < frames; position += 441)
        generator.render(out.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(441, frames - position));
    return out;
}

float peak(const std::vector<float>& values)
{
    float s = 0.0f;
    for (const float w : values) s = std::max(s, std::abs(w));
    return s;
}

}  // namespace

TEST_SUITE("LoopFader")
{
    TEST_CASE("Loop fader 27e-1: gain in the file — always written; read; clamped; missing = 0 dB; version 11")
    {
        const Loop null = drumLoop(0.0);
        const QJsonObject json = alsJson(null);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // the fader since 11; the latest is written
        const QJsonObject channel = json.value(QStringLiteral("channels")).toArray().at(0).toObject();
        REQUIRE(channel.contains(QStringLiteral("gain")));  // even at 0 dB (memory "Datei-Felder immer schreiben")
        CHECK(channel.value(QStringLiteral("gain")).toDouble() == 0.0);

        Loop loaded;
        REQUIRE(fromJson(alsJson(drumLoop(4.5)), loaded));
        CHECK(loaded.channels.front().gainDb == doctest::Approx(4.5));
        CHECK(loaded == drumLoop(4.5));

        // outside the limits it is clamped, a missing field is 0 dB
        QJsonObject tooMuch = alsJson(drumLoop(0.0));
        QJsonArray channels = tooMuch.value(QStringLiteral("channels")).toArray();
        QJsonObject k = channels.at(0).toObject();
        k[QStringLiteral("gain")] = 99.0;
        channels[0] = k;
        tooMuch[QStringLiteral("channels")] = channels;
        REQUIRE(fromJson(tooMuch, loaded));
        CHECK(loaded.channels.front().gainDb == kChannelGainMaxDb);
        k[QStringLiteral("gain")] = -1000.0;
        channels[0] = k;
        tooMuch[QStringLiteral("channels")] = channels;
        REQUIRE(fromJson(tooMuch, loaded));
        CHECK(loaded.channels.front().gainDb == kChannelGainMinDb);
        k.remove(QStringLiteral("gain"));
        channels[0] = k;
        tooMuch[QStringLiteral("channels")] = channels;
        tooMuch[QStringLiteral("version")] = 10;
        REQUIRE(fromJson(tooMuch, loaded));
        CHECK(loaded.channels.front().gainDb == 0.0);

        // the factor
        Channel f;
        CHECK(f.gainFactor() == 1.0);
        f.gainDb = 20.0 * std::log10(2.0);
        CHECK(f.gainFactor() == doctest::Approx(2.0).epsilon(1e-12));
        f.gainDb = kChannelGainMinDb;
        CHECK(f.gainFactor() == 0.0);
        f.gainDb = kChannelGainMaxDb;
        CHECK(f.gainFactor() == doctest::Approx(std::pow(10.0, 24.0 / 20.0)));
    }

    TEST_CASE("Loop limiter 27e-3: limiter in the file — always written; missing = on; off stays off")
    {
        Loop an = drumLoop(0.0);
        CHECK(an.limiter);
        const QJsonObject json = alsJson(an);
        REQUIRE(json.contains(QStringLiteral("limiter")));
        CHECK(json.value(QStringLiteral("limiter")).toBool());
        Loop out = an;
        out.limiter = false;
        Loop loaded;
        REQUIRE(fromJson(alsJson(out), loaded));
        CHECK_FALSE(loaded.limiter);
        CHECK(loaded == out);
        QJsonObject without = alsJson(out);
        without.remove(QStringLiteral("limiter"));
        REQUIRE(fromJson(without, loaded));
        CHECK(loaded.limiter);
    }

    TEST_CASE("Loop fader 27e-1: the fader on the sound — double; silent; at 0 dB bit for bit")
    {
        const std::vector<float> null = computeWithoutEffects(drumLoop(0.0));
        REQUIRE(peak(null) > 0.1f);
        const std::vector<float> doubled = computeWithoutEffects(drumLoop(20.0 * std::log10(2.0)));
        REQUIRE(doubled.size() == null.size());
        float deviation = 0.0f;
        for (std::size_t i = 0; i < null.size(); ++i) deviation = std::max(deviation, std::abs(doubled[i] - 2.0f * null[i]));
        CHECK(deviation <= 1e-6f);
        CHECK(peak(computeWithoutEffects(drumLoop(kChannelGainMinDb))) == 0.0f);

        // 0 dB: the same beats as a channel that never knew the fader
        const Procedure a = plane(drumLoop(0.0), kRate);
        REQUIRE_FALSE(a.voices.empty());
        CHECK(a.voices.front().strikes.front().left == 1.0f);

        // two channels, each with its own fader: every channel for itself
        Loop two = drumLoop(0.0);
        Channel second = two.channels.front();
        second.name = QStringLiteral("K2");
        second.gainDb = 20.0 * std::log10(0.5);
        two.channels.push_back(second);
        two.sanitize();
        const std::vector<float> sum = computeWithoutEffects(two);
        deviation = 0.0f;
        for (std::size_t i = 0; i < null.size(); ++i) deviation = std::max(deviation, std::abs(sum[i] - 1.5f * null[i]));
        CHECK(deviation <= 1e-6f);
    }

    TEST_CASE("Loop fader 27e-1: the fader acts after the effects of the clip")
    {
        const std::vector<float> null = computeWithEffects(drumLoop(0.0, true));
        REQUIRE(peak(null) > 0.05f);
        const std::vector<float> doubled = computeWithEffects(drumLoop(20.0 * std::log10(2.0), true));
        REQUIRE(doubled.size() == null.size());
        float deviation = 0.0f;
        for (std::size_t i = 0; i < null.size(); ++i) deviation = std::max(deviation, std::abs(doubled[i] - 2.0f * null[i]));
        MESSAGE("largest deviation from the double: " << deviation << " at peak " << peak(null));
        CHECK(deviation <= 1e-5f);

        // for comparison: the distortion changes the sound — the same clip fed twice as loud
        // into the distortion would not be the double
        Loop louderIn = drumLoop(0.0, true);
        louderIn.pattern.front().lanes.front().loudness = 1.0;
        louderIn.pattern.front().rows[0][0] = 1.0;
        Loop softerIn = louderIn;
        softerIn.pattern.front().lanes.front().loudness = 0.5;
        const std::vector<float> loudness = computeWithEffects(louderIn);
        const std::vector<float> soft = computeWithEffects(softerIn);
        float difference = 0.0f;
        for (std::size_t i = 0; i < loudness.size(); ++i) difference = std::max(difference, std::abs(loudness[i] - 2.0f * soft[i]));
        CHECK(difference > 1e-3f);

        // without busses (`compute` without `busOutputs`) a beat with effects carries the fader itself
        const std::vector<float> dry = computeWithoutEffects(drumLoop(0.0, true));
        const std::vector<float> dryDoubled = computeWithoutEffects(drumLoop(20.0 * std::log10(2.0), true));
        deviation = 0.0f;
        for (std::size_t i = 0; i < dry.size(); ++i)
            deviation = std::max(deviation, std::abs(dryDoubled[i] - 2.0f * dry[i]));
        CHECK(deviation <= 1e-6f);
    }
}
