/**
 ****************************************************************************************
 * @file   test_LoopTonThreads.cpp
 * @brief  Loop: Toene auf mehreren Threads gleichzeitig gerechnet, Bit fuer Bit
 *         wie allein (docs/audio/Spielweisen_Konzept.md §4.5, Stufe 29a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine. Die Toene sind die, die das
 * Programm rechnen wuerde: alle Tonnamen der mitgelieferten Loops ohne die
 * ganzen Stuecke (geplant mit der Auskunft ueber die Saiten, wie im Programm)
 * und je mitgeliefertem Instrument eine Probe. Zuerst rechnet ein Thread jeden Ton allein und haelt
 * eine Pruefsumme fest; dann holen mehrere Threads die Toene aus einer
 * gemeinsamen Liste, jeder holt sein Instrument selbst (`holeInstrument`) —
 * nach `vergissTonformen`, damit auch die Formen der Shape-Schichten auf
 * mehreren Threads zugleich entstehen. Jede Pruefsumme muss gleich sein.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "shape/ToneShape.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <thread>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct ThreadApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

/// Zahl der Abtastwerte und FNV-1a ueber ihre Bytes.
struct Fingerprint
{
    std::int64_t frames = -1;
    std::uint64_t checksum = 0;

    bool operator==(const Fingerprint&) const = default;
};

Fingerprint fingerprint(const Sound& sound)
{
    Fingerprint a;
    a.frames = sound.frames();
    std::uint64_t sum = 1469598103934665603ull;
    for (const float value : sound.data)
    {
        unsigned char bytes[sizeof(float)];
        std::memcpy(bytes, &value, sizeof(float));
        for (const unsigned char byte : bytes)
        {
            sum ^= byte;
            sum *= 1099511628211ull;
        }
    }
    a.checksum = sum;
    return a;
}

/// Ein Ton wie im Programm: das Instrument holen, dann rechnen. Nicht gefunden = −1 Frames.
Fingerprint compute(const ToneSpec& tone)
{
    Instrument instrument;
    if (!holeInstrument(tone.instrument, instrument)) return {};
    return fingerprint(renderTone(instrument, tone, kRate));
}

/// Alle Toene: die der mitgelieferten Loops ohne die ganzen Stuecke und je Instrument eine Probe (C4, 400 ms).
std::vector<ToneSpec> allTones()
{
    std::vector<ToneSpec> tones;
    QStringList seen;
    const InstrumentLookup strings = instrumentInfo();
    // nie die ganzen Stuecke (S304): dieselben Kerne wie in den uebrigen Loops, auf einem Thread kosteten sie 3,5 h
    for (const QString& filePath : looptest::bundledLoops())
    {
        if (looptest::isWholePiece(filePath)) continue;
        Loop loop;
        if (!loadLoop(filePath, loop)) continue;
        loop.sanitize();
        for (const QString& name : loop.soundNames(strings))
        {
            ToneSpec tone;
            if (seen.contains(name) || !parseTone(name, tone)) continue;
            seen << name;
            tones.push_back(std::move(tone));
        }
    }
    for (const Instrument& instrument : instruments())
    {
        ToneSpec tone;
        tone.instrument = instrument.name;
        tone.height = 60;
        tone.durationMs = 400;
        tones.push_back(std::move(tone));
    }
    return tones;
}

}  // namespace

TEST_CASE("Loop tone threads 29a: on several threads as alone")
{
    ThreadApp app;
    const std::vector<ToneSpec> tones = allTones();
    REQUIRE(tones.size() > instruments().size());  // die Loops tragen Toene bei
    for (const Instrument& instrument : instruments()) looptest::rememberSamplesWithoutEngine(instrument);

    std::vector<Fingerprint> alone;
    alone.reserve(tones.size());
    for (const ToneSpec& tone : tones) alone.push_back(compute(tone));
    const auto computed = std::count_if(alone.begin(), alone.end(), [](const Fingerprint& a) { return a.frames > 0; });
    REQUIRE(computed == static_cast<std::ptrdiff_t>(tones.size()));  // jedes Instrument gefunden

    lumi::shape::forgetToneShapes();  // die Formen entstehen gleich neu, auf mehreren Threads
    const unsigned number = std::clamp(std::thread::hardware_concurrency(), 4u, 8u);
    std::vector<Fingerprint> horizontalSum(tones.size());
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> threads;
    for (unsigned t = 0; t < number; ++t)
        threads.emplace_back([&] {
            for (std::size_t i = next++; i < tones.size(); i = next++) horizontalSum[i] = compute(tones[i]);
        });
    for (std::thread& thread : threads) thread.join();

    int different = 0;
    for (std::size_t i = 0; i < tones.size(); ++i)
        if (!(horizontalSum[i] == alone[i]))
        {
            ++different;
            MESSAGE("different: " << tones[i].instrument.toStdString() << " " << tones[i].height << " " << tones[i].durationMs << " ms");
        }
    MESSAGE(tones.size() << " tones on " << number << " Threads");
    CHECK(different == 0);
}
