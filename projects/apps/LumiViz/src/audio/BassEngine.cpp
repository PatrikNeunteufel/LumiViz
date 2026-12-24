/**
 ****************************************************************************************
 * @file   BassEngine.cpp
 * @brief  BASS Library Audio Engine Implementation
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 1.0.0
 ****************************************************************************************
 */

#include "pch.h"
#include "audio/BassEngine.hpp"
#include "audio/Limiter.hpp"

#include <BasicLogger.h>

// BASS Library
#include <bass.h>
#include <bassmix.h>  // Composer seam N12: several files in one stream
// Note: basswasapi.h would be needed for loopback capture (future feature)

#include <QDir>
#include <QFileInfo>
#include <QByteArray>
#include <QCoreApplication>
#include <QRegularExpression>

#include <cmath>
#include <algorithm>
#include <atomic>
#include <limits>
#include <map>
#include <memory>
#include <mutex>

// =============================================================================
// Private Implementation
// =============================================================================

struct BassEngine::Impl
{
    bool initialized = false;
    int deviceId = -1;
    int sampleRate = 44100;
    int lastError = 0;
    QString lastErrorMsg;
    
    // Loaded plugins
    std::vector<HPLUGIN> plugins;
    
    // Supported extensions (built-in + plugins)
    QStringList extensions = {"mp3", "wav", "ogg", "aiff"};

    // --- Recording (loop, stage 11b) — the callback runs in a thread of BASS
    std::mutex recMutex;                 ///< protects `recData`
    std::vector<float> recData;          ///< Stereo, left and right alternating
    std::size_t recMax = 0;              ///< at most this many values (`maxSeconds`)
    /// Stage 15k-1 (WV10-1 a): the clock of the playback and one marker per block; both under `recMutex`.
    std::function<std::int64_t()> recClock;
    std::vector<IAudioEngine::RecordClockMark> recMarkers;
    std::atomic<bool> recActive{false};  ///< the callback is still collecting
    std::atomic<float> recPeak{0.0f};    ///< the largest magnitude since `recordLevel`
    HRECORD recChannel = 0;
    bool recOpen = false;                ///< `BASS_RecordInit` succeeded and has not been released yet

    // --- Limiter on the mixer (S126, L4 a): per mixer the DSP and its limiter.
    //     The limiter computes in the audio thread of BASS; it is created and removed
    //     here, only its counter is read (atomic).
    struct Limiter
    {
        HDSP dsp = 0;
        std::unique_ptr<MasterLimiter> limiter;
    };
    std::map<DWORD, Limiter> limiter;
};

// =============================================================================
// Helper Functions
// =============================================================================

namespace
{

/**
 * @brief Convert BASS error code to string
 */
QString bassErrorToString(int error)
{
    switch (error)
    {
        case BASS_OK:               return "OK";
        case BASS_ERROR_MEM:        return "Memory error";
        case BASS_ERROR_FILEOPEN:   return "Cannot open file";
        case BASS_ERROR_DRIVER:     return "Cannot find driver";
        case BASS_ERROR_BUFLOST:    return "Buffer lost";
        case BASS_ERROR_HANDLE:     return "Invalid handle";
        case BASS_ERROR_FORMAT:     return "Unsupported format";
        case BASS_ERROR_POSITION:   return "Invalid position";
        case BASS_ERROR_INIT:       return "BASS not initialized";
        case BASS_ERROR_START:      return "Output not started";
        case BASS_ERROR_ALREADY:    return "Already initialized";
        case BASS_ERROR_NOTAUDIO:   return "Not audio content";
        case BASS_ERROR_NOCHAN:     return "Cannot get channel";
        case BASS_ERROR_ILLTYPE:    return "Illegal type";
        case BASS_ERROR_ILLPARAM:   return "Illegal parameter";
        case BASS_ERROR_NO3D:       return "No 3D support";
        case BASS_ERROR_NOEAX:      return "No EAX support";
        case BASS_ERROR_DEVICE:     return "Illegal device number";
        case BASS_ERROR_NOPLAY:     return "Not playing";
        case BASS_ERROR_FREQ:       return "Illegal sample rate";
        case BASS_ERROR_NOTFILE:    return "Not a file stream";
        case BASS_ERROR_NOHW:       return "No hardware support";
        case BASS_ERROR_EMPTY:      return "Empty";
        case BASS_ERROR_NONET:      return "No internet connection";
        case BASS_ERROR_CREATE:     return "Cannot create file";
        case BASS_ERROR_NOFX:       return "Effects not available";
        case BASS_ERROR_NOTAVAIL:   return "Not available";
        case BASS_ERROR_DECODE:     return "Cannot decode";
        case BASS_ERROR_DX:         return "DirectX error";
        case BASS_ERROR_TIMEOUT:    return "Timeout";
        case BASS_ERROR_FILEFORM:   return "Unsupported file format";
        case BASS_ERROR_SPEAKER:    return "Unavailable speaker";
        case BASS_ERROR_VERSION:    return "Invalid version";
        case BASS_ERROR_CODEC:      return "Codec not available";
        case BASS_ERROR_ENDED:      return "Stream ended";
        case BASS_ERROR_UNKNOWN:    
        default:                    return "Unknown error";
    }
}

/**
 * @brief Get FFT flag for BASS based on size
 */
DWORD fftSizeToFlag(int size)
{
    switch (size)
    {
        case 256:   return BASS_DATA_FFT256;
        case 512:   return BASS_DATA_FFT512;
        case 1024:  return BASS_DATA_FFT1024;
        case 2048:  return BASS_DATA_FFT2048;
        case 4096:  return BASS_DATA_FFT4096;
        case 8192:  return BASS_DATA_FFT8192;
        default:    return BASS_DATA_FFT1024;
    }
}

} // anonymous namespace

// =============================================================================
// Construction / Destruction
// =============================================================================

BassEngine::BassEngine()
    : m_impl(std::make_unique<Impl>())
{
    BasicLogger::logDebug("BassEngine created");
}

BassEngine::~BassEngine()
{
    shutdown();
    BasicLogger::logDebug("BassEngine destroyed");
}

// =============================================================================
// Initialization
// =============================================================================

bool BassEngine::initialize(int deviceId, int sampleRate)
{
    if (m_impl->initialized)
    {
        BasicLogger::logWarning("BassEngine already initialized");
        return true;
    }

    BasicLogger::logInfo("Initializing BASS audio engine...");
    
    // Check BASS version
    DWORD version = BASS_GetVersion();
    BasicLogger::logInfo("BASS version: " + 
        std::to_string(HIBYTE(HIWORD(version))) + "." +
        std::to_string(LOBYTE(HIWORD(version))) + "." +
        std::to_string(HIBYTE(LOWORD(version))) + "." +
        std::to_string(LOBYTE(LOWORD(version))));

    // Use -1 for default device, otherwise use specified device
    int device = (deviceId < 0) ? -1 : deviceId;
    
    // Initialize BASS
    // BASS_DEVICE_FREQ: Use device's default sample rate
    // BASS_DEVICE_LATENCY: Calculate device latency
    if (!BASS_Init(device, sampleRate, BASS_DEVICE_LATENCY, nullptr, nullptr))
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logError("BASS_Init failed: " + m_impl->lastErrorMsg.toStdString());
        return false;
    }
    
    m_impl->initialized = true;
    m_impl->deviceId = device;
    m_impl->sampleRate = sampleRate;
    
    // -------------------------------------------------------------------------
    // Auto-load plugins from executable directory
    // -------------------------------------------------------------------------
    // BASS plugins (bassflac.dll, etc.) must be loaded for format support
    // and proper tag reading. Look in same directory as executable.
    QString exePath = QCoreApplication::applicationDirPath();
    int pluginCount = loadPlugins(exePath);
    if (pluginCount > 0)
    {
        BasicLogger::logInfo("Loaded " + std::to_string(pluginCount) + " BASS plugins");
    }
    else
    {
        BasicLogger::logWarning("No BASS plugins found in: " + exePath.toStdString());
    }
    
    // Get actual device info
    BASS_INFO info;
    if (BASS_GetInfo(&info))
    {
        BasicLogger::logInfo("Audio device initialized:");
        BasicLogger::logInfo("  Sample rate: " + std::to_string(info.freq) + " Hz");
        BasicLogger::logInfo("  Speakers: " + std::to_string(info.speakers));
        BasicLogger::logInfo("  Latency: " + std::to_string(info.latency) + " ms");
    }
    
    BasicLogger::logInfo("BASS audio engine initialized successfully");
    return true;
}

void BassEngine::shutdown()
{
    // a recording also runs without an output device: release the input first
    (void)recordStop();
    if (!m_impl->initialized)
    {
        return;
    }
    
    BasicLogger::logInfo("Shutting down BASS audio engine...");
    
    // Free all plugins
    for (HPLUGIN plugin : m_impl->plugins)
    {
        BASS_PluginFree(plugin);
    }
    m_impl->plugins.clear();
    
    // Free BASS
    BASS_Free();
    m_impl->limiter.clear();  // the mixers and their DSPs are gone together with BASS

    m_impl->initialized = false;
    m_impl->deviceId = -1;
    
    BasicLogger::logInfo("BASS audio engine shut down");
}

bool BassEngine::isInitialized() const
{
    return m_impl->initialized;
}

// =============================================================================
// Device Management
// =============================================================================

std::vector<AudioDeviceInfo> BassEngine::getDevices() const
{
    std::vector<AudioDeviceInfo> devices;
    
    BASS_DEVICEINFO info;
    for (int i = 0; BASS_GetDeviceInfo(i, &info); i++)
    {
        AudioDeviceInfo device;
        device.id = i;
        device.name = QString::fromLocal8Bit(info.name);
        device.driver = QString::fromLocal8Bit(info.driver ? info.driver : "");
        device.isDefault = (info.flags & BASS_DEVICE_DEFAULT) != 0;
        device.isEnabled = (info.flags & BASS_DEVICE_ENABLED) != 0;
        device.isLoopback = (info.flags & BASS_DEVICE_LOOPBACK) != 0;
        device.sampleRate = m_impl->sampleRate;
        device.channels = 2;  // BASS doesn't provide this directly
        
        devices.push_back(device);
    }
    
    return devices;
}

int BassEngine::getCurrentDevice() const
{
    return m_impl->deviceId;
}

bool BassEngine::setDevice(int deviceId)
{
    if (!m_impl->initialized)
    {
        m_impl->lastErrorMsg = "Engine not initialized";
        return false;
    }
    
    if (!BASS_SetDevice(deviceId))
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        return false;
    }
    
    m_impl->deviceId = deviceId;
    return true;
}

int BassEngine::getSampleRate() const
{
    return m_impl->sampleRate;
}

// =============================================================================
// Stream Management
// =============================================================================

AudioStreamHandle BassEngine::createStream(const QString& filePath)
{
    if (!m_impl->initialized)
    {
        m_impl->lastErrorMsg = "Engine not initialized";
        return INVALID_STREAM;
    }
    
    // Convert to local 8-bit encoding for BASS
    std::string path = filePath.toLocal8Bit().constData();
    
    // Create stream with float output for better quality
    // BASS_STREAM_PRESCAN: Pre-scan for accurate seeking
    // BASS_SAMPLE_FLOAT: Use floating-point sample data
    HSTREAM stream = BASS_StreamCreateFile(
        FALSE,              // Not from memory
        path.c_str(),       // File path
        0,                  // Offset
        0,                  // Length (0 = entire file)
        BASS_SAMPLE_FLOAT | BASS_STREAM_PRESCAN
    );
    
    if (stream == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logError("Failed to create stream: " + 
            m_impl->lastErrorMsg.toStdString() + " - " + filePath.toStdString());
        return INVALID_STREAM;
    }
    
    BasicLogger::logDebug("Created stream for: " + filePath.toStdString());
    return static_cast<AudioStreamHandle>(stream);
}

AudioStreamHandle BassEngine::createLoopbackStream()
{
    if (!m_impl->initialized)
    {
        m_impl->lastErrorMsg = "Engine not initialized";
        return INVALID_STREAM;
    }
    
    // Find loopback device
    BASS_DEVICEINFO info;
    int loopbackDevice = -1;
    
    for (int i = 0; BASS_GetDeviceInfo(i, &info); i++)
    {
        if ((info.flags & BASS_DEVICE_LOOPBACK) && (info.flags & BASS_DEVICE_ENABLED))
        {
            loopbackDevice = i;
            break;
        }
    }
    
    if (loopbackDevice < 0)
    {
        m_impl->lastErrorMsg = "No loopback device found";
        BasicLogger::logWarning("No loopback device available");
        return INVALID_STREAM;
    }
    
    // Initialize loopback recording
    // Note: This requires BASSWASAPI on Windows
    BasicLogger::logInfo("Loopback capture not fully implemented yet");
    m_impl->lastErrorMsg = "Loopback not implemented";
    return INVALID_STREAM;
}

void BassEngine::freeStream(AudioStreamHandle stream)
{
    if (stream != INVALID_STREAM)
    {
        BASS_StreamFree(static_cast<HSTREAM>(stream));
        // the DSP goes with the mixer; its limiter only after that
        m_impl->limiter.erase(static_cast<DWORD>(stream));
    }
}

// =============================================================================
// Playback Control
// =============================================================================

bool BassEngine::play(AudioStreamHandle stream)
{
    if (stream == INVALID_STREAM) return false;
    
    // FALSE = don't restart if already playing
    return BASS_ChannelPlay(static_cast<HSTREAM>(stream), FALSE) != 0;
}

bool BassEngine::pause(AudioStreamHandle stream)
{
    if (stream == INVALID_STREAM) return false;
    
    return BASS_ChannelPause(static_cast<HSTREAM>(stream)) != 0;
}

bool BassEngine::stop(AudioStreamHandle stream)
{
    if (stream == INVALID_STREAM) return false;
    
    BASS_ChannelStop(static_cast<HSTREAM>(stream));
    // Reset position to start
    BASS_ChannelSetPosition(static_cast<HSTREAM>(stream), 0, BASS_POS_BYTE);
    return true;
}

bool BassEngine::isPlaying(AudioStreamHandle stream) const
{
    if (stream == INVALID_STREAM) return false;
    
    return BASS_ChannelIsActive(static_cast<HSTREAM>(stream)) == BASS_ACTIVE_PLAYING;
}

bool BassEngine::isPaused(AudioStreamHandle stream) const
{
    if (stream == INVALID_STREAM) return false;
    
    return BASS_ChannelIsActive(static_cast<HSTREAM>(stream)) == BASS_ACTIVE_PAUSED;
}

// =============================================================================
// Stream Properties
// =============================================================================

int BassEngine::getPositionMs(AudioStreamHandle stream) const
{
    if (stream == INVALID_STREAM) return 0;
    
    QWORD bytes = BASS_ChannelGetPosition(static_cast<HSTREAM>(stream), BASS_POS_BYTE);
    double seconds = BASS_ChannelBytes2Seconds(static_cast<HSTREAM>(stream), bytes);
    return static_cast<int>(seconds * 1000.0);
}

bool BassEngine::setPositionMs(AudioStreamHandle stream, int positionMs)
{
    if (stream == INVALID_STREAM) return false;
    
    double seconds = positionMs / 1000.0;
    QWORD bytes = BASS_ChannelSeconds2Bytes(static_cast<HSTREAM>(stream), seconds);
    return BASS_ChannelSetPosition(static_cast<HSTREAM>(stream), bytes, BASS_POS_BYTE) != 0;
}

int BassEngine::getDurationMs(AudioStreamHandle stream) const
{
    if (stream == INVALID_STREAM) return 0;
    
    QWORD bytes = BASS_ChannelGetLength(static_cast<HSTREAM>(stream), BASS_POS_BYTE);
    double seconds = BASS_ChannelBytes2Seconds(static_cast<HSTREAM>(stream), bytes);
    return static_cast<int>(seconds * 1000.0);
}

int BassEngine::probeDurationMs(const QString& filePath)
{
    if (!m_impl->initialized) return 0;
    // Decode only, no output, no PRESCAN: the playlist asks for this
    // for every line — a pass over the whole file would be too expensive for that.
    const std::string path = filePath.toLocal8Bit().constData();
    const HSTREAM stream = BASS_StreamCreateFile(FALSE, path.c_str(), 0, 0, BASS_STREAM_DECODE);
    if (stream == 0) return 0;
    const QWORD bytes = BASS_ChannelGetLength(stream, BASS_POS_BYTE);
    const double seconds =
        bytes == static_cast<QWORD>(-1) ? 0.0 : BASS_ChannelBytes2Seconds(stream, bytes);
    BASS_StreamFree(stream);
    return seconds > 0.0 ? static_cast<int>(seconds * 1000.0) : 0;
}

std::vector<float> BassEngine::probePeaks(const QString& filePath, int msPerValue,
                                          const std::atomic<bool>* cancel)
{
    std::vector<float> out;
    if (!m_impl->initialized || msPerValue <= 0) return out;
    // Own decoding channel (no sound): independent of the playing stream,
    // hence also usable from a worker thread.
    const std::string path = filePath.toLocal8Bit().constData();
    const HSTREAM stream = BASS_StreamCreateFile(FALSE, path.c_str(), 0, 0,
                                                 BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT);
    if (stream == 0) return out;
    BASS_CHANNELINFO info{};
    BASS_ChannelGetInfo(stream, &info);
    const int channels = std::max<int>(1, static_cast<int>(info.chans));
    const int perValue = std::max<int>(1, static_cast<int>(info.freq) * msPerValue / 1000);  // Frames
    std::vector<float> buffer(static_cast<std::size_t>(perValue) * static_cast<std::size_t>(channels) * 64);
    float peak = 0.0f;
    int inValue = 0;
    while (cancel == nullptr || !cancel->load(std::memory_order_relaxed))
    {
        const DWORD bytesRead = BASS_ChannelGetData(
            stream, buffer.data(),
            static_cast<DWORD>(buffer.size() * sizeof(float)) | BASS_DATA_FLOAT);
        if (bytesRead == static_cast<DWORD>(-1) || bytesRead == 0) break;
        const std::size_t values = bytesRead / sizeof(float);
        for (std::size_t i = 0; i + static_cast<std::size_t>(channels) <= values;
             i += static_cast<std::size_t>(channels))
        {
            for (int k = 0; k < channels; ++k)
                peak = std::max(peak, std::abs(buffer[i + static_cast<std::size_t>(k)]));
            if (++inValue >= perValue)
            {
                out.push_back(std::min(1.0f, peak));
                peak = 0.0f;
                inValue = 0;
            }
        }
    }
    if (inValue > 0) out.push_back(std::min(1.0f, peak));
    BASS_StreamFree(stream);
    return out;
}

float BassEngine::getVolume(AudioStreamHandle stream) const
{
    if (stream == INVALID_STREAM) return 0.0f;
    
    float volume = 0.0f;
    BASS_ChannelGetAttribute(static_cast<HSTREAM>(stream), BASS_ATTRIB_VOL, &volume);
    return volume;
}

bool BassEngine::setVolume(AudioStreamHandle stream, float volume)
{
    if (stream == INVALID_STREAM) return false;
    
    // above 1 BASS amplifies (S126: the gain of an audio clip in the Composer, up to
    // +24 dB = factor 16); before, this stopped at 1, and a gain above
    // 0 dB never arrived (evidenced in the case "Evidence G4" in test_ComposerNahtMixer)
    volume = std::clamp(volume, 0.0f, kMaxVolume);
    return BASS_ChannelSetAttribute(static_cast<HSTREAM>(stream), BASS_ATTRIB_VOL, volume) != 0;
}

bool BassEngine::setTempo(AudioStreamHandle stream, float factor)
{
    if (stream == INVALID_STREAM) return false;

    // Via the sample rate (decision L6-4 a, without bass_fx): the pitch drops
    // along with it. The rate of the file is in the channel info and stays there —
    // so BASS_ChannelBytes2Seconds goes on computing in time of the title.
    BASS_CHANNELINFO info{};
    if (BASS_ChannelGetInfo(static_cast<HSTREAM>(stream), &info) == 0 || info.freq == 0)
        return false;
    factor = std::clamp(factor, 0.25f, 2.0f);
    return BASS_ChannelSetAttribute(static_cast<HSTREAM>(stream), BASS_ATTRIB_FREQ,
                                    static_cast<float>(info.freq) * factor) != 0;
}

// =============================================================================
// Mixer (Composer seam N12, docs/ui/Composer_Konzept.md §4 and §12.2)
// =============================================================================

namespace
{

/// The DSP of the limiter: the mixer computes in floating point, stereo (`createMixer`).
void CALLBACK limiterDsp(HDSP, DWORD, void* buffer, DWORD length, void* limiter)
{
    static_cast<MasterLimiter*>(limiter)->process(static_cast<float*>(buffer), length / (2 * sizeof(float)));
}

}  // namespace

bool BassEngine::setMixerLimiter(AudioStreamHandle mixer, bool on)
{
    if (mixer == INVALID_STREAM || !m_impl->initialized) return false;
    const auto handle = static_cast<DWORD>(mixer);
    const auto present = m_impl->limiter.find(handle);
    if (!on)
    {
        if (present != m_impl->limiter.end())
        {
            BASS_ChannelRemoveDSP(handle, present->second.dsp);  // after that BASS no longer calls it
            m_impl->limiter.erase(present);
        }
        return true;
    }
    if (present != m_impl->limiter.end()) return true;
    Impl::Limiter fresh;
    fresh.limiter = std::make_unique<MasterLimiter>(m_impl->sampleRate);
    fresh.dsp = BASS_ChannelSetDSP(handle, &limiterDsp, fresh.limiter.get(), 0);
    if (fresh.dsp == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        return false;
    }
    m_impl->limiter.emplace(handle, std::move(fresh));
    return true;
}

long long BassEngine::mixerLimiterFrames(AudioStreamHandle mixer) const
{
    const auto present = m_impl->limiter.find(static_cast<DWORD>(mixer));
    if (present == m_impl->limiter.end()) return -1;
    return static_cast<long long>(present->second.limiter->limitedFrames());
}

AudioStreamHandle BassEngine::createMixer()
{
    if (!m_impl->initialized)
    {
        m_impl->lastErrorMsg = "Engine not initialized";
        return INVALID_STREAM;
    }
    // NONSTOP: without sources silence instead of a stall — a gap between two
    // songs does not stop the mixer.
    const HSTREAM mixer = BASS_Mixer_StreamCreate(static_cast<DWORD>(m_impl->sampleRate), 2,
                                                  BASS_SAMPLE_FLOAT | BASS_MIXER_NONSTOP);
    if (mixer == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logError("Failed to create mixer: " + m_impl->lastErrorMsg.toStdString());
        return INVALID_STREAM;
    }
    // Without playback buffer: with the default (0.5 s) a new level
    // of a source would reach the ear only after about 460 ms, without it after about 30 ms
    // (measured, test_ComposerEvidenceAudio.cpp).
    BASS_ChannelSetAttribute(mixer, BASS_ATTRIB_BUFFER, 0.0f);
    return static_cast<AudioStreamHandle>(mixer);
}

AudioStreamHandle BassEngine::mixerAddSource(AudioStreamHandle mixer, const QString& filePath)
{
    if (!m_impl->initialized || mixer == INVALID_STREAM) return INVALID_STREAM;

    // A source is decoded, not played — the mixer outputs the sound.
    const std::string path = filePath.toLocal8Bit().constData();
    const HSTREAM source = BASS_StreamCreateFile(
        FALSE, path.c_str(), 0, 0, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT | BASS_STREAM_PRESCAN);
    if (source == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logError("Failed to create mixer source: " + m_impl->lastErrorMsg.toStdString() +
                              " - " + filePath.toStdString());
        return INVALID_STREAM;
    }
    if (BASS_Mixer_StreamAddChannel(static_cast<HSTREAM>(mixer), source, BASS_MIXER_CHAN_PAUSE) == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BASS_StreamFree(source);
        return INVALID_STREAM;
    }
    return static_cast<AudioStreamHandle>(source);
}

void BassEngine::mixerRemoveSource(AudioStreamHandle source)
{
    if (source == INVALID_STREAM) return;
    BASS_Mixer_ChannelRemove(static_cast<DWORD>(source));
    BASS_StreamFree(static_cast<HSTREAM>(source));
}

int BassEngine::getSourcePositionMs(AudioStreamHandle source) const
{
    if (source == INVALID_STREAM) return 0;
    // The position in the mixer, not that of the decoded channel: the latter is ahead by
    // what the mixer has already fetched.
    const QWORD bytes = BASS_Mixer_ChannelGetPosition(static_cast<DWORD>(source), BASS_POS_BYTE);
    if (bytes == static_cast<QWORD>(-1)) return 0;
    return static_cast<int>(BASS_ChannelBytes2Seconds(static_cast<DWORD>(source), bytes) * 1000.0);
}

bool BassEngine::setSourcePositionMs(AudioStreamHandle source, int positionMs)
{
    if (source == INVALID_STREAM) return false;
    const QWORD bytes =
        BASS_ChannelSeconds2Bytes(static_cast<DWORD>(source), std::max(0, positionMs) / 1000.0);
    return BASS_Mixer_ChannelSetPosition(static_cast<DWORD>(source), bytes, BASS_POS_BYTE) != 0;
}

bool BassEngine::setSourcePaused(AudioStreamHandle source, bool paused)
{
    if (source == INVALID_STREAM) return false;
    return BASS_Mixer_ChannelFlags(static_cast<DWORD>(source), paused ? BASS_MIXER_CHAN_PAUSE : 0,
                                   BASS_MIXER_CHAN_PAUSE) != static_cast<DWORD>(-1);
}

bool BassEngine::isSourcePlaying(AudioStreamHandle source) const
{
    if (source == INVALID_STREAM) return false;
    return BASS_Mixer_ChannelIsActive(static_cast<DWORD>(source)) == BASS_ACTIVE_PLAYING;
}

namespace
{

/// Callback of a source that computes itself — runs in the audio thread of BASS.
DWORD CALLBACK generatorProc(HSTREAM /*handle*/, void* buffer, DWORD length, void* user)
{
    const int frames = static_cast<int>(length / (2 * sizeof(float)));
    static_cast<IAudioGenerator*>(user)->render(static_cast<float*>(buffer), frames);
    return static_cast<DWORD>(frames * 2 * sizeof(float));
}

}  // namespace

AudioStreamHandle BassEngine::mixerAddGenerator(AudioStreamHandle mixer, IAudioGenerator* generator)
{
    if (!m_impl->initialized || mixer == INVALID_STREAM || generator == nullptr) return INVALID_STREAM;

    const HSTREAM source = BASS_StreamCreate(static_cast<DWORD>(m_impl->sampleRate), 2,
                                             BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT, &generatorProc, generator);
    if (source == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logError("Failed to create generator source: " + m_impl->lastErrorMsg.toStdString());
        return INVALID_STREAM;
    }
    // NORAMPIN: otherwise the mixer fades in the start of a source — the
    // first beat would lose its onset.
    if (BASS_Mixer_StreamAddChannel(static_cast<HSTREAM>(mixer), source,
                                    BASS_MIXER_CHAN_PAUSE | BASS_MIXER_CHAN_NORAMPIN) == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BASS_StreamFree(source);
        return INVALID_STREAM;
    }
    return static_cast<AudioStreamHandle>(source);
}

std::vector<float> BassEngine::decodeStereo(const QString& filePath, int sampleRate, double maxSeconds)
{
    if (!m_impl->initialized || sampleRate <= 0 || maxSeconds <= 0.0) return {};

    const std::string path = filePath.toLocal8Bit().constData();
    const HSTREAM source = BASS_StreamCreateFile(
        FALSE, path.c_str(), 0, 0, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT | BASS_STREAM_PRESCAN);
    if (source == 0) return {};
    // A decoding mixer converts to stereo and to the sample rate;
    // END: it ends with its source.
    const HSTREAM mixer = BASS_Mixer_StreamCreate(static_cast<DWORD>(sampleRate), 2,
                                                  BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT | BASS_MIXER_END);
    if (mixer == 0 || BASS_Mixer_StreamAddChannel(mixer, source, BASS_MIXER_CHAN_NORAMPIN) == 0)
    {
        if (mixer != 0) BASS_StreamFree(mixer);
        BASS_StreamFree(source);
        return {};
    }

    const auto maximum = static_cast<std::size_t>(maxSeconds * sampleRate) * 2;
    std::vector<float> data;
    std::vector<float> block(16384);
    while (data.size() < maximum)
    {
        const DWORD bytesRead = BASS_ChannelGetData(
            mixer, block.data(), static_cast<DWORD>(block.size() * sizeof(float)) | BASS_DATA_FLOAT);
        if (bytesRead == static_cast<DWORD>(-1) || bytesRead == 0) break;
        data.insert(data.end(), block.begin(), block.begin() + static_cast<std::ptrdiff_t>(bytesRead / sizeof(float)));
    }
    if (data.size() > maximum) data.resize(maximum);
    BASS_StreamFree(mixer);
    BASS_StreamFree(source);
    return data;
}

bool BassEngine::decodeStereoChunks(const QString& filePath, int sampleRate, std::int64_t startMs,
                                    std::int64_t lengthMs, const DecodeChunk& take)
{
    if (!m_impl->initialized || sampleRate <= 0 || !take) return false;

    // PRESCAN: so that the jump to the start of the excerpt is exact even in an
    // MP3 with variable bit rate
    const std::string path = filePath.toLocal8Bit().constData();
    const HSTREAM source = BASS_StreamCreateFile(
        FALSE, path.c_str(), 0, 0, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT | BASS_STREAM_PRESCAN);
    if (source == 0) return false;
    if (startMs > 0)
    {
        const QWORD position = BASS_ChannelSeconds2Bytes(source, static_cast<double>(startMs) / 1000.0);
        if (BASS_ChannelSetPosition(source, position, BASS_POS_BYTE) == 0)
        {
            BASS_StreamFree(source);
            return false;
        }
    }
    // like decodeStereo: a decoding mixer converts to stereo and to the rate
    const HSTREAM mixer = BASS_Mixer_StreamCreate(static_cast<DWORD>(sampleRate), 2,
                                                  BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT | BASS_MIXER_END);
    if (mixer == 0 || BASS_Mixer_StreamAddChannel(mixer, source, BASS_MIXER_CHAN_NORAMPIN) == 0)
    {
        if (mixer != 0) BASS_StreamFree(mixer);
        BASS_StreamFree(source);
        return false;
    }

    const std::uint64_t maximum =
        lengthMs > 0 ? static_cast<std::uint64_t>(lengthMs) * static_cast<std::uint64_t>(sampleRate) / 1000u
                     : std::numeric_limits<std::uint64_t>::max();
    std::uint64_t handedOver = 0;
    bool advance = true;
    std::vector<float> block(16384);
    while (advance && handedOver < maximum)
    {
        const DWORD bytesRead = BASS_ChannelGetData(
            mixer, block.data(), static_cast<DWORD>(block.size() * sizeof(float)) | BASS_DATA_FLOAT);
        if (bytesRead == static_cast<DWORD>(-1) || bytesRead == 0) break;
        const auto frames = std::min<std::uint64_t>(bytesRead / (2 * sizeof(float)), maximum - handedOver);
        advance = take(block.data(), static_cast<std::size_t>(frames));
        handedOver += frames;
    }
    BASS_StreamFree(mixer);
    BASS_StreamFree(source);
    return advance;
}

// =============================================================================
// Recording (loop, stage 11b) — evidence: test_LoopEvidenceRecording.cpp
// =============================================================================

namespace
{

/// How often BASS delivers a block, in milliseconds (default of BASS: 100).
/// Shorter, so that a level meter follows smoothly.
constexpr DWORD kRecPeriodMs = 25;

}  // namespace

std::vector<AudioDeviceInfo> BassEngine::getRecordDevices() const
{
    std::vector<AudioDeviceInfo> devices;
    BASS_DEVICEINFO info;
    for (DWORD i = 0; BASS_RecordGetDeviceInfo(i, &info) != 0; ++i)
    {
        AudioDeviceInfo device;
        device.id = static_cast<int>(i);
        device.name = QString::fromLocal8Bit(info.name != nullptr ? info.name : "");
        device.driver = QString::fromLocal8Bit(info.driver != nullptr ? info.driver : "");
        device.isDefault = (info.flags & BASS_DEVICE_DEFAULT) != 0;
        device.isEnabled = (info.flags & BASS_DEVICE_ENABLED) != 0;
        device.isLoopback = (info.flags & BASS_DEVICE_LOOPBACK) != 0;
        device.sampleRate = m_impl->sampleRate;
        device.channels = 2;
        devices.push_back(device);
    }
    return devices;
}

bool BassEngine::recordStart(int deviceId, int sampleRate, double maxSeconds)
{
    (void)recordStop();  // a running recording is discarded
    if (sampleRate <= 0 || maxSeconds <= 0.0) return false;

    if (BASS_RecordInit(deviceId) == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logWarning("BASS_RecordInit failed: " + m_impl->lastErrorMsg.toStdString());
        return false;
    }
    m_impl->recOpen = true;
    {
        const std::lock_guard<std::mutex> lock(m_impl->recMutex);
        m_impl->recData.clear();
        m_impl->recMarkers.clear();
        m_impl->recMax = static_cast<std::size_t>(maxSeconds * sampleRate) * 2;
    }
    m_impl->recPeak.store(0.0f);
    m_impl->recActive.store(true);

    // the callback: append until `recMax` is full — then the recording ends by itself
    RECORDPROC* proc = [](HRECORD, const void* buffer, DWORD length, void* user) -> BOOL {
        auto* impl = static_cast<Impl*>(user);
        const auto* values = static_cast<const float*>(buffer);
        std::size_t number = length / sizeof(float);
        number -= number % 2;
        float peak = impl->recPeak.load();
        for (std::size_t i = 0; i < number; ++i) peak = std::max(peak, std::abs(values[i]));
        impl->recPeak.store(peak);
        const std::lock_guard<std::mutex> lock(impl->recMutex);
        if (!impl->recActive.load()) return FALSE;
        const std::size_t free = impl->recMax > impl->recData.size() ? impl->recMax - impl->recData.size() : 0;
        const std::size_t take = std::min(number, free);
        impl->recData.insert(impl->recData.end(), values, values + take);
        // Stage 15k-1 (WV10-1 a): where the clock of the playback was when this block arrived
        if (impl->recClock)
            impl->recMarkers.push_back({static_cast<std::int64_t>(impl->recData.size() / 2), impl->recClock()});
        if (take < number || impl->recData.size() >= impl->recMax)
        {
            impl->recActive.store(false);
            return FALSE;  // full: BASS ends the recording
        }
        return TRUE;
    };
    m_impl->recChannel = BASS_RecordStart(static_cast<DWORD>(sampleRate), 2,
                                          MAKELONG(BASS_SAMPLE_FLOAT, kRecPeriodMs), proc, m_impl.get());
    if (m_impl->recChannel == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logWarning("BASS_RecordStart failed: " + m_impl->lastErrorMsg.toStdString());
        m_impl->recActive.store(false);
        BASS_RecordFree();
        m_impl->recOpen = false;
        return false;
    }
    return true;
}

bool BassEngine::isRecording() const
{
    return m_impl->recActive.load();
}

std::int64_t BassEngine::recordedFrames() const
{
    const std::lock_guard<std::mutex> lock(m_impl->recMutex);
    return static_cast<std::int64_t>(m_impl->recData.size() / 2);
}

void BassEngine::setRecordClock(std::function<std::int64_t()> clock)
{
    const std::lock_guard<std::mutex> lock(m_impl->recMutex);
    m_impl->recClock = std::move(clock);
}

std::vector<IAudioEngine::RecordClockMark> BassEngine::recordClockMarks() const
{
    const std::lock_guard<std::mutex> lock(m_impl->recMutex);
    return m_impl->recMarkers;
}

float BassEngine::recordLevel()
{
    return m_impl->recPeak.exchange(0.0f);
}

std::vector<float> BassEngine::recordStop()
{
    if (!m_impl->recOpen) return {};
    {
        // from here on the callback accepts nothing more
        const std::lock_guard<std::mutex> lock(m_impl->recMutex);
        m_impl->recActive.store(false);
    }
    // stop releases the channel; after an end by itself it is already released (then the call fails — fine)
    if (m_impl->recChannel != 0) BASS_ChannelStop(m_impl->recChannel);
    m_impl->recChannel = 0;
    BASS_RecordFree();  // release the input: the microphone symbol of Windows disappears
    m_impl->recOpen = false;
    const std::lock_guard<std::mutex> lock(m_impl->recMutex);
    std::vector<float> data = std::move(m_impl->recData);
    m_impl->recData.clear();
    return data;
}

// =============================================================================
// FFT / Audio Analysis
// =============================================================================

bool BassEngine::getFFTData(AudioStreamHandle stream, float* data, int size)
{
    if (stream == INVALID_STREAM || data == nullptr) return false;
    
    DWORD flag = fftSizeToFlag(size);
    
    // Get FFT data
    // BASS returns actual float values, not indices
    int result = BASS_ChannelGetData(static_cast<HSTREAM>(stream), data, flag);
    
    if (result == -1)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        return false;
    }
    
    return true;
}

bool BassEngine::getWaveformData(AudioStreamHandle stream, float* data, int size)
{
    if (stream == INVALID_STREAM || data == nullptr) return false;
    
    // Request float samples
    int bytesNeeded = size * sizeof(float);
    int result = BASS_ChannelGetData(
        static_cast<HSTREAM>(stream), 
        data, 
        bytesNeeded | BASS_DATA_FLOAT
    );
    
    if (result == -1)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        return false;
    }
    
    return true;
}

bool BassEngine::getFFTDataStereo(AudioStreamHandle stream, float* data, int size)
{
    if (stream == INVALID_STREAM || data == nullptr) return false;
    // FFT_INDIVIDUAL: one FFT per channel, results interleaved (bin*chans + chan).
    const DWORD flag = fftSizeToFlag(size) | BASS_DATA_FFT_INDIVIDUAL;
    const int result = BASS_ChannelGetData(static_cast<HSTREAM>(stream), data, flag);
    if (result == -1)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        return false;
    }
    return true;
}

int BassEngine::getStreamChannels(AudioStreamHandle stream)
{
    if (stream == INVALID_STREAM) return 1;
    BASS_CHANNELINFO info;
    if (!BASS_ChannelGetInfo(static_cast<HSTREAM>(stream), &info)) return 1;
    return info.chans > 0 ? static_cast<int>(info.chans) : 1;
}

bool BassEngine::getChannelLevels(AudioStreamHandle stream, float& left, float& right)
{
    if (stream == INVALID_STREAM) return false;
    
    // Get stereo levels
    DWORD level = BASS_ChannelGetLevel(static_cast<HSTREAM>(stream));
    
    if (level == static_cast<DWORD>(-1))
    {
        m_impl->lastError = BASS_ErrorGetCode();
        return false;
    }
    
    // LOWORD = left channel, HIWORD = right channel
    // Values are 0-32768
    left = static_cast<float>(LOWORD(level)) / 32768.0f;
    right = static_cast<float>(HIWORD(level)) / 32768.0f;
    
    return true;
}

// =============================================================================
// Metadata
// =============================================================================

// =============================================================================
// ID3v2 Tag Parser Helper
// =============================================================================

namespace
{

/**
 * @brief Parse a single ID3v2 text frame
 *
 * ID3v2 text frames have an encoding byte followed by the text:
 * - 0x00: ISO-8859-1 (Latin-1)
 * - 0x01: UTF-16 with BOM
 * - 0x02: UTF-16BE without BOM
 * - 0x03: UTF-8
 */
QString parseId3v2TextFrame(const char* data, int size)
{
    if (size < 1) return QString();
    
    unsigned char encoding = static_cast<unsigned char>(data[0]);
    const char* text = data + 1;
    int textSize = size - 1;
    
    if (textSize <= 0) return QString();
    
    switch (encoding)
    {
        case 0:  // ISO-8859-1 (Latin-1)
            return QString::fromLatin1(text, textSize).trimmed();
            
        case 1:  // UTF-16 with BOM
        {
            if (textSize < 2) return QString();
            
            // Check BOM
            unsigned char bom1 = static_cast<unsigned char>(text[0]);
            unsigned char bom2 = static_cast<unsigned char>(text[1]);
            
            if (bom1 == 0xFF && bom2 == 0xFE)
            {
                // Little-endian UTF-16
                return QString::fromUtf16(
                    reinterpret_cast<const char16_t*>(text + 2),
                    (textSize - 2) / 2).trimmed();
            }
            else if (bom1 == 0xFE && bom2 == 0xFF)
            {
                // Big-endian UTF-16 - need to swap bytes
                QByteArray swapped;
                swapped.reserve(textSize - 2);
                for (int i = 2; i + 1 < textSize; i += 2)
                {
                    swapped.append(text[i + 1]);
                    swapped.append(text[i]);
                }
                return QString::fromUtf16(
                    reinterpret_cast<const char16_t*>(swapped.constData()),
                    swapped.size() / 2).trimmed();
            }
            // No valid BOM, try as UTF-16LE anyway
            return QString::fromUtf16(
                reinterpret_cast<const char16_t*>(text),
                textSize / 2).trimmed();
        }
            
        case 2:  // UTF-16BE without BOM
        {
            // Swap bytes for big-endian
            QByteArray swapped;
            swapped.reserve(textSize);
            for (int i = 0; i + 1 < textSize; i += 2)
            {
                swapped.append(text[i + 1]);
                swapped.append(text[i]);
            }
            return QString::fromUtf16(
                reinterpret_cast<const char16_t*>(swapped.constData()),
                swapped.size() / 2).trimmed();
        }
            
        case 3:  // UTF-8
            return QString::fromUtf8(text, textSize).trimmed();
            
        default:
            // Unknown encoding, try Latin-1 as fallback
            return QString::fromLatin1(text, textSize).trimmed();
    }
}

/**
 * @brief Parse ID3v2 tags from raw data
 *
 * ID3v2 structure:
 * - Header (10 bytes): "ID3" + version + flags + size
 * - Frames: Frame ID (4 bytes) + Size (4 bytes) + Flags (2 bytes) + Data
 */
/// A text from an ID3v2 frame up to its null character (S86). `enc` as
/// in parseId3v2TextFrame; `pos` moves behind the terminator.
QString id3ToNull(const char* data, int size, unsigned char enc, int& pos)
{
    const int start = pos;
    const bool wide = enc == 1 || enc == 2;
    int end = start;
    if (wide)
    {
        while (end + 1 < size && !(data[end] == 0 && data[end + 1] == 0)) end += 2;
        pos = std::min(size, end + 2);
    }
    else
    {
        while (end < size && data[end] != 0) ++end;
        pos = std::min(size, end + 1);
    }
    const int n = std::max(0, std::min(end, size) - start);
    if (n == 0) return QString();
    switch (enc)
    {
    case 1:
    {
        const auto b0 = static_cast<unsigned char>(data[start]);
        const auto b1 = n > 1 ? static_cast<unsigned char>(data[start + 1]) : 0;
        const bool be = b0 == 0xFE && b1 == 0xFF;
        const int from = (b0 == 0xFF && b1 == 0xFE) || be ? 2 : 0;
        QString s;
        for (int i = start + from; i + 1 < start + n; i += 2)
        {
            const auto lo = static_cast<unsigned char>(data[be ? i + 1 : i]);
            const auto hi = static_cast<unsigned char>(data[be ? i : i + 1]);
            s.append(QChar(static_cast<char16_t>(lo | (hi << 8))));
        }
        return s;
    }
    case 2:
    {
        QString s;
        for (int i = start; i + 1 < start + n; i += 2)
            s.append(QChar(static_cast<char16_t>(
                static_cast<unsigned char>(data[i + 1]) |
                (static_cast<unsigned char>(data[i]) << 8))));
        return s;
    }
    case 3:
        return QString::fromUtf8(data + start, n);
    default:
        return QString::fromLatin1(data + start, n);
    }
}

/// USLT (unsynchronised lyrics): encoding, language (3), description, text.
QString parseId3v2Uslt(const char* data, int size)
{
    if (size < 5) return QString();
    const auto enc = static_cast<unsigned char>(data[0]);
    int pos = 4;
    id3ToNull(data, size, enc, pos);  // Description
    QString text = id3ToNull(data, size, enc, pos);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return text.trimmed();
}

/// SYLT (synchronised lyrics) -> LRC text. Encoding, language (3),
/// time format (2 = milliseconds), content type, description; then per entry
/// text + terminator + 4 bytes of time. An entry that starts with a line
/// break (or the first one) opens a line; the others are words
/// of the same line. Time format 1 (MPEG frames) is not read.
QString parseId3v2Sylt(const char* data, int size)
{
    if (size < 7) return QString();
    const auto enc = static_cast<unsigned char>(data[0]);
    if (static_cast<unsigned char>(data[4]) != 2) return QString();
    int pos = 6;
    id3ToNull(data, size, enc, pos);  // Description
    const auto marker = [](quint32 ms) {
        return QStringLiteral("%1:%2.%3")
            .arg(ms / 60000, 2, 10, QLatin1Char('0'))
            .arg((ms / 1000) % 60, 2, 10, QLatin1Char('0'))
            .arg((ms % 1000) / 10, 2, 10, QLatin1Char('0'));
    };
    QString lrc;
    bool first = true;
    while (pos < size)
    {
        QString text = id3ToNull(data, size, enc, pos);
        if (pos + 4 > size) break;
        const quint32 ms = (static_cast<quint32>(static_cast<unsigned char>(data[pos])) << 24) |
                           (static_cast<quint32>(static_cast<unsigned char>(data[pos + 1])) << 16) |
                           (static_cast<quint32>(static_cast<unsigned char>(data[pos + 2])) << 8) |
                           static_cast<quint32>(static_cast<unsigned char>(data[pos + 3]));
        pos += 4;
        const bool newLine = first || text.startsWith(QLatin1Char('\n')) ||
                               text.startsWith(QLatin1Char('\r'));
        text.remove(QLatin1Char('\r'));
        text.remove(QLatin1Char('\n'));
        if (newLine)
        {
            if (!first) lrc += QLatin1Char('\n');
            lrc += QLatin1Char('[') + marker(ms) + QLatin1Char(']') + text;
        }
        else
        {
            lrc += QLatin1Char('<') + marker(ms) + QLatin1Char('>') + text;
        }
        first = false;
    }
    return lrc;
}

bool parseId3v2Tags(const char* data, QString& title, QString& artist, QString& album,
                    QString* year = nullptr, QString* genre = nullptr,
                    QString* track = nullptr, QString* uslt = nullptr,
                    QString* sylt = nullptr)
{
    if (data == nullptr) return false;
    
    // Check header "ID3"
    if (data[0] != 'I' || data[1] != 'D' || data[2] != '3')
    {
        return false;
    }
    
    unsigned char majorVersion = static_cast<unsigned char>(data[3]);
    // unsigned char minorVersion = static_cast<unsigned char>(data[4]);
    // unsigned char flags = static_cast<unsigned char>(data[5]);
    
    // Syncsafe size (7 bits per byte)
    int tagSize = ((data[6] & 0x7F) << 21) |
                  ((data[7] & 0x7F) << 14) |
                  ((data[8] & 0x7F) << 7) |
                  (data[9] & 0x7F);
    
    // Frame parsing starts after header
    const char* pos = data + 10;
    const char* end = data + 10 + tagSize;
    
    bool foundAny = false;
    
    while (pos + 10 < end)
    {
        // Frame ID (4 bytes for ID3v2.3/2.4, 3 bytes for ID3v2.2)
        char frameId[5] = {0};
        int headerSize = 10;
        int frameSize = 0;
        
        if (majorVersion >= 3)
        {
            // ID3v2.3 or ID3v2.4
            frameId[0] = pos[0];
            frameId[1] = pos[1];
            frameId[2] = pos[2];
            frameId[3] = pos[3];
            
            if (majorVersion == 4)
            {
                // ID3v2.4: syncsafe size
                frameSize = ((static_cast<unsigned char>(pos[4]) & 0x7F) << 21) |
                            ((static_cast<unsigned char>(pos[5]) & 0x7F) << 14) |
                            ((static_cast<unsigned char>(pos[6]) & 0x7F) << 7) |
                            (static_cast<unsigned char>(pos[7]) & 0x7F);
            }
            else
            {
                // ID3v2.3: big-endian size
                frameSize = (static_cast<unsigned char>(pos[4]) << 24) |
                            (static_cast<unsigned char>(pos[5]) << 16) |
                            (static_cast<unsigned char>(pos[6]) << 8) |
                            static_cast<unsigned char>(pos[7]);
            }
        }
        else
        {
            // ID3v2.2: 3-byte frame ID, 3-byte size
            frameId[0] = pos[0];
            frameId[1] = pos[1];
            frameId[2] = pos[2];
            frameId[3] = '\0';
            
            frameSize = (static_cast<unsigned char>(pos[3]) << 16) |
                        (static_cast<unsigned char>(pos[4]) << 8) |
                        static_cast<unsigned char>(pos[5]);
            headerSize = 6;
        }
        
        // Check for padding (null frame ID)
        if (frameId[0] == '\0')
        {
            break;
        }
        
        // Sanity check
        if (frameSize <= 0 || frameSize > (end - pos - headerSize))
        {
            break;
        }
        
        const char* frameData = pos + headerSize;
        
        // Parse known frames
        QString frameIdStr = QString::fromLatin1(frameId);
        
        if (frameIdStr == "TIT2" || frameIdStr == "TT2")  // Title
        {
            title = parseId3v2TextFrame(frameData, frameSize);
            if (!title.isEmpty()) foundAny = true;
        }
        else if (frameIdStr == "TPE1" || frameIdStr == "TP1")  // Artist
        {
            artist = parseId3v2TextFrame(frameData, frameSize);
            if (!artist.isEmpty()) foundAny = true;
        }
        else if (frameIdStr == "TALB" || frameIdStr == "TAL")  // Album
        {
            album = parseId3v2TextFrame(frameData, frameSize);
            if (!album.isEmpty()) foundAny = true;
        }
        // S86: year (TYER v2.3, TDRC v2.4, TYE v2.2), genre, track number
        else if (year != nullptr &&
                 (frameIdStr == "TYER" || frameIdStr == "TDRC" || frameIdStr == "TYE"))
        {
            const QString v = parseId3v2TextFrame(frameData, frameSize);
            if (!v.isEmpty()) *year = v;
        }
        else if (genre != nullptr && (frameIdStr == "TCON" || frameIdStr == "TCO"))
        {
            *genre = parseId3v2TextFrame(frameData, frameSize);
        }
        else if (track != nullptr && (frameIdStr == "TRCK" || frameIdStr == "TRK"))
        {
            *track = parseId3v2TextFrame(frameData, frameSize);
        }
        // S86: lyrics — USLT unsynchronised, SYLT synchronised (v2.2: ULT/SLT)
        else if (uslt != nullptr && uslt->isEmpty() &&
                 (frameIdStr == "USLT" || frameIdStr == "ULT"))
        {
            *uslt = parseId3v2Uslt(frameData, frameSize);
        }
        else if (sylt != nullptr && sylt->isEmpty() &&
                 (frameIdStr == "SYLT" || frameIdStr == "SLT"))
        {
            *sylt = parseId3v2Sylt(frameData, frameSize);
        }
        
        pos += headerSize + frameSize;
    }
    
    return foundAny;
}

} // anonymous namespace

// =============================================================================
// Metadata Extraction
// =============================================================================

bool BassEngine::getMetadata(AudioStreamHandle stream,
                             QString& title,
                             QString& artist,
                             QString& album)
{
    if (stream == INVALID_STREAM) return false;
    
    title.clear();
    artist.clear();
    album.clear();
    
    HSTREAM hStream = static_cast<HSTREAM>(stream);
    
    // -------------------------------------------------------------------------
    // Try ID3v2 tags first (most common for MP3, supports Unicode)
    // -------------------------------------------------------------------------
    const char* id3v2 = BASS_ChannelGetTags(hStream, BASS_TAG_ID3V2);
    if (id3v2 != nullptr)
    {
        if (parseId3v2Tags(id3v2, title, artist, album))
        {
            BasicLogger::logDebug("Metadata from ID3v2: " + title.toStdString() + 
                                  " - " + artist.toStdString());
            return true;
        }
    }
    
    // -------------------------------------------------------------------------
    // Try ID3v1 tags (fallback for MP3, Latin-1 only, 30 char limit)
    // -------------------------------------------------------------------------
    const TAG_ID3* id3v1 = reinterpret_cast<const TAG_ID3*>(
        BASS_ChannelGetTags(hStream, BASS_TAG_ID3));
    if (id3v1 != nullptr)
    {
        title = QString::fromLatin1(id3v1->title, 30).trimmed();
        artist = QString::fromLatin1(id3v1->artist, 30).trimmed();
        album = QString::fromLatin1(id3v1->album, 30).trimmed();
        
        if (!title.isEmpty() || !artist.isEmpty())
        {
            BasicLogger::logDebug("Metadata from ID3v1: " + title.toStdString() + 
                                  " - " + artist.toStdString());
            return true;
        }
    }
    
    // -------------------------------------------------------------------------
    // Try OGG/Vorbis/FLAC comments (UTF-8)
    // -------------------------------------------------------------------------
    const char* vorbis = BASS_ChannelGetTags(hStream, BASS_TAG_OGG);
    if (vorbis != nullptr)
    {
        const char* p = vorbis;
        while (*p)
        {
            QString tag = QString::fromUtf8(p);
            int eq = tag.indexOf('=');
            if (eq > 0)
            {
                QString key = tag.left(eq).toUpper();
                QString value = tag.mid(eq + 1);
                
                if (key == "TITLE") title = value;
                else if (key == "ARTIST") artist = value;
                else if (key == "ALBUM") album = value;
            }
            p += strlen(p) + 1;
        }
        
        if (!title.isEmpty() || !artist.isEmpty())
        {
            BasicLogger::logDebug("Metadata from Vorbis: " + title.toStdString() + 
                                  " - " + artist.toStdString());
            return true;
        }
    }
    
    // -------------------------------------------------------------------------
    // Try APE tags (UTF-8) - used by some FLAC/APE/WavPack/MP3 files
    // -------------------------------------------------------------------------
    const char* ape = BASS_ChannelGetTags(hStream, BASS_TAG_APE);
    if (ape != nullptr)
    {
        const char* p = ape;
        while (*p)
        {
            QString tag = QString::fromUtf8(p);
            int eq = tag.indexOf('=');
            if (eq > 0)
            {
                QString key = tag.left(eq).toUpper();
                QString value = tag.mid(eq + 1);
                
                if (key == "TITLE") title = value;
                else if (key == "ARTIST") artist = value;
                else if (key == "ALBUM") album = value;
            }
            p += strlen(p) + 1;
        }
        
        if (!title.isEmpty() || !artist.isEmpty())
        {
            BasicLogger::logDebug("Metadata from APE: " + title.toStdString() + 
                                  " - " + artist.toStdString());
            return true;
        }
    }
    
    // -------------------------------------------------------------------------
    // Try MP4/M4A/AAC tags
    // -------------------------------------------------------------------------
    const char* mp4 = BASS_ChannelGetTags(hStream, BASS_TAG_MP4);
    if (mp4 != nullptr)
    {
        const char* p = mp4;
        while (*p)
        {
            QString tag = QString::fromUtf8(p);
            int eq = tag.indexOf('=');
            if (eq > 0)
            {
                QString key = tag.left(eq).toUpper();
                QString value = tag.mid(eq + 1);
                
                // MP4 uses different tag names
                if (key == "©NAM" || key == "TITLE") title = value;
                else if (key == "©ART" || key == "ARTIST") artist = value;
                else if (key == "©ALB" || key == "ALBUM") album = value;
            }
            p += strlen(p) + 1;
        }
        
        if (!title.isEmpty() || !artist.isEmpty())
        {
            BasicLogger::logDebug("Metadata from MP4: " + title.toStdString() + 
                                  " - " + artist.toStdString());
            return true;
        }
    }
    
    return false;
}

/// S86: embedded lyrics. ID3v2 SYLT (synchronised, as LRC text) and USLT;
/// Vorbis/FLAC, APE and MP4 keep the text under LYRICS, UNSYNCEDLYRICS
/// or "©lyr". Whether such a text carries time marks is decided only by
/// the reader (`lyrics::readLrc`) — nothing is interpreted here.
bool BassEngine::getLyrics(AudioStreamHandle stream, QString& syncedLrc, QString& plain)
{
    syncedLrc.clear();
    plain.clear();
    if (stream == INVALID_STREAM) return false;
    HSTREAM hStream = static_cast<HSTREAM>(stream);

    QString t, a, al;
    if (const char* id3v2 = BASS_ChannelGetTags(hStream, BASS_TAG_ID3V2))
        parseId3v2Tags(id3v2, t, a, al, nullptr, nullptr, nullptr, &plain, &syncedLrc);

    for (const DWORD kind : {DWORD(BASS_TAG_OGG), DWORD(BASS_TAG_APE), DWORD(BASS_TAG_MP4)})
    {
        const char* p = BASS_ChannelGetTags(hStream, kind);
        while (plain.isEmpty() && p != nullptr && *p)
        {
            const QString tag = QString::fromUtf8(p);
            const int eq = tag.indexOf(QLatin1Char('='));
            if (eq > 0)
            {
                const QString key = tag.left(eq).toUpper();
                if (key == QStringLiteral("LYRICS") ||
                    key == QStringLiteral("UNSYNCEDLYRICS") ||
                    key == QStringLiteral("UNSYNCED LYRICS") ||
                    key == QChar(0x00A9) + QStringLiteral("LYR"))
                    plain = tag.mid(eq + 1).trimmed();
            }
            p += strlen(p) + 1;
        }
    }
    return !syncedLrc.isEmpty() || !plain.isEmpty();
}

/// S86: year, genre, track number — the same sources as getMetadata. The values
/// are cleaned: year = the first four digits ("2020-05-01" -> "2020"),
/// track without the total number ("3/12" -> "3"), ID3 genre without the numeric reference
/// ("(17)Rock" -> "Rock", a plain "(17)" stays empty).
bool BassEngine::getMetadataExtra(AudioStreamHandle stream, QString& year, QString& genre,
                                  QString& track)
{
    year.clear();
    genre.clear();
    track.clear();
    if (stream == INVALID_STREAM) return false;
    HSTREAM hStream = static_cast<HSTREAM>(stream);

    QString t, a, al;
    if (const char* id3v2 = BASS_ChannelGetTags(hStream, BASS_TAG_ID3V2))
        parseId3v2Tags(id3v2, t, a, al, &year, &genre, &track);

    if (const auto* id3v1 = reinterpret_cast<const TAG_ID3*>(
            BASS_ChannelGetTags(hStream, BASS_TAG_ID3)))
    {
        if (year.isEmpty()) year = QString::fromLatin1(id3v1->year, 4).trimmed();
        // ID3v1.1: comment[28] == 0 and comment[29] = track number
        if (track.isEmpty() && id3v1->comment[28] == 0 && id3v1->comment[29] != 0)
            track = QString::number(static_cast<unsigned char>(id3v1->comment[29]));
    }

    // Vorbis/FLAC, APE and MP4: lists of "KEY=value", null-separated
    for (const DWORD kind : {DWORD(BASS_TAG_OGG), DWORD(BASS_TAG_APE), DWORD(BASS_TAG_MP4)})
    {
        const char* p = BASS_ChannelGetTags(hStream, kind);
        while (p != nullptr && *p)
        {
            const QString tag = QString::fromUtf8(p);
            const int eq = tag.indexOf(QLatin1Char('='));
            if (eq > 0)
            {
                const QString key = tag.left(eq).toUpper();
                const QString value = tag.mid(eq + 1).trimmed();
                if (year.isEmpty() &&
                    (key == QStringLiteral("DATE") || key == QStringLiteral("YEAR") ||
                     key == QChar(0x00A9) + QStringLiteral("DAY")))  // MP4 \u201E\u00A9day"
                    year = value;
                else if (genre.isEmpty() && (key == QStringLiteral("GENRE") ||
                                             key == QChar(0x00A9) + QStringLiteral("GEN")))
                    genre = value;
                else if (track.isEmpty() &&
                         (key == QStringLiteral("TRACKNUMBER") ||
                          key == QStringLiteral("TRACK") || key == QStringLiteral("TRKN")))
                    track = value;
            }
            p += strlen(p) + 1;
        }
    }

    static const QRegularExpression kYear(QStringLiteral("(\\d{4})"));
    const QRegularExpressionMatch m = kYear.match(year);
    year = m.hasMatch() ? m.captured(1) : QString();
    track = track.section(QLatin1Char('/'), 0, 0).trimmed();
    static const QRegularExpression kGenreNr(QStringLiteral("^\\(\\d+\\)"));
    genre = genre.remove(kGenreNr).trimmed();
    return !year.isEmpty() || !genre.isEmpty() || !track.isEmpty();
}

// =============================================================================
// Engine Info
// =============================================================================

QString BassEngine::getVersion() const
{
    DWORD version = BASS_GetVersion();
    return QString("%1.%2.%3.%4")
        .arg(HIBYTE(HIWORD(version)))
        .arg(LOBYTE(HIWORD(version)))
        .arg(HIBYTE(LOWORD(version)))
        .arg(LOBYTE(LOWORD(version)));
}

QString BassEngine::getLastError() const
{
    return m_impl->lastErrorMsg;
}

int BassEngine::getLastErrorCode() const
{
    return m_impl->lastError;
}

// =============================================================================
// BASS-Specific Methods
// =============================================================================

int BassEngine::loadPlugins(const QString& pluginDir)
{
    QDir dir(pluginDir);
    if (!dir.exists())
    {
        BasicLogger::logWarning("Plugin directory not found: " + pluginDir.toStdString());
        return 0;
    }
    
    BasicLogger::logDebug("Searching for BASS plugins in: " + pluginDir.toStdString());
    
    int count = 0;
    
    // Look for BASS plugins (bass*.dll on Windows, libbass*.so on Linux)
#ifdef _WIN32
    QStringList filters = {"bass*.dll"};
#else
    QStringList filters = {"libbass*.so"};
#endif
    
    QFileInfoList files = dir.entryInfoList(filters, QDir::Files);
    BasicLogger::logDebug("Found " + std::to_string(files.size()) + " potential plugin files");
    
    for (const QFileInfo& file : files)
    {
        // Skip the main bass.dll - it's not a plugin
        if (file.fileName().compare("bass.dll", Qt::CaseInsensitive) == 0)
        {
            continue;
        }
        // Composer seam N12: bassmix.dll is not a decoder plugin either —
        // BASS_PluginLoad rejects it (error 41) and there would be a
        // warning in the log at every start.
        if (file.fileName().compare("bassmix.dll", Qt::CaseInsensitive) == 0)
        {
            continue;
        }
        
        BasicLogger::logDebug("  Trying to load: " + file.fileName().toStdString());
        std::string path = file.absoluteFilePath().toLocal8Bit().constData();
        HPLUGIN plugin = BASS_PluginLoad(path.c_str(), 0);
        
        if (plugin != 0)
        {
            m_impl->plugins.push_back(plugin);
            
            // Get plugin info for supported formats
            const BASS_PLUGININFO* info = BASS_PluginGetInfo(plugin);
            if (info != nullptr)
            {
                for (DWORD i = 0; i < info->formatc; i++)
                {
                    QString ext = QString::fromLocal8Bit(info->formats[i].exts);
                    // Parse extensions (format: "*.ext;*.ext2")
                    QStringList exts = ext.split(';');
                    for (const QString& e : exts)
                    {
                        QString clean = e.trimmed().mid(2);  // Remove "*."
                        if (!m_impl->extensions.contains(clean, Qt::CaseInsensitive))
                        {
                            m_impl->extensions.append(clean.toLower());
                        }
                    }
                }
                BasicLogger::logInfo("Loaded BASS plugin: " + file.fileName().toStdString() + 
                                     " (formats: " + std::to_string(info->formatc) + ")");
            }
            else
            {
                BasicLogger::logInfo("Loaded BASS plugin: " + file.fileName().toStdString());
            }
            count++;
        }
        else
        {
            int err = BASS_ErrorGetCode();
            BasicLogger::logWarning("Failed to load plugin: " + file.fileName().toStdString() + 
                                    " (error: " + std::to_string(err) + ")");
        }
    }
    
    return count;
}

QStringList BassEngine::supportedExtensions() const
{
    return m_impl->extensions;
}
