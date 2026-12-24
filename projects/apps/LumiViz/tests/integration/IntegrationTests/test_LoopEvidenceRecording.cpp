/**
 * @file test_LoopEvidenceRecording.cpp
 * @brief Loop, before stage 11b: evidence on audio recording with BASS
 *        (docs/audio/Loop_Konzept.md §4h, "Record sample")
 *
 * These tests build NOTHING of the loop. They record what BASS does with an
 * input on this installation — before the window "Record sample" is
 * built on it:
 *
 * - Part 1 (records nothing): which inputs does BASS name?
 * - Part 2 (records): can the input be opened while the
 *   `BassEngine` holds its output device? Does the sound arrive in the format
 *   that was requested (48000 Hz, stereo, float)? In which thread does the
 *   callback run, how large are the blocks, does as much arrive as the clock says?
 *
 * **Part 2 records about one second from the default input and therefore
 * runs only with `LUMIVIZ_RECORDING_EVIDENCE=1`.** Nothing is saved;
 * numbers are reported (amount, blocks, largest magnitude).
 */

#include <doctest.h>

#include "audio/BassEngine.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <bass.h>

namespace
{

constexpr int kRecordingRate = 48000;

/// What the callback of the recording counts.
struct Recording
{
    std::atomic<std::int64_t> frames{0};
    std::atomic<int> calls{0};
    std::atomic<int> smallestBlock{INT_MAX};
    std::atomic<int> largestBlock{0};
    std::atomic<float> peak{0.0f};
    std::atomic<bool> odd{false};      ///< a block was not a multiple of stereo float
    std::atomic<std::size_t> thread{0};
};

BOOL CALLBACK captureFrame(HRECORD /*handle*/, const void* buffer, DWORD length, void* user)
{
    auto* a = static_cast<Recording*>(user);
    const auto* values = static_cast<const float*>(buffer);
    if (length % (2 * sizeof(float)) != 0) a->odd.store(true);
    const int frames = static_cast<int>(length / (2 * sizeof(float)));
    float peak = a->peak.load();
    for (int i = 0; i < 2 * frames; ++i) peak = std::max(peak, std::abs(values[i]));
    a->peak.store(peak);
    a->frames.fetch_add(frames);
    a->calls.fetch_add(1);
    a->smallestBlock.store(std::min(a->smallestBlock.load(), frames));
    a->largestBlock.store(std::max(a->largestBlock.load(), frames));
    a->thread.store(std::hash<std::thread::id>{}(std::this_thread::get_id()));
    return TRUE;  // keep recording
}

}  // namespace

TEST_SUITE("Loop evidence recording")
{
    TEST_CASE("Evidence loop recording 1: the inputs that BASS names")
    {
        int number = 0;
        int usable = 0;
        std::string list;
        BASS_DEVICEINFO info;
        for (DWORD device = 0; BASS_RecordGetDeviceInfo(device, &info) != 0; ++device)
        {
            ++number;
            const bool on = (info.flags & BASS_DEVICE_ENABLED) != 0;
            if (on) ++usable;
            list += "\n  " + std::to_string(device) + ": " + (info.name != nullptr ? info.name : "?") +
                     (on ? "" : " [aus]") + ((info.flags & BASS_DEVICE_DEFAULT) != 0 ? " [Standard]" : "") +
                     ((info.flags & BASS_DEVICE_LOOPBACK) != 0 ? " [Mitschnitt der Ausgabe]" : "");
        }
        MESSAGE("BASS names " << number << " inputs, of these usable " << usable << ":" << list);
        CHECK(number >= 0);  // a computer without an input is not an error
    }

    TEST_CASE("Evidence loop recording 2: record beside the running BassEngine — format; blocks; amount")
    {
        if (qEnvironmentVariableIntValue("LUMIVIZ_RECORDING_EVIDENCE") != 1)
        {
            MESSAGE("records from the default input — runs only with LUMIVIZ_RECORDING_EVIDENCE=1; nothing checked");
            return;
        }
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};

        // the engine holds its output device, as in the program
        BassEngine engine;
        const bool withOutput = engine.initialize();
        if (!withOutput) MESSAGE("no output device (" << engine.getLastError().toStdString() << ") — the recording is attempted anyway");

        if (BASS_RecordInit(-1) == 0)
        {
            MESSAGE("BASS_RecordInit(-1): error " << BASS_ErrorGetCode() << " — no input, or Windows does not release the microphone; nothing checked");
            return;
        }
        BASS_DEVICEINFO info;
        const DWORD device = BASS_RecordGetDevice();
        const bool infoPresent = BASS_RecordGetDeviceInfo(device, &info) != 0;

        Recording a;
        QElapsedTimer clock;
        clock.start();
        const HRECORD channel = BASS_RecordStart(static_cast<DWORD>(kRecordingRate), 2, BASS_SAMPLE_FLOAT, &captureFrame, &a);
        REQUIRE_MESSAGE(channel != 0, "BASS_RecordStart: error " << BASS_ErrorGetCode());
        QThread::msleep(1000);
        // ask before the stop: the stop frees a recording channel (first run: "no info" after it)
        BASS_CHANNELINFO shape;
        const bool shapePresent = BASS_ChannelGetInfo(channel, &shape) != 0;
        const bool stopped = BASS_ChannelStop(channel) != 0;
        const qint64 elapsedMs = clock.elapsed();
        const std::int64_t frames = a.frames.load();
        const double recordedMs = 1000.0 * static_cast<double>(frames) / kRecordingRate;
        const std::size_t here = std::hash<std::thread::id>{}(std::this_thread::get_id());

        MESSAGE("Input " << device << (infoPresent && info.name != nullptr ? std::string(" (") + info.name + ")" : std::string())
                           << std::string(withOutput ? ", beside the running BassEngine" : ", without output device") << "; in " << elapsedMs
                           << " ms recorded: " << frames << " samples = " << std::to_string(recordedMs)
                           << " ms; callback " << a.calls.load() << " times, blocks " << a.smallestBlock.load() << " to "
                           << a.largestBlock.load() << " samples; largest magnitude " << std::to_string(a.peak.load())
                           << (shapePresent ? "; channel: " + std::to_string(shape.freq) + " Hz, " + std::to_string(shape.chans) +
                                            " channels, float " + ((shape.flags & BASS_SAMPLE_FLOAT) != 0 ? "yes" : "no")
                                      : std::string("; channel: no info")));
        CHECK(stopped);
        CHECK(a.calls.load() > 0);
        CHECK_FALSE(a.odd.load());
        // the callback does not run in the thread that started the recording
        CHECK(a.thread.load() != here);
        // about as much arrives as the clock says
        CHECK(recordedMs > 0.6 * static_cast<double>(elapsedMs));
        CHECK(recordedMs < 1.2 * static_cast<double>(elapsedMs));
        if (shapePresent)
        {
            CHECK(shape.freq == static_cast<DWORD>(kRecordingRate));
            CHECK(shape.chans == 2);
            CHECK((shape.flags & BASS_SAMPLE_FLOAT) != 0);
        }
        // after the stop nothing more arrives
        const std::int64_t after = a.frames.load();
        QThread::msleep(150);
        CHECK(a.frames.load() == after);
        // the output of the engine has not disturbed the recording
        if (withOutput) CHECK(engine.isInitialized());
        CHECK(BASS_RecordFree() != 0);
    }
}
