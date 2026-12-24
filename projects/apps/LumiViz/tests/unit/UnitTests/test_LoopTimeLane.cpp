/**
 ****************************************************************************************
 * @file   test_LoopZeitspur.cpp
 * @brief  Loop, Stufe 28a: die Spuren ueber der Zeit in Modell und Datei
 *         (docs/audio/Spielweisen_Konzept.md §3, Entscheide Patrik S139/S140: SF5 d,
 *         SK1 a bis SK8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton, ohne Fenster, ohne Engine, ohne Dateien aus dem Repo — nur das Modell.
 *
 * - Richten: Werte in ihre Grenzen, nach der Stelle sortiert, je Stelle ein Punkt,
 *   im Muster nichts hinter dem Ende; Schalter mit Namen, je Name einer, 0 oder 1.
 * - Lesen: Stufen halten bis zum naechsten Punkt, Kurven linear, leer = Vorgabe.
 * - Die Datei: `lanes` am Instrument-Muster und `expression` am Clip stehen immer da
 *   (auch leer), Fassung 12; eine Datei ohne sie liest sich als leer; ein Schalter,
 *   den das Programm nicht kennt, bleibt stehen.
 * - Bearbeiten: *Repeat when lengthening* wiederholt die Spuren, kuerzer schneidet
 *   sie ab, ein neues Raster haelt die Stelle im Schlag; am Clip bleiben Punkte vor
 *   dem Anfang und hinter dem Ende, die linke Kante laesst die Kurve an ihrer Stelle.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/TimeLane.hpp"

#include <QJsonArray>
#include <QJsonObject>

#include <cmath>
#include <vector>

using namespace lumi::loop;

namespace
{

/// Ein Instrument-Muster „P" von `takte` Takten (4/4, 16 Schritte je Takt) mit einer
/// Note, in einem Clip ab Takt `start` mit `mal` Wiederholungen.
Loop instrumentLoop(int takte = 1, int start = 0, int mal = 1)
{
    Loop loop;
    Pattern m;
    m.name = QStringLiteral("P");
    m.art = PatternKind::Instrument;
    m.bars = takte;
    m.instrument = QStringLiteral("piano");
    m.notes = {Note{0, 4, 60}};
    loop.pattern = {m};
    loop.channels = {Channel{QStringLiteral("K"), true, {LoopClip(QStringLiteral("P"), start, mal)}}};
    loop.sanitize();
    return loop;
}

Pattern& muster(Loop& loop)
{
    return loop.pattern.front();
}

LoopClip& clip(Loop& loop)
{
    return loop.channels.front().clips.front();
}

}  // namespace

TEST_SUITE("LoopZeitspur")
{
    TEST_CASE("Loop Zeitspur 28a: richten — Grenzen, Reihenfolge, je Stelle ein Punkt, Ende des Musters, Schalter")
    {
        TimeLanes s;
        s.from(ControlLane::Sustain) = {{8.0, 1.0}, {2.5, 0.5}, {20.0, 1.0}, {2.5, 2.0}, {-1.0, 1.0}};
        s.from(ControlLane::Expression) = {{0.0, -0.3}, {4.0, 0.7}};
        s.from(ControlLane::Vibrato) = {{0.0, 250.0}};
        s.from(ControlLane::Pitch) = {{0.0, -30.0}, {1.0, 30.0}, {2.0, 0.5}};
        s.switchControl = {SwitchLane{QStringLiteral("unaCorda"), {{4.0, 0.7}, {0.0, 0.2}}},
                      SwitchLane{QStringLiteral("  "), {{0.0, 1.0}}},
                      SwitchLane{QStringLiteral("leslie"), {{1.0, 1.0}}},
                      SwitchLane{QStringLiteral("unaCorda"), {{9.0, 1.0}}},
                      SwitchLane{QStringLiteral("pedalD"), {{0.0, -0.8}, {2.0, -3.0}, {4.0, 0.4}}}};
        sanitizeTimeLanes(s, 16.0);

        // 0 … 1, sortiert; an derselben Stelle ein Sprung vom ersten zum letzten (SV2 a, SPT-1); vor 0 auf 0, ab dem
        // Ende weg
        const std::vector<LanePoint> sustain{{0.0, 1.0}, {2.5, 0.5}, {2.5, 1.0}, {8.0, 1.0}};
        CHECK(s.from(ControlLane::Sustain) == sustain);
        CHECK(s.from(ControlLane::Expression) == std::vector<LanePoint>{{0.0, 0.0}, {4.0, 0.7}});
        CHECK(s.from(ControlLane::Vibrato) == std::vector<LanePoint>{{0.0, kVibratoCentMax}});
        CHECK(s.from(ControlLane::Pitch) ==
              std::vector<LanePoint>{{0.0, -kPitchSemitonesMax}, {1.0, kPitchSemitonesMax}, {2.0, 0.5}});
        CHECK(s.from(ControlLane::Sostenuto).empty());

        // Schalter: ohne Namen weg, je Name der erste, nach dem Namen sortiert; der Wert bleibt (SR2 a, S273 — gerundet und
        // geklemmt wird beim Lesen nach dem Kern), nur ueber kSchalterMin … kSchalterMax nicht
        REQUIRE(s.switchControl.size() == 3);
        CHECK(s.switchControl[0].art == QStringLiteral("leslie"));
        CHECK(s.switchControl[1].art == QStringLiteral("pedalD"));
        CHECK(s.switchControl[1].points == std::vector<LanePoint>{{0.0, -0.8}, {2.0, -3.0}, {4.0, 0.4}});
        CHECK(s.switchControl[2].art == QStringLiteral("unaCorda"));
        CHECK(s.switchControl[2].points == std::vector<LanePoint>{{0.0, 0.2}, {4.0, 0.7}});
        TimeLanes weit;
        weit.switchControl = {SwitchLane{QStringLiteral("mute"), {{0.0, 40.0}, {2.0, -40.0}}}};
        sanitizeTimeLanes(weit, 16.0);
        CHECK(weit.switchControl.front().points == std::vector<LanePoint>{{0.0, kSwitchMax}, {2.0, kSwitchMin}});

        // hoechstens kZeitspurPunkteMax
        std::vector<LanePoint> viele;
        for (int i = 0; i < kTimeLanePointsMax + 10; ++i) viele.push_back({i * 0.01, 0.5});
        sanitizePoints(viele, 0.0, 1.0, 1000.0);
        CHECK(viele.size() == static_cast<std::size_t>(kTimeLanePointsMax));

        CHECK(TimeLanes{}.empty());
        CHECK_FALSE(s.empty());
        CHECK(laneMin(ControlLane::Pitch) == -kPitchSemitonesMax);
        // die Vorgaben (SV1 a): Pedale oben, Expression voll, Pitch 0, Vibrato wie die Schicht
        CHECK(laneDefault(ControlLane::Sostenuto) == 0.0);
        CHECK(laneDefault(ControlLane::Expression) == 1.0);
        CHECK(laneDefault(ControlLane::Pitch) == 0.0);
        CHECK(laneDefault(ControlLane::Vibrato) == kVibratoOfLayer);
    }

    TEST_CASE("Loop Zeitspur SPT-1: richten — hoechstens zwei Punkte je Stelle, gleiche Werte einer, Schalter einer")
    {
        std::vector<LanePoint> linie{{4.0, 0.2}, {4.0, 0.5}, {4.0, 0.9}, {6.0, 0.3}, {6.0, 0.3}};
        sanitizePoints(linie, 0.0, 1.0, 16.0);
        CHECK(linie == std::vector<LanePoint>{{4.0, 0.2}, {4.0, 0.9}, {6.0, 0.3}});  // drei an 4: der erste und der letzte
        std::vector<LanePoint> stufe{{4.0, 0.0}, {4.0, 1.0}};
        sanitizePoints(stufe, -1.0, 1.0, 16.0, LaneKind::Step);
        CHECK(stufe == std::vector<LanePoint>{{4.0, 1.0}});  // SPT1-1 a: ein Schalter kennt keinen Sprung, der spaetere gilt
    }

    TEST_CASE("Loop Zeitspur 28a: lesen — Stufen halten, Kurven linear, leer ist die Vorgabe")
    {
        const std::vector<LanePoint> pedal{{2.0, 1.0}, {6.0, 0.5}, {10.0, 0.0}};
        CHECK(levelAt(pedal, 0.0) == 0.0);  // vor dem ersten: oben
        CHECK(levelAt(pedal, 2.0) == 1.0);
        CHECK(levelAt(pedal, 5.99) == 1.0);
        CHECK(levelAt(pedal, 6.0) == 0.5);  // das halbe Pedal
        CHECK(levelAt(pedal, 12.0) == 0.0);
        CHECK(levelAt({}, 3.0) == 0.0);

        const std::vector<LanePoint> kurve{{4.0, 0.2}, {8.0, 0.6}};
        CHECK(curveAt(kurve, 0.0, 1.0) == 1.0);  // vor dem ersten: die Vorgabe (SV1 a, SPT-1)
        CHECK(curveAt(kurve, 3.99, 1.0) == 1.0);
        CHECK(curveAt(kurve, 4.0, 1.0) == doctest::Approx(0.2));
        CHECK(curveAt(kurve, 6.0, 1.0) == doctest::Approx(0.4));
        CHECK(curveAt(kurve, 20.0, 1.0) == doctest::Approx(0.6));
        CHECK(curveAt({}, 3.0, 1.0) == 1.0);  // leer: die Vorgabe

        // ein Sprung (SV2 a): davor der erste Wert, an der Stelle und danach der zweite
        const std::vector<LanePoint> sprung{{0.0, 0.0}, {4.0, 0.4}, {4.0, 1.0}, {8.0, 0.0}};
        CHECK(curveAt(sprung, 2.0, 1.0) == doctest::Approx(0.2));
        CHECK(curveAt(sprung, std::nextafter(4.0, 0.0), 1.0) == doctest::Approx(0.4));
        CHECK(curveAt(sprung, 4.0, 1.0) == doctest::Approx(1.0));
        CHECK(curveAt(sprung, 6.0, 1.0) == doctest::Approx(0.5));
    }

    TEST_CASE("Loop Zeitspur SPT-1: Dateien vor Fassung 19 klingen gleich — Pedale als Spruenge, Kurven mit Anfang")
    {
        // so lag es in Fassung 18: Pedale als Stufen, Kurven mit dem ersten Wert davor
        Loop alt = instrumentLoop(2, 0, 2);
        TimeLanes& z = muster(alt).timeLanes;
        z.from(ControlLane::Sustain) = {{2.0, 1.0}, {10.0, 0.0}, {14.0, 0.0}, {20.0, 1.0}};
        z.from(ControlLane::Sostenuto) = {{0.0, 1.0}, {8.0, 0.4}};
        z.from(ControlLane::Expression) = {{4.0, 0.5}, {12.0, 0.9}};
        z.from(ControlLane::Vibrato) = {{6.0, 20.0}};
        z.from(ControlLane::Pitch) = {{0.0, 1.0}, {16.0, -2.0}};
        z.switchControl = {SwitchLane{QStringLiteral("unaCorda"), {{3.0, 1.0}, {9.0, 0.0}}}};
        clip(alt).expression = {{1.0, 0.25}, {3.0, 0.75}};
        const TimeLanes vorher = z;
        const std::vector<LanePoint> clipVorher = clip(alt).expression;
        QJsonObject json = alsJson(alt);
        json[QStringLiteral("version")] = 18;
        Loop neu;
        REQUIRE(fromJson(json, neu));
        const TimeLanes& n = muster(neu).timeLanes;

        // Pedale: an jedem Wechsel ein Sprung; derselbe Wert an jeder Stelle (bis 18 eine Stufe mit 0 davor)
        CHECK(n.from(ControlLane::Sustain) ==
              std::vector<LanePoint>{{2.0, 1.0}, {10.0, 1.0}, {10.0, 0.0}, {14.0, 0.0}, {20.0, 0.0}, {20.0, 1.0}});
        for (const ControlLane pedal : {ControlLane::Sustain, ControlLane::Sostenuto})
            for (double x = 0.0; x < 32.0; x += 0.25)
            {
                CAPTURE(x);
                CHECK(curveAt(n.from(pedal), x, 0.0) == levelAt(vorher.from(pedal), x));
            }
        // Kurven: ein Punkt am Anfang mit dem ersten Wert; bis 18 galt dort der erste Wert
        CHECK(n.from(ControlLane::Expression).front() == LanePoint{0.0, 0.5});
        CHECK(n.from(ControlLane::Vibrato) == std::vector<LanePoint>{{0.0, 20.0}, {6.0, 20.0}});
        CHECK(n.from(ControlLane::Pitch) == vorher.from(ControlLane::Pitch));  // der erste lag schon am Anfang
        CHECK(clip(neu).expression == std::vector<LanePoint>{{0.0, 0.25}, {1.0, 0.25}, {3.0, 0.75}});
        for (double x = 0.0; x < 32.0; x += 0.25)
        {
            CAPTURE(x);
            const auto alterWert = [](const std::vector<LanePoint>& p, double s) { return s < p.front().position ? p.front().value : curveAt(p, s, 0.0); };
            CHECK(curveAt(n.from(ControlLane::Expression), x, 1.0) == doctest::Approx(alterWert(vorher.from(ControlLane::Expression), x)));
            CHECK(curveAt(n.from(ControlLane::Vibrato), x, kVibratoOfLayer) == doctest::Approx(alterWert(vorher.from(ControlLane::Vibrato), x)));
            CHECK(curveAt(clip(neu).expression, x / 16.0, 1.0) == doctest::Approx(alterWert(clipVorher, x / 16.0)));
        }
        // Schalter bleiben Stufen (SPT1-1 a)
        CHECK(n.switchControl == vorher.switchControl);

        // eine Datei der Fassung 19 wird nicht umgestellt: vor dem ersten Punkt gilt die Vorgabe
        Loop jetzt;
        REQUIRE(fromJson(alsJson(alt), jetzt));
        CHECK(muster(jetzt).timeLanes == vorher);
        CHECK(alsJson(jetzt).value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
    }

    TEST_CASE("Loop Zeitspur 28a: die Datei — lanes und expression immer, Fassung 12, alte Dateien, fremde Schalter")
    {
        // leer: die Felder stehen trotzdem da (Memory „Datei-Felder immer schreiben")
        const QJsonObject leer = alsJson(instrumentLoop());
        CHECK(leer.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // seit S265: 19 (Linien mit Spruengen)
        const QJsonObject lanes =
            leer.value(QStringLiteral("patterns")).toArray().at(0).toObject().value(QStringLiteral("lanes")).toObject();
        for (const char* name : {"sustain", "sostenuto", "expression", "vibrato", "pitch"})
        {
            CAPTURE(name);
            REQUIRE(lanes.value(QLatin1String(name)).isArray());
            CHECK(lanes.value(QLatin1String(name)).toArray().isEmpty());
        }
        CHECK(lanes.value(QStringLiteral("switches")).isObject());
        const QJsonObject c = leer.value(QStringLiteral("channels")).toArray().at(0).toObject()
                                  .value(QStringLiteral("clips")).toArray().at(0).toObject();
        REQUIRE(c.value(QStringLiteral("expression")).isArray());

        // hin und zurueck, mit Bruchteilen, einem fremden Schalter und Punkten hinter dem Clip
        Loop voll = instrumentLoop(2, 0, 2);
        TimeLanes& z = muster(voll).timeLanes;
        z.from(ControlLane::Sustain) = {{0.25, 1.0}, {15.5, 0.0}, {16.25, 0.5}};
        z.from(ControlLane::Sostenuto) = {{4.0, 1.0}};
        z.from(ControlLane::Expression) = {{0.0, 0.3}, {31.0, 1.0}};
        z.from(ControlLane::Vibrato) = {{8.0, 0.0}, {12.0, 35.0}};
        z.from(ControlLane::Pitch) = {{28.0, 0.0}, {31.75, -12.5}};
        z.switchControl = {SwitchLane{QStringLiteral("someFutureSwitch"), {{2.0, 1.0}}}};
        clip(voll).expression = {{-1.0, 0.1}, {0.0, 0.2}, {3.5, 1.0}, {9.0, 0.4}};  // der Clip ist 4 Takte lang
        voll.sanitize();
        Loop gelesen;
        REQUIRE(fromJson(alsJson(voll), gelesen));
        CHECK(gelesen == voll);
        CHECK(clip(gelesen).expression.size() == 4);  // vor dem Anfang und hinter dem Ende bleiben
        REQUIRE(muster(gelesen).timeLanes.switchControl.size() == 1);
        CHECK(muster(gelesen).timeLanes.switchControl.front().art == QStringLiteral("someFutureSwitch"));

        // eine Datei der Fassung 11 (ohne die Felder) liest sich als leer
        QJsonObject alt = alsJson(voll);
        alt[QStringLiteral("version")] = 11;
        QJsonArray muster11 = alt.value(QStringLiteral("patterns")).toArray();
        QJsonObject m11 = muster11.at(0).toObject();
        m11.remove(QStringLiteral("lanes"));
        muster11[0] = m11;
        alt[QStringLiteral("patterns")] = muster11;
        QJsonArray kanaele11 = alt.value(QStringLiteral("channels")).toArray();
        QJsonObject k11 = kanaele11.at(0).toObject();
        QJsonArray clips11 = k11.value(QStringLiteral("clips")).toArray();
        QJsonObject c11 = clips11.at(0).toObject();
        c11.remove(QStringLiteral("expression"));
        clips11[0] = c11;
        k11[QStringLiteral("clips")] = clips11;
        kanaele11[0] = k11;
        alt[QStringLiteral("channels")] = kanaele11;
        Loop alter;
        REQUIRE(fromJson(alt, alter));
        CHECK(muster(alter).timeLanes.empty());
        CHECK(clip(alter).expression.empty());

        // ein Drumkit-Muster traegt keine Spuren — auch wenn jemand sie setzt
        Loop drums;
        Pattern d;
        d.name = QStringLiteral("D");
        d.bars = 1;
        d.lanes = {Track(QStringLiteral("Kick"), QStringLiteral("kit:kick"))};
        d.timeLanes.from(ControlLane::Sustain) = {{0.0, 1.0}};
        drums.pattern = {d};
        drums.sanitize();
        CHECK(drums.pattern.front().timeLanes.empty());
        CHECK_FALSE(alsJson(drums).value(QStringLiteral("patterns")).toArray().at(0).toObject().contains(QStringLiteral("lanes")));
    }

    TEST_CASE("Loop Zeitspur 28a: bearbeiten — Repeat when lengthening, kuerzer, Raster, linke Kante des Clips")
    {
        // aus einem Takt zwei: die Spuren wiederholen sich mit den Noten
        Loop loop = instrumentLoop(1);
        muster(loop).timeLanes.from(ControlLane::Sustain) = {{0.5, 1.0}, {12.0, 0.0}};
        muster(loop).timeLanes.switchControl = {SwitchLane{QStringLiteral("unaCorda"), {{4.0, 1.0}}}};
        loop.sanitize();
        REQUIRE(setPatternBars(loop, QStringLiteral("P"), 2, true));
        CHECK(muster(loop).timeLanes.from(ControlLane::Sustain) ==
              std::vector<LanePoint>{{0.5, 1.0}, {12.0, 0.0}, {16.5, 1.0}, {28.0, 0.0}});
        CHECK(muster(loop).timeLanes.switchControl.front().points == std::vector<LanePoint>{{4.0, 1.0}, {20.0, 1.0}});
        CHECK(muster(loop).notes.size() == 2);

        // ohne Wiederholen bleiben die neuen Takte leer; kuerzer schneidet ab
        Loop ohne = instrumentLoop(1);
        muster(ohne).timeLanes.from(ControlLane::Expression) = {{2.0, 0.5}};
        ohne.sanitize();
        REQUIRE(setPatternBars(ohne, QStringLiteral("P"), 2, false));
        CHECK(muster(ohne).timeLanes.from(ControlLane::Expression) == std::vector<LanePoint>{{2.0, 0.5}});
        REQUIRE(setPatternBars(loop, QStringLiteral("P"), 1, false));
        CHECK(muster(loop).timeLanes.from(ControlLane::Sustain) == std::vector<LanePoint>{{0.5, 1.0}, {12.0, 0.0}});

        // ein neues Raster: 4 Schritte je Schlag -> 3; die Stelle im Schlag bleibt, auch zwischen Schritten
        Loop raster = instrumentLoop(1);
        muster(raster).timeLanes.from(ControlLane::Pitch) = {{2.0, 1.0}, {5.0, 2.0}, {14.0, 3.0}};
        raster.sanitize();
        REQUIRE(setGrid(raster, 4, 3));
        CHECK(muster(raster).timeLanes.from(ControlLane::Pitch) ==
              std::vector<LanePoint>{{1.5, 1.0}, {3.75, 2.0}, {10.5, 3.0}});
        // 4/4 -> 3/4: ein Punkt im vierten Schlag geht
        REQUIRE(setGrid(raster, 3, 3));
        CHECK(muster(raster).timeLanes.from(ControlLane::Pitch) == std::vector<LanePoint>{{1.5, 1.0}, {3.75, 2.0}});

        // die linke Kante eines Clips: die Kurve bleibt an ihrer Stelle im Arrangement
        Loop kante = instrumentLoop(1, 4, 2);  // Takt 4 bis 6
        clip(kante).expression = {{0.0, 0.2}, {2.0, 1.0}};
        kante.sanitize();
        REQUIRE(setStart(kante, 0, 0, 2) == 0);  // jetzt Takt 2 bis 6
        CHECK(clip(kante).startBar == 2);
        CHECK(clip(kante).expression == std::vector<LanePoint>{{2.0, 0.2}, {4.0, 1.0}});
        REQUIRE(setStart(kante, 0, 0, 5) == 0);  // jetzt Takt 5 bis 6
        CHECK(clip(kante).startBar == 5);
        CHECK(clip(kante).expression == std::vector<LanePoint>{{-1.0, 0.2}, {1.0, 1.0}});  // davor bleibt
        kante.sanitize();
        CHECK(clip(kante).expression.size() == 2);
    }
}
