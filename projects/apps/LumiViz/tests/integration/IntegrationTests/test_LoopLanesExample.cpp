/**
 ****************************************************************************************
 * @file   test_LoopLanesExample.cpp
 * @brief  Loop, stage 28f: the example `lanes_demo` (asset/loop/make_lane_loops.py):
 *         every lane and the curve on the clip do something in it
 *         (docs/audio/Spielweisen_Konzept.md §3)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Reads the example from the repo (from the working directory, like test_LoopStringSets); without sound,
 * without a window, without an engine.
 *
 * - The file: version 12 with all fields of that version (since S144 the program writes 13;
 *   the example stays a file of version 12); the program reads and writes it without
 *   loss.
 * - The lanes: Sustain on the Keys, Expression on the Pad with a curve on the clip, Vibrato and Pitch
 *   on the Lead, Expression on the guitar, Pitch on the bass.
 * - The planning as in the program (`instrumentInfo`): the pedal holds the Keys, the Pad
 *   gets its contour in the compute core, the tones of the guitar carry Expression (28c-2b).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/ComputeCore.hpp"

#include "LoopWithoutEngine.hpp"  // bundledLoops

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
        REQUIRE_FALSE(filePath.isEmpty());  // bundled: it is in asset/Asset.cmake (*_demo)

        // --- the file: version 12 with all fields the program always writes in that version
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

        // --- every lane does something
        const auto lane = [&loop](const char* pattern, ControlLane s) -> const std::vector<LanePoint>& {
            const Pattern* m = loop.findPattern(QString::fromLatin1(pattern));
            REQUIRE(m != nullptr);
            return m->timeLanes.from(s);
        };
        // eight steps in the file (version 12); read as a line since version 19: seven jumps, 15 points (SPT-1)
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

        // --- every instrument carries the lanes it gets (SF6 a, SF7 a)
        const auto carries = [](const char* name, ControlLane s) {
            Instrument instrument;
            REQUIRE(fetchInstrument(QString::fromLatin1(name), instrument));
            return carriesLane(instrument, s);
        };
        CHECK(carries("piano", ControlLane::Sustain));
        CHECK(carries("warm_pad", ControlLane::Expression));
        CHECK(carries("lead", ControlLane::Vibrato));
        CHECK(carries("clean_guitar", ControlLane::Expression));  // through the pickup
        CHECK(carries("round_bass", ControlLane::Pitch));

        // --- the planning as in the program
        const InstrumentLookup strings = instrumentInfo();
        const Pattern* keys = loop.findPattern(QStringLiteral("Keys"));
        REQUIRE(keys != nullptr);
        CHECK(heldMs(loop, *keys, 2, 0, 0) > loop.noteMs(keys->notes.front()));  // the pedal holds
        const QStringList names = loop.soundNames(strings);
        bool guitarWithExpression = false;
        for (const QString& name : names)
            if (name.contains(QStringLiteral("clean_guitar")) && name.contains(QStringLiteral(":x"))) guitarWithExpression = true;
        CHECK(guitarWithExpression);
        const Procedure procedure = plane(loop, 44100, strings);
        CHECK_FALSE(procedure.expressions.empty());  // the Pad (and the Keys, the Lead) in the compute core
        for (const Voice& voice : procedure.voices) CHECK(voice.sound >= 0);
    }
}
