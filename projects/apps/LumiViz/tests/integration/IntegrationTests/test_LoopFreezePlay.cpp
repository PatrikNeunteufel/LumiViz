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

struct SpielenApp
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
    Pattern grund;
    grund.name = QStringLiteral("Grund");
    grund.bars = 1;
    grund.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    grund.rows = {std::vector<double>(16, 0.0)};
    grund.rows[0][0] = 1.0;
    Pattern keys;
    keys.name = QStringLiteral("Keys");
    keys.art = PatternKind::Instrument;
    keys.instrument = QStringLiteral("piano");
    keys.bars = 1;
    keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
    Pattern ohne;
    ohne.name = QStringLiteral("Ohne");
    ohne.bars = 1;
    ohne.lanes = {{QStringLiteral("Snare"), QStringLiteral("kit:snare"), 1.0, 0.0, false}};
    ohne.rows = {std::vector<double>(16, 0.0)};
    ohne.rows[0][4] = 1.0;
    Loop loop;
    loop.pattern = {grund, keys, ohne};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Grund"), 0, 2}}},
                    {QStringLiteral("Keys"), true, {{QStringLiteral("Keys"), 1, 1}, {QStringLiteral("Keys"), 4, 1}}}};
    loop.sanitize();
    return loop;
}

bool nenntToene(const QStringList& namen)
{
    return std::any_of(namen.begin(), namen.end(), [](const QString& n) { return isTone(n); });
}

}  // namespace

TEST_SUITE("Loop Freeze Spielen")
{
    TEST_CASE("Loop Freeze 30f: die Namen — ein eingefrorener Clip nennt seine Wellenform, nicht seine Toene")
    {
        SpielenApp app;
        const InstrumentLookup saiten = instrumentInfo();
        const Loop loop = probeLoop();
        const QStringList ohne = loop.soundNames(saiten);
        REQUIRE(nenntToene(ohne));
        CHECK(loop.soundNames(saiten, {}) == ohne);  // ohne Angabe wie bisher

        CHECK(frozenSound(kA) == QStringLiteral("frozen:") + kA);
        CHECK(fingerprintOfSound(frozenSound(kA)) == kA);
        CHECK(fingerprintOfSound(QStringLiteral("kit:kick")).isEmpty());
        CHECK_FALSE(isTone(frozenSound(kA)));

        SUBCASE("einer von zwei Clips eines Musters: die Toene bleiben fuer den anderen")
        {
            const QStringList namen = loop.soundNames(saiten, {{{1, 1}, kA}});
            CHECK(namen.last() == frozenSound(kA));
            CHECK(nenntToene(namen));
            for (const QString& n : ohne) CHECK(namen.contains(n));
        }
        SUBCASE("beide Clips: keine Toene mehr; das Muster ohne Clip nennt seine Klaenge wie bisher")
        {
            const QStringList namen = loop.soundNames(saiten, {{{1, 1}, kA}, {{1, 4}, kB}});
            CHECK_FALSE(nenntToene(namen));
            CHECK(namen.contains(QStringLiteral("kit:kick")));
            CHECK(namen.contains(QStringLiteral("kit:snare")));
            REQUIRE(namen.size() >= 2);
            CHECK(namen[namen.size() - 2] == frozenSound(kA));  // in der Reihenfolge der Clips
            CHECK(namen.last() == frozenSound(kB));
            // gleiche Clips teilen eine Wellenform: ein Name
            const QStringList geteilt = loop.soundNames(saiten, {{{1, 1}, kA}, {{1, 4}, kA}});
            CHECK(geteilt.count(frozenSound(kA)) == 1);
        }
        SUBCASE("ein Eintrag ohne Clip an dieser Stelle zaehlt nicht")
        {
            CHECK(loop.soundNames(saiten, {{{1, 2}, kA}}) == ohne);
        }
    }

    TEST_CASE("Loop Freeze 30f, FV1 a: der Rechenkern — eine Stimme ab dem Clip, Fader und Lautstaerke live, ohne Schnitt ueber die Naht")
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
        const Frozen eingefroren{{{0, 0}, kA}};

        const Procedure ablauf = plane(loop, kRate, {}, eingefroren);
        REQUIRE(ablauf.passFrames == 2 * kRate);
        CHECK(ablauf.soundNames == QStringList{frozenSound(kA)});  // die Kick braucht keiner mehr
        CHECK(ablauf.buses.empty());
        CHECK(ablauf.expressions.empty());
        REQUIRE(ablauf.voices.size() == 1);
        const Voice& stimme = ablauf.voices.front();
        CHECK_FALSE(stimme.cuts);
        CHECK(stimme.sound == 0);
        REQUIRE(stimme.strikes.size() == 1);
        const auto faktor = static_cast<float>(loop.channels[0].gainFactor() * loop.loudness);
        CHECK(stimme.strikes.front().frame == 0);
        CHECK(stimme.strikes.front().left == faktor);
        CHECK(stimme.strikes.front().right == faktor);
        CHECK(stimme.strikes.front().bus == -1);
        CHECK(stimme.strikes.front().expression == -1);
        // ohne Angabe derselbe Loop wie bisher: mit Bus, Expression und schneidender Stimme
        const Procedure live = plane(loop, kRate);
        CHECK(live.buses.size() == 1);
        CHECK(live.expressions.size() == 1);
        REQUIRE_FALSE(live.voices.empty());
        CHECK(live.voices.front().cuts);

        // die Wellenform: eine Rampe, rechts halb so laut und verkehrt
        const std::int64_t laenge = 5 * kRate + 1234;
        Sound welle;
        welle.data.resize(2 * static_cast<std::size_t>(laenge));
        for (std::int64_t i = 0; i < laenge; ++i)
        {
            const auto w = static_cast<float>(static_cast<double>(i % 977) / 977.0);
            welle.data[static_cast<std::size_t>(2 * i)] = w;
            welle.data[static_cast<std::size_t>(2 * i + 1)] = -0.5f * w;
        }
        const Sounds klaenge{std::make_shared<const Sound>(welle)};
        const std::int64_t d = ablauf.passFrames;
        constexpr int kBlock = 4096;
        // erwartet: jeder Durchlauf, dessen Wellenform hier noch klingt, ungeschnitten
        for (const std::int64_t von : {std::int64_t{0}, std::int64_t{50000}, d - 100, 3 * d + 123, 7 * d - 500})
        {
            CAPTURE(von);
            std::vector<float> aus(2 * kBlock);
            compute(ablauf, klaenge, von, kBlock, aus.data());
            double abweichung = 0.0;
            int ueberlappt = 0;
            for (int i = 0; i < kBlock; ++i)
            {
                const std::int64_t t = von + i;
                double links = 0.0;
                double rechts = 0.0;
                int klingen = 0;
                for (std::int64_t s = (t / d) * d; s >= 0; s -= d)
                {
                    if (t - s >= laenge) break;
                    links += welle.data[static_cast<std::size_t>(2 * (t - s))] * faktor;
                    rechts += welle.data[static_cast<std::size_t>(2 * (t - s) + 1)] * faktor;
                    ++klingen;
                }
                ueberlappt = std::max(ueberlappt, klingen);
                abweichung = std::max({abweichung, std::abs(aus[static_cast<std::size_t>(2 * i)] - links),
                                       std::abs(aus[static_cast<std::size_t>(2 * i + 1)] - rechts)});
            }
            CHECK(abweichung < 1e-5);
            if (von >= 3 * d) CHECK(ueberlappt == 3);  // 5 s Wellenform ueber 2-s-Durchlaeufe: drei zugleich
        }

        // ein Kanal, der aus ist, schweigt — auch eingefroren
        Loop aus = loop;
        aus.channels[0].an = false;
        CHECK(plane(aus, kRate, {}, eingefroren).voices.empty());
    }

    TEST_CASE("Loop Freeze 30f: gegen live — ein eingefrorener Clip mit Echo klingt im ersten Durchlauf wie live")
    {
        SpielenApp app;
        Loop loop;
        REQUIRE(loadLoop(looptest::repoWurzel().filePath(QStringLiteral("asset/loop/effects_demo.lvloop")), loop));
        const InstrumentLookup saiten = instrumentInfo();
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
        const std::optional<Loop> fassung = clipVersion(loop, echo, saiten);
        REQUIRE(fassung.has_value());
        const auto klaengeFassung =
            std::make_shared<const Sounds>(looptest::klaengeOhneEngine(plane(*fassung, kRate, saiten)));
        const std::optional<Waveform> welle = computeClip(loop, echo, kRate, klaengeFassung, saiten);
        REQUIRE(welle.has_value());

        // live und eingefroren, ab dem Anfang des Clips bis zum Ende des Durchlaufs
        const Procedure ablaufLive = plane(loop, kRate, saiten);
        const std::int64_t anfang =
            std::llround(echo.startBar * loop.stepsPerBar() * ablaufLive.stepFrames);
        const std::int64_t frames = ablaufLive.passFrames - anfang;
        REQUIRE(frames > welle->clipFrames);
        const auto spiele = [&](std::shared_ptr<const Program> programm) {
            SoundGenerator erzeuger;
            erzeuger.setProgram(std::move(programm));
            erzeuger.setPosition(anfang);
            std::vector<float> daten(2 * static_cast<std::size_t>(frames));
            for (std::int64_t ab = 0; ab < frames; ab += kEffectFrames)
                erzeuger.render(daten.data() + 2 * ab, static_cast<int>(std::min<std::int64_t>(kEffectFrames, frames - ab)));
            return daten;
        };
        const std::vector<float> live = spiele(buildProgram(
            loop, kRate, std::make_shared<const Sounds>(looptest::klaengeOhneEngine(ablaufLive)), saiten));

        const Frozen eingefroren{{{echo.channel, echo.startBar}, kA}};
        const Procedure ablaufEis = plane(loop, kRate, saiten, eingefroren);
        Sounds eis = looptest::klaengeOhneEngine(ablaufEis);
        const auto platz = ablaufEis.soundNames.indexOf(frozenSound(kA));
        REQUIRE(platz >= 0);
        CHECK(eis[static_cast<std::size_t>(platz)] == nullptr);  // den Namen kennt der Lader des Tests nicht
        eis[static_cast<std::size_t>(platz)] = std::make_shared<const Sound>(welle->sound);
        CHECK(ablaufEis.buses.size() + 1 == ablaufLive.buses.size());  // sein Echo steckt in der Wellenform
        const std::vector<float> gefroren =
            spiele(buildProgram(loop, kRate, std::make_shared<const Sounds>(std::move(eis)), saiten, eingefroren));

        double abweichung = 0.0;
        double spitze = 0.0;
        for (std::size_t i = 0; i < live.size(); ++i)
        {
            abweichung = std::max(abweichung, static_cast<double>(std::abs(live[i] - gefroren[i])));
            spitze = std::max(spitze, static_cast<double>(std::abs(live[i])));
        }
        MESSAGE("groesste Abweichung " << abweichung << " bei einer Spitze von " << spitze);
        CHECK(spitze > 0.01);
        CHECK(abweichung < 1e-5);
    }

    TEST_CASE("Loop Freeze 30g-1: Marken und Auftrag — einfrieren, veraendert, beim Speichern neu, Undo, loesen")
    {
        SpielenApp app;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        setFrozenFolderForTests(ordner.path());
        toneCache().clear();
        const InstrumentLookup saiten = instrumentInfo();
        const Decoder nichts = [](const QString&, int, double) { return std::vector<float>{}; };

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
        const ClipPlace erster{0, 0};
        const ClipPlace zweiter{0, 2};
        CHECK(frozenState(loop, erster, kRate, saiten) == FrozenState::Off);

        // Freeze clip: die Marke steht, die Datei fehlt noch — zu rechnen
        CHECK(setFrozenMarkers(loop, {erster}, kRate, saiten) == std::vector<ClipPlace>{erster});
        CHECK(loop.channels[0].clips[0].frozen == QString::fromLatin1(clipFingerprint(loop, erster, kRate, saiten)));
        CHECK(frozenState(loop, erster, kRate, saiten) == FrozenState::Missing);
        CHECK(missingFrozen(loop, kRate, saiten) == std::vector<ClipPlace>{erster});
        {
            FreezeJob auftrag(loop, {erster}, kRate, nichts);
            auftrag.wait();
            REQUIRE(auftrag.finished());
            const std::optional<FreezeResult> e = auftrag.result();
            REQUIRE(e.has_value());
            CHECK_FALSE(e->cancelled);
            CHECK(e->stored == std::vector<ClipPlace>{erster});
            CHECK(e->failed.empty());
            CHECK(auftrag.status().finished);
        }
        CHECK(frozenState(loop, erster, kRate, saiten) == FrozenState::Frozen);
        CHECK(frozenOf(loop, kRate, saiten).size() == 1);
        // der zweite, gleiche Clip: seine Datei liegt schon vor
        CHECK(setFrozenMarkers(loop, {zweiter}, kRate, saiten).empty());
        CHECK(frozenState(loop, zweiter, kRate, saiten) == FrozenState::Frozen);
        CHECK(frozenStatus().files == 1);
        const Loop eingefroren = loop;

        // bearbeitet: veraendert, spielt live; beim Speichern neu (F2 a)
        loop.pattern[0].notes[1].height = 67;
        loop.sanitize();
        CHECK(frozenState(loop, erster, kRate, saiten) == FrozenState::Changed);
        CHECK(frozenOf(loop, kRate, saiten).empty());
        CHECK(missingFrozen(loop, kRate, saiten).empty());  // veraendert ist nicht „fehlt"
        const std::vector<ClipPlace> neu = refreshFrozenMarkers(loop, kRate, saiten);
        CHECK(neu == std::vector<ClipPlace>{erster, zweiter});
        CHECK(frozenState(loop, erster, kRate, saiten) == FrozenState::Missing);
        {
            FreezeJob auftrag(loop, neu, kRate, nichts);
            auftrag.wait();
            CHECK(auftrag.result()->stored == neu);  // der zweite fand die Datei des ersten
        }
        CHECK(frozenState(loop, zweiter, kRate, saiten) == FrozenState::Frozen);
        CHECK(frozenStatus().files == 2);  // ueberschrieben wird nie (F1 a)

        // Undo auf den eingefrorenen Stand: sofort frozen, die alte Datei liegt noch
        CHECK(frozenState(eingefroren, erster, kRate, saiten) == FrozenState::Frozen);

        // Unfreeze clip: die Marke geht, die Datei bleibt
        Loop geloest = loop;
        removeFrozenMarkers(geloest, {erster, zweiter});
        CHECK(frozenState(geloest, erster, kRate, saiten) == FrozenState::Off);
        CHECK(frozenOf(geloest, kRate, saiten).empty());
        CHECK(frozenStatus().files == 2);

        // geraeumt (Clear frozen clips): unveraendert, aber die Datei fehlt — neu zu rechnen (F5 a)
        CHECK(clearFrozen() == 2);
        CHECK(missingFrozen(loop, kRate, saiten) == std::vector<ClipPlace>{erster, zweiter});

        setFrozenFolderForTests({});
        toneCache().clear();
    }

    TEST_CASE("Loop Freeze 30g-1: der Auftrag laesst sich abbrechen — ohne Datei; Stand waehrend der Toene")
    {
        SpielenApp app;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        setFrozenFolderForTests(ordner.path());
        toneCache().clear();
        // eine Drum-Spur mit einer Datei: der Dekodierer haelt, bis der Fall ihn freigibt
        std::atomic<bool> halten{true};
        std::atomic<bool> gerufen{false};
        const Decoder haelt = [&](const QString&, int, double) {
            gerufen = true;
            while (halten.load()) std::this_thread::yield();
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
        const ClipPlace ort{0, 0};
        (void)setFrozenMarkers(loop, {ort}, kRate, instrumentInfo());

        FreezeJob auftrag(loop, {ort}, kRate, haelt);
        while (!gerufen.load()) std::this_thread::yield();
        const FreezeStatus stand = auftrag.status();
        CHECK(stand.clips == 1);
        CHECK(stand.clip == 0);
        CHECK_FALSE(stand.finished);
        CHECK(stand.share < 0.5);
        auftrag.abort();
        halten = false;
        auftrag.wait();
        REQUIRE(auftrag.result().has_value());
        CHECK(auftrag.result()->cancelled);
        CHECK(auftrag.result()->stored.empty());
        CHECK(frozenStatus().files == 0);
        CHECK(frozenState(loop, ort, kRate, instrumentInfo()) == FrozenState::Missing);

        setFrozenFolderForTests({});
        toneCache().clear();
    }
}
