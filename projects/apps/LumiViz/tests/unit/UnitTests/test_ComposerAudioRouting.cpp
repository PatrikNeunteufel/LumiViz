/**
 ****************************************************************************************
 * @file   test_ComposerTonfuehrung.cpp
 * @brief  Composer, Stufe C5b: die Audio-Kanaele im Mixer — die Uhr fuehrt
 *         (docs/ui/Composer_Konzept.md §4 und §8)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Kein Fenster, kein Ton: die Fuehrung laeuft gegen eine Audio-Engine mit Mixer
 * und einen Player, beide aus Pappe. Die Engine schreibt mit, was an ihren
 * Quellen geschieht; ihre Zeit dreht der Test von Hand weiter. Geprueft wird:
 * die Uhr fuehrt und die Quellen folgen ihr, die Songs ueberlagern sich mit
 * ihren Pegeln, und der laufende Song ist der mit dem hoechsten Wert der
 * Pegelkurve.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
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

/// CH1 leer · A1: eins 10–70 s (ab 5 s im Song), zwei 80–100 s.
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

/// Uhr und Mixer laufen `ms` weiter — in Takten von 33 ms, wie die Sitzung taktet.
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
        // nie benutzt, nur weitergereicht: irgendeine Adresse genuegt als Playlist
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
            CHECK_FALSE(f.bar(probe(), 0, true).hasSong);  // ohne Engine tut ein Takt nichts
            REQUIRE(f.apply(e, p));
            CHECK(f.isLeading());
            CHECK(f.mixer() == e.mixer);
            CHECK(f.mixer() != INVALID_STREAM);
            CHECK(p.playlist() == nullptr);
            CHECK(p.isPaused());  // der Player schweigt
            CHECK(f.apply(e, p));  // noch einmal: kein zweiter Mixer, die gemerkte Playlist bleibt die echte
            CHECK(e.number(QStringLiteral("mixer")) == 1);
            const AudioStreamHandle mixer = f.mixer();
            f.releaseHold();
            CHECK_FALSE(f.isLeading());
            CHECK(p.playlist() == list);
            CHECK(e.stream(mixer).free);
            CHECK(p.isPaused());  // ohne den Wunsch bleibt er angehalten
            // mit dem Wunsch spielt er weiter — wenn er beim Uebernehmen spielte
            p.play();
            REQUIRE(f.apply(e, p));
            CHECK(p.isPaused());
            f.releaseHold(true);
            CHECK(p.isPlaying());
            p.pause();
            REQUIRE(f.apply(e, p));  // er spielte nicht: er bleibt auch mit dem Wunsch angehalten
            f.releaseHold(true);
            CHECK(p.isPaused());
            REQUIRE(f.apply(e, p));
            CHECK(p.playlist() == nullptr);
        }
        CHECK(p.playlist() == list);  // auch wenn die Fuehrung einfach verschwindet
        CHECK(e.number(QStringLiteral("free mixer")) == 4);
        CHECK(p.isPaused());  // verschwindet die Fuehrung einfach, startet sie den Player nicht

        // eine Engine ohne Mixer: die Fuehrung uebernimmt nichts, alles bleibt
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

        // vor dem ersten Song: der Mixer laeuft und spielt Stille
        CHECK_FALSE(f.bar(k, position, true).hasSong);
        CHECK(e.stream(e.mixer).isPlaying);
        CHECK_FALSE(run(f, e, k, position, 5000).hasSong);
        CHECK(f.sources() == 0);
        CHECK(e.log == QStringList{QStringLiteral("mixer")});

        // zwei Sekunden vor dem Clip: die Datei ist geoeffnet, steht am Einsatz und haelt
        CHECK_FALSE(run(f, e, k, position, 3100).hasSong);
        REQUIRE(f.sources() == 1);
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).holds);
        CHECK(e.stream(a).pos == 5000);

        // am Anfang des Clips: an die Stelle der Uhr gesetzt, und sie laeuft
        CHECK(run(f, e, k, position, 1933).hasSong);
        CHECK_FALSE(e.stream(a).holds);
        CHECK(e.stream(a).pos == 5000 + (position - 10000));
        CHECK(e.number(QStringLiteral("add")) == 1);
        CHECK(e.number(QStringLiteral("run")) == 1);
        const int isSet = e.number(QStringLiteral("seek"));

        // beide laufen gleich schnell: nichts wird nachgesetzt
        (void)run(f, e, k, position, 10000);
        CHECK(e.number(QStringLiteral("seek")) == isSet);
        CHECK(f.repositionCount() == 0);

        // die Quelle laeuft der Uhr davon: die QUELLE wird nachgesetzt, die Uhr bleibt
        e.move(a, 200);
        const std::int64_t before = position;
        (void)run(f, e, k, position, 33);
        CHECK(position == before + 33);
        CHECK(f.repositionCount() == 1);
        CHECK(e.stream(a).pos == 5000 + (position - 10000));
        // Ein stetiger Abstand gleich nach dem Setzen ist die Latenz der Ausgabe (was die Engine
        // als „zu hoeren" meldet, liegt hinter der Uhr) — er gilt als Grundabstand, kein Nachsetzen
        e.move(a, -45);
        (void)run(f, e, k, position, 66);
        CHECK(f.repositionCount() == 1);  // in der Schonfrist wird nicht geprueft
        (void)run(f, e, k, position, 2000);
        CHECK(f.repositionCount() == 1);
        CHECK(e.stream(a).pos == 5000 + (position - 10000) - 45);
        // eine kleine Abweichung davon bleibt
        e.move(a, 50);
        (void)run(f, e, k, position, 1000);
        CHECK(f.repositionCount() == 1);
        // eine grosse wird nachgesetzt — gemessen am Grundabstand, nicht an null
        e.move(a, -140);  // jetzt 90 ms hinter dem Grundabstand von -45
        (void)run(f, e, k, position, 33);
        CHECK(f.repositionCount() == 2);
        CHECK(e.stream(a).pos == 5000 + (position - 10000));

        // am Ende des Clips geht die Quelle aus dem Mixer, obwohl der Song weiterginge
        CHECK_FALSE(run(f, e, k, position, static_cast<int>(70000 - position) + 40).hasSong);
        CHECK(e.source(kOne) == INVALID_STREAM);
        CHECK(e.number(QStringLiteral("remove ") + kOne) == 1);
        CHECK(e.stream(e.mixer).isPlaying);  // der Mixer laeuft in der Luecke weiter
        (void)run(f, e, k, position, 5000);
        CHECK(f.sources() == 0);

        // der zweite Song: von vorn
        CHECK(run(f, e, k, position, static_cast<int>(80000 - position) + 40).hasSong);
        const AudioStreamHandle b = e.source(kTwo);
        REQUIRE(b != INVALID_STREAM);
        CHECK_FALSE(e.stream(b).holds);
        CHECK(e.stream(b).pos == position - 80000);
        // der Player wurde bei alledem nicht angefasst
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
        CHECK(f.positionInRunning(k, 0.5) == -1);  // noch kein laufender Song
        AudioRouting::Result r = f.bar(k, position, true);  // mitten hinein: der Song steht bei 15 s
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).pos == 15000);
        CHECK_FALSE(e.stream(a).holds);
        // der laufende Song: gemeldet mit seinen Tags (ohne Tag der Dateiname)
        CHECK(r.hasSong);
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kOne);
        CHECK(r.song.title == QStringLiteral("eins"));
        CHECK(r.song.durationMs == 300000);
        CHECK(r.songPositionMs == 15000);
        CHECK(r.songDurationMs == 300000);
        CHECK(r.songRunning);
        // ein Klick in den Balken des Player-Panels: ein Anteil der Songlaenge wird zur Stelle
        // der Komposition (Clip 10–70 s, ab 5 s im Song) — und bleibt im Clip
        CHECK(f.positionInRunning(k, 0.1) == 35000);   // 30 s im Song
        CHECK(f.positionInRunning(k, 0.0) == 10000);   // vor dem Einsatz: der Clip-Anfang
        CHECK(f.positionInRunning(k, 0.9) == 69999);   // hinter dem Clip: sein Ende
        {
            Composition without = k;  // der Clip ist nicht mehr da
            without.channels[1].clips.clear();
            CHECK(f.positionInRunning(without, 0.1) == -1);
        }
        r = run(f, e, k, position, 1000);
        CHECK_FALSE(r.songChanged);  // derselbe Song wird nicht noch einmal gemeldet
        CHECK(r.songPositionMs == 5000 + (position - 10000));

        // ein Klick ins Lineal des Composers: die Uhr springt, die Quelle wird gesetzt
        position = 30000;
        (void)f.bar(k, position, true);
        CHECK(e.stream(a).pos == 25000);
        CHECK(e.stream(e.mixer).isPlaying);
        // ... auch rueckwaerts um ein kleines Stueck (Schleife, Stop)
        (void)run(f, e, k, position, 500);
        position -= 400;
        (void)f.bar(k, position, true);
        CHECK(e.stream(a).pos == position - 10000 + 5000);
        CHECK(f.repositionCount() == 0);  // ein Sprung der Uhr ist kein Davonlaufen

        // die Uhr haelt: der Mixer haelt — und mit ihm alles, was in ihm laeuft
        r = f.bar(k, position, false);
        CHECK_FALSE(e.stream(e.mixer).isPlaying);
        CHECK(r.hasSong);
        CHECK_FALSE(r.songRunning);
        const int status = e.stream(a).pos;
        e.before(1000);
        CHECK(e.stream(a).pos == status);
        // ein Klick ins Lineal bei stehender Uhr: gesetzt, weiter gehalten
        position = 50000;
        (void)f.bar(k, position, false);
        CHECK(e.stream(a).pos == 45000);
        CHECK_FALSE(e.stream(e.mixer).isPlaying);

        // die Uhr laeuft wieder: der Mixer spielt weiter, von dort
        r = f.bar(k, position, true);
        CHECK(e.stream(e.mixer).isPlaying);
        CHECK(e.stream(a).pos == 45000);
        CHECK(r.songRunning);

        // vom Song in die Luecke gesprungen und zurueck in denselben Song
        position = 75000;
        CHECK_FALSE(f.bar(k, position, true).hasSong);
        CHECK(f.sources() == 0);
        position = 15000;
        r = f.bar(k, position, true);
        REQUIRE(e.source(kOne) != INVALID_STREAM);
        CHECK(e.stream(e.source(kOne)).pos == 10000);
        CHECK(r.hasSong);
        CHECK_FALSE(r.songChanged);  // es ist derselbe Song wie vor der Luecke
    }

    TEST_CASE("Loop S99: inside the window the songs of both positions play — a song in both gets a second source")
    {
        // Die Uhr der Schleife, wie `Uhr` sie rechnet: Laenge 60 s, Ueberlappung 10 s, Umlauf 50 s.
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

        // --- ein Song ueber die ganze Laenge, 10 s ein- und ausgeblendet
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
        std::int64_t raw = 40000;  // erste Runde, mitten im Song
        Placement l = placement(raw);
        AudioRouting::Result r = f.bar(k, l.position, true, l.loop);
        CHECK(r.songChanged);
        REQUIRE(e.sourcesOf(kOne).size() == 1);
        const AudioStreamHandle first = e.sourcesOf(kOne)[0];
        CHECK(e.stream(first).pos == 40000);

        // weit vor dem Umschlag bleibt es bei einer Quelle
        (void)runCycles(f, e, k, raw, 47000);
        CHECK(e.sourcesOf(kOne).size() == 1);
        // im Vorlauf vor dem Umschlag: die zweite ist geoeffnet, steht am Anfang und haelt
        (void)runCycles(f, e, k, raw, 49000);
        REQUIRE(e.sourcesOf(kOne).size() == 2);
        const AudioStreamHandle second = e.sourcesOf(kOne)[1];
        CHECK(second != first);
        CHECK(e.stream(second).holds);
        CHECK(e.stream(second).pos == 0);
        CHECK(e.stream(first).pos == 49000);
        const int setBefore = e.number(QStringLiteral("seek"));

        // der Umschlag: die erste spielt ihr Ende weiter — ohne gesetzt zu werden —, die zweite beginnt
        r = runCycles(f, e, k, raw, 55000);
        REQUIRE(e.sourcesOf(kOne).size() == 2);
        CHECK(e.stream(first).pos == 55000);
        CHECK_FALSE(e.stream(first).holds);
        CHECK(e.stream(second).pos == 5000);
        CHECK_FALSE(e.stream(second).holds);
        // gesetzt wurde nur die zweite, einmal, bei ihrem Einsatz
        CHECK(e.number(QStringLiteral("seek")) == setBefore + 1);
        CHECK(f.repositionCount() == 0);
        // jede mit ihrem Pegel aus der Kurve: das Ende blendet aus, der Anfang ein
        CHECK(nearest(e.stream(first).volume, 0.5));
        CHECK(nearest(e.stream(second).volume, 0.5));
        // derselbe Song laeuft weiter: kein Songwechsel am Umschlag
        CHECK(r.hasSong);
        CHECK_FALSE(r.songChanged);
        // der laufende ist die Stimme mit dem hoeheren Pegel: spaeter im Fenster der Anfang
        r = runCycles(f, e, k, raw, 58000);
        CHECK(nearest(e.stream(first).volume, 0.2));
        CHECK(nearest(e.stream(second).volume, 0.8));
        CHECK(r.songPositionMs == 8000);

        // hinter dem Fenster: das Ende ist aus dem Mixer, der Anfang laeuft ungestoert weiter
        const int setInWindow = e.number(QStringLiteral("seek"));
        r = runCycles(f, e, k, raw, 62000);
        REQUIRE(e.sourcesOf(kOne).size() == 1);
        CHECK(e.sourcesOf(kOne)[0] == second);
        CHECK(e.stream(second).pos == 12000);
        CHECK(e.number(QStringLiteral("seek")) == setInWindow);
        CHECK(e.number(QStringLiteral("remove ") + kOne) == 1);
        CHECK_FALSE(r.songChanged);

        // --- derselbe Song OHNE zweite Quelle (Songs overlap themselves aus): er spielt sein
        //     Ende aus und springt hinter dem Fenster im Song zurueck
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
        REQUIRE(e2.sourcesOf(kOne).size() == 1);  // auch im Vorlauf und im Fenster nur eine
        const AudioStreamHandle one = e2.sourcesOf(kOne)[0];
        CHECK(e2.stream(one).pos == 55000);         // sie spielt das Ende
        CHECK(nearest(e2.stream(one).volume, 0.5));
        (void)runCycles(g, e2, simple, raw, 60033);
        CHECK(e2.stream(one).pos == 10033);         // hinter dem Fenster: zurueck an die vordere Stelle
        CHECK(e2.sourcesOf(kOne).size() == 1);

        // --- zwei verschiedene Songs: eins am Anfang (0–20 s), zwei am Ende (40–60 s)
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
        REQUIRE(e3.source(kOne) != INVALID_STREAM);  // der erste Song der naechsten Runde wartet
        CHECK(e3.stream(e3.source(kOne)).holds);
        const int setTwo = e3.number(QStringLiteral("seek ") + kTwo);
        r = runCycles(h, e3, two, raw, 55000);
        CHECK(e3.stream(e3.source(kTwo)).pos == 15000);  // zwei spielt im Fenster weiter ...
        CHECK(e3.number(QStringLiteral("seek ") + kTwo) == setTwo);  // ... ohne neu gesetzt zu werden
        CHECK(e3.stream(e3.source(kOne)).pos == 5000);   // ... und eins spielt daneben
        CHECK_FALSE(e3.stream(e3.source(kOne)).holds);
        CHECK(e3.sourceCount() == 2);
        (void)runCycles(h, e3, two, raw, 61000);
        CHECK(e3.source(kTwo) == INVALID_STREAM);  // hinter dem Fenster ist zwei aus dem Mixer
        CHECK(e3.sourceCount() == 1);

        // --- die Blende der GANZEN Komposition gilt auch fuer den Ton: dieselben zwei Songs auf
        //     vollem Pegel, die Komposition blendet 10 s ein und 10 s aus
        Composition fade = two;
        fade.fadeInMs = 10000;
        fade.fadeOutMs = 10000;
        FakeMixEngine e4;
        e4.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting i;
        REQUIRE(i.apply(e4, p));
        // ohne Schleife: am Anfang herauf, in der Mitte voll, am Ende herunter
        (void)i.bar(fade, 2500, true);
        CHECK(nearest(e4.stream(e4.source(kOne)).volume, 0.25));
        (void)i.bar(fade, 15000, true);
        CHECK(nearest(e4.stream(e4.source(kOne)).volume, 1.0));
        (void)i.bar(fade, 57500, true);
        CHECK(nearest(e4.stream(e4.source(kTwo)).volume, 0.25));
        // im Fenster der Schleife ueberblenden sie: vorn 2,5 s (eins 0,25), hinten 52,5 s (zwei 0,75)
        r = i.bar(fade, 2500, true, LoopPlacement{52500, kCycle - 2500});
        CHECK(nearest(e4.stream(e4.source(kOne)).volume, 0.25));
        CHECK(nearest(e4.stream(e4.source(kTwo)).volume, 0.75));
        CHECK(r.songPositionMs == 12500);  // der laufende Song ist noch zwei (der lautere), 12,5 s im Song
        // nach der Mitte des Fensters ist es eins
        r = i.bar(fade, 7500, true, LoopPlacement{57500, kCycle - 7500});
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kOne);
    }

    TEST_CASE("A song that ends before its clip and one that cannot be opened")
    {
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 8000}};  // zwei ist kuerzer als sein Clip von 20 s
        Composition k = probe();
        REQUIRE(insertSong(k, 1, kMissing, 110000, 10000) == 2);
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        std::int64_t position = 80000;
        CHECK(f.bar(k, position, true).songRunning);
        const AudioStreamHandle b = e.source(kTwo);
        REQUIRE(b != INVALID_STREAM);

        // nach 8 s ist der Song aus: die Uhr laeuft weiter, die Quelle haelt an ihrem Ende
        AudioRouting::Result r = run(f, e, k, position, 9000);
        CHECK(position == 89000);
        CHECK(r.hasSong);
        CHECK_FALSE(r.songRunning);
        CHECK(e.stream(b).holds);
        CHECK(e.stream(b).pos == 8000);
        const int isSet = e.number(QStringLiteral("seek"));
        (void)run(f, e, k, position, 5000);
        CHECK(e.number(QStringLiteral("seek")) == isSet);  // niemand setzt sie hinter ihr Ende
        CHECK(f.repositionCount() == 0);
        // ein Sprung der Uhr zurueck in den Song: sie spielt wieder
        position = 82000;
        r = f.bar(k, position, true);
        CHECK(r.songRunning);
        CHECK(e.stream(b).pos == 2000);
        CHECK_FALSE(e.stream(b).holds);

        // eine Datei, die fehlt: ein Versuch, dann Stille bis zum Ende des Clips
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
        (void)f.bar(k, 11000, true);  // eine von zwei Sekunden Einblendung
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).volume == doctest::Approx(0.4f));
        (void)f.bar(k, 30000, true);
        CHECK(e.stream(a).volume == doctest::Approx(0.8f));
        (void)f.bar(k, 68000, true);  // zwei Sekunden vor Schluss
        CHECK(e.stream(a).volume == doctest::Approx(0.4f));
        (void)f.bar(k, 85000, true);  // der zweite Song: voller Pegel
        REQUIRE(e.source(kTwo) != INVALID_STREAM);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(1.0f));

        // Lautstaerke und Mute des Players wirken auf den ganzen Ton der Komposition
        CHECK(e.stream(e.mixer).volume == doctest::Approx(1.0f));
        p.loudness = 0.5f;
        (void)f.bar(k, 85033, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.5f));
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(1.0f));  // der Pegel der Quelle bleibt
        p.muted = true;
        (void)f.bar(k, 85066, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.0f));
        p.muted = false;
        (void)f.bar(k, 85100, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.5f));

        // spielt der Player doch (ein Doppelklick im Audio Browser), haelt ihn der naechste Takt an
        p.lengths = {{kOne, 300000}};
        REQUIRE(p.load(kOne));
        p.play();
        CHECK(f.bar(k, 85133, true).playerHalted);
        CHECK(p.isPaused());
        CHECK_FALSE(f.bar(k, 85166, true).playerHalted);

        // S101: der Audio-Master ist ein weiterer Faktor am Pegel der Quelle — der Visual-Master nicht
        k.visualCurve.baseLevel = 0.1;
        (void)f.bar(k, 85200, true);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(1.0f));
        k.audioCurve.baseLevel = 0.5;
        (void)f.bar(k, 85233, true);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(0.5f));
        k.baseLevel = 0.5;  // MASTER dazu: malgenommen
        (void)f.bar(k, 85266, true);
        CHECK(e.stream(e.source(kTwo)).volume == doctest::Approx(0.25f));
    }

    TEST_CASE("S101 Mute: the level of the Player (seam N17) applies at the mixer — the sources stay as they are")
    {
        // ein Player mit dem zweiten Faktor neben der Lautstaerke, wie der echte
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

        // der Mute senkt ab: der Mixer folgt je Takt, die Quelle nicht — das
        // Spektrum des Mixers (was die Visuals sehen) bleibt damit voll
        p.setLevel(0.2f);
        (void)f.bar(k, 30033, true);
        CHECK(e.stream(e.mixer).volume == doctest::Approx(0.2f));
        CHECK(e.stream(a).volume == doctest::Approx(source));
        // mit der Lautstaerke malgenommen; das harte Mute des Players gewinnt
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
        // wie in composer_demo_audio.lvcomp: A1 leer, A2 ein Song 0–210 s, A3 einer 193–397 s;
        // dazu eine Ueberblendung ueber die 17 s, in denen beide liegen
        Composition k = newComposition();
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 1);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 2);
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 3);
        REQUIRE(insertSong(k, 2, kOne, 0, 210000) == 0);
        REQUIRE(insertSong(k, 3, kTwo, 193000, 204000) == 0);
        k.channels[2].clips[0].setFades(0, 17000);
        k.channels[3].clips[0].setFades(17000, 0);

        // das Modell: an jeder Stelle alle Clips der eingeschalteten Audio-Kanaele, der obere zuerst
        // (Befund Patrik S96: ein leerer Kanal oben macht die anderen nicht stumm)
        REQUIRE(k.audioClipsAt(1000).size() == 1);
        CHECK(k.audioClipsAt(1000)[0]->file == kOne);
        REQUIRE(k.audioClipsAt(200000).size() == 2);
        CHECK(k.audioClipsAt(200000)[0]->file == kOne);
        CHECK(k.audioClipsAt(200000)[1]->file == kTwo);
        REQUIRE(k.audioClipsAt(250000).size() == 1);
        CHECK(k.audioClipsAt(250000)[0]->songPosition(250000 - 193000) == 57000);
        CHECK(k.audioClipsAt(397000).empty());
        // ein ausgeschalteter Kanal zaehlt nicht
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

        // in der Ueberblendung spielen BEIDE, jeder an seiner Stelle und mit seinem Pegel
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
        // der laufende Song: noch der erste, sein Pegel ist der hoehere
        CHECK(r.hasSong);
        CHECK_FALSE(r.songChanged);
        CHECK(r.songPositionMs == 200000);

        // am Kreuzungspunkt Gleichstand: der bisherige bleibt
        r = f.bar(k, 201500, true);
        CHECK(e.stream(a).volume == doctest::Approx(e.stream(b).volume));
        CHECK_FALSE(r.songChanged);
        // dahinter wechselt alles auf den zweiten
        r = f.bar(k, 203000, true);
        CHECK(r.songChanged);
        CHECK(r.song.filePath == kTwo);
        CHECK(r.songPositionMs == 10000);
        // zurueck auf den Kreuzungspunkt: wieder Gleichstand, und wieder bleibt der bisherige — jetzt der zweite
        r = f.bar(k, 201500, true);
        CHECK_FALSE(r.songChanged);
        CHECK(r.songPositionMs == 8500);
        // ohne bisherigen gilt bei Gleichstand der oberste Kanal
        {
            FakeMixEngine e2;
            e2.lengths = e.lengths;
            AudioRouting g;
            REQUIRE(g.apply(e2, p));
            r = g.bar(k, 201500, true);
            CHECK(r.songChanged);
            CHECK(r.song.filePath == kOne);
        }

        // nach dem Ende des ersten spielt der zweite allein weiter, ohne neu anzusetzen
        (void)f.bar(k, 209990, true);
        const int isSet = e.number(QStringLiteral("seek ") + kTwo);
        std::int64_t position = 209990;
        (void)run(f, e, k, position, 300);
        CHECK(f.sources() == 1);
        CHECK(e.source(kOne) == INVALID_STREAM);
        CHECK(e.number(QStringLiteral("seek ") + kTwo) == isSet);
        CHECK(e.stream(b).pos == position - 193000);

        // Next und Previous gehen ueber alle Audio-Kanaele
        CHECK(AudioRouting::songStart(k, 1000, true) == 193000);
        CHECK(AudioRouting::songStart(k, 250000, false) == 193000);
        CHECK(AudioRouting::songStart(k, 194000, false) == 0);
    }

    TEST_CASE("S126 Gain per audio clip: file; limits; volume of the source — the current song remains a matter of the curve")
    {
        // der Faktor: 20·log10 der Amplitude
        Clip c;
        CHECK(c.gainFactor() == doctest::Approx(1.0));
        c.gainDb = 20.0 * std::log10(2.0);
        CHECK(c.gainFactor() == doctest::Approx(2.0));
        c.gainDb = -20.0;
        CHECK(c.gainFactor() == doctest::Approx(0.1));

        // Datei: nur geschrieben, wenn nicht 0; fehlt es (bis S126), gilt 0 dB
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

        // Grenzen: geklemmt auf ±24 dB, Unsinn wird 0; ein Bild-Clip hat kein Gain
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

        // die Quelle bekommt Pegelkurve × Gain, auch ueber 1 (BASS verstaerkt dann)
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        k.channels[1].clips[0].setFades(2000, 0);
        k.channels[1].clips[0].gainDb = 20.0 * std::log10(2.0);
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        (void)f.bar(k, 11000, true);  // halb eingeblendet
        const AudioStreamHandle a = e.source(kOne);
        REQUIRE(a != INVALID_STREAM);
        CHECK(e.stream(a).volume == doctest::Approx(1.0f));
        (void)f.bar(k, 30000, true);
        CHECK(e.stream(a).volume == doctest::Approx(2.0f));
        k.audioCurve.baseLevel = 0.5;  // der Audio-Master kommt dazu
        (void)f.bar(k, 30033, true);
        CHECK(e.stream(a).volume == doctest::Approx(1.0f));

        // zwei Clips uebereinander: der laufende Song ist der mit der hoeheren
        // Kurve, auch wenn der andere mit seinem Gain lauter klingt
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
        // Datei: nur geschrieben, wenn aus; fehlt es, ist der Clip an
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

        // das Modell: ein ausgeschalteter Clip ist kein Ton
        CHECK(k.audioClipsAt(30000).empty());
        CHECK(k.audioClipsAt(90000).size() == 1);
        // Next / Previous gehen an ihm vorbei
        CHECK(AudioRouting::songStart(k, 0, true) == 80000);
        CHECK(AudioRouting::songStart(k, 95000, false) == 80000);

        // die Fuehrung: keine Quelle, kein laufender Song; wieder an, spielt er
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
        // waehrend er spielt ausgeschaltet: seine Quelle geht
        k.channels[1].clips[0].an = false;
        (void)f.bar(k, 30066, true);
        CHECK(f.sources() == 0);
    }

    TEST_CASE("S130 C1 c: a clip that is switched off at the position is reported — no current song and no source")
    {
        Composition k = probe();  // eins 10–70 s (ab 5 s im Song), zwei 80–100 s
        k.channels[1].clips[0].an = false;
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));

        // im ausgeschalteten Clip: gemeldet mit Titel (ohne Tags der Dateiname) und Laenge
        const AudioRouting::Result r = f.bar(k, 30000, true);
        CHECK_FALSE(r.hasSong);
        CHECK(r.hasDisabled);
        CHECK(r.disabledChanged);
        CHECK(r.out.filePath == kOne);
        CHECK(r.out.title == QStringLiteral("eins"));
        CHECK(r.disabledDurationMs == 300000);
        CHECK(r.disabledPositionMs == 25000);  // 20 s im Clip, Einsatz bei 5 s
        // er kommt nicht in den Mixer — fuer die Tags wurde er nur kurz geoeffnet
        CHECK(f.sources() == 0);
        CHECK(e.source(kOne) == INVALID_STREAM);
        // der naechste Takt: derselbe, nicht noch einmal gelesen
        const int opened = static_cast<int>(e.opened.size());
        const AudioRouting::Result advance = f.bar(k, 30033, true);
        CHECK(advance.hasDisabled);
        CHECK_FALSE(advance.disabledChanged);
        CHECK(advance.disabledPositionMs == 25033);
        CHECK(e.opened.size() == opened);
        // ein Klick in den Balken bei einem Zehntel (30 s im Song): im Clip an 10 + (30 − 5) s
        CHECK(f.positionInDisabled(k, 0.1) == 35000);
        CHECK(f.positionInRunning(k, 0.1) == -1);  // einen laufenden Song gab es nie

        // in der Luecke danach: nichts gemeldet
        const AudioRouting::Result gap = f.bar(k, 75000, true);
        CHECK_FALSE(gap.hasDisabled);
        CHECK_FALSE(gap.hasSong);
        CHECK(f.positionInDisabled(k, 0.1) == -1);
        // im gespielten Song danach: der Song, kein ausgeschalteter
        const AudioRouting::Result song = f.bar(k, 90000, true);
        CHECK(song.hasSong);
        CHECK_FALSE(song.hasDisabled);

        // liegt an derselben Stelle ein gespielter Song, gilt der — der ausgeschaltete schweigt auch hier
        REQUIRE(insertChannel(k, {}, ChannelKind::Audio) == 2);
        REQUIRE(insertSong(k, 2, kTwo, 20000, 20000) == 0);
        const AudioRouting::Result above = f.bar(k, 30000, true);
        CHECK(above.hasSong);
        CHECK_FALSE(above.hasDisabled);
    }

    TEST_CASE("S127 G4 Limiter: file; on by default; the routing switches it at the mixer on every change")
    {
        // Datei: nur geschrieben, wenn aus; fehlt es (bis S126), ist er an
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
        CHECK_FALSE(same(k, probe()));  // der Haken zaehlt fuer Undo und „ungespeichert"
        Composition old;
        REQUIRE(fromJson(alsJson(probe()), old));
        CHECK(old.limiter);

        // die Fuehrung: im ersten Takt an den Mixer, danach nur bei einem Wechsel
        FakePlayer p;
        FakeMixEngine e;
        e.lengths = {{kOne, 300000}, {kTwo, 300000}};
        AudioRouting f;
        REQUIRE(f.apply(e, p));
        CHECK(e.limiterCalls.empty());  // erst der Takt kennt die Komposition
        k.limiter = true;
        (void)f.bar(k, 30000, true);
        CHECK(e.limiterCalls == std::vector<bool>{true});
        CHECK(e.limiterAn);
        (void)f.bar(k, 30033, true);
        (void)f.bar(k, 30066, false);  // auch angehalten: der Mixer bleibt, der Limiter auch
        CHECK(e.limiterCalls.size() == 1);
        k.limiter = false;
        (void)f.bar(k, 30100, true);
        CHECK(e.limiterCalls == std::vector<bool>{true, false});
        CHECK_FALSE(e.limiterAn);
        (void)f.bar(k, 30133, true);
        CHECK(e.limiterCalls.size() == 2);

        // freigegeben und neu uebernommen: ein neuer Mixer, der Limiter kommt wieder dran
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

        // eine Engine ohne Limiter (die Vorgabe der Schnittstelle antwortet false): kein Fehler,
        // der Ton geht weiter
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
        // zurueck: mitten im Song an seinen Anfang, in den ersten Sekunden zum Song davor
        CHECK(AudioRouting::songStart(k, 90000, false) == 80000);
        CHECK(AudioRouting::songStart(k, 81000, false) == 10000);
        CHECK(AudioRouting::songStart(k, 75000, false) == 10000);  // aus der Luecke
        CHECK(AudioRouting::songStart(k, 11000, false) == 10000);  // davor gibt es keinen
        CHECK(AudioRouting::songStart(k, 5000, false) == -1);
        // ohne eingeschalteten Audio-Kanal gibt es keine Songs
        Composition muted = k;
        muted.channels[1].an = false;
        CHECK(AudioRouting::songStart(muted, 0, true) == -1);
    }
}
