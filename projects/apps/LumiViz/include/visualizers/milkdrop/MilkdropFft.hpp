/**
 ****************************************************************************************
 * @file   MilkdropFft.hpp
 * @brief  MilkDrop's own audio preparation for custom waves: FFT with envelope
 *         and equalization (port of `vis_milk2/fft.cpp`) — Session 80
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Finding S80 on `martin - stratospheric turbulences`: with us, custom waves with
 * `bSpectrum=1` got the spectrum of the app (BASS FFT) with a factor estimated by
 * eye (S39). The original computes its OWN FFT from the
 * 576 8-bit samples that it also gives to the scripts (`pluginshell.cpp:1655`):
 *
 * 1. `fWaveform[i] = (pcm[i] ^ 128) - 128` — values −128…127;
 * 2. damping `temp[i] = 0.5*(w[i] + w[i-1])` (at i = 0: w[0] twice);
 * 3. FFT over 1024 points (576 samples, rest 0), sine envelope (power 1),
 *    equalization `−0.02·ln((512−i)/512)` per band, magnitude → 512 values.
 *
 * After that, custom waves multiply by 0.15 (spectrum) or 0.004
 * (waveform) — `milkdropfs.cpp:2555`. Calculation in `float` as in the original,
 * so that the same input gives the same numbers.
 *
 * The code follows `fft.cpp` (Copyright 2005-2013 Nullsoft, BSD license —
 * THIRD_PARTY_NOTICES) step by step.
 ****************************************************************************************
 */

#pragma once

#include <array>
#include <cmath>
#include <vector>

namespace lumi::milkdrop {

class MilkdropFft
{
public:
    static constexpr int kInput = 576;  ///< samples per channel (Winamp)
    static constexpr int kBands = 512;  ///< NUM_FREQUENCIES
    static constexpr int kN = kBands * 2;  ///< FFT length (NFREQ)

    MilkdropFft()
    {
        // bit reversal table (InitBitRevTable)
        for (int i = 0; i < kN; ++i) m_bitrev[i] = i;
        for (int i = 0, j = 0; i < kN; ++i)
        {
            if (j > i)
            {
                const int t = m_bitrev[i];
                m_bitrev[i] = m_bitrev[j];
                m_bitrev[j] = t;
            }
            int m = kN >> 1;
            while (m >= 1 && j >= m)
            {
                j -= m;
                m >>= 1;
            }
            j += m;
        }
        // cos/sin per stage (InitCosSinTable)
        constexpr float kPi = 3.141592653589793238462643383279502884197169399f;
        for (int dft = 2, t = 0; dft <= kN; dft <<= 1, ++t)
        {
            const float theta = -2.0f * kPi / static_cast<float>(dft);
            m_cossin.push_back({std::cos(theta), std::sin(theta)});
        }
        // envelope, power 1 (InitEnvelopeTable)
        const float mult = 1.0f / static_cast<float>(kInput) * 6.2831853f;
        for (int i = 0; i < kInput; ++i)
            m_envelope[i] = 0.5f + 0.5f * std::sin(static_cast<float>(i) * mult - 1.5707963268f);
        // equalization (InitEqualizeTable)
        const float inv = 1.0f / static_cast<float>(kN / 2);
        for (int i = 0; i < kN / 2; ++i)
            m_equalize[i] = -0.02f * std::log(static_cast<float>(kN / 2 - i) * inv);
    }

    /// 8-bit waveform (−128…127) from a float waveform (−1…1), as the
    /// MilkdropRef host builds it (`lround(x·127)`) and Winamp delivers it.
    static void quantize(const float* wave, std::array<float, kInput>& out)
    {
        for (int i = 0; i < kInput; ++i)
        {
            float x = wave[i];
            if (x > 1.0f) x = 1.0f;
            if (x < -1.0f) x = -1.0f;
            out[static_cast<std::size_t>(i)] = static_cast<float>(std::lround(x * 127.0));
        }
    }

    /// Spectrum like `m_sound.fSpectrum` from an 8-bit waveform (−128…127),
    /// including the damping before it (pluginshell.cpp:1676).
    void spectrum(const std::array<float, kInput>& waveform, std::array<float, kBands>& out)
    {
        std::array<float, kInput> damped{};
        int old = 0;
        for (int i = 0; i < kInput; ++i)
        {
            damped[static_cast<std::size_t>(i)] =
                0.5f * (waveform[static_cast<std::size_t>(i)] + waveform[static_cast<std::size_t>(old)]);
            old = i;
        }
        timeToFrequency(damped.data(), out.data());
    }

    /// Spectrum WITHOUT the damping before it — `DoCustomSoundAnalysis`
    /// (plugin.cpp:8720) feeds the wave directly into the FFT (source of bass/mid/treb)
    void spectrumWithoutDamping(const std::array<float, kInput>& waveform,
                               std::array<float, kBands>& out)
    {
        timeToFrequency(waveform.data(), out.data());
    }

private:
    /// time_to_frequency_domain (fft.cpp), envelope + equalization active
    void timeToFrequency(const float* in, float* out)
    {
        for (int i = 0; i < kN; ++i)
        {
            const int idx = m_bitrev[i];
            m_re[i] = idx < kInput ? in[idx] * m_envelope[idx] : 0.0f;
            m_im[i] = 0.0f;
        }
        int t = 0;
        for (int dft = 2; dft <= kN; dft <<= 1, ++t)
        {
            const float wpr = m_cossin[static_cast<std::size_t>(t)][0];
            const float wpi = m_cossin[static_cast<std::size_t>(t)][1];
            float wr = 1.0f;
            float wi = 0.0f;
            const int h = dft >> 1;
            for (int m = 0; m < h; ++m)
            {
                for (int i = m; i < kN; i += dft)
                {
                    const int j = i + h;
                    const float tr = wr * m_re[j] - wi * m_im[j];
                    const float ti = wr * m_im[j] + wi * m_re[j];
                    m_re[j] = m_re[i] - tr;
                    m_im[j] = m_im[i] - ti;
                    m_re[i] += tr;
                    m_im[i] += ti;
                }
                const float wtemp = wr;
                wr = wtemp * wpr - wi * wpi;
                wi = wi * wpr + wtemp * wpi;
            }
        }
        for (int i = 0; i < kN / 2; ++i)
            out[i] = m_equalize[i] * std::sqrt(m_re[i] * m_re[i] + m_im[i] * m_im[i]);
    }

    std::array<int, kN> m_bitrev{};
    std::vector<std::array<float, 2>> m_cossin;
    std::array<float, kInput> m_envelope{};
    std::array<float, kN / 2> m_equalize{};
    std::array<float, kN> m_re{};
    std::array<float, kN> m_im{};
};

}  // namespace lumi::milkdrop
