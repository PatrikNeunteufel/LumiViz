/**
 ****************************************************************************************
 * @file   FakeTone.hpp
 * @brief  Composer tests, stage C5: a fake player and a fake audio engine
 *
 * @details
 * No audio, no file: both know only the length of their "files", log
 * what they are told, and only move on when the test wants them to.
 *
 * - `FakePlayer` stands for the player of the app (`IAudioPlayer`) — the
 *   routing and the session run against it.
 * - `FakeEngine` stands for BASS (`IAudioEngine`) — the REAL
 *   `AudioPlayer` runs with it, to prove the seams inside it.
 *
 * Removal (concept §12): delete this file (only the Composer tests use it).
 ****************************************************************************************
 */

#pragma once

#include "audio/IAudioEngine.hpp"
#include "audio/IAudioPlayer.hpp"

#include <QMap>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace fake
{

/// A fake player: knows the length of its "files", logs what
/// it is told to do, and only runs when the test calls `before`.
class FakePlayer : public IAudioPlayer
{
public:
    QMap<QString, int> lengths;  ///< what can be loaded, and how long it is
    QStringList log;       ///< the calls, in their order

    /// Advances the time: a playing song moves forward and stops at its end.
    void before(int ms)
    {
        if (m_state != PlaybackState::Playing) return;
        m_pos += ms;
        if (m_pos >= m_track.durationMs)
        {
            m_pos = m_track.durationMs;
            m_state = PlaybackState::Stopped;  // like the real player without a playlist
        }
    }
    [[nodiscard]] int number(const QString& start) const
    {
        return static_cast<int>(std::count_if(log.begin(), log.end(),
                                              [&](const QString& z) { return z.startsWith(start); }));
    }

    bool load(const QString& filePath) override
    {
        log << QStringLiteral("load ") + filePath;
        if (!lengths.contains(filePath)) return false;
        m_track = TrackInfo{};
        m_track.filePath = filePath;
        m_track.durationMs = lengths.value(filePath);
        m_hasValue = true;
        m_pos = 0;
        m_state = PlaybackState::Stopped;
        return true;
    }
    void play() override
    {
        log << QStringLiteral("play");
        if (m_hasValue) m_state = PlaybackState::Playing;
    }
    void pause() override
    {
        log << QStringLiteral("pause");
        if (m_state == PlaybackState::Playing) m_state = PlaybackState::Paused;
    }
    void togglePlayPause() override { log << QStringLiteral("toggle"); }
    void stop() override
    {
        log << QStringLiteral("stop");
        m_state = PlaybackState::Stopped;
        m_pos = 0;
    }
    bool next() override
    {
        log << QStringLiteral("next");
        return false;
    }
    bool previous() override
    {
        log << QStringLiteral("previous");
        return false;
    }
    bool playIndex(int) override { return false; }
    void seek(int positionMs) override
    {
        log << QStringLiteral("seek %1").arg(positionMs);
        m_pos = std::clamp(positionMs, 0, m_track.durationMs);
    }
    void seekFraction(float) override {}
    void seekRelative(int) override {}
    float loudness = 1.0f;   ///< what `volume()` returns — the test sets it
    bool muted = false;  ///< what `isMuted()` returns
    [[nodiscard]] float volume() const override { return loudness; }
    void setVolume(float) override { log << QStringLiteral("volume"); }
    [[nodiscard]] bool isMuted() const override { return muted; }
    void setMuted(bool) override {}
    void toggleMute() override { log << QStringLiteral("mute"); }
    [[nodiscard]] PlaybackState state() const override { return m_state; }
    [[nodiscard]] bool isPlaying() const override { return m_state == PlaybackState::Playing; }
    [[nodiscard]] bool isPaused() const override { return m_state == PlaybackState::Paused; }
    [[nodiscard]] bool isStopped() const override { return m_state == PlaybackState::Stopped; }
    [[nodiscard]] int positionMs() const override { return m_pos; }
    [[nodiscard]] int durationMs() const override { return m_track.durationMs; }
    [[nodiscard]] float positionFraction() const override { return 0.0f; }
    [[nodiscard]] TrackInfo currentTrack() const override { return m_track; }
    [[nodiscard]] bool hasTrack() const override { return m_hasValue; }
    void setPlaylist(IPlaylist* playlist) override { m_playlist = playlist; }
    [[nodiscard]] IPlaylist* playlist() const override { return m_playlist; }
    [[nodiscard]] int playlistIndex() const override { return -1; }
    [[nodiscard]] RepeatMode repeatMode() const override { return RepeatMode::None; }
    void setRepeatMode(RepeatMode) override {}
    [[nodiscard]] bool shuffle() const override { return false; }
    void setShuffle(bool) override {}
    void update() override {}

private:
    TrackInfo m_track;
    bool m_hasValue = false;
    int m_pos = 0;
    PlaybackState m_state = PlaybackState::Stopped;
    IPlaylist* m_playlist = nullptr;
};

/// A fake audio engine: every stream is an entry with position,
/// volume and "playing". `finish` lets a song run to its end.
class FakeEngine : public IAudioEngine
{
public:
    QMap<QString, int> lengths;  ///< what can be opened, and how long it is
    QStringList opened;       ///< the files, in the order of `createStream`

    struct Stream
    {
        QString file;
        int duration = 0;
        int pos = 0;
        float volume = 1.0f;
        bool isPlaying = false;
        bool holds = false;
        bool free = false;
    };
    [[nodiscard]] const Stream& stream(AudioStreamHandle h) const { return m_streams[h - 1]; }
    /// The most recently opened stream.
    [[nodiscard]] AudioStreamHandle last() const { return static_cast<AudioStreamHandle>(m_streams.size()); }
    /// The song is over: it no longer plays and is at its end.
    void finish(AudioStreamHandle h)
    {
        m_streams[h - 1].isPlaying = false;
        m_streams[h - 1].pos = m_streams[h - 1].duration;
    }

    bool initialize(int, int) override { return true; }
    void shutdown() override {}
    [[nodiscard]] bool isInitialized() const override { return true; }
    [[nodiscard]] std::vector<AudioDeviceInfo> getDevices() const override { return {}; }
    [[nodiscard]] int getCurrentDevice() const override { return -1; }
    bool setDevice(int) override { return true; }
    [[nodiscard]] int getSampleRate() const override { return 44100; }
    [[nodiscard]] AudioStreamHandle createStream(const QString& filePath) override
    {
        if (!lengths.contains(filePath)) return INVALID_STREAM;
        opened << filePath;
        Stream s;
        s.file = filePath;
        s.duration = lengths.value(filePath);
        m_streams.push_back(s);
        return last();
    }
    [[nodiscard]] AudioStreamHandle createLoopbackStream() override { return INVALID_STREAM; }
    void freeStream(AudioStreamHandle h) override
    {
        m_streams[h - 1].free = true;
        m_streams[h - 1].isPlaying = false;
    }
    bool play(AudioStreamHandle h) override
    {
        m_streams[h - 1].isPlaying = true;
        m_streams[h - 1].holds = false;
        return true;
    }
    bool pause(AudioStreamHandle h) override
    {
        m_streams[h - 1].isPlaying = false;
        m_streams[h - 1].holds = true;
        return true;
    }
    bool stop(AudioStreamHandle h) override
    {
        m_streams[h - 1].isPlaying = false;
        m_streams[h - 1].holds = false;
        m_streams[h - 1].pos = 0;
        return true;
    }
    [[nodiscard]] bool isPlaying(AudioStreamHandle h) const override { return m_streams[h - 1].isPlaying; }
    [[nodiscard]] bool isPaused(AudioStreamHandle h) const override { return m_streams[h - 1].holds; }
    [[nodiscard]] int getPositionMs(AudioStreamHandle h) const override { return m_streams[h - 1].pos; }
    bool setPositionMs(AudioStreamHandle h, int positionMs) override
    {
        m_streams[h - 1].pos = positionMs;
        return true;
    }
    [[nodiscard]] int getDurationMs(AudioStreamHandle h) const override { return m_streams[h - 1].duration; }
    [[nodiscard]] int probeDurationMs(const QString& filePath) override { return lengths.value(filePath, 0); }
    /// An even envelope, half height — enough to see a waveform.
    [[nodiscard]] std::vector<float> probePeaks(const QString& filePath, int msPerValue,
                                                const std::atomic<bool>* = nullptr) override
    {
        const int duration = lengths.value(filePath, 0);
        return std::vector<float>(static_cast<std::size_t>(msPerValue > 0 ? duration / msPerValue : 0), 0.5f);
    }
    [[nodiscard]] float getVolume(AudioStreamHandle h) const override { return m_streams[h - 1].volume; }
    bool setVolume(AudioStreamHandle h, float volume) override
    {
        m_streams[h - 1].volume = volume;
        return true;
    }
    bool getFFTData(AudioStreamHandle, float*, int) override { return false; }
    bool getWaveformData(AudioStreamHandle, float*, int) override { return false; }
    bool getChannelLevels(AudioStreamHandle, float&, float&) override { return false; }
    bool getMetadata(AudioStreamHandle, QString&, QString&, QString&) override { return false; }
    [[nodiscard]] QString getVersion() const override { return QStringLiteral("Pappe"); }
    [[nodiscard]] QString getLastError() const override { return QStringLiteral("not found"); }
    [[nodiscard]] int getLastErrorCode() const override { return 0; }

    /// How loud a "file" sounds when decoded (S127, G5): a 1 kHz sine
    /// with this peak in dBFS, both channels equal (−23 dBFS measures −23
    /// LUFS). What is missing here cannot be decoded. Set only before
    /// measuring — it is also read from the thread of the dialog.
    QMap<QString, double> levelDbfs;
    std::atomic<int> decoded{0};  ///< how many times decoding took place
    bool decodeStereoChunks(const QString& filePath, int sampleRate, std::int64_t startMs, std::int64_t lengthMs,
                            const DecodeChunk& take) override
    {
        if (!levelDbfs.contains(filePath) || sampleRate <= 0) return false;
        ++decoded;
        const double amp = std::pow(10.0, levelDbfs.value(filePath) / 20.0);
        const std::int64_t totalMs = lengthMs > 0 ? lengthMs : std::max<std::int64_t>(0, lengths.value(filePath, 3000) - startMs);
        const std::int64_t frames = totalMs * sampleRate / 1000;
        std::vector<float> block(2 * 4096);
        for (std::int64_t n = 0; n < frames;)
        {
            const auto piece = static_cast<std::size_t>(std::min<std::int64_t>(4096, frames - n));
            for (std::size_t i = 0; i < piece; ++i)
            {
                const auto x = static_cast<float>(amp * std::sin(2.0 * 3.14159265358979323846 * 1000.0 *
                                                                 static_cast<double>(n + static_cast<std::int64_t>(i)) / sampleRate));
                block[2 * i] = x;
                block[2 * i + 1] = x;
            }
            if (!take(block.data(), piece)) return false;
            n += static_cast<std::int64_t>(piece);
        }
        return true;
    }

protected:
    std::vector<Stream> m_streams;
};

/// The fake engine with a mixer (seam N12, stage C5b): sources are
/// streams that carry `holds` while they are paused. The test advances the
/// time with `before` — only if the mixer plays, and only for
/// sources that are running. `FakeEngine` itself stays without a mixer.
class FakeMixEngine : public FakeEngine
{
public:
    QStringList log;  ///< what happened to sources and mixer, in order
    [[nodiscard]] int number(const QString& start) const
    {
        return static_cast<int>(std::count_if(log.begin(), log.end(),
                                              [&](const QString& z) { return z.startsWith(start); }));
    }
    AudioStreamHandle mixer = INVALID_STREAM;  ///< the most recently created mixer
    /// The source in the mixer that plays this file; INVALID_STREAM = none.
    [[nodiscard]] AudioStreamHandle source(const QString& file) const
    {
        for (const AudioStreamHandle h : m_sources)
            if (m_streams[h - 1].file == file) return h;
        return INVALID_STREAM;
    }
    [[nodiscard]] int sourceCount() const { return static_cast<int>(m_sources.size()); }
    /// All sources in the mixer that play this file — in the window of a
    /// loop with overlap there can be two (S99).
    [[nodiscard]] std::vector<AudioStreamHandle> sourcesOf(const QString& file) const
    {
        std::vector<AudioStreamHandle> all;
        for (const AudioStreamHandle h : m_sources)
            if (m_streams[h - 1].file == file) all.push_back(h);
        return all;
    }
    /// Advances the time: running sources move forward and stop at their end.
    void before(int ms)
    {
        if (mixer == INVALID_STREAM || !m_streams[mixer - 1].isPlaying) return;
        for (const AudioStreamHandle h : m_sources)
        {
            Stream& s = m_streams[h - 1];
            if (!s.holds) s.pos = std::min(s.duration, s.pos + ms);
        }
    }
    /// A source runs ahead of the clock (or falls behind).
    void move(AudioStreamHandle h, int ms) { m_streams[h - 1].pos += ms; }

    [[nodiscard]] AudioStreamHandle createMixer() override
    {
        Stream s;
        s.file = QStringLiteral("<mixer>");
        m_streams.push_back(s);
        mixer = last();
        log << QStringLiteral("mixer");
        return mixer;
    }
    [[nodiscard]] AudioStreamHandle mixerAddSource(AudioStreamHandle, const QString& filePath) override
    {
        log << QStringLiteral("add ") + filePath;
        const AudioStreamHandle h = createStream(filePath);
        if (h == INVALID_STREAM) return h;
        m_streams[h - 1].holds = true;  // arrives paused
        m_sources.push_back(h);
        return h;
    }
    void mixerRemoveSource(AudioStreamHandle source) override
    {
        log << QStringLiteral("remove ") + m_streams[source - 1].file;
        m_sources.erase(std::remove(m_sources.begin(), m_sources.end(), source), m_sources.end());
        m_streams[source - 1].free = true;
    }
    [[nodiscard]] int getSourcePositionMs(AudioStreamHandle source) const override
    {
        return m_streams[source - 1].pos;
    }
    bool setSourcePositionMs(AudioStreamHandle source, int positionMs) override
    {
        log << QStringLiteral("seek %1 %2").arg(m_streams[source - 1].file).arg(positionMs);
        m_streams[source - 1].pos = positionMs;
        return true;
    }
    bool setSourcePaused(AudioStreamHandle source, bool paused) override
    {
        log << (paused ? QStringLiteral("hold ") : QStringLiteral("run ")) + m_streams[source - 1].file;
        m_streams[source - 1].holds = paused;
        return true;
    }
    [[nodiscard]] bool isSourcePlaying(AudioStreamHandle source) const override
    {
        const Stream& s = m_streams[source - 1];
        return !s.holds && s.pos < s.duration;
    }
    void freeStream(AudioStreamHandle h) override
    {
        if (h == mixer)
        {
            log << QStringLiteral("free mixer");
            limiterOn = false;  // its limiter goes with the mixer
        }
        FakeEngine::freeStream(h);
    }
    /// The limiter at the mixer (S127): every call in `limiterCalls` (not in
    /// `log` — some tests compare it as a whole), the status in `limiterAn`.
    std::vector<bool> limiterCalls;
    bool limiterOn = false;
    bool setMixerLimiter(AudioStreamHandle m, bool on) override
    {
        if (m == INVALID_STREAM || m != mixer) return false;
        limiterCalls.push_back(on);
        limiterOn = on;
        return true;
    }

private:
    std::vector<AudioStreamHandle> m_sources;
};

}  // namespace fake
