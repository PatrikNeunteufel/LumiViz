/**
 ****************************************************************************************
 * @file   test_MilkdropFft.cpp
 * @brief  MilkdropFft (port of vis_milk2/fft.cpp) against the values of the original core
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * Expected values: MilkdropFftExpected.inc — waveform and spectrum as the original core
 * computed them for one frame (MilkdropRef, MILKDROPREF_AUDIO_DUMP).
 * The same waveform in must give the same spectrum.
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/milkdrop/MilkdropFft.hpp"
#include "visualizers/milkdrop/MilkdropPresetState.hpp"
#include "visualizers/milkdrop/MilkdropSerializer.hpp"

#include <algorithm>
#include <cmath>

#include "MilkdropFftExpected.inc"

using lumi::milkdrop::MilkdropFft;

TEST_CASE("MilkdropFft: the same waveform yields the spectrum of the original core")
{
    std::array<float, 576> waveform{};
    for (int i = 0; i < 576; ++i) waveform[static_cast<std::size_t>(i)] = kExpectedWave[i];
    std::array<float, 512> spectrum{};
    MilkdropFft fft;
    fft.spectrum(waveform, spectrum);

    float maxAbs = 0.0f;
    float maxExpected = 0.0f;
    for (int i = 0; i < 512; ++i)
    {
        maxAbs = std::max(maxAbs, std::abs(spectrum[static_cast<std::size_t>(i)] - kExpectedSpectrum[i]));
        maxExpected = std::max(maxExpected, std::abs(kExpectedSpectrum[i]));
    }
    INFO("largest deviation " << maxAbs << " at peak " << maxExpected);
    // float as in the original; residuals only from rounding/order of the library
    CHECK(maxAbs <= maxExpected * 1e-4f);
}

TEST_CASE("MilkdropFft: quantization like Winamp — lround(x*127); two's complement range")
{
    float raw[576];
    for (int i = 0; i < 576; ++i) raw[i] = 0.0f;
    raw[0] = 0.5f;
    raw[1] = -0.5f;
    raw[2] = 1.5f;   // overdriven -> clamped
    raw[3] = -1.5f;
    std::array<float, 576> w8{};
    MilkdropFft::quantize(raw, w8);
    CHECK(w8[0] == 64.0f);
    CHECK(w8[1] == -64.0f);
    CHECK(w8[2] == 127.0f);
    CHECK(w8[3] == -127.0f);
    CHECK(w8[4] == 0.0f);
}

TEST_CASE("MilkdropFft: switch Audio — default Original; save/load")
{
    lumi::milkdrop::PresetState a;
    CHECK(a.audioOriginal);  // Decision Patrik a (S80)
    QJsonObject old = lumi::milkdrop::presetToJson({});
    QJsonObject inner = old.value("preset").toObject();
    inner.remove("audioOriginal");
    old.insert("preset", inner);
    CHECK(lumi::milkdrop::presetFromJson(old, nullptr).audioOriginal);  // Legacy
    a.audioOriginal = !a.audioOriginal;
    CHECK(lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(a), nullptr)
              .audioOriginal == a.audioOriginal);
}

TEST_CASE("Milkdrop: switch aspect ratio (Waves) — default Original; save/load")
{
    lumi::milkdrop::PresetState a;
    CHECK(a.aspectOriginal);  // Decision Patrik a (S81)
    QJsonObject old = lumi::milkdrop::presetToJson({});
    QJsonObject inner = old.value("preset").toObject();
    inner.remove("aspektOriginal");
    old.insert("preset", inner);
    CHECK(lumi::milkdrop::presetFromJson(old, nullptr).aspectOriginal);  // Legacy
    a.aspectOriginal = false;
    CHECK_FALSE(lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(a), nullptr)
                    .aspectOriginal);
}

TEST_CASE("Milkdrop: switch Y direction of the shaders (S130) — per pass; default Original; save/load")
{
    lumi::milkdrop::PresetState a;
    CHECK(a.warpYOriginal);  // Decisions Patrik WP1 a, WP2 b
    CHECK(a.compYOriginal);
    // Legacy without the fields: original
    QJsonObject old = lumi::milkdrop::presetToJson({});
    QJsonObject inner = old.value("preset").toObject();
    inner.remove("warpYOriginal");
    inner.remove("compYOriginal");
    old.insert("preset", inner);
    const lumi::milkdrop::PresetState loaded = lumi::milkdrop::presetFromJson(old, nullptr);
    CHECK(loaded.warpYOriginal);
    CHECK(loaded.compYOriginal);
    // saved separately per pass
    a.warpYOriginal = false;
    const lumi::milkdrop::PresetState warpOnly =
        lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(a), nullptr);
    CHECK_FALSE(warpOnly.warpYOriginal);
    CHECK(warpOnly.compYOriginal);
    a.warpYOriginal = true;
    a.compYOriginal = false;
    const lumi::milkdrop::PresetState compOnly =
        lumi::milkdrop::presetFromJson(lumi::milkdrop::presetToJson(a), nullptr);
    CHECK(compOnly.warpYOriginal);
    CHECK_FALSE(compOnly.compYOriginal);
}
