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
    Pattern grund;
    grund.name = QStringLiteral("Grund");
    grund.bars = 4;
    grund.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    grund.rows = {std::vector<double>(64, 0.0)};
    grund.rows[0][0] = 1.0;
    loop.pattern = {grund};
    const ClipEffects echo{{ClipEcho{true, EchoTime::Quarter, 0.5, 0.2, 0.4}}};
    const ClipEffects hall{{ClipHall{true, 0.5, 2.0, 0.4, 0.3}}};
    loop.channels = {{QStringLiteral("Drums"), true, {LoopClip{QStringLiteral("Grund"), 0, 1, echo}, LoopClip{QStringLiteral("Grund"), 4, 1}}},
                    {QStringLiteral("Perc"), true, {LoopClip{QStringLiteral("Grund"), 8, 1, hall}}}};
    loop.sanitize();
    return loop;
}

const LoopClip& clipBei(const Loop& loop, ClipPlace ort)
{
    return loop.channels[static_cast<std::size_t>(ort.channel)].clips[static_cast<std::size_t>(findClip(loop, ort))];
}

}  // namespace

TEST_SUITE("LoopEffekteSchalter")
{
    TEST_CASE("Loop FX-Schalter: Bezugsclip, Schalter, Rechenkern, Datei, Solo-Fassung (E1 a)")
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
        CHECK_FALSE(clipBei(loop, {0, 0}).effectsOn);
        CHECK_FALSE(clipBei(loop, {0, 0}).effectsActive());
        CHECK(clipBei(loop, {0, 0}).effects.anyOn());     // die Reihe ist noch da
        CHECK(plane(loop, 48000).buses.size() == 1u);       // nur der Hall in Perc

        // --- die Datei: Fassung 7, `fxOn` nur am abgeschalteten Clip
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFormatVersion);  // fxOn seit 7; geschrieben wird die juengste
        const QJsonArray drums = json.value(QStringLiteral("channels")).toArray().at(0).toObject().value(QStringLiteral("clips")).toArray();
        CHECK(drums.at(0).toObject().value(QStringLiteral("fxOn")) == QJsonValue(false));
        CHECK_FALSE(drums.at(1).toObject().contains(QStringLiteral("fxOn")));
        Loop gelesen;
        REQUIRE(fromJson(json, gelesen));
        CHECK(gelesen == loop);

        // --- Play pattern: der Solo-Loop traegt die Effekte und den Schalter des Bezugsclips
        const Loop ohneMarke = soloVersion(loop, QStringLiteral("Grund"), std::nullopt);
        REQUIRE(ohneMarke.channels.size() == 1u);
        REQUIRE(ohneMarke.channels[0].clips.size() == 1u);
        CHECK(ohneMarke.channels[0].clips[0].effects == clipBei(loop, {0, 0}).effects);
        CHECK_FALSE(ohneMarke.channels[0].clips[0].effectsOn);
        const Loop mitPerc = soloVersion(loop, QStringLiteral("Grund"), ClipPlace{1, 8});
        CHECK(mitPerc.channels[0].clips[0].effects == clipBei(loop, {1, 8}).effects);
        CHECK(mitPerc.channels[0].clips[0].effectsOn);
        CHECK(plane(mitPerc, 48000).buses.size() == 1u);
        const Loop ohneEffekte = soloVersion(loop, QStringLiteral("Grund"), ClipPlace{0, 4});
        CHECK(ohneEffekte.channels[0].clips[0].effects.series.empty());
    }

    TEST_CASE("Loop FX-Schalter: Knopf FX in den Editoren, Haken im Fenster Clip effects, matte Marke (E1 a)")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        // --- Drum-Editor: FX gilt dem Bezugsclip
        DrumEditor editor;
        QString zuletzt;
        QObject::connect(&editor, &DrumEditor::edited, &editor, [&](const Loop& neu, const QString& was) {
            zuletzt = was;
            editor.setLoop(neu);
        });
        REQUIRE(editor.showPattern(probe(), QStringLiteral("Grund")));
        auto* fx = editor.findChild<QPushButton*>(QStringLiteral("drumFx"));
        REQUIRE(fx != nullptr);
        CHECK(editor.referenceClip() == ClipPlace{0, 0});
        CHECK(fx->isEnabled());
        CHECK(fx->isChecked());
        CHECK(fx->toolTip().contains(QStringLiteral("Drums, bar 1")));
        REQUIRE(editor.setEffectsOn(false));
        CHECK(zuletzt == QStringLiteral("Effects off"));
        CHECK_FALSE(clipBei(editor.loop(), {0, 0}).effectsOn);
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
        ClipEffectWindow fenster;
        QObject::connect(&fenster, &ClipEffectWindow::edited, &fenster, [&](const Loop& neu, const QString& was) {
            zuletzt = was;
            loop = neu;
        });
        fenster.showState(loop, {{0, 0}, {1, 8}});
        CHECK(fenster.effectsOnState() == Qt::PartiallyChecked);
        REQUIRE(fenster.setEffectsOn(true));
        CHECK(zuletzt == QStringLiteral("Effects on"));
        CHECK(clipBei(loop, {0, 0}).effectsOn);
        CHECK(fenster.effectsOnState() == Qt::Checked);

        // `LUMIVIZ_FX_SCHALTER_BILD=<datei.png>`: die Taktachse mit einer hellen und einer matten Marke fx
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_FX_SCHALTER_BILD"); !bild.isEmpty())
        {
            Loop zwei = probe();
            (void)setEffectsOn(zwei, {1, 8}, false);
            BarRuler achse;
            achse.resize(900, 200);
            achse.setLoop(zwei, true);
            CHECK(achse.grab().save(bild));
        }
    }
}
