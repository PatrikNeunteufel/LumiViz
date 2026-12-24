/**
 * @file test_LoopSwingOffset.cpp
 * @brief Loop, stage 15a: grid and swing in the header of the Loop panel, the swing offset per
 *        pattern (docs/audio/Loop_Konzept.md §4p; decisions Patrik RS1 a, RS1-1 a,
 *        sketch SK15a-1 a, S168)
 *
 * - The file (version 15): `swingOffset` on every pattern, always written; if it is missing,
 *   0 applies. `sanitize` clamps to −1 … 1.
 * - `swingOf`: loop swing + offset clamped to 0 … 1, without an offset exactly the swing of the loop.
 * - The compute core delays every second step by the swing **of its pattern**, for
 *   drum steps and notes; a pattern with offset 0 plays bit for bit as before.
 * - The panel: *Beats per bar*, *Steps per beat* and *Swing* next to BPM, with undo.
 * - The instrument editor: the row with grid and swing offset as in the drum editor
 *   (there in test_LoopDrumEditor.cpp).
 *
 * Without sound and without a window. At 44100 Hz, 120 BPM and four steps per beat a
 * step is 5512.5 samples long.
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/GridRow.hpp"
#include "loop/ComputeCore.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QSettings>
#include <QSpinBox>

#include <cstdint>
#include <memory>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

/// Two drum patterns in two channels, one track each with strikes on the first four
/// steps; `offset` on pattern B.
Loop twoDrums(double swing, double offset)
{
    Loop loop;
    loop.loudness = 1.0;
    loop.beatsPerBar = 1;
    loop.swing = swing;
    Pattern a;
    a.name = QStringLiteral("A");
    a.lanes = {{QStringLiteral("X"), QStringLiteral("a.wav"), 1.0, 0.0, false}};
    a.rows = {{1, 1, 1, 1}};
    Pattern b = a;
    b.name = QStringLiteral("B");
    b.lanes[0].sound = QStringLiteral("b.wav");
    b.swingOffset = offset;
    loop.pattern = {a, b};
    loop.channels = {{QStringLiteral("K1"), true, {{QStringLiteral("A"), 0, 1}}},
                    {QStringLiteral("K2"), true, {{QStringLiteral("B"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

/// The strikes of the voice that plays `sound`.
const std::vector<Strike>& strikesOf(const Procedure& procedure, const QString& sound)
{
    const int nr = static_cast<int>(procedure.soundNames.indexOf(sound));
    REQUIRE(nr >= 0);
    for (const Voice& s : procedure.voices)
        if (s.sound == nr) return s.strikes;
    FAIL("no voice for " << sound.toStdString());
    static const std::vector<Strike> kEmpty;
    return kEmpty;
}

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopSwingOffset"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

}  // namespace

TEST_SUITE("LoopSwingOffset")
{
    TEST_CASE("Loop Swing offset 15a: file; limits and swingOf")
    {
        Loop loop = twoDrums(0.3, -0.1);

        SUBCASE("always written since version 15 and read again")
        {
            const QJsonObject json = asJson(loop);
            CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);
            const QJsonArray pattern = json.value(QStringLiteral("patterns")).toArray();
            REQUIRE(pattern.size() == 2);
            CHECK(pattern[0].toObject().contains(QStringLiteral("swingOffset")));  // 0 is written too
            CHECK(pattern[0].toObject().value(QStringLiteral("swingOffset")).toDouble() == 0.0);
            CHECK(pattern[1].toObject().value(QStringLiteral("swingOffset")).toDouble() == doctest::Approx(-0.1));
            QStringList report;
            Loop back;
            REQUIRE(fromJson(json, back, {}, &report));
            CHECK(back == loop);
        }
        SUBCASE("if the field is missing (up to version 14): as the loop")
        {
            QJsonObject json = asJson(loop);
            json[QStringLiteral("version")] = 14;
            QJsonArray pattern = json.value(QStringLiteral("patterns")).toArray();
            for (qsizetype i = 0; i < pattern.size(); ++i)
            {
                QJsonObject m = pattern[i].toObject();
                m.remove(QStringLiteral("swingOffset"));
                pattern[i] = m;
            }
            json[QStringLiteral("patterns")] = pattern;
            Loop old;
            REQUIRE(fromJson(json, old));
            CHECK(old.pattern[1].swingOffset == 0.0);
        }
        SUBCASE("sanitize limits to −1 … 1")
        {
            loop.pattern[0].swingOffset = 3.0;
            loop.pattern[1].swingOffset = -7.0;
            loop.sanitize();
            CHECK(loop.pattern[0].swingOffset == 1.0);
            CHECK(loop.pattern[1].swingOffset == -1.0);
        }
        SUBCASE("swingOf: loop + offset to 0 … 1; without an offset exactly the loop")
        {
            CHECK(swingOf(loop, loop.pattern[0]) == loop.swing);
            CHECK(swingOf(loop, loop.pattern[1]) == doctest::Approx(0.2));
            loop.pattern[1].swingOffset = -0.5;
            CHECK(swingOf(loop, loop.pattern[1]) == 0.0);
            loop.pattern[1].swingOffset = 0.9;
            CHECK(swingOf(loop, loop.pattern[1]) == 1.0);
            loop.swing = 0.0;  // a straight loop, a pattern swings all the same
            loop.pattern[1].swingOffset = 0.3;
            CHECK(swingOf(loop, loop.pattern[1]) == doctest::Approx(0.3));
        }
        SUBCASE("setSwingOffset: limited; and false without a change or a pattern")
        {
            CHECK(setSwingOffset(loop, QStringLiteral("A"), 2.0));
            CHECK(loop.pattern[0].swingOffset == 1.0);
            CHECK_FALSE(setSwingOffset(loop, QStringLiteral("A"), 1.0));
            CHECK_FALSE(setSwingOffset(loop, QStringLiteral("gibt es nicht"), 0.2));
        }
    }

    TEST_CASE("Loop Swing offset 15a: the loop core swings per pattern")
    {
        SUBCASE("Drum steps: A with the swing of the loop; B with loop + offset")
        {
            const Procedure procedure = plane(twoDrums(0.5, 0.5), kRate);
            const std::vector<Strike>& a = strikesOf(procedure, QStringLiteral("a.wav"));
            const std::vector<Strike>& b = strikesOf(procedure, QStringLiteral("b.wav"));
            REQUIRE(a.size() == 4u);
            REQUIRE(b.size() == 4u);
            CHECK(a[1].frame == 6891);   // swing 0.5: 1.25 steps = 6890.625
            CHECK(b[1].frame == 8269);   // swing 1.0: 1.5 steps = 8268.75
            CHECK(a[2].frame == 11025);  // the third one stays, in both
            CHECK(b[2].frame == 11025);
        }
        SUBCASE("an offset that would lead below 0 plays straight")
        {
            const Procedure procedure = plane(twoDrums(0.2, -0.6), kRate);
            CHECK(strikesOf(procedure, QStringLiteral("b.wav"))[1].frame == 5513);  // 5512.5 rounded
        }
        SUBCASE("Offset 0: bit for bit as without the field")
        {
            const Loop with = twoDrums(0.3, 0.0);
            Loop without = with;
            for (Pattern& m : without.pattern) m.swingOffset = 0.0;
            const Procedure x = plane(with, kRate);
            const Procedure y = plane(without, kRate);
            REQUIRE(x.voices.size() == y.voices.size());
            for (std::size_t i = 0; i < x.voices.size(); ++i)
            {
                REQUIRE(x.voices[i].strikes.size() == y.voices[i].strikes.size());
                for (std::size_t k = 0; k < x.voices[i].strikes.size(); ++k)
                    CHECK(x.voices[i].strikes[k].frame == y.voices[i].strikes[k].frame);
            }
        }
        SUBCASE("Notes of an instrument pattern")
        {
            Loop loop;
            loop.loudness = 1.0;
            loop.beatsPerBar = 1;
            loop.swing = 0.0;
            Pattern mel;
            mel.name = QStringLiteral("Mel");
            mel.kind = PatternKind::Instrument;
            mel.instrument = QStringLiteral("piano");
            mel.notes = {Note{0, 1, 60, 1.0}, Note{1, 1, 60, 1.0}};
            mel.swingOffset = 1.0;  // a straight loop, the pattern swings fully
            loop.pattern = {mel};
            loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("Mel"), 0, 1}}}};
            loop.sanitize();
            const Procedure procedure = plane(loop, kRate);
            REQUIRE(procedure.voices.size() == 1u);  // the same tone twice: one voice
            const std::vector<Strike>& s = procedure.voices[0].strikes;
            REQUIRE(s.size() == 2u);
            CHECK(s[0].frame == 0);
            CHECK(s[1].frame == 8269);  // 1.5 steps
        }
    }

    TEST_CASE("Loop Swing offset 15a: grid and swing in the header of the panel; the row in the instrument editor")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        SUBCASE("Panel: the three fields beside BPM with Undo")
        {
            ServiceContainer services;
            services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
            ICommandBus* bus = services.tryResolve<ICommandBus>();
            REQUIRE(bus != nullptr);
            LoopPanel panel(services);  // not shown: no window
            auto* beats = panel.findChild<QSpinBox*>(QStringLiteral("loopBeats"));
            auto* perBeat = panel.findChild<QSpinBox*>(QStringLiteral("loopStepsPerBeat"));
            auto* swing = panel.findChild<QDoubleSpinBox*>(QStringLiteral("loopSwing"));
            REQUIRE(beats != nullptr);
            REQUIRE(perBeat != nullptr);
            REQUIRE(swing != nullptr);
            CHECK_FALSE(beats->isEnabled());  // without a loop
            CHECK_FALSE(swing->isEnabled());

            panel.fresh();
            CHECK(beats->isEnabled());
            CHECK(beats->value() == 4);
            CHECK(perBeat->value() == 4);
            CHECK(swing->value() == 0.0);

            beats->setValue(3);
            CHECK(panel.loop().beatsPerBar == 3);
            CHECK(bus->undoDescription() == "Change grid");
            perBeat->setValue(3);
            CHECK(panel.loop().stepsPerBeat == 3);
            swing->setValue(40.0);
            CHECK(panel.loop().swing == doctest::Approx(0.4));
            CHECK(bus->undoDescription() == "Change swing");
            panel.setSwing(0.4);  // the same value: no undo step
            CHECK(bus->undoDescription() == "Change swing");

            REQUIRE(bus->undo());
            CHECK(panel.loop().swing == 0.0);
            CHECK(swing->value() == 0.0);  // the field follows the undo
            REQUIRE(bus->undo());
            CHECK(perBeat->value() == 4);
            REQUIRE(bus->undo());
            CHECK(beats->value() == 4);
        }

        SUBCASE("Instrument editor: grid as text; Swing offset with \"plays\"")
        {
            Loop loop;
            loop.swing = 0.2;
            Pattern mel;
            mel.name = QStringLiteral("Mel");
            mel.kind = PatternKind::Instrument;
            mel.instrument = QStringLiteral("piano");
            loop.pattern = {mel};
            loop.channels = {{QStringLiteral("K"), true, {{QStringLiteral("Mel"), 0, 1}}}};
            loop.sanitize();

            InstrumentEditor editor;  // not shown: no window
            QString mostRecent;
            QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
                mostRecent = what;
                editor.setLoop(fresh);  // like the panel: the version comes back
            });
            REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
            GridRow* row = editor.gridRow();
            REQUIRE(row != nullptr);
            auto* offset = editor.findChild<QDoubleSpinBox*>(QStringLiteral("instrumentSwingOffset"));
            REQUIRE(offset != nullptr);
            CHECK(row->gridText() == QStringLiteral("Grid of the loop: 4 beats per bar · 4 steps per beat · swing 20 %"));
            CHECK(row->playsText() == QStringLiteral("plays 20 %"));
            offset->setValue(-15.0);
            CHECK(mostRecent == QStringLiteral("Change swing offset"));
            CHECK(editor.loop().findPattern(QStringLiteral("Mel"))->swingOffset == doctest::Approx(-0.15));
            CHECK(row->playsText() == QStringLiteral("plays 5 %"));
        }
    }
}
