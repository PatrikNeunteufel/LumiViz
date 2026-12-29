/**
 ****************************************************************************************
 * @file   test_LoopInstrumentEditor.cpp
 * @brief  Loop, stage 9b: the instrument editor — the grid of the notes above
 *         the keyboard and the window around it
 *         (docs/audio/Loop_Konzept.md §4f)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a window: grid and editor are not shown, the mouse
 * arrives as an event. `LUMIVIZ_INSTRUMENT_EDITOR_IMAGE=<datei.png>` stores an
 * image of the editor with the example `asset/loop/instrument_demo.lvloop`.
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

// The groups of the Creator can be collapsed, and the program remembers the setting
// (S116). In the tests it is neither read nor remembered — otherwise their outcome would depend on
// what somebody collapsed in the program. Applies to the whole test exe, also to Creators
// that editors in other files create.
const bool kDoNotRememberGroups = (InstrumentCreator::setRememberGroups(false), true);

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton pianoKey, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), pianoKey, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

/// A click with the Shift key held (in the row of the bars: the insertion marker, B4 b).
void shiftClick(QWidget& target, QPoint place)
{
    for (const auto& [kind, keys] : {std::pair{QEvent::MouseButtonPress, Qt::MouseButtons(Qt::LeftButton)},
                                      std::pair{QEvent::MouseButtonRelease, Qt::MouseButtons(Qt::NoButton)}})
    {
        QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), Qt::LeftButton, keys, Qt::ShiftModifier);
        QCoreApplication::sendEvent(&target, &event);
    }
}

void drag(QWidget& target, QPoint from, QPoint to)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

/// A loop with an instrument pattern "Mel" (four bars) and a drum kit "D".
Loop probe()
{
    Loop loop;
    Pattern mel;
    mel.name = QStringLiteral("Mel");
    mel.kind = PatternKind::Instrument;
    mel.instrument = QStringLiteral("piano");
    Pattern drums;
    drums.name = QStringLiteral("D");
    loop.pattern = {mel, drums};
    loop.channels = {{QStringLiteral("Lead"), true, {{QStringLiteral("Mel"), 0, 1}, {QStringLiteral("Mel"), 8, 1}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("D"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

/// The size at which 64 steps and 20 pitches are visible.
constexpr int kWidth = NoteGrid::kKeyboardWidth + 64 * NoteGrid::kStepWidth;
constexpr int kHeight = NoteGrid::kHeaderHeight + 20 * NoteGrid::kRowHeight + NoteGrid::kLoudnessHeight;

template <class Kind>
bool actual(const LayerEffectBlock& effectBlock)
{
    return std::holds_alternative<Kind>(effectBlock);
}

/// Select the first effect block of this kind in the row Signal path — its controls are then
/// below the row (stage 16c). If a Filter or a Drive is missing, it is added.
template <class Kind>
void selectEffectBlock(InstrumentCreator& creator)
{
    const std::vector<LayerEffectBlock>& series = creator.layer().series;
    for (std::size_t i = 0; i < series.size(); ++i)
        if (std::holds_alternative<Kind>(series[i]))
        {
            creator.selectPosition(static_cast<int>(i));
            return;
        }
    if constexpr (std::is_same_v<Kind, LayerFilter>)
        REQUIRE(creator.insertFilter());
    else if constexpr (std::is_same_v<Kind, LayerDrive>)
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

        NoteGrid grid;  // not shown: no window
        grid.resize(kWidth, kHeight);
        Pattern pattern = probe().pattern[0];
        grid.setPattern(pattern, 4, 4);
        QStringList reported;
        QObject::connect(&grid, &NoteGrid::changed, &grid, [&](const Pattern& fresh, const QString& what) {
            reported << what;
            // like the editor: the version applies, sorted
            Loop loop;
            loop.pattern = {fresh};
            loop.sanitize();
            pattern = loop.pattern[0];
            grid.setPattern(pattern, 4, 4);
        });
        std::vector<int> tones;
        QObject::connect(&grid, &NoteGrid::toneRequested, &grid, [&](int height) { tones.push_back(height); });

        // --- scrolling and geometry: six octaves, 20 rows are visible
        CHECK(grid.rollXMax() == 0);
        CHECK(grid.rollYMax() == (kPitchMax - kPitchMin + 1 - 20) * NoteGrid::kRowHeight);
        grid.setScroll(-5, 99999);
        CHECK(grid.rollX() == 0);
        CHECK(grid.rollY() == grid.rollYMax());
        CHECK(grid.pitchAt(grid.loudnessTop() - 1) == kPitchMin);  // at the very bottom: C1
        grid.showPitch(60);
        const auto place = [&](int step, int height) {
            return QPoint(grid.xFromStep(step) + 4, grid.yOfPitch(height) + 5);
        };
        CHECK(grid.pitchAt(place(0, 60).y()) == 60);
        CHECK(grid.pitchAt(place(0, 69).y()) == 69);
        CHECK(grid.stepAt(place(5, 60).x()) == 5);
        CHECK(grid.stepAt(10) == -1);                      // the keyboard
        CHECK(grid.pitchAt(5) == -1);                         // the header
        CHECK(grid.pitchAt(grid.loudnessTop() + 5) == -1);     // the row of the volumes
        CHECK(grid.noteAt(place(4, 60)) == -1);
        // the handle at the end of a note: a third of it, at least 5 and at most 9 pixels
        CHECK(grid.atEdge(Note{4, 1, 60, 1.0}, grid.xFromStep(5) - 5));
        CHECK_FALSE(grid.atEdge(Note{4, 1, 60, 1.0}, grid.xFromStep(5) - 6));
        CHECK(grid.atEdge(Note{8, 4, 64, 1.0}, grid.xFromStep(12) - 9));
        CHECK_FALSE(grid.atEdge(Note{8, 4, 64, 1.0}, grid.xFromStep(12) - 10));

        // --- a click at a free position: a note of one step, it is selected
        click(grid, place(4, 60));
        REQUIRE(reported == QStringList{QStringLiteral("Add note")});
        REQUIRE(pattern.notes.size() == 1);
        CHECK(pattern.notes[0] == Note{4, 1, 60, 1.0});
        CHECK(grid.selection() == 0);
        CHECK(grid.noteAt(place(4, 60)) == 0);

        // --- dragged on while setting: the note becomes longer
        drag(grid, place(8, 64), place(11, 64));
        REQUIRE(reported.size() == 2);
        CHECK(reported.last() == QStringLiteral("Add note"));
        REQUIRE(pattern.notes.size() == 2);
        CHECK(pattern.notes[1] == Note{8, 4, 64, 1.0});

        // --- dragging the right edge: longer and shorter, in whole steps
        drag(grid, QPoint(grid.xFromStep(5) - 2, place(4, 60).y()), place(7, 60));
        CHECK(reported.last() == QStringLiteral("Change note length"));
        CHECK(pattern.notes[0] == Note{4, 4, 60, 1.0});
        drag(grid, QPoint(grid.xFromStep(8) - 2, place(4, 60).y()), place(5, 60));
        CHECK(pattern.notes[0] == Note{4, 2, 60, 1.0});
        // not beyond the end of the pattern
        drag(grid, QPoint(grid.xFromStep(12) - 2, place(8, 64).y()), QPoint(kWidth + 400, place(8, 64).y()));
        CHECK(pattern.notes[1] == Note{8, 56, 64, 1.0});
        drag(grid, QPoint(grid.xFromStep(64) - 2, place(8, 64).y()), place(11, 64));
        CHECK(pattern.notes[1] == Note{8, 4, 64, 1.0});

        // --- dragging the note itself: in time and pitch, the handle stays below the mouse
        drag(grid, place(9, 64), place(13, 67));
        CHECK(reported.last() == QStringLiteral("Move note"));
        REQUIRE(pattern.notes.size() == 2);
        CHECK(pattern.notes[1] == Note{12, 4, 67, 1.0});
        CHECK(grid.selection() == 1);
        // it cannot go to the onset of another note of the same pitch
        click(grid, place(20, 67));
        REQUIRE(pattern.notes.size() == 3);
        const int previous = static_cast<int>(reported.size());
        drag(grid, place(20, 67), place(12, 67));
        CHECK(reported.size() == previous);
        CHECK(pattern.notes[2] == Note{20, 1, 67, 1.0});
        // a click on a note only selects it
        click(grid, place(4, 60));
        CHECK(reported.size() == previous);
        CHECK(grid.selection() == 0);

        // --- at the bottom: the volume of the note that starts at the step
        const int center = grid.loudnessTop() + 3 + (NoteGrid::kLoudnessHeight - 6) / 2;
        click(grid, QPoint(grid.xFromStep(12) + 3, center));
        CHECK(reported.last() == QStringLiteral("Change note volume"));
        CHECK(pattern.notes[1].loudness == doctest::Approx(0.5));
        CHECK(pattern.notes[0].loudness == doctest::Approx(1.0));
        // at the very bottom a remainder stays: without volume the note would not exist
        click(grid, QPoint(grid.xFromStep(12) + 3, grid.height() - 1));
        CHECK(pattern.notes[1].loudness == doctest::Approx(0.05));
        REQUIRE(pattern.notes.size() == 3);

        // --- a key of the keyboard requests its tone
        click(grid, QPoint(10, grid.yOfPitch(62) + 5));
        CHECK(tones == std::vector<int>{62});

        // --- Right click deletes the note below it, Del the selected one.
        // Since S113 only with the check box "Right-click deletes": without it the
        // right click marks the note (the menu then has "Delete") and does not delete.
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

        InstrumentCreator creator;  // not shown: no window
        QStringList saved;
        QObject::connect(&creator, &InstrumentCreator::saved, &creator,
                         [&](const QString& filePath) { saved << filePath; });
        QStringList tones;
        // since stage 24d a signal with the notes; without Repeat note soundingMs is 0
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator,
                         [&](const QString& soundRef, const Pattern& notes, int soundingMs) {
                             if (soundingMs == 0) tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
                         });
        const auto slider = [&](const char* id) {
            auto* s = creator.findChild<QSlider*>(QString::fromLatin1(id));
            REQUIRE(s != nullptr);
            return s;
        };

        // --- a bundled instrument: a copy; without a change Save is off
        const Instrument* strings = findInstrument(QStringLiteral("synth_strings"));
        REQUIRE(strings != nullptr);
        creator.openInstrument(*strings);
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: Synth Strings"));
        CHECK(creator.instrument() == *strings);
        CHECK_FALSE(creator.changed());
        CHECK(creator.file().isEmpty());
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() == QStringLiteral("based on Synth Strings"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        auto* reset = creator.findChild<QPushButton*>(QStringLiteral("creatorReset"));
        REQUIRE(save != nullptr);
        REQUIRE(reset != nullptr);
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(reset->isEnabled());
        CHECK_FALSE(creator.save());
        // the controls show the instrument
        CHECK(slider("creatorVoices")->value() == 3);
        CHECK(slider("creatorDetune")->value() == 9);
        CHECK(slider("creatorAttack")->value() == 160);
        // since stage 16c Cutoff and Drive show the effect block that is selected in the row Signal path
        CHECK(slider("creatorCutoff")->value() == 0);
        selectEffectBlock<LayerFilter>(creator);
        CHECK(slider("creatorCutoff")->value() == 60);  // six times the fundamental
        creator.selectPosition(InstrumentCreator::kPositionSource);
        CHECK_FALSE(creator.changed());  // selecting a box changes nothing
        // the images: one oscillation and the envelope of a note
        auto* waveform = creator.findChild<CurveImage*>(QStringLiteral("creatorCycle"));
        auto* envelope = creator.findChild<CurveImage*>(QStringLiteral("creatorEnvelope"));
        REQUIRE(waveform != nullptr);
        REQUIRE(envelope != nullptr);
        CHECK(waveform->values().size() > 300);  // C3 at 44100 Hz: 337 samples
        CHECK(envelope->values().size() == 160);
        CHECK(envelope->values().front() < 0.2f);  // soft onset
        CHECK(envelope->values().back() < 0.05f);  // the sound ends at zero
        CHECK_FALSE(creator.findChild<QLabel*>(QStringLiteral("creatorPeak"))->text().isEmpty());

        // --- a control sets the copy; the title carries an asterisk; Reset takes it back
        slider("creatorAttack")->setValue(300);
        CHECK(creator.layer().attackMs == doctest::Approx(300.0));
        CHECK(creator.changed());
        CHECK(creator.windowTitle() == QStringLiteral("Instrument: Synth Strings *"));
        CHECK(reset->isEnabled());
        // since 14b (S114): Save can be selected even without an own file as soon as something
        // has changed — the button then asks for the name of the own copy
        CHECK(save->isEnabled());
        CHECK(creator.file().isEmpty());
        const std::vector<float> soft = envelope->values();
        slider("creatorAttack")->setValue(0);
        CHECK(envelope->values() != soft);  // the image follows
        reset->click();
        CHECK(creator.instrument() == *strings);
        CHECK_FALSE(creator.changed());
        // a control that nobody drags rounds nothing: the violin has 5.6 Hz vibrato
        creator.openInstrument(*findInstrument(QStringLiteral("synth_violin")));
        slider("creatorLevel")->setValue(50);
        CHECK(creator.layer().vibratoHz == doctest::Approx(5.6));
        CHECK(creator.layer().loudness == doctest::Approx(0.5));
        CHECK(creator.instrument().loudness == doctest::Approx(findInstrument(QStringLiteral("synth_violin"))->loudness));  // the whole instrument has its own control

        // --- the oscillation determines which controls exist
        creator.openInstrument(*strings);
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK(slider("creatorHarmonic2")->isHidden());
        CHECK(slider("creatorDamping")->isHidden());
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sine; });
        CHECK_FALSE(slider("creatorHarmonic2")->isHidden());
        slider("creatorHarmonic3")->setValue(40);
        REQUIRE(creator.layer().overtones.size() == 2);
        CHECK(creator.layer().overtones[1] == doctest::Approx(0.4));
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
        CHECK(slider("creatorVoices")->isHidden());
        CHECK(slider("creatorCutoff")->isHidden());
        CHECK(slider("creatorHarmonic2")->isHidden());
        CHECK_FALSE(slider("creatorDamping")->isHidden());
        // since stage 16c the Envelope is an effect block of the row: its controls are there when it is selected
        CHECK(slider("creatorAttack")->isHidden());
        selectEffectBlock<LayerEnvelope>(creator);
        CHECK_FALSE(slider("creatorAttack")->isHidden());
        CHECK(slider("creatorDecay")->isHidden());  // the string fades away by itself
        CHECK(slider("creatorDamping")->isHidden());  // belongs to Source
        creator.selectPosition(InstrumentCreator::kPositionSource);
        auto* waveChoice = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        REQUIRE(waveChoice != nullptr);
        CHECK(waveChoice->currentText() == QStringLiteral("Plucked string"));
        CHECK(waveChoice->count() == 8);  // since S115 also Sample, since S116 Noise, since S121 Shape

        // --- stage 11d: Pitch sweep and Sweep time; the oscillation Noise
        {
            const auto isSteady = [&creator](const QString& text) {
                for (const QLabel* field : creator.findChildren<QLabel*>())
                    if (!field->isHidden() && field->text() == text) return true;
                return false;
            };
            CHECK(slider("creatorPitchSweep")->isHidden());  // the string does not know it
            CHECK(slider("creatorSweepTime")->isHidden());
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sine; });
            QSlider* path = slider("creatorPitchSweep");
            QSlider* time = slider("creatorSweepTime");
            CHECK_FALSE(path->isHidden());
            CHECK(path->minimum() == -24);
            CHECK(path->maximum() == 48);
            CHECK(path->value() == 0);
            CHECK(isSteady(QStringLiteral("off")));
            CHECK_FALSE(time->isEnabled());  // without a distance no time
            path->setValue(22);
            CHECK(creator.layer().pitchStartHt == 22.0);
            CHECK(isSteady(QString::fromUtf8("↓ 22 st")));  // it falls
            CHECK(time->isEnabled());
            CHECK(time->value() == 20);  // preset to 100 ms
            time->setValue(21);
            CHECK(creator.layer().pitchTimeMs == doctest::Approx(105.0));
            CHECK(isSteady(QStringLiteral("105 ms")));
            path->setValue(-12);
            CHECK(creator.layer().pitchStartHt == -12.0);
            CHECK(isSteady(QString::fromUtf8("↑ 12 st")));  // it rises
            // a sample layer has it too (N2 a)
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sample; });
            CHECK_FALSE(path->isHidden());
            CHECK(slider("creatorVoices")->isHidden());
            // Noise: no pitch — Voices, Detune, Harmonics, Vibrato and Pitch sweep are missing
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::WhiteNoise; });
            CHECK(waveChoice->currentText() == QStringLiteral("Noise"));
            for (const char* remove2 : {"creatorPitchSweep", "creatorSweepTime", "creatorVoices", "creatorDetune", "creatorHarmonic2",
                                     "creatorVibratoRate", "creatorDamping", "creatorFineTune"})
            {
                CAPTURE(remove2);
                CHECK(slider(remove2)->isHidden());
            }
            // Envelope, Filter and Drive are effect blocks of the row: each shows its controls when it is selected
            selectEffectBlock<LayerEnvelope>(creator);
            for (const char* present : {"creatorAttack", "creatorDecay", "creatorSustain", "creatorRelease"})
            {
                CAPTURE(present);
                CHECK_FALSE(slider(present)->isHidden());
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

            // --- stage 11e: Type and Resonance at the Filter (it is selected)
            auto* kind = creator.findChild<QComboBox*>(QStringLiteral("creatorFilterType"));
            REQUIRE(kind != nullptr);
            QSlider* resonance = slider("creatorResonance");
            CHECK(kind->count() == 3);
            CHECK(kind->currentText() == QStringLiteral("Low-pass"));  // every layer from earlier
            CHECK_FALSE(kind->isHidden());
            CHECK_FALSE(resonance->isHidden());
            slider("creatorCutoff")->setValue(0);  // "open": no filter, nothing to set
            CHECK_FALSE(kind->isEnabled());
            CHECK_FALSE(resonance->isEnabled());
            slider("creatorCutoff")->setValue(46);
            CHECK(kind->isEnabled());
            CHECK(resonance->isEnabled());
            kind->setCurrentIndex(kind->findText(QStringLiteral("Band-pass")));
            Q_EMIT kind->activated(kind->currentIndex());
            CHECK(creator.layer().filter().kind == FilterKind::Bandpass);
            resonance->setValue(15);
            CHECK(creator.layer().filter().resonance == doctest::Approx(0.15));
            CHECK(isSteady(QStringLiteral("15 %")));
            creator.changeLayer([](Layer& s) { s.fetchFilter().kind = FilterKind::HighPass; });
            CHECK(kind->currentText() == QStringLiteral("High-pass"));  // the selection follows
            // the string has no filter
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
            CHECK(kind->isHidden());
            CHECK(resonance->isHidden());

            // --- collapsing and expanding groups (Patrik's request S116): a click on the heading.
            //     Since stage 16c only Oscillator and Vibrato are left, below Source — Envelope and
            //     Filter are effect blocks of the row Signal path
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
            CHECK_FALSE(oscillator->isHidden());  // the heading stays
            CHECK(waveChoice->isHidden());
            CHECK(slider("creatorDamping")->isHidden());
            CHECK_FALSE(slider("creatorTranspose")->isHidden());  // is above the group
            // a change to the layer expands nothing
            creator.changeLayer([](Layer& s) { s.loudness = 0.6; });
            CHECK(waveChoice->isHidden());
            // a different box and back: the group stays closed
            selectEffectBlock<LayerEnvelope>(creator);
            CHECK_FALSE(slider("creatorAttack")->isHidden());
            CHECK(oscillator->isHidden());  // the heading belongs to Source
            creator.selectPosition(InstrumentCreator::kPositionSource);
            CHECK_FALSE(oscillator->isHidden());
            CHECK(waveChoice->isHidden());
            // open again: what the string does not know is still missing
            oscillator->click();
            CHECK_FALSE(waveChoice->isHidden());
            CHECK_FALSE(slider("creatorDamping")->isHidden());
            CHECK(slider("creatorVoices")->isHidden());
            CHECK(vibrato->isHidden());  // the string has no vibrato: no heading either
            // the setting is remembered and applies to the next window (in own settings)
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
            // --- Finding Patrik S116: with every expanded group the window grew, beyond the
            //     screen. The controls of the layer are now in a field that scrolls — the window
            //     keeps its size, no matter what is expanded or collapsed
            {
                auto* roles = creator.findChild<QScrollArea*>(QStringLiteral("creatorLayerScroll"));
                REQUIRE(roles != nullptr);
                creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sine; });  // the most rows
                CHECK(creator.minimumSizeHint().height() < 600);  // the column no longer determines the height
                creator.setAttribute(Qt::WA_DontShowOnScreen);
                // 540 instead of 500 (stage 23e): the row Tuning needs one more row of height
                creator.resize(1000, 540);
                creator.show();
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));
                CHECK(roles->verticalScrollBar()->maximum() > 0);  // not everything fits: the scroll bar is there
                const int farEnd = roles->verticalScrollBar()->maximum();
                // the rows are not squeezed: each has the height it needs — the
                // content (what can be scrolled and what is visible) stays that tall, no matter how tall the window
                CHECK(farEnd + roles->viewport()->height() > 530);
                CHECK(waveChoice->height() >= waveChoice->sizeHint().height());
                CHECK(slider("creatorAttack")->height() >= slider("creatorAttack")->sizeHint().height());
                for (const char* group : {"oscillator", "vibrato"}) creator.setGroupClosed(QLatin1String(group), true);
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));
                CHECK(roles->verticalScrollBar()->maximum() == 0);  // everything collapsed: nothing to scroll
                for (const char* group : {"oscillator", "vibrato"}) creator.setGroupClosed(QLatin1String(group), false);
                QCoreApplication::processEvents();
                CHECK(creator.size() == QSize(1000, 540));  // expanded again: the window has not grown
                CHECK(roles->verticalScrollBar()->maximum() == farEnd);
                // the mouse wheel over a control scrolls the field and does not change the control
                QSlider* loudness = slider("creatorLevel");
                const int previous = loudness->value();
                QWheelEvent rad(QPointF(5, 5), loudness->mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, -120), Qt::NoButton,
                                Qt::NoModifier, Qt::NoScrollPhase, false);
                QCoreApplication::sendEvent(loudness, &rad);
                CHECK(loudness->value() == previous);
                CHECK_FALSE(rad.isAccepted());  // it does not accept it: a real wheel event thereby passes on to the field
                // (that the field scrolls in the process cannot be checked here — Qt passes only an event
                //  from the system on to the surrounding window, not one sent by hand)
                creator.hide();
                creator.resize(1000, 680);
            }
            creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::WhiteNoise; });
            // `LUMIVIZ_INSTRUMENT_NOISE_IMAGE=<datei.png>` stores an image of the Creator with a noise layer,
            // one with collapsed groups and one with Pitch sweep
            if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_NOISE_IMAGE"); !image.isEmpty())
            {
                CHECK(creator.grab().save(image));
                creator.setGroupClosed(QStringLiteral("envelope"), true);
                creator.setGroupClosed(QStringLiteral("oscillator"), true);
                CHECK(creator.grab().save(image + QStringLiteral(".zu.png")));
                creator.setGroupClosed(QStringLiteral("envelope"), false);
                creator.setGroupClosed(QStringLiteral("oscillator"), false);
                creator.changeLayer([](Layer& s) {
                    s.oscillation = Oscillation::Sine;
                    s.pitchStartHt = 22.0;
                });
                CHECK(creator.grab().save(image + QStringLiteral(".sweep.png")));
            }
        }

        // --- Save as: the file is created, it is now the file of the Creator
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
        // the original stays
        CHECK(findInstrument(QStringLiteral("synth_strings"))->layers[0].detuneCent == doctest::Approx(9.0));

        // --- Save: into the own file — if the level deviates (27f), the Creator asks: leave it that way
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
        // opening an own file: Save works right away
        creator.openInstrument(fromFile);
        CHECK(creator.file() == filePath);
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorBasedOn"))->text() == QStringLiteral("my_strings.lvinst"));

        // --- auditioning: the copy — even unsaved — is in the preview file
        slider("creatorRelease")->setValue(7);  // 70 ms
        REQUIRE(creator.changed());
        REQUIRE(creator.audition(60));
        CHECK(tones == QStringList{QStringLiteral("60 ") + InstrumentCreator::previewFile()});
        Instrument previewed;
        REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
        CHECK(previewed.layers[0].releaseMs == doctest::Approx(70.0));
        REQUIRE(loadInstrument(filePath, fromFile));
        CHECK(fromFile.layers[0].releaseMs != doctest::Approx(70.0));  // the own file stays until Save
        // the keyboard: C3 to C5, black keys are on top
        auto* keys = creator.findChild<KeyStrip*>(QStringLiteral("creatorKeys"));
        REQUIRE(keys != nullptr);
        keys->resize(300, 48);
        for (const int height : {48, 49, 60, 61, 71, 72}) CHECK(keys->pitchAt(keys->placeOf(height)) == height);
        CHECK(keys->pitchAt(QPoint(-5, 10)) == -1);
        click(*keys, keys->placeOf(61));
        CHECK(tones.last().startsWith(QStringLiteral("61 ")));

        // --- Repeat note (Patrik's request S116): the clicked tone plays again and again, the key is
        //     highlighted meanwhile; "every n beats" sets the interval — that is how long the tone may sound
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
            CHECK(keys->selected() == -1);        // without Repeat no key is highlighted
            CHECK(creator.repeatPitch() == 61);  // the one clicked last
            CHECK(distance->count() == 5);
            CHECK(distance->currentText() == QStringLiteral("every 2 beats"));
            CHECK(creator.repeatMs() == 1000);   // two beats at 120 BPM
            creator.setBeatMs(100.0);           // a fast tempo, so that the test does not wait
            CHECK(creator.repeatMs() == 250);    // never closer than 250 ms
            creator.setRepeatBeats(4);
            CHECK(distance->currentText() == QStringLiteral("every 4 beats"));
            CHECK(creator.repeatMs() == 400);
            creator.setRepeatBeats(3);      // the selection does not list it: stays
            CHECK(creator.repeatBeats() == 4);
            const int brief = static_cast<int>(tones.size());

            repeat->setChecked(true);
            CHECK(creator.isRepeating());
            CHECK(keys->selected() == 61);
            CHECK(longLength == QStringList{QStringLiteral("61 400")});  // right away, and with the time until the next one
            QElapsedTimer clock;
            clock.start();
            while (longLength.size() < 3 && clock.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(longLength.size() >= 3);
            CHECK(clock.elapsed() >= 700);  // two more at an interval of 400 ms
            // a different key: it plays immediately, is highlighted, and the interval counts from it on
            click(*keys, keys->placeOf(64));
            CHECK(longLength.last() == QStringLiteral("64 400"));
            CHECK(keys->selected() == 64);
            CHECK(creator.repeatPitch() == 64);
            // what a control changes can be heard at the next tone: the preview file carries it
            slider("creatorRelease")->setValue(9);
            const int before = static_cast<int>(longLength.size());
            clock.restart();
            while (longLength.size() == before && clock.elapsed() < 3000) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
            CHECK(previewed.layers[0].releaseMs == doctest::Approx(90.0));
            // a different interval applies right away
            distance->setCurrentIndex(distance->findData(1));
            Q_EMIT distance->activated(distance->currentIndex());
            CHECK(creator.repeatMs() == 250);
            // off: it ends, the key is no longer highlighted, a click plays briefly again
            repeat->setChecked(false);
            CHECK_FALSE(creator.isRepeating());
            CHECK(keys->selected() == -1);
            const int end = static_cast<int>(longLength.size());
            clock.restart();
            while (clock.elapsed() < 600) QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
            CHECK(longLength.size() == end);
            CHECK(tones.size() == brief);  // during Repeat nothing went through the short path
            click(*keys, keys->placeOf(60));
            CHECK(tones.size() == brief + 1);
            creator.setBeatMs(500.0);
        }
        creator.reset();  // leave nothing unsaved behind
        QFile::remove(InstrumentCreator::previewFile());
    }

    TEST_CASE("Instrument Creator: layers — create and select and order — the controls apply to the selected one")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentCreator creator;  // not shown: no window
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

        // --- an instrument with one layer: as before, only with the list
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
        CHECK(waveform->second().empty());  // one layer: no second curve
        CHECK_FALSE(creator.remove());
        CHECK_FALSE(creator.slide(1));
        // tenths of a dB since stage 27c — the Volume of the organ at the reference
        CHECK(slider("creatorMasterLevel")->value() == static_cast<int>(std::lround(200.0 * std::log10(organ->loudness))));
        const QString peakOne = peak->text();

        // --- Add layer: basic settings, selected; the controls now show it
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
        CHECK(waveform->second().size() == waveform->values().size());  // the selected one dashed
        CHECK(envelope->second().size() == 160);
        CHECK(peak->text() != peakOne);  // Peak applies to the sum

        // --- the controls of the layer: Transpose, Start offset, Drive, Level, Name
        slider("creatorTranspose")->setValue(12);
        slider("creatorStartOffset")->setValue(8);  // 40 ms
        REQUIRE(creator.insertDrive());  // since stage 16c an effect block of the row: it is added with 30 %
        slider("creatorDrive")->setValue(30);
        slider("creatorLevel")->setValue(35);
        // Pan per layer (stage 18): the control in the box Level; the box names Pan only off center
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
        CHECK(creator.instrument().layers[0] == organ->layers[0]);  // the first stayed as it was
        // the control of the whole instrument
        slider("creatorMasterLevel")->setValue(-60);  // −6,0 dB
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, -0.3)));
        slider("creatorMasterLevel")->setValue(60);  // +6.0 dB: above 1 (LL6 a)
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, 0.3)));
        slider("creatorMasterLevel")->setValue(-600);  // at the far left: silent
        CHECK(creator.instrument().loudness == 0.0);
        slider("creatorMasterLevel")->setValue(-19);
        CHECK(creator.instrument().loudness == doctest::Approx(std::pow(10.0, -0.095)));
        CHECK(creator.layer().loudness == doctest::Approx(0.35));

        // --- selecting: a click in the list; the middle shows the other layer
        list->setCurrentRow(0);
        CHECK(creator.selected() == 0);
        CHECK(header->text() == QStringLiteral("Layer 1"));
        CHECK(slider("creatorTranspose")->value() == 0);
        CHECK(slider("creatorLevel")->value() == qRound(organ->layers[0].loudness * 100.0));
        CHECK(creator.instrument().layers[1].offsetSemitones == 12);  // nothing changed when switching
        CHECK_FALSE(button("creatorLayerUp")->isEnabled());
        CHECK(button("creatorLayerDown")->isEnabled());

        // --- the check box mutes; Peak falls to the other layer
        const QString peakBoth = peak->text();
        list->item(0)->setCheckState(Qt::Unchecked);
        CHECK_FALSE(creator.instrument().layers[0].on);
        CHECK(creator.instrument().layers[1].on);
        CHECK(peak->text() != peakBoth);
        list->item(0)->setCheckState(Qt::Checked);
        CHECK(creator.instrument().layers[0].on);

        // --- Add layer from instrument: copied, has the same name as the instrument
        const Instrument* strings = findInstrument(QStringLiteral("synth_strings"));
        REQUIRE(creator.layersFrom(*strings) == 1);
        REQUIRE(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 2);
        CHECK(creator.layer().name == QStringLiteral("Synth Strings"));
        CHECK(creator.layer().voices == 3);
        CHECK(slider("creatorVoices")->value() == 3);
        CHECK(findInstrument(QStringLiteral("synth_strings"))->layers[0].name.isEmpty());  // the original stays

        // --- Duplicate, reorder, Remove
        creator.select(1);
        button("creatorDuplicateLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 4);
        CHECK(creator.selected() == 2);
        CHECK(creator.instrument().layers[2] == creator.instrument().layers[1]);
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Synth Strings"));
        // eight is the end (four until stage 17; decision Patrik S120)
        CHECK(button("creatorAddLayer")->isEnabled());
        while (creator.instrument().layers.size() < 8) REQUIRE(creator.newLayer());
        CHECK(list->count() == 8);
        CHECK(creator.selected() == 7);  // the new one is selected
        CHECK_FALSE(button("creatorAddLayer")->isEnabled());
        CHECK_FALSE(button("creatorAddLayerFrom")->isEnabled());
        CHECK_FALSE(button("creatorDuplicateLayer")->isEnabled());
        CHECK_FALSE(creator.newLayer());
        CHECK_FALSE(creator.duplicate());
        CHECK(creator.layersFrom(*strings) == 0);
        CHECK(button("creatorAddLayer")->toolTip().contains(QStringLiteral("up to 8 layers")));
        // the four new ones gone again: they are at the end
        while (creator.instrument().layers.size() > 4)
        {
            creator.select(static_cast<int>(creator.instrument().layers.size()) - 1);
            REQUIRE(creator.remove());
        }
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Synth Strings"));
        creator.select(3);
        button("creatorLayerUp")->click();
        CHECK(creator.selected() == 2);
        CHECK(creator.instrument().layers[2].name == QStringLiteral("Synth Strings"));
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Shimmer"));
        button("creatorLayerDown")->click();
        CHECK(creator.selected() == 3);
        CHECK(creator.instrument().layers[3].name == QStringLiteral("Synth Strings"));
        CHECK_FALSE(creator.slide(1));
        button("creatorRemoveLayer")->click();
        REQUIRE(creator.instrument().layers.size() == 3);
        CHECK(creator.selected() == 2);  // the last one went: the one before it is selected
        CHECK(creator.layer().name == QStringLiteral("Shimmer"));
        CHECK(list->count() == 3);
        CHECK(button("creatorAddLayer")->isEnabled());

        // --- auditioning: all that are switched on — or the selected one alone, even if it is muted
        creator.changeLayer([](Layer& s) { s.on = false; });
        REQUIRE(creator.audition(60));
        Instrument previewed;
        REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
        REQUIRE(previewed.layers.size() == 3);
        CHECK_FALSE(previewed.layers[2].on);
        selectedOnlyCheckBox->setChecked(true);
        CHECK(creator.selectedOnly());
        REQUIRE(creator.audition(60));
        REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
        REQUIRE(previewed.layers.size() == 1);
        CHECK(previewed.layers[0].name == QStringLiteral("Shimmer"));
        CHECK(previewed.layers[0].on);
        CHECK(previewed.loudness == doctest::Approx(std::pow(10.0, -0.095)));
        creator.setSelectedOnly(false);
        CHECK_FALSE(selectedOnlyCheckBox->isChecked());

        // --- Save as writes all layers; Reset restores them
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
        // opening a different instrument: the selection is at the front again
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

        InstrumentCreator creator;  // not shown: no window
        QStringList saved;
        QObject::connect(&creator, &InstrumentCreator::saved, &creator,
                         [&](const QString& soundRef) { saved << soundRef; });
        const Instrument bundled = *findInstrument(QStringLiteral("house_piano"));
        creator.openInstrument(bundled);

        auto* kind = creator.findChild<QComboBox*>(QStringLiteral("creatorType"));
        auto* genres = creator.findChild<QLineEdit*>(QStringLiteral("creatorGenres"));
        auto* set = creator.findChild<QLineEdit*>(QStringLiteral("creatorDescription"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        REQUIRE(kind != nullptr);
        REQUIRE(genres != nullptr);
        REQUIRE(set != nullptr);
        REQUIRE(save != nullptr);

        // --- the second row shows what the instrument carries
        CHECK(kind->count() == 9);
        CHECK(kind->itemText(3) == QStringLiteral("Pads and strings"));
        CHECK(kind->currentData().toString() == QStringLiteral("keys"));
        CHECK(genres->text() == QStringLiteral("House"));
        CHECK(set->text() == bundled.description);
        CHECK_FALSE(save->isEnabled());  // nothing changed

        // --- changing: like every other change — asterisk, Reset, and Save can also
        //     be selected for a bundled one (it then asks for the name)
        kind->setCurrentIndex(kind->findData(QStringLiteral("bass")));
        Q_EMIT kind->activated(kind->currentIndex());
        CHECK(creator.instrument().kind == QStringLiteral("bass"));
        CHECK(creator.changed());
        CHECK(creator.windowTitle().endsWith(QStringLiteral(" *")));
        CHECK(save->isEnabled());
        CHECK(creator.file().isEmpty());
        CHECK_FALSE(creator.save());  // without a name no file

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
        CHECK(kind->currentData().toString() == QStringLiteral("keys"));
        CHECK(genres->text() == QStringLiteral("House"));

        // --- the suggested name: the title with a number as long as it is that of the preset
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2"));
        creator.change([](Instrument& i) {
            i.kind = QStringLiteral("bass");
            i.genres = {QStringLiteral("Funk")};
        });

        // --- save as an own one: into the user folder, it is called user:<name> afterwards
        CHECK_FALSE(creator.saveAsOwn(QStringLiteral("???")));  // no name can be made from this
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
        REQUIRE(fetchInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.kind == QStringLiteral("bass"));
        CHECK(fetched.genres == QStringList{QStringLiteral("Funk")});
        CHECK(fetched.layers == bundled.layers);
        // the bundled one stays as it is
        CHECK(*findInstrument(QStringLiteral("house_piano")) == bundled);

        // --- Save now writes to its place without asking; it stays user:<name>
        creator.change([](Instrument& i) { i.loudness = 0.5; });
        CHECK(save->isEnabled());
        REQUIRE(creator.save());
        CHECK(saved.size() == 2);
        CHECK(saved.back() == QStringLiteral("user:house_piano_2"));
        CHECK(creator.instrument().name == QStringLiteral("user:house_piano_2"));
        REQUIRE(fetchInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.loudness == doctest::Approx(0.5));

        // --- open an own one: Save knows its place
        creator.openInstrument(fetched);
        CHECK(creator.soundRef() == QStringLiteral("user:house_piano_2"));
        CHECK_FALSE(creator.file().isEmpty());
        creator.change([](Instrument& i) { i.description = QStringLiteral("Changed."); });
        REQUIRE(creator.save());
        REQUIRE(fetchInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.description == QStringLiteral("Changed."));

        // --- Save as... on an own one (decision E1 a, S117): no file dialog but the dialog with the
        //     name, and a copy beside it in the user folder; the first one stays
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
        REQUIRE(fetchInstrument(QStringLiteral("user:house_piano_2"), fetched));
        CHECK(fetched.title == QStringLiteral("House Piano 2"));

        // --- the suggestion avoids a name already taken; an own, free title is used as it is
        creator.openInstrument(bundled);
        CHECK(creator.copySentence().startsWith(QStringLiteral("House Piano is an original LumiViz instrument. Originals are not overwritten")));
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 3"));
        creator.change([](Instrument& i) { i.title = QStringLiteral("Mein Klavier"); });
        CHECK(creator.suggestedTitle() == QStringLiteral("Mein Klavier"));
        creator.change([](Instrument& i) { i.title = QStringLiteral("House Piano 2"); });
        CHECK(creator.suggestedTitle() == QStringLiteral("House Piano 2 2"));

        // --- a file in an arbitrary place (no button leads there any more, a loaded one still exists):
        //     then it is named like its file
        const QString free = QDir(tmp.path()).filePath(QStringLiteral("frei.lvinst"));
        REQUIRE(creator.saveAs(free));
        CHECK(creator.soundRef() == free);
        CHECK(saved.back() == free);
        CHECK(creator.instrument().name == free);

        // --- Save as... from there: the copy goes into the user folder, the file stays
        CHECK(creator.copySentence().contains(QStringLiteral("frei.lvinst stays as it is")));
        REQUIRE(creator.saveAsOwn(QStringLiteral("Aus Datei")));
        CHECK(creator.soundRef() == QStringLiteral("user:aus_datei"));
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("aus_datei"))));
        CHECK(QFileInfo::exists(free));
    }

    TEST_CASE("Instrument Creator: sample as a layer — File and Root note — Sample start and Sustain loop in the image of the recording")
    {
        // Stage 11a, step 2 (sketch approved, Patrik S115; decisions S1 a, S2 a). Without an engine:
        // the test hands out the data the creator requests: two seconds of sine.
        // `LUMIVIZ_INSTRUMENT_SAMPLE_IMAGE=<datei.png>` stores an image of the creator with a sample layer.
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

        InstrumentCreator creator;  // not shown: no window
        QStringList requested;
        QObject::connect(&creator, &InstrumentCreator::sampleRequested, &creator, [&](const QString& soundRef) {
            requested << soundRef;
            if (!QFileInfo::exists(sampleFile(soundRef))) return;
            std::vector<float> data(2 * 96000);  // two seconds at 48000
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

        // --- a computed layer: nothing to be seen of the recording's rows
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

        // --- Waveform: Sample: the rows appear, Voices, Detune and Vibrato go
        const int asSample = waveform->findData(static_cast<int>(Oscillation::Sample));
        REQUIRE(asSample >= 0);
        CHECK(waveform->itemText(asSample) == QStringLiteral("Sample"));
        waveform->setCurrentIndex(asSample);
        Q_EMIT waveform->activated(asSample);
        CHECK(creator.layer().oscillation == Oscillation::Sample);
        CHECK(creator.layer().hold == 1.0);  // a recording sounds as it is at first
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
        // Level and Envelope have had their box in the Signal path row since stage 16c
        CHECK(slider("creatorLevel")->isHidden());
        CHECK(slider("creatorPan")->isHidden());  // Pan is in the Level box (stage 18)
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
        CHECK(requested.isEmpty());  // nothing named: nothing to load
        CHECK(creator.sampleLengthMs() == 0.0);
        auto* list = creator.findChild<QListWidget*>(QStringLiteral("creatorLayers"));
        REQUIRE(list != nullptr);
        CHECK(list->item(0)->text().startsWith(QStringLiteral("Layer 1 · Sample")));

        // --- File..., copied (S2 a): the sample is among the own ones and is called user:<name>
        const QString source = file(QStringLiteral("quelle/Cello A3.wav"), "AAAA");
        REQUIRE(creator.takeSampleFile(source, true));
        CHECK(creator.layer().sample == QStringLiteral("user:cello_a3"));
        CHECK(QFileInfo::exists(QDir(tmp.path()).filePath(QStringLiteral("samples/cello_a3.wav"))));
        CHECK(requested == QStringList{QStringLiteral("user:cello_a3")});  // requested once, then remembered
        CHECK(creator.sampleLengthMs() == doctest::Approx(2000.0));
        CHECK(fileLine->text() == QStringLiteral("cello_a3.wav · 2.0 s · My samples"));
        CHECK(imageTitle->text() == QStringLiteral("The sample"));
        CHECK(image->values().size() == 400);
        CHECK(image->grip(CurveImage::HandleStart) == doctest::Approx(0.0));
        CHECK(image->grip(CurveImage::HandleFrom) < 0.0);  // no sustain loop yet
        CHECK(slider("creatorSampleStart")->isEnabled());
        CHECK(slider("creatorSampleStart")->maximum() == 2000);
        CHECK(slider("creatorLoopTo")->maximum() == 2000);
        CHECK_FALSE(slider("creatorLoopFrom")->isEnabled());  // only with the check box
        CHECK(loop->isEnabled());
        CHECK(creator.changed());

        // --- Root note and Fine tune
        CHECK(rootNote->currentData().toInt() == 60);
        CHECK(rootNote->currentText() == QStringLiteral("C4"));
        const int a3 = rootNote->findData(57);
        rootNote->setCurrentIndex(a3);
        Q_EMIT rootNote->activated(a3);
        CHECK(creator.layer().rootNote == 57);
        CHECK(rootNote->currentText() == QStringLiteral("A3"));
        slider("creatorFineTune")->setValue(12);
        CHECK(creator.layer().fineCent == doctest::Approx(12.0));

        // --- Detect (step 3): measure and suggest; it is only applied with Apply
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
        CHECK(measuredText->isHidden());  // nothing measured yet
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.measured().found);
        CHECK_FALSE(creator.applyMeasured());
        creator.changeLayer([](Layer& s) { s.rootNote = 60; });  // deliberately set wrong
        detect->click();
        REQUIRE(creator.measured().found);
        CHECK(creator.measured().height == 57);  // the test's recording: 220 Hz
        CHECK_FALSE(measuredText->isHidden());
        CHECK(measuredText->text() == QStringLiteral("Detected: A3"));
        CHECK_FALSE(apply->isHidden());
        CHECK(creator.layer().rootNote == 60);  // measured is not yet applied
        CHECK(creator.layer().fineCent == doctest::Approx(12.0));
        apply->click();
        CHECK(creator.layer().rootNote == 57);
        CHECK(creator.layer().fineCent == doctest::Approx(0.0));
        CHECK(rootNote->currentText() == QStringLiteral("A3"));
        CHECK(slider("creatorFineTune")->value() == 0);
        CHECK(measuredText->text() == QStringLiteral("Detected: A3"));  // the result stays visible

        // --- Sample start: with the control and in the image (the red handle)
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
        // grabbed beside it: nothing happens
        drag(*image, QPoint(image->xOf(0.9), 40), QPoint(image->xOf(0.1), 40));
        CHECK(creator.layer().sampleStartMs == doctest::Approx(1000.0).epsilon(0.02));

        // --- Sustain loop: when first switched on, the middle part; from stays below to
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
        // the blue handle on the right, dragged in the image
        drag(*image, QPoint(image->xOf(0.75), 40), QPoint(image->xOf(0.9), 40));
        CHECK(creator.layer().loopToMs == doctest::Approx(1800.0).epsilon(0.02));
        CHECK(creator.layer().loopFromMs == doctest::Approx(400.0));
        // off and on again: the positions stay
        loop->setChecked(false);
        CHECK_FALSE(creator.layer().loop);
        CHECK(image->grip(CurveImage::HandleFrom) < 0.0);
        loop->setChecked(true);
        CHECK(creator.layer().loopFromMs == doctest::Approx(400.0));

        // --- auditioning: the preview file carries the layer as it stands
        QStringList tones;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator, [&](const QString& soundRef, const Pattern& notes, int) {
            tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
        });
        REQUIRE(creator.audition(57));
        Instrument previewed;
        REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
        CHECK(previewed.layers[0] == creator.layer());

        // --- Reference tone: the sample layer alone, plus a sine of the same note
        CHECK_FALSE(reference->isHidden());
        CHECK_FALSE(creator.referenceTone());
        creator.change([](Instrument& i) { i.layers.push_back(Layer{}); });  // a second layer: it does not play along
        creator.changeLayer([](Layer& s) { s.offsetSemitones = 12; });
        reference->setChecked(true);
        CHECK(creator.referenceTone());
        REQUIRE(creator.audition(57));
        REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
        REQUIRE(previewed.layers.size() == 2);
        CHECK(previewed.layers[0] == creator.layer());
        CHECK(previewed.layers[1].name == QStringLiteral("Reference tone"));
        CHECK(previewed.layers[1].oscillation == Oscillation::Sine);
        CHECK(previewed.layers[1].offsetSemitones == 12);  // the note the layer is to play
        CHECK(previewed.layers[1].overtones.empty());
        // a computed layer does not have it: the check box is gone and has no effect
        creator.select(1);
        CHECK(reference->isHidden());
        CHECK(detect->isHidden());
        CHECK(measuredText->isHidden());
        REQUIRE(creator.audition(57));
        REQUIRE(fetchInstrument(InstrumentCreator::previewFile(), previewed));
        CHECK(previewed.layers.size() == 2);
        CHECK(previewed.layers[1].name.isEmpty());  // the instrument as it is
        creator.select(0);
        CHECK_FALSE(measuredText->isHidden());  // back at the layer that was measured
        creator.setReferenceTone(false);
        CHECK_FALSE(reference->isChecked());
        creator.change([](Instrument& i) { i.layers.resize(1); });  // the second layer removed again
        creator.changeLayer([](Layer& s) { s.offsetSemitones = 0; });
        REQUIRE(creator.instrument().layers.size() == 1);
        REQUIRE(creator.layer().oscillation == Oscillation::Sample);

        // --- saved and reopened: everything is still there
        const QString filePath = QDir(tmp.path()).filePath(QStringLiteral("cello.lvinst"));
        REQUIRE(creator.saveAs(filePath));
        Instrument loaded;
        REQUIRE(loadInstrument(filePath, loaded));
        CHECK(loaded.layers[0] == creator.layer());
        creator.openInstrument(loaded);
        CHECK(fileLine->text() == QStringLiteral("cello_a3.wav · 2.0 s · My samples"));
        CHECK(rootNote->currentText() == QStringLiteral("A3"));
        CHECK(loop->isChecked());

        // --- File..., left in place: the layer names the path; another recording starts from scratch
        const QString other = file(QStringLiteral("quelle/andere.wav"), "BBBBBB");
        REQUIRE(creator.takeSampleFile(other, false));
        CHECK(creator.layer().sample == other);
        CHECK(creator.layer().sampleStartMs == 0.0);
        CHECK_FALSE(creator.layer().loop);
        CHECK(creator.layer().rootNote == 57);  // the root note stays until it is set
        CHECK(fileLine->text() == QStringLiteral("andere.wav · 2.0 s"));
        CHECK(QDir(tmp.path()).filePath(QStringLiteral("samples")) == ownSampleFolder());
        CHECK(QDir(ownSampleFolder()).entryList(QDir::Files).size() == 1);  // nothing copied in addition
        // what cannot be copied
        CHECK_FALSE(creator.takeSampleFile(QDir(tmp.path()).filePath(QStringLiteral("fehlt.wav")), true));
        CHECK(creator.layer().sample == other);
        // what was measured on the previous recording does not apply to this one
        CHECK(measuredText->isHidden());
        CHECK(apply->isHidden());
        CHECK_FALSE(creator.measured().found);

        // --- Detect without a clear tone: noise; it says so, there is nothing to apply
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

        // --- Record... (stage 11b): the window "Record sample"; Save and use puts the recording into the layer
        auto* recordButton = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleRecord"));
        REQUIRE(recordButton != nullptr);
        CHECK_FALSE(recordButton->isHidden());
        CHECK(creator.recordingWindow() == nullptr);
        // without an engine: the window opens and says that it cannot record
        REQUIRE(creator.openRecording(false));
        RecordingWindow* recording = creator.recordingWindow();
        REQUIRE(recording != nullptr);
        CHECK(recording->findChild<QLabel*>(QStringLiteral("recordState"))->text() ==
              QStringLiteral("No audio engine — recording is not available"));
        // with an engine: asked on opening
        fake::RecordingEngine recordingEngine;
        recordingEngine.inputs = {fake::input(0, QStringLiteral("Default"), true)};
        creator.setEngineProvider([&recordingEngine]() -> IAudioEngine* { return &recordingEngine; });
        REQUIRE(creator.openRecording(false));
        CHECK(creator.recordingWindow() == recording);  // the same window, not a second one
        CHECK(recording->findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        CHECK(recording->suggestedTitle() == QStringLiteral("Recording"));
        {
            std::vector<float> tone(2 * 48000);  // one second
            for (std::size_t t = 0; t < 48000; ++t)
                tone[2 * t] = tone[2 * t + 1] = static_cast<float>(0.5 * std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0));
            recording->setRecording(std::move(tone), 48000);
        }
        requested.clear();
        creator.changeLayer([](Layer& s) { s.sampleStartMs = 100.0; });
        CHECK(recording->saveAs(QStringLiteral("Mein Ton")) == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sampleStartMs == 0.0);  // another recording starts from scratch
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 48000);
        CHECK(requested == QStringList{QStringLiteral("user:mein_ton")});  // the image requests the new recording
        CHECK(fileLine->text().startsWith(QStringLiteral("mein_ton.wav · ")));
        CHECK(fileLine->text().endsWith(QStringLiteral(" · My samples")));
        CHECK(measuredText->isHidden());  // what was measured applied to the recording before
        // Record... once more: from scratch, with the next free name
        REQUIRE(creator.openRecording(false));
        CHECK(recording->frames() == 0);
        CHECK(recording->suggestedTitle() == QStringLiteral("Recording"));
        // the same sample recorded again (since stage 17 through Save on an opened one):
        // the layer names the same, the data is requested again
        recording->edit(QStringLiteral("user:mein_ton"), std::vector<float>(2 * 48000, 0.1f), 48000);
        recording->setRecording(std::vector<float>(2 * 24000, 0.25f), 48000);
        requested.clear();
        CHECK(recording->save() == QStringLiteral("user:mein_ton"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton"));
        CHECK(requested == QStringList{QStringLiteral("user:mein_ton")});

        // --- Edit... (stage 17b; M1 a, M3 a, M4 a): trim what the layer plays in the same window
        auto* editButton = creator.findChild<QPushButton*>(QStringLiteral("creatorSampleEdit"));
        REQUIRE(editButton != nullptr);
        CHECK(editButton->text() == QStringLiteral("Edit..."));
        CHECK_FALSE(editButton->isHidden());
        CHECK(editButton->isEnabled());
        CHECK(creator.editObstacle().isEmpty());
        REQUIRE(creator.openEditing(false));
        CHECK(creator.recordingWindow() == recording);  // the same window as for Record...
        CHECK(recording->soundRef() == QStringLiteral("user:mein_ton"));
        CHECK(recording->windowTitle() == QStringLiteral("Edit sample – mein_ton"));
        CHECK(recording->frames() == 96000);  // the two seconds the test hands out
        CHECK(recording->excerpt() == Excerpt{0, 96000});
        CHECK(recording->findChild<QPushButton*>(QStringLiteral("recordSave"))->isEnabled());
        // Save, 250 ms removed at the front: Sample start and the loop move along, the data is requested again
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
        // Save as..., cut further forward than the onset: it stays at zero; the layer plays the copy
        REQUIRE(creator.openEditing(false));
        recording->setExcerpt({24000, 96000});
        CHECK(recording->suggestedTitle() == QStringLiteral("mein_ton 2"));
        CHECK(recording->saveAs(recording->suggestedTitle()) == QStringLiteral("user:mein_ton_2"));
        CHECK(creator.layer().sample == QStringLiteral("user:mein_ton_2"));
        CHECK(creator.layer().sampleStartMs == 0.0);
        CHECK(creator.layer().loopFromMs == 0.0);
        CHECK(creator.layer().loopToMs == doctest::Approx(450.0));
        CHECK(creator.layer().loop);
        CHECK(QFileInfo(QDir(ownSampleFolder()).filePath(QStringLiteral("mein_ton.wav"))).size() == 44 + 4 * 60000);  // untouched
        CHECK(fileLine->text().startsWith(QStringLiteral("mein_ton_2.wav · ")));
        // the loop cut away entirely: it is off
        REQUIRE(creator.openEditing(false));
        recording->setExcerpt({48000, 96000});
        CHECK(recording->save() == QStringLiteral("user:mein_ton_2"));
        CHECK_FALSE(creator.layer().loop);
        // a sound from the kit: write-protected; Save is gray, Save as... puts it among the own ones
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
        // Record... after Edit...: from scratch again, without a sample
        REQUIRE(creator.openRecording(false));
        CHECK(recording->soundRef().isEmpty());
        CHECK(recording->windowTitle() == QStringLiteral("Record sample"));
        // longer than 30 seconds: Edit... does not open it and says why
        const QString longLength = file(QStringLiteral("quelle/lang.wav"), "DD");
        rememberSampleData(longLength, 48000, std::vector<float>(2 * 48000 * 31, 0.1f));
        REQUIRE(creator.takeSampleFile(longLength, false));
        CHECK(editButton->isEnabled());
        CHECK_FALSE(creator.openEditing(false));
        CHECK(creator.editObstacle() == QStringLiteral("This sample is longer than 30 s. Edit... works on samples up to 30 s."));
        // without a sample: gray, nothing to open
        creator.setSample(QString());
        CHECK_FALSE(editButton->isEnabled());
        CHECK_FALSE(creator.openEditing(false));
        CHECK(creator.editObstacle().isEmpty());
        creator.setSample(QStringLiteral("user:mein_ton"));

        // --- a sample that does not exist: the row says so, it is requested once
        requested.clear();
        creator.setSample(QStringLiteral("user:gibt_es_nicht"));
        CHECK(fileLine->text() == QStringLiteral("gibt_es_nicht (not found)"));
        CHECK(imageTitle->text() == QStringLiteral("The sample (not found)"));
        CHECK(image->values().empty());
        CHECK_FALSE(loop->isEnabled());
        CHECK_FALSE(detect->isEnabled());  // nothing to measure without a recording
        CHECK_FALSE(creator.measure());
        CHECK(creator.sampleLengthMs() == 0.0);
        slider("creatorFineTune")->setValue(-5);  // dragging a control does not request again
        CHECK(requested == QStringList{QStringLiteral("user:gibt_es_nicht")});

        // --- the choice from S2 a is remembered and can be taken back
        CHECK(sampleCopyChoice() == SampleCopy::Ask);
        setSampleCopyChoice(SampleCopy::Copy);
        CHECK(sampleCopyChoice() == SampleCopy::Copy);
        setSampleCopyChoice(SampleCopy::InPlace);
        CHECK(sampleCopyChoice() == SampleCopy::InPlace);
        setSampleCopyChoice(SampleCopy::Ask);
        CHECK(sampleCopyChoice() == SampleCopy::Ask);

        // --- back to a computed layer: the rows go again
        const int asSinus = waveform->findData(static_cast<int>(Oscillation::Sine));
        waveform->setCurrentIndex(asSinus);
        Q_EMIT waveform->activated(asSinus);
        CHECK(fileLine->isHidden());
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK(imageTitle->text() == QStringLiteral("One cycle"));
        CHECK(image->grip(CurveImage::HandleStart) < 0.0);
        CHECK(image->values().size() > 300);
        CHECK(recordButton->isHidden());
        CHECK_FALSE(creator.openRecording(false));  // Record... only exists for a sample layer

        if (const QString target = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_SAMPLE_IMAGE"); !target.isEmpty())
        {
            // as in the sketch: a sample layer with a sustain loop, a sine below it
            forgetSampleData();  // for the image, a recording that dies away
            InstrumentCreator shown;
            QObject::connect(&shown, &InstrumentCreator::sampleRequested, &shown, [](const QString& soundRef) {
                std::vector<float> data(2 * 115200);  // 2.4 seconds, dies away
                for (std::size_t t = 0; t < 115200; ++t)
                    data[2 * t] = data[2 * t + 1] =
                        static_cast<float>(std::sin(2.0 * 3.14159265358979 * 220.0 * static_cast<double>(t) / 48000.0) *
                                           std::exp(-static_cast<double>(t) / 60000.0) * std::min(1.0, static_cast<double>(t) / 2400.0));
                rememberSampleData(soundRef, 48000, std::move(data));
            });
            Instrument cello;
            cello.title = QStringLiteral("My Cello");
            cello.kind = QStringLiteral("strings");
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
            (void)shown.measure();  // so that the result of Detect is in the image
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing reaches the screen
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
        }
    }

    TEST_CASE("Instrument Creator: the row Signal path — select boxes; Add; Move; Remove and drag")
    {
        // Stage 16c (S118); sketch approved, decision Patrik S1 a. Without a shown window.
        // `LUMIVIZ_CREATOR_PATH_IMAGE=<datei.png>` stores two images: the layer from the sketch with the
        // filter selected, and (with `_8` in the name) the same one with eight effect blocks.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentCreator creator;  // not shown: no window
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
        path->resize(1400, 40);  // wide enough for one row: the boxes stand side by side
        auto* title = creator.findChild<QLabel*>(QStringLiteral("creatorPathTitle"));
        auto* box = creator.findChild<QLabel*>(QStringLiteral("creatorBlockTitle"));
        auto* waveform = creator.findChild<QComboBox*>(QStringLiteral("creatorWaveform"));
        auto* kind = creator.findChild<QComboBox*>(QStringLiteral("creatorFilterType"));
        REQUIRE(title != nullptr);
        REQUIRE(box != nullptr);
        REQUIRE(waveform != nullptr);
        REQUIRE(kind != nullptr);
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorPathHint")) != nullptr);  // says that you can click and drag
        const auto names = [&] {
            QStringList all;
            for (const PathBox& single : path->boxes()) all << single.title;
            return all;
        };
        const auto series = [&]() -> const std::vector<LayerEffectBlock>& { return creator.layer().series; };

        // --- a new instrument: Source, Envelope, Level; Source is selected and shows the oscillator
        Instrument fresh;
        fresh.title = QStringLiteral("Fresh");
        creator.openInstrument(fresh);
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(path->selected() == 0);
        CHECK(title->text() == QString::fromUtf8("Signal path — Layer 1"));
        CHECK(box->text() == QStringLiteral("Source"));
        CHECK(path->boxes()[0].value == QStringLiteral("Sine"));
        CHECK(path->boxes()[1].dashed);  // there is exactly one envelope
        CHECK(path->boxes()[1].value == QStringLiteral("Decay 200 ms"));
        CHECK(path->boxes()[2].value == QStringLiteral("100 %"));
        CHECK(path->addPossible());
        CHECK(path->addText() == QStringLiteral("+ Add"));
        CHECK_FALSE(waveform->isHidden());
        CHECK_FALSE(slider("creatorTranspose")->isHidden());
        CHECK(slider("creatorAttack")->isHidden());
        CHECK(slider("creatorLevel")->isHidden());
        CHECK(button("creatorBlockLeft")->isHidden());  // Source can neither be moved nor removed
        CHECK(button("creatorBlockRemove")->isHidden());
        CHECK_FALSE(path->draggable(0));
        CHECK(path->draggable(1));
        CHECK_FALSE(path->draggable(2));

        // --- a click on Level: only its control
        click(*path, path->boxRect(2).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        CHECK(box->text() == QStringLiteral("Level"));
        CHECK_FALSE(slider("creatorLevel")->isHidden());
        CHECK(waveform->isHidden());
        CHECK(button("creatorBlockRemove")->isHidden());
        slider("creatorLevel")->setValue(80);
        CHECK(path->boxes()[2].value == QStringLiteral("80 %"));

        // --- a click on Envelope: Attack to Release; it cannot be removed
        click(*path, path->boxRect(1).center());
        CHECK(creator.position() == 0);
        CHECK(box->text() == QStringLiteral("Envelope"));
        CHECK_FALSE(slider("creatorAttack")->isHidden());
        CHECK_FALSE(slider("creatorRelease")->isHidden());
        CHECK(slider("creatorLevel")->isHidden());
        CHECK_FALSE(button("creatorBlockRemove")->isHidden());
        CHECK_FALSE(button("creatorBlockRemove")->isEnabled());
        CHECK_FALSE(button("creatorBlockLeft")->isEnabled());  // the only effect block
        CHECK_FALSE(button("creatorBlockRight")->isEnabled());
        CHECK_FALSE(creator.removeEffectBlock());
        slider("creatorDecay")->setValue(21);
        CHECK(path->boxes()[1].value == QStringLiteral("Decay 210 ms"));

        // --- Add: a filter goes behind the selected block and is selected
        REQUIRE(creator.insertFilter());
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Filter"), QStringLiteral("Level")});
        CHECK(creator.position() == 1);
        CHECK(path->selected() == 2);
        CHECK(box->text() == QStringLiteral("Filter"));
        CHECK(actual<LayerEnvelope>(series()[0]));
        CHECK(std::get<LayerFilter>(series()[1]) == LayerFilter{FilterKind::LowPass, 4.0, 0.0, 0.0});  // audible, not open
        CHECK(path->boxes()[2].value == QString::fromUtf8("Low-pass ×4.0"));
        CHECK_FALSE(slider("creatorCutoff")->isHidden());
        CHECK(slider("creatorCutoff")->value() == 40);
        CHECK(slider("creatorAttack")->isHidden());
        slider("creatorCutoff")->setValue(23);
        kind->setCurrentIndex(kind->findText(QStringLiteral("High-pass")));
        Q_EMIT kind->activated(kind->currentIndex());
        CHECK(std::get<LayerFilter>(series()[1]) == LayerFilter{FilterKind::HighPass, 2.3, 0.0, 0.0});
        CHECK(path->boxes()[2].value == QString::fromUtf8("High-pass ×2.3"));

        // --- ← Move: the filter moves in front of the envelope
        CHECK(button("creatorBlockLeft")->isEnabled());
        CHECK_FALSE(button("creatorBlockRight")->isEnabled());
        button("creatorBlockLeft")->click();
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Filter"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(creator.position() == 0);  // it stays selected
        CHECK_FALSE(button("creatorBlockLeft")->isEnabled());
        CHECK(button("creatorBlockRight")->isEnabled());

        // --- Add with Source selected: at the front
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

        // --- dragging: Drive behind the envelope (the kick from §4h); it is selected afterwards
        drag(*path, path->boxRect(1).center(), path->boxRect(3).center());
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Filter"), QStringLiteral("Envelope"), QStringLiteral("Drive"),
                                     QStringLiteral("Level")});
        CHECK(creator.position() == 2);
        CHECK(actual<LayerDrive>(series()[2]));
        // the envelope can be dragged too; a fixed box cannot
        drag(*path, path->boxRect(2).center(), path->boxRect(1).center());
        CHECK(actual<LayerEnvelope>(series()[0]));
        CHECK(creator.position() == 0);
        const std::vector<LayerEffectBlock> previous = series();
        drag(*path, path->boxRect(0).center(), path->boxRect(2).center());
        CHECK(series() == previous);
        CHECK(creator.position() == InstrumentCreator::kPositionSource);  // the click only selected it
        // a click without dragging moves nothing
        click(*path, path->boxRect(3).center());
        CHECK(series() == previous);
        CHECK(creator.position() == 2);

        // --- Remove: the selected effect block goes, its neighbor is selected afterwards
        CHECK(button("creatorBlockRemove")->isEnabled());
        button("creatorBlockRemove")->click();
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Filter"), QStringLiteral("Level")});
        CHECK(creator.position() == 1);

        // --- two filters: each has its own values, the controls set the selected one
        REQUIRE(creator.insertFilter());
        CHECK(creator.position() == 2);
        slider("creatorCutoff")->setValue(80);
        CHECK(std::get<LayerFilter>(series()[2]).partial == doctest::Approx(8.0));
        CHECK(std::get<LayerFilter>(series()[1]).partial == doctest::Approx(2.3));
        CHECK(std::get<LayerFilter>(series()[1]).kind == FilterKind::HighPass);
        click(*path, path->boxRect(2).center());  // the first filter
        CHECK(slider("creatorCutoff")->value() == 23);
        CHECK(kind->currentText() == QStringLiteral("High-pass"));
        click(*path, path->boxRect(3).center());  // the second one
        CHECK(slider("creatorCutoff")->value() == 80);
        CHECK(kind->currentText() == QStringLiteral("Low-pass"));
        // "open": the box is dimmed; the filter stays in the chain
        slider("creatorCutoff")->setValue(0);
        CHECK(path->boxes()[3].value == QStringLiteral("open"));
        CHECK(path->boxes()[3].dimmed);
        CHECK(series().size() == 3);
        slider("creatorCutoff")->setValue(80);

        // --- the title carries the name of the layer; Source names the oscillation and the course of the pitch
        creator.changeLayer([](Layer& s) {
            s.name = QStringLiteral("Body");
            s.pitchStartHt = 22.0;
        });
        CHECK(title->text() == QString::fromUtf8("Signal path — Layer 1 \"Body\""));
        CHECK(path->boxes()[0].value == QString::fromUtf8("Sine ↓ 22 st"));
        // the string has no filter: the box says so
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::String; });
        CHECK(path->boxes()[2].value == QStringLiteral("skipped"));
        CHECK(path->boxes()[2].dimmed);
        CHECK(path->boxes()[0].value == QString::fromUtf8("Plucked string · Classic"));  // names the method (stage 23e)
        creator.changeLayer([](Layer& s) { s.oscillation = Oscillation::Sine; });

        // --- at most eight (K4 a): after that Add is gray and nothing more is added
        while (series().size() < static_cast<std::size_t>(kEffectBlocksMax)) REQUIRE(creator.insertDrive());
        CHECK_FALSE(creator.insertDrive());
        CHECK_FALSE(creator.insertFilter());
        CHECK(series().size() == 8);
        CHECK(path->boxes().size() == 10);
        CHECK_FALSE(path->addPossible());
        CHECK(path->addText() == QStringLiteral("8 of 8"));
        CHECK(std::count_if(series().begin(), series().end(), actual<LayerEnvelope>) == 1);
        // at a narrow width the row wraps
        // a widget that is not shown only learns its size on showing: done by hand here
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
        // what the row shows is what gets saved
        Instrument loaded;
        REQUIRE(fromJson(asJson(creator.instrument()), loaded));
        CHECK(loaded.layers[0].series == series());

        // --- another layer starts at Source
        click(*path, path->boxRect(4).center());
        CHECK(creator.position() == 3);
        REQUIRE(creator.newLayer());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(names() == QStringList{QStringLiteral("Source"), QStringLiteral("Envelope"), QStringLiteral("Level")});
        CHECK(title->text() == QString::fromUtf8("Signal path — Layer 2"));
        creator.select(0);
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        CHECK(path->boxes().size() == 10);

        // --- an old instrument opens as Filter, Drive, Envelope, only with what it has
        const Instrument* bass = findInstrument(QStringLiteral("acid_bass"));
        REQUIRE(bass != nullptr);
        creator.openInstrument(*bass);
        CHECK(names().first() == QStringLiteral("Source"));
        CHECK(names().contains(QStringLiteral("Filter")));
        CHECK(names().last() == QStringLiteral("Level"));
        CHECK_FALSE(creator.changed());  // looking at boxes and selecting them changes nothing
        click(*path, path->boxRect(1).center());
        CHECK_FALSE(creator.changed());

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_PATH_IMAGE"); !target.isEmpty())
        {
            // as in the sketch: a falling sine through high-pass, drive and envelope
            Instrument sketch;
            sketch.title = QStringLiteral("Sketch");
            Layer& s = sketch.layers[0];
            s.name = QStringLiteral("Body");
            s.pitchStartHt = 22.0;
            s.decayMs = 210.0;
            s.series = {LayerFilter{FilterKind::HighPass, 2.3, 0.0, 0.15}, LayerDrive{0.4}, LayerEnvelope{}};
            InstrumentCreator shown;
            shown.openInstrument(sketch);
            shown.selectPosition(0);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing reaches the screen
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
        // FU3 a (Patrik S175), sketch §6a (CK1 a): the bundled grand piano in the creator. Without a shown window.
        // `LUMIVIZ_CREATOR_CORE_IMAGE=<datei.png>` stores two images: Core selected and (with `_body`) Body.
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

        InstrumentCreator creator;  // not shown: no window
        creator.openInstrument(grandPiano);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;

        // --- the row: Core instead of Source, Body, Level; no Envelope, + Add gray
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
        CHECK_FALSE(marker->isHidden());  // the pedals are open, the curves come from sources: unmeasured (Z2 a)

        // --- Core: the header, the groups of the table, one row per value with its evidence level
        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        auto* control = creator.findChild<QScrollArea*>(QStringLiteral("creatorLayerScroll"));
        REQUIRE(control != nullptr);
        CHECK_FALSE(view->isHidden());
        CHECK(control->isHidden());
        CHECK(view->header() == QStringLiteral("Core · Hammer string"));
        CHECK_FALSE(view->unmeasuredMarker());  // it appears once, next to Type (§6a 2)
        auto* blockTitle = creator.findChild<QLabel*>(QStringLiteral("creatorBlockTitle"));
        REQUIRE(blockTitle != nullptr);
        CHECK(blockTitle->isHidden());  // the view carries its own header
        auto* stiffness = view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerStiffness"));
        REQUIRE(stiffness != nullptr);
        CAPTURE(stiffness->text().toStdString());
        CHECK(stiffness->text().contains(QStringLiteral("7961")));  // rounded, not 7960.62 (HS-3 a, S187; 9600 before)
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        CHECK(view->groups() == groups);
        CHECK(view->rows().size() == static_cast<qsizetype>(table.values.size()));
        CHECK(view->rows().contains(QStringLiteral("Pedals / Undamped from: F6 (89) [Source]")));
        // a curve as a small shape: the value per key as the core reads it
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
        CHECK_FALSE(evidence->toolTip().isEmpty());  // the origin
        // collapsing: the rows are still counted, their widgets are gone
        view->setGroupClosed(QStringLiteral("Hammer"), true);
        CHECK(view->groupClosed(QStringLiteral("Hammer")));
        CHECK(view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerMass")) == nullptr);
        CHECK(view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_decay")) != nullptr);
        view->setGroupClosed(QStringLiteral("Hammer"), false);
        CHECK(view->findChild<QLabel*>(QStringLiteral("creatorCoreValue_hammerMass")) != nullptr);

        // --- Body: a click on the box; Level shows the controls like every layer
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
        CHECK_FALSE(creator.changed());  // looking changes nothing

        // --- Save as: the copy carries core, values and body bit for bit, and sounds the same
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

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty())
        {
            InstrumentCreator shown;
            shown.openInstrument(grandPiano);
            shown.resize(1500, 900);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing reaches the screen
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
        // KS1 a (the key range of the instrument), CK1 a (Body only where the body lies outside the core; the tone bar
        // computes its partner itself, IK2-10 a). `LUMIVIZ_CREATOR_CORE_IMAGE=<datei.png>` also stores an image with `_bar`.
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

        InstrumentCreator creator;  // not shown: no window
        creator.openInstrument(vib);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // Z2 a: unmeasured
        // Level is the second box; there is no Body
        click(*path, path->boxRect(1).center());
        CHECK(creator.position() == InstrumentCreator::kPositionLevel);
        creator.selectPosition(InstrumentCreator::kPositionBody);  // does not exist: back to Source
        CHECK(creator.position() == InstrumentCreator::kPositionSource);
        click(*path, path->boxRect(1).center());
        click(*path, path->boxRect(0).center());
        CHECK(creator.position() == InstrumentCreator::kPositionSource);

        // the table: groups, choice, check box, integer with key, curves over the key range of the instrument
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

        // Save as: bit for bit, sounds the same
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

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty())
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
        // KL4 a: the key range in the table (group Keys), the curves of the view over the key range of the instrument;
        // KL4-1 a: saved bit for bit. `LUMIVIZ_CREATOR_CORE_IMAGE=<datei.png>` also stores an image with `_upright`.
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
            const std::string testCase = name.toStdString();
            CAPTURE(testCase);
            const Instrument* found = findInstrument(name);
            REQUIRE_MESSAGE(found != nullptr, "not found — start from the project root");
            const Instrument inst = *found;
            REQUIRE(isCoreLayer(inst.layers[0]));
            CHECK(inst.layers[0].coreName == QStringLiteral("hammerString"));

            InstrumentCreator creator;  // not shown: no window
            creator.openInstrument(inst);
            SignalPath* path = creator.signalPath();
            REQUIRE(path != nullptr);
            path->resize(1400, 40);
            QStringList names;
            for (const PathBox& single : path->boxes()) names << single.title;
            CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Body"), QStringLiteral("Level")});
            auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
            REQUIRE(marker != nullptr);
            CHECK_FALSE(marker->isHidden());  // Z2 a: unmeasured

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

            if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty() && name == QStringLiteral("upright_piano"))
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
        // The ranks (musette, two entries) and the bass side (8′ + 4′, ZV6 a) appear as lists in the table, the
        // tuned values (tuner, ZV8 a, ZV10 a, ZV13 a) as curves over the key range F1–A6.
        // `LUMIVIZ_CREATOR_CORE_IMAGE=<datei.png>` also stores an image with `_accordion` (the groups Ranks and Tunable
        // expanded).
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

        InstrumentCreator creator;  // not shown: no window
        creator.openInstrument(akk);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});  // the reed computes chamber and casing
                                                                                       // itself (CK1 a)
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // Z2 a: unmeasured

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
        // Musette: two 8′ ranks detuned against each other (Hergert); the bass side 8′ + 4′ (ZV6 a)
        CHECK(rowOf("ranks") == QStringLiteral("Ranks / Ranks: 2 entries [Source]"));
        CHECK(rowOf("bassRanks") == QStringLiteral("Bass ranks / Bass ranks: 2 entries [Computed]"));
        CHECK(rowOf("noteMin").contains(QStringLiteral("F1 (29)")));
        CHECK(rowOf("noteMax").contains(QStringLiteral("A6 (93)")));
        CHECK(rowOf("bassBelow").contains(QStringLiteral("F3 (53)")));
        // the tuned values (group Tunable): one value for each key of the range, none missing. Below the dynamics of a key
        // the strength of a step is 0 (ZV10 a); on the accordion at −18 and −20 dB on every key, at −16 dB on 55 of 65
        // (werte/zunge_ic.txt); only the step −2 dB, the tail and the limit of the bend must not be all 0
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
        CHECK(tuned == 22);  // f₀, seven steps of the bend and the limit in opening and cents (ZV8 a), ten steps (ZV10 a),
                             // dynamics (BD3 a, S272), tail (ZV13 a)
        CHECK_FALSE(creator.changed());

        // Save as: bit for bit, sounds the same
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
        for (const int note : {41, 69})  // bass side and treble
            CHECK(renderTone(loaded, note, 300.0, 48000).data == renderTone(akk, note, 300.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty())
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
        // AL1 a (S273): the creator case of family 7 on the trombone (the alphorn follows after LR11-1 a). The playable
        // keys (34 and 41–74, LR17 a) and the three mutes appear as lists in the table, the header names the number of
        // playable keys (NT1 a), the keyboard is silent in the gap. `LUMIVIZ_CREATOR_CORE_IMAGE=<datei.png>` stores an
        // image with `_trombone`.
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

        InstrumentCreator creator;  // not shown: no window
        creator.openInstrument(pos);
        SignalPath* path = creator.signalPath();
        REQUIRE(path != nullptr);
        path->resize(1400, 40);
        QStringList names;
        for (const PathBox& single : path->boxes()) names << single.title;
        CHECK(names == QStringList{QStringLiteral("Core"), QStringLiteral("Level")});  // the core computes bore and radiation (CK1 a)

        CoreView* view = creator.coreView();
        REQUIRE(view != nullptr);
        CHECK(view->subtitle() == QStringLiteral("Core lipReed · keys A#1 (34) to D5 (74) · 35 playable keys"));
        const lumi::core_models::ParameterTable& table = lumi::core_models::cores().type("lipReed")->table;
        QStringList groups;
        for (const std::string& g : table.groups) groups << QString::fromStdString(g);
        // 34m-10h-4 (XB2 a): the group for adjusting is at the top, the others are collapsed at first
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
        // the tuned values (group Tunable): one value for each key of the range, none missing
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
        // lip pp / mf / ff, slide, threshold, end, opening pp / mf / ff, tail, ten steps, dynamics, share of the lip
        // (ST1-2 a)
        CHECK(tuned == 22);
        CHECK_FALSE(creator.changed());

        // Save as: bit for bit, sounds the same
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

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty())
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
        // The string set (eight courses, seven double: 15 strings) appears as the list `stringSet` in the table, the tuned
        // table of the round-trip filter (UT1 a) as the list `loopFilterTable` with one entry per course and string
        // (the strings of a unison share it: 11). The Tuning row shows the set of the core (8f-3, approved sketch;
        // checked in test_LoopPluckCore). `LUMIVIZ_CREATOR_CORE_IMAGE=<file.png>` also stores an image with `_lute`.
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
        CHECK(lute.strings.openNote == std::vector<int>{38, 41, 43, 48, 53, 57, 62, 67});  // the set of the core (34k-8e)

        InstrumentCreator creator;  // not shown: no window
        creator.openInstrument(lute);
        auto* marker = creator.findChild<QLabel*>(QStringLiteral("creatorUnmeasured"));
        REQUIRE(marker != nullptr);
        CHECK_FALSE(marker->isHidden());  // unmeasured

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

        // Save as: bit for bit, sounds the same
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

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty())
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

        InstrumentEditor editor;  // not shown: no window
        Loop loop = probe();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);
        });
        int saved = 0;
        QObject::connect(&editor, &InstrumentEditor::instrumentSaved, &editor, [&] { ++saved; });
        QStringList tones;
        // the creator has auditioned with notes since stage 24d (Play as)
        QObject::connect(&editor, &InstrumentEditor::instrumentPreviewRequested, &editor,
                         [&](const QString& soundRef, const Pattern& notes, int) {
                             tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
                         });

        CHECK_FALSE(editor.openCreator(false));  // no base yet
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.creator() == nullptr);
        REQUIRE(editor.openCreator(false));
        InstrumentCreator* creator = editor.creator();
        REQUIRE(creator != nullptr);
        CHECK(creator->instrument() == *findInstrument(QStringLiteral("piano")));

        // the creator saves an own file: the base names it now
        creator->change([](Instrument& i) { i.title = QStringLiteral("My piano"); });
        const QString filePath = folder.filePath(QStringLiteral("my_piano.lvinst"));
        REQUIRE(creator->saveAs(filePath));
        CHECK(reported == QStringList{QStringLiteral("Change instrument")});
        CHECK(loop.pattern[0].instrument == filePath);
        CHECK(saved == 1);
        // the row names the instrument as text (no dropdown list any more since 14c)
        auto* selection = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(selection != nullptr);
        CHECK(selection->text() == QStringLiteral("My piano (my_piano.lvinst)"));
        CHECK(QDir::fromNativeSeparators(selection->toolTip()) == filePath);

        // Save to the same file once more: nothing changes in the loop, it is reported all the same
        creator->changeLayer([](Layer& s) { s.hold = 0.3; });
        REQUIRE(creator->save());
        CHECK(reported.size() == 1);
        CHECK(saved == 2);

        // the creator's sound goes on
        REQUIRE(creator->audition(64));
        CHECK(tones == QStringList{QStringLiteral("64 ") + InstrumentCreator::previewFile()});

        // Edit instrument once more: now with the own file
        REQUIRE(editor.openCreator(false));
        CHECK(creator->file() == filePath);
        CHECK(creator->layer().hold == doctest::Approx(0.3));

        // an instrument that does not exist cannot be edited
        editor.setInstrument(QStringLiteral("tuba"));
        CHECK_FALSE(editor.openCreator(false));
        QFile::remove(InstrumentCreator::previewFile());

        // `LUMIVIZ_INSTRUMENT_CREATOR_IMAGE=<datei.png>` stores an image of the creator
        if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_CREATOR_IMAGE"); !image.isEmpty())
        {
            // three layers, the third muted: this shows list, check box and both curves
            InstrumentCreator shown;
            shown.openInstrument(*findInstrument(QStringLiteral("house_piano")));
            shown.changeLayer([](Layer& s) { s.name = QStringLiteral("Body"); });
            (void)shown.layersFrom(*findInstrument(QStringLiteral("synth_strings")));
            shown.changeLayer([](Layer& s) {
                s.name = QStringLiteral("Shimmer");
                s.loudness = 0.35;
                s.offsetSemitones = 12;
                s.onsetMs = 60.0;
            });
            (void)shown.layersFrom(*findInstrument(QStringLiteral("guitar")));
            shown.changeLayer([](Layer& s) { s.on = false; });
            shown.select(1);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing reaches the screen
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(image));
            // a second image (with `_level` in the name): the Level box with the Pan control (stage 18)
            shown.changeLayer([](Layer& s) { s.pan = -0.2; });
            shown.selectPosition(InstrumentCreator::kPositionLevel);
            QCoreApplication::processEvents();
            const QFileInfo place(image);
            CHECK(shown.grab().save(place.dir().filePath(place.completeBaseName() + QStringLiteral("_level.") + place.suffix())));
        }
    }

    TEST_CASE("Instrument Creator 34h-6: the snare of the core membrane — Core and Level; unmeasured; the membranes as a list; Save as")
    {
        // like the case with the vibraphone (34g): a core without curves (one tone for the whole instrument, §6a 5),
        // the body in the core (no Body, IK2-10 a), the membranes as a list ("2 entries", edited with 31g).
        // `LUMIVIZ_CREATOR_CORE_IMAGE` also stores an image with `_membrane`.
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
        CHECK(view->findChildren<CoreCurveImage*>().isEmpty());  // no curves
        CHECK_FALSE(creator.changed());

        REQUIRE(creator.saveAsOwn(QStringLiteral("Meine Snare")));
        Instrument loaded;
        REQUIRE(loadInstrument(creator.file(), loaded));
        CHECK(loaded.layers == snare.layers);
        CHECK(renderTone(loaded, 38, 250.0, 48000).data == renderTone(snare, 38, 250.0, 48000).data);

        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_CORE_IMAGE"); !target.isEmpty())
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
        // Stage 19e (S121), sketch Shape_Konzept §6. `LUMIVIZ_INSTRUMENT_SHAPE_IMAGE=<datei.png>` stores an image.
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir folder;
        REQUIRE(folder.isValid());

        InstrumentCreator creator;  // not shown: no window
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
        const int asShape = waveform->findData(static_cast<int>(Oscillation::Shape));
        REQUIRE(asShape >= 0);
        CHECK(waveform->itemText(asShape) == QStringLiteral("Shape"));

        // --- a sine: nothing to be seen of the shape
        for (const char* id : {"creatorShapeName", "creatorShapeBrowse", "creatorShapeContour", "creatorShapeHarmonics",
                                    "creatorShapeHarmonicsEnvelope", "creatorShapeAngle", "creatorShapeStart",
                                    "creatorShapeStereoXY", "creatorShapeReverse", "creatorShapePicture", "creatorShapeLegend"})
        {
            CAPTURE(id);
            CHECK(part(id)->isHidden());
        }

        // --- Waveform Shape: a shape for the first time; a bundled one, so that something sounds right away
        waveform->setCurrentIndex(asShape);
        emit waveform->activated(asShape);
        CHECK(creator.layer().oscillation == Oscillation::Shape);
        CHECK(creator.layer().shape == QStringLiteral("heart"));
        for (const char* id : {"creatorShapeName", "creatorShapeBrowse", "creatorShapeContour", "creatorShapeHarmonics",
                                    "creatorShapeHarmonicsEnvelope", "creatorShapeAngle", "creatorShapeStart",
                                    "creatorShapeStereoXY", "creatorShapeReverse", "creatorShapePicture", "creatorShapeLegend"})
        {
            CAPTURE(id);
            CHECK_FALSE(part(id)->isHidden());
        }
        // Voices, Detune, Pitch sweep and Vibrato apply as for sine and sawtooth; the overtones and the recording do not
        CHECK_FALSE(slider("creatorVoices")->isHidden());
        CHECK_FALSE(slider("creatorPitchSweep")->isHidden());
        CHECK_FALSE(slider("creatorVibratoRate")->isHidden());
        CHECK(slider("creatorHarmonic2")->isHidden());
        CHECK(part("creatorSampleFile")->isHidden());
        auto* name = creator.findChild<QLabel*>(QStringLiteral("creatorShapeName"));
        CHECK(name->text() == QStringLiteral("Heart"));
        // the Source box names the shape
        CHECK(creator.signalPath()->boxes()[0].value == QString::fromUtf8("Shape · Heart"));
        auto* contour = creator.findChild<QComboBox*>(QStringLiteral("creatorShapeContour"));
        REQUIRE(contour->count() == 2);
        CHECK(contour->itemText(0) == QStringLiteral("All, one path"));
        CHECK(contour->itemText(1).startsWith(QStringLiteral("1 ")));
        CHECK(contour->currentData().toInt() == 0);

        // --- the controls write into the layer
        slider("creatorShapeHarmonics")->setValue(160);  // 40 steps per doubling: 2 to the power of 4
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

        // --- the image: the drawing dashed, the shape with the harmonics set, the arrow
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
        CHECK(with1 > 0.2);     // an ellipse lies far off the heart
        CHECK(with24 < with1);
        CHECK(with512 < 1.0e-9);  // with all partials it is the drawing
        auto* legend = creator.findChild<QLabel*>(QStringLiteral("creatorShapeLegend"));
        CHECK(legend->text().contains(QStringLiteral("512 harmonics")));
        slider("creatorShapeHarmonics")->setValue(184);

        // --- another shape: its contours are in the Contour row, the selection falls back to the whole path
        creator.setShape(QStringLiteral("heart_and_star"));
        CHECK(creator.layer().shape == QStringLiteral("heart_and_star"));
        CHECK(name->text() == QStringLiteral("Heart and star"));
        REQUIRE(contour->count() == 3);
        CHECK(contour->itemText(1) == QStringLiteral("1 Heart"));
        CHECK(contour->itemText(2) == QStringLiteral("2 Star"));
        contour->setCurrentIndex(2);
        emit contour->activated(2);
        CHECK(creator.layer().shapeContour == 2);
        creator.setShape(QStringLiteral("star"));
        CHECK(creator.layer().shapeContour == 0);
        // a shape that does not exist: it says so, the image is empty, nothing crashes
        creator.setShape(QStringLiteral("gibt_es_nicht"));
        CHECK(name->text() == QStringLiteral("gibt_es_nicht (not found)"));
        CHECK(image->outline().isEmpty());
        creator.setShape(QStringLiteral("heart"));
        CHECK(image->outline().size() > 100);

        // --- audition, save, reopen
        QStringList tones;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator, [&](const QString& soundRef, const Pattern& notes, int) {
            tones << QStringLiteral("%1 %2").arg(notes.notes.front().height).arg(soundRef);
        });
        REQUIRE(creator.audition(60));
        CHECK(tones.size() == 1);
        Instrument preview;
        REQUIRE(loadInstrument(InstrumentCreator::previewFile(), preview));
        CHECK(preview.layers[0].oscillation == Oscillation::Shape);
        const Sound tone = renderTone(preview, 60, 200.0, 44100);
        CHECK(std::any_of(tone.data.begin(), tone.data.end(), [](float w) { return std::abs(w) > 0.05f; }));
        QFile::remove(InstrumentCreator::previewFile());
        const QString filePath = folder.filePath(QStringLiteral("shape_test.lvinst"));
        REQUIRE(creator.saveAs(filePath));
        Instrument loaded;
        REQUIRE(loadInstrument(filePath, loaded));
        CHECK(loaded.layers[0].shape == QStringLiteral("heart"));
        CHECK(loaded.layers[0].angleDegrees == doctest::Approx(90.0));
        CHECK(loaded.layers[0].stereoXY);
        InstrumentCreator second;
        second.openInstrument(loaded);
        CHECK(second.findChild<QComboBox*>(QStringLiteral("creatorWaveform"))->currentData().toInt() ==
              static_cast<int>(Oscillation::Shape));
        CHECK(second.findChild<QLabel*>(QStringLiteral("creatorShapeName"))->text() == QStringLiteral("Heart"));

        if (const QString target = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_SHAPE_IMAGE"); !target.isEmpty())
        {
            InstrumentCreator shown;
            Instrument shownInstrument;
            shownInstrument.title = QStringLiteral("Heart lead");
            shownInstrument.layers[0].oscillation = Oscillation::Shape;
            shownInstrument.layers[0].shape = QStringLiteral("heart");
            shownInstrument.layers[0].harmonics = 12.0;
            shownInstrument.layers[0].harmonicsEnvelope = 20.0;
            shownInstrument.layers[0].angleDegrees = 35.0;
            shown.openInstrument(shownInstrument);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing reaches the screen
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
        }
    }

    TEST_CASE("Instrument editor: mark several notes — copy and insert — drag and shift and rotate")
    {
        // Stage 13c (S113), sketch §4i; decision V3 a and the wrap-around rotation.
        // The notes: C4 at 0 (2 long), E4 at 2 (1), G4 at 4 (4), C5 at 60 (4, up to the end of the 64 steps)
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};

        InstrumentEditor editor;  // not shown: no window
        Loop loop = probe();
        loop.pattern[0].notes = {{0, 2, 60, 1.0}, {2, 1, 64, 0.5}, {4, 4, 67, 0.8}, {60, 4, 72, 1.0}};
        loop.sanitize();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);  // like the panel: the version counts
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        NoteGrid& grid = *editor.grid();
        grid.resize(kWidth, kHeight);
        grid.showPitch(66);  // C4 to C5 lie in the visible section
        auto* row = editor.findChild<QLabel*>(QStringLiteral("instrumentSelection"));
        REQUIRE(row != nullptr);
        // the check box "Right-click deletes" is in the editor; the app remembers its state,
        // here what the case itself sets counts (the check box itself is checked in the drum editor)
        CHECK(editor.findChild<QCheckBox*>(QStringLiteral("instrumentRightClickDeletes")) != nullptr);
        grid.setRightClickDeletes(false);

        const auto note = [&loop](int step, int height) -> const Note* {
            const int slot = findNote(loop.pattern[0], {step, height});
            return slot < 0 ? nullptr : &loop.pattern[0].notes[static_cast<std::size_t>(slot)];
        };
        const auto pointAt = [&grid](int step, int height) {
            return QPoint(grid.xFromStep(step) + 4, grid.yOfPitch(height) + 7);
        };
        const auto mouseWith = [&grid](QEvent::Type kind, QPoint where, Qt::MouseButtons keys, Qt::KeyboardModifiers add) {
            QMouseEvent event(kind, QPointF(where), QPointF(grid.mapToGlobal(where)),
                                 kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton, keys, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto pianoKey = [&grid](int key, Qt::KeyboardModifiers add = Qt::NoModifier) {
            QKeyEvent event(QEvent::KeyPress, key, add);
            QCoreApplication::sendEvent(&grid, &event);
        };
        const auto ctrlClick = [&](QPoint where) {
            mouseWith(QEvent::MouseButtonPress, where, Qt::LeftButton, Qt::ControlModifier);
            mouseWith(QEvent::MouseButtonRelease, where, Qt::NoButton, Qt::ControlModifier);
        };

        CHECK(row->text().startsWith(QStringLiteral("Shift+drag selects notes")));
        CHECK(grid.insertMarker() == 0);

        SUBCASE("Shift+drag draws a frame; Ctrl+click adds a note or takes it out")
        {
            // from top left (in the row of G4) to bottom right (C4, step 7)
            mouseWith(QEvent::MouseButtonPress, QPoint(grid.xFromStep(0) + 2, grid.yOfPitch(67) + 2), Qt::LeftButton,
                    Qt::ShiftModifier);
            mouseWith(QEvent::MouseMove, QPoint(grid.xFromStep(7) + 8, grid.yOfPitch(60) + 10), Qt::LeftButton,
                    Qt::ShiftModifier);
            CHECK(grid.marked().size() == 3u);  // already visible while dragging
            mouseWith(QEvent::MouseButtonRelease, QPoint(grid.xFromStep(7) + 8, grid.yOfPitch(60) + 10), Qt::NoButton,
                    Qt::ShiftModifier);
            CHECK(grid.marked().size() == 3u);
            CHECK(reported.isEmpty());  // marking sets no note and changes nothing
            CHECK(loop.pattern[0].notes.size() == 4u);
            CHECK(row->text().startsWith(QStringLiteral("3 notes selected")));

            ctrlClick(pointAt(60, 72));
            CHECK(grid.marked().size() == 4u);
            ctrlClick(pointAt(2, 64));
            CHECK(grid.marked().size() == 3u);
            CHECK_FALSE(grid.isMarked(*note(2, 64)));
            ctrlClick(QPoint(grid.xFromStep(20) + 4, grid.yOfPitch(62) + 7));  // into empty space: nothing
            CHECK(loop.pattern[0].notes.size() == 4u);

            // a click on one of several marked ones: on press all stay, on release only this one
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
            shiftClick(grid, QPoint(grid.xFromStep(16) + 1, 5));  // Shift+click into the bar row (B4 b)
            CHECK(grid.insertMarker() == 16);
            pianoKey(Qt::Key_V, Qt::ControlModifier);
            CHECK(reported.last() == QStringLiteral("Paste notes"));
            REQUIRE(note(16, 60) != nullptr);
            CHECK(note(16, 60)->length == 2);  // the same pitch, the same length
            REQUIRE(note(18, 64) != nullptr);
            CHECK(note(18, 64)->loudness == doctest::Approx(0.5));  // the volume goes along
            CHECK(loop.pattern[0].notes.size() == 6u);
            CHECK(grid.insertMarker() == 19);  // the copy was three steps long
            CHECK(grid.marked() == std::vector<NotePlace>{{16, 60}, {18, 64}});

            // at the end: what would start behind the pattern is left out, and the editor says so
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
            CHECK(note(4, 67) != nullptr);  // the unmarked G4 stays
            CHECK(grid.marked() == std::vector<NotePlace>{{4, 62}, {6, 66}});

            // back and beyond the start: the group stays where there was room last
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
            CHECK(note(2, 64)->length == 2);  // now lies on the E4 and replaces it
            pianoKey(Qt::Key_Right);
            REQUIRE(note(2, 64) != nullptr);
            CHECK(note(2, 64)->length == 1);  // the covered E4 is back
            CHECK(note(3, 64) != nullptr);
            pianoKey(Qt::Key_Up, Qt::ShiftModifier);
            CHECK(note(3, 76) != nullptr);  // one octave
            CHECK(loop.pattern[0].notes.size() == 4u);

            // at the edge (V3 a): C5 already reaches the end
            grid.mark({{60, 72}});
            const auto previous = reported.size();
            pianoKey(Qt::Key_Right);
            CHECK(reported.size() == previous);
            CHECK(note(60, 72) != nullptr);
            // Alt+arrow wraps around: the note is shortened at the end, and gets its length back when rotated back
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
            // without the check box "Right-click deletes" the right click only marks the note
            // (the menu has "Delete"); with it, it deletes the note at once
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
            // it does not delete on one of several marked ones (the menu opens there)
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
            if (const QString file = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_MARKS_IMAGE"); !file.isEmpty())
                CHECK(image.save(file));
        }
    }

    TEST_CASE("Instrument editor: Load instrument — the file joins your own or stays in its place")
    {
        // Decision E3 a (Patrik S117). The confirmation itself (a QMessageBox) is not shown:
        // what happens after its answer is checked. The user folder is a throwaway folder.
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

        // two foreign files with the same name in two places, with different content
        REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("a")));
        REQUIRE(QDir(tmp.path()).mkpath(QStringLiteral("b")));
        const QString foreign = QDir(tmp.path()).filePath(QStringLiteral("a/Fremd Klang.lvinst"));
        const QString different = QDir(tmp.path()).filePath(QStringLiteral("b/Fremd Klang.lvinst"));
        Instrument one = *findInstrument(QStringLiteral("synth_strings"));
        one.title = QStringLiteral("Fremder Klang");
        REQUIRE(saveInstrument(one, foreign));
        Instrument two = *findInstrument(QStringLiteral("organ"));
        two.title = QStringLiteral("Anderer Klang");
        REQUIRE(saveInstrument(two, different));

        InstrumentEditor editor;  // not shown: no window
        Loop loop = probe();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);
        });
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        auto* selection = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(selection != nullptr);

        // --- copying: the folder is created, the file is named after its file, the pattern names user:<name>
        CHECK_FALSE(QFileInfo::exists(ownInstrumentFolder()));
        REQUIRE(editor.takeInstrumentFile(foreign, true));
        CHECK(loop.pattern[0].instrument == QStringLiteral("user:fremd_klang"));
        CHECK(reported == QStringList{QStringLiteral("Change instrument")});
        CHECK(QFileInfo::exists(ownFile(QStringLiteral("fremd_klang"))));
        CHECK(QFileInfo::exists(foreign));  // the original stays
        CHECK(selection->text().startsWith(QStringLiteral("Fremder Klang")));
        Instrument fetched;
        REQUIRE(fetchInstrument(QStringLiteral("user:fremd_klang"), fetched));
        CHECK(fetched.layers == one.layers);

        // --- the same file once more: no second copy, nothing changes
        REQUIRE(editor.takeInstrumentFile(foreign, true));
        CHECK(reported.size() == 1);
        CHECK_FALSE(QFileInfo::exists(ownFile(QStringLiteral("fremd_klang_2"))));
        // ... also when chosen from the folder of the own ones itself
        CHECK(addToOwnInstruments(ownFile(QStringLiteral("fremd_klang"))) == QStringLiteral("user:fremd_klang"));

        // --- another file with the same name: it gets a number, the first one stays
        REQUIRE(editor.takeInstrumentFile(different, true));
        CHECK(loop.pattern[0].instrument == QStringLiteral("user:fremd_klang_2"));
        REQUIRE(fetchInstrument(QStringLiteral("user:fremd_klang"), fetched));
        CHECK(fetched.title == QStringLiteral("Fremder Klang"));
        REQUIRE(fetchInstrument(QStringLiteral("user:fremd_klang_2"), fetched));
        CHECK(fetched.title == QStringLiteral("Anderer Klang"));
        CHECK(ownInstruments().size() == 2);

        // --- leave in place: the pattern holds the path, nothing is copied
        REQUIRE(editor.takeInstrumentFile(foreign, false));
        CHECK(loop.pattern[0].instrument == foreign);
        CHECK(ownInstruments().size() == 2);

        // --- what is not an instrument is not copied, and the pattern stays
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

        InstrumentEditor editor;  // not shown: no window
        Loop loop = probe();
        QStringList reported;
        QObject::connect(&editor, &InstrumentEditor::edited, &editor, [&](const Loop& fresh, const QString& what) {
            reported << what;
            loop = fresh;
            editor.setLoop(loop);  // like the panel: the version counts
        });

        CHECK_FALSE(editor.showState(loop, QStringLiteral("gibt es nicht")));
        CHECK_FALSE(editor.showState(loop, QStringLiteral("D")));  // a drum kit: not here
        REQUIRE(editor.showState(loop, QStringLiteral("Mel")));
        CHECK(editor.windowTitle() == QStringLiteral("Instrument pattern: Mel"));
        CHECK(editor.findChild<QLabel*>(QStringLiteral("instrumentUsers"))->text() == QStringLiteral("· used by 2 clips"));
        // the instrument is shown as text in the row, next to it Browse... (since 14c)
        auto* selection = editor.findChild<QLabel*>(QStringLiteral("instrumentSound"));
        REQUIRE(selection != nullptr);
        CHECK(selection->text() == QStringLiteral("Piano"));
        // before it the file icon of the instruments (S120)
        auto* soundIcon = editor.findChild<QLabel*>(QStringLiteral("instrumentSoundIcon"));
        REQUIRE(soundIcon != nullptr);
        CHECK_FALSE(soundIcon->pixmap().isNull());
        CHECK(editor.findChild<QComboBox*>(QStringLiteral("instrumentSound")) == nullptr);
        REQUIRE(editor.findChild<QPushButton*>(QStringLiteral("instrumentBrowse")) != nullptr);

        // --- instrument, volume, panorama, mute, bars
        editor.setInstrument(QStringLiteral("synth_strings"));
        CHECK(reported.last() == QStringLiteral("Change instrument"));
        CHECK(loop.pattern[0].instrument == QStringLiteral("synth_strings"));
        CHECK(selection->text() == QStringLiteral("Synth Strings"));
        // what cannot be found stays and says so
        CHECK(InstrumentEditor::instrumentDisplay(QStringLiteral("tuba")) == QStringLiteral("tuba (not found)"));
        CHECK(InstrumentEditor::instrumentDisplay(QStringLiteral("user:gibt_es_nicht")) ==
              QStringLiteral("user:gibt_es_nicht (not found)"));
        editor.setInstrument(QStringLiteral("synth_strings"));  // the same once more: nothing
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
        // both clips of the base have grown along: the second starts where the first one now ends
        CHECK(loop.channels[0].clips[1].startBar == 8);
        CHECK(loop.passBars() == 16);

        // --- a note in the grid: the new version carries it, sorted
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
        CHECK(grid->selection() == 0);  // the one set last stays selected, even after sorting

        // --- Play pattern and a key of the keyboard go to the panel
        QStringList requested;
        QObject::connect(&editor, &InstrumentEditor::playRequested, &editor,
                         [&](bool on) { requested << (on ? QStringLiteral("an") : QStringLiteral("aus")); });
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
        // the hint why the keys stay silent
        auto* hint = editor.findChild<QLabel*>(QStringLiteral("instrumentHint"));
        REQUIRE(hint != nullptr);
        CHECK(hint->text().isEmpty());
        editor.setHint(QStringLiteral("Keys are silent while the loop plays"));
        CHECK(hint->text() == QStringLiteral("Keys are silent while the loop plays"));
        editor.setHint(QString());
        // the peak: a dash without playback
        auto* peak = editor.findChild<QLabel*>(QStringLiteral("instrumentPeak"));
        editor.setPeak(0.42);
        CHECK(peak->text() == QStringLiteral("0.42"));
        editor.setPeak(-1.0);
        CHECK(peak->text() == QStringLiteral("–"));

        // --- an instrument this program does not know stays in the row
        Loop foreign = loop;
        patternIn(foreign, QStringLiteral("Mel"))->instrument = QStringLiteral("tuba");
        editor.setLoop(foreign);
        CHECK(selection->text() == QStringLiteral("tuba (not found)"));
        editor.setLoop(loop);
        CHECK(selection->text() == InstrumentEditor::instrumentDisplay(loop.pattern[0].instrument));
        CHECK_FALSE(selection->text().contains(QStringLiteral("not found")));

        // --- the base is renamed: the editor follows; it no longer exists: the editor is empty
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

        // `LUMIVIZ_INSTRUMENT_EDITOR_IMAGE=<datei.png>` stores an image of the editor with the example
        if (const QString image = qEnvironmentVariable("LUMIVIZ_INSTRUMENT_EDITOR_IMAGE"); !image.isEmpty())
        {
            QDir root = QFileInfo(QString::fromLocal8Bit(__FILE__)).absoluteDir();
            for (int i = 0; i < 6; ++i) root.cdUp();
            Loop example;
            REQUIRE(loadLoop(root.filePath(QStringLiteral("asset/loop/instrument_demo.lvloop")), example));
            InstrumentEditor shown;
            REQUIRE(shown.showState(example, QStringLiteral("Melody")));
            shown.resize(1100, 560);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing reaches the screen
            QCoreApplication::processEvents();
            shown.setPlaying(true, 21.5);
            shown.setPeak(0.62);
            CHECK(shown.grab().save(image));
        }
    }
}
