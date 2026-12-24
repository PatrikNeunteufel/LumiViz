/**
 * @file PappAufnahme.hpp
 * @brief Eine Audio-Engine aus Pappe, die „aufnimmt" — fuer die Tests zum
 *        Fenster „Record sample" (Loop, Stufe 11b)
 *
 * Sie liefert als Aufnahme, was der Test ihr gibt, und reicht die Quelle
 * heraus, die ein Fenster in ihren Mixer haengt. Kein Ton, kein Eingang.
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

/// `aufnahme` ist, was der Eingang liefert; `recordStop` gibt davon heraus,
/// was bis dahin „angekommen" ist (`angekommen`).
class RecordingEngine : public FakeMixEngine
{
public:
    std::vector<AudioDeviceInfo> inputs;
    std::vector<float> recording;   ///< Stereo
    std::int64_t arrived = 0;   ///< so viele Abtastwerte je Seite sind schon da
    float level = 0.0f;
    bool running = false;
    bool opens = true;           ///< false = der Eingang laesst sich nicht oeffnen
    QStringList calls;
    IAudioGenerator* generator = nullptr;
    /// Stufe 15k-1: die Uhr der Aufnahme und ihre Marken — der Test legt Bloecke mit `block` an.
    std::function<std::int64_t()> fakeClock;
    std::vector<RecordClockMark> markers;

    void setRecordClock(std::function<std::int64_t()> clock) override { fakeClock = std::move(clock); }
    [[nodiscard]] std::vector<RecordClockMark> recordClockMarks() const override { return markers; }
    /// Ein Block kommt an: `werte` (Stereo) haengen an die Aufnahme, und die Uhr wird gelesen.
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

/// Ein Eingang fuer `AufnahmeEngine::eingaenge`.
inline AudioDeviceInfo input(int id, const QString& name, bool standard, bool loopback = false)
{
    AudioDeviceInfo info;
    info.id = id;
    info.name = name;
    info.isDefault = standard;
    info.isLoopback = loopback;
    return info;
}

}  // namespace papp
