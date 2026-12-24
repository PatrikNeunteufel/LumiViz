/**
 * @file test_LoopBelegeAufnahme.cpp
 * @brief Loop, vor Stufe 11b: Belege zur Tonaufnahme mit BASS
 *        (docs/audio/Loop_Konzept.md §4h, „Record sample")
 *
 * Diese Tests bauen NICHTS am Loop. Sie halten fest, was BASS an dieser
 * Installation mit einem Eingang tut — bevor das Fenster „Record sample"
 * darauf gebaut wird:
 *
 * - Teil 1 (nimmt nichts auf): welche Eingaenge nennt BASS?
 * - Teil 2 (nimmt auf): laesst sich der Eingang oeffnen, waehrend die
 *   `BassEngine` ihr Ausgabegeraet haelt? Kommt der Ton in dem Format, das
 *   verlangt wurde (48000 Hz, Stereo, float)? In welchem Thread laeuft der
 *   Rueckruf, wie gross sind die Bloecke, kommt so viel an, wie die Uhr sagt?
 *
 * **Teil 2 nimmt rund eine Sekunde vom Standard-Eingang auf und laeuft
 * deshalb nur mit `LUMIVIZ_AUFNAHME_BELEG=1`.** Gespeichert wird nichts;
 * gemeldet werden Zahlen (Menge, Bloecke, groesster Betrag).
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

/// Was der Rueckruf der Aufnahme zaehlt.
struct Recording
{
    std::atomic<std::int64_t> frames{0};
    std::atomic<int> calls{0};
    std::atomic<int> smallestBlock{INT_MAX};
    std::atomic<int> largestBlock{0};
    std::atomic<float> peak{0.0f};
    std::atomic<bool> odd{false};      ///< ein Block war kein Vielfaches von Stereo-float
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
    return TRUE;  // weiter aufnehmen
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
            const bool an = (info.flags & BASS_DEVICE_ENABLED) != 0;
            if (an) ++usable;
            list += "\n  " + std::to_string(device) + ": " + (info.name != nullptr ? info.name : "?") +
                     (an ? "" : " [aus]") + ((info.flags & BASS_DEVICE_DEFAULT) != 0 ? " [Standard]" : "") +
                     ((info.flags & BASS_DEVICE_LOOPBACK) != 0 ? " [Mitschnitt der Ausgabe]" : "");
        }
        MESSAGE("BASS names " << number << " inputs, of these usable " << usable << ":" << list);
        CHECK(number >= 0);  // ein Rechner ohne Eingang ist kein Fehler
    }

    TEST_CASE("Evidence loop recording 2: record beside the running BassEngine — format; blocks; amount")
    {
        if (qEnvironmentVariableIntValue("LUMIVIZ_AUFNAHME_BELEG") != 1)
        {
            MESSAGE("records from the default input — runs only with LUMIVIZ_AUFNAHME_BELEG=1; nothing checked");
            return;
        }
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QCoreApplication app{argc, argv};

        // die Engine haelt ihr Ausgabegeraet, wie im Programm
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
        const bool infoDa = BASS_RecordGetDeviceInfo(device, &info) != 0;

        Recording a;
        QElapsedTimer clock;
        clock.start();
        const HRECORD channel = BASS_RecordStart(static_cast<DWORD>(kRecordingRate), 2, BASS_SAMPLE_FLOAT, &captureFrame, &a);
        REQUIRE_MESSAGE(channel != 0, "BASS_RecordStart: error " << BASS_ErrorGetCode());
        QThread::msleep(1000);
        // vor dem Stop fragen: der Stop gibt einen Aufnahme-Kanal frei (erster Lauf: danach „keine Auskunft")
        BASS_CHANNELINFO form;
        const bool formDa = BASS_ChannelGetInfo(channel, &form) != 0;
        const bool stopped = BASS_ChannelStop(channel) != 0;
        const qint64 elapsedMs = clock.elapsed();
        const std::int64_t frames = a.frames.load();
        const double recordedMs = 1000.0 * static_cast<double>(frames) / kRecordingRate;
        const std::size_t here = std::hash<std::thread::id>{}(std::this_thread::get_id());

        MESSAGE("Input " << device << (infoDa && info.name != nullptr ? std::string(" (") + info.name + ")" : std::string())
                           << std::string(withOutput ? ", beside the running BassEngine" : ", without output device") << "; in " << elapsedMs
                           << " ms recorded: " << frames << " samples = " << std::to_string(recordedMs)
                           << " ms; callback " << a.calls.load() << " times, blocks " << a.smallestBlock.load() << " to "
                           << a.largestBlock.load() << " samples; largest magnitude " << std::to_string(a.peak.load())
                           << (formDa ? "; channel: " + std::to_string(form.freq) + " Hz, " + std::to_string(form.chans) +
                                            " channels, float " + ((form.flags & BASS_SAMPLE_FLOAT) != 0 ? "yes" : "no")
                                      : std::string("; channel: no info")));
        CHECK(stopped);
        CHECK(a.calls.load() > 0);
        CHECK_FALSE(a.odd.load());
        // der Rueckruf laeuft nicht im Thread, der die Aufnahme gestartet hat
        CHECK(a.thread.load() != here);
        // es kommt ungefaehr so viel an, wie die Uhr sagt
        CHECK(recordedMs > 0.6 * static_cast<double>(elapsedMs));
        CHECK(recordedMs < 1.2 * static_cast<double>(elapsedMs));
        if (formDa)
        {
            CHECK(form.freq == static_cast<DWORD>(kRecordingRate));
            CHECK(form.chans == 2);
            CHECK((form.flags & BASS_SAMPLE_FLOAT) != 0);
        }
        // nach dem Stop kommt nichts mehr
        const std::int64_t after = a.frames.load();
        QThread::msleep(150);
        CHECK(a.frames.load() == after);
        // die Ausgabe der Engine hat die Aufnahme nicht gestoert
        if (withOutput) CHECK(engine.isInitialized());
        CHECK(BASS_RecordFree() != 0);
    }
}
