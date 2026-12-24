/**
 ****************************************************************************************
 * @file   test_LoopWellenform.cpp
 * @brief  Loop: ein Clip als Wellenform (docs/audio/Spielweisen_Konzept.md §4.4,
 *         Stufe 30a; Entscheide F3 a, WX3 a, WX4 a, WX5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Audio-Engine; die mitgelieferten Instrumente
 * brauchen eine `QCoreApplication`. Gerechnet an den Beispielen `effects_demo`
 * (Clips mit Echo, Hall und Drive, ein Fader +4,5 dB, Lautstaerke 0,3) und
 * `tabs_demo` (Saiten). Geprueft: ein Clip gleicht Bit fuer Bit dem, was der
 * Klangerzeuger live an derselben Stelle rechnet; Fader und Lautstaerke des
 * Loops wirken nach den Effekten und lassen sich danach wieder dazugeben
 * (WX5 a); der Nachklang klingt aus, ohne zum Anfang umzuspringen, und endet in
 * Stille; ein Loop-Clip des Composers wiederholt den Durchlauf wie die
 * Tonfuehrung; Fortschritt und Abbruch. Der letzte Fall meldet nur die
 * Rechenzeit.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/Instrument.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/StringPlan.hpp"
#include "loop/Articulation.hpp"
#include "loop/Waveform.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct WaveApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

Loop example(const char* file)
{
    Loop loop;
    REQUIRE(loadLoop(looptest::repoRoot().filePath(QStringLiteral("asset/loop/") + QLatin1String(file)), loop));
    return loop;
}

std::shared_ptr<const Sounds> soundsFor(const Loop& loop, const InstrumentLookup& strings)
{
    return std::make_shared<const Sounds>(looptest::soundsWithoutEngine(plane(loop, kRate, strings)));
}

/// `frames` Abtastwerte ab `stelle` durch den Klangerzeuger, in Bloecken wie im Mixer.
std::vector<float> live(const Loop& loop, const InstrumentLookup& strings, std::int64_t position, std::int64_t frames)
{
    SoundGenerator generator;
    generator.setProgram(buildProgram(loop, kRate, soundsFor(loop, strings), strings));
    generator.setPosition(position);
    std::vector<float> samples(2 * static_cast<std::size_t>(frames));
    for (std::int64_t ab = 0; ab < frames; ab += kEffectFrames)
        generator.render(samples.data() + 2 * ab, static_cast<int>(std::min<std::int64_t>(kEffectFrames, frames - ab)));
    return samples;
}

/// Der Loop, wie er live nur diesen Clip spielt: die anderen Kanaele aus, im Kanal nur er.
Loop onlyThisClip(const Loop& loop, ClipPlace place, bool withFaderAndLoudness)
{
    Loop alone = loop;
    for (std::size_t k = 0; k < alone.channels.size(); ++k)
        if (static_cast<int>(k) != place.channel) alone.channels[k].an = false;
    Channel& channel = alone.channels[static_cast<std::size_t>(place.channel)];
    std::erase_if(channel.clips, [&](const LoopClip& c) { return c.startBar != place.startBar; });
    if (!withFaderAndLoudness)
    {
        channel.gainDb = 0.0;
        alone.loudness = 1.0;
    }
    return alone;
}

std::int64_t startOf(const Loop& loop, ClipPlace place)
{
    return std::llround(place.startBar * loop.stepsPerBar() * plane(loop, kRate).stepFrames);
}

double largestMagnitude(const std::vector<float>& samples, std::size_t fromFrame, std::size_t toFrame)
{
    double peak = 0.0;
    for (std::size_t i = 2 * fromFrame; i < std::min(samples.size(), 2 * toFrame); ++i)
        peak = std::max(peak, static_cast<double>(std::abs(samples[i])));
    return peak;
}

}  // namespace

TEST_SUITE("Loop waveform")
{
    TEST_CASE("Loop waveform 30a: a clip alone — bit for bit as live; the tail dies away and ends in silence")
    {
        WaveApp app;
        const Loop loop = example("effects_demo.lvloop");
        const InstrumentLookup strings = instrumentInfo();
        const ClipPlace echo{2, 4};  // Keys, Piano stabs mit Echo
        REQUIRE(findClip(loop, echo) >= 0);
        REQUIRE(loop.channels[2].clips[static_cast<std::size_t>(findClip(loop, echo))].effectsActive());

        const std::optional<Loop> version = clipVersion(loop, echo, strings);
        REQUIRE(version.has_value());
        CHECK(version->loudness == 1.0);
        CHECK(version->channels.front().gainDb == 0.0);
        CHECK(version->channels.front().clips.size() == 1);
        CHECK(version->pattern.size() == 2);  // sein Muster und das leere dahinter
        // der Durchlauf reicht ueber den laengsten Nachklang hinter dem Ende des Clips hinaus
        const double msPerBar = loop.passMs() / loop.passBars();
        const LoopClip& echoClip = loop.channels[2].clips[static_cast<std::size_t>(findClip(loop, echo))];
        CHECK(version->passMs() > (echo.startBar + loop.clipBars(echoClip)) * msPerBar + kTailMaxMs);

        const std::optional<Waveform> waveform =
            computeClip(loop, echo, kRate, soundsFor(*version, strings), strings);
        REQUIRE(waveform.has_value());
        CHECK(waveform->rate == kRate);
        const LoopClip& clip = loop.channels[2].clips[static_cast<std::size_t>(findClip(loop, echo))];
        const double step = plane(loop, kRate).stepFrames;
        CHECK(waveform->clipFrames ==
              std::llround((echo.startBar + loop.clipBars(clip)) * loop.stepsPerBar() * step) -
                  startOf(loop, echo));

        // --- Bit fuer Bit, was live nur dieser Clip spielt (Fader 0 dB, Lautstaerke 1)
        const std::vector<float> comparison = live(onlyThisClip(loop, echo, false), strings, startOf(loop, echo), waveform->clipFrames);
        REQUIRE(waveform->sound.frames() >= waveform->clipFrames);
        CHECK(std::equal(comparison.begin(), comparison.end(), waveform->sound.data.begin()));
        CHECK(largestMagnitude(comparison, 0, static_cast<std::size_t>(waveform->clipFrames)) > 0.01);

        // --- der Nachklang: das Echo klingt hinter dem Ende weiter, dann ist es still
        CHECK_FALSE(waveform->tailTruncated);
        CHECK(waveform->sound.frames() > waveform->clipFrames + kRate / 10);
        CHECK(waveform->sound.frames() < waveform->clipFrames + std::int64_t{kTailMaxMs} * kRate / 1000);
        const auto clipEnd = static_cast<std::size_t>(waveform->clipFrames);
        CHECK(largestMagnitude(waveform->sound.data, clipEnd, clipEnd + kRate / 20) > 1e-3);
        // dieselbe Fassung live in einem Zug eine Sekunde weiter: bis zum Ende gleich, dahinter
        // kommt nichts mehr ueber die Grenze
        const std::int64_t advance = waveform->sound.frames() + kRate;
        const std::vector<float> through = live(*version, strings, startOf(loop, echo), advance);
        CHECK(std::equal(waveform->sound.data.begin(), waveform->sound.data.end(), through.begin()));
        CHECK(largestMagnitude(through, static_cast<std::size_t>(waveform->sound.frames()), static_cast<std::size_t>(advance)) <
              std::pow(10.0, kTailSilenceDb / 20.0));

        // --- den Clip gibt es nicht
        CHECK_FALSE(clipVersion(loop, ClipPlace{2, 5}, strings).has_value());
        CHECK_FALSE(computeClip(loop, ClipPlace{9, 0}, kRate, soundsFor(*version, strings), strings).has_value());
    }

    TEST_CASE("Loop waveform 30a WX5 a: fader and volume of the loop act after the drive — live = wave times both")
    {
        WaveApp app;
        const Loop loop = example("effects_demo.lvloop");
        const InstrumentLookup strings = instrumentInfo();
        const ClipPlace acid{1, 16};  // Bass, Acid mit Drive; der Kanal +4,5 dB, der Loop 0,3
        REQUIRE(findClip(loop, acid) >= 0);
        REQUIRE(loop.channels[1].gainDb != 0.0);
        REQUIRE(loop.loudness < 1.0);
        const std::optional<Loop> version = clipVersion(loop, acid, strings);
        REQUIRE(version.has_value());
        const std::optional<Waveform> waveform = computeClip(loop, acid, kRate, soundsFor(*version, strings), strings);
        REQUIRE(waveform.has_value());

        // live mit Fader und Lautstaerke: genau der Bus mal (Fader mal Lautstaerke)
        const std::vector<float> with = live(onlyThisClip(loop, acid, true), strings, startOf(loop, acid), waveform->clipFrames);
        const auto factor = static_cast<float>(loop.channels[1].gainFactor() * loop.loudness);
        std::size_t different = 0;
        for (std::size_t i = 0; i < with.size(); ++i)
            if (with[i] != waveform->sound.data[i] * factor) ++different;
        CHECK(different == 0);
        // und der Drive hat zu tun: die Welle ist nicht bloss das Signal, kleiner gemacht
        CHECK(largestMagnitude(waveform->sound.data, 0, static_cast<std::size_t>(waveform->clipFrames)) > 0.05);
    }

    TEST_CASE("Loop waveform FZ8 a: strings — the clip alone plays the tones that it plays in the loop")
    {
        WaveApp app;
        Loop loop = example("tabs_demo.lvloop");
        const InstrumentLookup strings = instrumentInfo();
        // Let ring an jeder Note: ein Ton klingt, bis die naechste Note auf seiner Saite
        // beginnt — ohne die gaebe es hinter dem Ende nichts (jede Note endet mit sich)
        for (Pattern& m : loop.pattern)
            for (Note& n : m.notes) n.articulations |= kLetRing;
        // der erste Clip, dessen Muster ein Instrument mit Saiten spielt
        std::optional<ClipPlace> withStrings;
        for (std::size_t k = 0; k < loop.channels.size() && !withStrings; ++k)
        {
            const std::vector<ClipTones> tones = tonesInChannel(loop, k, strings);
            for (std::size_t c = 0; c < tones.size(); ++c)
                if (!tones[c].empty())
                {
                    withStrings = ClipPlace{static_cast<int>(k), loop.channels[k].clips[c].startBar};
                    break;
                }
        }
        REQUIRE(withStrings.has_value());
        const std::optional<Loop> version = clipVersion(loop, *withStrings, strings);
        REQUIRE(version.has_value());
        const std::optional<Waveform> waveform =
            computeClip(loop, *withStrings, kRate, soundsFor(*version, strings), strings);
        REQUIRE(waveform.has_value());
        CHECK(waveform->sound.frames() >= waveform->clipFrames);
        // FZ8 a (S259, ersetzt den Durchlauf mit Platz aus 30a fuer die Saiten): jeder Ton traegt sein Ende aus dem ganzen
        // Loop (`:e<ms>`) — die letzten Toene daempft die erste Note der naechsten Runde wie live; im Clip allein ohne
        // diese Toene klaengen sie ueber die Naht (Gegenprobe ohne Auskunft beim Fassen)
        const QStringList imLoop = loop.soundNames(strings);
        const QStringList alone = version->soundNames(strings);
        int foreign = 0;
        for (const QString& name : alone)
            if (!imLoop.contains(name)) ++foreign;
        CHECK(foreign == 0);
        const std::optional<Loop> without = clipVersion(loop, *withStrings, {});
        REQUIRE(without.has_value());
        int foreignWithout = 0;
        for (const QString& name : without->soundNames(strings))
            if (!imLoop.contains(name)) ++foreignWithout;
        CHECK(foreignWithout > 0);
        MESSAGE("tabs_demo, channel " << withStrings->channel << " bar " << withStrings->startBar << ": Clip "
                                    << waveform->clipFrames << " frames, tail "
                                    << (waveform->sound.frames() - waveform->clipFrames) * 1000 / kRate << " ms; without FZ8 a "
                                    << foreignWithout << " tones with a different end");
    }

    TEST_CASE("Loop waveform 30a WX3 a: a loop clip of the Composer — offset; length; the pass repeats")
    {
        WaveApp app;
        const Loop loop = example("effects_demo.lvloop");
        const InstrumentLookup strings = instrumentInfo();
        const auto sounds = soundsFor(loop, strings);
        const std::int64_t pass = plane(loop, kRate, strings).passFrames;
        REQUIRE(pass > 0);
        const double passMs = 1000.0 * static_cast<double>(pass) / kRate;

        // anderthalb Durchlaeufe ab dem Anfang: Bit fuer Bit, was der Klangerzeuger dort spielt
        const std::optional<Waveform> front = computeExcerpt(loop, 0.0, passMs * 1.5, kRate, sounds, strings);
        REQUIRE(front.has_value());
        CHECK(front->sound.frames() == std::llround(passMs * 1.5 * kRate / 1000.0));
        CHECK(front->clipFrames == front->sound.frames());
        const std::vector<float> comparison = live(loop, strings, 0, front->sound.frames());
        CHECK(front->sound.data == comparison);

        // ein Versatz von einem Durchlauf und einer Sekunde ist derselbe wie von einer Sekunde
        const std::optional<Waveform> one = computeExcerpt(loop, 1000.0, 2000.0, kRate, sounds, strings);
        const std::optional<Waveform> round =
            computeExcerpt(loop, passMs + 1000.0, 2000.0, kRate, sounds, strings);
        REQUIRE(one.has_value());
        REQUIRE(round.has_value());
        CHECK(one->sound.data == round->sound.data);
        CHECK(one->sound.data == live(loop, strings, kRate, one->sound.frames()));

        CHECK_FALSE(computeExcerpt(loop, 0.0, 0.0, kRate, sounds, strings).has_value());
    }

    TEST_CASE("Loop waveform 30a: progress to 1; cancelling gives nothing")
    {
        WaveApp app;
        const Loop loop = example("effects_demo.lvloop");
        const InstrumentLookup strings = instrumentInfo();
        const ClipPlace echo{2, 4};
        const auto sounds = soundsFor(*clipVersion(loop, echo, strings), strings);

        std::vector<double> status;
        REQUIRE(computeClip(loop, echo, kRate, sounds, strings, [&](double s) {
                    status.push_back(s);
                    return true;
                }).has_value());
        REQUIRE(status.size() > 2);
        CHECK(std::is_sorted(status.begin(), status.end()));
        CHECK(status.back() == 1.0);

        int asked = 0;
        CHECK_FALSE(computeClip(loop, echo, kRate, sounds, strings, [&](double) { return ++asked < 3; }).has_value());
        CHECK(asked == 3);
        CHECK_FALSE(computeExcerpt(loop, 0.0, 5000.0, kRate, soundsFor(loop, strings), strings,
                                     [](double) { return false; })
                        .has_value());
    }

    TEST_CASE("Loop waveform 30a measurement: compute time of a clip and of a loop clip (reports numbers only)")
    {
        WaveApp app;
        const Loop loop = example("tabs_demo.lvloop");
        const InstrumentLookup strings = instrumentInfo();
        const auto sounds = soundsFor(loop, strings);
        const double passMs = loop.passMs();
        QElapsedTimer clock;
        clock.start();
        const std::optional<Waveform> whole = computeExcerpt(loop, 0.0, passMs, kRate, sounds, strings);
        const qint64 msWhole = clock.elapsed();
        REQUIRE(whole.has_value());
        MESSAGE("tabs_demo, one pass " << std::llround(passMs) << " ms tone in " << msWhole
                                            << " ms computed (without the tones themselves)");
    }
}
