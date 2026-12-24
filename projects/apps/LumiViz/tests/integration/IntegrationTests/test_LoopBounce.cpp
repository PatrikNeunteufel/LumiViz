/**
 ****************************************************************************************
 * @file   test_LoopBounce.cpp
 * @brief  Loop, Stufe 15k-2: *Bounce to wave clip* (docs/audio/Loop_Konzept.md §4p;
 *         Entscheid Patrik WV7 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * - Ohne Fenster: die Laenge (Clip plus Nachklang, hoechstens bis zum naechsten Clip), das
 *   Ersetzen an seinem Ort (eine Wiederholung, keine Effekte, keine Expression), die Herkunft,
 *   *source changed*, *Revert to source* (auch wenn das Muster fehlt), *Bounce again*.
 * - Ueber das Loop-Panel wie im Programm: das Menue am Clip, im Hintergrund gerechnet, die Datei
 *   als eigenes Sample in einem Wegwerf-Ordner, ein Undo-Schritt, die Marke *source changed*,
 *   *Bounce again* mit neuer Datei, *Revert to source*. Ohne Audio-Engine (die Toene des Klaviers
 *   werden gerechnet), Einstellungen unter `LumiVizTest` / `LoopBounce`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/widgets/OperationHelp.hpp"
#include "audio/WavFile.hpp"
#include "loop/Exchange.hpp"  // clipDatei
#include "loop/Bounce.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/Sample.hpp"
#include "loop/BarRuler.hpp"
#include "loop/ToneCache.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QContextMenuEvent>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QSettings>
#include <QTemporaryDir>

using namespace lumi::loop;

namespace
{

/// Keys (Klavier, ein Takt) zweimal ab Takt 0 mit Echo und Expression; dahinter im selben Kanal
/// ab Takt 4 ein zweiter Clip. 120 BPM, 4/4: ein Takt sind 2 s.
Loop probeLoop()
{
    Pattern keys;
    keys.name = QStringLiteral("Keys");
    keys.art = PatternKind::Instrument;
    keys.instrument = QStringLiteral("piano");
    keys.bars = 1;
    keys.notes = {Note{0, 4, 60}, Note{8, 4, 64}};
    Pattern bass = keys;
    bass.name = QStringLiteral("Bass");
    bass.notes = {Note{0, 8, 36}};
    LoopClip clip(QStringLiteral("Keys"), 0, 2);
    clip.effects.series = {ClipEcho{}};
    clip.expression = {{0.0, 0.5}, {2.0, 1.0}};
    Loop loop;
    loop.bpm = 120.0;
    loop.pattern = {keys, bass};
    loop.channels = {{QStringLiteral("Keys"), true, {clip, {QStringLiteral("Bass"), 4, 1}}}};
    loop.sanitize();
    return loop;
}

/// Eine Wellenform von `sekunden` (stumm) — fuer die Laenge reicht die Zahl der Abtastwerte.
Waveform waveOf(double seconds)
{
    Waveform w;
    w.rate = 44100;
    w.sound.data.assign(static_cast<std::size_t>(2 * std::llround(seconds * w.rate)), 0.0f);
    return w;
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopBounce"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Faengt das naechste Menue: seine Eintraege, und waehlt `waehle`, wenn es ihn gibt.
struct MenuCatcher
{
    QStringList texts;
    QString select;
    MenuCatcher()
    {
        lumi::ui::setMenuObserverForTests([this](QMenu& menu) -> QAction* {
            texts.clear();
            QAction* selected = nullptr;
            for (QAction* a : menu.actions())
            {
                if (a->isSeparator()) continue;
                texts << a->text();
                if (a->text() == select) selected = a;
            }
            return selected;
        });
    }
    ~MenuCatcher() { lumi::ui::setMenuObserverForTests({}); }
};

void right(QWidget& target, QPoint place)
{
    QContextMenuEvent event(QContextMenuEvent::Mouse, place, target.mapToGlobal(place));
    QCoreApplication::sendEvent(&target, &event);
}

const Pattern& patternOf(const Loop& loop, const QString& name)
{
    const Pattern* m = loop.findPattern(name);
    REQUIRE(m != nullptr);
    return *m;
}

}  // namespace

TEST_SUITE("LoopBounce")
{
    TEST_CASE("Loop bounce 15k-2: length; replacing; origin; source changed; Revert; Bounce again")
    {
        const Loop previous = probeLoop();
        const ClipPlace place{0, 0};
        CHECK(bouncePossible(previous, place));

        // die Laenge: zwei Takte Clip, Nachklang bis 5,2 s = 3 Takte; der naechste Clip ab Takt 4 laesst sie
        bool cutOff = true;
        CHECK(bounceBars(previous, place, waveOf(5.2), &cutOff) == 3);
        CHECK_FALSE(cutOff);
        CHECK(bounceBars(previous, place, waveOf(3.0)) == 2);  // nie kuerzer als der Clip
        CHECK(bounceBars(previous, place, waveOf(9.5), &cutOff) == 4);  // bis zum naechsten Clip
        CHECK(cutOff);

        Loop loop = previous;
        const QString name = insertBounce(loop, place, QStringLiteral("user:keys_bounce"), waveOf(9.5));
        CHECK(name == QStringLiteral("Keys bounce"));
        const Pattern& wave = patternOf(loop, name);
        CHECK(wave.art == PatternKind::Wave);
        CHECK(wave.bars == 4);
        CHECK(wave.wave.file == QStringLiteral("user:keys_bounce"));
        CHECK(wave.wave.referenceBpm == 120.0);
        CHECK_FALSE(wave.wave.followsTempo);
        CHECK(wave.wave.fadeOutMs == kBounceFadeMs);  // am naechsten Clip abgeschnitten
        // der Clip an seinem Ort: eine Wiederholung, keine Effekte, keine Expression; das Muster bleibt
        const LoopClip& clip = loop.channels[0].clips[0];
        CHECK(clip.pattern == name);
        CHECK(clip.startBar == 0);
        CHECK(clip.repeats == 1);
        CHECK(clip.effects.series.empty());
        CHECK(clip.expression.empty());
        CHECK(loop.findPattern(QStringLiteral("Keys")) != nullptr);
        // die Herkunft ist der Ursprungsclip wie in einer .lvclip
        REQUIRE(hasSource(wave));
        CHECK(wave.wave.origin.clip() == *clipFile(previous, 0, 0));
        CHECK_FALSE(sourceChanged(loop, wave));
        CHECK(BarRuler::waveMarker(wave, loop).isEmpty());
        CHECK_FALSE(bouncePossible(loop, place));  // ein Wave-Clip bounct nicht
        // ein zweiter Bounce desselben Musters bekommt einen freien Namen
        Loop two = previous;
        two.pattern.push_back(wave);
        CHECK(insertBounce(two, place, QStringLiteral("user:x"), waveOf(1.0)) == QStringLiteral("Keys bounce 2"));

        SUBCASE("source changed: the pattern changed or deleted")
        {
            Loop changed = loop;
            patternIn(changed, QStringLiteral("Keys"))->notes[1].height = 67;
            CHECK(sourceChanged(changed, patternOf(changed, name)));
            CHECK(BarRuler::waveMarker(patternOf(changed, name), changed) == QStringLiteral("source changed"));
            Loop without = loop;
            without.pattern.erase(std::remove_if(without.pattern.begin(), without.pattern.end(),
                                             [](const Pattern& m) { return m.name == QStringLiteral("Keys"); }),
                              without.pattern.end());
            CHECK(sourceChanged(without, patternOf(without, name)));
        }
        SUBCASE("Revert to source: the original clip back with the present pattern; if that is missing from the origin")
        {
            Loop back = loop;
            patternIn(back, QStringLiteral("Keys"))->notes[1].height = 67;
            REQUIRE(restoreSource(back, place));
            const LoopClip& c = back.channels[0].clips[0];
            CHECK(c.pattern == QStringLiteral("Keys"));
            CHECK(c.repeats == 2);
            CHECK(c.effects.series.size() == 1);
            CHECK(c.expression.size() == 2);
            CHECK(patternOf(back, QStringLiteral("Keys")).notes[1].height == 67);  // das jetzige
            CHECK(back.findPattern(name) != nullptr);  // das Wave-Muster bleibt
            Loop without = loop;
            without.pattern.erase(std::remove_if(without.pattern.begin(), without.pattern.end(),
                                             [](const Pattern& m) { return m.name == QStringLiteral("Keys"); }),
                              without.pattern.end());
            REQUIRE(restoreSource(without, place));
            CHECK(patternOf(without, QStringLiteral("Keys")) == patternOf(previous, QStringLiteral("Keys")));
            // laenger geworden, passt nicht mehr vor den naechsten Clip: nichts
            Loop narrow = loop;
            patternIn(narrow, QStringLiteral("Keys"))->bars = 3;
            narrow.sanitize();
            CHECK_FALSE(restoreSource(narrow, place));
            CHECK_FALSE(restoreSource(narrow, ClipPlace{0, 4}));  // ein Clip ohne Herkunft
        }
        SUBCASE("Bounce again: new file; new origin; new length")
        {
            Loop fresh = loop;
            patternIn(fresh, QStringLiteral("Keys"))->notes[1].height = 67;
            Loop source = fresh;
            REQUIRE(restoreSource(source, place));
            REQUIRE(renewBounce(fresh, name, source, place, QStringLiteral("user:keys_bounce_2"), waveOf(5.0)));
            const Pattern& w = patternOf(fresh, name);
            CHECK(w.wave.file == QStringLiteral("user:keys_bounce_2"));
            CHECK(w.bars == 3);
            CHECK(w.wave.fadeOutMs == 0.0);
            CHECK_FALSE(sourceChanged(fresh, w));
        }
    }

    TEST_CASE("Loop bounce 15k-2: through the Loop panel — menu; calculation; sample; Undo; Bounce again; Revert")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        setOwnSampleFolderForTests(folder.filePath(QStringLiteral("samples")));
        toneCache().clear();
        const QString filePath = folder.filePath(QStringLiteral("probe.lvloop"));
        // mit Hall (1,8 s) und dem Bass erst ab Takt 8: der Nachklang hat Platz
        Loop withReverb = probeLoop();
        withReverb.channels[0].clips[0].effects.series = {ClipHall{true, 0.5, 1.8, 0.4, 0.25}};
        withReverb.channels[0].clips[1].startBar = 8;
        withReverb.sanitize();
        REQUIRE(saveLoop(withReverb, filePath));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        {
            LoopPanel panel(services);  // nicht gezeigt: kein Fenster
            panel.resize(1000, 320);
            REQUIRE(panel.load(filePath));
            BarRuler& axis = *panel.barRuler();
            axis.resize(1000, 240);
            MenuCatcher capture;

            // im Menue des Clips, gleich hinter Freeze clip
            axis.select(0, 0);
            capture.select = QStringLiteral("Bounce to wave clip");
            right(axis, axis.clipRectangle(0, 0).center());
            CHECK(capture.texts.indexOf(QStringLiteral("Bounce to wave clip")) == capture.texts.indexOf(QStringLiteral("Freeze clip")) + 1);
            CHECK(panel.isBouncing());
            panel.waitForBounce();
            CHECK_FALSE(panel.isBouncing());
            CHECK(panel.bounceReport().isEmpty());
            CHECK(bus->undoDescription() == "Bounce to wave clip");
            const LoopClip& clip = panel.loop().channels[0].clips[0];
            const Pattern& wave = patternOf(panel.loop(), clip.pattern);
            REQUIRE(wave.art == PatternKind::Wave);
            CHECK(clip.pattern == QStringLiteral("Keys bounce"));
            CHECK(wave.wave.file.startsWith(QStringLiteral("user:")));
            const QString file = sampleFile(wave.wave.file);
            CHECK(QFileInfo(file).isFile());
            CHECK(QFileInfo(file).absolutePath() == QFileInfo(folder.filePath(QStringLiteral("samples"))).absoluteFilePath());
            CHECK(wave.bars >= 3);  // der Hall klingt ueber das Ende des Clips (4 s) hinaus
            CHECK(wave.bars <= 8);
            const QString firstFile = wave.wave.file;
            // meldet nur Zahlen: wie lang die Datei ist und wann der Nachklang unter −60 dB faellt (WV7 a nennt
            // −60 dB, Freeze und Export rechnen bis −96 dB, `kNachklangStilleDb`)
            if (const auto content = lumi::audio::readWav(file))
            {
                const auto n = static_cast<std::int64_t>(content->stereo.size() / 2);
                std::int64_t last = 0;
                for (std::int64_t i = 0; i < n; ++i)
                    if (std::abs(content->stereo[static_cast<std::size_t>(2 * i)]) > 0.001f) last = i;
                MESSAGE("Bounce: file " << static_cast<double>(n) / content->rate << " s, above -60 dBFS until "
                                         << static_cast<double>(last) / content->rate << " s, bars " << wave.bars
                                         << " (one bar 2 s, the clip 4 s)");
            }

            // am Wave-Clip: Bounce again und Revert to source
            capture.select.clear();
            right(axis, axis.clipRectangle(0, 0).center());
            CHECK(capture.texts.contains(QStringLiteral("Bounce again")));
            CHECK(capture.texts.contains(QStringLiteral("Revert to source")));
            CHECK_FALSE(capture.texts.contains(QStringLiteral("Bounce to wave clip")));

            // das Muster geaendert: source changed; Bounce again rechnet neu, mit neuer Datei
            Loop changed = panel.loop();
            patternIn(changed, QStringLiteral("Keys"))->notes[1].height = 67;
            panel.edit(changed, QStringLiteral("Edit notes"));
            CHECK(BarRuler::waveMarker(patternOf(panel.loop(), QStringLiteral("Keys bounce")), panel.loop()) ==
                  QStringLiteral("source changed"));
            capture.select = QStringLiteral("Bounce again");
            right(axis, axis.clipRectangle(0, 0).center());
            panel.waitForBounce();
            CHECK(bus->undoDescription() == "Bounce again");
            const Pattern& fresh = patternOf(panel.loop(), QStringLiteral("Keys bounce"));
            CHECK(fresh.wave.file != firstFile);
            CHECK(QFileInfo(sampleFile(fresh.wave.file)).isFile());
            CHECK_FALSE(sourceChanged(panel.loop(), fresh));
            // Undo: wieder die erste Datei, die noch da ist
            REQUIRE(bus->undo());
            CHECK(patternOf(panel.loop(), QStringLiteral("Keys bounce")).wave.file == firstFile);
            CHECK(QFileInfo(sampleFile(firstFile)).isFile());
            REQUIRE(bus->redo());

            // Revert to source: der Klavier-Clip zurueck, mit seinen Wiederholungen und Effekten
            capture.select = QStringLiteral("Revert to source");
            right(axis, axis.clipRectangle(0, 0).center());
            CHECK(bus->undoDescription() == "Revert to source");
            CHECK(panel.loop().channels[0].clips[0].pattern == QStringLiteral("Keys"));
            CHECK(panel.loop().channels[0].clips[0].repeats == 2);
            CHECK(panel.loop().channels[0].clips[0].effects.series.size() == 1);

            // S171: aendert sich der Clip waehrend des Rechnens, ersetzt Bounce nichts — und die
            // Berichtzeile des Panels sagt es (bis S171 stand es nur in `bounceBericht()`)
            auto* report = panel.findChild<QLabel*>(QStringLiteral("loopReport"));
            REQUIRE(report != nullptr);
            capture.select = QStringLiteral("Bounce to wave clip");
            right(axis, axis.clipRectangle(0, 0).center());
            REQUIRE(panel.isBouncing());
            Loop meanwhile = panel.loop();
            patternIn(meanwhile, QStringLiteral("Keys"))->notes[1].height = 69;
            panel.edit(meanwhile, QStringLiteral("Edit notes"));
            panel.waitForBounce();
            CHECK(panel.loop().channels[0].clips[0].pattern == QStringLiteral("Keys"));
            CHECK(panel.bounceReport().contains(QStringLiteral("The clip changed while bouncing — nothing was replaced")));
            CHECK(report->text().contains(QStringLiteral("The clip changed while bouncing — nothing was replaced")));
        }
        toneCache().clear();
        setOwnSampleFolderForTests({});
    }
}
