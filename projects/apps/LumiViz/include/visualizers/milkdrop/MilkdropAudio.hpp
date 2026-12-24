/**
 ****************************************************************************************
 * @file   MilkdropAudio.hpp
 * @brief  Die Audio-Aufbereitung des MilkDrop-Kerns je Frame — Wellenform, Spektrum,
 *         Wellen-Ausrichtung und die Bandenergien fuer bass/mid/treb (Session 80)
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Reihenfolge wie im Original (`pluginshell.cpp:1323`, `plugin.cpp:8720`):
 *
 * 1. **AnalyzeNewSound** — PCM → `fWaveform` (−128…127); das Spektrum der
 *    Custom-Waves (`fSpectrum`) aus der GEDAEMPFTEN, noch unverschobenen Welle.
 * 2. **AlignWaves** — verschiebt `fWaveform` so, dass die ersten 480 Samples
 *    moeglichst genau zum Vorframe passen (ruhig stehende Wellen; rekursive
 *    Suche ueber Oktaven, gewichteter Fehler). Custom-Waves mit `bSpectrum=0`
 *    sehen die AUSGERICHTETE Welle.
 * 3. **DoCustomSoundAnalysis** — ein ZWEITES FFT auf der ausgerichteten
 *    LINKEN Welle, ohne Daempfung; `imm[i]` = Summe der Baender im i-ten
 *    Sechstel des Spektrums. Daraus macht MilkLoudness bass/mid/treb (unveraendert).
 *    Achtung Original-Eigenheit: `myfft.Init(576, 512, -1)` — der Kommentar sagt
 *    „UN-NORMALIZED“, aber −1 ist wahr, die Entzerrung laeuft also doch.
 *
 * Befund dahinter: bis S80 speiste LumiViz die Custom-Waves und bass/mid/treb aus
 * dem App-Spektrum (BASS-FFT) mit geschaetzten Faktoren — kalibriert gegen eine
 * Referenz, die selbst falsches PCM bekam (Offene_Punkte §3).
 ****************************************************************************************
 */

#pragma once

#include "visualizers/milkdrop/MilkdropFft.hpp"

#include <array>
#include <cmath>
#include <cstring>

namespace lumi::milkdrop {

class MilkdropAudio
{
public:
    static constexpr int kSamples = 576;
    static constexpr int kWaveSamples = 480;  ///< NUM_WAVEFORM_SAMPLES (defines.h:188)

    /// Ein Frame: rohe Wellenform je Kanal (−1…1, 576 Werte).
    void frame(const float* rawL, const float* rawR)
    {
        const float* raw[2] = {rawL, rawR};
        for (int ch = 0; ch < 2; ++ch)
        {
            MilkdropFft::quantize(raw[ch], m_waveform[static_cast<std::size_t>(ch)]);
            // 1. Spektrum der Custom-Waves: gedaempft, unverschoben
            m_fft.spectrum(m_waveform[static_cast<std::size_t>(ch)],
                           m_spectrum[static_cast<std::size_t>(ch)]);
        }
        // 2. Ausrichtung (veraendert m_welle)
        align();
        // 3. zweites FFT: ausgerichtete LINKE Welle, ohne Daempfung
        std::array<float, MilkdropFft::kBands> left{};
        m_fft.spectrumWithoutDamping(m_waveform[0], left);
        for (int i = 0; i < 3; ++i)
        {
            const int start = MilkdropFft::kBands * i / 6;
            const int end = MilkdropFft::kBands * (i + 1) / 6;
            float sum = 0.0f;
            for (int j = start; j < end; ++j) sum += left[static_cast<std::size_t>(j)];
            m_imm[static_cast<std::size_t>(i)] = sum;
        }
    }

    /// Kaltstart (pluginshell.cpp:1001): Vorframe leer, Versatz 0
    void reset()
    {
        for (auto& w : m_old) w.fill(0.0f);
        m_oldOffset = {0, 0};
    }

    /// fWaveform nach der Ausrichtung (−128…127) — Quelle der Wellenform-Waves
    [[nodiscard]] const std::array<float, kSamples>& waveform(int ch) const
    {
        return m_waveform[ch == 0 ? 0 : 1];
    }
    /// fSpectrum — Quelle der Spektrum-Waves
    [[nodiscard]] const std::array<float, MilkdropFft::kBands>& spectrum(int ch) const
    {
        return m_spectrum[ch == 0 ? 0 : 1];
    }
    /// Bandenergien bass/mid/treb (roh) fuer MilkLoudness
    [[nodiscard]] const std::array<float, 3>& imm() const { return m_imm; }

private:
    /// AlignWaves (pluginshell.cpp:2342), Zeile fuer Zeile
    void align()
    {
        constexpr int kMaxOctaves = 10;
        const int n = kWaveSamples;
        int octaves = static_cast<int>(std::floor(std::log(static_cast<float>(kSamples - n)) /
                                                  std::log(2.0f)));
        std::array<int, 2> offset = {0, 0};
        if (octaves >= 4)
        {
            if (octaves > kMaxOctaves) octaves = kMaxOctaves;
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& fresh = m_pyrNew;  // Member statt static: mehrere Visualizer
                auto& old = m_pyrOld;  // rendern parallel
                int spls[kMaxOctaves];
                int slot[kMaxOctaves];
                std::memcpy(fresh[0], m_waveform[static_cast<std::size_t>(ch)].data(),
                            sizeof(float) * kSamples);
                std::memcpy(old[0],
                            &m_old[static_cast<std::size_t>(ch)]
                                  [static_cast<std::size_t>(m_oldOffset[static_cast<std::size_t>(ch)])],
                            sizeof(float) * n);
                spls[0] = kSamples;
                slot[0] = kSamples - n;
                for (int o = 1; o < octaves; ++o)
                {
                    spls[o] = spls[o - 1] / 2;
                    slot[o] = slot[o - 1] / 2;
                    for (int k = 0; k < spls[o]; ++k)
                    {
                        fresh[o][k] = 0.5f * (fresh[o - 1][k * 2] + fresh[o - 1][k * 2 + 1]);
                        old[o][k] = 0.5f * (old[o - 1][k * 2] + old[o - 1][k * 2 + 1]);
                    }
                }
                if (!m_weightsReady)
                {
                    m_weightsReady = true;
                    for (int o = 0; o < octaves; ++o)
                    {
                        const int comparison = spls[o] - slot[o];
                        for (int k = 0; k < comparison; ++k)
                        {
                            float g = k < comparison / 2
                                          ? static_cast<float>(k * 2) / static_cast<float>(comparison)
                                          : static_cast<float>((comparison - 1 - k) * 2) /
                                                static_cast<float>(comparison);
                            g = (g - 0.8f) * 5.0f + 0.8f;
                            if (g > 1) g = 1;
                            if (g < 0) g = 0;
                            m_weight[o][k] = g;
                        }
                        int k = 0;
                        while (m_weight[o][k] == 0 && k < comparison) ++k;
                        m_firstNonZero[o] = k;
                        k = comparison - 1;
                        while (m_weight[o][k] == 0 && k >= 0) --k;
                        m_lastNonZero[o] = k;
                    }
                }
                int n1 = 0;
                int n2 = slot[octaves - 1];
                for (int o = octaves - 1; o >= 0; --o)
                {
                    int bestOffset = -1;
                    float smallestError = 0;
                    for (int v = n1; v < n2; ++v)
                    {
                        float errorText = 0;
                        for (int i = m_firstNonZero[o]; i <= m_lastNonZero[o]; ++i)
                        {
                            const float x = (fresh[o][i + v] - old[o][i]) * m_weight[o][i];
                            errorText += x > 0 ? x : -x;
                        }
                        if (bestOffset == -1 || errorText < smallestError)
                        {
                            bestOffset = v;
                            smallestError = errorText;
                        }
                    }
                    if (o > 0)
                    {
                        n1 = bestOffset * 2 - 1;
                        n2 = bestOffset * 2 + 2 + 1;
                        if (n1 < 0) n1 = 0;
                        if (n2 > slot[o - 1]) n2 = slot[o - 1];
                    }
                    else
                        offset[static_cast<std::size_t>(ch)] = bestOffset;
                }
            }
        }
        // alte Welle = UNverschobene aktuelle (vor dem Anwenden, wie im Original)
        m_old = m_waveform;
        m_oldOffset = offset;
        for (int ch = 0; ch < 2; ++ch)
        {
            const int v = offset[static_cast<std::size_t>(ch)];
            if (v <= 0) continue;
            auto& w = m_waveform[static_cast<std::size_t>(ch)];
            for (int i = 0; i < n; ++i)
                w[static_cast<std::size_t>(i)] = w[static_cast<std::size_t>(i + v)];
            for (int i = n; i < kSamples; ++i) w[static_cast<std::size_t>(i)] = 0.0f;
        }
    }

    MilkdropFft m_fft;
    std::array<std::array<float, kSamples>, 2> m_waveform{};
    std::array<std::array<float, MilkdropFft::kBands>, 2> m_spectrum{};
    std::array<float, 3> m_imm{};
    std::array<std::array<float, kSamples>, 2> m_old{};
    std::array<int, 2> m_oldOffset{};
    float m_pyrNew[10][kSamples]{};
    float m_pyrOld[10][kSamples]{};
    bool m_weightsReady = false;
    float m_weight[10][kSamples]{};
    int m_firstNonZero[10]{};
    int m_lastNonZero[10]{};
};

}  // namespace lumi::milkdrop
