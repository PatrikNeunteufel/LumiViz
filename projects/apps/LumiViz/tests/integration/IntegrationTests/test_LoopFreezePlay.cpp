/**
 ****************************************************************************************
 * @file   test_LoopFreezeSpielen.cpp
 * @brief  Loop: Freeze — eingefrorene Clips spielen ihre Wellenform
 *         (docs/audio/Spielweisen_Konzept.md §4.4, Stufe 30f; Entscheide F3 a, FV1 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Engine; die Instrumente brauchen eine `QCoreApplication`, das
 * Beispiel `effects_demo` wird aus dem Repo gelesen.
 *
 * - Die Namen: ein eingefrorener Clip nennt `frozen:<abdruck>` statt seiner Toene; ein
 *   Muster, das nur in eingefrorenen Clips liegt, nennt keine; ohne Angabe wie bisher.
 * - Der Rechenkern: eine Stimme ab dem Anfang des Clips, mit Fader und Lautstaerke des
 *   Loops, ohne Bus und ohne Expression — und ohne sich selbst abzuschneiden: der
 *   Nachklang klingt ueber die Naht unter den naechsten Durchlaeufen weiter (FV1 a).
 * - Gegen live: ein eingefrorener Clip mit Echo klingt im ersten Durchlauf wie live (auf
 *   1e-5 — die Faktoren werden in anderer Reihenfolge malgenommen).
 * - Stufe 30g-1: Marken (`setzeFrozenMarken`, `frischeFrozenMarken`, `loeseFrozenMarken`), der
 *   Zustand eines Clips und der `FreezeAuftrag` (ablegen, Abbruch) — Dateien in einem
 *   Wegwerf-Ordner (`setzeFrozenOrdnerFuerTests`).
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "loop/Editing.hpp"
#include "loop/Freeze.hpp"
#include "loop/FreezeJob.hpp"
#include "loop/SoundGenerator.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/ToneCache.hpp"
#include "loop/Waveform.hpp"

#include <QCoreApplication>
#include <QTemporaryDir>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

struct PlayApp
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QCoreApplication app{argc, argv};
};

const QString kA = QString(40, QLatin1Char('a'));
const QString kB = QString(40, QLatin1Char('b'));

/// Drums in Kanal 0 (Takt 0, zwei Takte), Keys in Kanal 1 (Takt 1 und Takt 4), dazu ein
/// Drum-Muster ohne Clip.
Loop probeLoop()
{
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 1;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    reason.rows = {std::vector<double>(16, 0.0)};
    reason.rows[0][0] = 1.0;
    Pattern keys;
    keys.name = QStringLiteral("Keys");
    keys.art = PatternKind::Instrument;
    keys.instrument = QStringLiteral("piano");
    keys.bars = 1;
    keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
    Pattern without;
    without.name = QStringLiteral("Ohne");
    without.bars = 1;
    without.lanes = {{QStringLiteral("Snare"), QStringLiteral("kit:snare"), 1.0, 0.0, false}};
    without.rows = {std::vector<double>(16, 0.0)};
    without.rows[0][4] = 1.0;
    Loop loop;
    loop.pattern = {reason, keys, without};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 2}}},
                    {QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 1, 1}, {QStringLiteral("Keys"), 4, 1}}}};
    loop.sanitize();
    return loop;
}

bool namesTones(const QStringList& names)
{
    return std::any_of(names.begin(), names.end(), [](const QString& n) { return isTone(n); });
}

}  // namespace

TEST_SUITE("Loop Freeze play")
{
    TEST_CASE("Loop Freeze 30f: the names — a frozen clip names its waveform and not its tones")
    {
        PlayApp app;
        const InstrumentLookup strings = instrumentInfo();
        const Loop loop = probeLoop();
        const QStringList without = loop.soundNames(strings);
        REQUIRE(namesTones(without));
        CHECK(loop.soundNames(strings, {}) == without);  // ohne Angabe wie bisher

        CHECK(frozenSound(kA) == QStringLiteral("frozen:") + kA);
        CHECK(fingerprintOfSound(frozenSound(kA)) == kA);
        CHECK(fingerprintOfSound(QStringLiteral("kit:kick")).isEmpty());
        CHECK_FALSE(isTone(frozenSound(kA)));

        SUBCASE("one of two clips of a pattern: the tones stay for the other one")
        {
            const QStringList names = loop.soundNames(strings, {{{1, 1}, kA}});
            CHECK(names.last() == frozenSound(kA));
            CHECK(namesTones(names));
            for (const QString& n : without) CHECK(names.contains(n));
        }
        SUBCASE("both clips: no tones any more; the pattern without a clip names its sounds as before")
        {
            const QStringList names = loop.soundNames(strings, {{{1, 1}, kA}, {{1, 4}, kB}});
            CHECK_FALSE(namesTones(names));
            CHECK(names.contains(QStringLiteral("kit:kick")));
            CHECK(names.contains(QStringLiteral("kit:snare")));
            REQUIRE(names.size() >= 2);
            CHECK(names[names.size() - 2] == frozenSound(kA));  // in der Reihenfolge der Clips
            CHECK(names.last() == frozenSound(kB));
            // gleiche Clips teilen eine Wellenform: ein Name
            const QStringList shared = loop.soundNames(strings, {{{1, 1}, kA}, {{1, 4}, kA}});
            CHECK(shared.count(frozenSound(kA)) == 1);
        }
        SUBCASE("an entry without a clip at this position does not count")
        {
            CHECK(loop.soundNames(strings, {{{1, 2}, kA}}) == without);
        }
    }

    TEST_CASE("Loop Freeze 30f FV1 a: the loop core — one voice from the clip on; fader and volume live; no cut across the seam")
    {
        // ein Takt bei 120 BPM: der Durchlauf ist 2 s lang, die Wellenform 5 s
        Pattern m;
        m.name = QStringLiteral("M");
        m.bars = 1;
        m.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
        m.rows = {std::vector<double>(16, 0.0)};
        m.rows[0][0] = 1.0;
        Loop loop;
        loop.loudness = 0.5;
        loop.pattern = {m};
        LoopClip clip(QStringLiteral("M"), 0, 1);
        ClipHall hall;
        hall.an = true;
        clip.effects.series = {hall};               // steckt in der Wellenform: kein Bus
        clip.expression = {LanePoint{0.0, 0.5}};   // ebenso: keine Expression
        loop.channels = {{QStringLiteral("A"), true, {clip}}};
        loop.channels[0].gainDb = 6.0;
        loop.sanitize();
        const Frozen frozen{{{0, 0}, kA}};

        const Procedure procedure = plane(loop, kRate, {}, frozen);
        REQUIRE(procedure.passFrames == 2 * kRate);
        CHECK(procedure.soundNames == QStringList{frozenSound(kA)});  // die Kick braucht keiner mehr
        CHECK(procedure.buses.empty());
        CHECK(procedure.expressions.empty());
        REQUIRE(procedure.voices.size() == 1);
        const Voice& voice = procedure.voices.front();
        CHECK_FALSE(voice.cuts);
        CHECK(voice.sound == 0);
        REQUIRE(voice.strikes.size() == 1);
        const auto factor = static_cast<float>(loop.channels[0].gainFactor() * loop.loudness);
        CHECK(voice.strikes.front().frame == 0);
        CHECK(voice.strikes.front().left == factor);
        CHECK(voice.strikes.front().right == factor);
        CHECK(voice.strikes.front().bus == -1);
        CHECK(voice.strikes.front().expression == -1);
        // ohne Angabe derselbe Loop wie bisher: mit Bus, Expression und schneidender Stimme
        const Procedure live = plane(loop, kRate);
        CHECK(live.buses.size() == 1);
        CHECK(live.expressions.size() == 1);
        REQUIRE_FALSE(live.voices.empty());
        CHECK(live.voices.front().cuts);

        // die Wellenform: eine Rampe, rechts halb so laut und verkehrt
        const std::int64_t length = 5 * kRate + 1234;
        Sound waveform;
        waveform.data.resize(2 * static_cast<std::size_t>(length));
        for (std::int64_t i = 0; i < length; ++i)
        {
            const auto w = static_cast<float>(static_cast<double>(i % 977) / 977.0);
            waveform.data[static_cast<std::size_t>(2 * i)] = w;
            waveform.data[static_cast<std::size_t>(2 * i + 1)] = -0.5f * w;
        }
        const Sounds sounds{std::make_shared<const Sound>(waveform)};
        const std::int64_t d = procedure.passFrames;
        constexpr int kBlock = 4096;
        // erwartet: jeder Durchlauf, dessen Wellenform hier noch klingt, ungeschnitten
        for (const std::int64_t from : {std::int64_t{0}, std::int64_t{50000}, d - 100, 3 * d + 123, 7 * d - 500})
        {
            CAPTURE(from);
            std::vector<float> out(2 * kBlock);
            compute(procedure, sounds, from, kBlock, out.data());
            double deviation = 0.0;
            int overlapped = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                const std::int64_t t = from + i;
                double left = 0.0;
                double right = 0.0;
                int soundingCount = 0;
                for (std::int64_t s = (t / d) * d; s >= 0; s -= d)
                {
                    if (t - s >= length) break;
                    left += waveform.data[static_cast<std::size_t>(2 * (t - s))] * factor;
                    right += waveform.data[static_cast<std::size_t>(2 * (t - s) + 1)] * factor;
                    ++soundingCount;
                }
                overlapped = std::max(overlapped, soundingCount);
                deviation = std::max({deviation, std::abs(out[static_cast<std::size_t>(2 * i)] - left),
                                       std::abs(out[static_cast<std::size_t>(2 * i + 1)] - right)});
            }
            CHECK(deviation < 1e-5);
            if (from >= 3 * d) CHECK(overlapped == 3);  // 5 s Wellenform ueber 2-s-Durchlaeufe: drei zugleich
        }

        // ein Kanal, der aus ist, schweigt — auch eingefroren
        Loop out = loop;
        out.channels[0].an = false;
        CHECK(plane(out, kRate, {}, frozen).voices.empty());
    }

    TEST_CASE("Loop Freeze 30f: against live — a frozen clip with echo sounds like live in the first pass")
    {
        PlayApp app;
        Loop loop;
        REQUIRE(loadLoop(looptest::repoRoot().filePath(QStringLiteral("asset/loop/effects_demo.lvloop")), loop));
        const InstrumentLookup strings = instrumentInfo();
        const ClipPlace echo{2, 4};  // Keys, Piano stabs mit Echo
        REQUIRE(findClip(loop, echo) >= 0);
        // im Kanal nur dieser Clip: sonst schnitte live ein spaeterer Clip desselben Musters seine Toene ab
        Channel& keys = loop.channels[2];
        std::erase_if(keys.clips, [&](const LoopClip& c) { return c.startBar != echo.startBar; });
        REQUIRE(keys.clips.size() == 1);
        REQUIRE(keys.clips.front().effectsActive());
        keys.gainDb = 3.0;
        REQUIRE(loop.loudness < 1.0);

        // die Wellenform des Clips
        const std::optional<Loop> version = clipVersion(loop, echo, strings);
        REQUIRE(version.has_value());
        const auto soundsVersion =
            std::make_shared<const Sounds>(looptest::soundsWithoutEngine(plane(*version, kRate, strings)));
        const std::optional<Waveform> waveform = computeClip(loop, echo, kRate, soundsVersion, strings);
        REQUIRE(waveform.has_value());

        // live und eingefroren, ab dem Anfang des Clips bis zum Ende des Durchlaufs
        const Procedure scheduleLive = plane(loop, kRate, strings);
        const std::int64_t start =
            std::llround(echo.startBar * loop.stepsPerBar() * scheduleLive.stepFrames);
        const std::int64_t frames = scheduleLive.passFrames - start;
        REQUIRE(frames > waveform->clipFrames);
        const auto play = [&](std::shared_ptr<const Program> program) {
            SoundGenerator generator;
            generator.setProgram(std::move(program));
            generator.setPosition(start);
            std::vector<float> samples(2 * static_cast<std::size_t>(frames));
            for (std::int64_t ab = 0; ab < frames; ab += kEffectFrames)
                generator.render(samples.data() + 2 * ab, static_cast<int>(std::min<std::int64_t>(kEffectFrames, frames - ab)));
            return samples;
        };
        const std::vector<float> live = play(buildProgram(
            loop, kRate, std::make_shared<const Sounds>(looptest::soundsWithoutEngine(scheduleLive)), strings));

        const Frozen frozen{{{echo.channel, echo.startBar}, kA}};
        const Procedure scheduleFrozen = plane(loop, kRate, strings, frozen);
        Sounds frozenSounds = looptest::soundsWithoutEngine(scheduleFrozen);
        const auto slot = scheduleFrozen.soundNames.indexOf(frozenSound(kA));
        REQUIRE(slot >= 0);
        CHECK(frozenSounds[static_cast<std::size_t>(slot)] == nullptr);  // den Namen kennt der Lader des Tests nicht
        frozenSounds[static_cast<std::size_t>(slot)] = std::make_shared<const Sound>(waveform->sound);
        CHECK(scheduleFrozen.buses.size() + 1 == scheduleLive.buses.size());  // sein Echo steckt in der Wellenform
        const std::vector<float> frozenSamples =
            play(buildProgram(loop, kRate, std::make_shared<const Sounds>(std::move(frozenSounds)), strings, frozen));

        double deviation = 0.0;
        double peak = 0.0;
        for (std::size_t i = 0; i < live.size(); ++i)
        {
            deviation = std::max(deviation, static_cast<double>(std::abs(live[i] - frozenSamples[i])));
            peak = std::max(peak, static_cast<double>(std::abs(live[i])));
        }
        MESSAGE("largest deviation " << deviation << " at a peak of " << peak);
        CHECK(peak > 0.01);
        CHECK(deviation < 1e-5);
    }

    TEST_CASE("Loop Freeze 30g-1: markers and job — freeze; changed; new when saving; Undo; unfreeze")
    {
        PlayApp app;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        setFrozenFolderForTests(folder.path());
        toneCache().clear();
        const InstrumentLookup strings = instrumentInfo();
        const Decoder nothing = [](const QString&, int, double) { return std::vector<float>{}; };

        // zwei Clips desselben Musters (gleiche Clips teilen eine Datei, F1 a)
        Pattern keys;
        keys.name = QStringLiteral("Keys");
        keys.art = PatternKind::Instrument;
        keys.instrument = QStringLiteral("piano");
        keys.bars = 1;
        keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
        Loop loop;
        loop.pattern = {keys};
        loop.channels = {{QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 0, 1}, {QStringLiteral("Keys"), 2, 1}}}};
        loop.sanitize();
        const ClipPlace first{0, 0};
        const ClipPlace second{0, 2};
        CHECK(frozenState(loop, first, kRate, strings) == FrozenState::Off);

        // Freeze clip: die Marke steht, die Datei fehlt noch — zu rechnen
        CHECK(setFrozenMarkers(loop, {first}, kRate, strings) == std::vector<ClipPlace>{first});
        CHECK(loop.channels[0].clips[0].frozen == QString::fromLatin1(clipFingerprint(loop, first, kRate, strings)));
        CHECK(frozenState(loop, first, kRate, strings) == FrozenState::Missing);
        CHECK(missingFrozen(loop, kRate, strings) == std::vector<ClipPlace>{first});
        {
            FreezeJob job(loop, {first}, kRate, nothing);
            job.wait();
            REQUIRE(job.finished());
            const std::optional<FreezeResult> e = job.result();
            REQUIRE(e.has_value());
            CHECK_FALSE(e->cancelled);
            CHECK(e->stored == std::vector<ClipPlace>{first});
            CHECK(e->failed.empty());
            CHECK(job.status().finished);
        }
        CHECK(frozenState(loop, first, kRate, strings) == FrozenState::Frozen);
        CHECK(frozenOf(loop, kRate, strings).size() == 1);
        // der zweite, gleiche Clip: seine Datei liegt schon vor
        CHECK(setFrozenMarkers(loop, {second}, kRate, strings).empty());
        CHECK(frozenState(loop, second, kRate, strings) == FrozenState::Frozen);
        CHECK(frozenStatus().files == 1);
        const Loop frozen = loop;

        // bearbeitet: veraendert, spielt live; beim Speichern neu (F2 a)
        loop.pattern[0].notes[1].height = 67;
        loop.sanitize();
        CHECK(frozenState(loop, first, kRate, strings) == FrozenState::Changed);
        CHECK(frozenOf(loop, kRate, strings).empty());
        CHECK(missingFrozen(loop, kRate, strings).empty());  // veraendert ist nicht „fehlt"
        const std::vector<ClipPlace> fresh = refreshFrozenMarkers(loop, kRate, strings);
        CHECK(fresh == std::vector<ClipPlace>{first, second});
        CHECK(frozenState(loop, first, kRate, strings) == FrozenState::Missing);
        {
            FreezeJob job(loop, fresh, kRate, nothing);
            job.wait();
            CHECK(job.result()->stored == fresh);  // der zweite fand die Datei des ersten
        }
        CHECK(frozenState(loop, second, kRate, strings) == FrozenState::Frozen);
        CHECK(frozenStatus().files == 2);  // ueberschrieben wird nie (F1 a)

        // Undo auf den eingefrorenen Stand: sofort frozen, die alte Datei liegt noch
        CHECK(frozenState(frozen, first, kRate, strings) == FrozenState::Frozen);

        // Unfreeze clip: die Marke geht, die Datei bleibt
        Loop detached = loop;
        removeFrozenMarkers(detached, {first, second});
        CHECK(frozenState(detached, first, kRate, strings) == FrozenState::Off);
        CHECK(frozenOf(detached, kRate, strings).empty());
        CHECK(frozenStatus().files == 2);

        // geraeumt (Clear frozen clips): unveraendert, aber die Datei fehlt — neu zu rechnen (F5 a)
        CHECK(clearFrozen() == 2);
        CHECK(missingFrozen(loop, kRate, strings) == std::vector<ClipPlace>{first, second});

        setFrozenFolderForTests({});
        toneCache().clear();
    }

    TEST_CASE("Loop Freeze 30g-1: the job can be cancelled — without a file; status during the tones")
    {
        PlayApp app;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        setFrozenFolderForTests(folder.path());
        toneCache().clear();
        // eine Drum-Spur mit einer Datei: der Dekodierer haelt, bis der Fall ihn freigibt
        std::atomic<bool> hold{true};
        std::atomic<bool> called{false};
        const Decoder holds = [&](const QString&, int, double) {
            called = true;
            while (hold.load()) std::this_thread::yield();
            return std::vector<float>(200, 0.5f);
        };
        Pattern m;
        m.name = QStringLiteral("M");
        m.bars = 1;
        m.lanes = {{QStringLiteral("A"), QStringLiteral("C:/s/haelt.wav"), 1.0, 0.0, false}};
        m.rows = {std::vector<double>(16, 0.0)};
        m.rows[0][0] = 1.0;
        Loop loop;
        loop.pattern = {m};
        loop.channels = {{QStringLiteral("A"), true, {{QStringLiteral("M"), 0, 1}}}};
        loop.sanitize();
        const ClipPlace place{0, 0};
        (void)setFrozenMarkers(loop, {place}, kRate, instrumentInfo());

        FreezeJob job(loop, {place}, kRate, holds);
        while (!called.load()) std::this_thread::yield();
        const FreezeStatus status = job.status();
        CHECK(status.clips == 1);
        CHECK(status.clip == 0);
        CHECK_FALSE(status.finished);
        CHECK(status.share < 0.5);
        job.abort();
        hold = false;
        job.wait();
        REQUIRE(job.result().has_value());
        CHECK(job.result()->cancelled);
        CHECK(job.result()->stored.empty());
        CHECK(frozenStatus().files == 0);
        CHECK(frozenState(loop, place, kRate, instrumentInfo()) == FrozenState::Missing);

        setFrozenFolderForTests({});
        toneCache().clear();
    }
}
