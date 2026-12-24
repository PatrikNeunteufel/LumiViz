/**
 ****************************************************************************************
 * @file   test_LoopEffekte.cpp
 * @brief  Loop: die Effekte am Clip als Rechenbausteine — Verzerrer, Echo, Hall
 *         (docs/audio/Loop_Konzept.md §4g, Entscheid G1 b)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster: die Bausteine rechnen Bloecke um, die Faelle
 * zaehlen die Werte nach. Der letzte Fall misst, wie lange das Rechnen dauert
 * — er meldet Zahlen und prueft nur, dass die Kette schneller rechnet, als der
 * Ton laeuft. `LUMIVIZ_EFFEKT_MESSUNG_S=<Sekunden>` misst an mehr Ton.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Effects.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/ComputeCore.hpp"

#include <QByteArray>
#include <QString>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kEffectRate = 44100;

/// Rauschen, immer dasselbe: Stereo, Betrag bis `spitze`.
std::vector<float> whiteNoise(int frames, float peak = 0.5f)
{
    std::vector<float> values(2 * static_cast<std::size_t>(frames));
    std::uint32_t state = 12345u;
    for (float& value : values)
    {
        state = state * 1664525u + 1013904223u;
        value = (static_cast<float>(state >> 8) / 8388608.0f - 1.0f) * peak;
    }
    return values;
}

/// Ein Schlag am Anfang, danach Stille.
std::vector<float> strike(int frames)
{
    std::vector<float> values(2 * static_cast<std::size_t>(frames), 0.0f);
    values[0] = 1.0f;
    values[1] = 1.0f;
    return values;
}

/// Mittlere Leistung der linken Seite in einem Stueck, in dB.
double levelDb(const std::vector<float>& values, double fromSec, double toSec)
{
    const auto from = static_cast<std::size_t>(fromSec * kEffectRate);
    const auto to = std::min(static_cast<std::size_t>(toSec * kEffectRate), values.size() / 2);
    double sum = 0.0;
    for (std::size_t f = from; f < to; ++f) sum += static_cast<double>(values[2 * f]) * values[2 * f];
    return 10.0 * std::log10(sum / static_cast<double>(std::max<std::size_t>(1, to - from)) + 1.0e-30);
}

/// Eine feste Rechenarbeit, gegen die sich eine Messung vergleichen laesst:
/// drosselt der Rechner, dauert auch sie laenger.
double clockProbeMs()
{
    const auto start = std::chrono::steady_clock::now();
    volatile double sum = 0.0;
    for (int i = 1; i <= 4'000'000; ++i) sum = sum + std::sqrt(static_cast<double>(i));
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

}  // namespace

TEST_CASE("Loop effects: without an effect switched on the tone stays as it is")
{
    const std::vector<float> previous = whiteNoise(4000);
    std::vector<float> values = previous;
    ClipEffectChain chain;
    ClipEffects effects;
    effects.hole<ClipHall>().seconds = 5.0;  // eingestellt, aber aus
    chain.setUp(effects, kEffectRate, 120.0);
    CHECK(!chain.an());
    chain.compute(values.data(), 4000);
    CHECK(values == previous);

    SUBCASE("an effect with Mix 0 changes nothing either")
    {
        effects.hole<ClipDistortion>() = {true, 0.9, 0.5, 0.0};
        effects.hole<ClipEcho>() = {true, EchoTime::Eighth, 0.5, 0.0, 0.0};
        effects.hole<ClipHall>().an = true;
        effects.hole<ClipHall>().mix = 0.0;
        chain.setUp(effects, kEffectRate, 120.0);
        chain.compute(values.data(), 4000);
        CHECK(values == previous);
    }
}

TEST_CASE("Loop effects: the distortion raises soft parts and leaves the peak at 1")
{
    Distortion distortion;
    distortion.setUp({true, 0.5, 1.0, 1.0}, kEffectRate);

    // ein Gleichwert von 0,5 landet bei tanh(8 * 0,5 * 0,5) / tanh(8 * 0,5)
    std::vector<float> same(2 * 2000, 0.5f);
    distortion.compute(same.data(), 2000);
    CHECK(same[2 * 1999] == doctest::Approx(std::tanh(2.0) / std::tanh(4.0)).epsilon(0.001));

    // ein Sinus mit Spitze 1 bleibt bei 1
    distortion.clear();
    std::vector<float> sinus(2 * 4410);
    for (int f = 0; f < 4410; ++f)
        sinus[2 * f] = sinus[2 * f + 1] = static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * f / kEffectRate));
    distortion.compute(sinus.data(), 4410);
    float peak = 0.0f;
    for (const float value : sinus) peak = std::max(peak, std::abs(value));
    CHECK(peak <= 1.0001f);
    CHECK(peak > 0.95f);
}

TEST_CASE("Loop effects: the echo repeats in the note value and every repeat is softer by Feedback")
{
    // 120 BPM, eine Viertel: 0,5 s = 22050 Abtastwerte
    EchoEffect echo;
    echo.setUp({true, EchoTime::Quarter, 0.5, 0.0, 0.5}, kEffectRate, 120.0);
    REQUIRE(echo.delay() == 22050);

    const int frames = 4 * 22050;
    std::vector<float> values = strike(frames);
    echo.compute(values.data(), frames);
    CHECK(values[0] == doctest::Approx(0.5));               // der Schlag selbst, Mix 50 %
    CHECK(values[2 * 22050] == doctest::Approx(0.5));       // die erste Wiederholung
    CHECK(values[2 * 44100] == doctest::Approx(0.25));      // um Feedback leiser
    CHECK(values[2 * 66150 + 1] == doctest::Approx(0.125)); // rechts wie links
    // dazwischen ist Stille
    float beside = 0.0f;
    for (int f = 1; f < frames; ++f)
        if (f % 22050 != 0) beside = std::max(beside, std::abs(values[2 * static_cast<std::size_t>(f)]));
    CHECK(beside < 1.0e-6f);

    SUBCASE("the time follows the tempo and the note value")
    {
        echo.setUp({true, EchoTime::DottedEighth, 0.5, 0.0, 0.5}, kEffectRate, 100.0);
        CHECK(echo.delay() == 19845);  // 0,75 Schlaege * 0,6 s * 44100
        echo.setUp({false, EchoTime::Quarter, 0.5, 0.0, 0.5}, kEffectRate, 120.0);
        CHECK(echo.delay() == 0);
    }
    SUBCASE("with Damping every repeat becomes darker and so softer at the peak")
    {
        echo.setUp({true, EchoTime::Quarter, 0.5, 0.8, 0.5}, kEffectRate, 120.0);
        std::vector<float> damped = strike(frames);
        echo.compute(damped.data(), frames);
        CHECK(damped[2 * 22050] == doctest::Approx(0.5));  // die erste kommt noch ungefiltert
        CHECK(std::abs(damped[2 * 44100]) < 0.2f);
    }
}

TEST_CASE("Loop effects: the reverb falls by 60 dB in the time that is set")
{
    ReverbEffect hall;
    ClipHall values;
    values.an = true;
    values.seconds = 2.0;
    values.damping = 0.0;
    values.mix = 1.0;

    for (const double size : {0.0, 0.5, 1.0})
    {
        CAPTURE(size);
        values.size = size;
        hall.setUp(values, kEffectRate);
        const int frames = 3 * kEffectRate;
        std::vector<float> tone = strike(frames);
        hall.compute(tone.data(), frames);
        // zwei Fenster im Abstand von 2 s: dazwischen liegen 60 dB
        const double early = levelDb(tone, 0.2, 0.5);
        const double late = levelDb(tone, 2.2, 2.5);
        MESSAGE("Size " << size << ": " << early << " dB at 0.2 to 0.5 s, " << late
                        << " dB at 2.2 to 2.5 s, falloff " << (early - late) << " dB");
        CHECK(early - late > 54.0);
        CHECK(early - late < 66.0);
    }
}

TEST_CASE("Loop effects: no matter in which blocks it is computed the result is the same")
{
    ClipEffects effects;
    effects.hole<ClipDistortion>() = {true, 0.6, 0.4, 0.7};
    effects.hole<ClipEcho>() = {true, EchoTime::Sixteenth, 0.6, 0.4, 0.4};
    effects.hole<ClipHall>() = {true, 0.7, 1.2, 0.5, 0.3};
    const int frames = 30000;
    const std::vector<float> tone = whiteNoise(frames);

    ClipEffectChain inOnePiece;
    inOnePiece.setUp(effects, kEffectRate, 128.0);
    CHECK(inOnePiece.an());
    std::vector<float> a = tone;
    inOnePiece.compute(a.data(), frames);

    // dieselben Groessen, die der Mixer im Beleg aus Stufe 2 holte: 3 bis 8167
    ClipEffectChain inPieces;
    inPieces.setUp(effects, kEffectRate, 128.0);
    std::vector<float> b = tone;
    const int pieces[] = {3, 441, 8167, 220, 1, 5000};
    int position = 0;
    for (int i = 0; position < frames; ++i)
    {
        const int n = std::min(pieces[i % 6], frames - position);
        inPieces.compute(b.data() + 2 * static_cast<std::ptrdiff_t>(position), n);
        position += n;
    }
    CHECK(a == b);
    CHECK(a != tone);

    SUBCASE("after clear the chain sounds as if freshly set up")
    {
        const std::vector<float> single = strike(8000);
        std::vector<float> used = single;
        inOnePiece.clear();
        inOnePiece.compute(used.data(), 8000);
        ClipEffectChain fresh;
        fresh.setUp(effects, kEffectRate, 128.0);
        std::vector<float> freshOutput = single;
        fresh.compute(freshOutput.data(), 8000);
        CHECK(used == freshOutput);
    }
}

TEST_CASE("Loop effects: how long a clip rings on")
{
    ClipEffects effects;
    CHECK(tailSeconds(effects, 120.0) == 0.0);
    effects.hole<ClipDistortion>().an = true;  // ein Verzerrer klingt nicht nach
    CHECK(tailSeconds(effects, 120.0) == 0.0);
    effects.hole<ClipHall>().an = true;
    effects.hole<ClipHall>().seconds = 1.8;
    CHECK(tailSeconds(effects, 120.0) == doctest::Approx(1.8));
    // Viertel bei 120 BPM = 0,5 s; Feedback 0,5 braucht zehn Wiederholungen bis -60 dB
    effects.hole<ClipEcho>() = {true, EchoTime::Quarter, 0.5, 0.0, 0.5};
    CHECK(tailSeconds(effects, 120.0) == doctest::Approx(0.5 * 11 + 1.8));
}

// --- Die Ketten im Klangerzeuger (12b Teil 2) ---
//
// Der kleine Loop: ein Schlag je Takt, 120 BPM — ein Muster von vier Takten
// dauert 88200 Abtastwerte. Kanal K spielt „M" (ein Schlag am Anfang, mit
// den Effekten) und danach „L" (leer): ein Durchlauf ist 176400 lang. Der
// Klang ist 2000 Abtastwerte lang und hat ueberall den Wert 0,5.

namespace
{

Loop effectLoop(const ClipEffects& effects, double firstStep = 1.0)
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    Pattern m;
    m.name = QStringLiteral("M");
    m.lanes = {{QStringLiteral("A"), QStringLiteral("a.wav"), 1.0, 0.0, false}};
    m.rows = {{firstStep}};
    Pattern empty = m;
    empty.name = QStringLiteral("L");
    empty.rows = {{}};
    loop.pattern = {m, empty};
    loop.channels = {
        {QStringLiteral("K"), true, {LoopClip{QStringLiteral("M"), 0, 1, effects}, LoopClip{QStringLiteral("L"), 4, 1}}}};
    loop.sanitize();
    return loop;
}

std::shared_ptr<const Sounds> effectSound()
{
    Sound sound;
    sound.data.assign(2 * 2000, 0.5f);
    return std::make_shared<const Sounds>(Sounds{std::make_shared<const Sound>(std::move(sound))});
}

/// `frames` Abtastwerte aus dem Klangerzeuger holen, in Bloecken wie der Mixer.
std::vector<float> play(SoundGenerator& generator, int frames, int block = 441)
{
    std::vector<float> values(2 * static_cast<std::size_t>(frames));
    for (int position = 0; position < frames; position += block)
        generator.render(values.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(block, frames - position));
    return values;
}

float largestMagnitude(const std::vector<float>& values)
{
    float peak = 0.0f;
    for (const float value : values) peak = std::max(peak, std::abs(value));
    return peak;
}

ClipEffects echoOnly(double feedback = 0.8, double mix = 0.5, EchoTime time = EchoTime::Quarter)
{
    ClipEffects effects;
    effects.hole<ClipEcho>() = {true, time, feedback, 0.0, mix};
    return effects;
}

}  // namespace

TEST_CASE("Loop effects in the sound generator: a clip with effects sounds like its tone through the chain")
{
    ClipEffects effects = echoOnly(0.5);
    effects.hole<ClipDistortion>() = {true, 0.5, 0.8, 1.0};
    effects.hole<ClipHall>() = {true, 0.5, 0.6, 0.3, 0.3};
    const Loop loop = effectLoop(effects);
    const auto sounds = effectSound();
    const int frames = 176400;

    SoundGenerator generator;
    const auto program = buildProgram(loop, kEffectRate, sounds);
    REQUIRE(program->procedure.buses.size() == 1u);
    REQUIRE(program->effects != nullptr);
    generator.setProgram(program);
    const std::vector<float> played = play(generator, frames);

    // dasselbe von Hand: der Ton ohne Effekte, dann die Kette darueber
    std::vector<float> byHand(2 * static_cast<std::size_t>(frames));
    compute(program->procedure, *sounds, 0, frames, byHand.data());
    const std::vector<float> dry = byHand;
    ClipEffectChain chain;
    chain.setUp(effects, kEffectRate, 120.0);
    chain.compute(byHand.data(), frames);

    float distance = 0.0f;
    for (std::size_t i = 0; i < played.size(); ++i) distance = std::max(distance, std::abs(played[i] - byHand[i]));
    MESSAGE("largest distance between sound generator and chain by hand: " << distance << " (peak "
                                                                            << largestMagnitude(played) << ")");
    // nicht null: der Klangerzeuger hoert auf zu rechnen, wenn ein Clip um 60 dB verklungen ist
    CHECK(distance < 0.001f);
    CHECK(played != dry);
}

TEST_CASE("Loop effects in the sound generator: the effects hit only their clip and ring on past its end")
{
    const auto sounds = effectSound();
    SoundGenerator generator;

    SUBCASE("a second clip of the same base without effects stays as it is")
    {
        // der Verzerrer klingt nicht nach: beim zweiten Clip ist der erste vorbei
        ClipEffects distorted;
        distorted.hole<ClipDistortion>() = {true, 0.8, 0.5, 1.0};
        Loop loop = effectLoop(distorted);
        loop.channels[0].clips[1].pattern = QStringLiteral("M");
        loop.sanitize();
        const auto program = buildProgram(loop, kEffectRate, sounds);
        REQUIRE(program->procedure.buses.size() == 1u);
        generator.setProgram(program);
        const std::vector<float> played = play(generator, 100000);
        std::vector<float> dry(2 * 100000);
        compute(program->procedure, *sounds, 0, 100000, dry.data());
        // der erste Clip (Schlag bei 0) ist verzerrt, der zweite (Schlag bei 88200) auf den Wert gleich
        CHECK(played[2 * 1000] != dry[2 * 1000]);
        CHECK(std::equal(played.begin() + 2 * 88000, played.end(), dry.begin() + 2 * 88000));
        CHECK(dry[2 * 88300] == 0.5f);
    }
    SUBCASE("the echo of a clip rings on when the clip has ended")
    {
        const auto program = buildProgram(effectLoop(echoOnly(0.8)), kEffectRate, sounds);
        generator.setProgram(program);
        const std::vector<float> played = play(generator, 100000);
        // der Clip endet bei 88200; die vierte Wiederholung kommt genau dort:
        // Mix 0,5 * Klang 0,5 * Feedback 0,8 hoch 3
        CHECK(played[2 * 88300] == doctest::Approx(0.128));
        std::vector<float> dry(2 * 100000);
        compute(program->procedure, *sounds, 0, 100000, dry.data());
        CHECK(dry[2 * 88300] == 0.0f);
    }
}

TEST_CASE("Loop effects in the sound generator: after a far jump the tail starts anew but not after a short one")
{
    // Entscheid Patrik S113, G1 b; die Grenze von 200 ms ist von Claude gesetzt
    const auto sounds = effectSound();
    const auto program = buildProgram(effectLoop(echoOnly(0.8)), kEffectRate, sounds);
    SoundGenerator generator;
    generator.setProgram(program);
    (void)play(generator, 30000);  // der Schlag und seine erste Wiederholung (bei 22050) sind durch

    SUBCASE("far: the second repeat does not come as with a fresh sound generator")
    {
        generator.setPosition(44000);  // 14000 weiter als erwartet = 317 ms
        const std::vector<float> after = play(generator, 20000);
        CHECK(largestMagnitude(after) == 0.0f);
    }
    SUBCASE("short: the tail goes on")
    {
        generator.setPosition(30000 + 4410);  // 100 ms
        const std::vector<float> after = play(generator, 20000);
        // die zweite Wiederholung: 22050 Abtastwerte nach der ersten, gezaehlt in gerechneten Bloecken
        CHECK(after[2 * (44100 - 30000 + 100)] == doctest::Approx(0.2));
    }
    SUBCASE("the same without a jump")
    {
        const std::vector<float> after = play(generator, 20000);
        CHECK(after[2 * (44100 - 30000 + 100)] == doctest::Approx(0.2));
    }
}

TEST_CASE("Loop effects in the sound generator: a new program takes the tail along where it fits")
{
    const auto sounds = effectSound();
    SoundGenerator generator;
    const auto first = buildProgram(effectLoop(echoOnly(0.8)), kEffectRate, sounds);
    generator.setProgram(first);
    (void)play(generator, 30000);
    const std::size_t second = 2 * (44100 - 30000 + 100);  // die zweite Wiederholung, nach 30000 gespielten

    SUBCASE("the step in the pattern is deleted: what was already sounding rings out")
    {
        generator.setProgram(buildProgram(effectLoop(echoOnly(0.8), 0.0), kEffectRate, sounds));
        const std::vector<float> after = play(generator, 20000);
        CHECK(after[second] == doctest::Approx(0.2));
    }
    SUBCASE("only Mix changes: the tail stays and comes with the new mix")
    {
        generator.setProgram(buildProgram(effectLoop(echoOnly(0.8, 0.25)), kEffectRate, sounds));
        const std::vector<float> after = play(generator, 20000);
        CHECK(after[second] == doctest::Approx(0.1));
    }
    SUBCASE("the echo time changes: this echo starts empty")
    {
        generator.setProgram(buildProgram(effectLoop(echoOnly(0.8, 0.5, EchoTime::Eighth)), kEffectRate, sounds));
        const std::vector<float> after = play(generator, 20000);
        CHECK(largestMagnitude(after) < 1.0e-6f);
    }
    SUBCASE("the clip lies in another bar: it counts as another clip")
    {
        Loop shifted = effectLoop(echoOnly(0.8), 0.0);
        shifted.channels[0].clips = {LoopClip{QStringLiteral("L"), 0, 1}, LoopClip{QStringLiteral("M"), 4, 1, echoOnly(0.8)}};
        shifted.sanitize();
        generator.setProgram(buildProgram(shifted, kEffectRate, sounds));
        const std::vector<float> after = play(generator, 20000);
        CHECK(largestMagnitude(after) == 0.0f);
    }
    SUBCASE("the sound generator gives a replaced program back")
    {
        // der Ton-Thread laesst es nicht selbst los, sondern gibt es ab; das
        // naechste setzeProgramm raeumt es weg
        generator.setProgram(buildProgram(effectLoop(echoOnly(0.8)), kEffectRate, sounds));
        (void)play(generator, 441);
        CHECK(first.use_count() > 1);
        generator.setProgram(buildProgram(effectLoop(echoOnly(0.8)), kEffectRate, sounds));
        CHECK(first.use_count() == 1);
    }
}

TEST_CASE("Loop effects measurement: the compute time of a chain against the duration of the tone")
{
    // Drei Laeufe je Stellung, davor und danach die Taktprobe: dauert sie
    // laenger als sonst, hat der Rechner gedrosselt und die Zahl gilt nicht.
    bool ok = false;
    int seconds = qEnvironmentVariableIntValue("LUMIVIZ_EFFEKT_MESSUNG_S", &ok);
    if (!ok || seconds <= 0) seconds = 5;
    const int frames = seconds * kEffectRate;
    const std::vector<float> tone = whiteNoise(frames);
    constexpr int kBlock = 441;  // 10 ms, wie der spielende Mixer sie holt (Beleg §6)

    ClipEffects reverbOnly;
    reverbOnly.hole<ClipHall>() = {true, 0.5, 1.8, 0.4, 0.25};
    ClipEffects all = reverbOnly;
    all.hole<ClipDistortion>() = {true, 0.3, 0.5, 1.0};
    all.hole<ClipEcho>() = {true, EchoTime::DottedEighth, 0.4, 0.3, 0.35};

    const auto measure = [&](const std::string& name, const ClipEffects& effects) {
        double worst = 0.0;
        for (int run = 1; run <= 3; ++run)
        {
            ClipEffectChain chain;
            chain.setUp(effects, kEffectRate, 120.0);
            std::vector<float> values = tone;
            const double before = clockProbeMs();
            const auto start = std::chrono::steady_clock::now();
            for (int position = 0; position < frames; position += kBlock)
                chain.compute(values.data() + 2 * static_cast<std::ptrdiff_t>(position), std::min(kBlock, frames - position));
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double after = clockProbeMs();
            const double perSecond = ms / seconds;
            worst = std::max(worst, perSecond);
            MESSAGE(name << ", run " << run << ": " << ms << " ms for " << seconds << " s tone = " << perSecond
                         << " ms per second (" << perSecond / 10.0 << " % of a core); clock probe before " << before
                         << " ms, after " << after << " ms");
        }
        return worst;
    };
    const double hall = measure("nur Hall", reverbOnly);
    const double chain = measure("Verzerrer, Echo und Hall", all);
    // die einzige Pruefung: eine Kette rechnet schneller, als der Ton laeuft —
    // sonst koennte der Ton-Thread sie nicht tragen
    CHECK(hall < 1000.0);
    CHECK(chain < 1000.0);
}

TEST_CASE("Loop effects measurement: many clips with effects in the sound generator (S127; Loop odds and ends 4)")
{
    // Je Kanal ein Clip ueber den ganzen Durchlauf mit Verzerrer, Echo und Hall,
    // auf jedem Schlag ein Schlag: alle Ketten rechnen die ganze Zeit. Gemessen
    // wird der Klangerzeuger in Bloecken wie der Mixer; meldet nur Zahlen —
    // aussagekraeftig unter Release-clang (Testing-MSVC rechnet die Reihe
    // dreissig- bis vierzigmal langsamer).
    bool ok = false;
    int seconds = qEnvironmentVariableIntValue("LUMIVIZ_EFFEKT_MESSUNG_S", &ok);
    if (!ok || seconds <= 0) seconds = 5;
    const int frames = seconds * kEffectRate;
    constexpr int kBlock = 441;

    ClipEffects all;
    all.hole<ClipHall>() = {true, 0.5, 1.8, 0.4, 0.25};
    all.hole<ClipDistortion>() = {true, 0.3, 0.5, 1.0};
    all.hole<ClipEcho>() = {true, EchoTime::DottedEighth, 0.4, 0.3, 0.35};
    const auto sounds = effectSound();

    const auto loopWith = [&](int channels) {
        Loop loop;
        loop.loudness = 1.0 / channels;
        loop.beatsPerBar = 1;
        Pattern m;
        m.name = QStringLiteral("M");
        m.lanes = {{QStringLiteral("A"), QStringLiteral("a.wav"), 1.0, 0.0, false}};
        m.rows = {std::vector<double>(16, 0.0)};
        for (std::size_t s = 0; s < 16; s += 4) m.rows[0][s] = 1.0;  // jeder Schlag
        loop.pattern = {m};
        for (int k = 0; k < channels; ++k)
            loop.channels.push_back({QStringLiteral("K%1").arg(k), true, {LoopClip{QStringLiteral("M"), 0, 2, all}}});
        loop.sanitize();
        return loop;
    };

    std::vector<std::pair<int, double>> results;
    for (const int channels : {1, 8, 16, 32})
    {
        const auto program = buildProgram(loopWith(channels), kEffectRate, sounds);
        REQUIRE(program->procedure.buses.size() == static_cast<std::size_t>(channels));
        double worst = 0.0;
        for (int run = 1; run <= 3; ++run)
        {
            SoundGenerator generator;
            generator.setProgram(program);
            std::vector<float> block(2 * kBlock);
            const double before = clockProbeMs();
            const auto start = std::chrono::steady_clock::now();
            for (int position = 0; position < frames; position += kBlock) generator.render(block.data(), std::min(kBlock, frames - position));
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            const double after = clockProbeMs();
            const double perSecond = ms / seconds;
            worst = std::max(worst, perSecond);
            MESSAGE(channels << " clips with effects, run " << run << ": " << perSecond << " ms per second of audio ("
                            << perSecond / 10.0 << " % of a core); clock probe before " << before << " ms, after "
                            << after << " ms");
        }
        results.emplace_back(channels, worst);
    }
    for (const auto& [channels, ms] : results)
        MESSAGE("worst run, " << channels << " Clips: " << ms << " ms per second");
    // gemeldet, nicht gefordert: ab welcher Zahl der Ton-Thread nicht mehr mitkommt
    CHECK(results.front().second < 1000.0);
}
