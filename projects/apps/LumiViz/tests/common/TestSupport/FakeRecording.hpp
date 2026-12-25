/**
 * @file FakeRecording.hpp
 * @brief A fake audio engine that "records" — for the tests of the
 *        window "Record sample" (Loop, stage 11b)
 *
 * It delivers as the recording what the test gives it, and hands out the source
 * that a window attaches to its mixer. No audio, no input.
 */
#pragma once

#include "FakeTone.hpp"

#include <QString>
#include <QStringList>

#include <algorithm>
#include <cstdint>
#include <vector>

namespace fake
{

/// `recording` is what the input delivers; `recordStop` returns the part of it
/// that has "arrived" by then (`arrived`).
class RecordingEngine : public FakeMixEngine
{
public:
    std::vector<AudioDeviceInfo> inputs;
    std::vector<float> recording;   ///< Stereo
    std::int64_t arrived = 0;   ///< this many samples per side are already there
    float level = 0.0f;
    bool running = false;
    bool opens = true;           ///< false = the input cannot be opened
    QStringList calls;
    IAudioGenerator* generator = nullptr;
    /// Stage 15k-1: the clock of the recording and its markers — the test appends blocks with `block`.
    std::function<std::int64_t()> fakeClock;
    std::vector<RecordClockMark> markers;

    void setRecordClock(std::function<std::int64_t()> clock) override { fakeClock = std::move(clock); }
    [[nodiscard]] std::vector<RecordClockMark> recordClockMarks() const override { return markers; }
    /// A block arrives: `values` (stereo) are appended to the recording, and the clock is read.
    void block(const std::vector<float>& values)
    {
        recording.insert(recording.end(), values.begin(), values.end());
        arrived = static_cast<std::int64_t>(recording.size() / 2);
        if (fakeClock) markers.push_back({arrived, fakeClock()});
    }

    [[nodiscard]] std::vector<AudioDeviceInfo> getRecordDevices() const override { return inputs; }
    bool recordStart(int deviceId, int sampleRate, double maxSeconds) override
    {
        calls << QStringLiteral("start %1 %2 %3").arg(deviceId).arg(sampleRate).arg(maxSeconds);
        if (!opens) return false;
        running = true;
        arrived = 0;
        markers.clear();
        return true;
    }
    [[nodiscard]] bool isRecording() const override { return running; }
    [[nodiscard]] std::int64_t recordedFrames() const override { return arrived; }
    [[nodiscard]] float recordLevel() override { return level; }
    [[nodiscard]] std::vector<float> recordStop() override
    {
        calls << QStringLiteral("stop");
        running = false;
        const auto number = static_cast<std::size_t>(2 * std::min<std::int64_t>(arrived, static_cast<std::int64_t>(recording.size() / 2)));
        return std::vector<float>(recording.begin(), recording.begin() + static_cast<std::ptrdiff_t>(number));
    }
    [[nodiscard]] AudioStreamHandle mixerAddGenerator(AudioStreamHandle, IAudioGenerator* source) override
    {
        generator = source;
        Stream s;
        s.file = QStringLiteral("<generator>");
        s.duration = 1000000;
        s.holds = true;
        m_streams.push_back(s);
        log << QStringLiteral("add generator");
        return last();
    }
    [[nodiscard]] int getSampleRate() const override { return 48000; }
};

/// An input for `RecordingEngine::inputs`.
inline AudioDeviceInfo input(int id, const QString& name, bool standard, bool loopback = false)
{
    AudioDeviceInfo info;
    info.id = id;
    info.name = name;
    info.isDefault = standard;
    info.isLoopback = loopback;
    return info;
}

}  // namespace fake
