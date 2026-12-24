/**
 * @file test_LoopEffectsSwitch.cpp
 * @brief Loop, S124: the switch for the effects per clip (decision Patrik E1 a) —
 *        the reference clip of the editors, Play pattern with effects, FX, the dimmed
 *        marker, version 7 of the `.lvloop`
 *
 * Without sound and without a shown window. `LUMIVIZ_FX_SCHALTER_BILD=<datei.png>`
 * stores an image of the bar ruler: one clip with effects on, one off.
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/ClipEffectWindow.hpp"
#include "loop/DrumEditor.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/BarRuler.hpp"

#include <QApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QPushButton>

using namespace lumi::loop;

namespace
{

/// "Grund" (4 bars) in Drums at bar 1 (with echo) and bar 5 (without effects), in Perc at bar 9 (with reverb).
Loop probe()
{
    Loop loop;
    Pattern reason;
    reason.name = QStringLiteral("Grund");
    reason.bars = 4;
    reason.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    reason.rows = {std::vector<double>(64, 0.0)};
    reason.rows[0][0] = 1.0;
    loop.pattern = {reason};
    const ClipEffects echo{{ClipEcho{true, EchoTime::Quarter, 0.5, 0.2, 0.4}}};
    const ClipEffects hall{{ClipHall{true, 0.5, 2.0, 0.4, 0.3}}};
    loop.channels = {{QStringLiteral("Drums"), true, {LoopClip{QStringLiteral("Grund"), 0, 1, echo}, LoopClip{QStringLiteral("Grund"), 4, 1}}},
                    {QStringLiteral("Perc"), true, {LoopClip{QStringLiteral("Grund"), 8, 1, hall}}}};
    loop.sanitize();
    return loop;
}

const LoopClip& clipAt(const Loop& loop, ClipPlace place)
{
    return loop.channels[static_cast<std::size_t>(place.channel)].clips[static_cast<std::size_t>(findClip(loop, place))];
}

}  // namespace

TEST_SUITE("LoopEffectsSwitch")
{
    TEST_CASE("Loop FX switch: reference clip; switch; loop core; file; solo version (E1 a)")
    {
        Loop loop = probe();
        // --- the reference clip: the marked one if it plays the pattern — otherwise the first
        CHECK(referenceClip(loop, QStringLiteral("Grund"), std::nullopt) == ClipPlace{0, 0});
        CHECK(referenceClip(loop, QStringLiteral("Grund"), ClipPlace{1, 8}) == ClipPlace{1, 8});
        CHECK(referenceClip(loop, QStringLiteral("Grund"), ClipPlace{0, 99}) == ClipPlace{0, 0});  // does not exist
        CHECK_FALSE(referenceClip(loop, QStringLiteral("Gibt es nicht"), std::nullopt).has_value());
        CHECK(clipText(loop, {1, 8}) == QStringLiteral("Perc, bar 9"));

        // --- the switch: off = dry, the chain stays
        CHECK(plane(loop, 48000).buses.size() == 2u);
        REQUIRE(setEffectsOn(loop, {0, 0}, false));
        CHECK_FALSE(setEffectsOn(loop, {0, 0}, false));  // was already set that way
        CHECK_FALSE(setEffectsOn(loop, {0, 99}, true));   // does not exist
        CHECK_FALSE(clipAt(loop, {0, 0}).effectsOn);
        CHECK_FALSE(clipAt(loop, {0, 0}).effectsActive());
        CHECK(clipAt(loop, {0, 0}).effects.anyOn());     // the chain is still there
        CHECK(plane(loop, 48000).buses.size() == 1u);       // only the reverb in Perc

        // --- the file: version 7, `fxOn` only at the clip switched off
        const QJsonObject json = asJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // fxOn since 7; the latest one is written
        const QJsonArray drums = json.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("clips")).toArray();
        CHECK(drums.at(0).toObject().value(QStringLiteral("fxOn")) == QJsonValue(false));
        CHECK_FALSE(drums.at(1).toObject().contains(QStringLiteral("fxOn")));
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == loop);

        // --- Play pattern: the solo loop carries the effects and the switch of the reference clip
        const Loop withoutMarker = soloVersion(loop, QStringLiteral("Grund"), std::nullopt);
        REQUIRE(withoutMarker.channels.size() == 1u);
        REQUIRE(withoutMarker.channels[0].clips.size() == 1u);
        CHECK(withoutMarker.channels[0].clips[0].effects == clipAt(loop, {0, 0}).effects);
        CHECK_FALSE(withoutMarker.channels[0].clips[0].effectsOn);
        const Loop withPerc = soloVersion(loop, QStringLiteral("Grund"), ClipPlace{1, 8});
        CHECK(withPerc.channels[0].clips[0].effects == clipAt(loop, {1, 8}).effects);
        CHECK(withPerc.channels[0].clips[0].effectsOn);
        CHECK(plane(withPerc, 48000).buses.size() == 1u);
        const Loop withoutEffects = soloVersion(loop, QStringLiteral("Grund"), ClipPlace{0, 4});
        CHECK(withoutEffects.channels[0].clips[0].effects.series.empty());
    }

    TEST_CASE("Loop FX switch: button FX in the editors; check mark in the window Clip effects; dimmed marker (E1 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        // --- drum editor: FX applies to the reference clip
        DrumEditor editor;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& freshOutput, const QString& what) {
            mostRecent = what;
            editor.setLoop(freshOutput);
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        auto* fx = editor.findChild<QPushButton*>(QStringLiteral("drumFx"));
        REQUIRE(fx != nullptr);
        CHECK(editor.referenceClip() == ClipPlace{0, 0});
        CHECK(fx->isEnabled());
        CHECK(fx->isChecked());
        CHECK(fx->toolTip().contains(QStringLiteral("Drums, bar 1")));
        REQUIRE(editor.setEffectsOn(false));
        CHECK(mostRecent == QStringLiteral("Effects off"));
        CHECK_FALSE(clipAt(editor.loop(), {0, 0}).effectsOn);
        CHECK_FALSE(fx->isChecked());
        CHECK(fx->toolTip().contains(QStringLiteral(": off")));
        // a different clip of the same base marked: it is the reference clip
        editor.setMarkedClip(ClipPlace{1, 8});
        CHECK(editor.referenceClip() == ClipPlace{1, 8});
        CHECK(fx->isChecked());
        // one without effects: FX is gray
        editor.setMarkedClip(ClipPlace{0, 4});
        CHECK_FALSE(fx->isEnabled());
        CHECK(fx->toolTip().contains(QStringLiteral("none")));
        CHECK_FALSE(editor.setEffectsOn(true));  // nothing to switch: the switch is already on

        // --- instrument editor: the same button
        InstrumentEditor instrument;
        CHECK(instrument.findChild<QPushButton*>(QStringLiteral("instrumentFx")) != nullptr);

        // --- Clip effects: the check box Effects on for all marked clips, partial if they differ
        Loop loop = editor.loop();  // Drums bar 1 off, Perc bar 9 on
        ClipEffectWindow window;
        QObject::connect(&window, &ClipEffectWindow::edited, &window, [&](const Loop& freshOutput, const QString& what) {
            mostRecent = what;
            loop = freshOutput;
        });
        window.showState(loop, {{0, 0}, {1, 8}});
        CHECK(window.effectsOnState() == Qt::PartiallyChecked);
        REQUIRE(window.setEffectsOn(true));
        CHECK(mostRecent == QStringLiteral("Effects on"));
        CHECK(clipAt(loop, {0, 0}).effectsOn);
        CHECK(window.effectsOnState() == Qt::Checked);

        // `LUMIVIZ_FX_SCHALTER_BILD=<datei.png>`: the bar ruler with one bright and one dimmed marker fx
        if (const QString image = qEnvironmentVariable("LUMIVIZ_FX_SCHALTER_BILD"); !image.isEmpty())
        {
            Loop two = probe();
            (void)setEffectsOn(two, {1, 8}, false);
            BarRuler axis;
            axis.resize(900, 200);
            axis.setLoop(two, true);
            CHECK(axis.grab().save(image));
        }
    }
}
