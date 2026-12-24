/**
 ****************************************************************************************
 * @file   test_LoopAustausch.cpp
 * @brief  Loop, Stufe 33: Muster, Clips und Spuren als Dateien — `.lvpattern`,
 *         `.lvclip`, `.lvtrack` (docs/audio/Loop_Konzept.md §4o; Entscheide Patrik S167)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster und ohne Qt-Anwendung; Dateien in Wegwerf-Ordnern.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Exchange.hpp"
#include "loop/Loop.hpp"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <algorithm>

using namespace lumi::loop;

namespace
{

/// Ein Loop in 4/4 mit vier Schritten je Schlag: ein Drum-Muster mit einem eigenen
/// Sample neben der Datei, ein Instrument-Muster, eines ohne Clip; zwei Kanaele.
Loop example(const QString& sample)
{
    Loop loop;
    loop.bpm = 96.0;
    loop.swing = 0.2;
    loop.loudness = 0.7;
    loop.tags.title = QStringLiteral("Quelle");
    Pattern drums;
    drums.name = QStringLiteral("Drums");
    drums.bars = 1;
    drums.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false},
                    {QStringLiteral("Clap"), sample, 0.8, -0.3, false}};
    drums.rows = {{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0}, {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0.5, 0, 0, 0}};
    Pattern bass;
    bass.name = QStringLiteral("Bass");
    bass.art = PatternKind::Instrument;
    bass.bars = 2;
    bass.instrument = QStringLiteral("piano");
    bass.notes = {{0, 4, 36, 1.0}, {8, 2, 43, 0.7}, {16, 8, 41, 0.9}};
    Pattern free = drums;
    free.name = QStringLiteral("Frei");
    loop.pattern = {drums, bass, free};

    LoopClip withEcho(QStringLiteral("Drums"), 0, 2);
    ClipEcho echo;
    echo.an = true;
    echo.feedback = 0.5;
    withEcho.effects.series = {echo};
    LoopClip withoutFx(QStringLiteral("Drums"), 4, 1);
    withoutFx.effectsOn = false;
    withoutFx.effects.series = {ClipHall{}};
    LoopClip bassClip(QStringLiteral("Bass"), 2, 2);
    bassClip.expression = {{0.0, 1.0}, {1.5, 0.4}};
    Channel k1{QStringLiteral("Beat"), true, {withEcho, withoutFx}};
    k1.gainDb = -3.5;
    Channel k2{QStringLiteral("Low"), false, {bassClip}};
    k2.gainDb = 2.0;
    loop.channels = {k1, k2};
    loop.sanitize();
    return loop;
}

struct Folder
{
    QTemporaryDir dir;
    QString sample;
    Folder()
    {
        REQUIRE(dir.isValid());
        REQUIRE(QDir(dir.path()).mkpath(QStringLiteral("samples")));
        sample = dir.filePath(QStringLiteral("samples/clap.wav"));
        QFile f(sample);
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
};

}  // namespace

TEST_CASE("Loop exchange 33a: extract — pattern; clip; track")
{
    const Folder o;
    const Loop loop = example(o.sample);

    const std::optional<Loop> pattern = patternFile(loop, QStringLiteral("Bass"));
    REQUIRE(pattern.has_value());
    REQUIRE(pattern->pattern.size() == 1);
    CHECK(pattern->pattern[0] == *loop.findPattern(QStringLiteral("Bass")));
    CHECK(pattern->channels.empty());
    // Raster, Taktart, Tempo, Swing mit — Tags, Lautstaerke und Limiter nicht
    CHECK(pattern->beatsPerBar == 4);
    CHECK(pattern->stepsPerBeat == 4);
    CHECK(pattern->bpm == 96.0);
    CHECK(pattern->swing == 0.2);
    CHECK(pattern->tags == LoopTags{});
    CHECK(pattern->loudness == Loop{}.loudness);
    CHECK_FALSE(patternFile(loop, QStringLiteral("Fehlt")).has_value());

    // der zweite Clip im Kanal Beat: ab Takt 0, Effekte und Schalter bleiben
    const std::optional<Loop> clip = clipFile(loop, 0, 1);
    REQUIRE(clip.has_value());
    REQUIRE(clip->channels.size() == 1);
    REQUIRE(clip->channels[0].clips.size() == 1);
    const LoopClip& c = clip->channels[0].clips[0];
    CHECK(c.startBar == 0);
    CHECK(c.repeats == 1);
    CHECK_FALSE(c.effectsOn);
    CHECK(c.effects == loop.channels[0].clips[1].effects);
    CHECK(clip->channels[0].name == QStringLiteral("Beat"));
    CHECK(clip->channels[0].gainDb == 0.0);
    REQUIRE(clip->pattern.size() == 1);
    CHECK(clip->pattern[0].name == QStringLiteral("Drums"));
    CHECK_FALSE(clipFile(loop, 0, 2).has_value());
    CHECK_FALSE(clipFile(loop, 2, 0).has_value());

    // die Spur Low: der Kanal wie er ist, nur das Muster Bass
    const std::optional<Loop> lane = trackFile(loop, 1);
    REQUIRE(lane.has_value());
    REQUIRE(lane->channels.size() == 1);
    CHECK(lane->channels[0] == loop.channels[1]);
    REQUIRE(lane->pattern.size() == 1);
    CHECK(lane->pattern[0].name == QStringLiteral("Bass"));
    // Beat nennt Drums zweimal — einmal mit, Frei nicht
    const std::optional<Loop> beat = trackFile(loop, 0);
    REQUIRE(beat.has_value());
    REQUIRE(beat->pattern.size() == 1);
    CHECK(beat->pattern[0].name == QStringLiteral("Drums"));
    CHECK_FALSE(trackFile(loop, -1).has_value());
}

TEST_CASE("Loop exchange 33a: the three files — write; read; layout; version")
{
    const Folder o;
    const Loop loop = example(o.sample);
    const QDir here(o.dir.path());

    struct Fall
    {
        ExchangeKind art;
        Loop part;
        const char* file;
        const char* format;
    };
    const std::vector<Fall> cases = {
        {ExchangeKind::Pattern, *patternFile(loop, QStringLiteral("Drums")), "drums.lvpattern", "\"lumiviz-pattern\""},
        {ExchangeKind::Clip, *clipFile(loop, 0, 0), "echo.lvclip", "\"lumiviz-clip\""},
        {ExchangeKind::Lane, *trackFile(loop, 1), "low.lvtrack", "\"lumiviz-track\""},
    };
    for (const Fall& f : cases)
    {
        CAPTURE(f.file);
        const QString filePath = here.filePath(QLatin1String(f.file));
        CHECK(exchangeKindOfFile(filePath) == f.art);
        REQUIRE(saveExchange(f.art, f.part, filePath));
        QFile file(filePath);
        REQUIRE(file.open(QIODevice::ReadOnly));
        const QByteArray content = file.readAll();
        CHECK(content.contains(f.format));
        CHECK(content.contains("\"lumiviz-loop\""));  // die Huelle traegt einen Loop
        CHECK_FALSE(content.contains(o.dir.path().toUtf8()));  // das eigene Sample relativ

        Loop loaded;
        QStringList report;
        REQUIRE(loadExchange(filePath, f.art, loaded, &report));
        CHECK(report.isEmpty());
        CHECK(loaded == f.part);

        // jede andere Art liest diese Datei nicht
        for (const ExchangeKind other : {ExchangeKind::Pattern, ExchangeKind::Clip, ExchangeKind::Lane})
            if (other != f.art) CHECK_FALSE(loadExchange(filePath, other, loaded));
    }
    CHECK_FALSE(exchangeKindOfFile(QStringLiteral("a.lvloop")).has_value());

    SUBCASE("if the sample is missing it is in the report — reading goes on all the same")
    {
        REQUIRE(QFile::remove(o.sample));
        Loop loaded;
        QStringList report;
        REQUIRE(loadExchange(here.filePath(QStringLiteral("drums.lvpattern")), ExchangeKind::Pattern, loaded, &report));
        REQUIRE(report.size() == 1);
        CHECK(report[0].startsWith(QStringLiteral("File not found: ")));
    }
    SUBCASE("wrong layout; a version from tomorrow; no JSON")
    {
        const auto write = [&](const QString& name, const QByteArray& text) {
            const QString filePath = here.filePath(name);
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(text);
            return filePath;
        };
        Loop loaded;
        // ein .lvpattern mit Kanal ist keines
        Loop two = *patternFile(loop, QStringLiteral("Drums"));
        two.channels = loop.channels;
        two.pattern = loop.pattern;
        REQUIRE(saveExchange(ExchangeKind::Pattern, two, here.filePath(QStringLiteral("zwei.lvpattern"))));
        CHECK_FALSE(loadExchange(here.filePath(QStringLiteral("zwei.lvpattern")), ExchangeKind::Pattern, loaded));
        // ein .lvtrack ohne Kanal ist keines
        REQUIRE(saveExchange(ExchangeKind::Lane, *patternFile(loop, QStringLiteral("Bass")),
                                   here.filePath(QStringLiteral("leer.lvtrack"))));
        CHECK_FALSE(loadExchange(here.filePath(QStringLiteral("leer.lvtrack")), ExchangeKind::Lane, loaded));

        bool tooNew = false;
        CHECK_FALSE(loadExchange(write(QStringLiteral("neu.lvpattern"),
                                           R"({"format": "lumiviz-pattern", "version": 2, "loop": {}})"),
                                  ExchangeKind::Pattern, loaded, nullptr, &tooNew));
        CHECK(tooNew);
        CHECK_FALSE(loadExchange(write(QStringLiteral("ohne.lvpattern"), R"({"format": "lumiviz-pattern", "version": 1})"),
                                  ExchangeKind::Pattern, loaded));
        CHECK_FALSE(loadExchange(write(QStringLiteral("kaputt.lvpattern"), "kein json"), ExchangeKind::Pattern, loaded));
        CHECK_FALSE(loadExchange(here.filePath(QStringLiteral("gibtsnicht.lvclip")), ExchangeKind::Clip, loaded));
    }
}

TEST_CASE("Loop exchange 33b: conversion by beats (PE2 a)")
{
    const Folder o;
    const Loop loop = example(o.sample);

    SUBCASE("same time signature and same grid: bit for bit")
    {
        Loop part = *trackFile(loop, 0);
        const Loop previous = part;
        CHECK(convertGrid(part, 4, 4) == Conversion{});
        CHECK(part == previous);
    }

    SUBCASE("notes from 4/4 with four steps to 3/4 with three: exact in time")
    {
        Loop part = *patternFile(loop, QStringLiteral("Bass"));
        Pattern& m = part.pattern[0];
        // eine Note ein Sechzehntel nach dem Schlag, eine kuerzer als ein Schritt
        m.notes.push_back({1, 2, 48, 0.5});
        Note brief{13, 1, 50, 0.5};
        brief.endOffset = -0.5;
        m.notes.push_back(brief);
        m.strokes = {{8, StrokeKind::Ab, -1.0}};
        m.timeLanes.from(ControlLane::Expression) = {{6.0, 0.5}, {20.0, 1.0}};
        part.sanitize();
        const Pattern old = part.pattern[0];
        const auto beatStart = [](const Note& n, int perBeat) { return (n.step + n.startOffset) / perBeat; };
        const auto beatDuration = [](const Note& n, int perBeat) { return (n.length + n.endOffset) / perBeat; };

        CHECK(convertGrid(part, 3, 3) == Conversion{});
        const Pattern& fresh = part.pattern[0];
        CHECK(part.beatsPerBar == 3);
        CHECK(part.stepsPerBeat == 3);
        CHECK(fresh.bars == 3);  // 8 Schlaege → 3 Takte zu 3, aufgerundet
        REQUIRE(fresh.notes.size() == old.notes.size());
        for (std::size_t i = 0; i < old.notes.size(); ++i)
        {
            CAPTURE(i);
            CHECK(fresh.notes[i].height == old.notes[i].height);
            CHECK(beatStart(fresh.notes[i], 3) == doctest::Approx(beatStart(old.notes[i], 4)).epsilon(1e-12));
            CHECK(beatDuration(fresh.notes[i], 3) == doctest::Approx(beatDuration(old.notes[i], 4)).epsilon(1e-12));
            CHECK(fresh.notes[i].startOffset >= 0.0);
            CHECK(fresh.notes[i].startOffset < 1.0);
            CHECK(fresh.notes[i].endOffset <= 0.0);
            CHECK(fresh.notes[i].endOffset > -1.0);
        }
        // Schritt 1 (ein Viertel Schlag) → Schritt 0 mit Versatz 0,75
        const auto c48 = std::find_if(fresh.notes.begin(), fresh.notes.end(), [](const Note& n) { return n.height == 48; });
        REQUIRE(c48 != fresh.notes.end());
        CHECK(c48->step == 0);
        CHECK(c48->startOffset == doctest::Approx(0.75));
        CHECK(c48->length == 2);
        CHECK(c48->endOffset == doctest::Approx(-0.5));
        // ein Akkord-Eintrag geht mit seinen Noten, die Spuren genau
        REQUIRE(fresh.strokes.size() == 1);
        CHECK(fresh.strokes[0].step == 6);
        REQUIRE(fresh.timeLanes.from(ControlLane::Expression).size() == 2);
        CHECK(fresh.timeLanes.from(ControlLane::Expression)[0].position == doctest::Approx(4.5));
        CHECK(fresh.timeLanes.from(ControlLane::Expression)[1].position == doctest::Approx(15.0));
    }

    SUBCASE("drum rows: to the nearest step; two on one become the louder one")
    {
        Loop part = *patternFile(loop, QStringLiteral("Drums"));
        part.pattern[0].rows[0] = {1, 0.4, 0.9, 0.6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        part.sanitize();
        const Conversion u = convertGrid(part, 4, 3);
        // 0 → 0; 1 → 0,75 → 1; 2 → 1,5 → 1 (der fruehere), zusammengelegt; 3 → 2,25 → 2
        CHECK(u.shifted == 3);  // die zweite Zeile faellt genau: Schritt 4 → 3, Schritt 12 → 9
        CHECK(u.merged == 1);
        const Pattern& m = part.pattern[0];
        CHECK(m.bars == 1);
        REQUIRE(m.rows[0].size() == 12);
        CHECK(m.rows[0][0] == 1.0);
        CHECK(m.rows[0][1] == 0.9);
        CHECK(m.rows[0][2] == 0.6);
        CHECK(m.rows[1][3] == 1.0);
        CHECK(m.rows[1][9] == 0.5);
    }

    SUBCASE("finer grid that is a multiple: nothing rounded")
    {
        Loop part = *patternFile(loop, QStringLiteral("Drums"));
        const Pattern old = part.pattern[0];
        CHECK(convertGrid(part, 4, 8) == Conversion{});
        REQUIRE(part.pattern[0].rows[0].size() == 32);
        for (std::size_t i = 0; i < old.rows[0].size(); ++i) CHECK(part.pattern[0].rows[0][2 * i] == old.rows[0][i]);
    }

    SUBCASE("a clip: Expression in bars across the beats; start and repeats stay")
    {
        Loop part = *trackFile(loop, 1);
        convertGrid(part, 3, 4);
        REQUIRE(part.channels[0].clips.size() == 1);
        const LoopClip& c = part.channels[0].clips[0];
        CHECK(c.startBar == 2);
        CHECK(c.repeats == 2);
        REQUIRE(c.expression.size() == 2);
        CHECK(c.expression[1].position == doctest::Approx(2.0));  // 1,5 Takte zu 4 = 6 Schlaege = 2 Takte zu 3
    }
}

TEST_CASE("Loop exchange 33c: insert — names; place; new channel")
{
    const Folder o;
    const Loop source = example(o.sample);
    const auto clipsIn = [](const Loop& loop, int channel) { return loop.channels[static_cast<std::size_t>(channel)].clips; };

    SUBCASE("a pattern with the same content is reused and the clip stands at the bar")
    {
        Loop target = source;
        const Insertion e = insertInto(target, *patternFile(source, QStringLiteral("Bass")), ExchangeKind::Pattern, 0, 8);
        CHECK(e.channel == 0);
        CHECK_FALSE(e.newChannel);
        CHECK_FALSE(e.converted);
        CHECK(e.renamed.isEmpty());
        CHECK(target.pattern.size() == source.pattern.size());
        REQUIRE(clipsIn(target, 0).size() == 3);
        CHECK(clipsIn(target, 0)[2] == LoopClip(QStringLiteral("Bass"), 8, 1));
    }

    SUBCASE("same name but other content: Bass_2 — a second time Bass_2 is reused")
    {
        Loop part = *patternFile(source, QStringLiteral("Bass"));
        part.pattern[0].notes[0].height = 38;
        Loop target = source;
        Insertion e = insertInto(target, part, ExchangeKind::Pattern, 1, 6);
        CHECK(e.renamed == QStringList{QStringLiteral("Bass → Bass_2")});
        REQUIRE(target.findPattern(QStringLiteral("Bass_2")) != nullptr);
        CHECK(target.findPattern(QStringLiteral("Bass_2"))->notes[0].height == 38);
        CHECK(target.findPattern(QStringLiteral("Bass"))->notes[0].height == 36);
        CHECK(clipsIn(target, 1).back().pattern == QStringLiteral("Bass_2"));
        const std::size_t number = target.pattern.size();
        e = insertInto(target, part, ExchangeKind::Pattern, 0, 20);
        CHECK(target.pattern.size() == number);
        CHECK(clipsIn(target, 0).back().pattern == QStringLiteral("Bass_2"));
    }

    SUBCASE("no room at the bar: a new channel named after the pattern")
    {
        Loop target = source;
        const Insertion e = insertInto(target, *patternFile(source, QStringLiteral("Bass")), ExchangeKind::Pattern, 0, 1);
        CHECK(e.newChannel);
        REQUIRE(target.channels.size() == 3);
        CHECK(e.channel == 2);
        CHECK(target.channels[2].name == QStringLiteral("Bass"));
        CHECK(clipsIn(target, 2) == std::vector<LoopClip>{LoopClip(QStringLiteral("Bass"), 1, 1)});
        CHECK(clipsIn(target, 0) == clipsIn(source, 0));
        // ein Kanal, den es nicht gibt, ebenso
        CHECK(insertInto(target, *patternFile(source, QStringLiteral("Bass")), ExchangeKind::Pattern, 9, 0).newChannel);
    }

    SUBCASE("a clip: to the bar with effects; switch and Expression")
    {
        Loop target = source;
        const Insertion e = insertInto(target, *clipFile(source, 0, 0), ExchangeKind::Clip, 1, 10);
        CHECK(e.channel == 1);
        LoopClip expected = source.channels[0].clips[0];
        expected.startBar = 10;
        CHECK(clipsIn(target, 1).back() == expected);
        // kein Platz: der neue Kanal heisst wie der in der Datei
        const Insertion full = insertInto(target, *clipFile(source, 0, 0), ExchangeKind::Clip, 1, 2);
        CHECK(full.newChannel);
        CHECK(target.channels.back().name == QStringLiteral("Beat"));
    }

    SUBCASE("a track from 3/4: converted; a new channel; bars stay (PE3 b)")
    {
        Loop other = source;
        other.beatsPerBar = 3;
        other.sanitize();
        Loop target = source;
        const Insertion e = insertInto(target, *trackFile(other, 1), ExchangeKind::Lane, 0, 99);
        CHECK(e.converted);
        CHECK(e.newChannel);
        REQUIRE(target.channels.size() == 3);
        CHECK(target.channels[2].name == QStringLiteral("Low"));
        CHECK(target.channels[2].gainDb == 2.0);
        CHECK_FALSE(target.channels[2].an);
        REQUIRE(target.channels[2].clips.size() == 1);
        CHECK(target.channels[2].clips[0].startBar == 2);
        // 2 Takte zu 3 Schlaegen = 6 Schlaege → 2 Takte zu 4; die Noten liegen in denselben
        // Schlaegen wie in Bass des Ziels — gleicher Inhalt, also mitbenutzt
        CHECK(target.channels[2].clips[0].pattern == QStringLiteral("Bass"));
        CHECK(target.pattern.size() == source.pattern.size());
    }

    SUBCASE("a track from another grid: the notes differ; Bass_2")
    {
        Loop other = source;
        other.stepsPerBeat = 3;
        other.sanitize();
        Loop target = source;
        const Insertion e = insertInto(target, *trackFile(other, 1), ExchangeKind::Lane);
        CHECK(e.converted);
        CHECK(e.renamed == QStringList{QStringLiteral("Bass → Bass_2")});
        const Pattern* fresh = target.findPattern(QStringLiteral("Bass_2"));
        REQUIRE(fresh != nullptr);
        // Schritt 8 bei drei je Schlag = Schlag 2,67 → bei vier je Schlag Schritt 10 mit Versatz 0,67
        const auto g = std::find_if(fresh->notes.begin(), fresh->notes.end(), [](const Note& n) { return n.height == 43; });
        REQUIRE(g != fresh->notes.end());
        CHECK(g->step == 10);
        CHECK(g->startOffset == doctest::Approx(2.0 / 3.0));
    }

    SUBCASE("two patterns of the file and both taken: each clip names its new name")
    {
        Loop part = *trackFile(source, 0);
        Pattern second = part.pattern[0];
        second.name = QStringLiteral("Drums_2");
        second.rows[0][2] = 1.0;
        part.pattern[0].rows[0][1] = 1.0;  // anders als Drums im Ziel
        part.pattern.push_back(second);
        part.channels[0].clips[1].pattern = QStringLiteral("Drums_2");
        part.sanitize();
        Loop target = source;
        const Insertion e = insertInto(target, part, ExchangeKind::Lane);
        CHECK(e.renamed == QStringList{QStringLiteral("Drums → Drums_2"), QStringLiteral("Drums_2 → Drums_2_2")});
        const std::vector<LoopClip> clips = clipsIn(target, 2);
        REQUIRE(clips.size() == 2);
        CHECK(clips[0].pattern == QStringLiteral("Drums_2"));
        CHECK(clips[1].pattern == QStringLiteral("Drums_2_2"));
        CHECK(target.findPattern(QStringLiteral("Drums_2"))->rows[0][1] == 1.0);
        CHECK(target.findPattern(QStringLiteral("Drums_2_2"))->rows[0][2] == 1.0);
    }

    SUBCASE("without the layout of its kind nothing changes")
    {
        Loop target = source;
        CHECK(insertInto(target, *patternFile(source, QStringLiteral("Bass")), ExchangeKind::Lane).channel == -1);
        CHECK(target == source);
    }
}
