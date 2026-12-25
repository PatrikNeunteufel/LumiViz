/**
 * @file Loudness.hpp
 * @brief Loudness per EBU R128 / ITU-R BS.1770 and peak of a
 *        stereo signal (Composer_Konzept §9g, decision Patrik S126, L2 a;
 *        since S139 under `audio/` for Composer and Loop, Loop_Konzept §4n,
 *        stage 27a; since S177 in the library `AudioCore`, Instrumente_IC_Konzept.md
 *        ME1 a)
 *
 * Without the engine and without Qt: the component receives samples (stereo,
 * interleaved, floating point) and computes. Which excerpt is measured
 * is up to the caller.
 *
 * Three measures per EBU Tech 3341 (2023, p. 7): the integrated loudness with
 * both gates, plus the maximum of the **momentary loudness** (sliding
 * rectangular window of 0.4 s) and of the **short-term loudness** (3 s), both without
 * a gate. The window slides per sample, not in chunks — otherwise it would
 * not fully cover a tone of exactly 0.4 s (Tech 3341 case 13).
 */
#pragma once

#include <cstddef>
#include <vector>

namespace lumi::audio
{

/// Value for "nothing to measure" (silence, no tone), in LUFS or dBFS.
inline constexpr double kLufsSilence = -200.0;

/// Result of a measurement. `lufs` is the integrated loudness with both
/// gates; if everything lies below the absolute gate (or the tone is shorter than
/// one block of 400 ms), `silence` is true and `lufs` = `kLufsSilence`.
/// `peakDb` is the highest sample peak in dBFS (not a true peak).
/// `momentaryMaxLufs` and `shortTermMaxLufs` are the maxima of the momentary and
/// the short-term loudness; `kLufsSilence` as long as the tone is shorter than the
/// window or carries only silence.
struct Loudness
{
    double lufs = kLufsSilence;
    double peakDb = kLufsSilence;
    bool silence = true;
    double momentaryMaxLufs = kLufsSilence;
    double shortTermMaxLufs = kLufsSilence;
};

/// Measures stereo samples as they come: `feed` any number of times, then `result`.
/// This way a long song can be decoded and measured piece by piece.
class LoudnessMeasurement
{
public:
    explicit LoudnessMeasurement(int sampleRate);

    /// `frames` stereo frames (2 values per frame, left first).
    void feed(const float* stereo, std::size_t frames);
    [[nodiscard]] Loudness result() const;

private:
    /// A second-order filter (direct form II transposed).
    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        double step(double x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    /// A sliding rectangular window over the filtered squares (both
    /// channels summed): keeps the largest mean once it is full. The
    /// sum is recounted after every wrap so that it does not drift away.
    struct Window
    {
        std::vector<double> values;  ///< ring, `values.size()` frames
        std::size_t position = 0;
        std::size_t filled = 0;
        double sum = 0.0;
        double largestMean = 0.0;
        void take(double square);
    };

    Biquad m_shelf[2];     ///< K-filter, stage 1 (treble boost), per channel
    Biquad m_highPass[2];  ///< K-filter, stage 2 (RLB high-pass), per channel
    std::size_t m_pieceFrames;      ///< 100 ms
    std::size_t m_inPiece = 0;      ///< frames in the current chunk
    double m_sum = 0.0;            ///< sum of the squares of both channels in the current chunk
    std::vector<double> m_pieces;   ///< mean square per finished chunk (channels summed)
    float m_peak = 0.0f;
    Window m_momentary;  ///< 0,4 s
    Window m_shortTerm;  ///< 3 s
};

/// Convenience for a whole buffer.
[[nodiscard]] Loudness measureLoudness(const std::vector<float>& stereo, int sampleRate);

}  // namespace lumi::audio
