/**
 ****************************************************************************************
 * @file   IAudioEngine.hpp
 * @brief  Interface for Audio Engine (BASS abstraction)
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 1.0.0
 *
 * @details
 * ## Audio Engine Architecture
 *
 * ```
 * ┌─────────────────────────────────────────────────────────────┐
 * │                      IAudioEngine                           │
 * │  (Interface for audio backend abstraction)                  │
 * ├─────────────────────────────────────────────────────────────┤
 * │  • initialize() / shutdown()                                │
 * │  • getDevices() / setDevice()                               │
 * │  • createStream() / freeStream()                            │
 * │  • getVersion() / isInitialized()                           │
 * └──────────────────────────┬──────────────────────────────────┘
 *                            │
 *                            ▼
 * ┌─────────────────────────────────────────────────────────────┐
 * │                      BassEngine                              │
 * │  (Concrete BASS library implementation)                     │
 * └─────────────────────────────────────────────────────────────┘
 * ```
 *
 * The interface allows:
 * - Exchangeable audio backends (BASS, PortAudio, etc.)
 * - Simple mocking for unit tests
 * - Clear separation of abstraction and implementation
 ****************************************************************************************
 */

#pragma once

#include <QString>
#include <QStringList>
#include <atomic>
#include <vector>
#include <cstdint>
#include <functional>

// =============================================================================
// Forward Declarations
// =============================================================================

class IEventBus;

// =============================================================================
// Audio Device Info
// =============================================================================

/**
 * @struct AudioDeviceInfo
 * @brief Information about an audio output device
 */
struct AudioDeviceInfo
{
    int id = -1;                ///< Device ID (backend-specific)
    QString name;               ///< Device name
    QString driver;             ///< Driver name
    bool isDefault = false;     ///< Is this the default device?
    bool isEnabled = true;      ///< Is the device enabled/available?
    bool isLoopback = false;    ///< Is this a loopback device?
    int sampleRate = 44100;     ///< Preferred sample rate
    int channels = 2;           ///< Number of channels
};

// =============================================================================
// Audio Stream Handle
// =============================================================================

/**
 * @typedef AudioStreamHandle
 * @brief Opaque handle for audio streams
 */
using AudioStreamHandle = std::uint32_t;

/// Invalid stream handle constant
constexpr AudioStreamHandle INVALID_STREAM = 0;

/// Largest volume that `IAudioEngine::setVolume` accepts: 16 = +24 dB,
/// the highest gain of an audio clip in the Composer (S126, `kGainMaxDb`).
constexpr float kMaxVolume = 16.0f;

// =============================================================================
// Audio Generator
// =============================================================================

/**
 * @class IAudioGenerator
 * @brief A source that computes its sound itself (loop,
 *        docs/audio/Loop_Konzept.md §6) — as a source in the mixer, see
 *        `IAudioEngine::mixerAddGenerator`.
 */
class IAudioGenerator
{
public:
    virtual ~IAudioGenerator() = default;

    /**
     * @brief Write `frames` samples to `out`: stereo, float, left
     *        and right alternating, at the sample rate of the engine.
     *
     * Runs in the **audio thread** of the engine, in blocks of varying size:
     * allocate no memory, read no file, do not wait.
     */
    virtual void render(float* out, int frames) = 0;
};

// =============================================================================
// IAudioEngine Interface
// =============================================================================

/**
 * @class IAudioEngine
 * @brief Interface for low-level audio engine operations
 *
 * This interface abstracts the audio backend (BASS library) and provides:
 * - Device enumeration and selection
 * - Stream creation and management
 * - Engine initialization and shutdown
 */
class IAudioEngine
{
public:
    virtual ~IAudioEngine() = default;

    // =========================================================================
    // Initialization
    // =========================================================================

    /**
     * @brief Initialize the audio engine
     *
     * @param deviceId Device to use (-1 for default)
     * @param sampleRate Sample rate (44100, 48000, etc.)
     * @return true if initialization successful
     */
    virtual bool initialize(int deviceId = -1, int sampleRate = 44100) = 0;

    /**
     * @brief Shutdown the audio engine
     *
     * Releases all resources and stops all streams.
     */
    virtual void shutdown() = 0;

    /**
     * @brief Check if engine is initialized
     */
    [[nodiscard]] virtual bool isInitialized() const = 0;

    // =========================================================================
    // Device Management
    // =========================================================================

    /**
     * @brief Get list of available audio devices
     */
    [[nodiscard]] virtual std::vector<AudioDeviceInfo> getDevices() const = 0;

    /**
     * @brief Get current device ID
     */
    [[nodiscard]] virtual int getCurrentDevice() const = 0;

    /**
     * @brief Set output device
     *
     * @param deviceId Device ID from getDevices()
     * @return true if device change successful
     */
    virtual bool setDevice(int deviceId) = 0;

    /**
     * @brief Get current sample rate
     */
    [[nodiscard]] virtual int getSampleRate() const = 0;

    // =========================================================================
    // Stream Management
    // =========================================================================

    /**
     * @brief Create audio stream from file
     *
     * @param filePath Path to audio file
     * @return Stream handle or INVALID_STREAM on error
     */
    [[nodiscard]] virtual AudioStreamHandle createStream(const QString& filePath) = 0;

    /**
     * @brief Create loopback stream for system audio capture
     *
     * @return Stream handle or INVALID_STREAM on error
     */
    [[nodiscard]] virtual AudioStreamHandle createLoopbackStream() = 0;

    /**
     * @brief Free an audio stream
     *
     * @param stream Stream handle
     */
    virtual void freeStream(AudioStreamHandle stream) = 0;

    // =========================================================================
    // Stream Playback Control
    // =========================================================================

    /**
     * @brief Start/resume playback
     */
    virtual bool play(AudioStreamHandle stream) = 0;

    /**
     * @brief Pause playback
     */
    virtual bool pause(AudioStreamHandle stream) = 0;

    /**
     * @brief Stop playback and reset position
     */
    virtual bool stop(AudioStreamHandle stream) = 0;

    /**
     * @brief Check if stream is playing
     */
    [[nodiscard]] virtual bool isPlaying(AudioStreamHandle stream) const = 0;

    /**
     * @brief Check if stream is paused
     */
    [[nodiscard]] virtual bool isPaused(AudioStreamHandle stream) const = 0;

    // =========================================================================
    // Stream Properties
    // =========================================================================

    /**
     * @brief Get stream position in milliseconds
     */
    [[nodiscard]] virtual int getPositionMs(AudioStreamHandle stream) const = 0;

    /**
     * @brief Set stream position in milliseconds
     */
    virtual bool setPositionMs(AudioStreamHandle stream, int positionMs) = 0;

    /**
     * @brief Get stream duration in milliseconds
     */
    [[nodiscard]] virtual int getDurationMs(AudioStreamHandle stream) const = 0;

    /**
     * @brief Duration of a file in ms without playing it (S87: the playlist
     *        shows the length per title). 0 = unknown / not readable.
     *        Fast instead of exact: without a prior pass over the file — an estimate for MP3
     *        with variable bit rate and no length information.
     */
    [[nodiscard]] virtual int probeDurationMs(const QString& /*filePath*/) { return 0; }

    /**
     * @brief Envelope of a file: per `msPerValue` milliseconds the largest
     *        magnitude over all channels (0..1). Decodes the whole file —
     *        may be called from a thread of its own; `cancel` (optional)
     *        ends the work early. Empty = not readable. (S87: waveform
     *        in the panel "Lyrics Sync".)
     */
    [[nodiscard]] virtual std::vector<float> probePeaks(const QString& /*filePath*/,
                                                        int /* msPerValue */,
                                                        const std::atomic<bool>* /* cancel */ = nullptr)
    {
        return {};
    }

    /**
     * @brief Get/Set volume: 0 = silent, 1 = like the file, above that amplified
     *        (up to `kMaxVolume`, S126 — the gain of an audio clip).
     */
    [[nodiscard]] virtual float getVolume(AudioStreamHandle stream) const = 0;
    virtual bool setVolume(AudioStreamHandle stream, float volume) = 0;

    /**
     * @brief Playback tempo of a stream (S91, Lyrics Sync: tapping more slowly).
     *        `factor` 1.0 = as recorded, 0.5 = half as fast. Works via
     *        the sample rate — the pitch drops along with it. The position of the stream
     *        (`getPositionMs`) stays time in the title, not wall clock.
     *        Default false = the engine cannot do it.
     */
    virtual bool setTempo(AudioStreamHandle /*stream*/, float /* factor */) { return false; }

    // =========================================================================
    // Mixer (Composer seam N12, docs/ui/Composer_Konzept.md §4 and §12.2)
    // =========================================================================
    // Several files at once in ONE stream: what comes out of the mixer is the
    // sum of its sources with their levels — to be heard and measured in
    // the same place. The mixer is a stream like any other (`play`,
    // `pause`, `setVolume`, `getFFTData`, `freeStream` …). A source is not a
    // playable stream: only the calls here apply to it, plus `setVolume`
    // (its level in the mix), `getDurationMs` and the metadata.
    // Default everywhere: the engine cannot do it.

    /**
     * @brief Create a mixer (stereo, without buffer: a new level or a
     *        new position of a source is audible after a few tens of
     *        milliseconds). Without sources it plays silence and goes on running.
     * @return Stream handle or INVALID_STREAM
     */
    [[nodiscard]] virtual AudioStreamHandle createMixer() { return INVALID_STREAM; }

    /**
     * @brief Attach a file to the mixer as a source. It is at the start and
     *        **paused** — set position and level first, then
     *        `setSourcePaused(…, false)`.
     * @return Handle of the source or INVALID_STREAM
     */
    [[nodiscard]] virtual AudioStreamHandle mixerAddSource(AudioStreamHandle /*mixer*/,
                                                           const QString& /*filePath*/)
    {
        return INVALID_STREAM;
    }

    /** @brief Take a source out of its mixer and release it. */
    virtual void mixerRemoveSource(AudioStreamHandle /*source*/) {}

    /** @brief Position of a source in ms — the position that is audible right now. */
    [[nodiscard]] virtual int getSourcePositionMs(AudioStreamHandle /*source*/) const { return 0; }

    /** @brief Set a source to a position; whether it runs stays the same. */
    virtual bool setSourcePositionMs(AudioStreamHandle /*source*/, int /*positionMs*/) { return false; }

    /** @brief Pause a source or let it go on; the mixer runs on unaffected. */
    virtual bool setSourcePaused(AudioStreamHandle /*source*/, bool /*paused*/) { return false; }

    /** @brief Is the source currently delivering sound to the mixer (not paused, not at the end)? */
    [[nodiscard]] virtual bool isSourcePlaying(AudioStreamHandle /*source*/) const { return false; }

    /**
     * @brief Attach a source that computes itself to the mixer (loop,
     *        docs/audio/Loop_Konzept.md §6). It is **paused** — only
     *        `setSourcePaused(…, false)` lets the mixer fetch sound from it.
     *
     * The mixer calls `generator->render` in the audio thread. The generator keeps the
     * position itself: `setSourcePositionMs` changes nothing about it. The
     * generator belongs to the caller and must live until `mixerRemoveSource`
     * has returned.
     * @return Handle of the source or INVALID_STREAM
     */
    [[nodiscard]] virtual AudioStreamHandle mixerAddGenerator(AudioStreamHandle /*mixer*/,
                                                              IAudioGenerator* /*generator*/)
    {
        return INVALID_STREAM;
    }

    /**
     * @brief Switch the limiter on the mixer on or off (S126, Composer_Konzept
     *        §9g, L4 a). It keeps the sum of all sources below −0.1 dBFS instead of
     *        clipping it hard; what stays below passes through bit by
     *        bit. The visuals see the signal behind it (evidence G4).
     * @return false = no mixer, or the engine has no limiter
     */
    virtual bool setMixerLimiter(AudioStreamHandle /*mixer*/, bool /*an*/) { return false; }
    /// How many frames the limiter on the mixer has limited so far; −1 = none attached.
    [[nodiscard]] virtual long long mixerLimiterFrames(AudioStreamHandle /*mixer*/) const { return -1; }

    /**
     * @brief Decode a file completely: stereo, float, left and right
     *        alternating, converted to `sampleRate`; at most `maxSeconds`.
     *        For short sounds (samples of the loop), not for songs.
     *        Empty = not readable, or the engine cannot do it.
     */
    [[nodiscard]] virtual std::vector<float> decodeStereo(const QString& /*filePath*/, int /*sampleRate*/,
                                                          double /*maxSeconds*/ = 30.0)
    {
        return {};
    }

    /// Takes a piece of decoded sound: stereo, float, left and right
    /// alternating; false = cancel.
    using DecodeChunk = std::function<bool(const float* stereo, std::size_t frames)>;
    /**
     * @brief Decode an excerpt of a file piece by piece (S127,
     *        Composer_Konzept §9g, G5-3 a): from `startMs`, at most
     *        `lengthMs` (0 = to the end), stereo, converted to
     *        `sampleRate`. For songs — none of it is ever completely in memory.
     *        May run in a thread other than that of the user interface.
     * @return false = not readable, cancelled, or the engine cannot do it
     */
    virtual bool decodeStereoChunks(const QString& /*filePath*/, int /*sampleRate*/, std::int64_t /*startMs*/,
                                    std::int64_t /*lengthMs*/, const DecodeChunk& /*take*/)
    {
        return false;
    }

    // =========================================================================
    // Recording (loop, stage 11b: "Record sample"; docs/audio/Loop_Konzept.md §4h)
    // =========================================================================
    // One recording at a time: stereo, float, left and right alternating. The
    // engine collects what the input delivers until `recordStop` fetches it.
    // Default everywhere: the engine cannot do it.

    /** @brief The inputs. `isLoopback` = a capture of the output. */
    [[nodiscard]] virtual std::vector<AudioDeviceInfo> getRecordDevices() const { return {}; }

    /**
     * @brief Start a recording: from `deviceId` (-1 = the default input),
     *        at `sampleRate`, at most `maxSeconds` — after that it ends by
     *        itself (`isRecording` becomes false, the recorded sound stays until
     *        `recordStop`). A running recording is discarded.
     * @return false = no input, it cannot be opened, or the
     *         engine cannot do it
     */
    virtual bool recordStart(int /*deviceId*/, int /*sampleRate*/, double /*maxSeconds*/) { return false; }

    /** @brief Is a recording running? */
    [[nodiscard]] virtual bool isRecording() const { return false; }

    /** @brief This many samples (per side) have been recorded so far. */
    [[nodiscard]] virtual std::int64_t recordedFrames() const { return 0; }

    /** @brief The largest magnitude since the last call — for a level meter. */
    [[nodiscard]] virtual float recordLevel() { return 0.0f; }

    /**
     * @brief End the recording and fetch it. The input is released.
     * @return the recorded sound; empty = none was running, or nothing arrived
     */
    [[nodiscard]] virtual std::vector<float> recordStop() { return {}; }

    // --- Recording along with the playback (loop, stage 15k-1, decision Patrik WV10-1 a) ---
    // A clock of the playback — for example the position of a generator in samples, at
    // the rate of the recording. The engine reads it at every block that arrives and
    // remembers the pair (recorded up to here, clock). From this follows at which position
    // of the clock a recorded sample arrived; the latency is measured by whoever needs it.

    /// A block arrived: this many samples (per side) had been recorded after it,
    /// and this is what the clock showed.
    struct RecordClockMark
    {
        std::int64_t recorded = 0;
        std::int64_t clock = 0;
    };
    /// The clock for the next recordings; empty = none (no markers). It is read in the
    /// thread of the recording and must be safe there (for example a `std::atomic`).
    virtual void setRecordClock(std::function<std::int64_t()> /*clock*/) {}
    /// The markers of the running or most recently ended recording, in their order.
    [[nodiscard]] virtual std::vector<RecordClockMark> recordClockMarks() const { return {}; }

    // =========================================================================
    // FFT / Audio Analysis
    // =========================================================================

    /**
     * @brief Get FFT data for visualization
     *
     * @param stream Stream handle
     * @param[out] data Buffer to receive FFT data
     * @param size Number of FFT bins (256, 512, 1024, 2048, 4096, 8192)
     * @return true if data retrieved successfully
     */
    virtual bool getFFTData(AudioStreamHandle stream, float* data, int size) = 0;

    /**
     * @brief Get waveform data
     *
     * @param stream Stream handle
     * @param[out] data Buffer to receive waveform data
     * @param size Number of samples
     * @return true if data retrieved successfully
     */
    virtual bool getWaveformData(AudioStreamHandle stream, float* data, int size) = 0;

    /**
     * @brief Per-channel FFT (BASS_DATA_FFT_INDIVIDUAL): `data` receives
     *        size × channels interleaved bins (bin*channels + channel).
     *        Default returns false (engines without stereo FFT fall back to mono).
     */
    virtual bool getFFTDataStereo(AudioStreamHandle /*stream*/, float* /*data*/,
                                  int /*size*/)
    {
        return false;
    }

    /** @brief Channel count of a stream (1 mono, 2 stereo). Default 1. */
    virtual int getStreamChannels(AudioStreamHandle /*stream*/) { return 1; }

    /**
     * @brief Get channel levels
     *
     * @param stream Stream handle
     * @param[out] left Left channel level (0.0 - 1.0)
     * @param[out] right Right channel level (0.0 - 1.0)
     * @return true if levels retrieved successfully
     */
    virtual bool getChannelLevels(AudioStreamHandle stream, float& left, float& right) = 0;

    // =========================================================================
    // Metadata
    // =========================================================================

    /**
     * @brief Get track metadata
     *
     * @param stream Stream handle
     * @param[out] title Track title
     * @param[out] artist Artist name
     * @param[out] album Album name
     * @return true if metadata available
     */
    virtual bool getMetadata(AudioStreamHandle stream,
                             QString& title,
                             QString& artist,
                             QString& album) = 0;

    /**
     * @brief Further tags of the track (S86, Text node templates)
     *
     * @param[out] year Year (four digits where the tag allows)
     * @param[out] genre Genre name
     * @param[out] track Track number without the total
     * @return true if at least one of them was found
     */
    virtual bool getMetadataExtra(AudioStreamHandle /*stream*/, QString& year, QString& genre,
                                  QString& track)
    {
        year.clear();
        genre.clear();
        track.clear();
        return false;
    }

    /**
     * @brief Embedded lyrics of the track (S86, Lyrics node)
     *
     * @param[out] syncedLrc Synchronised lyrics as LRC text (from ID3 SYLT)
     * @param[out] plain Lyrics text as stored (ID3 USLT, Vorbis/APE/MP4 lyrics)
     * @return true if at least one of them was found
     */
    virtual bool getLyrics(AudioStreamHandle /*stream*/, QString& syncedLrc, QString& plain)
    {
        syncedLrc.clear();
        plain.clear();
        return false;
    }

    // =========================================================================
    // Engine Info
    // =========================================================================

    /**
     * @brief Get engine/library version string
     */
    [[nodiscard]] virtual QString getVersion() const = 0;

    /**
     * @brief Get last error message
     */
    [[nodiscard]] virtual QString getLastError() const = 0;

    /**
     * @brief Get last error code
     */
    [[nodiscard]] virtual int getLastErrorCode() const = 0;

    /**
     * @brief Playable file extensions, lower case, without dot (S84: audio browser,
     *        drops). Empty = unknown — the user interface then uses its default.
     */
    [[nodiscard]] virtual QStringList supportedExtensions() const { return {}; }
};
