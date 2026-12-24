/**
 ****************************************************************************************
 * @file   test_LoopInstrumentEditor.cpp
 * @brief  Loop, Stufe 9b: der Instrument-Editor — das Raster der Noten ueber
 *         der Klaviatur und das Fenster darum
 *         (docs/audio/Loop_Konzept.md §4f)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne Fenster: Raster und Editor werden nicht gezeigt, die Maus
 * kommt als Ereignis. `LUMIVIZ_INSTRUMENT_EDITOR_BILD=<datei.png>` legt ein
 * Bild des Editors mit dem Beispiel `asset/loop/instrument_demo.lvloop` ab.
 ****************************************************************************************
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/Editing.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/CoreView.hpp"
#include "loop/Loop.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/Sample.hpp"
#include "loop/SignalPath.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QElapsedTimer>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLineF>
#include <QListWidget>
#include <QMouseEvent>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QToolButton>
#include <QWheelEvent>
#include <QSlider>
#include <QStringList>
#include <QTemporaryDir>
#include <QDialog>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <tuple>
#include <type_traits>
#include <variant>
#include <vector>

using namespace lumi::loop;

namespace
{

// Die Gruppen des Creators lassen sich einklappen, und das Programm merkt die Stellung
// (S116). In den Tests wird sie weder gelesen noch gemerkt — sonst hinge ihr Ausgang an dem,
// was jemand im Programm eingeklappt hat. Gilt fuer die ganze Test-Exe, auch fuer Creator,
// die Editoren in anderen Dateien anlegen.
const bool kDoNotRememberGroups = (InstrumentCreator::setRememberGroups(false), true);

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton pianoKey, Qt::MouseButtons keys)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), pianoKey, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

/// Ein Klick mit gedrueckter Shift-Taste (in der Zeile der Takte: die Einfuegemarke, B4 b).
void shiftClick(QWidget& target, QPoint place)
{
    for (const auto& [art, keys] : {std::pair{QEvent::MouseButtonPress, Qt::MouseButtons(Qt::LeftButton)},
                                      std::pair{QEvent::MouseButtonRelease, Qt::MouseButtons(Qt::NoButton)}})
    {
        QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, keys, Qt::ShiftModifier);
        QCoreApplication::sendEvent(&target, &event);
    }
}

void drag(QWidget& target, QPoint from, QPoint to)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

/// Ein Loop mit einem Instrument-Muster „Mel" (vier Takte) und einem Drumkit „D".
Loop probe()
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.art = PatternKind::Instrument;
    mel.instrument = QStringLiteral("piano");
    Pattern drums;
    drums.name = QStringLiteral("D");
    loop.pattern = {mel, drums};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}, {QStringLiteral("Mel"), 8, 1}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

/// Die Groesse, bei der 64 Schritte und 20 Tonhoehen zu sehen sind.
constexpr int kWidth = NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth;
constexpr int kHeight = NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight;

template <class Art>
bool actual(const LayerEffectBlock& effectBlock)
{
    return std::holds_alternative<Art>(effectBlock);
}

/// Den ersten Baustein dieser Art in der Zeile Signal path waehlen — seine Regler stehen dann
/// unter der Zeile (Stufe 16c). Fehlt ein Filter oder ein Drive, kommt er dazu.
template <class Art>
void selectEffectBlock(InstrumentCreator& creator)
{
    const std::vector<LayerEffectBlock>& series = creator.layer().series;
    for (std::size_t i = 0; i < series.size(); ++i)
        if (std::holds_alternative<Art>(series[i]))
        {
            creator.selectPosition(static_cast<int>(i));
            return;
        }
    if constexpr (std::is_same_v<Art, LayerFilter>)
        REQUIRE(creator.insertFilter());
    else if constexpr (std::is_same_v<Art, LayerDrive>)
        REQUIRE(creator.insertDrive());
}

}  // namespace

TEST_SUITE("LoopInstrumentEditor")
{
    TEST_CASE("Note grid: click sets — dragging lengthens and moves — right-click and Del delete")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        NoteGrid grid;  // nicht gezeigt: kein Fenster
        grid.resize(kWidth, kHeight);
        Pattern pattern = probe().pattern[0];
        grid.setPattern(pattern, 4, 4);
        QStringList reported;
        QObject::connect(&grid, &NoteGrid::changed, &grid, [&](const Pattern& fresh, const QString& was) {
            reported << was;
            // wie der Editor: die Fassung gilt, sortiert
            Loop loop;
            loop.pattern = {fresh};
            loop.sanitize();
            pattern = loop.pattern[0];
            grid.setPattern(pattern, 4, 4);
        });
        std::vector<int> tones;
        QObject::connect(&grid, &NoteGrid::toneRequested, &grid, [&](int height) { tones.push_back(height); });

        // --- Rollen und Geometrie: sechs Oktaven, 20 Zeilen sind zu sehen
        CHECK(grid.rollXMax() == 0);
        CHECK(grid.rollYMax() == (kPitchMax - kPitchMin + 1 - 20) * NoteGrid::kRowHeight);
        grid.setScroll(-5, 99999);
        CHECK(grid.rollX() == 0);
        CHECK(grid.rollY() == grid.rollYMax());
        CHECK(grid.pitchAt(grid.loudnessTop() - 1) == kPitchMin);  // ganz unten: C1
        grid.showPitch(60);
        const auto place = [&](int step, int height) {
            return QPoint(grid.xFromStep(step) + 4, grid.yOfPitch(height) + 5);
        };
        CHECK(grid.pitchAt(place(0, 60).y()) == 60);
        CHECK(grid.pitchAt(place(0, 69).y()) == 69);
        CHECK(grid.stepAt(place(5, 60).x()) == 5);
        CHECK(grid.stepAt(10) == -1);                      // die Klaviatur
        CHECK(grid.pitchAt(5) == -1);                         // der Kopf
        CHECK(grid.pitchAt(grid.loudnessTop() + 5) == -1);     // die Zeile der Lautstaerken
        CHECK(grid.noteAt(place(4, 60)) == -1);
        // der Griff am Ende einer Note: ein Drittel von ihr, mindestens 5 und hoechstens 9 Pixel
        CHECK(grid.atEdge(Note{4, 1, 60, 1.0}, grid.xFromStep(5) - 5));
        CHECK_FALSE(grid.atEdge(Note{4, 1, 60, 1.0}, grid.xFromStep(5) - 6));
        CHECK(grid.atEdge(Note{8, 4, 64, 1.0}, grid.xFromStep(12) - 9));
        CHECK_FALSE(grid.atEdge(Note{8, 4, 64, 1.0}, grid.xFromStep(12) - 10));

        // --- ein Klick auf eine freie Stelle: eine Note von einem Schritt, sie ist gewaehlt
        click(grid, place(4, 60));
        REQUIRE(reported == QStringList{QStringLiteral("Add note")});
        REQUIRE(pattern.notes.size() == 1);
        CHECK(pattern.notes[0] == Note{4, 1, 60, 1.0});
        CHECK(grid.selection() == 0);
        CHECK(grid.noteAt(place(4, 60)) == 0);

        // --- beim Setzen weitergezogen: die Note wird laenger
        drag(grid, place(8, 64), place(11, 64));
        REQUIRE(reported.size() == 2);
        CHECK(reported.last() == QStringLiteral("Add note"));
        REQUIRE(pattern.notes.size() == 2);
        CHECK(pattern.notes[1] == Note{8, 4, 64, 1.0});

        // --- die rechte Kante ziehen: laenger und kuerzer, in ganzen Schritten
        drag(grid, QPoint(grid.xFromStep(5) - 2, place(4, 60).y()), place(7, 60));
        CHECK(reported.last() == QStringLiteral("Change note length"));
        CHECK(pattern.notes[0] == Note{4, 4, 60, 1.0});
        drag(grid, QPoint(grid.xFromStep(8) - 2, place(4, 60).y()), place(5, 60));
        CHECK(pattern.notes[0] == Note{4, 2, 60, 1.0});
        // nicht ueber das Ende des Musters
        drag(grid, QPoint(grid.xFromStep(12) - 2, place(8, 64).y()), QPoint(kWidth + 400, place(8, 64).y()));
        CHECK(pattern.notes[1] == Note{8, 56, 64, 1.0});
        drag(grid, QPoint(grid.xFromStep(64) - 2, place(8, 64).y()), place(11, 64));
        CHECK(pattern.notes[1] == Note{8, 4, 64, 1.0});

        // --- die Note selbst ziehen: in Zeit und Tonhoehe, der Griff bleibt unter der Maus
        drag(grid, place(9, 64), place(13, 67));
        CHECK(reported.last() == QStringLiteral("Move note"));
        REQUIRE(pattern.notes.size() == 2);
        CHECK(pattern.notes[1] == Note{12, 4, 67, 1.0});
        CHECK(grid.selection() == 1);
        // auf den Einsatz einer anderen Note derselben Tonhoehe geht es nicht
        click(grid, place(20, 67));
        REQUIRE(pattern.notes.size() == 3);
        const int previous = static_cast<int>(reported.size());
        drag(grid, place(20, 67), place(12, 67));
        CHECK(reported.size() == previous);
        CHECK(pattern.notes[2] == Note{20, 1, 67, 1.0});
        // ein Klick auf eine Note waehlt sie nur
        click(grid, place(4, 60));
        CHECK(reported.size() == previous);
        CHECK(grid.selection() == 0);

        // --- unten: die Lautstaerke der Note, die an dem Schritt beginnt
        const int center = grid.loudnessTop() + 3 + (NoteGrid::kLoudnessHeight - 6) / 2;
        click(grid, QPoint(grid.xFromStep(12) + 3, center));
        CHECK(reported.last() == QStringLiteral("Change note volume"));
        CHECK(pattern.notes[1].loudness == doctest::Approx(0.5));
        CHECK(pattern.notes[0].loudness == doctest::Approx(1.0));
        // ganz unten bleibt ein Rest: ohne Lautstaerke gaebe es die Note nicht
        click(grid, QPoint(grid.xFromStep(12) + 3, grid.height() - 1));
        CHECK(pattern.notes[1].loudness == doctest::Approx(0.05));
        REQUIRE(pattern.notes.size() == 3);

        // --- eine Taste der Klaviatur verlangt ihren Ton
        click(grid, QPoint(10, grid.yOfPitch(62) + 5));
        CHECK(tones == std::vector<int>{62});

        // --- Rechtsklick loescht die Note darunter, Entf die gewaehlte.
        // Seit S113 nur mit dem Haken „Right-click deletes": ohne ihn markiert
        // der Rechtsklick die Note (das Menue hat dann „Delete") und loescht nicht.
        const auto beforeRightClick = reported.size();
        CHECK_FALSE(grid.rightClickDeletes());
        mouse(grid, QEvent::MouseButtonPress, place(13, 67), Qt::RightButton, Qt::RightButton);
        CHECK(reported.size() == beforeRightClick);
        REQUIRE(pattern.notes.size() == 3);
        CHECK(grid.marked().size() == 1u);
        grid.setRightClickDeletes(true);
        mouse(grid, QEvent::MouseButtonPress, place(13, 67), Qt::RightButton, Qt::RightButton);
        CHECK(reported.last() == QStringLiteral("Delete note"));
        REQUIRE(pattern.notes.size() == 2);
        CHECK(pattern.notes[1] == Note{20, 1, 67, 1.0});
        click(grid, place(4, 60));
        QKeyEvent deleteKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(&grid, &deleteKey);
        REQUIRE(pattern.notes.size() == 1);
        CHECK(pattern.notes[0] == Note{20, 1, 67, 1.0});
        CHECK(grid.selection() == -1);
        CHECK_FALSE(grid.deleteSelection());
    }

    TEST_CASE("Instrument Creator: controls set the copy — Save as writes the file — a key auditions")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir folder;
        REQUIRE(folder.isValid());

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        QStringList saved;
        QObject::connect(&creator, &InstrumentCreator::saved, &creator,
                         [&](const QString& filePath) { saved << filePath; });
        QStringList tones;
        // seit Stufe 24d ein Signal mit den Noten; ohne Repeat note ist klingtMs 0
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator,
                         [&](const QString& soundRef, const Pattern& notes, int soundingMs) {
                             if (soundingMs == 0) tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
                         });
        const auto slider = [&](const char* id) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(id));
            REQUIRE(s != nullptr);
            return s;
        };

        // --- ein mitgeliefertes Instrument: eine Kopie; ohne Aenderung ist Save aus
        const Instrument* strings = findInstrument(QStringLiteral("strings"));
        REQUIRE(strings != nullptr);
        creator.openInstrument(*strings);
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: Strings"));
        CHECK(creator.instrument() == *strings);
        CHECK_FALSE(creator.changed());
        CHECK(creator.file().isEmpty());
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() == QStringLiteral("based on Strings"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        auto* reset = creator.findChild<QPushButton*>(QStringLiteral("creatorReset"));
        REQUIRE(save != nullptr);
        REQUIRE(reset != nullptr);
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(reset->isEnabled());
        CHECK_FALSE(creator.save());
        // die Regler zeigen das Instrument
        CHECK(slider("creatorVoices")->value() == 3);
        CHECK(slider("creatorDetune")->value() == 9);
        CHECK(slider("creatorAttack")->value() == 160);
        // seit Stufe 16c zeigen Cutoff und Drive den Baustein, der in der Zeile Signal path gewaehlt ist
        CHECK(slider("creatorCutoff")->value() == 0);
        selectEffectBlock<LayerFilter>(creator);
        CHECK(slider("creatorCutoff")->value() == 60);  // das Sechsfache des Grundtons
        creator.selectPosition(InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.changed());  // einen Kasten waehlen aendert nichts
        // die Bilder: eine Schwingung und die Huellkurve einer Note
        auto* waveform = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* envelope = creator.findChild<CurveImage*>(QStringLiteral("creatorEnvelope"));
        REQUIRE(waveform != nullptr);
        REQUIRE(envelope != nullptr);
        CHECK(waveform->values().size() > 300);  // C3 an 44100 Hz: 337 Abtastwerte
        CHECK(envelope->values().size() == 160);
        CHECK(envelope->values().front() < 0.2f);  // weicher Einsatz
        CHECK(envelope->values().back() < 0.05f);  // der Klang endet bei null
        CHECK_FALSE(creator.findChild<QLabel*>(QStringLiteral("creatorPeak"))->text().isEmpty());

        // --- ein Regler stellt die Kopie; der Titel traegt einen Stern; Reset nimmt es zurueck
        slider("creatorAttack")->setValue(300);
        CHECK(creator.layer().attackMs == doctest::Approx(300.0));
        CHECK(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: Strings *"));
        CHECK(reset->isEnabled());
        // seit 14b (S114): Save ist auch ohne eigene Datei waehlbar, sobald etwas
        // geaendert ist — der Knopf fragt dann nach dem Namen der eigenen Kopie
        CHECK(save->isEnabled());
        CHECK(creator.file().isEmpty());
        const std::vector<float> soft = envelope->values();
        slider("creatorAttack")->setValue(0);
        CHECK(envelope->values() != soft);  // das Bild zieht nach
        reset->click();
        CHECK(creator.instrument() == *strings);
        CHECK_FALSE(creator.changed());
        // ein Regler, an dem niemand zieht, rundet nichts: die Violine hat 5,6 Hz Vibrato
        creator.openInstrument(*findInstrument(QStringLiteral("violin")));
        slider("creatorLevel")->setValue(50);
        CHECK(creator.layer().vibratoHz == doctest::Approx(5.6));
        CHECK(creator.layer().loudness == doctest::Approx(0.5));
        CHECK(creator.instrument().loudness == doctest::Approx(findInstrument(QStringLiteral("violin"))->loudness));  // das ganze Instrument hat seinen eigenen Regler

        // --- die Schwingung bestimmt, welche Regler es gibt
        creator.openInstrument(*strings);
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK(slider("creatorHarmonic2")->isHidden());
        CHECK(slider("creatorDamping")->isHidden());
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });
        CHECK_FALSE(slider("creatorHarmonic2")->isHidden());
        slider("creatorHarmonic3")->setValue(40);
        REQUIRE(creator.layer().overtones.size() == 2);
        CHECK(creator.layer().overtones[1] == doctest::Approx(0.4));
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
        CHECK(slider("creatorVoices")->isHidden());
        CHECK(slider("creatorCutoff")->isHidden());
        CHECK(slider("creatorHarmonic2")->isHidden());
        CHECK_FALSE(slider("creatorDamping")->isHidden());
        // seit Stufe 16c ist die Envelope ein Baustein der Zeile: ihre Regler stehen da, wenn sie gewaehlt ist
        CHECK(slider("creatorAttack")->isHidden());
        selectEffectBlock<LayerEnvelope>(creator);
        CHECK_FALSE(slider("creatorAttack")->isHidden());
        CHECK(slider("creatorDecay")->isHidden());  // die Saite klingt von selbst aus
        CHECK(slider("creatorDamping")->isHidden());  // gehoert zu Source
        creator.selectPosition(InstrumentCreator::kPositionSource);
        auto* waveChoice = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        REQUIRE(waveChoice != nullptr);
        CHECK(waveChoice->currentText() == QStringLiteral("Plucked string"));
        CHECK(waveChoice->count() == 8);  // seit S115 dazu Sample, seit S116 Noise, seit S121 Shape

        // --- Stufe 11d: Pitch sweep und Sweep time; die Schwingung Noise
        {
            const auto isSteady = [&creator](const QString& text) {
                for (const QLabel* field : creator.findChildren<QLabel*>())
                    if (!field->isHidden() && field->text() == text) return true;
                return false;
            };
            CHECK(slider("creatorPitchSweep")->isHidden());  // die Saite kennt ihn nicht
            CHECK(slider("creatorSweepTime")->isHidden());
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });
            QSlider* path = slider("creatorPitchSweep");
            QSlider* time = slider("creatorSweepTime");
            CHECK_FALSE(path->isHidden());
            CHECK(path->minimum() == -24);
            CHECK(path->maximum() == 48);
            CHECK(path->value() == 0);
            CHECK(isSteady(QStringLiteral("off")));
            CHECK_FALSE(time->isEnabled());  // ohne Weg keine Zeit
            path->setValue(22);
            CHECK(creator.layer().pitchStartHt == 22.0);
            CHECK(isSteady(QString::fromUtf8("↓ 22 st")));  // sie faellt
            CHECK(time->isEnabled());
            CHECK(time->value() == 20);  // vorbelegt 100 ms
            time->setValue(21);
            CHECK(creator.layer().pitchTimeMs == doctest::Approx(105.0));
            CHECK(isSteady(QStringLiteral("105 ms")));
            path->setValue(-12);
            CHECK(creator.layer().pitchStartHt == -12.0);
            CHECK(isSteady(QString::fromUtf8("↑ 12 st")));  // sie steigt
            // auch eine Sample-Schicht hat ihn (N2 a)
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sample; });
            CHECK_FALSE(path->isHidden());
            CHECK(slider("creatorVoices")->isHidden());
            // Noise: keine Tonhoehe — Voices, Detune, Harmonics, Vibrato und Pitch sweep fehlen
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::WhiteNoise; });
            CHECK(waveChoice->currentText() == QStringLiteral("Noise"));
            for (const char* remove2 : {"creatorPitchSweep", "creatorSweepTime", "creatorVoices", "creatorDetune", "creatorHarmonic2",
                                     "creatorVibratoRate", "creatorDamping", "creatorFineTune"})
            {
                CAPTURE(remove2);
                CHECK(slider(remove2)->isHidden());
            }
            // Envelope, Filter und Drive sind Bausteine der Zeile: jeder zeigt seine Regler, wenn er gewaehlt ist
            selectEffectBlock<LayerEnvelope>(creator);
            for (const char* da : {"creatorAttack", "creatorDecay", "creatorSustain", "creatorRelease"})
            {
                CAPTURE(da);
                CHECK_FALSE(slider(da)->isHidden());
            }
            CHECK(slider("creatorCutoff")->isHidden());
            CHECK(slider("creatorDrive")->isHidden());
            selectEffectBlock<LayerDrive>(creator);
            CHECK_FALSE(slider("creatorDrive")->isHidden());
            CHECK(slider("creatorAttack")->isHidden());
            selectEffectBlock<LayerFilter>(creator);
            CHECK_FALSE(slider("creatorCutoff")->isHidden());
            CHECK(slider("creatorDrive")->isHidden());
            CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorCycleTitle"))->text() == QStringLiteral("Noise"));

            // --- Stufe 11e: Type und Resonance am Filter (er ist gewaehlt)
            auto* art = creator.findChild<QComboBox*>(QStringLiteral("creatorFilterType"));
            REQUIRE(art != nullptr);
            QSlider* resonance = slider("creatorResonance");
            CHECK(art->count() == 3);
            CHECK(art->currentText() == QStringLiteral("Low-pass"));  // jede Schicht von frueher
            CHECK_FALSE(art->isHidden());
            CHECK_FALSE(resonance->isHidden());
            slider("creatorCutoff")->setValue(0);  // „open": kein Filter, nichts zu stellen
            CHECK_FALSE(art->isEnabled());
            CHECK_FALSE(resonance->isEnabled());
            slider("creatorCutoff")->setValue(46);
            CHECK(art->isEnabled());
            CHECK(resonance->isEnabled());
            art->setCurrentIndex(art->findText(QStringLiteral("Band-pass")));
            Q_EMIT art->activated(art->currentIndex());
            CHECK(creator.layer().filter().art == FilterArt::Bandpass);
            resonance->setValue(15);
            CHECK(creator.layer().filter().resonance == doctest::Approx(0.15));
            CHECK(isSteady(QStringLiteral("15 %")));
            creator.changeLayer([](Layer& s) { s.holeFilter().art = FilterArt::HighPass; });
            CHECK(art->currentText() == QStringLiteral("High-pass"));  // die Auswahl folgt
            // die Saite hat keinen Filter
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
            CHECK(art->isHidden());
            CHECK(resonance->isHidden());

            // --- Gruppen ein- und ausklappen (Wunsch Patrik S116): ein Klick auf die Ueberschrift.
            //     Seit Stufe 16c gibt es nur noch Oscillator und Vibrato, unter Source — Envelope und
            //     Filter sind Bausteine der Zeile Signal path
            CHECK(creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_envelope")) == nullptr);
            CHECK(creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_filter")) == nullptr);
            auto* oscillator = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_oscillator"));
            auto* vibrato = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_vibrato"));
            REQUIRE(oscillator != nullptr);
            REQUIRE(vibrato != nullptr);
            creator.selectPosition(InstrumentCreator::kPositionSource);
            CHECK(oscillator->text() == QStringLiteral("Oscillator"));
            CHECK_FALSE(creator.groupClosed(QStringLiteral("oscillator")));
            CHECK(oscillator->arrowType() == Qt::DownArrow);
            CHECK_FALSE(waveChoice->isHidden());
            oscillator->click();
            CHECK(creator.groupClosed(QStringLiteral("oscillator")));
            CHECK(oscillator->arrowType() == Qt::RightArrow);
            CHECK_FALSE(oscillator->isHidden());  // die Ueberschrift bleibt
            CHECK(waveChoice->isHidden());
            CHECK(slider("creatorDamping")->isHidden());
            CHECK_FALSE(slider("creatorTranspose")->isHidden());  // steht ueber der Gruppe
            // eine Aenderung an der Schicht klappt nichts auf
            creator.changeLayer([](Layer& s) { s.loudness = 0.6; });
            CHECK(waveChoice->isHidden());
            // ein anderer Kasten und zurueck: die Gruppe bleibt zu
            selectEffectBlock<LayerEnvelope>(creator);
            CHECK_FALSE(slider("creatorAttack")->isHidden());
            CHECK(oscillator->isHidden());  // die Ueberschrift gehoert zu Source
            creator.selectPosition(InstrumentCreator::kPositionSource);
            CHECK_FALSE(oscillator->isHidden());
            CHECK(waveChoice->isHidden());
            // wieder auf: es fehlt weiter, was die Saite nicht kennt
            oscillator->click();
            CHECK_FALSE(waveChoice->isHidden());
            CHECK_FALSE(slider("creatorDamping")->isHidden());
            CHECK(slider("creatorVoices")->isHidden());
            CHECK(vibrato->isHidden());  // die Saite hat kein Vibrato: auch keine Ueberschrift
            // die Stellung wird gemerkt und gilt fuer das naechste Fenster (in eigenen Einstellungen)
            {
                const QString org = QCoreApplication::organizationName();
                const QString name = QCoreApplication::applicationName();
                QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
                QCoreApplication::setApplicationName(QStringLiteral("LoopCreatorGroups"));
                QSettings().clear();
                InstrumentCreator::setRememberGroups(true);
                {
                    InstrumentCreator first;
                    first.setGroupClosed(QStringLiteral("vibrato"), true);
                }
                {
                    InstrumentCreator second;
                    CHECK(second.groupClosed(QStringLiteral("vibrato")));
                    CHECK_FALSE(second.groupClosed(QStringLiteral("oscillator")));
                    second.openInstrument(*strings);
                    CHECK(second.findChild<QSlider*>(QStringLiteral("creatorVibratoRate"))->isHidden());
                    CHECK_FALSE(second.findChild<QSlider*>(QStringLiteral("creatorVoices"))->isHidden());
                }
                InstrumentCreator::setRememberGroups(false);
                QSettings().clear();
                QCoreApplication::setOrganizationName(org);
                QCoreApplication::setApplicationName(name);
            }
            // --- Befund Patrik S116: mit jeder aufgeklappten Gruppe wuchs das Fenster, bis ueber den
            //     Bildschirm. Die Regler der Schicht stehen jetzt in einem Feld, das rollt — das Fenster
            //     behaelt seine Groesse, gleich was auf- oder zugeklappt ist
            {
                auto* roles = creator.findChild<QScrollArea*>(QStringLiteral("creatorLayerScroll"));
                REQUIRE(roles != nullptr);
                creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });  // die meisten Zeilen
                CHECK(creator.minimumSizeHint().height() < 600);  // die Spalte bestimmt die Hoehe nicht mehr
                creator.setAttribute(Qt::WA_DontShowOnScreen);
                // 540 statt 500 (Stufe 23e): die Zeile Tuning braucht eine Zeile Hoehe mehr
                creator.resize(1000, 540);
                creator.show();
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));
                CHECK(roles->verticalScrollBar()->maximum() > 0);  // es passt nicht alles: der Rollbalken ist da
                const int farEnd = roles->verticalScrollBar()->maximum();
                // die Zeilen sind nicht zusammengedrueckt: jede hat die Hoehe, die sie braucht — der
                // Inhalt (was zu rollen ist und was zu sehen ist) bleibt so hoch, gleich wie hoch das Fenster
                CHECK(farEnd + roles->viewport()->height() > 530);
                CHECK(waveChoice->height() >= waveChoice->sizeHint().height());
                CHECK(slider("creatorAttack")->height() >= slider("creatorAttack")->sizeHint().height());
                for (const char* group : {"oscillator", "vibrato"}) creator.setGroupClosed(QLatin1String(group), true);
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));
                CHECK(roles->verticalScrollBar()->maximum() == 0);  // alles eingeklappt: nichts zu rollen
                for (const char* group : {"oscillator", "vibrato"}) creator.setGroupClosed(QLatin1String(group), false);
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));  // wieder aufgeklappt: das Fenster ist nicht gewachsen
                CHECK(roles->verticalScrollBar()->maximum() == farEnd);
                // das Mausrad ueber einem Regler rollt das Feld und verstellt ihn nicht
                QSlider* loudness = slider("creatorLevel");
                const int previous = loudness->value();
                QWheelEvent rad(QPointF(5, 5), loudness->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120), Qt::NoButton,
                                Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(loudness, &rad);
                CHECK(loudness->value() == previous);
                CHECK_FALSE(rad.isAccepted());  // er nimmt es nicht: ein echtes Rad-Ereignis geht damit ans Feld weiter
                // (dass das Feld dabei rollt, laesst sich hier nicht pruefen — Qt reicht nur ein Ereignis
                //  vom System an das umgebende Fenster weiter, kein von Hand geschicktes)
                creator.hide();
                creator.resize(1000, 680);
            }
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::WhiteNoise; });
            // `LUMIVIZ_INSTRUMENT_NOISE_BILD=<datei.png>` legt ein Bild des Creators mit einer Noise-Schicht ab,
            // eines mit eingeklappten Gruppen und eines mit Pitch sweep
            if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_NOISE_BILD"); !image.isEmpty())
            {
                CHECK(creator.grab().save(image));
                creator.setGroupClosed(QStringLiteral("envelope"), true);
                creator.setGroupClosed(QStringLiteral("oscillator"), true);
                CHECK(creator.grab().save(image + QStringLiteral(".zu.png")));
                creator.setGroupClosed(QStringLiteral("envelope"), false);
                creator.setGroupClosed(QStringLiteral("oscillator"), false);
                creator.changeLayer([](Layer& s) {
                    s.oscillation = Oscillation::Sinus;
                    s.pitchStartHt = 22.0;
                });
                CHECK(creator.grab().save(image + QStringLiteral(".sweep.png")));
            }
        }

        // --- Save as: die Datei entsteht, sie ist jetzt die Datei des Creators
        creator.openInstrument(*strings);
        creator.change([](Instrument& i) {
            i.title = QStringLiteral("My strings");
            i.layers[0].detuneCent = 20.0;
        });
        const QString filePath = folder.filePath(QStringLiteral("my_strings.lvinst"));
        const std::uint64_t version = instrumentRevision();
        REQUIRE(creator.saveAs(filePath));
        CHECK(saved == QStringList{filePath});
        CHECK(creator.file() == filePath);
        CHECK_FALSE(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: My strings"));
        CHECK(instrumentRevision() > version);
        Instrument fromFile;
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile == creator.instrument());
        CHECK(fromFile.layers[0].detuneCent == doctest::Approx(20.0));
        // das Original bleibt
        CHECK(findInstrument(QStringLiteral("strings"))->layers[0].detuneCent == doctest::Approx(9.0));

        // --- Save: in die eigene Datei — weicht der Pegel ab (27f), fragt der Creator: so lassen
        slider("creatorSustain")->setValue(50);
        CHECK(save->isEnabled());
        lumi::ui::setDialogObserverForTests([](QDialog& d) {
            if (auto* keep = d.findChild<QPushButton*>(QStringLiteral("creatorLevelKeep"))) keep->click();
            return static_cast<int>(QDialog::Accepted);
        });
        save->click();
        lumi::ui::setDialogObserverForTests({});
        CHECK(saved.size() == 2);
        CHECK_FALSE(creator.changed());
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile.layers[0].hold == doctest::Approx(0.5));
        // eine eigene Datei oeffnen: Save geht gleich
        creator.openInstrument(fromFile);
        CHECK(creator.file() == filePath);
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() == QStringLiteral("my_strings.lvinst"));

        // --- anspielen: die Kopie — auch ungespeichert — steht in der Vorhoer-Datei
        slider("creatorRelease")->setValue(7);  // 70 ms
        REQUIRE(creator.changed());
        REQUIRE(creator.audition(60));
        CHECK(tones == QStringList{QStringLiteral("60 ") + InstrumentCreator::previewFile()});
        Instrument previewed;
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
        CHECK(previewed.layers[0].releaseMs == doctest::Approx(70.0));
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile.layers[0].releaseMs != doctest::Approx(70.0));  // die eigene Datei bleibt, bis Save
        // die Klaviatur: C3 bis C5, schwarze Tasten liegen oben
        auto* keys = creator.findChild<KeyStrip*>(QStringLiteral("creatorKeys"));
        REQUIRE(keys != nullptr);
        keys->resize(300, 48);
        for (const int height : {48, 49, 60, 61, 71, 72}) CHECK(keys->pitchAt(keys->placeOf(height)) == height);
        CHECK(keys->pitchAt(QPoint(-5, 10)) == -1);
        click(*keys, keys->placeOf(61));
        CHECK(tones.last().startsWith(QStringLiteral("61 ")));

        // --- Repeat note (Wunsch Patrik S116): der angeklickte Ton spielt immer wieder, die Taste ist
        //     dabei hervorgehoben; „every n beats" stellt den Abstand — so lang darf der Ton klingen
        {
            auto* repeat = creator.findChild<QCheckBox*>(QStringLiteral("creatorRepeat"));
            auto* distance = creator.findChild<QComboBox*>(QStringLiteral("creatorRepeatEvery"));
            REQUIRE(repeat != nullptr);
            REQUIRE(distance != nullptr);
            QStringList longLength;
            QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator,
                             [&](const QString&, const Pattern& notes, int soundingMs) {
                                 if (soundingMs > 0) longLength << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundingMs);
                             });
            CHECK_FALSE(creator.isRepeating());
            CHECK(keys->selected() == -1);        // ohne Repeat ist keine Taste hervorgehoben
            CHECK(creator.repeatPitch() == 61);  // die zuletzt angeklickte
            CHECK(distance->count() == 5);
            CHECK(distance->currentText() == QStringLiteral("every 2 beats"));
            CHECK(creator.repeatMs() == 1000);   // zwei Schlaege bei 120 BPM
            creator.setBeatMs(100.0);           // ein schnelles Tempo, damit der Test nicht wartet
            CHECK(creator.repeatMs() == 250);    // nie dichter als 250 ms
            creator.setRepeatBeats(4);
            CHECK(distance->currentText() == QStringLiteral("every 4 beats"));
            CHECK(creator.repeatMs() == 400);
            creator.setRepeatBeats(3);      // nennt die Auswahl nicht: bleibt
            CHECK(creator.repeatBeats() == 4);
            const int brief = static_cast<int>(tones.size());

            repeat->setChecked(true);
            CHECK(creator.isRepeating());
            CHECK(keys->selected() == 61);
            CHECK(longLength == QStringList{QStringLiteral("61 400")});  // gleich, und mit der Zeit bis zum naechsten
            QElapsedTimer clock;
            clock.start();
            while (longLength.size() < 3 && clock.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(longLength.size() >= 3);
            CHECK(clock.elapsed() >= 700);  // zwei weitere im Abstand von 400 ms
            // eine andere Taste: sie spielt sofort, ist hervorgehoben, und der Abstand zaehlt von ihr an
            click(*keys, keys->placeOf(64));
            CHECK(longLength.last() == QStringLiteral("64 400"));
            CHECK(keys->selected() == 64);
            CHECK(creator.repeatPitch() == 64);
            // was ein Regler aendert, ist beim naechsten Ton zu hoeren: die Vorhoer-Datei traegt es
            slider("creatorRelease")->setValue(9);
            const int before = static_cast<int>(longLength.size());
            clock.restart();
            while (longLength.size() == before && clock.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
            CHECK(previewed.layers[0].releaseMs == doctest::Approx(90.0));
            // ein anderer Abstand gilt gleich
            distance->setCurrentIndex(distance->findData(1));
            Q_EMIT distance->activated(distance->currentIndex());
            CHECK(creator.repeatMs() == 250);
            // aus: es endet, die Taste ist nicht mehr hervorgehoben, ein Klick spielt wieder kurz
            repeat->setChecked(false);
            CHECK_FALSE(creator.isRepeating());
            CHECK(keys->selected() == -1);
            const int end = static_cast<int>(longLength.size());
            clock.restart();
            while (clock.elapsed() < 600) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(longLength.size() == end);
            CHECK(tones.size() == brief);  // waehrend Repeat ging nichts ueber den kurzen Weg
            click(*keys, keys->placeOf(60));
            CHECK(tones.size() == brief + 1);
            creator.setBeatMs(500.0);
        }
        creator.reset();  // nichts Ungespeichertes zurueckbleiben lassen
        QFile::remove(InstrumentCreator::previewFile());
    }

    TEST_CASE("Instrument Creator: layers — create and select and order — the controls apply to the selected one")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        const auto slider = [&](const char* id) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(id));
            REQUIRE(s != nullptr);
            return s;
        };
        const auto button = [&](const char* id) {
            auto* k = creator.findChild<QPushButton*>(QString::fromLatin1(id));
            REQUIRE(k != nullptr);
            return k;
        };
        auto* list = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        auto* header = creator.findChild<QLabel*>(QStringLiteral("creatorLayerTitle"));
        auto* legend = creator.findChild<QLabel*>(QStringLiteral("creatorLegend"));
        auto* selectedOnlyCheckBox = creator.findChild<QCheckBox*>(QStringLiteral("creatorSelectedOnly"));
        auto* waveform = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* envelope = creator.findChild<CurveImage*>(QStringLiteral("creatorEnvelope"));
        auto* peak = creator.findChild<QLabel*>(QStringLiteral("creatorPeak"));
        REQUIRE(list != nullptr);
        REQUIRE(header != nullptr);
        REQUIRE(legend != nullptr);
        REQUIRE(selectedOnlyCheckBox != nullptr);
        REQUIRE(waveform != nullptr);
        REQUIRE(envelope != nullptr);

        // --- ein Instrument mit einer Schicht: wie bisher, nur mit der Liste
        const Instrument* organ = findInstrument(QStringLiteral("organ"));
        REQUIRE(organ != nullptr);
        creator.openInstrument(*organ);
        REQUIRE(list->count() == 1);
        CHECK(list->item(0)->text() == QStringLiteral("Layer 1 · Sine\nLevel %1 % · 0 st").arg(qRound(organ->layers[0].loudness * 100.0)));
        CHECK(list->item(0)->checkState() == Qt::Checked);
        CHECK(list->currentRow() == 0);
        CHECK(header->text() == QStringLiteral("Layer 1"));
        CHECK(legend->isHidden());
        CHECK_FALSE(selectedOnlyCheckBox->isEnabled());
        CHECK_FALSE(button("creatorRemoveLayer")->isEnabled());
        CHECK_FALSE(button("creatorLayerUp")->isEnabled());
        CHECK_FALSE(button("creatorLayerDown")->isEnabled());
        CHECK(button("creatorAddLayer")->isEnabled());
        CHECK(waveform->second().empty());  // eine Schicht: keine zweite Kurve
        CHECK_FALSE(creator.remove());
        CHECK_FALSE(creator.slide(1));
        // Zehntel-dB seit Stufe 27c — das Volume der Orgel auf dem Bezug
        CHECK(slider("creatorMasterLevel")->value() == static_cast<int>(std::lround(200.0 * std::log10(organ->loudness))));
        const QString peakOne = peak->text();

        // --- Add layer: Grundeinstellung, gewaehlt; die Regler zeigen jetzt sie
        button("creatorAddLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 2);
        CHECK(creator.selected() == 1);
        CHECK(creator.layer() == Layer{});
        CHECK(creator.changed());
        CHECK(list->count() == 2);
        CHECK(list->currentRow() == 1);
        CHECK(header->text() == QStringLiteral("Layer 2"));
        CHECK_FALSE(legend->isHidden());
        CHECK(selectedOnlyCheckBox->isEnabled());
        CHECK(button("creatorRemoveLayer")->isEnabled());
        CHECK(button("creatorLayerUp")->isEnabled());
        CHECK(slider("creatorLevel")->value() == 100);
        CHECK(slider("creatorTranspose")->value() == 0);
        CHECK(waveform->second().size() == waveform->values().size());  // die gewaehlte gestrichelt
        CHECK(envelope->second().size() == 160);
        CHECK(peak->text() != peakOne);  // Peak gilt fuer die Summe

        // --- die Regler der Schicht: Transpose, Start offset, Drive, Level, Name
        slider("creatorTranspose")->setValue(12);
        slider("creatorStartOffset")->setValue(8);  // 40 ms
        REQUIRE(creator.insertDrive());  // seit Stufe 16c ein Baustein der Zeile: er kommt mit 30 % dazu
        slider("creatorDrive")->setValue(30);
        slider("creatorLevel")->setValue(35);
        // Pan je Schicht (Stufe 18): der Regler im Kasten Level; der Kasten nennt Pan nur neben der Mitte
        REQUIRE(creator.signalPath() != nullptr);
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 %"));
        slider("creatorPan")->setValue(-20);
        CHECK(creator.layer().pan == doctest::Approx(-0.2));
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 % · Pan L 20"));
        slider("creatorPan")->setValue(100);
        CHECK(creator.layer().pan == doctest::Approx(1.0));
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 % · Pan R 100"));
        slider("creatorPan")->setValue(0);
        CHECK(creator.layer().pan == 0.0);
        CHECK(creator.signalPath()->boxes().back().value == QStringLiteral("35 %"));
        creator.changeLayer([](Layer& s) { s.name = QStringLiteral("Shimmer"); });
        CHECK(creator.layer().offsetSemitones == 12);
        CHECK(creator.layer().onsetMs == doctest::Approx(40.0));
        CHECK(creator.layer().drive().value == doctest::Approx(0.3));
        CHECK(creator.layer().loudness == doctest::Approx(0.35));
        CHECK(list->item(1)->text() == QStringLiteral("2 Shimmer · Sine\nLevel 35 % · +12 st"));
        CHECK(InstrumentCreator::layerTitle(creator.layer(), 1) == QStringLiteral("2 Shimmer"));
        CHECK(creator.instrument().layers[0] == organ->layers[0]);  // die erste blieb, wie sie war
        // der Regler des ganzen Instruments
        slider("creatorMasterLevel")->setValue(-60);  // −6,0 dB
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, -0.3)));
        slider("creatorMasterLevel")->setValue(60);  // +6,0 dB: ueber 1 (LL6 a)
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, 0.3)));
        slider("creatorMasterLevel")->setValue(-600);  // ganz links: still
        CHECK(creator.instrument().loudness == 0.0);
        slider("creatorMasterLevel")->setValue(-19);
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, -0.095)));
        CHECK(creator.layer().loudness == doctest::Approx(0.35));

        // --- waehlen: ein Klick in der Liste; die Mitte zeigt die andere Schicht
        list->setCurrentRow(0);
        CHECK(creator.selected() == 0);
        CHECK(header->text() == QStringLiteral("Layer 1"));
        CHECK(slider("creatorTranspose")->value() == 0);
        CHECK(slider("creatorLevel")->value() == qRound(organ->layers[0].loudness * 100.0));
        CHECK(creator.instrument().layers[1].offsetSemitones == 12);  // nichts verstellt beim Wechseln
        CHECK_FALSE(button("creatorLayerUp")->isEnabled());
        CHECK(button("creatorLayerDown")->isEnabled());

        // --- der Haken schaltet stumm; Peak faellt auf die andere Schicht
        const QString peakBoth = peak->text();
        list->item(0)->setCheckState(Qt::Unchecked);
        CHECK_FALSE(creator.instrument().layers[0].an);
        CHECK(creator.instrument().layers[1].an);
        CHECK(peak->text() != peakBoth);
        list->item(0)->setCheckState(Qt::Checked);
        CHECK(creator.instrument().layers[0].an);

        // --- Add layer from instrument: kopiert, heisst wie das Instrument
        const Instrument* strings = findInstrument(QStringLiteral("strings"));
        REQUIRE(creator.layersFrom(*strings) == 1);
        REQUIRE(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 2);
        CHECK(creator.layer().name == QStringLiteral("Strings"));
        CHECK(creator.layer().voices == 3);
        CHECK(slider("creatorVoices")->value() == 3);
        CHECK(findInstrument(QStringLiteral("strings"))->layers[0].name.isEmpty());  // das Original bleibt

        // --- Duplicate, ordnen, Remove
        creator.select(1);
        button("creatorDuplicateLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 4);
        CHECK(creator.selected() == 2);
        CHECK(creator.instrument().layers[2] == creator.instrument().layers[1]);
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Strings"));
        // acht sind das Ende (bis Stufe 17 vier; Entscheid Patrik S120)
        CHECK(button("creatorAddLayer")->isEnabled());
        while (creator.instrument().layers.size() < 8) REQUIRE(creator.newLayer());
        CHECK(list->count() == 8);
        CHECK(creator.selected() == 7);  // die neue ist gewaehlt
        CHECK_FALSE(button("creatorAddLayer")->isEnabled());
        CHECK_FALSE(button("creatorAddLayerFrom")->isEnabled());
        CHECK_FALSE(button("creatorDuplicateLayer")->isEnabled());
        CHECK_FALSE(creator.newLayer());
        CHECK_FALSE(creator.duplicate());
        CHECK(creator.layersFrom(*strings) == 0);
        CHECK(button("creatorAddLayer")->toolTip().contains(QStringLiteral("up to 8 layers")));
        // die vier neuen wieder weg: sie stehen am Ende
        while (creator.instrument().layers.size() > 4)
        {
            creator.select(static_cast<int>(creator.instrument().layers.size()) - 1);
            REQUIRE(creator.remove());
        }
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Strings"));
        creator.select(3);
        button("creatorLayerUp")->click();
        CHECK(creator.selected() == 2);
        CHECK(creator.instrument().layers[2].name == QStringLiteral("Strings"));
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Shimmer"));
        button("creatorLayerDown")->click();
        CHECK(creator.selected() == 3);
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Strings"));
        CHECK_FALSE(creator.slide(1));
        button("creatorRemoveLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 2);  // die letzte ging: die davor ist gewaehlt
        CHECK(creator.layer().name == QStringLiteral("Shimmer"));
        CHECK(list->count() == 3);
        CHECK(button("creatorAddLayer")->isEnabled());

        // --- anspielen: alle eingeschalteten — oder die gewaehlte allein, auch wenn sie stumm ist
        creator.changeLayer([](Layer& s) { s.an = false; });
        REQUIRE(creator.audition(60));
        Instrument previewed;
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
        REQUIRE(previewed.layers.size() == 3);
        CHECK_FALSE(previewed.layers[2].an);
        selectedOnlyCheckBox->setChecked(true);
        CHECK(creator.selectedOnly());
        REQUIRE(creator.audition(60));
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
        REQUIRE(previewed.layers.size() == 1);
        CHECK(previewed.layers[0].name == QStringLiteral("Shimmer"));
        CHECK(previewed.layers[0].an);
        CHECK(previewed.loudness == doctest::Approx(std::pow(10.0, -0.095)));
        creator.setSelectedOnly(false);
        CHECK_FALSE(selectedOnlyCheckBox->isChecked());

        // --- Save as schreibt alle Schichten; Reset stellt sie wieder her
        QTemporaryDir folder;
        REQUIRE(folder.isValid());
        const QString filePath = folder.filePath(QStringLiteral("layered.lvinst"));
        REQUIRE(creator.saveAs(filePath));
        Instrument fromFile;
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile == creator.instrument());
        CHECK(fromFile.layers.size() == 3);
        REQUIRE(creator.remove());
        REQUIRE(creator.remove());
        CHECK(creator.instrument().layers.size() == 1);
        creator.reset();
        CHECK(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 0);
        CHECK_FALSE(creator.changed());
        // ein anderes Instrument oeffnen: die Wahl steht wieder vorn
        creator.select(2);
        creator.openInstrument(*organ);
        CHECK(creator.selected() == 0);
        CHECK(list->count() == 1);
        QFile::remove(InstrumentCreator::previewFile());
    }

    TEST_CASE("Instrument Creator: Type and Genres and Description — Save places an own copy in the user folder")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        QStringList saved;
        QObject::connect(&creator, &InstrumentCreator::saved, &creator,
                         [&](const QString& soundRef) { saved << soundRef; });
        const Instrument bundled = *findInstrument(QStringLiteral("house_piano"));
        creator.openInstrument(bundled);

        auto* art = creator.findChild<QComboBox*>(QStringLiteral("creatorType"));
        auto* genres = creator.findChild<QLineEdit*>(QStringLiteral("creatorGenres"));
        auto* set = creator.findChild<QLineEdit*>(QStringLiteral("creatorDescription"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        REQUIRE(art != nullptr);
        REQUIRE(genres != nullptr);
        REQUIRE(set != nullptr);
        REQUIRE(save != nullptr);

        // --- die zweite Zeile zeigt, was das Instrument traegt
        CHECK(art->count() == 9);
        CHECK(art->itemText(3) == QStringLiteral("Pads and strings"));
        CHECK(art->currentData().toString() == QStringLiteral("keys"));
        CHECK(genres->text() == QStringLiteral("House"));
        CHECK(set->text() == bundled.description);
        CHECK_FALSE(save->isEnabled());  // nichts geaendert

        // --- aendern: wie jede andere Aenderung — Stern, Reset, und Save ist auch
        //     bei einem mitgelieferten waehlbar (fragt dann nach dem Namen)
        art->setCurrentIndex(art->findData(QStringLiteral("bass")));
        Q_EMIT art->activated(art->currentIndex());
        CHECK(creator.instrument().art == QStringLiteral("bass"));
        CHECK(creator.changed());
        CHECK(creator.windowTitle().endsWith(QStringLiteral(" *")));
        CHECK(save->isEnabled());
        CHECK(creator.file().isEmpty());
        CHECK_FALSE(creator.save());  // ohne Namen keine Datei

        genres->setText(QStringLiteral(" Funk, disco ,Funk,, "));
        Q_EMIT genres->editingFinished();
        CHECK(creator.instrument().genres == QStringList{QStringLiteral("Funk"), QStringLiteral("disco")});
        CHECK(genres->text() == QStringLiteral("Funk, disco"));
        set->setText(QStringLiteral("  My own sentence.  "));
        Q_EMIT set->editingFinished();
        CHECK(creator.instrument().description == QStringLiteral("My own sentence."));
        CHECK(InstrumentCreator::genresFrom(QString()).isEmpty());
        CHECK(InstrumentCreator::genresFrom(QStringLiteral("House")) == QStringList{QStringLiteral("House")});

        creator.reset();
        CHECK(creator.instrument() == bundled);
        CHECK(art->currentData().toString() == QStringLiteral("keys"));
        CHECK(genres->text() == QStringLiteral("House"));

        // --- der vorgeschlagene Name: der Titel mit einer Zahl, solange er der der Vorlage ist
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2"));
        creator.change([](Instrument& i) {
            i.art = QStringLiteral("bass");
            i.genres = {QStringLiteral("Funk")};
        });

        // --- als eigenes speichern: in den Benutzerordner, es heisst danach user:<name>
        CHECK_FALSE(creator.saveAsOwn(QStringLiteral("???")));  // daraus wird kein Name
        CHECK(saved.isEmpty());
        REQUIRE(creator.saveAsOwn(QStringLiteral(" House Piano 2 ")));
        CHECK(saved == QStringList{QStringLiteral("user:house_piano_2")});
        CHECK(creator.soundRef() == QStringLiteral("user:house_piano_2"));
        CHECK(QFileInfo(creator.file()) == QFileInfo(ownFile(QStringLiteral("house_piano_2"))));
        CHECK(QFileInfo::exists(creator.file()));
        CHECK(creator.instrument().title == QStringLiteral("House Piano 2"));
        CHECK(creator.instrument().name == QStringLiteral("user:house_piano_2"));
        CHECK_FALSE(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: House Piano 2"));
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() ==
              QStringLiteral("My files: house_piano_2.lvinst"));
        Instrument fetched;
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.art == QStringLiteral("bass"));
        CHECK(fetched.genres == QStringList{QStringLiteral("Funk")});
        CHECK(fetched.layers == bundled.layers);
        // das mitgelieferte bleibt, wie es ist
        CHECK(*findInstrument(QStringLiteral("house_piano")) == bundled);

        // --- Save schreibt jetzt ohne Frage an seinen Platz; es bleibt user:<name>
        creator.change([](Instrument& i) { i.loudness = 0.5; });
        CHECK(save->isEnabled());
        REQUIRE(creator.save());
        CHECK(saved.size() == 2);
        CHECK(saved.back() == QStringLiteral("user:house_piano_2"));
        CHECK(creator.instrument().name == QStringLiteral("user:house_piano_2"));
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.loudness == doctest::Approx(0.5));

        // --- ein eigenes oeffnen: Save kennt seinen Platz
        creator.openInstrument(fetched);
        CHECK(creator.soundRef() == QStringLiteral("user:house_piano_2"));
        CHECK_FALSE(creator.file().isEmpty());
        creator.change([](Instrument& i) { i.description = QStringLiteral("Changed."); });
        REQUIRE(creator.save());
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.description == QStringLiteral("Changed."));

        // --- Save as... bei einem eigenen (Entscheid E1 a, S117): kein Dateidialog — der Dialog mit dem
        //     Namen, und eine Kopie daneben im Benutzerordner; das erste bleibt
        auto* saveAs = creator.findChild<QPushButton*>(QStringLiteral("creatorSaveAs"));
        REQUIRE(saveAs != nullptr);
        CHECK(saveAs->toolTip() == QStringLiteral("Save a copy to My files under a new name"));
        CHECK(creator.copySentence().startsWith(QStringLiteral("A copy is saved to My files")));
        CHECK(creator.copySentence().contains(QStringLiteral("house_piano_2.lvinst stays as it is")));
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2 2"));
        REQUIRE(creator.saveAsOwn(QStringLiteral("Zweites Klavier")));
        CHECK(creator.soundRef() == QStringLiteral("user:zweites_klavier"));
        CHECK(saved.back() == QStringLiteral("user:zweites_klavier"));
        CHECK(QFileInfo(creator.file()).absolutePath() == QFileInfo(ownInstrumentFolder()).absoluteFilePath());
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("house_piano_2"))));
        REQUIRE(holeInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.title == QStringLiteral("House Piano 2"));

        // --- der Vorschlag weicht einem vergebenen Namen aus; ein eigener, freier Titel gilt, wie er ist
        creator.openInstrument(bundled);
        CHECK(creator.copySentence().startsWith(QStringLiteral("House Piano is an original LumiViz instrument. Originals are not overwritten")));
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 3"));
        creator.change([](Instrument& i) { i.title = QStringLiteral("Mein Klavier"); });
        CHECK(creator.suggestedTitle() == QStringLiteral("Mein Klavier"));
        creator.change([](Instrument& i) { i.title = QStringLiteral("House Piano 2"); });
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2 2"));

        // --- eine Datei an freiem Ort (kein Knopf fuehrt mehr dorthin, eine geladene gibt es weiter):
        //     dann heisst es wie seine Datei
        const QString free = QDir(tmp.path()).filePath(QStringLiteral("frei.lvinst"));
        REQUIRE(creator.saveAs(free));
        CHECK(creator.soundRef() == free);
        CHECK(saved.back() == free);
        CHECK(creator.instrument().name == free);

        // --- Save as... von dort: die Kopie kommt in den Benutzerordner, die Datei bleibt
        CHECK(creator.copySentence().contains(QStringLiteral("frei.lvinst stays as it is")));
        REQUIRE(creator.saveAsOwn(QStringLiteral("Aus Datei")));
        CHECK(creator.soundRef() == QStringLiteral("user:aus_datei"));
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("aus_datei"))));
        CHECK(QFileInfo::exists(free));
    }

    TEST_CASE("Instrument Creator: sample as a layer — File and Root note — Sample start and Sustain loop in the image of the recording")
    {
        // Stufe 11a, Schritt 2 (Skizze gebilligt, Patrik S115; Entscheide S1 a, S2 a). Ohne Engine:
        // was der Creator an Daten verlangt, gibt der Test heraus — zwei Sekunden Sinus.
        // `LUMIVIZ_INSTRUMENT_SAMPLE_BILD=<datei.png>` legt ein Bild des Creators mit einer Sample-Schicht ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        const QString org = QCoreApplication::organizationName();
        const QString name = QCoreApplication::applicationName();
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopSampleCreator"));
        QSettings().clear();
        setOwnSampleFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("samples")));
        forgetSampleData();
        struct Restore
        {
            QString org;
            QString name;
            ~Restore()
            {
                QSettings().clear();
                QCoreApplication::setOrganizationName(org);
                QCoreApplication::setApplicationName(name);
                setOwnSampleFolderForTests(QString());
                forgetSampleData();
                QFile::remove(InstrumentCreator::previewFile());
            }
        } back{org, name};
        const auto file = [&tmp](const QString& rel, const QByteArray& content) {
            const QString filePath = QDir(tmp.path()).filePath(rel);
            REQUIRE(QDir().mkpath(QFileInfo(filePath).absolutePath()));
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(content);
            return filePath;
        };

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        QStringList requested;
        QObject::connect(&creator, &InstrumentCreator::sampleRequested, &creator, [&](const QString& soundRef) {
            requested << soundRef;
            if (!QFileInfo::exists(sampleFile(soundRef))) return;
            std::vector<float> data(2 * 96000);  // zwei Sekunden in 48000
            for (std::size_t t = 0; t < 96000; ++t)
                data[2 * t] = data[2 * t + 1] = static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0));
            rememberSampleData(soundRef, 48000, std::move(data));
        });
        const auto slider = [&](const char* id) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(id));
            REQUIRE(s != nullptr);
            return s;
        };
        auto* waveform = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        auto* fileLine = creator.findChild<QLabel*>(QStringLiteral("creatorSampleFile"));
        auto* choice = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleBrowse"));
        auto* rootNote = creator.findChild<QComboBox*>(QStringLiteral("creatorRootNote"));
        auto* loop = creator.findChild<QCheckBox*>(QStringLiteral("creatorSustainLoop"));
        auto* image = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* imageTitle = creator.findChild<QLabel*>(QStringLiteral("creatorCycleTitle"));
        auto* hint = creator.findChild<QLabel*>(QStringLiteral("creatorSampleHint"));
        REQUIRE(waveform != nullptr);
        REQUIRE(fileLine != nullptr);
        REQUIRE(choice != nullptr);
        REQUIRE(rootNote != nullptr);
        REQUIRE(loop != nullptr);
        REQUIRE(image != nullptr);
        REQUIRE(imageTitle != nullptr);
        REQUIRE(hint != nullptr);

        Instrument fresh;
        fresh.title = QStringLiteral("My Cello");
        creator.openInstrument(fresh);

        // --- eine gerechnete Schicht: von den Zeilen der Aufnahme ist nichts zu sehen
        CHECK(fileLine->isHidden());
        CHECK(choice->isHidden());
        CHECK(rootNote->isHidden());
        CHECK(loop->isHidden());
        CHECK(slider("creatorFineTune")->isHidden());
        CHECK(slider("creatorSampleStart")->isHidden());
        CHECK(slider("creatorLoopFrom")->isHidden());
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK(imageTitle->text() == QStringLiteral("One cycle"));
        CHECK(hint->isHidden());
        CHECK(image->grip(CurveImage::HandleStart) < 0.0);

        // --- Waveform: Sample — die Zeilen kommen, Voices, Detune und Vibrato gehen
        const int alsSample = waveform->findData(static_cast<int>(Oscillation::Sample));
        REQUIRE(alsSample >= 0);
        CHECK(waveform->itemText(alsSample) == QStringLiteral("Sample"));
        waveform->setCurrentIndex(alsSample);
        Q_EMIT waveform->activated(alsSample);
        CHECK(creator.layer().oscillation == Oscillation::Sample);
        CHECK(creator.layer().hold == 1.0);  // eine Aufnahme klingt zuerst, wie sie ist
        CHECK_FALSE(fileLine->isHidden());
        CHECK_FALSE(choice->isHidden());
        CHECK_FALSE(rootNote->isHidden());
        CHECK_FALSE(loop->isHidden());
        CHECK_FALSE(slider("creatorFineTune")->isHidden());
        CHECK_FALSE(slider("creatorSampleStart")->isHidden());
        CHECK_FALSE(slider("creatorLoopFrom")->isHidden());
        CHECK_FALSE(slider("creatorLoopTo")->isHidden());
        for (const char* path : {"creatorVoices", "creatorDetune", "creatorVibratoRate", "creatorVibratoDepth",
                                "creatorVibratoDelay", "creatorDamping", "creatorHarmonic2"})
        {
            CAPTURE(path);
            CHECK(slider(path)->isHidden());
        }
        for (const char* stays : {"creatorTranspose", "creatorStartOffset"})
        {
            CAPTURE(stays);
            CHECK_FALSE(slider(stays)->isHidden());
        }
        // Level und Envelope haben seit Stufe 16c ihren Kasten in der Zeile Signal path
        CHECK(slider("creatorLevel")->isHidden());
        CHECK(slider("creatorPan")->isHidden());  // Pan steht im Kasten Level (Stufe 18)
        creator.selectPosition(InstrumentCreator::kPositionLevel);
        CHECK_FALSE(slider("creatorLevel")->isHidden());
        CHECK_FALSE(slider("creatorPan")->isHidden());
        CHECK(slider("creatorTranspose")->isHidden());
        selectEffectBlock<LayerEnvelope>(creator);
        for (const char* stays : {"creatorAttack", "creatorDecay", "creatorSustain", "creatorRelease"})
        {
            CAPTURE(stays);
            CHECK_FALSE(slider(stays)->isHidden());
        }
        creator.selectPosition(InstrumentCreator::kPositionSource);
        CHECK(fileLine->text() == QStringLiteral("(none)"));
        CHECK(imageTitle->text() == QStringLiteral("The sample — choose a file"));
        CHECK_FALSE(hint->isHidden());
        CHECK(image->values().empty());
        CHECK_FALSE(loop->isEnabled());
        CHECK_FALSE(slider("creatorSampleStart")->isEnabled());
        CHECK(requested.isEmpty());  // nichts genannt: nichts zu laden
        CHECK(creator.sampleLengthMs() == 0.0);
        auto* list = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        REQUIRE(list != nullptr);
        CHECK(list->item(0)->text().startsWith(QStringLiteral("Layer 1 · Sample")));

        // --- File..., kopiert (S2 a): das Sample liegt bei den eigenen und heisst user:<name>
        const QString source = file(QStringLiteral("quelle/Cello A3.wav"), "AAAA");
        REQUIRE(creator.takeSampleFile(source, true));
        CHECK(creator.layer().sample == QStringLiteral("user:cello_a3"));
        CHECK(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("samples/cello_a3.wav"))));
        CHECK(requested == QStringList{QStringLiteral("user:cello_a3")});  // einmal verlangt, dann gemerkt
        CHECK(creator.sampleLengthMs() == doctest::Approx(2000.0));
        CHECK(fileLine->text() == QStringLiteral("cello_a3.wav · 2.0 s · My samples"));
        CHECK(imageTitle->text() == QStringLiteral("The sample"));
        CHECK(image->values().size() == 400);
        CHECK(image->grip(CurveImage::HandleStart) == doctest::Approx(0.0));
        CHECK(image->grip(CurveImage::HandleFrom) < 0.0);  // noch kein Sustain loop
        CHECK(slider("creatorSampleStart")->isEnabled());
        CHECK(slider("creatorSampleStart")->maximum() == 2000);
        CHECK(slider("creatorLoopTo")->maximum() == 2000);
        CHECK_FALSE(slider("creatorLoopFrom")->isEnabled());  // erst mit dem Haken
        CHECK(loop->isEnabled());
        CHECK(creator.changed());

        // --- Root note und Fine tune
        CHECK(rootNote->currentData().toInt() == 60);
        CHECK(rootNote->currentText() == QStringLiteral("C4"));
        const int a3 = rootNote->findData(57);
        rootNote->setCurrentIndex(a3);
        Q_EMIT rootNote->activated(a3);
        CHECK(creator.layer().rootNote == 57);
        CHECK(rootNote->currentText() == QStringLiteral("A3"));
        slider("creatorFineTune")->setValue(12);
        CHECK(creator.layer().fineCent == doctest::Approx(12.0));

        // --- Detect (Schritt 3): messen und vorschlagen — uebernommen wird erst mit Apply
        auto* detect = creator.findChild<QPushButton*>(QStringLiteral("creatorDetect"));
        auto* measuredText = creator.findChild<QLabel*>(QStringLiteral("creatorDetected"));
        auto* apply = creator.findChild<QPushButton*>(QStringLiteral("creatorDetectApply"));
        auto* reference = creator.findChild<QCheckBox*>(QStringLiteral("creatorReferenceTone"));
        REQUIRE(detect != nullptr);
        REQUIRE(measuredText != nullptr);
        REQUIRE(apply != nullptr);
        REQUIRE(reference != nullptr);
        CHECK_FALSE(detect->isHidden());
        CHECK(detect->isEnabled());
        CHECK(measuredText->isHidden());  // noch nichts gemessen
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.measured().found);
        CHECK_FALSE(creator.applyMeasured());
        creator.changeLayer([](Layer& s) { s.rootNote = 60; });  // absichtlich falsch gestellt
        detect->click();
        REQUIRE(creator.measured().found);
        CHECK(creator.measured().height == 57);  // die Aufnahme des Tests: 220 Hz
        CHECK_FALSE(measuredText->isHidden());
        CHECK(measuredText->text() == QStringLiteral("Detected: A3"));
        CHECK_FALSE(apply->isHidden());
        CHECK(creator.layer().rootNote == 60);  // gemessen ist noch nicht uebernommen
        CHECK(creator.layer().fineCent == doctest::Approx(12.0));
        apply->click();
        CHECK(creator.layer().rootNote == 57);
        CHECK(creator.layer().fineCent == doctest::Approx(0.0));
        CHECK(rootNote->currentText() == QStringLiteral("A3"));
        CHECK(slider("creatorFineTune")->value() == 0);
        CHECK(measuredText->text() == QStringLiteral("Detected: A3"));  // das Ergebnis bleibt stehen

        // --- Sample start: am Regler und im Bild (der rote Griff)
        slider("creatorSampleStart")->setValue(500);
        CHECK(creator.layer().sampleStartMs == doctest::Approx(500.0));
        CHECK(image->grip(CurveImage::HandleStart) == doctest::Approx(0.25));
        image->resize(260, 96);
        CHECK(image->handleAt(image->xOf(0.25)) == CurveImage::HandleStart);
        CHECK(image->handleAt(image->xOf(0.25) + CurveImage::kHandleReach) == CurveImage::HandleStart);
        CHECK(image->handleAt(image->xOf(0.25) + CurveImage::kHandleReach + 2) == CurveImage::NoHandle);
        drag(*image, QPoint(image->xOf(0.25), 40), QPoint(image->xOf(0.5), 40));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(1000.0).epsilon(0.02));
        CHECK(slider("creatorSampleStart")->value() == static_cast<int>(creator.layer().sampleStartMs));
        // daneben gegriffen: nichts geschieht
        drag(*image, QPoint(image->xOf(0.9), 40), QPoint(image->xOf(0.1), 40));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(1000.0).epsilon(0.02));

        // --- Sustain loop: beim ersten Einschalten der mittlere Teil; von bleibt unter bis
        loop->setChecked(true);
        CHECK(creator.layer().loop);
        CHECK(creator.layer().loopFromMs == doctest::Approx(500.0));
        CHECK(creator.layer().loopToMs == doctest::Approx(1500.0));
        CHECK(slider("creatorLoopFrom")->isEnabled());
        CHECK(image->grip(CurveImage::HandleFrom) == doctest::Approx(0.25));
        CHECK(image->grip(CurveImage::HandleTo) == doctest::Approx(0.75));
        slider("creatorLoopFrom")->setValue(1800);
        CHECK(creator.layer().loopFromMs == doctest::Approx(1499.0));
        CHECK(slider("creatorLoopFrom")->value() == 1499);
        slider("creatorLoopFrom")->setValue(400);
        slider("creatorLoopTo")->setValue(100);
        CHECK(creator.layer().loopToMs == doctest::Approx(401.0));
        slider("creatorLoopTo")->setValue(1500);
        // der blaue Griff rechts, im Bild gezogen
        drag(*image, QPoint(image->xOf(0.75), 40), QPoint(image->xOf(0.9), 40));
        CHECK(creator.layer().loopToMs == doctest::Approx(1800.0).epsilon(0.02));
        CHECK(creator.layer().loopFromMs == doctest::Approx(400.0));
        // aus und wieder an: die Stellen bleiben
        loop->setChecked(false);
        CHECK_FALSE(creator.layer().loop);
        CHECK(image->grip(CurveImage::HandleFrom) < 0.0);
        loop->setChecked(true);
        CHECK(creator.layer().loopFromMs == doctest::Approx(400.0));

        // --- Anspielen: die Vorhoer-Datei traegt die Schicht, wie sie steht
        QStringList tones;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator, [&](const QString& soundRef, const Pattern& notes, int) {
            tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
        });
        REQUIRE(creator.audition(57));
        Instrument previewed;
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
        CHECK(previewed.layers[0] == creator.layer());

        // --- Reference tone: die Sample-Schicht allein, dazu ein Sinus derselben Note
        CHECK_FALSE(reference->isHidden());
        CHECK_FALSE(creator.referenceTone());
        creator.change([](Instrument& i) { i.layers.push_back(Layer{}); });  // eine zweite Schicht: sie spielt nicht mit
        creator.changeLayer([](Layer& s) { s.offsetSemitones = 12; });
        reference->setChecked(true);
        CHECK(creator.referenceTone());
        REQUIRE(creator.audition(57));
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
        REQUIRE(previewed.layers.size() == 2);
        CHECK(previewed.layers[0] == creator.layer());
        CHECK(previewed.layers[1].name == QStringLiteral("Reference tone"));
        CHECK(previewed.layers[1].oscillation == Oscillation::Sinus);
        CHECK(previewed.layers[1].offsetSemitones == 12);  // die Note, die die Schicht spielen soll
        CHECK(previewed.layers[1].overtones.empty());
        // bei einer gerechneten Schicht gibt es ihn nicht: der Haken ist weg und gilt nicht
        creator.select(1);
        CHECK(reference->isHidden());
        CHECK(detect->isHidden());
        CHECK(measuredText->isHidden());
        REQUIRE(creator.audition(57));
        REQUIRE(holeInstrument(InstrumentCreator::previewFile(), previewed));
        CHECK(previewed.layers.size() == 2);
        CHECK(previewed.layers[1].name.isEmpty());  // das Instrument, wie es ist
        creator.select(0);
        CHECK_FALSE(measuredText->isHidden());  // zurueck bei der Schicht, an der gemessen wurde
        creator.setReferenceTone(false);
        CHECK_FALSE(reference->isChecked());
        creator.change([](Instrument& i) { i.layers.resize(1); });  // die zweite Schicht wieder weg
        creator.changeLayer([](Layer& s) { s.offsetSemitones = 0; });
        REQUIRE(creator.instrument().layers.size() == 1);
        REQUIRE(creator.layer().oscillation == Oscillation::Sample);

        // --- gespeichert und wieder geoeffnet: alles ist noch da
        const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("cello.lvinst"));
        REQUIRE(creator.saveAs(filePath));
        Instrument loaded;
        REQUIRE(loadInstrument(filePath, loaded));
        CHECK(loaded.layers[0] == creator.layer());
        creator.openInstrument(loaded);
        CHECK(fileLine->text() == QStringLiteral("cello_a3.wav · 2.0 s · My samples"));
        CHECK(rootNote->currentText() == QStringLiteral("A3"));
        CHECK(loop->isChecked());

        // --- File..., am Ort gelassen: die Schicht nennt den Pfad; eine andere Aufnahme beginnt von vorn
        const QString other = file(QStringLiteral("quelle/andere.wav"), "BBBBBB");
        REQUIRE(creator.takeSampleFile(other, false));
        CHECK(creator.layer().sample == other);
        CHECK(creator.layer().sampleStartMs == 0.0);
        CHECK_FALSE(creator.layer().loop);
        CHECK(creator.layer().rootNote == 57);  // der Grundton bleibt, bis man ihn stellt
        CHECK(fileLine->text() == QStringLiteral("andere.wav · 2.0 s"));
        CHECK(QDir(tmp.path()).filePath(QStringLiteral("samples")) == ownSampleFolder());
        CHECK(QDir(ownSampleFolder()).entryList(QDir::Files).size() == 1);  // nichts dazukopiert
        // was sich nicht kopieren laesst
        CHECK_FALSE(creator.takeSampleFile(QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav")), true));
        CHECK(creator.layer().sample == other);
        // was an der vorigen Aufnahme gemessen wurde, gilt fuer diese nicht
        CHECK(measuredText->isHidden());
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.measured().found);

        // --- Detect ohne klaren Ton: Rauschen — es steht da, zu uebernehmen gibt es nichts
        const QString noise = file(QStringLiteral("quelle/rauschen.wav"), "CC");
        {
            std::vector<float> data(2 * 48000);
            std::uint32_t x = 4711u;
            for (std::size_t t = 0; t < 48000; ++t)
            {
                x = x * 1664525u + 1013904223u;
                data[2 * t] = data[2 * t + 1] = static_cast<float>(0.8 * (static_cast<double>(x >> 8) / 8388608.0 - 1.0));
            }
            rememberSampleData(noise, 48000, std::move(data));
        }
        REQUIRE(creator.takeSampleFile(noise, false));
        CHECK_FALSE(creator.measure());
        CHECK_FALSE(measuredText->isHidden());
        CHECK(measuredText->text() == QStringLiteral("No clear pitch found"));
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.applyMeasured());
        CHECK(creator.layer().rootNote == 57);
        REQUIRE(creator.takeSampleFile(other, false));

        // --- Record... (Stufe 11b): das Fenster „Record sample" — Save and use setzt die Aufnahme in die Schicht
        auto* recordButton = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleRecord"));
        REQUIRE(recordButton != nullptr);
        CHECK_FALSE(recordButton->isHidden());
        CHECK(creator.recordingWindow() == nullptr);
        // ohne Engine: das Fenster oeffnet sich und sagt, dass es nicht aufnehmen kann
        REQUIRE(creator.openRecording(false));
        RecordingWindow* recording = creator.recordingWindow();
        REQUIRE(recording != nullptr);
        CHECK(recording->findChild<QLabel*>(QStringLiteral("recordState"))->text() ==
              QStringLiteral("No audio engine — recording is not available"));
        // mit Engine: gefragt wird beim Oeffnen
        fake::RecordingEngine recordingEngine;
        recordingEngine.inputs = {fake::input(0, QStringLiteral("Default"), true)};
        creator.setEngineProvider([&recordingEngine]() -> IAudioEngine* { return &recordingEngine; });
        REQUIRE(creator.openRecording(false));
        CHECK(creator.recordingWindow() == recording);  // dasselbe Fenster, kein zweites
        CHECK(recording->findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        CHECK(recording->suggestedTitle() == QStringLiteral("Recording"));
        {
            std::vector<float> tone(2 * 48000);  // eine Sekunde
            for (std::size_t t = 0; t < 48000; ++t)
                tone[2 * t] = tone[2 * t + 1] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0));
            recording->setRecording(std::move(tone), 48000);
        }
        requested.clear();
        creator.changeLayer([](Layer& s) { s.sampleStartMs = 100.0; });
        CHECK(recording->saveAs(QStringLiteral("Mein Ton")) == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sampleStartMs == 0.0);  // eine andere Aufnahme beginnt von vorn
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 48000);
        CHECK(requested == QStringList{QStringLiteral("user:mein_ton")});  // das Bild verlangt die neue Aufnahme
        CHECK(fileLine->text().startsWith(QStringLiteral("mein_ton.wav · ")));
        CHECK(fileLine->text().endsWith(QStringLiteral(" · My samples")));
        CHECK(measuredText->isHidden());  // was gemessen war, galt der Aufnahme davor
        // Record... noch einmal: von vorn, mit dem naechsten freien Namen
        REQUIRE(creator.openRecording(false));
        CHECK(recording->frames() == 0);
        CHECK(recording->suggestedTitle() == QStringLiteral("Recording"));
        // dasselbe Sample neu aufgenommen (seit Stufe 17 ueber Save an einem geoeffneten):
        // die Schicht nennt dasselbe, die Daten werden neu verlangt
        recording->edit(QStringLiteral("user:mein_ton"), std::vector<float>(2 * 48000, 0.1f), 48000);
        recording->setRecording(std::vector<float>(2 * 24000, 0.25f), 48000);
        requested.clear();
        CHECK(recording->save() == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(requested == QStringList{QStringLiteral("user:mein_ton")});

        // --- Edit... (Stufe 17b; M1 a, M3 a, M4 a): was die Schicht spielt, im selben Fenster zuschneiden
        auto* editButton = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleEdit"));
        REQUIRE(editButton != nullptr);
        CHECK(editButton->text() == QStringLiteral("Edit..."));
        CHECK_FALSE(editButton->isHidden());
        CHECK(editButton->isEnabled());
        CHECK(creator.editObstacle().isEmpty());
        REQUIRE(creator.openEditing(false));
        CHECK(creator.recordingWindow() == recording);  // dasselbe Fenster wie bei Record...
        CHECK(recording->soundRef() == QStringLiteral("user:mein_ton"));
        CHECK(recording->windowTitle() == QStringLiteral("Edit sample – mein_ton"));
        CHECK(recording->frames() == 96000);  // die zwei Sekunden, die der Test herausgibt
        CHECK(recording->excerpt() == Excerpt{0, 96000});
        CHECK(recording->findChild<QPushButton*>(QStringLiteral("recordSave"))->isEnabled());
        // Save, vorn 250 ms weg: Sample start und die Schleife ruecken mit, die Daten werden neu verlangt
        creator.changeLayer([](Layer& s) {
            s.sampleStartMs = 400.0;
            s.loop = true;
            s.loopFromMs = 600.0;
            s.loopToMs = 1200.0;
        });
        recording->setExcerpt({12000, 72000});
        requested.clear();
        CHECK(recording->save() == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(150.0));
        CHECK(creator.layer().loop);
        CHECK(creator.layer().loopFromMs == doctest::Approx(350.0));
        CHECK(creator.layer().loopToMs == doctest::Approx(950.0));
        CHECK(requested == QStringList{QStringLiteral("user:mein_ton")});
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 60000);
        // Save as..., weiter vorn geschnitten als der Einsatz: er bleibt bei null; die Schicht spielt die Kopie
        REQUIRE(creator.openEditing(false));
        recording->setExcerpt({24000, 96000});
        CHECK(recording->suggestedTitle() == QStringLiteral("mein_ton 2"));
        CHECK(recording->saveAs(recording->suggestedTitle()) == QStringLiteral("user:mein_ton_2"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton_2"));
        CHECK(creator.layer().sampleStartMs == 0.0);
        CHECK(creator.layer().loopFromMs == 0.0);
        CHECK(creator.layer().loopToMs == doctest::Approx(450.0));
        CHECK(creator.layer().loop);
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 60000);  // unberuehrt
        CHECK(fileLine->text().startsWith(QStringLiteral("mein_ton_2.wav · ")));
        // die Schleife ganz weggeschnitten: sie ist aus
        REQUIRE(creator.openEditing(false));
        recording->setExcerpt({48000, 96000});
        CHECK(recording->save() == QStringLiteral("user:mein_ton_2"));
        CHECK_FALSE(creator.layer().loop);
        // ein Klang des Kits: schreibgeschuetzt — Save ist grau, Save as... legt ihn zu den eigenen
        creator.setSample(QStringLiteral("kit:kick"));
        REQUIRE(QFileInfo::exists(sampleFile(QStringLiteral("kit:kick"))));
        CHECK(editButton->isEnabled());
        REQUIRE(creator.openEditing(false));
        CHECK(recording->windowTitle() == QStringLiteral("Edit sample – kick"));
        CHECK(recording->origin() == RecordingWindow::Origin::Bundled);
        CHECK_FALSE(recording->findChild<QPushButton*>(QStringLiteral("recordSave"))->isEnabled());
        CHECK(recording->save().isEmpty());
        recording->setExcerpt({0, 24000});
        CHECK(recording->saveAs(QStringLiteral("Mein Kick")) == QStringLiteral("user:mein_kick"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_kick"));
        // Record... nach Edit...: wieder von vorn, ohne Sample
        REQUIRE(creator.openRecording(false));
        CHECK(recording->soundRef().isEmpty());
        CHECK(recording->windowTitle() == QStringLiteral("Record sample"));
        // laenger als 30 Sekunden: Edit... oeffnet es nicht und sagt, warum
        const QString longLength = file(QStringLiteral("quelle/lang.wav"), "DD");
        rememberSampleData(longLength, 48000, std::vector<float>(2 * 48000 * 31, 0.1f));
        REQUIRE(creator.takeSampleFile(longLength, false));
        CHECK(editButton->isEnabled());
        CHECK_FALSE(creator.openEditing(false));
        CHECK(creator.editObstacle() == QStringLiteral("This sample is longer than 30 s. Edit... works on samples up to 30 s."));
        // ohne Sample: grau, nichts zu oeffnen
        creator.setSample(QString());
        CHECK_FALSE(editButton->isEnabled());
        CHECK_FALSE(creator.openEditing(false));
        CHECK(creator.editObstacle().isEmpty());
        creator.setSample(QStringLiteral("user:mein_ton"));

        // --- ein Sample, das es nicht gibt: die Zeile sagt es, gefragt wird einmal
        requested.clear();
        creator.setSample(QStringLiteral("user:gibt_es_nicht"));
        CHECK(fileLine->text() == QStringLiteral("gibt_es_nicht (not found)"));
        CHECK(imageTitle->text() == QStringLiteral("The sample (not found)"));
        CHECK(image->values().empty());
        CHECK_FALSE(loop->isEnabled());
        CHECK_FALSE(detect->isEnabled());  // ohne Aufnahme nichts zu messen
        CHECK_FALSE(creator.measure());
        CHECK(creator.sampleLengthMs() == 0.0);
        slider("creatorFineTune")->setValue(-5);  // ein Zug an einem Regler fragt nicht wieder
        CHECK(requested == QStringList{QStringLiteral("user:gibt_es_nicht")});

        // --- die Wahl aus S2 a wird gemerkt und laesst sich zuruecknehmen
        CHECK(sampleCopyChoice() == SampleCopy::Ask);
        setSampleCopyChoice(SampleCopy::Copy);
        CHECK(sampleCopyChoice() == SampleCopy::Copy);
        setSampleCopyChoice(SampleCopy::InPlace);
        CHECK(sampleCopyChoice() == SampleCopy::InPlace);
        setSampleCopyChoice(SampleCopy::Ask);
        CHECK(sampleCopyChoice() == SampleCopy::Ask);

        // --- zurueck zu einer gerechneten Schicht: die Zeilen gehen wieder
        const int alsSinus = waveform->findData(static_cast<int>(Oscillation::Sinus));
        waveform->setCurrentIndex(alsSinus);
        Q_EMIT waveform->activated(alsSinus);
        CHECK(fileLine->isHidden());
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK(imageTitle->text() == QStringLiteral("One cycle"));
        CHECK(image->grip(CurveImage::HandleStart) < 0.0);
        CHECK(image->values().size() > 300);
        CHECK(recordButton->isHidden());
        CHECK_FALSE(creator.openRecording(false));  // Record... gibt es nur bei einer Sample-Schicht

        if (const QString target = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_SAMPLE_BILD"); !target.isEmpty())
        {
            // wie in der Skizze: eine Sample-Schicht mit Sustain loop, darunter ein Sinus
            forgetSampleData();  // fuer das Bild eine Aufnahme, die ausklingt
            InstrumentCreator shown;
            QObject::connect(&shown, &InstrumentCreator::sampleRequested, &shown, [](const QString& soundRef) {
                std::vector<float> data(2 * 115200);  // 2,4 Sekunden, klingt aus
                for (std::size_t t = 0; t < 115200; ++t)
                    data[2 * t] = data[2 * t + 1] =
                        static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0) *
                                           std::exp(-static_cast<double>(t) / 60000.0) * std::min(1.0, static_cast<double>(t) / 2400.0));
                rememberSampleData(soundRef, 48000, std::move(data));
            });
            Instrument cello;
            cello.title = QStringLiteral("My Cello");
            cello.art = QStringLiteral("strings");
            cello.genres = {QStringLiteral("Ambient")};
            cello.description = QStringLiteral("One recorded cello note");
            Layer& s = cello.layers[0];
            s.name = QStringLiteral("Cello");
            s.oscillation = Oscillation::Sample;
            s.sample = QStringLiteral("user:cello_a3");
            s.rootNote = 57;
            s.fineCent = 12.0;
            s.sampleStartMs = 20.0;
            s.loop = true;
            s.loopFromMs = 1100.0;
            s.loopToMs = 1850.0;
            s.hold = 1.0;
            s.releaseMs = 300.0;
            Layer body;
            body.name = QStringLiteral("Body");
            cello.layers.push_back(body);
            shown.openInstrument(cello);
            (void)shown.measure();  // damit das Ergebnis von Detect im Bild steht
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
        }
    }

    TEST_CASE("Instrument Creator: the row Signal path — select boxes; Add; Move; Remove and drag")
    {
        // Stufe 16c (S118); Skizze gebilligt, Entscheid Patrik S1 a. Ohne gezeigtes Fenster.
        // `LUMIVIZ_CREATOR_PATH_BILD=<datei.png>` legt zwei Bilder ab: die Schicht aus der Skizze mit
        // gewaehltem Filter, und (mit `_8` im Namen) dieselbe mit acht Bausteinen.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        const auto slider = [&](const char* id) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(id));
            REQUIRE(s != nullptr);
            return s;
        };
        const auto button = [&](const char* id) {
            auto* k = creator.findChild<QPushButton*>(QString::fromLatin1(id));
            REQUIRE(k != nullptr);
            return k;
        };
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);  // breit genug fuer eine Zeile: die Kaesten stehen nebeneinander
        auto* title = creator.findChild<QLabel*>(QStringLiteral("creatorPathTitle"));
        auto* box = creator.findChild<QLabel*>(QStringLiteral("creatorBlockTitle"));
        auto* waveform = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        auto* art = creator.findChild<QComboBox*>(QStringLiteral("creatorFilterType"));
        REQUIRE(title != nullptr);
        REQUIRE(box != nullptr);
        REQUIRE(waveform != nullptr);
        REQUIRE(art != nullptr);
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorPathHint")) != nullptr);  // sagt, dass man klicken und ziehen kann
        const auto names = [&] {
            QStringList all;
            for (const PathBox& single : path->boxes()) all << single.title;
            return all;
        };
        const auto series = [&]() -> const std::vector<LayerEffectBlock>& { return creator.layer().series; };

        // --- ein neues Instrument: Source, Envelope, Level — Source ist gewaehlt und zeigt den Oscillator
        Instrument fresh;
        fresh.title = QStringLiteral("Fresh");
        creator.openInstrument(fresh);
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(path->selected() == 0);
        CHECK(title->text() == QString::fromUtf8("Signal path — Layer 1"));
        CHECK(box->text() == QStringLiteral("Source"));
        CHECK(path->boxes()[0].value == QStringLiteral("Sine"));
        CHECK(path->boxes()[1].dashed);  // die Envelope gibt es genau einmal
        CHECK(path->boxes()[1].value == QStringLiteral("Decay 200 ms"));
        CHECK(path->boxes()[2].value == QStringLiteral("100 %"));
        CHECK(path->addPossible());
        CHECK(path->addText() == QStringLiteral("+ Add"));
        CHECK_FALSE(waveform->isHidden());
        CHECK_FALSE(slider("creatorTranspose")->isHidden());
        CHECK(slider("creatorAttack")->isHidden());
        CHECK(slider("creatorLevel")->isHidden());
        CHECK(button("creatorBlockLeft")->isHidden());  // Source laesst sich weder schieben noch entfernen
        CHECK(button("creatorBlockRemove")->isHidden());
        CHECK_FALSE(path->draggable(0));
        CHECK(path->draggable(1));
        CHECK_FALSE(path->draggable(2));

        // --- ein Klick auf Level: nur sein Regler
        click(*path, path->boxRect(2).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        CHECK(box->text() == QStringLiteral("Level"));
        CHECK_FALSE(slider("creatorLevel")->isHidden());
        CHECK(waveform->isHidden());
        CHECK(button("creatorBlockRemove")->isHidden());
        slider("creatorLevel")->setValue(80);
        CHECK(path->boxes()[2].value == QStringLiteral("80 %"));

        // --- ein Klick auf Envelope: Attack bis Release; sie laesst sich nicht entfernen
        click(*path, path->boxRect(1).center());
        CHECK(creator.position() == 0);
        CHECK(box->text() == QStringLiteral("Envelope"));
        CHECK_FALSE(slider("creatorAttack")->isHidden());
        CHECK_FALSE(slider("creatorRelease")->isHidden());
        CHECK(slider("creatorLevel")->isHidden());
        CHECK_FALSE(button("creatorBlockRemove")->isHidden());
        CHECK_FALSE(button("creatorBlockRemove")->isEnabled());
        CHECK_FALSE(button("creatorBlockLeft")->isEnabled());  // der einzige Baustein
        CHECK_FALSE(button("creatorBlockRight")->isEnabled());
        CHECK_FALSE(creator.removeEffectBlock());
        slider("creatorDecay")->setValue(21);
        CHECK(path->boxes()[1].value == QStringLiteral("Decay 210 ms"));

        // --- Add: ein Filter kommt hinter den gewaehlten und ist gewaehlt
        REQUIRE(creator.insertFilter());
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Filter"), QStringLiteral("Level")});
        CHECK(creator.position() == 1);
        CHECK(path->selected() == 2);
        CHECK(box->text() == QStringLiteral("Filter"));
        CHECK(actual<LayerEnvelope>(series()[0]));
        CHECK(std::get<LayerFilter>(series()[1]) == LayerFilter{FilterArt::LowPass, 4.0, 0.0, 0.0});  // zu hoeren, nicht offen
        CHECK(path->boxes()[2].value == QString::fromUtf8("Low-pass ×4.0"));
        CHECK_FALSE(slider("creatorCutoff")->isHidden());
        CHECK(slider("creatorCutoff")->value() == 40);
        CHECK(slider("creatorAttack")->isHidden());
        slider("creatorCutoff")->setValue(23);
        art->setCurrentIndex(art->findText(QStringLiteral("High-pass")));
        Q_EMIT art->activated(art->currentIndex());
        CHECK(std::get<LayerFilter>(series()[1]) == LayerFilter{FilterArt::HighPass, 2.3, 0.0, 0.0});
        CHECK(path->boxes()[2].value == QString::fromUtf8("High-pass ×2.3"));

        // --- ← Move: der Filter rueckt vor die Envelope
        CHECK(button("creatorBlockLeft")->isEnabled());
        CHECK_FALSE(button("creatorBlockRight")->isEnabled());
        button("creatorBlockLeft")->click();
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Filter"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(creator.position() == 0);  // er bleibt gewaehlt
        CHECK_FALSE(button("creatorBlockLeft")->isEnabled());
        CHECK(button("creatorBlockRight")->isEnabled());

        // --- Add bei gewaehltem Source: vorn
        click(*path, path->boxRect(0).center());
        REQUIRE(creator.insertDrive());
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Drive"), QStringLiteral("Filter"), QStringLiteral("Envelope"),
                                     QStringLiteral("Level")});
        CHECK(creator.position() == 0);
        CHECK(slider("creatorDrive")->value() == 30);
        CHECK_FALSE(slider("creatorDrive")->isHidden());
        slider("creatorDrive")->setValue(40);
        CHECK(path->boxes()[1].value == QStringLiteral("40 %"));
        CHECK(std::get<LayerDrive>(series()[0]).value == doctest::Approx(0.4));

        // --- ziehen: Drive hinter die Envelope (der Kick aus §4h) — er ist danach gewaehlt
        drag(*path, path->boxRect(1).center(), path->boxRect(3).center());
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Filter"), QStringLiteral("Envelope"), QStringLiteral("Drive"),
                                     QStringLiteral("Level")});
        CHECK(creator.position() == 2);
        CHECK(actual<LayerDrive>(series()[2]));
        // die Envelope laesst sich auch ziehen; ein fester Kasten nicht
        drag(*path, path->boxRect(2).center(), path->boxRect(1).center());
        CHECK(actual<LayerEnvelope>(series()[0]));
        CHECK(creator.position() == 0);
        const std::vector<LayerEffectBlock> previous = series();
        drag(*path, path->boxRect(0).center(), path->boxRect(2).center());
        CHECK(series() == previous);
        CHECK(creator.position() == InstrumentCreator::kPositionSource);  // der Klick hat ihn nur gewaehlt
        // ein Klick ohne Zug verschiebt nichts
        click(*path, path->boxRect(3).center());
        CHECK(series() == previous);
        CHECK(creator.position() == 2);

        // --- Remove: der gewaehlte Baustein geht, gewaehlt ist danach sein Nachbar
        CHECK(button("creatorBlockRemove")->isEnabled());
        button("creatorBlockRemove")->click();
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Filter"), QStringLiteral("Level")});
        CHECK(creator.position() == 1);

        // --- zwei Filter: jeder hat seine Werte, die Regler stellen den gewaehlten
        REQUIRE(creator.insertFilter());
        CHECK(creator.position() == 2);
        slider("creatorCutoff")->setValue(80);
        CHECK(std::get<LayerFilter>(series()[2]).partial == doctest::Approx(8.0));
        CHECK(std::get<LayerFilter>(series()[1]).partial == doctest::Approx(2.3));
        CHECK(std::get<LayerFilter>(series()[1]).art == FilterArt::HighPass);
        click(*path, path->boxRect(2).center());  // der erste Filter
        CHECK(slider("creatorCutoff")->value() == 23);
        CHECK(art->currentText() == QStringLiteral("High-pass"));
        click(*path, path->boxRect(3).center());  // der zweite
        CHECK(slider("creatorCutoff")->value() == 80);
        CHECK(art->currentText() == QStringLiteral("Low-pass"));
        // „open": der Kasten steht matt da — der Filter bleibt in der Reihe
        slider("creatorCutoff")->setValue(0);
        CHECK(path->boxes()[3].value == QStringLiteral("open"));
        CHECK(path->boxes()[3].matt);
        CHECK(series().size() == 3);
        slider("creatorCutoff")->setValue(80);

        // --- der Titel traegt den Namen der Schicht; Source nennt die Schwingung und den Weg der Tonhoehe
        creator.changeLayer([](Layer& s) {
            s.name = QStringLiteral("Body");
            s.pitchStartHt = 22.0;
        });
        CHECK(title->text() == QString::fromUtf8("Signal path — Layer 1 \"Body\""));
        CHECK(path->boxes()[0].value == QString::fromUtf8("Sine ↓ 22 st"));
        // die Saite hat keinen Filter: der Kasten sagt es
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
        CHECK(path->boxes()[2].value == QStringLiteral("skipped"));
        CHECK(path->boxes()[2].matt);
        CHECK(path->boxes()[0].value == QString::fromUtf8("Plucked string · Classic"));  // nennt das Verfahren (Stufe 23e)
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sinus; });

        // --- hoechstens acht (K4 a): danach ist Add grau, und nichts kommt mehr dazu
        while (series().size() < static_cast<std::size_t>(kEffectBlocksMax)) REQUIRE(creator.insertDrive());
        CHECK_FALSE(creator.insertDrive());
        CHECK_FALSE(creator.insertFilter());
        CHECK(series().size() == 8);
        CHECK(path->boxes().size() == 10);
        CHECK_FALSE(path->addPossible());
        CHECK(path->addText() == QStringLiteral("8 of 8"));
        CHECK(std::count_if(series().begin(), series().end(), actual<LayerEnvelope>) == 1);
        // in schmaler Breite bricht die Reihe um
        // ein nicht gezeigtes Widget erfaehrt von seiner Groesse erst beim Zeigen: hier von Hand
        const auto width = [&](int b) {
            path->resize(b, 40);
            QResizeEvent event(path->size(), QSize());
            QCoreApplication::sendEvent(path, &event);
        };
        CHECK(path->rows() == 1);
        width(420);
        CHECK(path->rows() >= 2);
        CHECK(path->boxRect(9).top() > path->boxRect(0).top());
        width(1400);
        // was die Zeile zeigt, ist was gespeichert wird
        Instrument loaded;
        REQUIRE(fromJson(alsJson(creator.instrument()), loaded));
        CHECK(loaded.layers[0].series == series());

        // --- eine andere Schicht beginnt bei Source
        click(*path, path->boxRect(4).center());
        CHECK(creator.position() == 3);
        REQUIRE(creator.newLayer());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(title->text() == QString::fromUtf8("Signal path — Layer 2"));
        creator.select(0);
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(path->boxes().size() == 10);

        // --- ein altes Instrument oeffnet als Filter, Drive, Envelope — nur was es hat
        const Instrument* bass = findInstrument(QStringLiteral("acid_bass"));
        REQUIRE(bass != nullptr);
        creator.openInstrument(*bass);
        CHECK(names().first() == QStringLiteral("Source"));
        CHECK(names().contains(QStringLiteral("Filter")));
        CHECK(names().last() == QStringLiteral("Level"));
        CHECK_FALSE(creator.changed());  // ansehen und Kaesten waehlen aendert nichts
        click(*path, path->boxRect(1).center());
        CHECK_FALSE(creator.changed());

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_PATH_BILD"); !target.isEmpty())
        {
            // wie in der Skizze: Sine, die faellt, durch High-pass, Drive und Envelope
            Instrument sketch;
            sketch.title = QStringLiteral("Sketch");
            Layer& s = sketch.layers[0];
            s.name = QStringLiteral("Body");
            s.pitchStartHt = 22.0;
            s.decayMs = 210.0;
            s.series = {LayerFilter{FilterArt::HighPass, 2.3, 0.0, 0.15}, LayerDrive{0.4}, LayerEnvelope{}};
            InstrumentCreator shown;
            shown.openInstrument(sketch);
            shown.selectPosition(0);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
            shown.selectPosition(InstrumentCreator::kPositionSource);
            while (shown.insertDrive()) {}
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_8.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34d: a core layer — Core; Body; Level; the table to look at; Save as bit for bit")
    {
        // FU3 a (Patrik S175), Skizze §6a (CK1 a): der mitgelieferte Fluegel im Creator. Ohne gezeigtes Fenster.
        // `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt zwei Bilder ab: Core gewaehlt und (mit `_body`) Body.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const Instrument* found = findInstrument(QStringLiteral("grand_piano"));
        REQUIRE_MESSAGE(found != nullptr, "grand_piano not found — start from the project root");
        const Instrument grandPiano = *found;
        REQUIRE(grandPiano.layers.size() == 1);
        REQUIRE(isCoreLayer(grandPiano.layers[0]));
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("hammerString")->table;

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(grandPiano);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;

        // --- die Zeile: Core statt Source, Body, Level; kein Envelope, + Add grau
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Body"), QStringLiteral("Level")});
        CHECK(path->boxes()[0].value == QStringLiteral("Hammer string"));
        CHECK(path->boxes()[1].value == QStringLiteral("steinway_d"));
        CHECK_FALSE(path->addPossible());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.insertFilter());
        CHECK_FALSE(creator.insertDrive());
        CHECK_FALSE(creator.moveEffectBlock(0, 0));
        auto* list = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        REQUIRE(list != nullptr);
        CHECK(list->item(0)->text().contains(QStringLiteral("Core Hammer string")));
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // die Pedale sind offen, die Kurven aus Quellen: ungemessen (Z2 a)

        // --- Core: der Kopf, die Gruppen der Tafel, je Wert eine Zeile mit Belegkraft
        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        auto* control = creator.findChild<QScrollArea*>(QStringLiteral("creatorLayerScroll"));
        REQUIRE(control != nullptr);
        CHECK_FALSE(view->isHidden());
        CHECK(control->isHidden());
        CHECK(view->header() == QStringLiteral("Core · Hammer string"));
        CHECK_FALSE(view->unmeasuredMarker());  // sie steht einmal, neben Type (§6a 2)
        auto* blockTitle = creator.findChild<QLabel*>(QStringLiteral("creatorBlockTitle"));
        REQUIRE(blockTitle != nullptr);
        CHECK(blockTitle->isHidden());  // die Ansicht traegt ihren eigenen Kopf
        auto* stiffness = view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerStiffness"));
        REQUIRE(stiffness != nullptr);
        CAPTURE(stiffness->text().toStdString());
        CHECK(stiffness->text().contains(QStringLiteral("7961")));  // gerundet, nicht 7960.62 (HS-3 a, S187; vorher 9600)
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        CHECK(view->groups() == groups);
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        CHECK(view->rows().contains(QStringLiteral("Pedals / Undamped from: F6 (89) [Source]")));
        // eine Kurve als kleine Form: je Taste der Wert, wie der Kern ihn liest
        auto* decayImage = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_decay"));
        REQUIRE(decayImage != nullptr);
        const lumi::core_models::Curve& decay = grandPiano.layers[0].coreValues.curve("decay");
        REQUIRE(decayImage->values().size() == static_cast<std::size_t>(table.noteMax - table.noteMin + 1));
        for (int note = table.noteMin; note <= table.noteMax; ++note)
            CHECK(decayImage->values()[static_cast<std::size_t>(note - table.noteMin)] ==
                  lumi::core_models::valueAtNote(decay, note, lumi::core_models::Scale::Logarithmic));
        auto* evidence = view->findChild<QLabel*>(QStringLiteral("creatorCoreEvidence_decay"));
        REQUIRE(evidence != nullptr);
        CHECK(evidence->text() == CoreView::evidenceLevelTitle(decay.evidenceLevel));
        CHECK_FALSE(evidence->toolTip().isEmpty());  // die Herkunft
        // einklappen: die Zeilen bleiben gezaehlt, ihre Widgets sind weg
        view->setGroupClosed(QStringLiteral("Hammer"), true);
        CHECK(view->groupClosed(QStringLiteral("Hammer")));
        CHECK(view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerMass")) == nullptr);
        CHECK(view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_decay")) != nullptr);
        view->setGroupClosed(QStringLiteral("Hammer"), false);
        CHECK(view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerMass")) != nullptr);

        // --- Body: ein Klick auf den Kasten; Level zeigt die Regler wie jede Schicht
        click(*path, path->boxRect(1).center());
        CHECK(creator.position() == InstrumentCreator::kPositionBody);
        CHECK(view->header() == QStringLiteral("Body"));
        CHECK(view->rows() == QStringList{QStringLiteral("Body: lib:steinway_d")});
        click(*path, path->boxRect(2).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        CHECK(view->isHidden());
        CHECK_FALSE(control->isHidden());
        click(*path, path->boxRect(0).center());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.changed());  // ansehen aendert nichts

        // --- Save as: die Kopie traegt Kern, Werte und Koerper Bit fuer Bit, und klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Fluegel")));
        QFile copy(creator.file());
        REQUIRE(copy.open(QIODevice::ReadOnly));
        const QJsonObject copyJson = QJsonDocument::fromJson(copy.readAll()).object();
        QFile templateValue(QStringLiteral("asset/loop/instruments/grand_piano.lvinst"));
        REQUIRE(templateValue.open(QIODevice::ReadOnly));
        const QJsonObject templateJson = QJsonDocument::fromJson(templateValue.readAll()).object();
        CHECK(copyJson.value(QStringLiteral("layers")) == templateJson.value(QStringLiteral("layers")));
        CHECK(copyJson.value(QStringLiteral("keyboard")) == templateJson.value(QStringLiteral("keyboard")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == grandPiano.layers);
        CHECK(loaded.keyboard == grandPiano.keyboard);
        CHECK(loaded.loudness == grandPiano.loudness);
        CHECK(renderTone(loaded, 60, 300.0, 48000).data == renderTone(grandPiano, 60, 300.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(grandPiano);
            shown.resize(1500, 900);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
            shown.selectPosition(InstrumentCreator::kPositionBody);
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_body.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34g: the vibraphone (core bar) — Core and Level without Body; choice and check marks; key range C3 to F6; Save as")
    {
        // KS1 a (der Umfang des Instruments), CK1 a (Body nur, wo der Koerper ausserhalb des Kerns liegt — der Stab rechnet
        // seinen Partner selbst, IK2-10 a). `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt dazu ein Bild mit `_bar` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const Instrument* found = findInstrument(QStringLiteral("vibraphone"));
        REQUIRE_MESSAGE(found != nullptr, "vibraphone not found — start from the project root");
        const Instrument vib = *found;
        REQUIRE(isCoreLayer(vib.layers[0]));
        CHECK(vib.layers[0].coreName == QStringLiteral("bar"));

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(vib);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // Z2 a: ungemessen
        // Level ist der zweite Kasten; Body gibt es nicht
        click(*path, path->boxRect(1).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        creator.selectPosition(InstrumentCreator::kPositionBody);  // gibt es nicht: zurueck auf Source
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        click(*path, path->boxRect(1).center());
        click(*path, path->boxRect(0).center());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);

        // die Tafel: Gruppen, Wahl, Haken, Ganzzahl mit Taste, Kurven ueber den Umfang des Instruments
        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("bar")->table;
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        CHECK(view->groups() == groups);
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        CHECK(view->rows().contains(QStringLiteral("Partner / Partner: closedTube [Open]")));
        CHECK(view->rows().contains(QStringLiteral("Motor / Motor: on [Open]")));
        CHECK(view->rows().contains(QStringLiteral("Bow / Bowed from key: D#4 (63) [Computed]")));
        auto* t60 = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_t60"));
        REQUIRE(t60 != nullptr);
        CHECK(t60->values().size() == static_cast<std::size_t>(89 - 48 + 1));
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Vibraphon")));
        QFile copy(creator.file());
        REQUIRE(copy.open(QIODevice::ReadOnly));
        const QJsonObject copyJson = QJsonDocument::fromJson(copy.readAll()).object();
        QFile templateValue(QStringLiteral("asset/loop/instruments/vibraphone.lvinst"));
        REQUIRE(templateValue.open(QIODevice::ReadOnly));
        const QJsonObject templateJson = QJsonDocument::fromJson(templateValue.readAll()).object();
        CHECK(copyJson.value(QStringLiteral("layers")) == templateJson.value(QStringLiteral("layers")));
        CHECK(copyJson.value(QStringLiteral("keyboard")) == templateJson.value(QStringLiteral("keyboard")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == vib.layers);
        CHECK(renderTone(loaded, 69, 300.0, 48000).data == renderTone(vib, 69, 300.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(vib);
            shown.resize(1500, 900);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_bar.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34i-6: Upright and CP-70 (core hammerString) — Core; Body; Level; key range from the table; Save as")
    {
        // KL4 a: der Umfang in der Tafel (Gruppe Keys), die Kurven der Ansicht ueber den Umfang des Instruments; KL4-1 a:
        // gespeichert Bit fuer Bit. `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt dazu ein Bild mit `_upright` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("hammerString")->table;
        for (const auto& [name, lowest, number] : {std::tuple{QStringLiteral("upright_piano"), QStringLiteral("Keys / Lowest key: A0 (21) [Open]"), 88},
                                                  std::tuple{QStringLiteral("electric_grand_piano"), QStringLiteral("Keys / Lowest key: E1 (28) [Open]"), 73}})
        {
            const std::string fall = name.toStdString();
            CAPTURE(fall);
            const Instrument* found = findInstrument(name);
            REQUIRE_MESSAGE(found != nullptr, "not found — start from the project root");
            const Instrument inst = *found;
            REQUIRE(isCoreLayer(inst.layers[0]));
            CHECK(inst.layers[0].coreName == QStringLiteral("hammerString"));

            InstrumentCreator creator;  // nicht gezeigt: kein Fenster
            creator.openInstrument(inst);
            SignalPath* path = creator.signalPath();
            REQUIRE(path != nullptr);
            path->resize(1400, 40);
            QStringList names;
            for (const PathBox& single : path->boxes()) names << single.title;
            CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Body"), QStringLiteral("Level")});
            auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
            REQUIRE(marker != nullptr);
            CHECK_FALSE(marker->isHidden());  // Z2 a: ungemessen

            CoreView* view = creator.coreView();
            REQUIRE(view != nullptr);
            QStringList groups;
            for (const std::string& g : table.groups) groups << QString::fromStdString(g);
            CHECK(view->groups() == groups);
            CHECK(view->rows().contains(lowest));
            auto* b = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_inharmonicity"));
            REQUIRE(b != nullptr);
            CHECK(b->values().size() == static_cast<std::size_t>(number));
            CHECK_FALSE(creator.changed());

            REQUIRE(creator.saveAsOwn(QStringLiteral("Mein ") + inst.title));
            QFile copy(creator.file());
            REQUIRE(copy.open(QIODevice::ReadOnly));
            const QJsonObject copyJson = QJsonDocument::fromJson(copy.readAll()).object();
            QFile templateValue(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
            REQUIRE(templateValue.open(QIODevice::ReadOnly));
            const QJsonObject templateJson = QJsonDocument::fromJson(templateValue.readAll()).object();
            CHECK(copyJson.value(QStringLiteral("layers")) == templateJson.value(QStringLiteral("layers")));
            CHECK(copyJson.value(QStringLiteral("keyboard")) == templateJson.value(QStringLiteral("keyboard")));
            Instrument loaded;
            REQUIRE(loadInstrument(creator.file(), loaded));
            CHECK(loaded.layers == inst.layers);
            CHECK(renderTone(loaded, 60, 300.0, 48000).data == renderTone(inst, 60, 300.0, 48000).data);

            if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty() && name == QStringLiteral("upright_piano"))
            {
                InstrumentCreator shown;
                shown.openInstrument(inst);
                shown.resize(1500, 900);
                shown.setAttribute(Qt::WA_DontShowOnScreen);
                shown.show();
                QCoreApplication::processEvents();
                QFileInfo info(target);
                CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_upright.") + info.suffix())));
            }
        }
    }

    TEST_CASE("Instrument Creator 34j-9: the accordion (core freeReed) — Core and Level; the ranks as lists; the tuned curves; Save as")
    {
        // Die Choere (Musette, zwei Eintraege) und die Bass-Seite (8′ + 4′, ZV6 a) stehen als Listen in der Tafel, die
        // gestimmten Werte (Stimmer, ZV8 a, ZV10 a, ZV13 a) als Kurven ueber den Umfang F1–A6. `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>`
        // legt dazu ein Bild mit `_accordion` ab (die Gruppen Ranks und Tunable aufgeklappt).
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const Instrument* found = findInstrument(QStringLiteral("accordion"));
        REQUIRE_MESSAGE(found != nullptr, "accordion not found — start from the project root");
        const Instrument akk = *found;
        REQUIRE(isCoreLayer(akk.layers[0]));
        CHECK(akk.layers[0].coreName == QStringLiteral("freeReed"));

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(akk);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});  // die Zunge rechnet Kanzelle und Gehaeuse selbst (CK1 a)
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // Z2 a: ungemessen

        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("freeReed")->table;
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        CHECK(view->groups() == groups);
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        const auto rowOf = [&](const char* name) {
            for (const lumi::core_models::ParameterSpec& a : table.values)
                if (a.name == name)
                {
                    const QString header = QString::fromStdString(a.group) + QStringLiteral(" / ") + QString::fromStdString(a.title) + QStringLiteral(": ");
                    for (const QString& z : view->rows())
                        if (z.startsWith(header)) return z;
                }
            return QString();
        };
        // Musette: zwei Choere 8′ gegeneinander verstimmt (Hergert); die Bass-Seite 8′ + 4′ (ZV6 a)
        CHECK(rowOf("ranks") == QStringLiteral("Ranks / Ranks: 2 entries [Source]"));
        CHECK(rowOf("bassRanks") == QStringLiteral("Bass ranks / Bass ranks: 2 entries [Computed]"));
        CHECK(rowOf("noteMin").contains(QStringLiteral("F1 (29)")));
        CHECK(rowOf("noteMax").contains(QStringLiteral("A6 (93)")));
        CHECK(rowOf("bassBelow").contains(QStringLiteral("F3 (53)")));
        // die gestimmten Werte (Gruppe Tunable): je Taste des Umfangs ein Wert, keiner fehlt. Unter der Dynamik einer Taste
        // ist die Staerke einer Stufe 0 (ZV10 a) — beim Akkordeon bei −18 und −20 dB an jeder Taste, bei −16 dB an 55 von 65
        // (werte/zunge_ic.txt); nicht nur 0 muessen die Stufe −2 dB, der Nachklang und die Grenze des Bends sein
        int tuned = 0;
        for (const lumi::core_models::ParameterSpec& a : table.values)
        {
            if (a.group != "Tunable") continue;
            CAPTURE(a.name);
            auto* image = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_") + QString::fromStdString(a.name));
            REQUIRE(image != nullptr);
            CHECK(image->values().size() == static_cast<std::size_t>(93 - 29 + 1));
            CHECK_FALSE(rowOf(a.name.c_str()).contains(QStringLiteral("missing")));
            if (a.name == "strengthAtLevel2" || a.name == "releaseTime" || a.name == "bendLimitCent" || a.name == "dynamicRange")
                CHECK(std::any_of(image->values().begin(), image->values().end(), [](double w) { return w != 0.0; }));
            ++tuned;
        }
        MESSAGE(tuned << " tuned curves in the view");
        CHECK(tuned == 22);  // f₀, sieben Stufen des Bends und die Grenze in Oeffnung und Cent (ZV8 a), zehn Stufen (ZV10 a),
                                // Dynamik (BD3 a, S272), Nachklang (ZV13 a)
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Akkordeon")));
        QFile copy(creator.file());
        REQUIRE(copy.open(QIODevice::ReadOnly));
        const QJsonObject copyJson = QJsonDocument::fromJson(copy.readAll()).object();
        QFile templateValue(QStringLiteral("asset/loop/instruments/accordion.lvinst"));
        REQUIRE(templateValue.open(QIODevice::ReadOnly));
        const QJsonObject templateJson = QJsonDocument::fromJson(templateValue.readAll()).object();
        CHECK(copyJson.value(QStringLiteral("layers")) == templateJson.value(QStringLiteral("layers")));
        CHECK(copyJson.value(QStringLiteral("keyboard")) == templateJson.value(QStringLiteral("keyboard")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == akk.layers);
        for (const int note : {41, 69})  // Bass-Seite und Diskant
            CHECK(renderTone(loaded, note, 300.0, 48000).data == renderTone(akk, note, 300.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(akk);
            shown.resize(1500, 1100);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_accordion.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34m-10: the trombone (core lipReed) — Core and Level; keys and mutes as lists; the tuned curves; Save as")
    {
        // AL1 a (S273): der Creator-Fall der Klasse 7 an der Posaune (das Alphorn folgt nach LR11-1 a). Die spielbaren Tasten
        // (34 und 41–74, LR17 a) und die drei Daempfer stehen als Listen in der Tafel, der Kopf nennt die Zahl der spielbaren
        // (NT1 a), die Klaviatur schweigt in der Luecke. `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt ein Bild mit `_trombone` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const Instrument* found = findInstrument(QStringLiteral("trombone"));
        REQUIRE_MESSAGE(found != nullptr, "trombone not found — start from the project root");
        const Instrument pos = *found;
        REQUIRE(isCoreLayer(pos.layers[0]));
        CHECK(pos.layers[0].coreName == QStringLiteral("lipReed"));

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(pos);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});  // Bohrung und Abstrahlung rechnet der Kern (CK1 a)

        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        CHECK(view->subtitle() == QStringLiteral("Core lipReed · keys A#1 (34) to D5 (74) · 35 playable keys"));
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("lipReed")->table;
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        // 34m-10h-4 (XB2 a): die Gruppe zum Stellen steht oben, die uebrigen sind zuerst zu
        groups.move(groups.indexOf(QStringLiteral("Bound notes")), 0);
        CHECK(view->groups() == groups);
        for (const QString& g : groups)
        {
            CHECK(view->groupClosed(g) == (g != QStringLiteral("Bound notes")));
            view->setGroupClosed(g, false);
        }
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        const auto rowOf = [&](const char* name) {
            for (const lumi::core_models::ParameterSpec& a : table.values)
                if (a.name == name)
                {
                    const QString header = QString::fromStdString(a.group) + QStringLiteral(" / ") + QString::fromStdString(a.title) + QStringLiteral(": ");
                    for (const QString& z : view->rows())
                        if (z.startsWith(header)) return z;
                }
            return QString();
        };
        CHECK(rowOf("keys").contains(QStringLiteral("35 entries")));
        CHECK(rowOf("mutes").contains(QStringLiteral("3 entries")));
        CHECK(rowOf("noteMin").contains(QStringLiteral("A#1 (34)")));
        CHECK(rowOf("noteMax").contains(QStringLiteral("D5 (74)")));
        // die gestimmten Werte (Gruppe Tunable): je Taste des Umfangs ein Wert, keiner fehlt
        int tuned = 0;
        for (const lumi::core_models::ParameterSpec& a : table.values)
        {
            if (!a.tuned) continue;
            CAPTURE(a.name);
            auto* image = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_") + QString::fromStdString(a.name));
            REQUIRE(image != nullptr);
            CHECK_FALSE(image->values().empty());
            CHECK_FALSE(rowOf(a.name.c_str()).contains(QStringLiteral("missing")));
            ++tuned;
        }
        MESSAGE(tuned << " tuned curves in the view");
        // Lippe pp / mf / ff, Zug, Schwelle, Ende, Oeffnung pp / mf / ff, Nachklang, zehn Stufen, Dynamik, Anteil der Lippe (ST1-2 a)
        CHECK(tuned == 22);
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Posaune")));
        QFile copy(creator.file());
        REQUIRE(copy.open(QIODevice::ReadOnly));
        const QJsonObject copyJson = QJsonDocument::fromJson(copy.readAll()).object();
        QFile templateValue(QStringLiteral("asset/loop/instruments/trombone.lvinst"));
        REQUIRE(templateValue.open(QIODevice::ReadOnly));
        const QJsonObject templateJson = QJsonDocument::fromJson(templateValue.readAll()).object();
        CHECK(copyJson.value(QStringLiteral("layers")) == templateJson.value(QStringLiteral("layers")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == pos.layers);
        CHECK(renderTone(loaded, 58, 300.0, 48000).data == renderTone(pos, 58, 300.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(pos);
            shown.resize(1500, 1100);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_trombone.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34k-10: the lute (core pluckedString) — the string set as a list; the tuned table; Save as")
    {
        // Der Saitensatz (acht Choere, sieben doppelt: 15 Saiten) steht als Liste `stringSet` in der Tafel, die gestimmte
        // Tafel des Umlauf-Filters (UT1 a) als Liste `loopFilterTable` mit einem Eintrag je Chor und Saite (die Saiten eines
        // Einklangs teilen ihn: 11). Die Zeile Tuning zeigt den Satz des Kerns (8f-3, gebilligte Skizze; geprueft in
        // test_LoopZupfKern). `LUMIVIZ_CREATOR_CORE_BILD=<datei.png>` legt dazu ein Bild mit `_lute` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const Instrument* found = findInstrument(QStringLiteral("lute"));
        REQUIRE_MESSAGE(found != nullptr, "lute not found — start from the project root");
        const Instrument lute = *found;
        REQUIRE(isCoreLayer(lute.layers[0]));
        CHECK(lute.layers[0].coreName == QStringLiteral("pluckedString"));
        CHECK(lute.layers[0].bodyRef == QStringLiteral("lib:lute"));
        CHECK(lute.strings.openNote == std::vector<int>{38, 41, 43, 48, 53, 57, 62, 67});  // der Satz des Kerns (34k-8e)

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        creator.openInstrument(lute);
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // ungemessen

        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("pluckedString")->table;
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        CHECK(view->groups() == groups);
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        const auto rowOf = [&](const char* name) {
            for (const lumi::core_models::ParameterSpec& a : table.values)
                if (a.name == name)
                {
                    const QString header = QString::fromStdString(a.group) + QStringLiteral(" / ") + QString::fromStdString(a.title) + QStringLiteral(": ");
                    for (const QString& z : view->rows())
                        if (z.startsWith(header)) return z;
                }
            return QString();
        };
        MESSAGE(rowOf("stringSet").toStdString() << " | " << rowOf("loopFilterTable").toStdString());
        CHECK(rowOf("stringSet").contains(QStringLiteral("15 entries")));
        CHECK(rowOf("loopFilterTable").contains(QStringLiteral("11 entries")));
        CHECK_FALSE(rowOf("loopFilterTable").contains(QStringLiteral("missing")));
        CHECK(rowOf("noteMin").contains(QStringLiteral("D2 (38)")));
        CHECK(rowOf("noteMax").contains(QStringLiteral("G5 (79)")));
        CHECK_FALSE(creator.changed());

        // Save as: Bit fuer Bit, klingt gleich
        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Laute")));
        QFile copy(creator.file());
        REQUIRE(copy.open(QIODevice::ReadOnly));
        const QJsonObject copyJson = QJsonDocument::fromJson(copy.readAll()).object();
        QFile templateValue(QStringLiteral("asset/loop/instruments/lute.lvinst"));
        REQUIRE(templateValue.open(QIODevice::ReadOnly));
        const QJsonObject templateJson = QJsonDocument::fromJson(templateValue.readAll()).object();
        CHECK(copyJson.value(QStringLiteral("layers")) == templateJson.value(QStringLiteral("layers")));
        CHECK(copyJson.value(QStringLiteral("strings")) == templateJson.value(QStringLiteral("strings")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == lute.layers);
        CHECK(loaded.strings == lute.strings);
        for (const int note : {45, 64})
            CHECK(renderTone(loaded, note, 300.0, 48000).data == renderTone(lute, note, 300.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(lute);
            shown.resize(1500, 1100);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_lute.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument editor: Edit instrument opens the Creator — once saved the base names its file")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir folder;
        REQUIRE(folder.isValid());

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            reported << was;
            loop = fresh;
            editor.setLoop(loop);
        });
        int saved = 0;
        QObject::connect(&editor, &InstrumentEditor::instrumentSaved, &editor, [&] { ++saved; });
        QStringList tones;
        // der Creator spielt seit Stufe 24d mit Noten an (Play as)
        QObject::connect(&editor, &InstrumentEditor::instrumentPreviewRequested, &editor,
                         [&](const QString& soundRef, const Pattern& notes, int) {
                             tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
                         });

        CHECK_FALSE(editor.openCreator(false));  // noch keine Basis
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.creator() == nullptr);
        REQUIRE(editor.openCreator(false));
        InstrumentCreator* creator = editor.creator();
        REQUIRE(creator != nullptr);
        CHECK(creator->instrument() == *findInstrument(QStringLiteral("piano")));

        // der Creator speichert eine eigene Datei: die Basis nennt sie jetzt
        creator->change([](Instrument& i) { i.title = QStringLiteral("My piano"); });
        const QString filePath = folder.filePath(QStringLiteral("my_piano.lvinst"));
        REQUIRE(creator->saveAs(filePath));
        CHECK(reported == QStringList{QStringLiteral("Change instrument")});
        CHECK(loop.pattern[0].instrument == filePath);
        CHECK(saved == 1);
        // die Zeile nennt das Instrument als Text (seit 14c keine Dropdown-Liste mehr)
        auto* selection = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(selection != nullptr);
        CHECK(selection->text() == QStringLiteral("My piano (my_piano.lvinst)"));
        CHECK(QDir::fromNativeSeparators(selection->toolTip()) == filePath);

        // noch einmal Save in dieselbe Datei: am Loop aendert sich nichts, gemeldet wird es trotzdem
        creator->changeLayer([](Layer& s) { s.hold = 0.3; });
        REQUIRE(creator->save());
        CHECK(reported.size() == 1);
        CHECK(saved == 2);

        // der Ton des Creators geht weiter
        REQUIRE(creator->audition(64));
        CHECK(tones == QStringList{QStringLiteral("64 ") + InstrumentCreator::previewFile()});

        // Edit instrument noch einmal: jetzt mit der eigenen Datei
        REQUIRE(editor.openCreator(false));
        CHECK(creator->file() == filePath);
        CHECK(creator->layer().hold == doctest::Approx(0.3));

        // ein Instrument, das es nicht gibt, laesst sich nicht bearbeiten
        editor.setInstrument(QStringLiteral("tuba"));
        CHECK_FALSE(editor.openCreator(false));
        QFile::remove(InstrumentCreator::previewFile());

        // `LUMIVIZ_INSTRUMENT_CREATOR_BILD=<datei.png>` legt ein Bild des Creators ab
        if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_CREATOR_BILD"); !image.isEmpty())
        {
            // drei Schichten, die dritte stumm: so sieht man Liste, Haken und beide Kurven
            InstrumentCreator shown;
            shown.openInstrument(*findInstrument(QStringLiteral("house_piano")));
            shown.changeLayer([](Layer& s) { s.name = QStringLiteral("Body"); });
            (void)shown.layersFrom(*findInstrument(QStringLiteral("strings")));
            shown.changeLayer([](Layer& s) {
                s.name = QStringLiteral("Shimmer");
                s.loudness = 0.35;
                s.offsetSemitones = 12;
                s.onsetMs = 60.0;
            });
            (void)shown.layersFrom(*findInstrument(QStringLiteral("guitar")));
            shown.changeLayer([](Layer& s) { s.an = false; });
            shown.select(1);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(image));
            // ein zweites Bild (mit `_level` im Namen): der Kasten Level mit dem Regler Pan (Stufe 18)
            shown.changeLayer([](Layer& s) { s.pan = -0.2; });
            shown.selectPosition(InstrumentCreator::kPositionLevel);
            QCoreApplication::processEvents();
            const QFileInfo place(image);
            CHECK(shown.grab().save(place.dir().filePath(place.completeBaseName() + QStringLiteral("_level.") + place.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34h-6: the snare of the core membrane — Core and Level; unmeasured; the membranes as a list; Save as")
    {
        // wie der Fall mit dem Vibraphon (34g): ein Kern ohne Kurven (ein Ton fuer das ganze Instrument, §6a 5), der Koerper
        // im Kern (kein Body, IK2-10 a), die Felle als Liste („2 entries“, bearbeitet mit 31g). `LUMIVIZ_CREATOR_CORE_BILD`
        // legt dazu ein Bild mit `_membrane` ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        const Instrument* found = findInstrument(QStringLiteral("snare_drum"));
        REQUIRE_MESSAGE(found != nullptr, "snare_drum not found — start from the project root");
        const Instrument snare = *found;
        REQUIRE(isCoreLayer(snare.layers[0]));
        CHECK(snare.layers[0].coreName == QStringLiteral("membrane"));

        InstrumentCreator creator;
        creator.openInstrument(snare);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());

        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("membrane")->table;
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        CHECK(view->groups() == groups);
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        CHECK(view->rows().contains(QStringLiteral("Heads / Heads: 2 entries [Open]")));
        CHECK(view->rows().contains(QStringLiteral("Snares / Snares: on [Open]")));
        CHECK(view->rows().contains(QStringLiteral("Keys / Lowest key: D2 (38) [Open]")));
        CHECK(view->findChildren<CoreCurveImage*>().isEmpty());  // keine Kurven
        CHECK_FALSE(creator.changed());

        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Snare")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == snare.layers);
        CHECK(renderTone(loaded, 38, 250.0, 48000).data == renderTone(snare, 38, 250.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(snare);
            shown.resize(1500, 900);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();
            QCoreApplication::processEvents();
            QFileInfo info(target);
            CHECK(shown.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_membrane.") + info.suffix())));
        }
    }

    TEST_CASE("Instrument Creator: a Shape layer — Form and Contour; the controls; the image Shape as it plays")
    {
        // Stufe 19e (S121), Skizze Shape_Konzept §6. `LUMIVIZ_INSTRUMENT_SHAPE_BILD=<datei.png>` legt ein Bild ab.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir folder;
        REQUIRE(folder.isValid());

        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        Instrument fresh;
        fresh.title = QStringLiteral("Shape test");
        creator.openInstrument(fresh);
        const auto part = [&creator](const char* id) {
            auto* w = creator.findChild<QWidget*>(QLatin1String(id));
            REQUIRE(w != nullptr);
            return w;
        };
        const auto slider = [&creator](const char* id) {
            auto* s = creator.findChild<QSlider*>(QLatin1String(id));
            REQUIRE(s != nullptr);
            return s;
        };
        auto* waveform = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        REQUIRE(waveform != nullptr);
        const int alsForm = waveform->findData(static_cast<int>(Oscillation::Form));
        REQUIRE(alsForm >= 0);
        CHECK(waveform->itemText(alsForm) == QStringLiteral("Shape"));

        // --- ein Sinus: von der Form ist nichts zu sehen
        for (const char* id : {"creatorShapeName", "creatorShapeBrowse", "creatorShapeContour", "creatorShapeHarmonics",
                                    "creatorShapeHarmonicsEnvelope", "creatorShapeAngle", "creatorShapeStart",
                                    "creatorShapeStereoXY", "creatorShapeReverse", "creatorShapePicture", "creatorShapeLegend"})
        {
            CAPTURE(id);
            CHECK(part(id)->isHidden());
        }

        // --- Waveform Shape: zum ersten Mal eine Form — eine mitgelieferte, damit gleich etwas klingt
        waveform->setCurrentIndex(alsForm);
        emit waveform->activated(alsForm);
        CHECK(creator.layer().oscillation == Oscillation::Form);
        CHECK(creator.layer().form == QStringLiteral("heart"));
        for (const char* id : {"creatorShapeName", "creatorShapeBrowse", "creatorShapeContour", "creatorShapeHarmonics",
                                    "creatorShapeHarmonicsEnvelope", "creatorShapeAngle", "creatorShapeStart",
                                    "creatorShapeStereoXY", "creatorShapeReverse", "creatorShapePicture", "creatorShapeLegend"})
        {
            CAPTURE(id);
            CHECK_FALSE(part(id)->isHidden());
        }
        // Voices, Detune, Pitch sweep und Vibrato gelten wie bei Sinus und Saege; die Obertoene und die Aufnahme nicht
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK_FALSE(slider("creatorPitchSweep")->isHidden());
        CHECK_FALSE(slider("creatorVibratoRate")->isHidden());
        CHECK(slider("creatorHarmonic2")->isHidden());
        CHECK(part("creatorSampleFile")->isHidden());
        auto* name = creator.findChild<QLabel*>(QStringLiteral("creatorShapeName"));
        CHECK(name->text() == QStringLiteral("Heart"));
        // der Kasten Source nennt die Form
        CHECK(creator.signalPath()->boxes()[0].value == QString::fromUtf8("Shape · Heart"));
        auto* contour = creator.findChild<QComboBox*>(QStringLiteral("creatorShapeContour"));
        REQUIRE(contour->count() == 2);
        CHECK(contour->itemText(0) == QStringLiteral("All, one path"));
        CHECK(contour->itemText(1).startsWith(QStringLiteral("1 ")));
        CHECK(contour->currentData().toInt() == 0);

        // --- die Regler schreiben in die Schicht
        slider("creatorShapeHarmonics")->setValue(160);  // 40 Schritte je Verdopplung: 2 hoch 4
        CHECK(creator.layer().harmonics == doctest::Approx(16.0));
        slider("creatorShapeHarmonics")->setValue(0);
        CHECK(creator.layer().harmonics == doctest::Approx(1.0));
        slider("creatorShapeHarmonics")->setValue(360);
        CHECK(creator.layer().harmonics == doctest::Approx(512.0));
        slider("creatorShapeHarmonics")->setValue(184);
        CHECK(creator.layer().harmonics == doctest::Approx(24.25).epsilon(0.01));
        slider("creatorShapeHarmonicsEnvelope")->setValue(-20);
        CHECK(creator.layer().harmonicsEnvelope == doctest::Approx(-20.0));
        slider("creatorShapeAngle")->setValue(90);
        CHECK(creator.layer().angleDegrees == doctest::Approx(90.0));
        slider("creatorShapeStart")->setValue(25);
        CHECK(creator.layer().shapeStartPercent == doctest::Approx(25.0));
        auto* stereo = creator.findChild<QCheckBox*>(QStringLiteral("creatorShapeStereoXY"));
        auto* back = creator.findChild<QCheckBox*>(QStringLiteral("creatorShapeReverse"));
        stereo->setChecked(true);
        back->setChecked(true);
        CHECK(creator.layer().stereoXY);
        CHECK(creator.layer().backward);

        // --- das Bild: die Zeichnung gestrichelt, die Form mit den eingestellten Harmonischen, der Pfeil
        ShapeImage* image = creator.shapeImage();
        REQUIRE(image != nullptr);
        REQUIRE(image->drawing().size() > 100);
        REQUIRE(image->outline().size() == image->drawing().size());
        CHECK(image->angleDegrees() == doctest::Approx(90.0));
        const auto deviation = [image] {
            double largest = 0.0;
            for (qsizetype n = 0; n < image->outline().size(); ++n)
                largest = std::max(largest, QLineF(image->outline()[n], image->drawing()[n]).length());
            return largest;
        };
        const double with24 = deviation();
        slider("creatorShapeHarmonics")->setValue(0);
        const double with1 = deviation();
        slider("creatorShapeHarmonics")->setValue(360);
        const double with512 = deviation();
        CHECK(with1 > 0.2);     // eine Ellipse liegt weit neben dem Herz
        CHECK(with24 < with1);
        CHECK(with512 < 1.0e-9);  // mit allen Teiltoenen ist es die Zeichnung
        auto* legend = creator.findChild<QLabel*>(QStringLiteral("creatorShapeLegend"));
        CHECK(legend->text().contains(QStringLiteral("512 harmonics")));
        slider("creatorShapeHarmonics")->setValue(184);

        // --- eine andere Form: ihre Konturen stehen in der Zeile Contour, die Wahl faellt auf den ganzen Pfad
        creator.setShape(QStringLiteral("heart_and_star"));
        CHECK(creator.layer().form == QStringLiteral("heart_and_star"));
        CHECK(name->text() == QStringLiteral("Heart and star"));
        REQUIRE(contour->count() == 3);
        CHECK(contour->itemText(1) == QStringLiteral("1 Heart"));
        CHECK(contour->itemText(2) == QStringLiteral("2 Star"));
        contour->setCurrentIndex(2);
        emit contour->activated(2);
        CHECK(creator.layer().shapeContour == 2);
        creator.setShape(QStringLiteral("star"));
        CHECK(creator.layer().shapeContour == 0);
        // eine Form, die es nicht gibt: es steht da, das Bild ist leer, nichts stuerzt
        creator.setShape(QStringLiteral("gibt_es_nicht"));
        CHECK(name->text() == QStringLiteral("gibt_es_nicht (not found)"));
        CHECK(image->outline().isEmpty());
        creator.setShape(QStringLiteral("heart"));
        CHECK(image->outline().size() > 100);

        // --- anspielen, speichern, wieder oeffnen
        QStringList tones;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator, [&](const QString& soundRef, const Pattern& notes, int) {
            tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
        });
        REQUIRE(creator.audition(60));
        CHECK(tones.size() == 1);
        Instrument preview;
        REQUIRE(loadInstrument(InstrumentCreator::previewFile(), preview));
        CHECK(preview.layers[0].oscillation == Oscillation::Form);
        const Sound tone = renderTone(preview, 60, 200.0, 44100);
        CHECK(std::any_of(tone.data.begin(), tone.data.end(), [](float w) { return std::abs(w) > 0.05f; }));
        QFile::remove(InstrumentCreator::previewFile());
        const QString filePath = folder.filePath(QStringLiteral("shape_test.lvinst"));
        REQUIRE(creator.saveAs(filePath));
        Instrument loaded;
        REQUIRE(loadInstrument(filePath, loaded));
        CHECK(loaded.layers[0].form == QStringLiteral("heart"));
        CHECK(loaded.layers[0].angleDegrees == doctest::Approx(90.0));
        CHECK(loaded.layers[0].stereoXY);
        InstrumentCreator second;
        second.openInstrument(loaded);
        CHECK(second.findChild<QComboBox*>(QStringLiteral("creatorWaveform"))->currentData().toInt() ==
              static_cast<int>(Oscillation::Form));
        CHECK(second.findChild<QLabel*>(QStringLiteral("creatorShapeName"))->text() == QStringLiteral("Heart"));

        if (const QString target = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_SHAPE_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            Instrument shownInstrument;
            shownInstrument.title = QStringLiteral("Heart lead");
            shownInstrument.layers[0].oscillation = Oscillation::Form;
            shownInstrument.layers[0].form = QStringLiteral("heart");
            shownInstrument.layers[0].harmonics = 12.0;
            shownInstrument.layers[0].harmonicsEnvelope = 20.0;
            shownInstrument.layers[0].angleDegrees = 35.0;
            shown.openInstrument(shownInstrument);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
        }
    }

    TEST_CASE("Instrument editor: mark several notes — copy and insert — drag and shift and rotate")
    {
        // Stufe 13c (S113), Skizze §4i; Entscheid V3 a und das Drehen im Kreis.
        // Die Noten: C4 ab 0 (2 lang), E4 ab 2 (1), G4 ab 4 (4), C5 ab 60 (4, bis ans Ende der 64 Schritte)
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        loop.pattern[0].notes = {{0, 2, 60, 1.0}, {2, 1, 64, 0.5}, {4, 4, 67, 0.8}, {60, 4, 72, 1.0}};
        loop.sanitize();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            reported << was;
            loop = fresh;
            editor.setLoop(loop);  // wie das Panel: die Fassung gilt
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid& grid = *editor.grid();
        grid.resize(kWidth, kHeight);
        grid.showPitch(66);  // C4 bis C5 liegen im Ausschnitt
        auto* row = editor.findChild<QLabel*>(QStringLiteral("instrumentSelection"));
        REQUIRE(row != nullptr);
        // der Haken „Right-click deletes" steht im Editor; seine Stellung merkt die App —
        // hier gilt, was der Fall selbst setzt (der Haken selbst wird im Drum-Editor geprueft)
        CHECK(editor.findChild<QCheckBox*>(QStringLiteral("instrumentRightClickDeletes")) != nullptr);
        grid.setRightClickDeletes(false);

        const auto note = [&loop](int step, int height) -> const Note* {
            const int slot = findNote(loop.pattern[0], {step, height});
            return slot < 0 ? nullptr : &loop.pattern[0].notes[static_cast<std::size_t>(slot)];
        };
        const auto pointAt = [&grid](int step, int height) {
            return QPoint(grid.xFromStep(step) + 4, grid.yOfPitch(height) + 7);
        };
        const auto mouseWith = [&grid](QEvent::Type art, QPoint wo, Qt::MouseButtons keys, Qt::KeyboardModifiers add) {
            QMouseEvent event(art, QPointF(wo), QPointF(grid.mapToGlobal(wo)),
                                 art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, keys, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto pianoKey = [&grid](int key, Qt::KeyboardModifiers add = Qt::NoModifier) {
            QKeyEvent event(QEvent::KeyPress, key, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto ctrlClick = [&](QPoint wo) {
            mouseWith(QEvent::MouseButtonPress, wo, Qt::LeftButton, Qt::ControlModifier);
            mouseWith(QEvent::MouseButtonRelease, wo, Qt::NoButton, Qt::ControlModifier);
        };

        CHECK(row->text().startsWith(QStringLiteral("Shift+drag selects notes")));
        CHECK(grid.insertMarker() == 0);

        SUBCASE("Shift+drag draws a frame; Ctrl+click adds a note or takes it out")
        {
            // von links oben (in der Zeile von G4) bis rechts unten (C4, Schritt 7)
            mouseWith(QEvent::MouseButtonPress, QPoint(grid.xFromStep(0) + 2, grid.yOfPitch(67) + 2), Qt::LeftButton,
                    Qt::ShiftModifier);
            mouseWith(QEvent::MouseMove, QPoint(grid.xFromStep(7) + 8, grid.yOfPitch(60) + 10), Qt::LeftButton,
                    Qt::ShiftModifier);
            CHECK(grid.marked().size() == 3u);  // im Zug schon zu sehen
            mouseWith(QEvent::MouseButtonRelease, QPoint(grid.xFromStep(7) + 8, grid.yOfPitch(60) + 10), Qt::NoButton,
                    Qt::ShiftModifier);
            CHECK(grid.marked().size() == 3u);
            CHECK(reported.isEmpty());  // markieren setzt keine Note und aendert nichts
            CHECK(loop.pattern[0].notes.size() == 4u);
            CHECK(row->text().startsWith(QStringLiteral("3 notes selected")));

            ctrlClick(pointAt(60, 72));
            CHECK(grid.marked().size() == 4u);
            ctrlClick(pointAt(2, 64));
            CHECK(grid.marked().size() == 3u);
            CHECK_FALSE(grid.isMarked(*note(2, 64)));
            ctrlClick(QPoint(grid.xFromStep(20) + 4, grid.yOfPitch(62) + 7));  // ins Leere: nichts
            CHECK(loop.pattern[0].notes.size() == 4u);

            // ein Klick auf eine von mehreren markierten: beim Druck bleiben alle, beim Loslassen nur sie
            mouse(grid, QEvent::MouseButtonPress, pointAt(4, 67), Qt::LeftButton, Qt::LeftButton);
            CHECK(grid.marked().size() == 3u);
            mouse(grid, QEvent::MouseButtonRelease, pointAt(4, 67), Qt::LeftButton, Qt::NoButton);
            CHECK(grid.marked() == std::vector<NotePlace>{{4, 67}});
            CHECK(row->text().startsWith(QStringLiteral("1 note selected")));
            pianoKey(Qt::Key_Escape);
            CHECK(grid.marked().empty());
            pianoKey(Qt::Key_A, Qt::ControlModifier);
            CHECK(grid.marked().size() == 4u);
            CHECK(reported.isEmpty());
        }
        SUBCASE("Ctrl+C and Ctrl+V: the notes are added at the insert marker and the marker moves on")
        {
            grid.mark({{0, 60}, {2, 64}});
            pianoKey(Qt::Key_C, Qt::ControlModifier);
            CHECK(grid.hasCopy());
            shiftClick(grid, QPoint(grid.xFromStep(16) + 1, 5));  // Shift+Klick in die Zeile der Takte (B4 b)
            CHECK(grid.insertMarker() == 16);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(reported.last() == QStringLiteral("Paste notes"));
            REQUIRE(note(16, 60) != nullptr);
            CHECK(note(16, 60)->length == 2);  // dieselbe Tonhoehe, dieselbe Laenge
            REQUIRE(note(18, 64) != nullptr);
            CHECK(note(18, 64)->loudness == doctest::Approx(0.5));  // die Lautstaerke geht mit
            CHECK(loop.pattern[0].notes.size() == 6u);
            CHECK(grid.insertMarker() == 19);  // drei Schritte lang war die Kopie
            CHECK(grid.marked() == std::vector<NotePlace>{{16, 60}, {18, 64}});

            // am Ende: was hinter dem Muster begaenne, bleibt weg — und der Editor sagt es
            grid.setInsertMarker(62);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(note(62, 60) != nullptr);
            CHECK(grid.message() == QStringLiteral("1 note(s) did not fit into the pattern"));
            CHECK(row->text().startsWith(QStringLiteral("1 note(s) did not fit into the pattern")));
            grid.setInsertMarker(63);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            REQUIRE(note(63, 60) != nullptr);
            CHECK(note(63, 60)->length == 1);
            CHECK(grid.message() == QStringLiteral("1 note(s) did not fit into the pattern, 1 note(s) shortened at the "
                                                     "end of the pattern"));
        }
        SUBCASE("drag one of several marked notes: all move along in time and pitch")
        {
            grid.mark({{0, 60}, {2, 64}});
            mouse(grid, QEvent::MouseButtonPress, pointAt(0, 60), Qt::LeftButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseMove, pointAt(4, 62), Qt::NoButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseButtonRelease, pointAt(4, 62), Qt::LeftButton, Qt::NoButton);
            CHECK(reported.last() == QStringLiteral("Move notes"));
            CHECK(note(4, 62) != nullptr);
            CHECK(note(6, 66) != nullptr);
            CHECK(note(0, 60) == nullptr);
            CHECK(note(4, 67) != nullptr);  // die nicht markierte G4 bleibt
            CHECK(grid.marked() == std::vector<NotePlace>{{4, 62}, {6, 66}});

            // zurueck und ueber den Anfang hinaus: die Gruppe bleibt, wo zuletzt Platz war
            mouse(grid, QEvent::MouseButtonPress, pointAt(4, 62), Qt::LeftButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseMove, pointAt(0, 62), Qt::NoButton, Qt::LeftButton);
            mouse(grid, QEvent::MouseMove, QPoint(NoteGrid::kKeyboardWidth - 40, grid.yOfPitch(62) + 7), Qt::NoButton,
                 Qt::LeftButton);
            mouse(grid, QEvent::MouseButtonRelease, QPoint(NoteGrid::kKeyboardWidth - 40, grid.yOfPitch(62) + 7),
                 Qt::LeftButton, Qt::NoButton);
            CHECK(note(0, 62) != nullptr);
            CHECK(note(2, 66) != nullptr);
            CHECK(loop.pattern[0].notes.size() == 4u);
        }
        SUBCASE("the arrow keys shift — what is covered on the way stays; at the edge it ends; Alt rotates")
        {
            grid.mark({{0, 60}});
            for (int i = 0; i < 4; ++i) pianoKey(Qt::Key_Up);
            CHECK(reported.last() == QStringLiteral("Move notes"));
            CHECK(note(0, 64) != nullptr);
            pianoKey(Qt::Key_Right);
            pianoKey(Qt::Key_Right);
            REQUIRE(note(2, 64) != nullptr);
            CHECK(note(2, 64)->length == 2);  // liegt jetzt auf der E4 und ersetzt sie
            pianoKey(Qt::Key_Right);
            REQUIRE(note(2, 64) != nullptr);
            CHECK(note(2, 64)->length == 1);  // die ueberdeckte E4 ist wieder da
            CHECK(note(3, 64) != nullptr);
            pianoKey(Qt::Key_Up, Qt::ShiftModifier);
            CHECK(note(3, 76) != nullptr);  // eine Oktave
            CHECK(loop.pattern[0].notes.size() == 4u);

            // am Rand (V3 a): C5 reicht schon bis ans Ende
            grid.mark({{60, 72}});
            const auto previous = reported.size();
            pianoKey(Qt::Key_Right);
            CHECK(reported.size() == previous);
            CHECK(note(60, 72) != nullptr);
            // Alt+Pfeil dreht im Kreis: die Note wird am Ende gekuerzt — und bekommt zurueckgedreht ihre Laenge wieder
            pianoKey(Qt::Key_Right, Qt::AltModifier);
            CHECK(reported.last() == QStringLiteral("Rotate notes"));
            REQUIRE(note(61, 72) != nullptr);
            CHECK(note(61, 72)->length == 3);
            CHECK(grid.message() == QStringLiteral("1 note(s) shortened at the end of the pattern"));
            pianoKey(Qt::Key_Left, Qt::AltModifier);
            REQUIRE(note(60, 72) != nullptr);
            CHECK(note(60, 72)->length == 4);
            CHECK(grid.message().isEmpty());
        }
        SUBCASE("Ctrl+D appends the selection; Del deletes all marked notes; the right-click still deletes one note")
        {
            grid.mark({{0, 60}, {2, 64}});
            pianoKey(Qt::Key_D, Qt::ControlModifier);
            CHECK(reported.last() == QStringLiteral("Duplicate notes"));
            CHECK(note(3, 60) != nullptr);
            CHECK(note(5, 64) != nullptr);
            CHECK(loop.pattern[0].notes.size() == 6u);
            CHECK(grid.marked() == std::vector<NotePlace>{{3, 60}, {5, 64}});
            pianoKey(Qt::Key_Delete);
            CHECK(reported.last() == QStringLiteral("Delete notes"));
            CHECK(loop.pattern[0].notes.size() == 4u);
            CHECK(grid.marked().empty());

            grid.mark({{4, 67}});
            pianoKey(Qt::Key_X, Qt::ControlModifier);
            CHECK(grid.hasCopy());
            CHECK(note(4, 67) == nullptr);
            // ohne den Haken „Right-click deletes" markiert der Rechtsklick die Note nur
            // (das Menue hat „Delete"); mit ihm loescht er sie sofort
            const auto beforeRightClick = reported.size();
            mouse(grid, QEvent::MouseButtonPress, pointAt(0, 60), Qt::RightButton, Qt::RightButton);
            CHECK(reported.size() == beforeRightClick);
            CHECK(note(0, 60) != nullptr);
            CHECK(grid.marked() == std::vector<NotePlace>{{0, 60}});
            grid.setRightClickDeletes(true);
            mouse(grid, QEvent::MouseButtonPress, pointAt(0, 60), Qt::RightButton, Qt::RightButton);
            CHECK(reported.last() == QStringLiteral("Delete note"));
            CHECK(note(0, 60) == nullptr);
            CHECK(loop.pattern[0].notes.size() == 2u);
            // auf eine von mehreren markierten loescht er nicht (dort oeffnet sich das Menue)
            grid.markAll();
            const auto previous = reported.size();
            mouse(grid, QEvent::MouseButtonPress, pointAt(2, 64), Qt::RightButton, Qt::RightButton);
            CHECK(reported.size() == previous);
            CHECK(loop.pattern[0].notes.size() == 2u);
        }
        SUBCASE("the image: marked notes have a border and the insert marker is in the header")
        {
            grid.mark({{0, 60}, {2, 64}, {4, 67}});
            grid.setInsertMarker(16);
            const QImage image = grid.grab().toImage();
            CHECK_FALSE(image.isNull());
            if (const QString file = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_MARKEN_BILD"); !file.isEmpty())
                CHECK(image.save(file));
        }
    }

    TEST_CASE("Instrument editor: Load instrument — the file joins your own or stays in its place")
    {
        // Entscheid E3 a (Patrik S117). Die Rueckfrage selbst (ein QMessageBox) wird nicht gezeigt:
        // geprueft ist, was nach ihrer Antwort geschieht. Der Benutzerordner ist ein Wegwerf-Ordner.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Restore
        {
            ~Restore() { setOwnInstrumentFolderForTests(QString()); }
        } back;

        // zwei fremde Dateien mit demselben Namen an zwei Orten, mit verschiedenem Inhalt
        REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("a")));
        REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("b")));
        const QString foreign = QDir(tmp.path()).filePath(QStringLiteral("a/Fremd Klang.lvinst"));
        const QString different = QDir(tmp.path()).filePath(QStringLiteral("b/Fremd Klang.lvinst"));
        Instrument one = *findInstrument(QStringLiteral("strings"));
        one.title = QStringLiteral("Fremder Klang");
        REQUIRE(saveInstrument(one, foreign));
        Instrument two = *findInstrument(QStringLiteral("organ"));
        two.title = QStringLiteral("Anderer Klang");
        REQUIRE(saveInstrument(two, different));

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            reported << was;
            loop = fresh;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        auto* selection = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(selection != nullptr);

        // --- kopieren: der Ordner entsteht, die Datei heisst nach ihrer Datei, das Muster nennt user:<name>
        CHECK_FALSE(QFileInfo::exists(ownInstrumentFolder()));
        REQUIRE(editor.takeInstrumentFile(foreign, true));
        CHECK(loop.pattern[0].instrument == QStringLiteral("user:fremd_klang"));
        CHECK(reported == QStringList{QStringLiteral("Change instrument")});
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("fremd_klang"))));
        CHECK(QFileInfo::exists(foreign));  // das Original bleibt
        CHECK(selection->text().startsWith(QStringLiteral("Fremder Klang")));
        Instrument fetched;
        REQUIRE(holeInstrument(QStringLiteral("user:fremd_klang"), fetched));
        CHECK(fetched.layers == one.layers);

        // --- dieselbe Datei noch einmal: keine zweite Kopie, nichts aendert sich
        REQUIRE(editor.takeInstrumentFile(foreign, true));
        CHECK(reported.size() == 1);
        CHECK_FALSE(QFileInfo::exists(ownFile(QStringLiteral("fremd_klang_2"))));
        // ... auch aus dem Ordner der eigenen selbst gewaehlt
        CHECK(addToOwnInstruments(ownFile(QStringLiteral("fremd_klang"))) == QStringLiteral("user:fremd_klang"));

        // --- eine andere Datei mit demselben Namen: sie bekommt eine Zahl, die erste bleibt
        REQUIRE(editor.takeInstrumentFile(different, true));
        CHECK(loop.pattern[0].instrument == QStringLiteral("user:fremd_klang_2"));
        REQUIRE(holeInstrument(QStringLiteral("user:fremd_klang"), fetched));
        CHECK(fetched.title == QStringLiteral("Fremder Klang"));
        REQUIRE(holeInstrument(QStringLiteral("user:fremd_klang_2"), fetched));
        CHECK(fetched.title == QStringLiteral("Anderer Klang"));
        CHECK(ownInstruments().size() == 2);

        // --- am Ort lassen: im Muster steht der Pfad, kopiert wird nichts
        REQUIRE(editor.takeInstrumentFile(foreign, false));
        CHECK(loop.pattern[0].instrument == foreign);
        CHECK(ownInstruments().size() == 2);

        // --- was kein Instrument ist, wird nicht kopiert, und das Muster bleibt
        const QString nonsense = QDir(tmp.path()).filePath(QStringLiteral("unsinn.lvinst"));
        {
            QFile file(nonsense);
            REQUIRE(file.open(QIODevice::WriteOnly));
            file.write("kein Instrument");
        }
        const int previous = static_cast<int>(reported.size());
        CHECK_FALSE(editor.takeInstrumentFile(nonsense, true));
        CHECK_FALSE(editor.takeInstrumentFile(QDir(tmp.path()).filePath(QStringLiteral("fehlt.lvinst")), true));
        CHECK(reported.size() == previous);
        CHECK(loop.pattern[0].instrument == foreign);
        CHECK(ownInstruments().size() == 2);
    }

    TEST_CASE("Instrument editor: shows a base — every change is a new version of the loop")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentEditor editor;  // nicht gezeigt: kein Fenster
        Loop loop = probe();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& was) {
            reported << was;
            loop = fresh;
            editor.setLoop(loop);  // wie das Panel: die Fassung gilt
        });

        CHECK_FALSE(editor.showState(loop, QStringLiteral("gibt es nicht")));
        CHECK_FALSE(editor.showState(loop, QStringLiteral("D")));  // ein Drumkit: nicht hier
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.windowTitle() == QStringLiteral("Instrument pattern: Mel"));
        CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentUsers"))->text() == QStringLiteral("· used by 2 clips"));
        // das Instrument steht als Text in der Zeile, daneben Browse... (seit 14c)
        auto* selection = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(selection != nullptr);
        CHECK(selection->text() == QStringLiteral("Piano"));
        // davor das Datei-Icon der Instrumente (S120)
        auto* soundIcon = editor.findChild<QLabel*>(QStringLiteral("instrumentSoundIcon"));
        REQUIRE(soundIcon != nullptr);
        CHECK_FALSE(soundIcon->pixmap().isNull());
        CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentSound")) == nullptr);
        REQUIRE(editor.findChild<QPushButton*>(QStringLiteral("instrumentBrowse")) != nullptr);

        // --- Instrument, Lautstaerke, Panorama, Stumm, Takte
        editor.setInstrument(QStringLiteral("strings"));
        CHECK(reported.last() == QStringLiteral("Change instrument"));
        CHECK(loop.pattern[0].instrument == QStringLiteral("strings"));
        CHECK(selection->text() == QStringLiteral("Strings"));
        // was sich nicht finden laesst, bleibt stehen und sagt es
        CHECK(InstrumentEditor::instrumentDisplay(QStringLiteral("tuba")) == QStringLiteral("tuba (not found)"));
        CHECK(InstrumentEditor::instrumentDisplay(QStringLiteral("user:gibt_es_nicht")) ==
              QStringLiteral("user:gibt_es_nicht (not found)"));
        editor.setInstrument(QStringLiteral("strings"));  // dasselbe noch einmal: nichts
        CHECK(reported.size() == 1);
        editor.setLoudness(0.5);
        CHECK(reported.last() == QStringLiteral("Change pattern volume"));
        CHECK(loop.pattern[0].loudness == doctest::Approx(0.5));
        editor.setPan(-2.0);
        CHECK(loop.pattern[0].pan == doctest::Approx(-1.0));
        editor.setMuted(true);
        CHECK(reported.last() == QStringLiteral("Mute pattern"));
        CHECK(loop.pattern[0].muted);
        editor.setMuted(false);
        editor.setBars(8);
        CHECK(reported.last() == QStringLiteral("Change pattern length"));
        CHECK(loop.pattern[0].bars == 8);
        CHECK(editor.grid()->pattern().bars == 8);
        // beide Clips der Basis sind mitgewachsen: der zweite beginnt, wo der erste jetzt endet
        CHECK(loop.channels[0].clips[1].startBar == 8);
        CHECK(loop.passBars() == 16);

        // --- eine Note im Raster: die neue Fassung traegt sie, sortiert
        NoteGrid* grid = editor.grid();
        grid->resize(kWidth, kHeight);
        grid->showPitch(60);
        const auto place = [&](int step, int height) {
            return QPoint(grid->xFromStep(step) + 4, grid->yOfPitch(height) + 5);
        };
        click(*grid, place(8, 62));
        click(*grid, place(2, 60));
        CHECK(reported.last() == QStringLiteral("Add note"));
        REQUIRE(loop.pattern[0].notes.size() == 2);
        CHECK(loop.pattern[0].notes[0] == Note{2, 1, 60, 1.0});
        CHECK(loop.pattern[0].notes[1] == Note{8, 1, 62, 1.0});
        CHECK(grid->pattern().notes == loop.pattern[0].notes);
        CHECK(grid->selection() == 0);  // die zuletzt gesetzte bleibt gewaehlt, auch nach dem Sortieren

        // --- Play pattern und eine Taste der Klaviatur gehen ans Panel
        QStringList requested;
        QObject::connect(&editor, &InstrumentEditor::playRequested, &editor,
                         [&](bool an) { requested << (an ? QStringLiteral("an") : QStringLiteral("aus")); });
        QObject::connect(&editor, &InstrumentEditor::toneRequested, &editor,
                         [&](int height) { requested << QString::number(height); });
        auto* play = editor.findChild<QPushButton*>(QStringLiteral("instrumentPlay"));
        REQUIRE(play != nullptr);
        play->click();
        editor.setPlaying(true, 3.5);
        CHECK(play->text() == QStringLiteral("Stop"));
        play->click();
        editor.setPlaying(false, 0.0);
        CHECK(play->text() == QStringLiteral("Play pattern"));
        click(*grid, QPoint(10, grid->yOfPitch(64) + 5));
        CHECK(requested == QStringList{QStringLiteral("an"), QStringLiteral("aus"), QStringLiteral("64")});
        // der Hinweis, warum die Tasten stumm bleiben
        auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentHint"));
        REQUIRE(hint != nullptr);
        CHECK(hint->text().isEmpty());
        editor.setHint(QStringLiteral("Keys are silent while the loop plays"));
        CHECK(hint->text() == QStringLiteral("Keys are silent while the loop plays"));
        editor.setHint(QString());
        // die Spitze: ohne Wiedergabe ein Strich
        auto* peak = editor.findChild<QLabel*>(QStringLiteral("instrumentPeak"));
        editor.setPeak(0.42);
        CHECK(peak->text() == QStringLiteral("0.42"));
        editor.setPeak(-1.0);
        CHECK(peak->text() == QStringLiteral("–"));

        // --- ein Instrument, das dieses Programm nicht kennt, bleibt in der Zeile stehen
        Loop foreign = loop;
        patternIn(foreign, QStringLiteral("Mel"))->instrument = QStringLiteral("tuba");
        editor.setLoop(foreign);
        CHECK(selection->text() == QStringLiteral("tuba (not found)"));
        editor.setLoop(loop);
        CHECK(selection->text() == InstrumentEditor::instrumentDisplay(loop.pattern[0].instrument));
        CHECK_FALSE(selection->text().contains(QStringLiteral("not found")));

        // --- die Basis wird umbenannt: der Editor folgt; es gibt sie nicht mehr: er ist leer
        Loop renamed = loop;
        REQUIRE(renameBase(renamed, QStringLiteral("Mel"), QStringLiteral("Tune")));
        CHECK(followBase(loop, QStringLiteral("Mel"), renamed) == QStringLiteral("Tune"));
        editor.setLoop(renamed);
        CHECK(editor.pattern() == QStringLiteral("Tune"));
        CHECK(editor.windowTitle() == QStringLiteral("Instrument pattern: Tune"));
        Loop without = renamed;
        REQUIRE(deleteClip(without, 0, 1));
        REQUIRE(deleteClip(without, 0, 0));
        CHECK(followBase(renamed, QStringLiteral("Tune"), without).isEmpty());
        editor.setLoop(without);
        CHECK(editor.pattern().isEmpty());

        // `LUMIVIZ_INSTRUMENT_EDITOR_BILD=<datei.png>` legt ein Bild des Editors mit dem Beispiel ab
        if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_EDITOR_BILD"); !image.isEmpty())
        {
            QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
            for (int i = 0; i < 6; ++i) root.cdUp();
            Loop example;
            REQUIRE(loadLoop(root.filePath(QStringLiteral("asset/loop/instrument_demo.lvloop")), example));
            InstrumentEditor shown;
            REQUIRE(shown.showState(example, QStringLiteral("Melody")));
            shown.resize(1100, 560);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            shown.setPlaying(true, 21.5);
            shown.setPeak(0.62);
            CHECK(shown.grab().save(image));
        }
    }
}
