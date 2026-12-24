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
Loop beispiel(const QString& sample)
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
    Pattern frei = drums;
    frei.name = QStringLiteral("Frei");
    loop.pattern = {drums, bass, frei};

    LoopClip mitEcho(QStringLiteral("Drums"), 0, 2);
    ClipEcho echo;
    echo.an = true;
    echo.feedback = 0.5;
    mitEcho.effects.series = {echo};
    LoopClip ohneFx(QStringLiteral("Drums"), 4, 1);
    ohneFx.effectsOn = false;
    ohneFx.effects.series = {ClipHall{}};
    LoopClip bassClip(QStringLiteral("Bass"), 2, 2);
    bassClip.expression = {{0.0, 1.0}, {1.5, 0.4}};
    Channel k1{QStringLiteral("Beat"), true, {mitEcho, ohneFx}};
    k1.gainDb = -3.5;
    Channel k2{QStringLiteral("Low"), false, {bassClip}};
    k2.gainDb = 2.0;
    loop.channels = {k1, k2};
    loop.sanitize();
    return loop;
}

struct Ordner
{
    QTemporaryDir dir;
    QString sample;
    Ordner()
    {
        REQUIRE(dir.isValid());
        REQUIRE(QDir(dir.path()).mkpath(QStringLiteral("samples")));
        sample = dir.filePath(QStringLiteral("samples/clap.wav"));
        QFile f(sample);
        REQUIRE(f.open(QIODevice::WriteOnly));
    }
};

}  // namespace

TEST_CASE("Loop Austausch 33a: herausloesen — Muster, Clip, Spur")
{
    const Ordner o;
    const Loop loop = beispiel(o.sample);

    const std::optional<Loop> muster = patternFile(loop, QStringLiteral("Bass"));
    REQUIRE(muster.has_value());
    REQUIRE(muster->pattern.size() == 1);
    CHECK(muster->pattern[0] == *loop.findPattern(QStringLiteral("Bass")));
    CHECK(muster->channels.empty());
    // Raster, Taktart, Tempo, Swing mit — Tags, Lautstaerke und Limiter nicht
    CHECK(muster->beatsPerBar == 4);
    CHECK(muster->stepsPerBeat == 4);
    CHECK(muster->bpm == 96.0);
    CHECK(muster->swing == 0.2);
    CHECK(muster->tags == LoopTags{});
    CHECK(muster->loudness == Loop{}.loudness);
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
    const std::optional<Loop> spur = trackFile(loop, 1);
    REQUIRE(spur.has_value());
    REQUIRE(spur->channels.size() == 1);
    CHECK(spur->channels[0] == loop.channels[1]);
    REQUIRE(spur->pattern.size() == 1);
    CHECK(spur->pattern[0].name == QStringLiteral("Bass"));
    // Beat nennt Drums zweimal — einmal mit, Frei nicht
    const std::optional<Loop> beat = trackFile(loop, 0);
    REQUIRE(beat.has_value());
    REQUIRE(beat->pattern.size() == 1);
    CHECK(beat->pattern[0].name == QStringLiteral("Drums"));
    CHECK_FALSE(trackFile(loop, -1).has_value());
}

TEST_CASE("Loop Austausch 33a: die drei Dateien — schreiben, lesen, Gestalt, Fassung")
{
    const Ordner o;
    const Loop loop = beispiel(o.sample);
    const QDir hier(o.dir.path());

    struct Fall
    {
        ExchangeKind art;
        Loop teil;
        const char* datei;
        const char* format;
    };
    const std::vector<Fall> faelle = {
        {ExchangeKind::Pattern, *patternFile(loop, QStringLiteral("Drums")), "drums.lvpattern", "\"lumiviz-pattern\""},
        {ExchangeKind::Clip, *clipFile(loop, 0, 0), "echo.lvclip", "\"lumiviz-clip\""},
        {ExchangeKind::Lane, *trackFile(loop, 1), "low.lvtrack", "\"lumiviz-track\""},
    };
    for (const Fall& f : faelle)
    {
        CAPTURE(f.datei);
        const QString pfad = hier.filePath(QLatin1String(f.datei));
        CHECK(exchangeKindOfFile(pfad) == f.art);
        REQUIRE(saveExchange(f.art, f.teil, pfad));
        QFile datei(pfad);
        REQUIRE(datei.open(QIODevice::ReadOnly));
        const QByteArray inhalt = datei.readAll();
        CHECK(inhalt.contains(f.format));
        CHECK(inhalt.contains("\"lumiviz-loop\""));  // die Huelle traegt einen Loop
        CHECK_FALSE(inhalt.contains(o.dir.path().toUtf8()));  // das eigene Sample relativ

        Loop gelesen;
        QStringList bericht;
        REQUIRE(loadExchange(pfad, f.art, gelesen, &bericht));
        CHECK(bericht.isEmpty());
        CHECK(gelesen == f.teil);

        // jede andere Art liest diese Datei nicht
        for (const ExchangeKind andere : {ExchangeKind::Pattern, ExchangeKind::Clip, ExchangeKind::Lane})
            if (andere != f.art) CHECK_FALSE(loadExchange(pfad, andere, gelesen));
    }
    CHECK_FALSE(exchangeKindOfFile(QStringLiteral("a.lvloop")).has_value());

    SUBCASE("fehlt das Sample, steht es im Bericht — gelesen wird trotzdem")
    {
        REQUIRE(QFile::remove(o.sample));
        Loop gelesen;
        QStringList bericht;
        REQUIRE(loadExchange(hier.filePath(QStringLiteral("drums.lvpattern")), ExchangeKind::Pattern, gelesen, &bericht));
        REQUIRE(bericht.size() == 1);
        CHECK(bericht[0].startsWith(QStringLiteral("File not found: ")));
    }
    SUBCASE("falsche Gestalt, Fassung von morgen, kein JSON")
    {
        const auto schreibe = [&](const QString& name, const QByteArray& text) {
            const QString pfad = hier.filePath(name);
            QFile f(pfad);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(text);
            return pfad;
        };
        Loop gelesen;
        // ein .lvpattern mit Kanal ist keines
        Loop zwei = *patternFile(loop, QStringLiteral("Drums"));
        zwei.channels = loop.channels;
        zwei.pattern = loop.pattern;
        REQUIRE(saveExchange(ExchangeKind::Pattern, zwei, hier.filePath(QStringLiteral("zwei.lvpattern"))));
        CHECK_FALSE(loadExchange(hier.filePath(QStringLiteral("zwei.lvpattern")), ExchangeKind::Pattern, gelesen));
        // ein .lvtrack ohne Kanal ist keines
        REQUIRE(saveExchange(ExchangeKind::Lane, *patternFile(loop, QStringLiteral("Bass")),
                                   hier.filePath(QStringLiteral("leer.lvtrack"))));
        CHECK_FALSE(loadExchange(hier.filePath(QStringLiteral("leer.lvtrack")), ExchangeKind::Lane, gelesen));

        bool zuNeu = false;
        CHECK_FALSE(loadExchange(schreibe(QStringLiteral("neu.lvpattern"),
                                           R"({"format": "lumiviz-pattern", "version": 2, "loop": {}})"),
                                  ExchangeKind::Pattern, gelesen, nullptr, &zuNeu));
        CHECK(zuNeu);
        CHECK_FALSE(loadExchange(schreibe(QStringLiteral("ohne.lvpattern"), R"({"format": "lumiviz-pattern", "version": 1})"),
                                  ExchangeKind::Pattern, gelesen));
        CHECK_FALSE(loadExchange(schreibe(QStringLiteral("kaputt.lvpattern"), "kein json"), ExchangeKind::Pattern, gelesen));
        CHECK_FALSE(loadExchange(hier.filePath(QStringLiteral("gibtsnicht.lvclip")), ExchangeKind::Clip, gelesen));
    }
}

TEST_CASE("Loop Austausch 33b: Umrechnung nach Schlaegen (PE2 a)")
{
    const Ordner o;
    const Loop loop = beispiel(o.sample);

    SUBCASE("gleiche Taktart und gleiches Raster: Bit fuer Bit")
    {
        Loop teil = *trackFile(loop, 0);
        const Loop vorher = teil;
        CHECK(convertGrid(teil, 4, 4) == Conversion{});
        CHECK(teil == vorher);
    }

    SUBCASE("Noten aus 4/4 mit vier Schritten in 3/4 mit drei: zeitlich genau")
    {
        Loop teil = *patternFile(loop, QStringLiteral("Bass"));
        Pattern& m = teil.pattern[0];
        // eine Note ein Sechzehntel nach dem Schlag, eine kuerzer als ein Schritt
        m.notes.push_back({1, 2, 48, 0.5});
        Note kurz{13, 1, 50, 0.5};
        kurz.endOffset = -0.5;
        m.notes.push_back(kurz);
        m.strokes = {{8, StrokeKind::Ab, -1.0}};
        m.timeLanes.from(ControlLane::Expression) = {{6.0, 0.5}, {20.0, 1.0}};
        teil.sanitize();
        const Pattern alt = teil.pattern[0];
        const auto schlagAnfang = [](const Note& n, int jeSchlag) { return (n.step + n.startOffset) / jeSchlag; };
        const auto schlagDauer = [](const Note& n, int jeSchlag) { return (n.length + n.endOffset) / jeSchlag; };

        CHECK(convertGrid(teil, 3, 3) == Conversion{});
        const Pattern& neu = teil.pattern[0];
        CHECK(teil.beatsPerBar == 3);
        CHECK(teil.stepsPerBeat == 3);
        CHECK(neu.bars == 3);  // 8 Schlaege → 3 Takte zu 3, aufgerundet
        REQUIRE(neu.notes.size() == alt.notes.size());
        for (std::size_t i = 0; i < alt.notes.size(); ++i)
        {
            CAPTURE(i);
            CHECK(neu.notes[i].height == alt.notes[i].height);
            CHECK(schlagAnfang(neu.notes[i], 3) == doctest::Approx(schlagAnfang(alt.notes[i], 4)).epsilon(1e-12));
            CHECK(schlagDauer(neu.notes[i], 3) == doctest::Approx(schlagDauer(alt.notes[i], 4)).epsilon(1e-12));
            CHECK(neu.notes[i].startOffset >= 0.0);
            CHECK(neu.notes[i].startOffset < 1.0);
            CHECK(neu.notes[i].endOffset <= 0.0);
            CHECK(neu.notes[i].endOffset > -1.0);
        }
        // Schritt 1 (ein Viertel Schlag) → Schritt 0 mit Versatz 0,75
        const auto c48 = std::find_if(neu.notes.begin(), neu.notes.end(), [](const Note& n) { return n.height == 48; });
        REQUIRE(c48 != neu.notes.end());
        CHECK(c48->step == 0);
        CHECK(c48->startOffset == doctest::Approx(0.75));
        CHECK(c48->length == 2);
        CHECK(c48->endOffset == doctest::Approx(-0.5));
        // ein Akkord-Eintrag geht mit seinen Noten, die Spuren genau
        REQUIRE(neu.strokes.size() == 1);
        CHECK(neu.strokes[0].step == 6);
        REQUIRE(neu.timeLanes.from(ControlLane::Expression).size() == 2);
        CHECK(neu.timeLanes.from(ControlLane::Expression)[0].position == doctest::Approx(4.5));
        CHECK(neu.timeLanes.from(ControlLane::Expression)[1].position == doctest::Approx(15.0));
    }

    SUBCASE("Drum-Zeilen: auf den naechsten Schritt, zwei auf einem werden der lautere")
    {
        Loop teil = *patternFile(loop, QStringLiteral("Drums"));
        teil.pattern[0].rows[0] = {1, 0.4, 0.9, 0.6, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
        teil.sanitize();
        const Conversion u = convertGrid(teil, 4, 3);
        // 0 → 0; 1 → 0,75 → 1; 2 → 1,5 → 1 (der fruehere), zusammengelegt; 3 → 2,25 → 2
        CHECK(u.shifted == 3);  // die zweite Zeile faellt genau: Schritt 4 → 3, Schritt 12 → 9
        CHECK(u.merged == 1);
        const Pattern& m = teil.pattern[0];
        CHECK(m.bars == 1);
        REQUIRE(m.rows[0].size() == 12);
        CHECK(m.rows[0][0] == 1.0);
        CHECK(m.rows[0][1] == 0.9);
        CHECK(m.rows[0][2] == 0.6);
        CHECK(m.rows[1][3] == 1.0);
        CHECK(m.rows[1][9] == 0.5);
    }

    SUBCASE("feineres Raster, ein Vielfaches: nichts gerundet")
    {
        Loop teil = *patternFile(loop, QStringLiteral("Drums"));
        const Pattern alt = teil.pattern[0];
        CHECK(convertGrid(teil, 4, 8) == Conversion{});
        REQUIRE(teil.pattern[0].rows[0].size() == 32);
        for (std::size_t i = 0; i < alt.rows[0].size(); ++i) CHECK(teil.pattern[0].rows[0][2 * i] == alt.rows[0][i]);
    }

    SUBCASE("ein Clip: Expression in Takten ueber die Schlaege, Start und Wiederholungen bleiben")
    {
        Loop teil = *trackFile(loop, 1);
        convertGrid(teil, 3, 4);
        REQUIRE(teil.channels[0].clips.size() == 1);
        const LoopClip& c = teil.channels[0].clips[0];
        CHECK(c.startBar == 2);
        CHECK(c.repeats == 2);
        REQUIRE(c.expression.size() == 2);
        CHECK(c.expression[1].position == doctest::Approx(2.0));  // 1,5 Takte zu 4 = 6 Schlaege = 2 Takte zu 3
    }
}

TEST_CASE("Loop Austausch 33c: einsetzen — Namen, Ort, neuer Kanal")
{
    const Ordner o;
    const Loop quelle = beispiel(o.sample);
    const auto clipsIn = [](const Loop& loop, int kanal) { return loop.channels[static_cast<std::size_t>(kanal)].clips; };

    SUBCASE("ein Muster mit gleichem Inhalt wird mitbenutzt, der Clip steht am Takt")
    {
        Loop ziel = quelle;
        const Insertion e = insertInto(ziel, *patternFile(quelle, QStringLiteral("Bass")), ExchangeKind::Pattern, 0, 8);
        CHECK(e.channel == 0);
        CHECK_FALSE(e.newChannel);
        CHECK_FALSE(e.converted);
        CHECK(e.renamed.isEmpty());
        CHECK(ziel.pattern.size() == quelle.pattern.size());
        REQUIRE(clipsIn(ziel, 0).size() == 3);
        CHECK(clipsIn(ziel, 0)[2] == LoopClip(QStringLiteral("Bass"), 8, 1));
    }

    SUBCASE("gleicher Name, anderer Inhalt: Bass_2 — ein zweites Mal wird Bass_2 mitbenutzt")
    {
        Loop teil = *patternFile(quelle, QStringLiteral("Bass"));
        teil.pattern[0].notes[0].height = 38;
        Loop ziel = quelle;
        Insertion e = insertInto(ziel, teil, ExchangeKind::Pattern, 1, 6);
        CHECK(e.renamed == QStringList{QStringLiteral("Bass → Bass_2")});
        REQUIRE(ziel.findPattern(QStringLiteral("Bass_2")) != nullptr);
        CHECK(ziel.findPattern(QStringLiteral("Bass_2"))->notes[0].height == 38);
        CHECK(ziel.findPattern(QStringLiteral("Bass"))->notes[0].height == 36);
        CHECK(clipsIn(ziel, 1).back().pattern == QStringLiteral("Bass_2"));
        const std::size_t zahl = ziel.pattern.size();
        e = insertInto(ziel, teil, ExchangeKind::Pattern, 0, 20);
        CHECK(ziel.pattern.size() == zahl);
        CHECK(clipsIn(ziel, 0).back().pattern == QStringLiteral("Bass_2"));
    }

    SUBCASE("kein Platz am Takt: ein neuer Kanal, benannt nach dem Muster")
    {
        Loop ziel = quelle;
        const Insertion e = insertInto(ziel, *patternFile(quelle, QStringLiteral("Bass")), ExchangeKind::Pattern, 0, 1);
        CHECK(e.newChannel);
        REQUIRE(ziel.channels.size() == 3);
        CHECK(e.channel == 2);
        CHECK(ziel.channels[2].name == QStringLiteral("Bass"));
        CHECK(clipsIn(ziel, 2) == std::vector<LoopClip>{LoopClip(QStringLiteral("Bass"), 1, 1)});
        CHECK(clipsIn(ziel, 0) == clipsIn(quelle, 0));
        // ein Kanal, den es nicht gibt, ebenso
        CHECK(insertInto(ziel, *patternFile(quelle, QStringLiteral("Bass")), ExchangeKind::Pattern, 9, 0).newChannel);
    }

    SUBCASE("ein Clip: mit Effekten, Schalter und Expression an den Takt")
    {
        Loop ziel = quelle;
        const Insertion e = insertInto(ziel, *clipFile(quelle, 0, 0), ExchangeKind::Clip, 1, 10);
        CHECK(e.channel == 1);
        LoopClip erwartet = quelle.channels[0].clips[0];
        erwartet.startBar = 10;
        CHECK(clipsIn(ziel, 1).back() == erwartet);
        // kein Platz: der neue Kanal heisst wie der in der Datei
        const Insertion voll = insertInto(ziel, *clipFile(quelle, 0, 0), ExchangeKind::Clip, 1, 2);
        CHECK(voll.newChannel);
        CHECK(ziel.channels.back().name == QStringLiteral("Beat"));
    }

    SUBCASE("eine Spur aus 3/4: umgerechnet, ein neuer Kanal, Takte bleiben (PE3 b)")
    {
        Loop andere = quelle;
        andere.beatsPerBar = 3;
        andere.sanitize();
        Loop ziel = quelle;
        const Insertion e = insertInto(ziel, *trackFile(andere, 1), ExchangeKind::Lane, 0, 99);
        CHECK(e.converted);
        CHECK(e.newChannel);
        REQUIRE(ziel.channels.size() == 3);
        CHECK(ziel.channels[2].name == QStringLiteral("Low"));
        CHECK(ziel.channels[2].gainDb == 2.0);
        CHECK_FALSE(ziel.channels[2].an);
        REQUIRE(ziel.channels[2].clips.size() == 1);
        CHECK(ziel.channels[2].clips[0].startBar == 2);
        // 2 Takte zu 3 Schlaegen = 6 Schlaege → 2 Takte zu 4; die Noten liegen in denselben
        // Schlaegen wie in Bass des Ziels — gleicher Inhalt, also mitbenutzt
        CHECK(ziel.channels[2].clips[0].pattern == QStringLiteral("Bass"));
        CHECK(ziel.pattern.size() == quelle.pattern.size());
    }

    SUBCASE("eine Spur aus einem anderen Raster: die Noten anders, Bass_2")
    {
        Loop andere = quelle;
        andere.stepsPerBeat = 3;
        andere.sanitize();
        Loop ziel = quelle;
        const Insertion e = insertInto(ziel, *trackFile(andere, 1), ExchangeKind::Lane);
        CHECK(e.converted);
        CHECK(e.renamed == QStringList{QStringLiteral("Bass → Bass_2")});
        const Pattern* neu = ziel.findPattern(QStringLiteral("Bass_2"));
        REQUIRE(neu != nullptr);
        // Schritt 8 bei drei je Schlag = Schlag 2,67 → bei vier je Schlag Schritt 10 mit Versatz 0,67
        const auto g = std::find_if(neu->notes.begin(), neu->notes.end(), [](const Note& n) { return n.height == 43; });
        REQUIRE(g != neu->notes.end());
        CHECK(g->step == 10);
        CHECK(g->startOffset == doctest::Approx(2.0 / 3.0));
    }

    SUBCASE("zwei Muster der Datei, beide belegt: die Clips nennen je ihren neuen Namen")
    {
        Loop teil = *trackFile(quelle, 0);
        Pattern zweites = teil.pattern[0];
        zweites.name = QStringLiteral("Drums_2");
        zweites.rows[0][2] = 1.0;
        teil.pattern[0].rows[0][1] = 1.0;  // anders als Drums im Ziel
        teil.pattern.push_back(zweites);
        teil.channels[0].clips[1].pattern = QStringLiteral("Drums_2");
        teil.sanitize();
        Loop ziel = quelle;
        const Insertion e = insertInto(ziel, teil, ExchangeKind::Lane);
        CHECK(e.renamed == QStringList{QStringLiteral("Drums → Drums_2"), QStringLiteral("Drums_2 → Drums_2_2")});
        const std::vector<LoopClip> clips = clipsIn(ziel, 2);
        REQUIRE(clips.size() == 2);
        CHECK(clips[0].pattern == QStringLiteral("Drums_2"));
        CHECK(clips[1].pattern == QStringLiteral("Drums_2_2"));
        CHECK(ziel.findPattern(QStringLiteral("Drums_2"))->rows[0][1] == 1.0);
        CHECK(ziel.findPattern(QStringLiteral("Drums_2_2"))->rows[0][2] == 1.0);
    }

    SUBCASE("ohne die Gestalt seiner Art aendert sich nichts")
    {
        Loop ziel = quelle;
        CHECK(insertInto(ziel, *patternFile(quelle, QStringLiteral("Bass")), ExchangeKind::Lane).channel == -1);
        CHECK(ziel == quelle);
    }
}
