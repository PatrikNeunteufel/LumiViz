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
#include <bassmix.h>  // Composer-Naht N12: mehrere Dateien in einem Stream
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

    // --- Aufnahme (Loop, Stufe 11b) — der Rueckruf laeuft in einem Thread von BASS
    std::mutex recMutex;                 ///< schuetzt `recData`
    std::vector<float> recData;          ///< Stereo, links und rechts im Wechsel
    std::size_t recMax = 0;              ///< so viele Werte hoechstens (`maxSeconds`)
    /// Stufe 15k-1 (WV10-1 a): die Uhr der Wiedergabe und je Block eine Marke; beide unter `recMutex`.
    std::function<std::int64_t()> recClock;
    std::vector<IAudioEngine::RecordClockMark> recMarkers;
    std::atomic<bool> recActive{false};  ///< der Rueckruf sammelt noch
    std::atomic<float> recPeak{0.0f};    ///< der groesste Betrag seit `recordLevel`
    HRECORD recChannel = 0;
    bool recOpen = false;                ///< `BASS_RecordInit` gelang und ist noch nicht freigegeben

    // --- Limiter am Mixer (S126, L4 a): je Mixer der DSP und sein Begrenzer.
    //     Der Begrenzer rechnet im Ton-Thread von BASS; angelegt und entfernt
    //     wird hier, gelesen wird nur sein Zaehler (atomar).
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
    // eine Aufnahme laeuft auch ohne Ausgabegeraet: zuerst den Eingang freigeben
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
    m_impl->limiter.clear();  // mit BASS sind die Mixer und ihre DSPs fort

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
        // mit dem Mixer geht sein DSP; der Begrenzer dazu erst danach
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
    // Nur dekodieren, nichts ausgeben, kein PRESCAN: die Playlist fragt das
    // fuer jede Zeile — ein Durchlauf der ganzen Datei waere dafuer zu teuer.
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
    // Eigener Dekodier-Kanal (kein Ton): unabhaengig vom spielenden Stream,
    // deshalb auch aus einem Arbeits-Thread benutzbar.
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
    
    // ueber 1 verstaerkt BASS (S126: das Gain eines Ton-Clips im Composer, bis
    // +24 dB = Faktor 16); vorher war hier bei 1 Schluss, und ein Gain ueber
    // 0 dB kam nie an (belegt im Fall „Beleg G4" in test_ComposerNahtMixer)
    volume = std::clamp(volume, 0.0f, kMaxVolume);
    return BASS_ChannelSetAttribute(static_cast<HSTREAM>(stream), BASS_ATTRIB_VOL, volume) != 0;
}

bool BassEngine::setTempo(AudioStreamHandle stream, float factor)
{
    if (stream == INVALID_STREAM) return false;

    // Ueber die Abtastrate (Entscheid L6-4 a, ohne bass_fx): der Ton wird mit
    // tiefer. Die Rate der Datei steht in der Kanal-Info und bleibt dort —
    // deshalb rechnet BASS_ChannelBytes2Seconds weiter in Zeit des Titels.
    BASS_CHANNELINFO info{};
    if (BASS_ChannelGetInfo(static_cast<HSTREAM>(stream), &info) == 0 || info.freq == 0)
        return false;
    factor = std::clamp(factor, 0.25f, 2.0f);
    return BASS_ChannelSetAttribute(static_cast<HSTREAM>(stream), BASS_ATTRIB_FREQ,
                                    static_cast<float>(info.freq) * factor) != 0;
}

// =============================================================================
// Mixer (Composer-Naht N12, docs/ui/Composer_Konzept.md §4 und §12.2)
// =============================================================================

namespace
{

/// Der DSP des Limiters: der Mixer rechnet in Fliesskomma, Stereo (`createMixer`).
void CALLBACK limiterDsp(HDSP, DWORD, void* buffer, DWORD length, void* limiter)
{
    static_cast<MasterLimiter*>(limiter)->process(static_cast<float*>(buffer), length / (2 * sizeof(float)));
}

}  // namespace

bool BassEngine::setMixerLimiter(AudioStreamHandle mixer, bool an)
{
    if (mixer == INVALID_STREAM || !m_impl->initialized) return false;
    const auto handle = static_cast<DWORD>(mixer);
    const auto da = m_impl->limiter.find(handle);
    if (!an)
    {
        if (da != m_impl->limiter.end())
        {
            BASS_ChannelRemoveDSP(handle, da->second.dsp);  // danach ruft BASS ihn nicht mehr
            m_impl->limiter.erase(da);
        }
        return true;
    }
    if (da != m_impl->limiter.end()) return true;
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
    const auto da = m_impl->limiter.find(static_cast<DWORD>(mixer));
    if (da == m_impl->limiter.end()) return -1;
    return static_cast<long long>(da->second.limiter->limitedFrames());
}

AudioStreamHandle BassEngine::createMixer()
{
    if (!m_impl->initialized)
    {
        m_impl->lastErrorMsg = "Engine not initialized";
        return INVALID_STREAM;
    }
    // NONSTOP: ohne Quellen Stille statt Stillstand — eine Luecke zwischen zwei
    // Songs haelt den Mixer nicht an.
    const HSTREAM mixer = BASS_Mixer_StreamCreate(static_cast<DWORD>(m_impl->sampleRate), 2,
                                                  BASS_SAMPLE_FLOAT | BASS_MIXER_NONSTOP);
    if (mixer == 0)
    {
        m_impl->lastError = BASS_ErrorGetCode();
        m_impl->lastErrorMsg = bassErrorToString(m_impl->lastError);
        BasicLogger::logError("Failed to create mixer: " + m_impl->lastErrorMsg.toStdString());
        return INVALID_STREAM;
    }
    // Ohne Wiedergabe-Puffer: mit der Vorgabe (0,5 s) kaeme ein neuer Pegel
    // einer Quelle erst nach etwa 460 ms am Ohr an, ohne nach etwa 30 ms
    // (gemessen, test_ComposerBelegeTon.cpp).
    BASS_ChannelSetAttribute(mixer, BASS_ATTRIB_BUFFER, 0.0f);
    return static_cast<AudioStreamHandle>(mixer);
}

AudioStreamHandle BassEngine::mixerAddSource(AudioStreamHandle mixer, const QString& filePath)
{
    if (!m_impl->initialized || mixer == INVALID_STREAM) return INVALID_STREAM;

    // Eine Quelle wird dekodiert, nicht gespielt — den Ton gibt der Mixer aus.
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
    // Die Stelle im Mixer, nicht die des dekodierten Kanals: der liegt um das
    // voraus, was der Mixer schon geholt hat.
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

/// Rueckruf einer selbst rechnenden Quelle — laeuft im Ton-Thread von BASS.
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
    // NORAMPIN: der Mixer blendet den Anfang einer Quelle sonst ein — der
    // erste Schlag verloere seinen Einsatz.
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
    // Ein dekodierender Mixer rechnet auf Stereo und auf die Abtastrate um;
    // END: er endet mit seiner Quelle.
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

    // PRESCAN: damit der Sprung an den Anfang des Ausschnitts auch in einer
    // MP3 mit wechselnder Bitrate genau sitzt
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
    // wie decodeStereo: ein dekodierender Mixer rechnet auf Stereo und die Rate um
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
// Aufnahme (Loop, Stufe 11b) — Beleg: test_LoopBelegeAufnahme.cpp
// =============================================================================

namespace
{

/// So oft liefert BASS einen Block, in Millisekunden (Vorgabe von BASS: 100).
/// Kuerzer, damit eine Pegelanzeige fluessig folgt.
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
    (void)recordStop();  // eine laufende Aufnahme wird verworfen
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

    // der Rueckruf: anhaengen, bis `recMax` voll ist — dann endet die Aufnahme von selbst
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
        // Stufe 15k-1 (WV10-1 a): wo die Uhr der Wiedergabe stand, als dieser Block ankam
        if (impl->recClock)
            impl->recMarkers.push_back({static_cast<std::int64_t>(impl->recData.size() / 2), impl->recClock()});
        if (take < number || impl->recData.size() >= impl->recMax)
        {
            impl->recActive.store(false);
            return FALSE;  // voll: BASS beendet die Aufnahme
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
        // ab hier nimmt der Rueckruf nichts mehr an
        const std::lock_guard<std::mutex> lock(m_impl->recMutex);
        m_impl->recActive.store(false);
    }
    // der Stop gibt den Kanal frei; nach einem Ende von selbst ist er es schon (dann schlaegt der Aufruf fehl — recht so)
    if (m_impl->recChannel != 0) BASS_ChannelStop(m_impl->recChannel);
    m_impl->recChannel = 0;
    BASS_RecordFree();  // den Eingang freigeben: das Mikrofon-Zeichen von Windows geht aus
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
/// Ein Text aus einem ID3v2-Rahmen bis zu seinem Nullzeichen (S86). `enc` wie
/// in parseId3v2TextFrame; `pos` rueckt hinter den Abschluss.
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
        const int ab = (b0 == 0xFF && b1 == 0xFE) || be ? 2 : 0;
        QString s;
        for (int i = start + ab; i + 1 < start + n; i += 2)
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

/// USLT (unsynchroner Songtext): Kodierung, Sprache (3), Beschreibung, Text.
QString parseId3v2Uslt(const char* data, int size)
{
    if (size < 5) return QString();
    const auto enc = static_cast<unsigned char>(data[0]);
    int pos = 4;
    id3ToNull(data, size, enc, pos);  // Beschreibung
    QString text = id3ToNull(data, size, enc, pos);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return text.trimmed();
}

/// SYLT (synchroner Songtext) -> LRC-Text. Kodierung, Sprache (3),
/// Zeitformat (2 = Millisekunden), Inhaltsart, Beschreibung; dann je Eintrag
/// Text + Abschluss + 4 Byte Zeit. Ein Eintrag, der mit einem Zeilenumbruch
/// beginnt (oder der erste), eroeffnet eine Zeile; die uebrigen sind Worte
/// derselben Zeile. Zeitformat 1 (MPEG-Frames) wird nicht gelesen.
QString parseId3v2Sylt(const char* data, int size)
{
    if (size < 7) return QString();
    const auto enc = static_cast<unsigned char>(data[0]);
    if (static_cast<unsigned char>(data[4]) != 2) return QString();
    int pos = 6;
    id3ToNull(data, size, enc, pos);  // Beschreibung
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
        // S86: Jahr (TYER v2.3, TDRC v2.4, TYE v2.2), Genre, Tracknummer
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
        // S86: Songtexte — USLT unsynchron, SYLT synchron (v2.2: ULT/SLT)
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

/// S86: eingebettete Songtexte. ID3v2 SYLT (synchron, als LRC-Text) und USLT;
/// Vorbis/FLAC, APE und MP4 fuehren den Text unter LYRICS, UNSYNCEDLYRICS
/// bzw. „©lyr". Ob ein solcher Text Zeitmarken traegt, entscheidet erst
/// der Leser (`lyrics::leseLrc`) — hier wird nichts gedeutet.
bool BassEngine::getLyrics(AudioStreamHandle stream, QString& syncedLrc, QString& plain)
{
    syncedLrc.clear();
    plain.clear();
    if (stream == INVALID_STREAM) return false;
    HSTREAM hStream = static_cast<HSTREAM>(stream);

    QString t, a, al;
    if (const char* id3v2 = BASS_ChannelGetTags(hStream, BASS_TAG_ID3V2))
        parseId3v2Tags(id3v2, t, a, al, nullptr, nullptr, nullptr, &plain, &syncedLrc);

    for (const DWORD art : {DWORD(BASS_TAG_OGG), DWORD(BASS_TAG_APE), DWORD(BASS_TAG_MP4)})
    {
        const char* p = BASS_ChannelGetTags(hStream, art);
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

/// S86: Jahr, Genre, Tracknummer — dieselben Quellen wie getMetadata. Die Werte
/// werden geputzt: Jahr = die ersten vier Ziffern ("2020-05-01" -> "2020"),
/// Track ohne Gesamtzahl ("3/12" -> "3"), ID3-Genre ohne Nummernverweis
/// ("(17)Rock" -> "Rock", ein reines "(17)" bleibt leer).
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
        // ID3v1.1: comment[28] == 0 und comment[29] = Tracknummer
        if (track.isEmpty() && id3v1->comment[28] == 0 && id3v1->comment[29] != 0)
            track = QString::number(static_cast<unsigned char>(id3v1->comment[29]));
    }

    // Vorbis/FLAC, APE und MP4: Listen aus "KEY=wert", nullgetrennt
    for (const DWORD art : {DWORD(BASS_TAG_OGG), DWORD(BASS_TAG_APE), DWORD(BASS_TAG_MP4)})
    {
        const char* p = BASS_ChannelGetTags(hStream, art);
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
        // Composer-Naht N12: bassmix.dll ist ebenfalls kein Decoder-Plugin —
        // BASS_PluginLoad lehnt sie ab (Fehler 41) und es stuende je Start eine
        // Warnung im Log.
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
