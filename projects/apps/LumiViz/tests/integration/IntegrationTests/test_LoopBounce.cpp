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
Waveform welleVon(double sekunden)
{
    Waveform w;
    w.rate = 44100;
    w.sound.data.assign(static_cast<std::size_t>(2 * std::llround(sekunden * w.rate)), 0.0f);
    return w;
}

struct EigeneEinstellungen
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    EigeneEinstellungen()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopBounce"));
        QSettings().clear();
    }
    ~EigeneEinstellungen()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// Faengt das naechste Menue: seine Eintraege, und waehlt `waehle`, wenn es ihn gibt.
struct MenueFang
{
    QStringList texte;
    QString waehle;
    MenueFang()
    {
        lumi::ui::setzeMenueBeobachterFuerTests([this](QMenu& menue) -> QAction* {
            texte.clear();
            QAction* gewaehlt = nullptr;
            for (QAction* a : menue.actions())
            {
                if (a->isSeparator()) continue;
                texte << a->text();
                if (a->text() == waehle) gewaehlt = a;
            }
            return gewaehlt;
        });
    }
    ~MenueFang() { lumi::ui::setzeMenueBeobachterFuerTests({}); }
};

void rechts(QWidget& ziel, QPoint ort)
{
    QContextMenuEvent ereignis(QContextMenuEvent::Mouse, ort, ziel.mapToGlobal(ort));
    QCoreApplication::sendEvent(&ziel, &ereignis);
}

const Pattern& musterVon(const Loop& loop, const QString& name)
{
    const Pattern* m = loop.findPattern(name);
    REQUIRE(m != nullptr);
    return *m;
}

}  // namespace

TEST_SUITE("LoopBounce")
{
    TEST_CASE("Loop Bounce 15k-2: Laenge, Ersetzen, Herkunft, source changed, Revert, Bounce again")
    {
        const Loop vorher = probeLoop();
        const ClipPlace ort{0, 0};
        CHECK(bouncePossible(vorher, ort));

        // die Laenge: zwei Takte Clip, Nachklang bis 5,2 s = 3 Takte; der naechste Clip ab Takt 4 laesst sie
        bool abgeschnitten = true;
        CHECK(bounceBars(vorher, ort, welleVon(5.2), &abgeschnitten) == 3);
        CHECK_FALSE(abgeschnitten);
        CHECK(bounceBars(vorher, ort, welleVon(3.0)) == 2);  // nie kuerzer als der Clip
        CHECK(bounceBars(vorher, ort, welleVon(9.5), &abgeschnitten) == 4);  // bis zum naechsten Clip
        CHECK(abgeschnitten);

        Loop loop = vorher;
        const QString name = insertBounce(loop, ort, QStringLiteral("user:keys_bounce"), welleVon(9.5));
        CHECK(name == QStringLiteral("Keys bounce"));
        const Pattern& wave = musterVon(loop, name);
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
        CHECK(wave.wave.origin.clip() == *clipFile(vorher, 0, 0));
        CHECK_FALSE(sourceChanged(loop, wave));
        CHECK(BarRuler::waveMarker(wave, loop).isEmpty());
        CHECK_FALSE(bouncePossible(loop, ort));  // ein Wave-Clip bounct nicht
        // ein zweiter Bounce desselben Musters bekommt einen freien Namen
        Loop zwei = vorher;
        zwei.pattern.push_back(wave);
        CHECK(insertBounce(zwei, ort, QStringLiteral("user:x"), welleVon(1.0)) == QStringLiteral("Keys bounce 2"));

        SUBCASE("source changed: das Muster geaendert oder geloescht")
        {
            Loop geaendert = loop;
            patternIn(geaendert, QStringLiteral("Keys"))->notes[1].height = 67;
            CHECK(sourceChanged(geaendert, musterVon(geaendert, name)));
            CHECK(BarRuler::waveMarker(musterVon(geaendert, name), geaendert) == QStringLiteral("source changed"));
            Loop ohne = loop;
            ohne.pattern.erase(std::remove_if(ohne.pattern.begin(), ohne.pattern.end(),
                                             [](const Pattern& m) { return m.name == QStringLiteral("Keys"); }),
                              ohne.pattern.end());
            CHECK(sourceChanged(ohne, musterVon(ohne, name)));
        }
        SUBCASE("Revert to source: der Ursprungsclip zurueck, mit dem jetzigen Muster; fehlt es, aus der Herkunft")
        {
            Loop zurueck = loop;
            patternIn(zurueck, QStringLiteral("Keys"))->notes[1].height = 67;
            REQUIRE(restoreSource(zurueck, ort));
            const LoopClip& c = zurueck.channels[0].clips[0];
            CHECK(c.pattern == QStringLiteral("Keys"));
            CHECK(c.repeats == 2);
            CHECK(c.effects.series.size() == 1);
            CHECK(c.expression.size() == 2);
            CHECK(musterVon(zurueck, QStringLiteral("Keys")).notes[1].height == 67);  // das jetzige
            CHECK(zurueck.findPattern(name) != nullptr);  // das Wave-Muster bleibt
            Loop ohne = loop;
            ohne.pattern.erase(std::remove_if(ohne.pattern.begin(), ohne.pattern.end(),
                                             [](const Pattern& m) { return m.name == QStringLiteral("Keys"); }),
                              ohne.pattern.end());
            REQUIRE(restoreSource(ohne, ort));
            CHECK(musterVon(ohne, QStringLiteral("Keys")) == musterVon(vorher, QStringLiteral("Keys")));
            // laenger geworden, passt nicht mehr vor den naechsten Clip: nichts
            Loop eng = loop;
            patternIn(eng, QStringLiteral("Keys"))->bars = 3;
            eng.sanitize();
            CHECK_FALSE(restoreSource(eng, ort));
            CHECK_FALSE(restoreSource(eng, ClipPlace{0, 4}));  // ein Clip ohne Herkunft
        }
        SUBCASE("Bounce again: neue Datei, neue Herkunft, neue Laenge")
        {
            Loop neu = loop;
            patternIn(neu, QStringLiteral("Keys"))->notes[1].height = 67;
            Loop quelle = neu;
            REQUIRE(restoreSource(quelle, ort));
            REQUIRE(renewBounce(neu, name, quelle, ort, QStringLiteral("user:keys_bounce_2"), welleVon(5.0)));
            const Pattern& w = musterVon(neu, name);
            CHECK(w.wave.file == QStringLiteral("user:keys_bounce_2"));
            CHECK(w.bars == 3);
            CHECK(w.wave.fadeOutMs == 0.0);
            CHECK_FALSE(sourceChanged(neu, w));
        }
    }

    TEST_CASE("Loop Bounce 15k-2: ueber das Loop-Panel — Menue, Rechnung, Sample, Undo, Bounce again, Revert")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        EigeneEinstellungen einstellungen;
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        setOwnSampleFolderForTests(ordner.filePath(QStringLiteral("samples")));
        toneCache().clear();
        const QString pfad = ordner.filePath(QStringLiteral("probe.lvloop"));
        // mit Hall (1,8 s) und dem Bass erst ab Takt 8: der Nachklang hat Platz
        Loop mitHall = probeLoop();
        mitHall.channels[0].clips[0].effects.series = {ClipHall{true, 0.5, 1.8, 0.4, 0.25}};
        mitHall.channels[0].clips[1].startBar = 8;
        mitHall.sanitize();
        REQUIRE(saveLoop(mitHall, pfad));

        ServiceContainer dienste;
        dienste.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = dienste.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);
        {
            LoopPanel panel(dienste);  // nicht gezeigt: kein Fenster
            panel.resize(1000, 320);
            REQUIRE(panel.load(pfad));
            BarRuler& achse = *panel.barRuler();
            achse.resize(1000, 240);
            MenueFang fang;

            // im Menue des Clips, gleich hinter Freeze clip
            achse.select(0, 0);
            fang.waehle = QStringLiteral("Bounce to wave clip");
            rechts(achse, achse.clipRectangle(0, 0).center());
            CHECK(fang.texte.indexOf(QStringLiteral("Bounce to wave clip")) == fang.texte.indexOf(QStringLiteral("Freeze clip")) + 1);
            CHECK(panel.isBouncing());
            panel.waitForBounce();
            CHECK_FALSE(panel.isBouncing());
            CHECK(panel.bounceReport().isEmpty());
            CHECK(bus->undoDescription() == "Bounce to wave clip");
            const LoopClip& clip = panel.loop().channels[0].clips[0];
            const Pattern& wave = musterVon(panel.loop(), clip.pattern);
            REQUIRE(wave.art == PatternKind::Wave);
            CHECK(clip.pattern == QStringLiteral("Keys bounce"));
            CHECK(wave.wave.file.startsWith(QStringLiteral("user:")));
            const QString datei = sampleFile(wave.wave.file);
            CHECK(QFileInfo(datei).isFile());
            CHECK(QFileInfo(datei).absolutePath() == QFileInfo(ordner.filePath(QStringLiteral("samples"))).absoluteFilePath());
            CHECK(wave.bars >= 3);  // der Hall klingt ueber das Ende des Clips (4 s) hinaus
            CHECK(wave.bars <= 8);
            const QString ersteDatei = wave.wave.file;
            // meldet nur Zahlen: wie lang die Datei ist und wann der Nachklang unter −60 dB faellt (WV7 a nennt
            // −60 dB, Freeze und Export rechnen bis −96 dB, `kNachklangStilleDb`)
            if (const auto inhalt = lumi::audio::readWav(datei))
            {
                const auto n = static_cast<std::int64_t>(inhalt->stereo.size() / 2);
                std::int64_t letzte = 0;
                for (std::int64_t i = 0; i < n; ++i)
                    if (std::abs(inhalt->stereo[static_cast<std::size_t>(2 * i)]) > 0.001f) letzte = i;
                MESSAGE("Bounce: Datei " << static_cast<double>(n) / inhalt->rate << " s, ueber -60 dBFS bis "
                                         << static_cast<double>(letzte) / inhalt->rate << " s, Takte " << wave.bars
                                         << " (ein Takt 2 s, der Clip 4 s)");
            }

            // am Wave-Clip: Bounce again und Revert to source
            fang.waehle.clear();
            rechts(achse, achse.clipRectangle(0, 0).center());
            CHECK(fang.texte.contains(QStringLiteral("Bounce again")));
            CHECK(fang.texte.contains(QStringLiteral("Revert to source")));
            CHECK_FALSE(fang.texte.contains(QStringLiteral("Bounce to wave clip")));

            // das Muster geaendert: source changed; Bounce again rechnet neu, mit neuer Datei
            Loop geaendert = panel.loop();
            patternIn(geaendert, QStringLiteral("Keys"))->notes[1].height = 67;
            panel.edit(geaendert, QStringLiteral("Edit notes"));
            CHECK(BarRuler::waveMarker(musterVon(panel.loop(), QStringLiteral("Keys bounce")), panel.loop()) ==
                  QStringLiteral("source changed"));
            fang.waehle = QStringLiteral("Bounce again");
            rechts(achse, achse.clipRectangle(0, 0).center());
            panel.waitForBounce();
            CHECK(bus->undoDescription() == "Bounce again");
            const Pattern& neu = musterVon(panel.loop(), QStringLiteral("Keys bounce"));
            CHECK(neu.wave.file != ersteDatei);
            CHECK(QFileInfo(sampleFile(neu.wave.file)).isFile());
            CHECK_FALSE(sourceChanged(panel.loop(), neu));
            // Undo: wieder die erste Datei, die noch da ist
            REQUIRE(bus->undo());
            CHECK(musterVon(panel.loop(), QStringLiteral("Keys bounce")).wave.file == ersteDatei);
            CHECK(QFileInfo(sampleFile(ersteDatei)).isFile());
            REQUIRE(bus->redo());

            // Revert to source: der Klavier-Clip zurueck, mit seinen Wiederholungen und Effekten
            fang.waehle = QStringLiteral("Revert to source");
            rechts(achse, achse.clipRectangle(0, 0).center());
            CHECK(bus->undoDescription() == "Revert to source");
            CHECK(panel.loop().channels[0].clips[0].pattern == QStringLiteral("Keys"));
            CHECK(panel.loop().channels[0].clips[0].repeats == 2);
            CHECK(panel.loop().channels[0].clips[0].effects.series.size() == 1);

            // S171: aendert sich der Clip waehrend des Rechnens, ersetzt Bounce nichts — und die
            // Berichtzeile des Panels sagt es (bis S171 stand es nur in `bounceBericht()`)
            auto* bericht = panel.findChild<QLabel*>(QStringLiteral("loopReport"));
            REQUIRE(bericht != nullptr);
            fang.waehle = QStringLiteral("Bounce to wave clip");
            rechts(achse, achse.clipRectangle(0, 0).center());
            REQUIRE(panel.isBouncing());
            Loop waehrenddessen = panel.loop();
            patternIn(waehrenddessen, QStringLiteral("Keys"))->notes[1].height = 69;
            panel.edit(waehrenddessen, QStringLiteral("Edit notes"));
            panel.waitForBounce();
            CHECK(panel.loop().channels[0].clips[0].pattern == QStringLiteral("Keys"));
            CHECK(panel.bounceReport().contains(QStringLiteral("The clip changed while bouncing — nothing was replaced")));
            CHECK(bericht->text().contains(QStringLiteral("The clip changed while bouncing — nothing was replaced")));
        }
        toneCache().clear();
        setOwnSampleFolderForTests({});
    }
}
