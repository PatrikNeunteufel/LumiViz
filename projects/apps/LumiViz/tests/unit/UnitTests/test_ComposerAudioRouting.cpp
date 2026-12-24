/**
 ****************************************************************************************
 * @file   test_ComposerAudioRouting.cpp
 * @brief  Composer, stage C5b: the audio channels in the mixer — the clock leads
 *         (docs/ui/Composer_Konzept.md §4 and §8)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * No window, no sound: the routing runs against an audio engine with a mixer
 * and a player, both fakes. The engine logs what happens to its
 * sources; the test advances its time by hand. What is checked:
 * the clock leads and the sources follow it, the songs overlap with
 * their levels, and the running song is the one with the highest value of the
 * level curve.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeTone.hpp"
#include "composer/Editing.hpp"
#include "composer/Composition.hpp"
#include "composer/AudioRouting.hpp"

#include <QJsonArray>
#include <QMap>
#include <QStringList>

#include <algorithm>
#include <cmath>
#include <limits>

using namespace lumi::composer;
using fake::FakeEngine;
using fake::FakeMixEngine;
using fake::FakePlayer;

namespace
{

const QString kOne = QStringLiteral("C:/musik/eins.mp3");
const QString kTwo = QStringLiteral("C:/musik/zwei.mp3");
const QString kMissing = QStringLiteral("C:/musik/fehlt.mp3");

/// CH1 empty · A1: eins 10–70 s (from 5 s in the song), zwei 80–100 s.
Composition probe()
{
    Composition k = newComposition();
    (void)insertChannel(k, {}, ChannelKind::Audio);
    REQUIRE(insertSong(k, 1, kOne, 10000, 65000) == 0);
    k.channels[1].clips[0].onsetMs = 5000;
    k.channels[1].clips[0].endMs = 70000;
    REQUIRE(insertSong(k, 1, kTwo, 80000, 20000) == 1);
    return k;
}

/// Clock and mixer run on by `ms` — in ticks of 33 ms, as the session ticks.
AudioRouting::Result run(AudioRouting& f, FakeMixEngine& e, const Composition& k, std::int64_t& position,
                            int ms)
{
    AudioRouting::Result lastResult;
    for (int rest = ms; rest > 0; rest -= 33)
    {
        const int step = std::min(33, rest);
        position += step;
        e.before(step);
        lastResult = f.bar(k, position, true);
    }
    return lastResult;
}

}  // namespace

TEST_SUITE("ComposerAudioRouting")
{
    TEST_CASE("Take over: one mixer; the Player is silent; the playlist rests — releasing hooks it in again")
    {
        FakePlayer p;
        p.lengths = {{kOne, 300000}};
        // never used, only passed on: any address will do as a playlist
        int slot = 0;
        auto* list = reinterpret_cast<IPlaylist*>(&slot);
        p.setPlaylist(list);
        REQUIRE(p.load(kOne));
        p.play();
        FakeMixEngine e;
        {
            AudioRouting f;
            CHECK_FALSE(f.isLeading());
            CHECK(f.mixer() == INVALID_STREAM);
            CHECK_FALSE(f.bar(probe(), 0, true).hasSong);  // without an engine a tick does nothing
            REQUIRE(f.apply(e, p));
            CHECK(f.isLeading());
            CHECK(f.mixer() == e.mixer);
            CHECK(f.mixer() != INVALID_STREAM);
            CHECK(p.playlist() == nullptr);
            CHECK(p.isPaused());  // the player is silent
            CHECK(f.apply(e, p));  // once more: no second mixer, the remembered playlist stays the real one
            CHECK(e.number(QStringLiteral("mixer")) == 1);
            const AudioStreamHandle mixer = f.mixer();
            f.releaseHold();
            CHECK_FALSE(f.isLeading());
            CHECK(p.playlist() == list);
            CHECK(e.stream(mixer).free);
            CHECK(p.isPaused());  // without the request it stays paused
            // with the request it plays on — if it was playing at takeover
            p.play();
            REQUIRE(f.apply(e, p));
            CHECK(p.isPaused());
            f.releaseHold(true);
            CHECK(p.isPlaying());
            p.pause();
            REQUIRE(f.apply(e, p));  // it was not playing: it stays paused even with the request
            f.releaseHold(true);
            CHECK(p.isPaused());
            REQUIRE(f.apply(e, p));
            CHECK(p.playlist() == nullptr);
        }
        CHECK(p.playlist() == list);  // also when the routing simply disappears
        CHECK(e.number(QStringLiteral("free mixer")) == 4);
        CHECK(p.isPaused());  // if the routing simply disappears, it does not start the player

        // an engine without a mixer: the routing takes over nothing, everything stays
        FakeEngine without;
        AudioRouting g;
        CHECK_FALSE(g.apply(without, p));
        CHECK_FALSE(g.isLeading());
        CHECK(p.playlist() == list);
    }

    TEST_CASE("Gap; pre-roll; entry into a song; the clock leads; end of the clip")
    {
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        const Composition k = probe();
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        std::int64_t position = 0;

        // before the first song: the mixer runs and plays silence
        CHECK_FALSE(f.bar(k, position, true).hasSong);
        CHECK(e.stream(e.mixer).isPlaying);
        CHECK_FALSE(run(f, e, k, position, 5000).hasSong);
        CHECK(f.sources() == 0);
        CHECK(e.log == QStringList{QStringLiteral("mixer")});

        // two seconds before the clip: the file is open, stands at the onset and holds
        CHECK_FALSE(run(f, e, k, position, 3100).hasSong);
        REQUIRE(f.sources() == 1);
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).holds);
        CHECK(e.stream(a).pos == 5000);

        // at the start of the clip: set to the position of the clock, and it runs
        CHECK(run(f, e, k, position, 1933).hasSong);
        CHECK_FALSE(e.stream(a).holds);
        CHECK(e.stream(a).pos == 5000 + (position - 10000));
        CHECK(e.number(QStringLiteral("add")) == 1);
        CHECK(e.number(QStringLiteral("run")) == 1);
        const int isSet = e.number(QStringLiteral("seek"));

        // both run at the same speed: nothing is repositioned
        (void)run(f, e, k, position, 10000);
        CHECK(e.number(QStringLiteral("seek")) == isSet);
        CHECK(f.repositionCount() == 0);

        // the source runs away from the clock: the SOURCE is repositioned, the clock stays
        e.move(a, 200);
        const std::int64_t before = position;
        (void)run(f, e, k, position, 33);
        CHECK(position == before + 33);
        CHECK(f.repositionCount() == 1);
        CHECK(e.stream(a).pos == 5000 + (position - 10000));
        // A steady distance right after the positioning is the latency of the output (what the engine
        // reports as "heard" lies behind the clock) — it counts as the base distance, no repositioning
        e.move(a, -45);
        (void)run(f, e, k, position, 66);
        CHECK(f.repositionCount() == 1);  // nothing is checked during the grace period
        (void)run(f, e, k, position, 2000);
        CHECK(f.repositionCount() == 1);
        CHECK(e.stream(a).pos == 5000 + (position - 10000) - 45);
        // a small deviation from it stays
        e.move(a, 50);
        (void)run(f, e, k, position, 1000);
        CHECK(f.repositionCount() == 1);
        // a large one is corrected — measured against the base distance, not against zero
        e.move(a, -140);  // now 90 ms behind the base distance of -45
        (void)run(f, e, k, position, 33);
        CHECK(f.repositionCount() == 2);
        CHECK(e.stream(a).pos == 5000 + (position - 10000));

        // at the end of the clip the source leaves the mixer, although the song would go on
        CHECK_FALSE(run(f, e, k, position, static_cast<int>(70000 - position) + 40).hasSong);
        CHECK(e.source(kOne) == INVALID_STREAM);
        CHECK(e.number(QStringLiteral("remove ") + kOne) == 1);
        CHECK(e.stream(e.mixer).isPlaying);  // the mixer keeps running in the gap
        (void)run(f, e, k, position, 5000);
        CHECK(f.sources() == 0);

        // the second song: from the start
        CHECK(run(f, e, k, position, static_cast<int>(80000 - position) + 40).hasSong);
        const AudioStreamHandle b = e.source(kTwo);
        REQUIRE(b != INVALID_STREAM);
        CHECK_FALSE(e.stream(b).holds);
        CHECK(e.stream(b).pos == position - 80000);
        // the player was not touched in all of this
        CHECK(p.log.isEmpty());
    }

    TEST_CASE("If the clock jumps the sources follow — if it holds the mixer holds")
    {
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        const Composition k = probe();
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        std::int64_t position = 20000;
        CHECK(f.positionInRunning(k, 0.5) == -1);  // no running song yet
        AudioRouting::Result r = f.bar(k, position, true);  // right into the middle: the song is at 15 s
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).pos == 15000);
        CHECK_FALSE(e.stream(a).holds);
        // the running song: reported with its tags (the file name without a tag)
        CHECK(r.hasSong);
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kOne);
        CHECK(r.song.title == QStringLiteral("eins"));
        CHECK(r.song.durationMs == 300000);
        CHECK(r.songPositionMs == 15000);
        CHECK(r.songDurationMs == 300000);
        CHECK(r.songRunning);
        // a click into the bar of the player panel: a share of the song length becomes the position
        // of the composition (clip 10–70 s, from 5 s in the song) — and stays within the clip
        CHECK(f.positionInRunning(k, 0.1) == 35000);   // 30 s im Song
        CHECK(f.positionInRunning(k, 0.0) == 10000);   // before the onset: the start of the clip
        CHECK(f.positionInRunning(k, 0.9) == 69999);   // behind the clip: its end
        {
            Composition without = k;  // the clip is no longer there
            without.channels[1].clips.clear();
            CHECK(f.positionInRunning(without, 0.1) == -1);
        }
        r = run(f, e, k, position, 1000);
        CHECK_FALSE(r.songChanged);  // the same song is not reported again
        CHECK(r.songPositionMs == 5000 + (position - 10000));

        // a click into the ruler of the Composer: the clock jumps, the source is positioned
        position = 30000;
        (void)f.bar(k, position, true);
        CHECK(e.stream(a).pos == 25000);
        CHECK(e.stream(e.mixer).isPlaying);
        // ... also backward by a small amount (loop, Stop)
        (void)run(f, e, k, position, 500);
        position -= 400;
        (void)f.bar(k, position, true);
        CHECK(e.stream(a).pos == position - 10000 + 5000);
        CHECK(f.repositionCount() == 0);  // a jump of the clock is not a running away

        // the clock holds: the mixer holds — and with it everything that runs in it
        r = f.bar(k, position, false);
        CHECK_FALSE(e.stream(e.mixer).isPlaying);
        CHECK(r.hasSong);
        CHECK_FALSE(r.songRunning);
        const int status = e.stream(a).pos;
        e.before(1000);
        CHECK(e.stream(a).pos == status);
        // a click into the ruler with the clock stopped: positioned, still held
        position = 50000;
        (void)f.bar(k, position, false);
        CHECK(e.stream(a).pos == 45000);
        CHECK_FALSE(e.stream(e.mixer).isPlaying);

        // the clock runs again: the mixer plays on, from there
        r = f.bar(k, position, true);
        CHECK(e.stream(e.mixer).isPlaying);
        CHECK(e.stream(a).pos == 45000);
        CHECK(r.songRunning);

        // jumped from the song into the gap and back into the same song
        position = 75000;
        CHECK_FALSE(f.bar(k, position, true).hasSong);
        CHECK(f.sources() == 0);
        position = 15000;
        r = f.bar(k, position, true);
        REQUIRE(e.source(kOne) != INVALID_STREAM);
        CHECK(e.stream(e.source(kOne)).pos == 10000);
        CHECK(r.hasSong);
        CHECK_FALSE(r.songChanged);  // it is the same song as before the gap
    }

    TEST_CASE("Loop S99: inside the window the songs of both positions play — a song in both gets a second source")
    {
        // The clock of the loop as `Clock` computes it: length 60 s, overlap 10 s, cycle 50 s.
        constexpr std::int64_t kCycle = 50000;
        constexpr std::int64_t kWindow = 10000;
        struct Placement
        {
            std::int64_t position;
            LoopPlacement loop;
        };
        const auto placement = [&](std::int64_t raw) {
            const std::int64_t position = raw % kCycle;
            Placement l{position, {}};
            l.loop.secondMs = raw >= kCycle && position < kWindow ? position + kCycle : -1;
            l.loop.wrapInMs = kCycle - position;
            return l;
        };
        const auto runCycles = [&](AudioRouting& f, FakeMixEngine& e, const Composition& k, std::int64_t& raw,
                                   std::int64_t to) {
            AudioRouting::Result lastResult;
            while (raw < to)
            {
                const int step = static_cast<int>(std::min<std::int64_t>(33, to - raw));
                raw += step;
                e.before(step);
                const Placement l = placement(raw);
                lastResult = f.bar(k, l.position, true, l.loop);
            }
            return lastResult;
        };
        const auto nearest = [](double actual, double target) { return std::abs(actual - target) < 0.02; };

        // --- one song over the whole length, faded in and out over 10 s
        Composition k = newComposition();
        (void)insertChannel(k, {}, ChannelKind::Audio);
        REQUIRE(insertSong(k, 1, kOne, 0, 60000) == 0);
        k.channels[1].clips[0].setFades(10000, 10000);
        k.overlapMs = kWindow;
        REQUIRE(k.roundTripMs() == kCycle);
        REQUIRE(k.songsOverlap);

        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        std::int64_t raw = 40000;  // first round, in the middle of the song
        Placement l = placement(raw);
        AudioRouting::Result r = f.bar(k, l.position, true, l.loop);
        CHECK(r.songChanged);
        REQUIRE(e.sourcesOf(kOne).size() == 1);
        const AudioStreamHandle first = e.sourcesOf(kOne)[0];
        CHECK(e.stream(first).pos == 40000);

        // far before the wrap-around it stays at one source
        (void)runCycles(f, e, k, raw, 47000);
        CHECK(e.sourcesOf(kOne).size() == 1);
        // in the pre-roll before the wrap-around: the second is open, stands at the start and holds
        (void)runCycles(f, e, k, raw, 49000);
        REQUIRE(e.sourcesOf(kOne).size() == 2);
        const AudioStreamHandle second = e.sourcesOf(kOne)[1];
        CHECK(second != first);
        CHECK(e.stream(second).holds);
        CHECK(e.stream(second).pos == 0);
        CHECK(e.stream(first).pos == 49000);
        const int setBefore = e.number(QStringLiteral("seek"));

        // the wrap-around: the first keeps playing its end — without being positioned —, the second starts
        r = runCycles(f, e, k, raw, 55000);
        REQUIRE(e.sourcesOf(kOne).size() == 2);
        CHECK(e.stream(first).pos == 55000);
        CHECK_FALSE(e.stream(first).holds);
        CHECK(e.stream(second).pos == 5000);
        CHECK_FALSE(e.stream(second).holds);
        // only the second was positioned, once, at its onset
        CHECK(e.number(QStringLiteral("seek")) == setBefore + 1);
        CHECK(f.repositionCount() == 0);
        // each with its level from the curve: the end fades out, the start fades in
        CHECK(nearest(e.stream(first).volume, 0.5));
        CHECK(nearest(e.stream(second).volume, 0.5));
        // the same song keeps running: no song change at the wrap-around
        CHECK(r.hasSong);
        CHECK_FALSE(r.songChanged);
        // the running one is the voice with the higher level: later in the window the start
        r = runCycles(f, e, k, raw, 58000);
        CHECK(nearest(e.stream(first).volume, 0.2));
        CHECK(nearest(e.stream(second).volume, 0.8));
        CHECK(r.songPositionMs == 8000);

        // behind the window: the end has left the mixer, the start keeps running undisturbed
        const int setInWindow = e.number(QStringLiteral("seek"));
        r = runCycles(f, e, k, raw, 62000);
        REQUIRE(e.sourcesOf(kOne).size() == 1);
        CHECK(e.sourcesOf(kOne)[0] == second);
        CHECK(e.stream(second).pos == 12000);
        CHECK(e.number(QStringLiteral("seek")) == setInWindow);
        CHECK(e.number(QStringLiteral("remove ") + kOne) == 1);
        CHECK_FALSE(r.songChanged);

        // --- the same song WITHOUT a second source (Songs overlap themselves off): it plays its
        //     end out and jumps back within the song behind the window
        Composition simple = k;
        simple.songsOverlap = false;
        FakeMixEngine e2;
        e2.lengths = {{kOne, 300000}};
        AudioRouting g;
        REQUIRE(g.apply(e2, p));
        raw = 47000;
        l = placement(raw);
        (void)g.bar(simple, l.position, true, l.loop);
        (void)runCycles(g, e2, simple, raw, 55000);
        REQUIRE(e2.sourcesOf(kOne).size() == 1);  // only one in the pre-roll and in the window too
        const AudioStreamHandle one = e2.sourcesOf(kOne)[0];
        CHECK(e2.stream(one).pos == 55000);         // it plays the end
        CHECK(nearest(e2.stream(one).volume, 0.5));
        (void)runCycles(g, e2, simple, raw, 60033);
        CHECK(e2.stream(one).pos == 10033);         // behind the window: back to the front position
        CHECK(e2.sourcesOf(kOne).size() == 1);

        // --- two different songs: eins at the start (0–20 s), zwei at the end (40–60 s)
        Composition two = newComposition();
        (void)insertChannel(two, {}, ChannelKind::Audio);
        REQUIRE(insertSong(two, 1, kOne, 0, 20000) == 0);
        REQUIRE(insertSong(two, 1, kTwo, 40000, 20000) == 1);
        two.overlapMs = kWindow;
        FakeMixEngine e3;
        e3.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting h;
        REQUIRE(h.apply(e3, p));
        raw = 45000;
        l = placement(raw);
        r = h.bar(two, l.position, true, l.loop);
        CHECK(r.song.filePath == kTwo);
        (void)runCycles(h, e3, two, raw, 49000);
        REQUIRE(e3.source(kOne) != INVALID_STREAM);  // the first song of the next round is waiting
        CHECK(e3.stream(e3.source(kOne)).holds);
        const int setTwo = e3.number(QStringLiteral("seek ") + kTwo);
        r = runCycles(h, e3, two, raw, 55000);
        CHECK(e3.stream(e3.source(kTwo)).pos == 15000);  // zwei plays on in the window ...
        CHECK(e3.number(QStringLiteral("seek ") + kTwo) == setTwo);  // ... without being positioned anew
        CHECK(e3.stream(e3.source(kOne)).pos == 5000);   // ... and eins plays next to it
        CHECK_FALSE(e3.stream(e3.source(kOne)).holds);
        CHECK(e3.sourceCount() == 2);
        (void)runCycles(h, e3, two, raw, 61000);
        CHECK(e3.source(kTwo) == INVALID_STREAM);  // behind the window zwei has left the mixer
        CHECK(e3.sourceCount() == 1);

        // --- the fade of the WHOLE composition applies to the audio too: the same two songs at
        //     full level, the composition fades in over 10 s and out over 10 s
        Composition fade = two;
        fade.fadeInMs = 10000;
        fade.fadeOutMs = 10000;
        FakeMixEngine e4;
        e4.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting i;
        REQUIRE(i.apply(e4, p));
        // without loop: up at the start, full in the middle, down at the end
        (void)i.bar(fade, 2500, true);
        CHECK(nearest(e4.stream(e4.source(kOne)).volume, 0.25));
        (void)i.bar(fade, 15000, true);
        CHECK(nearest(e4.stream(e4.source(kOne)).volume, 1.0));
        (void)i.bar(fade, 57500, true);
        CHECK(nearest(e4.stream(e4.source(kTwo)).volume, 0.25));
        // in the window of the loop they crossfade: front 2.5 s (eins 0.25), back 52.5 s (zwei 0.75)
        r = i.bar(fade, 2500, true, LoopPlacement{52500, kCycle - 2500});
        CHECK(nearest(e4.stream(e4.source(kOne)).volume, 0.25));
        CHECK(nearest(e4.stream(e4.source(kTwo)).volume, 0.75));
        CHECK(r.songPositionMs == 12500);  // the running song is still zwei (the louder one), 12.5 s in the song
        // after the middle of the window it is eins
        r = i.bar(fade, 7500, true, LoopPlacement{57500, kCycle - 7500});
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kOne);
    }

    TEST_CASE("A song that ends before its clip and one that cannot be opened")
    {
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 8000}};  // zwei is shorter than its clip of 20 s
        Composition k = probe();
        REQUIRE(insertSong(k, 1, kMissing, 110000, 10000) == 2);
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        std::int64_t position = 80000;
        CHECK(f.bar(k, position, true).songRunning);
        const AudioStreamHandle b = e.source(kTwo);
        REQUIRE(b != INVALID_STREAM);

        // after 8 s the song is over: the clock runs on, the source holds at its end
        AudioRouting::Result r = run(f, e, k, position, 9000);
        CHECK(position == 89000);
        CHECK(r.hasSong);
        CHECK_FALSE(r.songRunning);
        CHECK(e.stream(b).holds);
        CHECK(e.stream(b).pos == 8000);
        const int isSet = e.number(QStringLiteral("seek"));
        (void)run(f, e, k, position, 5000);
        CHECK(e.number(QStringLiteral("seek")) == isSet);  // nobody positions it behind its end
        CHECK(f.repositionCount() == 0);
        // a jump of the clock back into the song: it plays again
        position = 82000;
        r = f.bar(k, position, true);
        CHECK(r.songRunning);
        CHECK(e.stream(b).pos == 2000);
        CHECK_FALSE(e.stream(b).holds);

        // a file that is missing: one attempt, then silence until the end of the clip
        position = 110000;
        CHECK_FALSE(f.bar(k, position, true).hasSong);
        CHECK_FALSE(run(f, e, k, position, 3000).hasSong);
        CHECK(e.number(QStringLiteral("add ") + kMissing) == 1);
        CHECK(f.sources() == 0);
    }

    TEST_CASE("The level of the clip is the volume of its source — that of the Player applies to the mixer")
    {
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        Composition k = probe();
        k.channels[1].clips[0].setFades(2000, 4000);
        k.channels[1].clips[0].baseLevel = 0.8;
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        (void)f.bar(k, 11000, true);  // one of two seconds of fade-in
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).volume == doctest::Approx(0.4f));
        (void)f.bar(k, 30000, true);
        CHECK(e.stream(a).volume == doctest::Approx(0.8f));
        (void)f.bar(k, 68000, true);  // two seconds before the end
        CHECK(e.stream(a).volume == doctest::Approx(0.4f));
        (void)f.bar(k, 85000, true);  // the second song: full level
        REQUIRE(e.source(kTwo) != INVALID_STREAM);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(1.0f));

        // volume and mute of the player act on the whole audio of the composition
        CHECK(e.stream(e.mixer).volume == doctest::Approx(1.0f));
        p.loudness = 0.5f;
        (void)f.bar(k, 85033, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.5f));
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(1.0f));  // the level of the source stays
        p.muted = true;
        (void)f.bar(k, 85066, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.0f));
        p.muted = false;
        (void)f.bar(k, 85100, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.5f));

        // if the player plays after all (a double click in the Audio Browser), the next tick pauses it
        p.lengths = {{kOne, 300000}};
        REQUIRE(p.load(kOne));
        p.play();
        CHECK(f.bar(k, 85133, true).playerHalted);
        CHECK(p.isPaused());
        CHECK_FALSE(f.bar(k, 85166, true).playerHalted);

        // S101: the audio master is a further factor on the level of the source — the visual master is not
        k.visualCurve.baseLevel = 0.1;
        (void)f.bar(k, 85200, true);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(1.0f));
        k.audioCurve.baseLevel = 0.5;
        (void)f.bar(k, 85233, true);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(0.5f));
        k.baseLevel = 0.5;  // MASTER in addition: multiplied
        (void)f.bar(k, 85266, true);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(0.25f));
    }

    TEST_CASE("S101 Mute: the level of the Player (seam N17) applies at the mixer — the sources stay as they are")
    {
        // a player with the second factor next to the volume, like the real one
        struct LevelPlayer : FakePlayer
        {
            float p = 1.0f;
            [[nodiscard]] float level() const override { return p; }
            void setLevel(float fresh) override { p = fresh; }
        } p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        const Composition k = probe();
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        (void)f.bar(k, 30000, true);
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        const float source = e.stream(a).volume;
        CHECK(e.stream(e.mixer).volume == doctest::Approx(1.0f));

        // the mute lowers: the mixer follows per tick, the source does not — the
        // spectrum of the mixer (what the visuals see) thereby stays full
        p.setLevel(0.2f);
        (void)f.bar(k, 30033, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.2f));
        CHECK(e.stream(a).volume == doctest::Approx(source));
        // multiplied with the volume; the hard mute of the player wins
        p.loudness = 0.5f;
        (void)f.bar(k, 30066, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.1f));
        p.muted = true;
        (void)f.bar(k, 30100, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.0f));
        p.muted = false;
        p.setLevel(1.0f);
        (void)f.bar(k, 30133, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.5f));
    }

    TEST_CASE("The audio channels overlap — the current song is the one with the highest level")
    {
        // as in composer_demo_audio.lvcomp: A1 empty, A2 a song 0–210 s, A3 one 193–397 s;
        // in addition a crossfade over the 17 s in which both lie
        Composition k = newComposition();
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 2);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 3);
        REQUIRE(insertSong(k, 2, kOne, 0, 210000) == 0);
        REQUIRE(insertSong(k, 3, kTwo, 193000, 204000) == 0);
        k.channels[2].clips[0].setFades(0, 17000);
        k.channels[3].clips[0].setFades(17000, 0);

        // the model: at every position all clips of the enabled audio channels, the upper one first
        // (finding Patrik S96: an empty channel at the top does not silence the others)
        REQUIRE(k.audioClipsAt(1000).size() == 1);
        CHECK(k.audioClipsAt(1000)[0]->file == kOne);
        REQUIRE(k.audioClipsAt(200000).size() == 2);
        CHECK(k.audioClipsAt(200000)[0]->file == kOne);
        CHECK(k.audioClipsAt(200000)[1]->file == kTwo);
        REQUIRE(k.audioClipsAt(250000).size() == 1);
        CHECK(k.audioClipsAt(250000)[0]->songPosition(250000 - 193000) == 57000);
        CHECK(k.audioClipsAt(397000).empty());
        // a disabled channel does not count
        k.channels[2].an = false;
        CHECK(k.audioClipsAt(1000).empty());
        REQUIRE(k.audioClipsAt(200000).size() == 1);
        CHECK(k.audioClipsAt(200000)[0]->file == kTwo);
        k.channels[2].an = true;

        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 210000}, {kTwo, 204000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        AudioRouting::Result r = f.bar(k, 0, true);
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kOne);
        CHECK(f.sources() == 1);

        // in the crossfade BOTH play, each at its position and with its level
        r = f.bar(k, 200000, true);
        REQUIRE(f.sources() == 2);
        const AudioStreamHandle a = e.source(kOne);
        const AudioStreamHandle b = e.source(kTwo);
        CHECK(e.stream(a).pos == 200000);
        CHECK(e.stream(b).pos == 7000);
        CHECK_FALSE(e.stream(a).holds);
        CHECK_FALSE(e.stream(b).holds);
        CHECK(e.stream(a).volume == doctest::Approx(10.0 / 17.0));
        CHECK(e.stream(b).volume == doctest::Approx(7.0 / 17.0));
        // the running song: still the first, its level is the higher one
        CHECK(r.hasSong);
        CHECK_FALSE(r.songChanged);
        CHECK(r.songPositionMs == 200000);

        // a tie at the crossing point: the previous one stays
        r = f.bar(k, 201500, true);
        CHECK(e.stream(a).volume == doctest::Approx(e.stream(b).volume));
        CHECK_FALSE(r.songChanged);
        // beyond it everything changes to the second
        r = f.bar(k, 203000, true);
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kTwo);
        CHECK(r.songPositionMs == 10000);
        // back to the crossing point: a tie again, and again the previous one stays — now the second
        r = f.bar(k, 201500, true);
        CHECK_FALSE(r.songChanged);
        CHECK(r.songPositionMs == 8500);
        // without a previous one, the topmost channel counts on a tie
        {
            FakeMixEngine e2;
            e2.lengths = e.lengths;
            AudioRouting g;
            REQUIRE(g.apply(e2, p));
            r = g.bar(k, 201500, true);
            CHECK(r.songChanged);
            CHECK(r.song.filePath == kOne);
        }

        // after the end of the first the second plays on alone, without starting anew
        (void)f.bar(k, 209990, true);
        const int isSet = e.number(QStringLiteral("seek ") + kTwo);
        std::int64_t position = 209990;
        (void)run(f, e, k, position, 300);
        CHECK(f.sources() == 1);
        CHECK(e.source(kOne) == INVALID_STREAM);
        CHECK(e.number(QStringLiteral("seek ") + kTwo) == isSet);
        CHECK(e.stream(b).pos == position - 193000);

        // Next and Previous go across all audio channels
        CHECK(AudioRouting::songStart(k, 1000, true) == 193000);
        CHECK(AudioRouting::songStart(k, 250000, false) == 193000);
        CHECK(AudioRouting::songStart(k, 194000, false) == 0);
    }

    TEST_CASE("S126 Gain per audio clip: file; limits; volume of the source — the current song remains a matter of the curve")
    {
        // the factor: 20·log10 of the amplitude
        Clip c;
        CHECK(c.gainFactor() == doctest::Approx(1.0));
        c.gainDb = 20.0 * std::log10(2.0);
        CHECK(c.gainFactor() == doctest::Approx(2.0));
        c.gainDb = -20.0;
        CHECK(c.gainFactor() == doctest::Approx(0.1));

        // file: written only if not 0; if it is missing (up to S126), 0 dB applies
        Composition k = probe();
        k.channels[1].clips[0].gainDb = 13.3;
        const QJsonObject json = alsJson(k);
        const QJsonObject clipOne =
            json.value(QStringLiteral("channels")).toArray().at(1).toObject().value(QStringLiteral("clips")).toArray().at(0).toObject();
        const QJsonObject clipTwo =
            json.value(QStringLiteral("channels")).toArray().at(1).toObject().value(QStringLiteral("clips")).toArray().at(1).toObject();
        CHECK(clipOne.value(QStringLiteral("gain")).toDouble() == doctest::Approx(13.3));
        CHECK_FALSE(clipTwo.contains(QStringLiteral("gain")));
        Composition loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded.channels[1].clips[0].gainDb == doctest::Approx(13.3));
        CHECK(loaded.channels[1].clips[1].gainDb == 0.0);
        CHECK(same(k, loaded));

        // limits: clamped to ±24 dB, nonsense becomes 0; an image clip has no gain
        {
            Composition r = probe();
            REQUIRE(insertClip(r, 0, QStringLiteral("C:/presets/eins.milk"), 0, 5000) == 0);
            r.channels[0].clips[0].gainDb = 6.0;
            r.channels[1].clips[0].gainDb = 40.0;
            r.channels[1].clips[1].gainDb = std::numeric_limits<double>::quiet_NaN();
            r.sanitize();
            CHECK(r.channels[0].clips[0].gainDb == 0.0);
            CHECK(r.channels[1].clips[0].gainDb == kGainMaxDb);
            CHECK(r.channels[1].clips[1].gainDb == 0.0);
            r.channels[1].clips[0].gainDb = -40.0;
            r.sanitize();
            CHECK(r.channels[1].clips[0].gainDb == kGainMinDb);
        }

        // the source gets level curve × gain, also above 1 (BASS then amplifies)
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        k.channels[1].clips[0].setFades(2000, 0);
        k.channels[1].clips[0].gainDb = 20.0 * std::log10(2.0);
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        (void)f.bar(k, 11000, true);  // half faded in
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).volume == doctest::Approx(1.0f));
        (void)f.bar(k, 30000, true);
        CHECK(e.stream(a).volume == doctest::Approx(2.0f));
        k.audioCurve.baseLevel = 0.5;  // the audio master is added
        (void)f.bar(k, 30033, true);
        CHECK(e.stream(a).volume == doctest::Approx(1.0f));

        // two clips on top of each other: the running song is the one with the higher
        // curve, even if the other sounds louder with its gain
        Composition u = newComposition();
        REQUIRE(insertChannel(u, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertChannel(u, {}, ChannelKind::Audio) == 2);
        REQUIRE(insertSong(u, 1, kOne, 0, 100000) == 0);
        REQUIRE(insertSong(u, 2, kTwo, 0, 100000) == 0);
        u.channels[1].clips[0].baseLevel = 0.9;
        u.channels[2].clips[0].baseLevel = 0.5;
        u.channels[2].clips[0].gainDb = 12.0;
        FakeMixEngine e2;
        e2.lengths = e.lengths;
        AudioRouting g;
        REQUIRE(g.apply(e2, p));
        const AudioRouting::Result r = g.bar(u, 5000, true);
        CHECK(e2.stream(e2.source(kTwo)).volume > e2.stream(e2.source(kOne)).volume);
        CHECK(r.song.filePath == kOne);
    }

    TEST_CASE("S126 D1 clip off: file; no audio; not the current song; not Next / Previous")
    {
        // file: written only if off; if it is missing, the clip is on
        Composition k = probe();  // eins 10–70 s, zwei 80–100 s
        k.channels[1].clips[0].an = false;
        const QJsonObject json = alsJson(k);
        const QJsonArray clips =
            json.value(QStringLiteral("channels")).toArray().at(1).toObject().value(QStringLiteral("clips")).toArray();
        CHECK(clips.at(0).toObject().value(QStringLiteral("enabled")).toBool(true) == false);
        CHECK_FALSE(clips.at(1).toObject().contains(QStringLiteral("enabled")));
        Composition loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK_FALSE(loaded.channels[1].clips[0].an);
        CHECK(loaded.channels[1].clips[1].an);
        CHECK(same(k, loaded));

        // the model: a disabled clip is not audio
        CHECK(k.audioClipsAt(30000).empty());
        CHECK(k.audioClipsAt(90000).size() == 1);
        // Next / Previous pass it by
        CHECK(AudioRouting::songStart(k, 0, true) == 80000);
        CHECK(AudioRouting::songStart(k, 95000, false) == 80000);

        // the routing: no source, no running song; switched on again, it plays
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        const AudioRouting::Result r = f.bar(k, 30000, true);
        CHECK(e.source(kOne) == INVALID_STREAM);
        CHECK(f.sources() == 0);
        CHECK_FALSE(r.hasSong);
        k.channels[1].clips[0].an = true;
        const AudioRouting::Result again = f.bar(k, 30033, true);
        CHECK(e.source(kOne) != INVALID_STREAM);
        CHECK(again.hasSong);
        CHECK(again.song.filePath == kOne);
        // disabled while it is playing: its source goes
        k.channels[1].clips[0].an = false;
        (void)f.bar(k, 30066, true);
        CHECK(f.sources() == 0);
    }

    TEST_CASE("S130 C1 c: a clip that is switched off at the position is reported — no current song and no source")
    {
        Composition k = probe();  // eins 10–70 s (from 5 s in the song), zwei 80–100 s
        k.channels[1].clips[0].an = false;
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));

        // in the disabled clip: reported with title (without tags the file name) and length
        const AudioRouting::Result r = f.bar(k, 30000, true);
        CHECK_FALSE(r.hasSong);
        CHECK(r.hasDisabled);
        CHECK(r.disabledChanged);
        CHECK(r.out.filePath == kOne);
        CHECK(r.out.title == QStringLiteral("eins"));
        CHECK(r.disabledDurationMs == 300000);
        CHECK(r.disabledPositionMs == 25000);  // 20 s in the clip, onset at 5 s
        // it does not enter the mixer — it was only opened briefly for the tags
        CHECK(f.sources() == 0);
        CHECK(e.source(kOne) == INVALID_STREAM);
        // the next tick: the same one, not read again
        const int opened = static_cast<int>(e.opened.size());
        const AudioRouting::Result advance = f.bar(k, 30033, true);
        CHECK(advance.hasDisabled);
        CHECK_FALSE(advance.disabledChanged);
        CHECK(advance.disabledPositionMs == 25033);
        CHECK(e.opened.size() == opened);
        // a click into the bar at one tenth (30 s in the song): in the clip at 10 + (30 − 5) s
        CHECK(f.positionInDisabled(k, 0.1) == 35000);
        CHECK(f.positionInRunning(k, 0.1) == -1);  // there never was a running song

        // in the gap after it: nothing reported
        const AudioRouting::Result gap = f.bar(k, 75000, true);
        CHECK_FALSE(gap.hasDisabled);
        CHECK_FALSE(gap.hasSong);
        CHECK(f.positionInDisabled(k, 0.1) == -1);
        // in the played song after it: the song, not a disabled one
        const AudioRouting::Result song = f.bar(k, 90000, true);
        CHECK(song.hasSong);
        CHECK_FALSE(song.hasDisabled);

        // if a played song lies at the same position, that one counts — the disabled one stays silent here too
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 2);
        REQUIRE(insertSong(k, 2, kTwo, 20000, 20000) == 0);
        const AudioRouting::Result above = f.bar(k, 30000, true);
        CHECK(above.hasSong);
        CHECK_FALSE(above.hasDisabled);
    }

    TEST_CASE("S127 G4 Limiter: file; on by default; the routing switches it at the mixer on every change")
    {
        // file: written only if off; if it is missing (up to S126), it is on
        Composition k = probe();
        CHECK(k.limiter);
        CHECK_FALSE(alsJson(k).contains(QStringLiteral("limiter")));
        k.limiter = false;
        const QJsonObject json = alsJson(k);
        CHECK(json.value(QStringLiteral("limiter")).toBool(true) == false);
        Composition loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK_FALSE(loaded.limiter);
        CHECK(same(k, loaded));
        CHECK_FALSE(same(k, probe()));  // the check mark counts for undo and "unsaved"
        Composition old;
        REQUIRE(fromJson(alsJson(probe()), old));
        CHECK(old.limiter);

        // the routing: to the mixer in the first tick, after that only on a change
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        CHECK(e.limiterCalls.empty());  // only the tick knows the composition
        k.limiter = true;
        (void)f.bar(k, 30000, true);
        CHECK(e.limiterCalls == std::vector<bool>{true});
        CHECK(e.limiterAn);
        (void)f.bar(k, 30033, true);
        (void)f.bar(k, 30066, false);  // paused too: the mixer stays, and so does the limiter
        CHECK(e.limiterCalls.size() == 1);
        k.limiter = false;
        (void)f.bar(k, 30100, true);
        CHECK(e.limiterCalls == std::vector<bool>{true, false});
        CHECK_FALSE(e.limiterAn);
        (void)f.bar(k, 30133, true);
        CHECK(e.limiterCalls.size() == 2);

        // released and taken over anew: a new mixer, the limiter is attached again
        k.limiter = true;
        (void)f.bar(k, 30166, true);
        CHECK(e.limiterAn);
        f.releaseHold(false);
        CHECK_FALSE(e.limiterAn);
        REQUIRE(f.apply(e, p));
        (void)f.bar(k, 30200, true);
        CHECK(e.limiterCalls == std::vector<bool>{true, false, true, true});
        CHECK(e.limiterAn);
        f.releaseHold(false);

        // an engine without a limiter (the default of the interface answers false): not an error,
        // the audio goes on
        struct WithoutLimiter : FakeMixEngine
        {
            bool setMixerLimiter(AudioStreamHandle m, bool an) override { return IAudioEngine::setMixerLimiter(m, an); }
        } without;
        without.lengths = e.lengths;
        AudioRouting g;
        REQUIRE(g.apply(without, p));
        const AudioRouting::Result r = g.bar(k, 30000, true);
        CHECK(r.hasSong);
        CHECK(without.source(kOne) != INVALID_STREAM);
    }

    TEST_CASE("Next and Previous: the starts of the songs")
    {
        const Composition k = probe();  // eins 10–70 s, zwei 80–100 s
        CHECK(AudioRouting::songStart(k, 0, true) == 10000);
        CHECK(AudioRouting::songStart(k, 10000, true) == 80000);
        CHECK(AudioRouting::songStart(k, 75000, true) == 80000);
        CHECK(AudioRouting::songStart(k, 85000, true) == -1);
        // back: in the middle of the song to its start, in the first seconds to the song before
        CHECK(AudioRouting::songStart(k, 90000, false) == 80000);
        CHECK(AudioRouting::songStart(k, 81000, false) == 10000);
        CHECK(AudioRouting::songStart(k, 75000, false) == 10000);  // from the gap
        CHECK(AudioRouting::songStart(k, 11000, false) == 10000);  // there is none before it
        CHECK(AudioRouting::songStart(k, 5000, false) == -1);
        // without an enabled audio channel there are no songs
        Composition muted = k;
        muted.channels[1].an = false;
        CHECK(AudioRouting::songStart(muted, 0, true) == -1);
    }
}
