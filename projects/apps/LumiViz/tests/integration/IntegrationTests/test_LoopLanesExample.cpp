/**
 ****************************************************************************************
 * @file   test_LoopSpurenBeispiel.cpp
 * @brief  Loop, Stufe 28f: das Beispiel `lanes_demo` (asset/loop/make_spuren_loops.py)
 *         — jede Spur und die Kurve am Clip tun darin etwas
 *         (docs/audio/Spielweisen_Konzept.md §3)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Liest das Beispiel aus dem Repo (vom Arbeitsordner aus, wie test_LoopSaiten); ohne Ton,
 * ohne Fenster, ohne Engine.
 *
 * - Die Datei: Fassung 12 mit allen Feldern dieser Fassung (seit S144 schreibt das Programm 13 —
 *   das Beispiel bleibt eine Datei der Fassung 12); das Programm liest und schreibt sie ohne
 *   Verlust.
 * - Die Spuren: Sustain an den Keys, Expression am Pad mit Kurve am Clip, Vibrato und Pitch
 *   am Lead, Expression an der Gitarre, Pitch am Bass.
 * - Die Planung wie im Programm (`instrumentAuskunft`): das Pedal haelt die Keys, das Pad
 *   bekommt seinen Verlauf im Rechenkern, die Toene der Gitarre tragen Expression (28c-2b).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"

#include "LoopWithoutEngine.hpp"  // mitgelieferteLoops

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

using namespace lumi::loop;

TEST_SUITE("LoopLanesExample")
{
    TEST_CASE("Loop lanes 28f: the example lanes_demo — file; lanes; planning")
    {
        QString filePath;
        for (const QString& p : looptest::bundledLoops())
            if (QFileInfo(p).fileName() == QStringLiteral("lanes_demo.lvloop")) filePath = p;
        REQUIRE_FALSE(filePath.isEmpty());  // mitgeliefert: es steht in asset/Asset.cmake (*_demo)

        // --- die Datei: Fassung 12 mit allen Feldern, die das Programm in dieser Fassung immer schreibt
        QFile file(filePath);
        REQUIRE(file.open(QIODevice::ReadOnly));
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        CHECK(root.value(QStringLiteral("version")).toInt() == 12);
        CHECK(root.contains(QStringLiteral("limiter")));
        for (const QJsonValue m : root.value(QStringLiteral("patterns")).toArray())
            if (m.toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("instrument"))
                CHECK(m.toObject().contains(QStringLiteral("lanes")));
        for (const QJsonValue k : root.value(QStringLiteral("channels")).toArray())
        {
            CHECK(k.toObject().contains(QStringLiteral("gain")));
            for (const QJsonValue c : k.toObject().value(QStringLiteral("clips")).toArray())
                CHECK(c.toObject().contains(QStringLiteral("expression")));
        }
        Loop loop;
        QStringList report;
        REQUIRE(loadLoop(filePath, loop, &report));
        CHECK(report.isEmpty());
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString copy = folder.filePath(QStringLiteral("lanes_demo.lvloop"));
        REQUIRE(saveLoop(loop, copy));
        Loop again;
        REQUIRE(loadLoop(copy, again));
        CHECK(again == loop);

        // --- jede Spur tut etwas
        const auto lane = [&loop](const char* pattern, ControlLane s) -> const std::vector<LanePoint>& {
            const Pattern* m = loop.findPattern(QString::fromLatin1(pattern));
            REQUIRE(m != nullptr);
            return m->timeLanes.from(s);
        };
        // acht Stufen in der Datei (Fassung 12); seit Fassung 19 als Linie gelesen: sieben Spruenge, 15 Punkte (SPT-1)
        CHECK(lane("Keys", ControlLane::Sustain).size() == 15);
        CHECK_FALSE(lane("Pad", ControlLane::Expression).empty());
        CHECK_FALSE(lane("Lead", ControlLane::Vibrato).empty());
        CHECK_FALSE(lane("Lead", ControlLane::Pitch).empty());
        CHECK_FALSE(lane("Guitar", ControlLane::Expression).empty());
        CHECK_FALSE(lane("Bass", ControlLane::Pitch).empty());
        const Channel* pad = nullptr;
        for (const Channel& k : loop.channels)
            if (k.name == QStringLiteral("Pad")) pad = &k;
        REQUIRE(pad != nullptr);
        REQUIRE(pad->clips.size() == 1);
        CHECK(pad->clips.front().expression == std::vector<LanePoint>{{0.0, 0.2}, {2.0, 1.0}});

        // --- jedes Instrument traegt die Spuren, die es bekommt (SF6 a, SF7 a)
        const auto carries = [](const char* name, ControlLane s) {
            Instrument instrument;
            REQUIRE(holeInstrument(QString::fromLatin1(name), instrument));
            return carriesLane(instrument, s);
        };
        CHECK(carries("piano", ControlLane::Sustain));
        CHECK(carries("warm_pad", ControlLane::Expression));
        CHECK(carries("lead", ControlLane::Vibrato));
        CHECK(carries("clean_guitar", ControlLane::Expression));  // ueber den Tonabnehmer
        CHECK(carries("round_bass", ControlLane::Pitch));

        // --- die Planung wie im Programm
        const InstrumentLookup strings = instrumentInfo();
        const Pattern* keys = loop.findPattern(QStringLiteral("Keys"));
        REQUIRE(keys != nullptr);
        CHECK(heldMs(loop, *keys, 2, 0, 0) > loop.noteMs(keys->notes.front()));  // das Pedal haelt
        const QStringList names = loop.soundNames(strings);
        bool guitarWithExpression = false;
        for (const QString& name : names)
            if (name.contains(QStringLiteral("clean_guitar")) && name.contains(QStringLiteral(":x"))) guitarWithExpression = true;
        CHECK(guitarWithExpression);
        const Procedure procedure = plane(loop, 44100, strings);
        CHECK_FALSE(procedure.expressions.empty());  // das Pad (und die Keys, der Lead) im Rechenkern
        for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
    }
}
