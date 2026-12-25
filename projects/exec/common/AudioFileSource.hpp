/**
 ****************************************************************************************
 * @file   AudioFileSource.hpp
 * @brief  Deterministic audio feed from an audio file for AvsStandalone
 *         and MilkdropStandalone (Session 74, task 6 of the calibration plan)
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * The standalones otherwise feed their visualizers with a synthetic signal
 * (sine + beat pulse). Presets designed for real music dynamics —
 * bass entries, chorus build-up, silence between beats — never show with it
 * what they can do. This class decodes an audio file (MP3, WAV, FLAC, …
 * anything Qt Multimedia can handle) ONCE completely into memory and from it
 * delivers, per frame, the same two blocks that the app delivers:
 *
 *   - **Waveform**: `kWaveFrames` stereo frames of raw PCM from the frame position
 *   - **Spectrum**: `kBins` bands per channel from a Hann-windowed
 *                   `kFftSize`-point FFT, linear 0..22050 Hz
 *
 * The band model thus matches `MilkLoudness` (third-octaves 200 / 761.2 / 2897.1 /
 * 11025 Hz, `MilkdropVisualizer::updateAudio`), which assumes exactly this linear
 * division over the number of bins.
 *
 * **Deterministic:** sampling is by FRAME INDEX (`t = image / kFrameRate`),
 * not by real time. Two runs with the same file, the same start offset
 * and the same number of frames deliver bit-identical buffers — otherwise the tool
 * would be useless for comparison runs. If the file runs out, reading continues
 * with wrap-around (modulo), so that long runs do not fall silent.
 *
 * @warning **Not for reference comparisons.** `AvsRef` and `MilkdropRef`
 *          generate their audio themselves — with the same formula as the synthetic
 *          signal of the standalones. Comparability rests on exactly that. If
 *          our side hears real music while the reference still hears its sine,
 *          you compare two different inputs and every number from it is
 *          worthless. This source is for showcase and visual inspection.
 ****************************************************************************************
 */

#pragma once

#include <QIODevice>
#include <QString>

#include <cstdint>
#include <vector>

namespace lumi::tool
{

/**
 * @brief Decoded audio file as a frame-indexed waveform/spectrum source
 */
class AudioFileSource
{
public:
    /// Working sample rate — the band limits of MilkLoudness compute against
    /// 22050 Hz Nyquist, so it stays at 44.1 kHz.
    static constexpr int kSampleRate = 44100;
    static constexpr int kChannels = 2;
    /// Frames per image in the waveform (contract of the standalones)
    static constexpr int kWaveFrames = 576;
    /// FFT length; half the length is the number of bands (like BASS_DATA_FFT1024)
    static constexpr int kFftSize = 1024;
    static constexpr int kBins = kFftSize / 2;
    /// Frame rate used to convert the frame index to seconds. The
    /// standalones render with a fixed dt = 1/60 — the same number stands here.
    static constexpr double kFrameRate = 60.0;

    /// Decode a file (blocking, with its own event loop).
    /// @return false plus text in @p errorText if nothing could be decoded
    bool load(const QString& filePath, QString* errorText = nullptr);

    /// Start offset in seconds — to hit an interesting passage
    /// instead of the intro. Affects the frame feed AND the audible output.
    void setStartSeconds(double seconds);

    /// Factor on waveform and spectrum (default 1.0). Real music is
    /// clearly softer than the synthetic signal (~0.8 peak in the
    /// spectrum there); to drive presets comparably "hot", turn it up here.
    /// The AUDIBLE output stays unchanged — otherwise it would clip.
    void setGain(double factor);

    [[nodiscard]] bool ready() const { return m_frames > 0; }
    [[nodiscard]] double durationSeconds() const;
    [[nodiscard]] QString source() const { return m_source; }

    /**
     * @brief Fill the buffers for one frame
     * @param frameIndex 0-based; alone determines the read position
     * @param wave      target, @c kWaveFrames*2 values (interleaved L,R)
     * @param spec      target, @c kBins*2 values (interleaved L,R)
     */
    void fillFrame(std::int64_t frameIndex, float* wave, float* spec) const;

    /// Raw PCM (interleaved stereo, @c kSampleRate) — for the audible output
    [[nodiscard]] const std::vector<float>& pcm() const { return m_pcm; }
    /// Start offset in frames (not in samples)
    [[nodiscard]] std::int64_t startFrame() const { return m_startFrame; }

    /**
     * @brief Compute a music profile and write it as a C++ header (S74)
     *
     * Splits @p seconds from the start offset into frames of 1/60 s and records per
     * frame eight log-distributed band envelopes plus a beat track. From these
     * `SynthAudio.hpp` later synthesizes a signal that has the dynamics of the
     * recording without being the recording — and that both sides of a
     * reference comparison can generate identically.
     *
     * The loop length is rounded to a multiple of the detected beat distance,
     * so that the transition at the end falls on a beat instead of
     * in between.
     *
     * **Normalization per band, not global** (deliberate): in absolute terms
     * the upper bands of a recording lie dozens of times below the bass —
     * normalized globally they would be 0 almost throughout in the uint8 grid and the
     * signal would be dead at the top. The profile therefore carries the RELATIVE dynamics
     * per band; the absolute tonal balance is lost. For a
     * test signal that is the right trade.
     */
    bool writeProfile(const QString& targetFile, double seconds,
                         QString* errorText = nullptr) const;

private:
    std::vector<float> m_pcm;        ///< interleaved stereo @ kSampleRate
    std::int64_t m_frames = 0;       ///< Frames (not samples)
    std::int64_t m_startFrame = 0;
    double m_gain = 1.0;
    QString m_source;
};

/**
 * @brief Read-only device over the decoded PCM — feed for QAudioSink
 *
 * Pull mode: the audio output fetches its material itself, we write
 * nothing. Deliberately WITHOUT @c Q_OBJECT — the class declares no signals/slots
 * of its own, and QAudioSink gets by with those inherited from QIODevice.
 * When the file runs out, it starts over at the start offset (like the
 * frame feed).
 */
class PcmProvider : public QIODevice
{
public:
    explicit PcmProvider(const AudioFileSource& source);

    [[nodiscard]] bool isSequential() const override { return true; }

protected:
    qint64 readData(char* data, qint64 maxSize) override;
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    const AudioFileSource* m_source;
    std::int64_t m_pos = 0;  ///< Read position in samples (interleaved)
};

}  // namespace lumi::tool
