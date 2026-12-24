/**
 * @file test_LoopWaveEditor.cpp
 * @brief Loop, stage 15d: the Wave editor (docs/audio/Loop_Konzept.md §4p; sketch SK15-1 a,
 *        Patrik S168)
 *
 * Through the window, as in the program: the rows (file with length, rate, channels; tempo with
 * the hint about Follow tempo; the grid without swing offset), the fields and buttons (one
 * undo step each), the gestures on the canvas (excerpt at the edges, placement in steps
 * and with Shift in fractions, points of the lane Expression, *Clear lane*, the ruler), FX and
 * what is still gray in 15d (Follow tempo). Since 15i the lane Autotune: measuring in the background,
 * *Detect notes* with *Use Voice*, Key and Scale, Strength for default and note, dragging,
 * splitting, joining, drawing and deleting target notes, *Selected section only*;
 * `LUMIVIZ_WAVE_AUTOTUNE_IMAGE=<datei.png>` stores an image with two target notes.
 *
 * Without sound and without a shown window (`WA_DontShowOnScreen`). The decoder delivers two
 * seconds of steady tone; the file is a small real WAV (for rate and channels).
 * `LUMIVIZ_WAVE_EDITOR_IMAGE=<datei.png>` stores an image of the editor.
 */

#include <doctest.h>

#include "loop/Loop.hpp"
#include "loop/GridRow.hpp"
#include "loop/Sample.hpp"
#include "loop/WaveEditor.hpp"
#include "PitchFolder.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>

#include <QKeyEvent>

#include <cmath>
#include <cstdint>
#include <numbers>

using namespace lumi::loop;

namespace
{

// in the test exe the editor does not remember its placement (like the others, test_LoopEditorPlacement.cpp)
const bool kDoNotRememberPlacement = (WaveEditor::setGeometryRemembered(false), true);

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopWaveEditor"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

/// A small WAV: mono, 16 bit, 44100 Hz, a hundred silent samples.
void writeWav(const QString& filePath)
{
    QFile f(filePath);
    REQUIRE(f.open(QIODevice::WriteOnly));
    const auto u32 = [&f](std::uint32_t w) {
        for (int i = 0; i < 4; ++i) f.putChar(static_cast<char>((w >> (8 * i)) & 0xff));
    };
    const auto u16 = [&f](std::uint16_t w) {
        f.putChar(static_cast<char>(w & 0xff));
        f.putChar(static_cast<char>(w >> 8));
    };
    const std::uint32_t data = 200;
    f.write("RIFF");
    u32(36 + data);
    f.write("WAVEfmt ");
    u32(16);
    u16(1);      // PCM
    u16(1);      // mono
    u32(44100);  // Rate
    u32(44100 * 2);
    u16(2);
    u16(16);
    f.write("data");
    u32(data);
    f.write(QByteArray(static_cast<int>(data), '\0'));
}

/// Two seconds of steady tone, whatever the rate.
std::vector<float> twoSeconds(const QString&, int rate, double)
{
    return std::vector<float>(static_cast<std::size_t>(2 * 2 * rate), 0.5f);
}

/// Stage 15i: two seconds of singing: up to 1 s A3 30 cents too high, after that C4 20 cents too low,
/// with overtones up to 5 kHz.
std::vector<float> sung(const QString&, int rate, double)
{
    const auto n = static_cast<std::int64_t>(2 * rate);
    std::vector<float> d(static_cast<std::size_t>(2 * n));
    double phase = 0.0;
    for (std::int64_t i = 0; i < n; ++i)
    {
        const double midi = i < rate ? 57.3 : 59.8;
        const double f = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
        phase += 2.0 * std::numbers::pi * f / rate;
        double w = 0.0;
        for (int k = 1; k * f < 5000.0; ++k) w += std::sin(k * phase) / k;
        d[static_cast<std::size_t>(2 * i)] = d[static_cast<std::size_t>(2 * i + 1)] = static_cast<float>(0.2 * w);
    }
    return d;
}

/// 120 BPM, 4/4, four steps per beat: a step is 125 ms. A wave pattern of one bar,
/// excerpt 0.5 … 1.0 s, placement 2 steps; a clip from bar 0, plus a drum pattern.
Loop probe(const QString& file)
{
    Loop loop;
    Pattern w;
    w.name = QStringLiteral("Voc");
    w.kind = PatternKind::Wave;
    w.bars = 1;
    w.wave.file = file;
    w.wave.start = 0.5;
    w.wave.end = 1.0;
    w.wave.offset = 2.0;
    w.wave.referenceBpm = 120.0;
    Pattern d;
    d.name = QStringLiteral("Beat");
    d.lanes = {{QStringLiteral("Kick"), QStringLiteral("kit:kick"), 1.0, 0.0, false}};
    loop.pattern = {w, d};
    loop.channels = {{QStringLiteral("Vocals"), true, {{QStringLiteral("Voc"), 0, 2}}},
                    {QStringLiteral("Drums"), true, {{QStringLiteral("Beat"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

void mouse(QWidget* target, QEvent::Type kind, QPoint place, Qt::MouseButtons pressed,
          Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    const Qt::MouseButton button = kind == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(kind, place, target->mapToGlobal(place), button, pressed, keys);
    QCoreApplication::sendEvent(target, &e);
}

/// Press, drag, release.
void drag(QWidget* target, QPoint from, QPoint to, Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, keys);
    mouse(target, QEvent::MouseMove, to, Qt::LeftButton, keys);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::NoButton, keys);
}

/// The editor with the loop, laid out (not shown), the canvas with 10 pixels per step from 0.
struct Inventory
{
    PitchFolder pitch;  // Stage 15i: the editor measures in the background; first here, dies last
    QTemporaryDir folder;
    QString file;
    WaveEditor editor;
    Loop mostRecent;
    QStringList reported;

    Inventory()
    {
        REQUIRE(folder.isValid());
        file = QDir(folder.path()).filePath(QStringLiteral("voc.wav"));
        writeWav(file);
        editor.setDecoder(&twoSeconds);
        QObject::connect(&editor, &WaveEditor::edited, [this](const Loop& fresh, const QString& what) {
            mostRecent = fresh;
            reported << what;
            editor.setLoop(fresh);  // like the Loop panel after undo
        });
        REQUIRE(editor.showState(probe(file), QStringLiteral("Voc")));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1000, 680);  // since 15i with the lane Autotune and its row
        editor.show();
        editor.area()->setStepWidth(10.0);
        editor.area()->setRoll(0.0);
    }

    [[nodiscard]] const WaveSpec& wave() const { return mostRecent.findPattern(QStringLiteral("Voc"))->wave; }
    [[nodiscard]] int waveY() const { return editor.area()->waveTop() + 20; }
};

}  // namespace

TEST_SUITE("LoopWaveEditor")
{
    TEST_CASE("Loop Wave editor 15d: the rows after the sketch")
    {
        Application application;
        OwnSettings settings;
        Inventory b;
        WaveEditor& e = b.editor;
        CHECK(e.windowTitle() == QStringLiteral("Wave pattern: Voc"));
        CHECK(e.findChild<QLabel*>(QStringLiteral("waveUsers"))->text() == QStringLiteral("· used by 1 clips"));
        CHECK(e.fileText() == QStringLiteral("voc.wav"));
        CHECK(e.fileInfoText() == QStringLiteral("2.00 s · 44100 Hz · mono"));
        CHECK(e.findChild<QSpinBox*>(QStringLiteral("waveBars"))->maximum() == kWaveBarsMax);
        CHECK(e.tempoHint() == QStringLiteral("plays as recorded when on — the tempos are the same"));
        // Follow tempo enabled since 15j and Record... since 15k-1; Edit sample... only for an own one
        CHECK(e.findChild<QCheckBox*>(QStringLiteral("waveFollowTempo"))->isEnabled());
        CHECK(e.findChild<QPushButton*>(QStringLiteral("waveRecord"))->isEnabled());
        CHECK_FALSE(e.findChild<QPushButton*>(QStringLiteral("waveEditSample"))->isEnabled());
        // the grid of the loop, without swing offset (RS1-1 a)
        CHECK(e.gridRow()->gridText().startsWith(QStringLiteral("Grid of the loop: 4 beats per bar")));
        CHECK(e.findChild<QDoubleSpinBox*>(QStringLiteral("waveSwingOffset")) == nullptr);
        CHECK(e.area()->image().peaks.size() > 0);
        // no other kind
        CHECK_FALSE(e.showState(probe(b.file), QStringLiteral("Beat")));
        CHECK(e.pattern() == QStringLiteral("Voc"));

        const QString target = qEnvironmentVariable("LUMIVIZ_WAVE_EDITOR_IMAGE");
        if (!target.isEmpty())
        {
            Loop image = probe(b.file);
            Pattern* w = patternIn(image, QStringLiteral("Voc"));
            w->bars = 2;
            w->timeLanes.from(ControlLane::Expression) = {{0.0, 1.0}, {12.0, 0.6}, {28.0, 0.9}};
            image.sanitize();
            e.setLoop(image);
            e.area()->fitTo();
            e.setPlaying(true, 9.5);
            CHECK(e.grab().save(target));
        }
    }

    TEST_CASE("Loop Wave editor 15d: fields and buttons — one step each for Undo")
    {
        Application application;
        OwnSettings settings;
        Inventory b;
        WaveEditor& e = b.editor;

        e.findChild<QDoubleSpinBox*>(QStringLiteral("waveGain"))->setValue(-6.0);
        CHECK(b.reported.back() == QStringLiteral("Change gain"));
        CHECK(b.wave().gainDb == -6.0);
        e.findChild<QSpinBox*>(QStringLiteral("waveFadeIn"))->setValue(15);
        e.findChild<QSpinBox*>(QStringLiteral("waveFadeOut"))->setValue(120);
        CHECK(b.wave().fadeInMs == 15.0);
        CHECK(b.wave().fadeOutMs == 120.0);
        e.findChild<QDoubleSpinBox*>(QStringLiteral("waveReferenceTempo"))->setValue(96.0);
        CHECK(b.wave().referenceBpm == 96.0);
        CHECK(e.tempoHint() == QStringLiteral("plays 1.25× as fast when on"));
        e.findChild<QPushButton*>(QStringLiteral("waveSetToLoopTempo"))->click();
        CHECK(b.reported.back() == QStringLiteral("Set reference to loop tempo"));
        CHECK(b.wave().referenceBpm == 120.0);
        e.setPitchKind(PitchKind::Voice);
        CHECK(b.wave().pitchKind == PitchKind::Voice);
        CHECK(e.findChild<QComboBox*>(QStringLiteral("wavePitchMethod"))->currentText() == QStringLiteral("Voice"));
        e.findChild<QSpinBox*>(QStringLiteral("waveBars"))->setValue(100);  // above 64: a wave pattern may
        CHECK(b.mostRecent.findPattern(QStringLiteral("Voc"))->bars == 100);
        CHECK(b.reported == QStringList{QStringLiteral("Change gain"), QStringLiteral("Change fade in"),
                                        QStringLiteral("Change fade out"), QStringLiteral("Change reference tempo"),
                                        QStringLiteral("Set reference to loop tempo"), QStringLiteral("Change pitch method"),
                                        QStringLiteral("Change pattern length")});

        SUBCASE("a file to your own samples: user:<name>; Edit sample... lights up")
        {
            QTemporaryDir samples;
            REQUIRE(samples.isValid());
            setOwnSampleFolderForTests(samples.path());
            REQUIRE(e.takeFile(b.file, true));
            CHECK(b.wave().file == QStringLiteral("user:voc"));
            CHECK(e.findChild<QPushButton*>(QStringLiteral("waveEditSample"))->isEnabled());
            // Stage 15e: the window Record sample with this sample, not shown
            CHECK(e.openSampleEdit(false));
            CHECK(e.recordingWindow() != nullptr);
            setOwnSampleFolderForTests(QString());
        }
        SUBCASE("FX: the switch of the reference clip")
        {
            Loop with = b.editor.loop();
            with.channels[0].clips[0].effects.series = {ClipHall{true}};
            e.setLoop(with);
            QPushButton* fx = e.findChild<QPushButton*>(QStringLiteral("waveFx"));
            CHECK(fx->isEnabled());
            CHECK(fx->isChecked());
            fx->click();
            CHECK(b.reported.back() == QStringLiteral("Effects off"));
            CHECK_FALSE(b.mostRecent.channels[0].clips[0].effectsOn);
        }
    }

    TEST_CASE("Loop Wave editor 15d: the gestures in the canvas")
    {
        Application application;
        OwnSettings settings;
        Inventory b;
        WaveCanvas* f = b.editor.area();
        const int y = b.waveY();
        // the excerpt 0.5 … 1.0 s lies at placement 2 from step 2 to 6: x 20 to 60
        REQUIRE(f->xFromStep(f->stepOfFile(0.5)) == doctest::Approx(20.0));
        REQUIRE(f->xFromStep(f->stepOfFile(1.0)) == doctest::Approx(60.0));

        SUBCASE("dragging in the wave: the placement snaps in steps; with Shift fractions")
        {
            drag(f, QPoint(40, y), QPoint(72, y));
            CHECK(b.reported.back() == QStringLiteral("Move wave"));
            CHECK(b.wave().offset == 5.0);
            drag(f, QPoint(70, y), QPoint(72, y), Qt::ShiftModifier);
            CHECK(b.wave().offset == doctest::Approx(5.2));
            CHECK(b.wave().start == 0.5);  // the excerpt stays
        }
        SUBCASE("the left edge: the start moves and the sound stays where it is")
        {
            drag(f, QPoint(20, y), QPoint(30, y));
            CHECK(b.reported.back() == QStringLiteral("Trim wave start"));
            CHECK(b.wave().start == doctest::Approx(0.625));
            CHECK(b.wave().offset == doctest::Approx(3.0));
        }
        SUBCASE("the right edge: the end; past the file up to its end")
        {
            drag(f, QPoint(60, y), QPoint(80, y));
            CHECK(b.reported.back() == QStringLiteral("Trim wave end"));
            CHECK(b.wave().end == doctest::Approx(1.25));
            drag(f, QPoint(80, y), QPoint(400, y));
            CHECK(b.wave().end == 0.0);
        }
        SUBCASE("the lane Expression: set; double-click takes away; Clear lane")
        {
            const QPoint point(50, f->laneTop() + 20);  // step 5, value 0.5
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Change expression"));
            const auto& lane = b.mostRecent.findPattern(QStringLiteral("Voc"))->timeLanes.from(ControlLane::Expression);
            REQUIRE(lane.size() == 1);
            CHECK(lane[0].position == 5.0);
            CHECK(lane[0].value == doctest::Approx(0.5));
            // a second point, then the first one removed with a double click
            const QPoint second(100, f->laneTop() + 10);
            mouse(f, QEvent::MouseButtonPress, second, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, second, Qt::NoButton);
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            mouse(f, QEvent::MouseButtonDblClick, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Delete point"));
            CHECK(b.mostRecent.findPattern(QStringLiteral("Voc"))->timeLanes.from(ControlLane::Expression).size() == 1);
            // the menu: Clear lane
            QStringList entries;
            lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
                QAction* clearAction = nullptr;
                for (QAction* a : menu.actions())
                {
                    entries << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
                    if (a->text() == QStringLiteral("Clear lane")) clearAction = a;
                }
                return clearAction;
            });
            const QPoint free(200, f->laneTop() + 20);
            QContextMenuEvent right(QContextMenuEvent::Mouse, free, f->mapToGlobal(free));
            QCoreApplication::sendEvent(f, &right);
            lumi::ui::setMenuObserverForTests({});
            CHECK(entries == QStringList{QStringLiteral("Delete point (off)"), QStringLiteral("Clear lane")});
            CHECK(b.reported.back() == QStringLiteral("Clear lane"));
            CHECK(b.mostRecent.findPattern(QStringLiteral("Voc"))->timeLanes.from(ControlLane::Expression).empty());
        }
        SUBCASE("15f: the lane Pitch — whole semitones; hundredths with Shift; its own Undo word")
        {
            // the lane Pitch lies below Expression: ±12 semitones on 32 pixels (4 clear at top and bottom)
            const int top = f->laneTop(ControlLane::Pitch) + 4;
            const int bottom = f->laneTop(ControlLane::Pitch) + WaveCanvas::kLaneHeight - 4;
            CHECK(f->laneTop(ControlLane::Pitch) == f->laneTop() + WaveCanvas::kLaneHeight);
            CHECK(f->waveTop() == f->laneTop(ControlLane::Pitch) + WaveCanvas::kLaneHeight);
            const int y6 = bottom - static_cast<int>(0.75 * (bottom - top));  // +6 semitones
            const QPoint point(50, y6);
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Change pitch"));
            const Pattern* m = b.mostRecent.findPattern(QStringLiteral("Voc"));
            REQUIRE(m != nullptr);
            REQUIRE(m->timeLanes.from(ControlLane::Pitch).size() == 1);
            CHECK(m->timeLanes.from(ControlLane::Pitch)[0].position == 5.0);
            CHECK(m->timeLanes.from(ControlLane::Pitch)[0].value == 6.0);
            CHECK(m->timeLanes.from(ControlLane::Expression).empty());  // the other lane stays
            // with Shift one pixel lower: hundredths instead of whole semitones
            const QPoint fine(100, y6 + 1);
            mouse(f, QEvent::MouseButtonPress, fine, Qt::LeftButton, Qt::ShiftModifier);
            mouse(f, QEvent::MouseButtonRelease, fine, Qt::NoButton, Qt::ShiftModifier);
            const double expected = std::round((-12.0 + 24.0 * (bottom - (y6 + 1)) / static_cast<double>(bottom - top)) * 100.0) / 100.0;
            m = b.mostRecent.findPattern(QStringLiteral("Voc"));
            REQUIRE(m->timeLanes.from(ControlLane::Pitch).size() == 2);
            CHECK(m->timeLanes.from(ControlLane::Pitch)[1].value == doctest::Approx(expected));
            CHECK(m->timeLanes.from(ControlLane::Pitch)[1].value != std::round(expected));
            // a double click removes the first one
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            mouse(f, QEvent::MouseButtonDblClick, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Delete point"));
            CHECK(b.mostRecent.findPattern(QStringLiteral("Voc"))->timeLanes.from(ControlLane::Pitch).size() == 1);
        }
        SUBCASE("the ruler selects the playhead; a click without a drag reports nothing")
        {
            std::vector<int> positions;
            QObject::connect(&b.editor, &WaveEditor::playheadSelected, [&positions](int s) { positions.push_back(s); });
            mouse(f, QEvent::MouseButtonPress, QPoint(35, 5), Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, QPoint(35, 5), Qt::NoButton);
            CHECK(positions == std::vector<int>{3});
            mouse(f, QEvent::MouseButtonPress, QPoint(40, y), Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, QPoint(40, y), Qt::NoButton);
            CHECK(b.reported.isEmpty());
        }
        SUBCASE("Fit: the whole pattern in the width")
        {
            b.editor.findChild<QPushButton*>(QStringLiteral("waveFit"))->click();
            CHECK(f->stepWidth() == doctest::Approx((f->width() - 4.0) / 16.0));
            CHECK(f->roll() == 0.0);
        }
    }

    TEST_CASE("Loop Wave editor 15j: Follow tempo — on and off; the wave follows; Undo words")
    {
        Application application;
        OwnSettings settings;
        Inventory b;
        WaveEditor& e = b.editor;
        WaveCanvas* f = e.area();
        auto* follows = e.findChild<QCheckBox*>(QStringLiteral("waveFollowTempo"));
        // reference tempo 60 in a loop with 120: factor 2
        e.setReferenceBpm(60.0);
        CHECK(e.tempoHint() == QStringLiteral("plays 2.00× as fast when on"));
        const double widthOff = f->xOfFile(1.0) - f->xOfFile(0.5);
        follows->click();
        CHECK(b.reported.back() == QStringLiteral("Follow tempo"));
        CHECK(b.wave().followsTempo);
        CHECK(follows->isChecked());
        // half a second of the file is half as wide in the pattern; the start of the excerpt stays
        CHECK(f->xOfFile(1.0) - f->xOfFile(0.5) == doctest::Approx(widthOff / 2.0));
        CHECK(f->stepOfFile(0.5) == doctest::Approx(2.0));
        CHECK(f->excerptEnd() == 1.0);
        // the sound carries the tempo; dragging the wave at the end of the excerpt computes stretched
        CHECK(b.mostRecent.soundNames().join(QLatin1Char(' ')).contains(QStringLiteral(";tempo:2|")));
        drag(f, QPoint(static_cast<int>(f->xOfFile(1.0)), b.waveY()), QPoint(static_cast<int>(f->xOfFile(0.75)), b.waveY()));
        CHECK(b.reported.back() == QStringLiteral("Trim wave end"));
        CHECK(b.wave().end == doctest::Approx(0.75).epsilon(0.02));
        follows->click();
        CHECK(b.reported.back() == QStringLiteral("Play as recorded"));
        CHECK_FALSE(b.wave().followsTempo);
        CHECK_FALSE(b.mostRecent.soundNames().join(QLatin1Char(' ')).contains(QStringLiteral(";tempo:")));
    }

    TEST_CASE("Loop Wave editor 15i: nothing sung — the editor says so and Detect notes replaces nothing")
    {
        // after the first trial in the program (S170): a beatbox recording has no pitch, target notes would do nothing
        Application application;
        OwnSettings settings;
        Inventory b;  // the decoder delivers a steady level: measured, but nothing sung
        WaveEditor& e = b.editor;
        e.waitForPitch();
        REQUIRE(e.pitchReady());
        CHECK_FALSE(e.area()->sungInExcerpt());
        const QString noSinging =
            QStringLiteral("No sung pitch in this section — Autotune needs a single sung voice (not beatbox or speech)");
        CHECK(e.autotuneHint() == noSinging);
        // a note drawn by hand stays, Detect notes does not replace it with nothing
        Loop withNote = probe(b.file);
        patternIn(withNote, QStringLiteral("Voc"))->wave.autotune.sections = {{0.6, 0.9, 57, 0, 1.0, 20.0}};
        withNote.sanitize();
        e.setLoop(withNote);
        CHECK(e.autotuneHint() == noSinging);
        CHECK_FALSE(e.detectNotes());
        CHECK(e.autotuneHint() == QStringLiteral("No notes found — nothing sung in this section"));
        CHECK(b.reported.isEmpty());
        CHECK_FALSE(e.voiceSuggested());
    }

    TEST_CASE("Loop Wave editor 15i: the lane Autotune — measure; Detect notes; edit target notes")
    {
        Application application;
        OwnSettings settings;
        Inventory b;
        WaveEditor& e = b.editor;
        WaveCanvas* f = e.area();
        // the contour applies per content of the file: for the singing a different content than for the tone before
        e.waitForPitch();
        {
            QFile file(b.file);
            REQUIRE(file.open(QIODevice::Append));
            file.write("sung");
        }
        e.setDecoder(&sung);
        e.waitForPitch();
        REQUIRE(e.pitchReady());
        // 40 pixels per step: the excerpt 0.5 … 1.0 s lies at step 2 … 6, so x 80 … 240
        f->setStepWidth(40.0);
        f->setRoll(0.0);
        CHECK(f->xOfFile(0.5) == doctest::Approx(80.0));
        auto* detectButton = e.findChild<QPushButton*>(QStringLiteral("waveDetectNotes"));
        auto* strength = e.findChild<QSpinBox*>(QStringLiteral("waveStrength"));
        auto* useButton = e.findChild<QPushButton*>(QStringLiteral("waveUseVoice"));
        REQUIRE(detectButton != nullptr);
        CHECK(detectButton->isEnabled());
        // the lane shows the sung tone
        CHECK(f->lowestTone() <= 57);
        CHECK(f->highestTone() >= 58);
        CHECK(f->highestTone() - f->lowestTone() >= WaveCanvas::kAutotuneToneMin);
        const auto notes = [&b]() -> const std::vector<AutotuneSection>& { return b.wave().autotune.sections; };

        // Detect notes in the excerpt: one note A3, the default 100 % / 20 ms; one voice: Use Voice
        detectButton->click();
        REQUIRE_FALSE(b.reported.isEmpty());
        CHECK(b.reported.back() == QStringLiteral("Detect notes"));
        REQUIRE(notes().size() == 1);
        CHECK(notes()[0].targetPitch == 57);
        CHECK(notes()[0].start == doctest::Approx(0.5).epsilon(0.02));
        CHECK(notes()[0].end == doctest::Approx(1.0).epsilon(0.02));
        CHECK(notes()[0].strength == 1.0);
        CHECK(notes()[0].speedMs == 20.0);
        CHECK(e.voiceSuggested());
        CHECK(useButton->isVisibleTo(&e));
        useButton->click();
        CHECK(b.wave().pitchKind == PitchKind::Voice);
        CHECK_FALSE(e.voiceSuggested());
        CHECK_FALSE(useButton->isVisibleTo(&e));

        // Key and Scale
        e.setMusicalKey(2, Scale::Dur);
        CHECK(b.reported.back() == QStringLiteral("Change key"));
        CHECK(b.wave().autotune.rootNote == 2);
        CHECK(b.wave().autotune.scale == Scale::Dur);

        // Strength without a selection: the default; with a selection: the note
        strength->setValue(50);
        CHECK(b.wave().autotune.strength == 0.5);
        CHECK(notes()[0].strength == 1.0);
        const int centerX = static_cast<int>(f->xOfFile(0.75));
        const int aY = static_cast<int>(std::lround(f->yOfMidi(57.0)));
        mouse(f, QEvent::MouseButtonPress, QPoint(centerX, aY), Qt::LeftButton);
        mouse(f, QEvent::MouseButtonRelease, QPoint(centerX, aY), Qt::NoButton);
        CHECK(f->selectedNote() == 0);
        CHECK(strength->value() == 100);
        strength->setValue(70);
        CHECK(b.reported.back() == QStringLiteral("Change strength"));
        CHECK(notes()[0].strength == doctest::Approx(0.7));

        // dragging: a semitone higher, the time stays; with Shift in cents
        drag(f, QPoint(centerX, aY), QPoint(centerX, static_cast<int>(std::lround(f->yOfMidi(58.0)))));
        CHECK(b.reported.back() == QStringLiteral("Move note"));
        CHECK(notes()[0].targetPitch == 58);
        CHECK(notes()[0].start == doctest::Approx(0.5).epsilon(0.02));
        const int bY = static_cast<int>(std::lround(f->yOfMidi(58.0)));
        const int bY2 = static_cast<int>(std::lround(f->yOfMidi(58.3)));
        // expected: the path in pixels, converted to cents (one pixel is about 10 cents)
        const auto expected = static_cast<int>(std::lround((f->midiOfY(bY2) - f->midiOfY(bY)) * 100.0));
        drag(f, QPoint(centerX, bY), QPoint(centerX, bY2), Qt::ShiftModifier);
        CHECK(notes()[0].targetPitch == 58);
        CHECK(notes()[0].targetCent == expected);
        CHECK(std::abs(expected - 30) <= 11);

        // Ctrl+click splits, Join with next joins
        const int cY = static_cast<int>(std::lround(f->yOfMidi(58.0 + notes()[0].targetCent / 100.0)));
        mouse(f, QEvent::MouseButtonPress, QPoint(centerX, cY), Qt::LeftButton, Qt::ControlModifier);
        mouse(f, QEvent::MouseButtonRelease, QPoint(centerX, cY), Qt::NoButton, Qt::ControlModifier);
        CHECK(b.reported.back() == QStringLiteral("Split note"));
        REQUIRE(notes().size() == 2);
        CHECK(notes()[0].end == doctest::Approx(0.75).epsilon(0.02));
        QStringList entries;
        lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
            QAction* joinAction = nullptr;
            for (QAction* a : menu.actions())
            {
                if (a->isSeparator()) continue;
                entries << a->text() + (a->isEnabled() ? QString() : QStringLiteral(" (off)"));
                if (a->text() == QStringLiteral("Join with next")) joinAction = a;
            }
            return joinAction;
        });
        const QPoint left(static_cast<int>(f->xOfFile(0.6)), cY);
        QContextMenuEvent right(QContextMenuEvent::Mouse, left, f->mapToGlobal(left));
        QCoreApplication::sendEvent(f, &right);
        lumi::ui::setMenuObserverForTests({});
        CHECK(entries == QStringList{QStringLiteral("Split here"), QStringLiteral("Join with next"),
                                       QStringLiteral("Delete note"), QStringLiteral("Clear notes")});
        CHECK(b.reported.back() == QStringLiteral("Join notes"));
        REQUIRE(notes().size() == 1);
        CHECK(notes()[0].end == doctest::Approx(1.0).epsilon(0.02));

        // drawing on free canvas: a new note with the tone under the mouse and the default
        // the tone as the lane shows it before the drag (afterwards it shows the new note too)
        const int newToneY = f->lowestTone() + 1;
        const int newY = static_cast<int>(std::lround(f->yOfMidi(newToneY)));
        drag(f, QPoint(static_cast<int>(f->xOfFile(1.2)), newY), QPoint(static_cast<int>(f->xOfFile(1.4)), newY));
        CHECK(b.reported.back() == QStringLiteral("Add note"));
        REQUIRE(notes().size() == 2);
        CHECK(notes()[1].targetPitch == newToneY);
        CHECK(notes()[1].start == doctest::Approx(1.2).epsilon(0.02));
        CHECK(notes()[1].end == doctest::Approx(1.4).epsilon(0.02));
        CHECK(notes()[1].strength == 0.5);  // the default from above
        // a click on free canvas creates none
        const int free = static_cast<int>(f->xOfFile(1.7));
        const int previous = static_cast<int>(b.reported.size());
        mouse(f, QEvent::MouseButtonPress, QPoint(free, newY), Qt::LeftButton);
        mouse(f, QEvent::MouseButtonRelease, QPoint(free, newY), Qt::NoButton);
        CHECK(static_cast<int>(b.reported.size()) == previous);

        // Del removes the selected one, a double click the other
        f->selectNote(1);
        QKeyEvent deleteKey(QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier);
        QCoreApplication::sendEvent(f, &deleteKey);
        CHECK(b.reported.back() == QStringLiteral("Delete note"));
        REQUIRE(notes().size() == 1);
        const int dY = static_cast<int>(std::lround(f->yOfMidi(notes()[0].targetPitch + notes()[0].targetCent / 100.0)));
        mouse(f, QEvent::MouseButtonPress, QPoint(centerX, dY), Qt::LeftButton);
        mouse(f, QEvent::MouseButtonRelease, QPoint(centerX, dY), Qt::NoButton);
        mouse(f, QEvent::MouseButtonDblClick, QPoint(centerX, dY), Qt::LeftButton);
        mouse(f, QEvent::MouseButtonRelease, QPoint(centerX, dY), Qt::NoButton);
        CHECK(notes().empty());

        // Selected section only: anew only under the selected note
        e.setSelectedOnly(false);
        CHECK(e.detectNotes());
        REQUIRE(notes().size() == 1);
        f->selectNote(0);
        e.setSelectedOnly(true);
        CHECK(e.detectNotes());
        CHECK(notes().size() == 1);

        const QString image = qEnvironmentVariable("LUMIVIZ_WAVE_AUTOTUNE_IMAGE");
        if (!image.isEmpty())
        {
            Loop two = b.mostRecent;
            Pattern* w = patternIn(two, QStringLiteral("Voc"));
            w->wave.start = 0.0;
            w->wave.end = 0.0;
            w->wave.offset = 0.0;
            w->wave.autotune.sections = {{0.1, 0.95, 57, 0, 1.0, 20.0}, {1.05, 1.9, 60, 0, 0.6, 80.0}};
            two.sanitize();
            e.setLoop(two);
            f->fitTo();
            f->selectNote(1);
            CHECK(e.grab().save(image));
        }
    }
}
