/**
 * @file Lautheit.cpp
 * @brief Lautheit nach EBU R128 / ITU-R BS.1770 (Composer_Konzept §9g;
 *        seit S139 unter `audio/`, Loop_Konzept §4n, Stufe 27a)
 *
 * Der Weg nach BS.1770: K-Filter je Kanal (Hochton-Anhebung, dann Hochpass),
 * mittleres Quadrat in Bloecken von 400 ms mit 75 % Ueberlappung (gerechnet
 * aus Stuecken von 100 ms), Lautheit eines Blocks −0,691 + 10·log10(Summe der
 * Kanaele), absolutes Gate −70 LUFS, relatives Gate 10 LU unter dem Mittel der
 * Bloecke ueber dem absoluten. Die Filter werden fuer jede Abtastrate aus
 * ihren Kennwerten gerechnet (die Norm nennt Koeffizienten nur fuer 48 kHz);
 * Kennwerte und Formeln wie in libebur128 (MIT). Momentary und Short-term
 * nach EBU Tech 3341 (2023, S. 7): gleitende Rechteckfenster von 0,4 s und
 * 3 s ueber dasselbe gefilterte Signal, ohne Gate, je Abtastwert. Belegt an
 * den Prueftoenen aus EBU Tech 3341 (test_ComposerLautheit.cpp).
 */

#include "AudioCore/Loudness.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

namespace lumi::audio
{

namespace
{

constexpr double kOffset = -0.691;
constexpr double kAbsolutesGate = -70.0;
constexpr double kRelativeGate = -10.0;
constexpr std::size_t kPiecesPerBlock = 4;  // 400 ms aus vier Stuecken zu 100 ms

double loudnessFrom(double meanSquare)
{
    return kOffset + 10.0 * std::log10(meanSquare);
}

std::size_t frames(int sampleRate, double seconds)
{
    return static_cast<std::size_t>(std::max(1L, std::lround(seconds * std::max(1, sampleRate))));
}

}  // namespace

void LoudnessMeasurement::Window::take(double square)
{
    sum += square - values[position];
    values[position] = square;
    if (++position == values.size())
    {
        position = 0;
        sum = std::accumulate(values.begin(), values.end(), 0.0);
    }
    if (filled < values.size()) ++filled;
    if (filled == values.size())
        largestMean = std::max(largestMean, std::max(0.0, sum) / static_cast<double>(values.size()));
}

LoudnessMeasurement::LoudnessMeasurement(int sampleRate)
    : m_pieceFrames(static_cast<std::size_t>(std::max(1, sampleRate / 10)))
{
    m_momentary.values.assign(frames(sampleRate, 0.4), 0.0);
    m_shortTerm.values.assign(frames(sampleRate, 3.0), 0.0);
    const double fs = static_cast<double>(std::max(1, sampleRate));
    {
        // Stufe 1: Hochton-Anhebung um rund 4 dB
        const double f0 = 1681.974450955533;
        const double g = 3.999843853973347;
        const double q = 0.7071752369554196;
        const double k = std::tan(std::numbers::pi * f0 / fs);
        const double vh = std::pow(10.0, g / 20.0);
        const double vb = std::pow(vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;
        for (Biquad& b : m_shelf)
        {
            b.b0 = (vh + vb * k / q + k * k) / a0;
            b.b1 = 2.0 * (k * k - vh) / a0;
            b.b2 = (vh - vb * k / q + k * k) / a0;
            b.a1 = 2.0 * (k * k - 1.0) / a0;
            b.a2 = (1.0 - k / q + k * k) / a0;
        }
    }
    {
        // Stufe 2: Hochpass um 38 Hz
        const double f0 = 38.13547087602444;
        const double q = 0.5003270373238773;
        const double k = std::tan(std::numbers::pi * f0 / fs);
        const double a0 = 1.0 + k / q + k * k;
        for (Biquad& b : m_highPass)
        {
            b.b0 = 1.0;
            b.b1 = -2.0;
            b.b2 = 1.0;
            b.a1 = 2.0 * (k * k - 1.0) / a0;
            b.a2 = (1.0 - k / q + k * k) / a0;
        }
    }
}

void LoudnessMeasurement::feed(const float* stereo, std::size_t frames)
{
    for (std::size_t i = 0; i < frames; ++i)
    {
        double square = 0.0;
        for (int channel = 0; channel < 2; ++channel)
        {
            const float x = stereo[2 * i + static_cast<std::size_t>(channel)];
            m_peak = std::max(m_peak, std::abs(x));
            const double y = m_highPass[channel].step(m_shelf[channel].step(x));
            square += y * y;
            m_sum += y * y;  // je Kanal wie vor S139: die integrierte Lautheit bleibt Bit fuer Bit
        }
        m_momentary.take(square);
        m_shortTerm.take(square);
        if (++m_inPiece == m_pieceFrames)
        {
            m_pieces.push_back(m_sum / static_cast<double>(m_pieceFrames));
            m_sum = 0.0;
            m_inPiece = 0;
        }
    }
}

Loudness LoudnessMeasurement::result() const
{
    Loudness l;
    if (m_peak > 0.0f) l.peakDb = 20.0 * std::log10(static_cast<double>(m_peak));
    if (m_momentary.largestMean > 0.0) l.momentaryMaxLufs = loudnessFrom(m_momentary.largestMean);
    if (m_shortTerm.largestMean > 0.0) l.shortTermMaxLufs = loudnessFrom(m_shortTerm.largestMean);
    if (m_pieces.size() < kPiecesPerBlock) return l;

    // die Bloecke: je vier Stuecke, um eines versetzt (75 % Ueberlappung)
    std::vector<double> blocks;
    blocks.reserve(m_pieces.size() - kPiecesPerBlock + 1);
    for (std::size_t j = 0; j + kPiecesPerBlock <= m_pieces.size(); ++j)
    {
        double z = 0.0;
        for (std::size_t s = 0; s < kPiecesPerBlock; ++s) z += m_pieces[j + s];
        blocks.push_back(z / static_cast<double>(kPiecesPerBlock));
    }

    const auto meanAbove = [&blocks](double threshold, std::size_t& count) {
        double sum = 0.0;
        count = 0;
        for (double z : blocks)
            if (z > 0.0 && loudnessFrom(z) > threshold)
            {
                sum += z;
                ++count;
            }
        return count > 0 ? sum / static_cast<double>(count) : 0.0;
    };
    std::size_t count = 0;
    const double aboveAbsolute = meanAbove(kAbsolutesGate, count);
    if (count == 0) return l;
    const double relative = std::max(kAbsolutesGate, loudnessFrom(aboveAbsolute) + kRelativeGate);
    const double integrated = meanAbove(relative, count);
    if (count == 0) return l;
    l.lufs = loudnessFrom(integrated);
    l.silence = false;
    return l;
}

Loudness measureLoudness(const std::vector<float>& stereo, int sampleRate)
{
    LoudnessMeasurement measurement(sampleRate);
    measurement.feed(stereo.data(), stereo.size() / 2);
    return measurement.result();
}

}  // namespace lumi::audio
