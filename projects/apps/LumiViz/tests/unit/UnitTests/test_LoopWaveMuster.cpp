/**
 * @file test_LoopWaveMuster.cpp
 * @brief Loop, Stufe 15b: Modell und Datei des Wave-Musters (docs/audio/Loop_Konzept.md §4p,
 *        „Was festliegt“; Entscheide Patrik WV1 a bis WV9 a, S168)
 *
 * - Die Datei (Fassung 16): `kind: "wave"` mit allen Feldern, immer geschrieben, ohne
 *   `swingOffset`; wieder gelesen Bit fuer Bit gleich; die Datei genannt wie eine
 *   Sample-Schicht (eigenes beim Namen, sonst Pfad relativ zur Datei), was fehlt, im Bericht.
 * - `richte`: die Grenzen aus „Was festliegt“, 512 Takte nur fuer Wave-Muster, von den Spuren
 *   nur Expression und Pitch, die Abschnitte von Autotune sortiert und ohne Ueberlappung.
 * - Die Herkunft nach *Bounce* (WV7 a) in der Huelle einer `.lvclip`.
 * - Die Huellen aus §4o tragen Wave-Muster ohne eigene Fassung; `rechneUm` rechnet Lage,
 *   Takte und Spuren nach Schlaegen um, Ausschnitt und Autotune bleiben.
 * - Ein Wave-Muster ohne Datei klingt nicht: keine Klaenge, keine Stimmen (den Klang mit
 *   Datei rechnet Stufe 15c, test_LoopWaveKlang.cpp).
 *
 * Ohne Ton, ohne Fenster, ohne Qt-Anwendung.
 */

#include <doctest.h>

#include "loop/Exchange.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Sample.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cmath>
#include <limits>

using namespace lumi::loop;

namespace
{

/// Ein Wave-Muster mit jedem Feld abseits der Vorgabe.
Pattern vollesWave(const QString& datei)
{
    Pattern m;
    m.name = QStringLiteral("Voc");
    m.art = PatternKind::Wave;
    m.bars = 8;
    WaveSpec& w = m.wave;
    w.file = datei;
    w.start = 1.25;
    w.end = 9.5;
    w.offset = -2.5;  // ein Auftakt von zweieinhalb Schritten
    w.gainDb = -3.0;
    w.fadeInMs = 15.0;
    w.fadeOutMs = 120.0;
    w.referenceBpm = 96.0;
    w.followsTempo = true;
    w.pitchKind = PitchKind::Voice;
    w.autotune.rootNote = 9;
    w.autotune.scale = Scale::Moll;
    w.autotune.strength = 0.8;
    w.autotune.speedMs = 35.0;
    w.autotune.sections = {{1.5, 2.0, 69, -12, 1.0, 0.0}, {2.5, 3.25, 72, 0, 0.6, 50.0}};
    m.timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {16.0, 0.5}};
    m.timeLanes.from(ControlLane::Pitch) = {{4.0, 0.0}, {8.0, 2.0}};
    return m;
}

/// Ein Loop mit dem Wave-Muster in einem Kanal, zwei Wiederholungen ab Takt 1.
Loop loopMit(const Pattern& wave)
{
    Loop loop;
    loop.bpm = 100.0;
    loop.pattern = {wave};
    loop.channels = {{QStringLiteral("Vocals"), true, {{wave.name, 1, 2}}}};
    loop.sanitize();
    return loop;
}

/// Ein Drum-Clip als Herkunft (wie *Bounce* sie ablegt): ein Kanal, ein Clip ab Takt 0.
Loop drumClip()
{
    Loop quelle;
    quelle.bpm = 100.0;
    Pattern d;
    d.name = QStringLiteral("Beat");
    d.bars = 1;
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    d.rows = {std::vector<double>(16, 0.0)};
    d.rows[0][0] = 1.0;
    d.rows[0][8] = 0.7;
    quelle.pattern = {d};
    quelle.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Beat"), 3, 2}}}};
    quelle.sanitize();
    const std::optional<Loop> clip = clipFile(quelle, 0, 0);
    REQUIRE(clip.has_value());
    return *clip;
}

}  // namespace

TEST_SUITE("LoopWaveMuster")
{
    TEST_CASE("Loop Wave 15b: Datei — Fassung 16, alle Felder, wieder gelesen")
    {
        QTemporaryDir ordner;
        REQUIRE(ordner.isValid());
        const QString datei = QDir(ordner.path()).filePath(QStringLiteral("takes/voc.wav"));
        REQUIRE(QDir(ordner.path()).mkpath(QStringLiteral("takes")));
        {
            QFile f(datei);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        const Loop loop = loopMit(vollesWave(datei));

        const QJsonObject json = alsJson(loop, ordner.path());
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
        const QJsonArray muster = json.value(QStringLiteral("patterns")).toArray();
        REQUIRE(muster.size() == 1);
        const QJsonObject o = muster[0].toObject();
        CHECK(o.value(QStringLiteral("kind")).toString() == QStringLiteral("wave"));
        CHECK(o.value(QStringLiteral("file")).toString() == QStringLiteral("takes/voc.wav"));  // relativ zur Datei
        CHECK_FALSE(o.contains(QStringLiteral("swingOffset")));  // RS1-1 a: Wave-Muster haben keinen
        CHECK(o.value(QStringLiteral("pitchMethod")).toString() == QStringLiteral("voice"));
        const QJsonObject autotune = o.value(QStringLiteral("autotune")).toObject();
        CHECK(autotune.value(QStringLiteral("scale")).toString() == QStringLiteral("minor"));
        CHECK(autotune.value(QStringLiteral("sections")).toArray().size() == 2);

        Loop zurueck;
        QStringList bericht;
        REQUIRE(fromJson(json, zurueck, ordner.path(), &bericht));
        CHECK(bericht.isEmpty());
        CHECK(zurueck == loop);
        CHECK(zurueck.pattern[0].art == PatternKind::Wave);
        CHECK(zurueck.pattern[0].wave.file == QDir::cleanPath(datei));

        SUBCASE("alle Felder immer geschrieben — auch mit den Vorgaben")
        {
            Pattern leer;
            leer.name = QStringLiteral("Leer");
            leer.art = PatternKind::Wave;
            const QJsonObject l = alsJson(loopMit(leer)).value(QStringLiteral("patterns")).toArray()[0].toObject();
            for (const char* feld : {"name", "bars", "kind", "file", "start", "end", "offset", "gain", "fadeIn",
                                     "fadeOut", "referenceBpm", "followTempo", "pitchMethod", "lanes", "autotune",
                                     "origin"})
            {
                CAPTURE(feld);
                CHECK(l.contains(QLatin1String(feld)));
            }
            CHECK(l.value(QStringLiteral("origin")).toObject().isEmpty());
            const QJsonObject a = l.value(QStringLiteral("autotune")).toObject();
            for (const char* feld : {"key", "scale", "strength", "speed", "sections"})
            {
                CAPTURE(feld);
                CHECK(a.contains(QLatin1String(feld)));
            }
        }
        SUBCASE("ein eigenes Sample beim Namen; was fehlt, steht im Bericht")
        {
            QTemporaryDir samples;
            REQUIRE(samples.isValid());
            setOwnSampleFolderForTests(samples.path());
            {
                QFile f(QDir(samples.path()).filePath(QStringLiteral("take_1.wav")));
                REQUIRE(f.open(QIODevice::WriteOnly));
            }
            Pattern eigen = vollesWave(QStringLiteral("user:take_1"));
            Pattern fehlt = vollesWave(QStringLiteral("user:take_2"));
            fehlt.name = QStringLiteral("Voc 2");
            Pattern pfad = vollesWave(QDir(ordner.path()).filePath(QStringLiteral("weg.wav")));
            pfad.name = QStringLiteral("Voc 3");
            Loop drei;
            drei.pattern = {eigen, fehlt, pfad};
            drei.sanitize();
            const QJsonObject j = alsJson(drei, ordner.path());
            CHECK(j.value(QStringLiteral("patterns")).toArray()[0].toObject().value(QStringLiteral("file")).toString() ==
                  QStringLiteral("user:take_1"));
            Loop gelesen;
            QStringList zeilen;
            REQUIRE(fromJson(j, gelesen, ordner.path(), &zeilen));
            setOwnSampleFolderForTests(QString());
            CHECK(gelesen == drei);
            REQUIRE(zeilen.size() == 2);
            CHECK(zeilen[0] == QStringLiteral("Sample not found: user:take_2"));
            CHECK(zeilen[1].startsWith(QStringLiteral("File not found: ")));
        }
        SUBCASE("Fassung 15 liest weiter; ein Wave-Muster kennt sie nicht")
        {
            // ein Loop ohne Wave-Muster: unveraendert gelesen, wie bisher
            Loop alt;
            Pattern d;
            d.name = QStringLiteral("D");
            d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
            alt.pattern = {d};
            alt.sanitize();
            QJsonObject j = alsJson(alt);
            j[QStringLiteral("version")] = 15;
            Loop gelesen;
            QStringList zeilen;
            REQUIRE(fromJson(j, gelesen, {}, &zeilen));
            CHECK(zeilen.isEmpty());
            CHECK(gelesen == alt);
        }
    }

    TEST_CASE("Loop Wave 15b: richte — die Grenzen")
    {
        Pattern m = vollesWave(QStringLiteral("/irgendwo/voc.wav"));
        m.bars = 600;
        m.swingOffset = 0.4;
        m.instrument = QStringLiteral("piano");
        m.notes = {Note{0, 1, 60}};
        m.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
        m.timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        m.timeLanes.from(ControlLane::Vibrato) = {{0.0, 20.0}};
        m.timeLanes.switchControl = {{QStringLiteral("unaCorda"), {{0.0, 1.0}}}};
        WaveSpec& w = m.wave;
        w.gainDb = 40.0;
        w.fadeInMs = -5.0;
        w.fadeOutMs = 1.0e6;
        w.referenceBpm = std::numeric_limits<double>::quiet_NaN();
        w.pitchKind = static_cast<PitchKind>(7);
        w.start = -1.0;
        w.offset = -1.0e9;
        w.autotune.rootNote = 14;
        w.autotune.strength = 2.0;
        w.autotune.speedMs = 900.0;
        w.autotune.sections = {
            {3.0, 4.0, 200, 80, 1.5, -10.0},  // Zielton, Cent, Strength, Speed in ihre Grenzen
            {1.0, 3.5, 60, 0, 1.0, 0.0},      // ueberlappt den naechsten: der beginnt, wo dieser endet
            {5.0, 5.0, 62, 0, 1.0, 0.0},      // ohne Laenge: geht
            {-2.0, 0.5, 64, -80, 1.0, 0.0},   // Anfang ab 0
        };
        Loop loop = loopMit(m);
        const Pattern& r = loop.pattern[0];

        CHECK(r.bars == kWaveBarsMax);
        CHECK(r.swingOffset == 0.0);
        CHECK(r.instrument.isEmpty());
        CHECK(r.notes.empty());
        CHECK(r.lanes.empty());
        CHECK(r.rows.empty());
        CHECK(r.timeLanes.from(ControlLane::Sustain).empty());
        CHECK(r.timeLanes.from(ControlLane::Vibrato).empty());
        CHECK(r.timeLanes.switchControl.empty());
        CHECK(r.timeLanes.from(ControlLane::Expression).size() == 2);  // bleiben
        CHECK(r.timeLanes.from(ControlLane::Pitch).size() == 2);
        CHECK(r.wave.gainDb == kWaveGainMaxDb);
        CHECK(r.wave.fadeInMs == 0.0);
        CHECK(r.wave.fadeOutMs == kWaveFadeMaxMs);
        CHECK(r.wave.referenceBpm == 120.0);
        CHECK(r.wave.pitchKind == PitchKind::General);
        CHECK(r.wave.start == 0.0);
        CHECK(r.wave.offset == -static_cast<double>(kWaveBarsMax * loop.stepsPerBar()));
        const Autotune& a = r.wave.autotune;
        CHECK(a.rootNote == 11);
        CHECK(a.strength == 1.0);
        CHECK(a.speedMs == kAutotuneSpeedMaxMs);
        REQUIRE(a.sections.size() == 3);
        CHECK(a.sections[0] == AutotuneSection{0.0, 0.5, 64, -kAutotuneCentMax, 1.0, 0.0});
        CHECK(a.sections[1] == AutotuneSection{1.0, 3.5, 60, 0, 1.0, 0.0});
        CHECK(a.sections[2] == AutotuneSection{3.5, 4.0, 127, kAutotuneCentMax, 1.0, 0.0});

        SUBCASE("ein leerer Ausschnitt reicht bis zum Ende")
        {
            Pattern k = vollesWave(QStringLiteral("/x.wav"));
            k.wave.start = 4.0;
            k.wave.end = 3.0;
            CHECK(loopMit(k).pattern[0].wave.end == 0.0);
        }
        SUBCASE("512 Takte nur fuer Wave-Muster; die anderen tragen keine Wave-Angaben")
        {
            Pattern d;
            d.name = QStringLiteral("D");
            d.bars = 600;
            d.wave = vollesWave(QStringLiteral("/x.wav")).wave;
            Pattern i = d;
            i.name = QStringLiteral("I");
            i.art = PatternKind::Instrument;
            Loop zwei;
            zwei.pattern = {d, i};
            zwei.sanitize();
            CHECK(zwei.pattern[0].bars == kBarsMax);
            CHECK(zwei.pattern[1].bars == kBarsMax);
            CHECK(zwei.pattern[0].wave == WaveSpec{});
            CHECK(zwei.pattern[1].wave == WaveSpec{});
            CHECK(maxBars(PatternKind::Wave) == 512);
        }
    }

    TEST_CASE("Loop Wave 15b: die Herkunft nach Bounce in der Huelle einer .lvclip")
    {
        Pattern m = vollesWave(QStringLiteral("/x.wav"));
        m.wave.origin = Origin(drumClip());
        const Loop loop = loopMit(m);

        const QJsonObject o = alsJson(loop).value(QStringLiteral("patterns")).toArray()[0].toObject();
        const QJsonObject huelle = o.value(QStringLiteral("origin")).toObject();
        CHECK(huelle.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-clip"));
        CHECK(huelle.value(QStringLiteral("version")).toInt() == kExchangeFormatVersion);
        CHECK(huelle.value(QStringLiteral("loop")).toObject().value(QStringLiteral("version")).toInt() == kLoopFormatVersion);

        // die Datei gibt es nicht — das meldet der Bericht; was in der Herkunft fehlt, nicht
        const QString fehlt = QStringLiteral("File not found: %1").arg(QDir::toNativeSeparators(QStringLiteral("/x.wav")));
        Loop zurueck;
        QStringList bericht;
        REQUIRE(fromJson(alsJson(loop), zurueck, {}, &bericht));
        CHECK(bericht == QStringList{fehlt});
        CHECK(zurueck == loop);
        const Origin& h = zurueck.pattern[0].wave.origin;
        REQUIRE_FALSE(h.empty());
        CHECK(h.clip().channels.size() == 1);
        CHECK(h.clip().channels[0].clips[0].startBar == 0);
        CHECK(h.clip().channels[0].clips[0].repeats == 2);

        SUBCASE("gleich heisst: der gleiche kleine Loop, nicht derselbe Zeiger")
        {
            CHECK(Origin(drumClip()) == Origin(drumClip()));
            Loop anders = drumClip();
            anders.pattern[0].rows[0][4] = 0.5;
            CHECK_FALSE(Origin(anders) == Origin(drumClip()));
            CHECK_FALSE(Origin() == Origin(drumClip()));
            CHECK(Origin() == Origin());
        }
        SUBCASE("eine Herkunft, die keine .lvclip ist: leer, mit Zeile im Bericht")
        {
            QJsonObject j = alsJson(loop);
            QJsonArray muster = j.value(QStringLiteral("patterns")).toArray();
            QJsonObject w = muster[0].toObject();
            QJsonObject kaputt = w.value(QStringLiteral("origin")).toObject();
            kaputt[QStringLiteral("format")] = QStringLiteral("lumiviz-track");
            w[QStringLiteral("origin")] = kaputt;
            muster[0] = w;
            j[QStringLiteral("patterns")] = muster;
            Loop gelesen;
            QStringList zeilen;
            REQUIRE(fromJson(j, gelesen, {}, &zeilen));
            CHECK(gelesen.pattern[0].wave.origin.empty());
            CHECK(zeilen == QStringList{fehlt, QStringLiteral("Bounce origin not readable: Voc")});
        }
    }

    TEST_CASE("Loop Wave 15b: Huellen aus §4o und rechneUm")
    {
        const Loop loop = loopMit(vollesWave(QStringLiteral("/x.wav")));

        SUBCASE("in .lvpattern, .lvclip und .lvtrack ohne eigene Fassung")
        {
            const std::optional<Loop> muster = patternFile(loop, QStringLiteral("Voc"));
            const std::optional<Loop> clip = clipFile(loop, 0, 0);
            const std::optional<Loop> spur = trackFile(loop, 0);
            REQUIRE(muster.has_value());
            REQUIRE(clip.has_value());
            REQUIRE(spur.has_value());
            for (const auto& [art, teil] : {std::pair{ExchangeKind::Pattern, *muster}, std::pair{ExchangeKind::Clip, *clip},
                                            std::pair{ExchangeKind::Lane, *spur}})
            {
                CAPTURE(static_cast<int>(art));
                const QByteArray text = exchangeText(art, teil);
                Loop gelesen;
                REQUIRE(exchangeFromText(text, art, gelesen));
                CHECK(gelesen == teil);
                CHECK(gelesen.pattern[0].art == PatternKind::Wave);
            }
        }
        SUBCASE("gleiches Raster: Bit fuer Bit; das Muster wird mitbenutzt")
        {
            Loop teil = *patternFile(loop, QStringLiteral("Voc"));
            const Loop vorher = teil;
            (void)convertGrid(teil, teil.beatsPerBar, teil.stepsPerBeat);
            CHECK(teil == vorher);
            Loop ziel = loop;
            const Insertion e = insertInto(ziel, teil, ExchangeKind::Pattern, 0, 5);
            CHECK(e.renamed.isEmpty());
            CHECK(ziel.pattern.size() == 1);
        }
        SUBCASE("anderes Raster: Lage, Takte, Spuren nach Schlaegen; Ausschnitt und Autotune bleiben")
        {
            Loop teil = *patternFile(loop, QStringLiteral("Voc"));  // 4/4 mit 4 Schritten je Schlag
            (void)convertGrid(teil, 3, 2);                             // 3/4 mit 2 Schritten je Schlag
            const Pattern& r = teil.pattern[0];
            const WaveSpec& vorher = loop.pattern[0].wave;
            CHECK(r.bars == 11);  // 32 Schlaege in Takten zu 3, aufgerundet
            CHECK(r.wave.offset == doctest::Approx(-1.25));
            CHECK(r.timeLanes.from(ControlLane::Pitch)[1].position == doctest::Approx(4.0));
            CHECK(r.wave.start == vorher.start);
            CHECK(r.wave.end == vorher.end);
            CHECK(r.wave.autotune == vorher.autotune);
        }
        SUBCASE("ein Wave-Muster mit mehr als 64 Takten bleibt beim Umrechnen lang")
        {
            Pattern lang = vollesWave(QStringLiteral("/x.wav"));
            lang.bars = 200;
            Loop teil = *patternFile(loopMit(lang), QStringLiteral("Voc"));
            (void)convertGrid(teil, 2, 4);
            CHECK(teil.pattern[0].bars == 400);
        }
    }

    TEST_CASE("Loop Wave 15b: ohne Datei klingt es nicht — keine Klaenge, keine Stimmen")
    {
        // mit Datei klingt es seit Stufe 15c (test_LoopWaveKlang.cpp)
        const Loop loop = loopMit(vollesWave(QString()));
        CHECK(loop.soundNames().isEmpty());
        const Procedure ablauf = plane(loop, 44100);
        CHECK(ablauf.voices.empty());
        CHECK(loop.passBars() == 1 + 2 * 8);  // der Clip zaehlt mit seiner Laenge
    }
}
