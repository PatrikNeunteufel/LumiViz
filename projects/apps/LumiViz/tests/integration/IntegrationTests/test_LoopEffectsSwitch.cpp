/**
 * @file test_LoopEffekteSchalter.cpp
 * @brief Loop, S124: der Schalter der Effekte je Clip (Entscheid Patrik E1 a) —
 *        der Bezugsclip der Editoren, Play pattern mit Effekten, FX, die matte
 *        Marke, Fassung 7 der `.lvloop`
 *
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_FX_SCHALTER_BILD=<datei.png>`
 * legt ein Bild der Taktachse ab: ein Clip mit Effekten an, einer aus.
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

/// „Grund" (4 Takte) in Drums bei Takt 1 (mit Echo) und Takt 5 (ohne Effekte), in Perc bei Takt 9 (mit Hall).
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
        // --- der Bezugsclip: der markierte, wenn er das Muster spielt — sonst der erste
        CHECK(referenceClip(loop, QStringLiteral("Grund"), std::nullopt) == ClipPlace{0, 0});
        CHECK(referenceClip(loop, QStringLiteral("Grund"), ClipPlace{1, 8}) == ClipPlace{1, 8});
        CHECK(referenceClip(loop, QStringLiteral("Grund"), ClipPlace{0, 99}) == ClipPlace{0, 0});  // gibt es nicht
        CHECK_FALSE(referenceClip(loop, QStringLiteral("Gibt es nicht"), std::nullopt).has_value());
        CHECK(clipText(loop, {1, 8}) == QStringLiteral("Perc, bar 9"));

        // --- der Schalter: aus = trocken, die Reihe bleibt
        CHECK(plane(loop, 48000).buses.size() == 2u);
        REQUIRE(setEffectsOn(loop, {0, 0}, false));
        CHECK_FALSE(setEffectsOn(loop, {0, 0}, false));  // stand schon so
        CHECK_FALSE(setEffectsOn(loop, {0, 99}, true));   // gibt es nicht
        CHECK_FALSE(clipAt(loop, {0, 0}).effectsOn);
        CHECK_FALSE(clipAt(loop, {0, 0}).effectsActive());
        CHECK(clipAt(loop, {0, 0}).effects.anyOn());     // die Reihe ist noch da
        CHECK(plane(loop, 48000).buses.size() == 1u);       // nur der Hall in Perc

        // --- die Datei: Fassung 7, `fxOn` nur am abgeschalteten Clip
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // fxOn seit 7; geschrieben wird die juengste
        const QJsonArray drums = json.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("clips")).toArray();
        CHECK(drums.at(0).toObject().value(QStringLiteral("fxOn")) == QJsonValue(false));
        CHECK_FALSE(drums.at(1).toObject().contains(QStringLiteral("fxOn")));
        Loop loaded;
        REQUIRE(fromJson(json, loaded));
        CHECK(loaded == loop);

        // --- Play pattern: der Solo-Loop traegt die Effekte und den Schalter des Bezugsclips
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

        // --- Drum-Editor: FX gilt dem Bezugsclip
        DrumEditor editor;
        QString mostRecent;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& freshOutput, const QString& was) {
            mostRecent = was;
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
        // ein anderer Clip derselben Basis markiert: er ist der Bezugsclip
        editor.setMarkedClip(ClipPlace{1, 8});
        CHECK(editor.referenceClip() == ClipPlace{1, 8});
        CHECK(fx->isChecked());
        // einer ohne Effekte: FX ist grau
        editor.setMarkedClip(ClipPlace{0, 4});
        CHECK_FALSE(fx->isEnabled());
        CHECK(fx->toolTip().contains(QStringLiteral("none")));
        CHECK_FALSE(editor.setEffectsOn(true));  // nichts zu schalten: der Schalter steht schon an

        // --- Instrument-Editor: derselbe Knopf
        InstrumentEditor instrument;
        CHECK(instrument.findChild<QPushButton*>(QStringLiteral("instrumentFx")) != nullptr);

        // --- Clip effects: der Haken Effects on fuer alle markierten Clips, halb bei verschiedenen
        Loop loop = editor.loop();  // Drums Takt 1 aus, Perc Takt 9 an
        ClipEffectWindow window;
        QObject::connect(&window, &ClipEffectWindow::edited, &window, [&](const Loop& freshOutput, const QString& was) {
            mostRecent = was;
            loop = freshOutput;
        });
        window.showState(loop, {{0, 0}, {1, 8}});
        CHECK(window.effectsOnState() == Qt::PartiallyChecked);
        REQUIRE(window.setEffectsOn(true));
        CHECK(mostRecent == QStringLiteral("Effects on"));
        CHECK(clipAt(loop, {0, 0}).effectsOn);
        CHECK(window.effectsOnState() == Qt::Checked);

        // `LUMIVIZ_FX_SCHALTER_BILD=<datei.png>`: die Taktachse mit einer hellen und einer matten Marke fx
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
