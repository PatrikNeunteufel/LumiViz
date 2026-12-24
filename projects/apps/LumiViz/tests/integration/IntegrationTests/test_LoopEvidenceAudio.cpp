/**
 ****************************************************************************************
 * @file   test_LoopBelegeTon.cpp
 * @brief  Loop, vor Stufe 3: Belege zur selbst rechnenden Quelle im Mixer
 *         (docs/audio/Loop_Konzept.md §5 Stufe 2, Entscheid L1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Diese Tests bauen NICHTS am Loop. Sie halten fest, was BASS und BASSmix an
 * dieser Installation mit einer Quelle tun, die ihren Ton in einem Rueckruf
 * selbst rechnet — bevor der Klangerzeuger darauf gebaut wird:
 *
 * - Teil 1 (ohne Geraet): die Quelle im dekodierenden Mixer. Kommt jeder
 *   Abtastwert dort an, wo ihn der Rueckruf hingelegt hat? Addieren sich zwei
 *   solche Quellen? Wie weit holt der Mixer voraus, und wer fuehrt die Stelle?
 * - Teil 2 (mit Geraet): die Quelle im spielenden Mixer der `BassEngine`. In
 *   welchem Thread laeuft der Rueckruf, wie gross sind die Bloecke, wie lange
 *   braucht eine Aenderung bis ans Ohr?
 *
 * Der Fall mit Geraet spielt etwa zwei Sekunden sehr leisen Ton. Ohne
 * Ausgabegeraet meldet er das und prueft nichts.
 ****************************************************************************************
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
#include <memory>
#include <string>
#include <thread>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <bass.h>
#include <bassmix.h>

namespace
{

constexpr int kLoopRate = 44100;
constexpr double kLoopPi = 3.14159265358979323846;
constexpr float kLoopSoft = 0.03f;  ///< Lautstaerke des Falls mit Geraet
/// Abstand der Klicks in Abtastwerten — mit Absicht kein Vielfaches einer
/// Blockgroesse (125 ms bei 44100 Hz waeren 5512,5).
constexpr int kStep = 5513;

/// Eine Quelle, die Klicks rechnet: an jedem Vielfachen von `schritt` der Wert
/// `klick`, sonst `grund`. Die Stelle fuehrt sie selbst.
struct ClickSource
{
    std::atomic<std::int64_t> frame{0};  ///< der naechste Abtastwert, den der Rueckruf rechnet
    int step = kStep;
    float click = 0.5f;
    float reason = 0.0f;
    std::atomic<int> calls{0};
    std::atomic<int> smallestBlock{INT_MAX};
    std::atomic<int> largestBlock{0};
};

void countBlock(std::atomic<int>& calls, std::atomic<int>& smallest, std::atomic<int>& largest, int frames)
{
    calls.fetch_add(1);
    smallest.store(std::min(smallest.load(), frames));
    largest.store(std::max(largest.load(), frames));
}

DWORD CALLBACK computeClick(HSTREAM /*handle*/, void* buffer, DWORD length, void* user)
{
    auto* q = static_cast<ClickSource*>(user);
    auto* out = static_cast<float*>(buffer);
    const int frames = static_cast<int>(length / (2 * sizeof(float)));
    std::int64_t n = q->frame.load();
    for (int i = 0; i < frames; ++i, ++n)
    {
        const float v = n % q->step == 0 ? q->click : q->reason;
        out[2 * i] = v;
        out[2 * i + 1] = v;
    }
    q->frame.store(n);
    countBlock(q->calls, q->smallestBlock, q->largestBlock, frames);
    return static_cast<DWORD>(frames * 2 * sizeof(float));
}

/// Eine Quelle, die einen Sinus rechnet; die Amplitude laesst sich von aussen setzen.
struct ToneSource
{
    std::atomic<std::int64_t> frame{0};
    std::atomic<float> amp{0.5f};
    int rate = kLoopRate;
    float freq = 1000.0f;
    std::atomic<int> calls{0};
    std::atomic<int> smallestBlock{INT_MAX};
    std::atomic<int> largestBlock{0};
    std::atomic<std::size_t> thread{0};  ///< Kennung des Threads, in dem der Rueckruf zuletzt lief
};

DWORD CALLBACK computeTone(HSTREAM /*handle*/, void* buffer, DWORD length, void* user)
{
    auto* q = static_cast<ToneSource*>(user);
    auto* out = static_cast<float*>(buffer);
    const int frames = static_cast<int>(length / (2 * sizeof(float)));
    const float amp = q->amp.load();
    std::int64_t n = q->frame.load();
    for (int i = 0; i < frames; ++i, ++n)
    {
        const auto v = static_cast<float>(amp * std::sin(2.0 * kLoopPi * q->freq * static_cast<double>(n) / q->rate));
        out[2 * i] = v;
        out[2 * i + 1] = v;
    }
    q->frame.store(n);
    q->thread.store(std::hash<std::thread::id>{}(std::this_thread::get_id()));
    countBlock(q->calls, q->smallestBlock, q->largestBlock, frames);
    return static_cast<DWORD>(frames * 2 * sizeof(float));
}

/// Qt-Anwendung fuer einen Fall (die Engine fragt nach dem Ordner der Exe).
struct LoopApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    std::unique_ptr<QCoreApplication> app;
    LoopApp()
    {
        if (QCoreApplication::instance() == nullptr) app = std::make_unique<QCoreApplication>(argc, argv);
    }
};

/// `frames` Abtastwerte (Stereo, float) aus einem dekodierenden Kanal lesen.
std::vector<float> readFrames(DWORD channel, int frames)
{
    std::vector<float> buffer(static_cast<std::size_t>(frames) * 2);
    const DWORD bytes = static_cast<DWORD>(buffer.size() * sizeof(float));
    const DWORD loaded = BASS_ChannelGetData(channel, buffer.data(), bytes | BASS_DATA_FLOAT);
    buffer.resize(loaded == static_cast<DWORD>(-1) ? 0 : loaded / sizeof(float));
    return buffer;
}

HSTREAM clickStream(ClickSource& q)
{
    return BASS_StreamCreate(kLoopRate, 2, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT, &computeClick, &q);
}

}  // namespace

// =============================================================================
// Teil 1 — die selbst rechnende Quelle im dekodierenden Mixer (ohne Geraet)
// =============================================================================

TEST_CASE("Evidence loop 1: the self-computing source in the decoding mixer")
{
    // Geraet 0 = kein Ton: dekodieren geht ohne Ausgabegeraet
    REQUIRE(BASS_Init(0, kLoopRate, 0, nullptr, nullptr) != 0);
    const HSTREAM mixer = BASS_Mixer_StreamCreate(kLoopRate, 2, BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT);
    REQUIRE(mixer != 0);

    ClickSource q;
    const HSTREAM source = clickStream(q);
    REQUIRE_MESSAGE(source != 0, "BASS_StreamCreate with callback: error " << BASS_ErrorGetCode());
    REQUIRE_MESSAGE(BASS_Mixer_StreamAddChannel(mixer, source, BASS_MIXER_CHAN_NORAMPIN) != 0,
                    "the source cannot be attached to the mixer: error " << BASS_ErrorGetCode());

    SUBCASE("every click arrives exactly to the sample no matter how it is read")
    {
        // in ungleichen Stuecken lesen: die Lage der Klicks darf daran nicht haengen
        std::vector<float> all;
        for (const int piece : {1000, 4096, 777, 20000, 3})
        {
            const std::vector<float> part = readFrames(mixer, piece);
            REQUIRE(part.size() == static_cast<std::size_t>(piece) * 2u);
            all.insert(all.end(), part.begin(), part.end());
        }
        int wrongButton = 0;
        int clicks = 0;
        std::int64_t firstWrong = -1;
        for (std::size_t i = 0; i + 1 < all.size(); i += 2)
        {
            const auto n = static_cast<std::int64_t>(i / 2);
            const float target = n % kStep == 0 ? 0.5f : 0.0f;
            if (target != 0.0f) ++clicks;
            if (all[i] != target || all[i + 1] != target)
            {
                ++wrongButton;
                if (firstWrong < 0) firstWrong = n;
            }
        }
        MESSAGE("read " << all.size() / 2 << " samples, " << clicks << " clicks, wrong " << wrongButton
                           << " (first at " << firstWrong << "); callback " << q.calls.load()
                           << " times, blocks " << q.smallestBlock.load() << " to " << q.largestBlock.load()
                           << " samples; the source stands at " << q.frame.load());
        CHECK(clicks == 5);
        CHECK(wrongButton == 0);
    }

    SUBCASE("two self-computing sources add up")
    {
        ClickSource reason;
        reason.click = 0.25f;
        reason.reason = 0.25f;  // ueberall 0.25
        const HSTREAM second = clickStream(reason);
        REQUIRE(second != 0);
        REQUIRE(BASS_Mixer_StreamAddChannel(mixer, second, BASS_MIXER_CHAN_NORAMPIN) != 0);
        const std::vector<float> sum = readFrames(mixer, 12000);
        REQUIRE(sum.size() == 12000u * 2u);
        int wrongButton = 0;
        for (std::size_t i = 0; i + 1 < sum.size(); i += 2)
        {
            const float target = (i / 2) % kStep == 0 ? 0.75f : 0.25f;
            if (sum[i] != target || sum[i + 1] != target) ++wrongButton;
        }
        MESSAGE("Sum of click and ground: wrong " << wrongButton << " of 12000");
        CHECK(wrongButton == 0);
        BASS_StreamFree(second);
    }

    SUBCASE("the source keeps the position itself — the mixer does not fetch ahead")
    {
        (void)readFrames(mixer, 3000);
        const std::int64_t ahead = q.frame.load() - 3000;
        // die Quelle springt: 100 Abtastwerte vor den zehnten Klick
        q.frame.store(10LL * kStep - 100);
        const std::vector<float> after = readFrames(mixer, 1000);
        REQUIRE(after.size() == 1000u * 2u);
        int clickAt = -1;
        for (std::size_t i = 0; i + 1 < after.size(); i += 2)
        {
            if (after[i] != 0.0f)
            {
                clickAt = static_cast<int>(i / 2);
                break;
            }
        }
        MESSAGE("after 3000 samples read the mixer has fetched " << ahead
                                                                  << " ahead; after the jump the click lies at "
                                                                  << clickAt << " (expected 100)");
        CHECK(ahead == 0);
        CHECK(clickAt == 100);
    }

    SUBCASE("what BASSmix knows about the position of such a source")
    {
        (void)readFrames(mixer, 3000);
        const QWORD bytes = BASS_Mixer_ChannelGetPosition(source, BASS_POS_BYTE);
        const auto frames =
            bytes == static_cast<QWORD>(-1) ? -1 : static_cast<std::int64_t>(bytes / (2 * sizeof(float)));
        // setzen: BASS meldet Erfolg, die Quelle erfaehrt davon nichts — sie
        // rechnet weiter, wo sie stand. Wer die Stelle setzen will, setzt sie
        // an der Quelle selbst (Fall darueber).
        const BOOL isSet = BASS_Mixer_ChannelSetPosition(source, 0, BASS_POS_BYTE);
        const int errorText = isSet != 0 ? 0 : BASS_ErrorGetCode();
        const std::string result = isSet != 0 ? "meldet Erfolg" : "meldet Fehler";
        MESSAGE("BASS_Mixer_ChannelGetPosition after 3000 samples: " << frames
                << "; BASS_Mixer_ChannelSetPosition to 0: " << result << " (error " << errorText
                << "); the source then stands at " << q.frame.load());
        CHECK(frames == 3000);
        CHECK(isSet != 0);
        CHECK(q.frame.load() == 3000);
    }

    BASS_StreamFree(mixer);
    BASS_StreamFree(source);
    BASS_Free();
}

// =============================================================================
// Teil 2 — die selbst rechnende Quelle im spielenden Mixer der Engine
// =============================================================================

TEST_CASE("Evidence loop 2: the self-computing source in the playing mixer of the BassEngine")
{
    LoopApp app;
    BassEngine engine;
    if (!engine.initialize())
    {
        MESSAGE("no output device: nothing checked (" << engine.getLastError().toStdString() << ")");
        return;
    }
    ToneSource t;
    t.rate = engine.getSampleRate();
    const AudioStreamHandle mixer = engine.createMixer();
    REQUIRE(mixer != INVALID_STREAM);
    const HSTREAM source = BASS_StreamCreate(static_cast<DWORD>(t.rate), 2,
                                             BASS_STREAM_DECODE | BASS_SAMPLE_FLOAT, &computeTone, &t);
    REQUIRE_MESSAGE(source != 0, "BASS_StreamCreate with callback: error " << BASS_ErrorGetCode());
    REQUIRE(BASS_Mixer_StreamAddChannel(static_cast<HSTREAM>(mixer), source, 0) != 0);
    engine.setVolume(mixer, kLoopSoft);

    QElapsedTimer clock;
    clock.start();
    REQUIRE(engine.play(mixer));
    QThread::msleep(1000);
    const qint64 elapsedMs = clock.elapsed();
    const std::int64_t computed = t.frame.load();
    const double computedMs = 1000.0 * static_cast<double>(computed) / t.rate;
    const std::size_t here = std::hash<std::thread::id>{}(std::this_thread::get_id());
    MESSAGE("Rate " << t.rate << " Hz; in " << elapsedMs << " ms computed: " << computed << " samples = "
                    << std::to_string(computedMs) << " ms of audio; callback " << t.calls.load() << " times, blocks "
                    << t.smallestBlock.load() << " to " << t.largestBlock.load() << " samples ("
                    << std::to_string(1000.0 * t.smallestBlock.load() / t.rate) << " to "
                    << std::to_string(1000.0 * t.largestBlock.load() / t.rate) << " ms)");
    CHECK(engine.isPlaying(mixer));
    CHECK(t.calls.load() > 0);
    // der Rueckruf laeuft nicht im Thread, der den Mixer gestartet hat
    CHECK(t.thread.load() != here);
    // der Mixer holt, was er spielt — nicht wesentlich mehr, nicht wesentlich weniger
    CHECK(computedMs > 0.6 * static_cast<double>(elapsedMs));
    CHECK(computedMs < 1.5 * static_cast<double>(elapsedMs));

    float left = 0.0f, right = 0.0f;
    REQUIRE(engine.getChannelLevels(mixer, left, right));
    const float previous = left;
    CHECK(previous > 0.1f);

    // eine Aenderung von aussen (wie ein Dreh im Panel): wie lange bis ans Ohr?
    t.amp.store(0.0f);
    int delayMs = -1;
    QElapsedTimer since;
    since.start();
    while (since.elapsed() <= 800)
    {
        REQUIRE(engine.getChannelLevels(mixer, left, right));
        if (left < previous / 20.0f)
        {
            delayMs = static_cast<int>(since.elapsed());
            break;
        }
        QThread::msleep(5);
    }
    MESSAGE("Level before " << std::to_string(previous) << "; the amplitude at zero arrives after about " << delayMs
                            << " ms in the level of the mixer");
    CHECK(delayMs >= 0);
    CHECK(delayMs < 200);

    engine.mixerRemoveSource(static_cast<AudioStreamHandle>(source));
    engine.freeStream(mixer);
}
