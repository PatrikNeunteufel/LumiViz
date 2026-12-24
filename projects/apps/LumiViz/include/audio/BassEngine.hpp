/**
 ****************************************************************************************
 * @file   BassEngine.hpp
 * @brief  BASS Library Audio Engine Implementation
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 1.0.0
 *
 * @details
 * ## BASS Audio Library Integration
 *
 * This class wraps the BASS audio library (un4seen.com) for:
 * - Audio file playback (MP3, FLAC, WAV, OGG, etc.)
 * - System audio loopback capture
 * - FFT spectrum analysis
 * - Real-time audio data access
 *
 * ### BASS Library
 *
 * BASS is a widely-used audio library that supports:
 * - Multiple audio formats via plugins
 * - Low-latency playback
 * - Built-in FFT analysis
 * - WASAPI loopback for system audio capture
 *
 * @see https://www.un4seen.com/bass.html
 ****************************************************************************************
 */

#pragma once

#include "audio/IAudioEngine.hpp"

#include <QString>
#include <memory>

// =============================================================================
// BassEngine Implementation
// =============================================================================

/**
 * @class BassEngine
 * @brief BASS library audio engine implementation
 */
class BassEngine : public IAudioEngine
{
public:
    // =========================================================================
    // Construction / Destruction
    // =========================================================================

    BassEngine();
    ~BassEngine() override;

    // Non-copyable
    BassEngine(const BassEngine&) = delete;
    BassEngine& operator=(const BassEngine&) = delete;
    BassEngine(BassEngine&&) = delete;
    BassEngine& operator=(BassEngine&&) = delete;

    // =========================================================================
    // IAudioEngine Implementation
    // =========================================================================

    // Initialization
    bool initialize(int deviceId = -1, int sampleRate = 44100) override;
    void shutdown() override;
    [[nodiscard]] bool isInitialized() const override;

    // Device Management
    [[nodiscard]] std::vector<AudioDeviceInfo> getDevices() const override;
    [[nodiscard]] int getCurrentDevice() const override;
    bool setDevice(int deviceId) override;
    [[nodiscard]] int getSampleRate() const override;

    // Stream Management
    [[nodiscard]] AudioStreamHandle createStream(const QString& filePath) override;
    [[nodiscard]] AudioStreamHandle createLoopbackStream() override;
    void freeStream(AudioStreamHandle stream) override;

    // Playback Control
    bool play(AudioStreamHandle stream) override;
    bool pause(AudioStreamHandle stream) override;
    bool stop(AudioStreamHandle stream) override;
    [[nodiscard]] bool isPlaying(AudioStreamHandle stream) const override;
    [[nodiscard]] bool isPaused(AudioStreamHandle stream) const override;

    // Stream Properties
    [[nodiscard]] int getPositionMs(AudioStreamHandle stream) const override;
    bool setPositionMs(AudioStreamHandle stream, int positionMs) override;
    [[nodiscard]] int getDurationMs(AudioStreamHandle stream) const override;
    [[nodiscard]] int probeDurationMs(const QString& filePath) override;
    [[nodiscard]] std::vector<float> probePeaks(const QString& filePath, int msPerValue,
                                                const std::atomic<bool>* cancel) override;
    [[nodiscard]] float getVolume(AudioStreamHandle stream) const override;
    bool setVolume(AudioStreamHandle stream, float volume) override;
    bool setTempo(AudioStreamHandle stream, float factor) override;

    // Mixer (Composer seam N12) — BASSmix
    [[nodiscard]] AudioStreamHandle createMixer() override;
    [[nodiscard]] AudioStreamHandle mixerAddSource(AudioStreamHandle mixer,
                                                   const QString& filePath) override;
    void mixerRemoveSource(AudioStreamHandle source) override;
    [[nodiscard]] int getSourcePositionMs(AudioStreamHandle source) const override;
    bool setSourcePositionMs(AudioStreamHandle source, int positionMs) override;
    bool setSourcePaused(AudioStreamHandle source, bool paused) override;
    [[nodiscard]] bool isSourcePlaying(AudioStreamHandle source) const override;
    // Loop (docs/audio/Loop_Konzept.md §6)
    bool setMixerLimiter(AudioStreamHandle mixer, bool on) override;
    [[nodiscard]] long long mixerLimiterFrames(AudioStreamHandle mixer) const override;
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle mixer,
                                                      IAudioGenerator* generator) override;
    [[nodiscard]] std::vector<float> decodeStereo(const QString& filePath, int sampleRate,
                                                  double maxSeconds) override;
    bool decodeStereoChunks(const QString& filePath, int sampleRate, std::int64_t startMs, std::int64_t lengthMs,
                            const DecodeChunk& take) override;
    // Recording (loop, stage 11b) — runs beside the output, with or without `initialize`
    [[nodiscard]] std::vector<AudioDeviceInfo> getRecordDevices() const override;
    bool recordStart(int deviceId, int sampleRate, double maxSeconds) override;
    [[nodiscard]] bool isRecording() const override;
    [[nodiscard]] std::int64_t recordedFrames() const override;
    [[nodiscard]] float recordLevel() override;
    [[nodiscard]] std::vector<float> recordStop() override;
    void setRecordClock(std::function<std::int64_t()> clock) override;
    [[nodiscard]] std::vector<RecordClockMark> recordClockMarks() const override;

    // FFT / Audio Analysis
    bool getFFTData(AudioStreamHandle stream, float* data, int size) override;
    bool getWaveformData(AudioStreamHandle stream, float* data, int size) override;
    bool getFFTDataStereo(AudioStreamHandle stream, float* data, int size) override;
    int getStreamChannels(AudioStreamHandle stream) override;
    bool getChannelLevels(AudioStreamHandle stream, float& left, float& right) override;

    // Metadata
    bool getMetadata(AudioStreamHandle stream,
                     QString& title,
                     QString& artist,
                     QString& album) override;
    bool getMetadataExtra(AudioStreamHandle stream, QString& year, QString& genre,
                          QString& track) override;
    bool getLyrics(AudioStreamHandle stream, QString& syncedLrc, QString& plain) override;

    // Engine Info
    [[nodiscard]] QString getVersion() const override;
    [[nodiscard]] QString getLastError() const override;
    [[nodiscard]] int getLastErrorCode() const override;

    // =========================================================================
    // BASS-Specific Methods
    // =========================================================================

    /**
     * @brief Load BASS plugins from directory
     *
     * @param pluginDir Directory containing BASS plugins
     * @return Number of plugins loaded
     */
    int loadPlugins(const QString& pluginDir);

    /**
     * @brief Get list of supported file extensions
     */
    [[nodiscard]] QStringList supportedExtensions() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
