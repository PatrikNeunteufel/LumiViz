/**
 * @file test_LoopWaveEditor.cpp
 * @brief Loop, Stufe 15d: der Wave editor (docs/audio/Loop_Konzept.md §4p; Skizze SK15-1 a,
 *        Patrik S168)
 *
 * Ueber das Fenster, wie im Programm: die Zeilen (Datei mit Laenge, Rate, Kanaelen; Tempo mit
 * dem Hinweis zu Follow tempo; das Raster ohne Swing offset), die Felder und Knoepfe (je ein
 * Schritt fuer Undo), die Gesten in der Flaeche (Ausschnitt an den Kanten, Lage in Schritten
 * und mit Shift in Bruchteilen, Punkte der Spur Expression, *Clear lane*, das Lineal), FX und
 * was in 15d noch grau ist (Follow tempo). Seit 15i die Spur Autotune: messen im Hintergrund,
 * *Detect notes* mit *Use Voice*, Key und Scale, Strength fuer Vorgabe und Note, Zielnoten ziehen,
 * teilen, verbinden, aufziehen, loeschen, *Selected section only*;
 * `LUMIVIZ_WAVE_AUTOTUNE_BILD=<datei.png>` legt ein Bild mit zwei Zielnoten ab.
 *
 * Ohne Ton und ohne gezeigtes Fenster (`WA_DontShowOnScreen`). Der Dekodierer liefert zwei
 * Sekunden gleichmaessigen Ton; die Datei ist eine kleine echte WAV (fuer Rate und Kanaele).
 * `LUMIVIZ_WAVE_EDITOR_BILD=<datei.png>` legt ein Bild des Editors ab.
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

// in der Test-Exe merkt der Editor seine Lage nicht (wie die anderen, test_LoopEditorLage.cpp)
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

/// Eine kleine WAV: Mono, 16 Bit, 44100 Hz, hundert stille Abtastwerte.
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

/// Zwei Sekunden gleichmaessiger Ton, gleich in welcher Rate.
std::vector<float> twoSeconds(const QString&, int rate, double)
{
    return std::vector<float>(static_cast<std::size_t>(2 * 2 * rate), 0.5f);
}

/// Stufe 15i: zwei Sekunden Gesang — bis 1 s A3 30 Cent zu hoch, danach C4 20 Cent zu tief,
/// mit Obertoenen bis 5 kHz.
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

/// 120 BPM, 4/4, vier Schritte je Schlag: ein Schritt 125 ms. Ein Wave-Muster von einem Takt,
/// Ausschnitt 0,5 … 1,0 s, Lage 2 Schritte; ein Clip ab Takt 0, dazu ein Drum-Muster.
Loop probe(const QString& file)
{
    Loop loop;
    Pattern w;
    w.name = QStringLiteral("Voc");
    w.art = PatternKind::Wave;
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

void mouse(QWidget* target, QEvent::Type art, QPoint place, Qt::MouseButtons pressed,
          Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    const Qt::MouseButton button = art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
    QMouseEvent e(art, place, target->mapToGlobal(place), button, pressed, keys);
    QCoreApplication::sendEvent(target, &e);
}

/// Druecken, ziehen, loslassen.
void drag(QWidget* target, QPoint from, QPoint to, Qt::KeyboardModifiers keys = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, keys);
    mouse(target, QEvent::MouseMove, to, Qt::LeftButton, keys);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::NoButton, keys);
}

/// Der Editor mit dem Loop, gelegt (nicht gezeigt), die Flaeche mit 10 Pixeln je Schritt ab 0.
struct Inventory
{
    PitchFolder pitch;  // Stufe 15i: der Editor misst im Hintergrund — als erstes, stirbt zuletzt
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
        QObject::connect(&editor, &WaveEditor::edited, [this](const Loop& fresh, const QString& was) {
            mostRecent = fresh;
            reported << was;
            editor.setLoop(fresh);  // wie das Loop-Panel nach Undo
        });
        REQUIRE(editor.showState(probe(file), QStringLiteral("Voc")));
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1000, 680);  // seit 15i mit der Spur Autotune und ihrer Zeile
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
        // Follow tempo seit 15j und Record... seit 15k-1 hell; Edit sample... nur fuer ein eigenes
        CHECK(e.findChild<QCheckBox*>(QStringLiteral("waveFollowTempo"))->isEnabled());
        CHECK(e.findChild<QPushButton*>(QStringLiteral("waveRecord"))->isEnabled());
        CHECK_FALSE(e.findChild<QPushButton*>(QStringLiteral("waveEditSample"))->isEnabled());
        // das Raster des Loops, ohne Swing offset (RS1-1 a)
        CHECK(e.gridRow()->gridText().startsWith(QStringLiteral("Grid of the loop: 4 beats per bar")));
        CHECK(e.findChild<QDoubleSpinBox*>(QStringLiteral("waveSwingOffset")) == nullptr);
        CHECK(e.area()->image().peaks.size() > 0);
        // keine andere Art
        CHECK_FALSE(e.showState(probe(b.file), QStringLiteral("Beat")));
        CHECK(e.pattern() == QStringLiteral("Voc"));

        const QString target = qEnvironmentVariable("LUMIVIZ_WAVE_EDITOR_BILD");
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
        e.findChild<QSpinBox*>(QStringLiteral("waveBars"))->setValue(100);  // ueber 64: ein Wave-Muster darf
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
            // Stufe 15e: das Fenster Record sample mit diesem Sample, nicht gezeigt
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
        // der Ausschnitt 0,5 … 1,0 s liegt bei Lage 2 von Schritt 2 bis 6: x 20 bis 60
        REQUIRE(f->xFromStep(f->stepOfFile(0.5)) == doctest::Approx(20.0));
        REQUIRE(f->xFromStep(f->stepOfFile(1.0)) == doctest::Approx(60.0));

        SUBCASE("dragging in the wave: the placement snaps in steps; with Shift fractions")
        {
            drag(f, QPoint(40, y), QPoint(72, y));
            CHECK(b.reported.back() == QStringLiteral("Move wave"));
            CHECK(b.wave().offset == 5.0);
            drag(f, QPoint(70, y), QPoint(72, y), Qt::ShiftModifier);
            CHECK(b.wave().offset == doctest::Approx(5.2));
            CHECK(b.wave().start == 0.5);  // der Ausschnitt bleibt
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
            const QPoint point(50, f->laneTop() + 20);  // Schritt 5, Wert 0,5
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Change expression"));
            const auto& lane = b.mostRecent.findPattern(QStringLiteral("Voc"))->timeLanes.from(ControlLane::Expression);
            REQUIRE(lane.size() == 1);
            CHECK(lane[0].position == 5.0);
            CHECK(lane[0].value == doctest::Approx(0.5));
            // ein zweiter Punkt, dann der erste weg mit Doppelklick
            const QPoint second(100, f->laneTop() + 10);
            mouse(f, QEvent::MouseButtonPress, second, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, second, Qt::NoButton);
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            mouse(f, QEvent::MouseButtonDblClick, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Delete point"));
            CHECK(b.mostRecent.findPattern(QStringLiteral("Voc"))->timeLanes.from(ControlLane::Expression).size() == 1);
            // das Menue: Clear lane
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
            // die Spur Pitch liegt unter Expression: ±12 Halbtoene auf 32 Pixeln (4 Luft oben und unten)
            const int top = f->laneTop(ControlLane::Pitch) + 4;
            const int bottom = f->laneTop(ControlLane::Pitch) + WaveCanvas::kLaneHeight - 4;
            CHECK(f->laneTop(ControlLane::Pitch) == f->laneTop() + WaveCanvas::kLaneHeight);
            CHECK(f->waveTop() == f->laneTop(ControlLane::Pitch) + WaveCanvas::kLaneHeight);
            const int y6 = bottom - static_cast<int>(0.75 * (bottom - top));  // +6 Halbtoene
            const QPoint point(50, y6);
            mouse(f, QEvent::MouseButtonPress, point, Qt::LeftButton);
            mouse(f, QEvent::MouseButtonRelease, point, Qt::NoButton);
            CHECK(b.reported.back() == QStringLiteral("Change pitch"));
            const Pattern* m = b.mostRecent.findPattern(QStringLiteral("Voc"));
            REQUIRE(m != nullptr);
            REQUIRE(m->timeLanes.from(ControlLane::Pitch).size() == 1);
            CHECK(m->timeLanes.from(ControlLane::Pitch)[0].position == 5.0);
            CHECK(m->timeLanes.from(ControlLane::Pitch)[0].value == 6.0);
            CHECK(m->timeLanes.from(ControlLane::Expression).empty());  // die andere Spur bleibt
            // mit Shift ein Pixel tiefer: Hundertstel statt ganzer Halbtoene
            const QPoint fine(100, y6 + 1);
            mouse(f, QEvent::MouseButtonPress, fine, Qt::LeftButton, Qt::ShiftModifier);
            mouse(f, QEvent::MouseButtonRelease, fine, Qt::NoButton, Qt::ShiftModifier);
            const double expected = std::round((-12.0 + 24.0 * (bottom - (y6 + 1)) / static_cast<double>(bottom - top)) * 100.0) / 100.0;
            m = b.mostRecent.findPattern(QStringLiteral("Voc"));
            REQUIRE(m->timeLanes.from(ControlLane::Pitch).size() == 2);
            CHECK(m->timeLanes.from(ControlLane::Pitch)[1].value == doctest::Approx(expected));
            CHECK(m->timeLanes.from(ControlLane::Pitch)[1].value != std::round(expected));
            // Doppelklick nimmt den ersten weg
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
        // Bezugstempo 60 bei einem Loop mit 120: Faktor 2
        e.setReferenceBpm(60.0);
        CHECK(e.tempoHint() == QStringLiteral("plays 2.00× as fast when on"));
        const double widthOff = f->xOfFile(1.0) - f->xOfFile(0.5);
        follows->click();
        CHECK(b.reported.back() == QStringLiteral("Follow tempo"));
        CHECK(b.wave().followsTempo);
        CHECK(follows->isChecked());
        // eine halbe Sekunde der Datei ist im Muster halb so breit; der Anfang des Ausschnitts bleibt
        CHECK(f->xOfFile(1.0) - f->xOfFile(0.5) == doctest::Approx(widthOff / 2.0));
        CHECK(f->stepOfFile(0.5) == doctest::Approx(2.0));
        CHECK(f->excerptEnd() == 1.0);
        // der Klang traegt das Tempo; die Welle am Ende des Ausschnitts zu ziehen rechnet gedehnt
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
        // nach dem ersten Versuch im Programm (S170): eine Beatbox-Aufnahme hat keine Tonhoehe, Zielnoten taeten nichts
        Application application;
        OwnSettings settings;
        Inventory b;  // der Dekodierer liefert gleichmaessigen Pegel: gemessen, aber nichts gesungen
        WaveEditor& e = b.editor;
        e.waitForPitch();
        REQUIRE(e.pitchReady());
        CHECK_FALSE(e.area()->sungInExcerpt());
        const QString noSinging =
            QStringLiteral("No sung pitch in this section — Autotune needs a single sung voice (not beatbox or speech)");
        CHECK(e.autotuneHint() == noSinging);
        // eine von Hand gezogene Note bleibt, Detect notes ersetzt sie nicht durch nichts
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
        // der Verlauf gilt je Inhalt der Datei: fuer den Gesang ein anderer Inhalt als fuer den Ton davor
        e.waitForPitch();
        {
            QFile file(b.file);
            REQUIRE(file.open(QIODevice::Append));
            file.write("sung");
        }
        e.setDecoder(&sung);
        e.waitForPitch();
        REQUIRE(e.pitchReady());
        // 40 Pixel je Schritt: der Ausschnitt 0,5 … 1,0 s liegt bei Schritt 2 … 6, also x 80 … 240
        f->setStepWidth(40.0);
        f->setRoll(0.0);
        CHECK(f->xOfFile(0.5) == doctest::Approx(80.0));
        auto* detectButton = e.findChild<QPushButton*>(QStringLiteral("waveDetectNotes"));
        auto* strength = e.findChild<QSpinBox*>(QStringLiteral("waveStrength"));
        auto* useButton = e.findChild<QPushButton*>(QStringLiteral("waveUseVoice"));
        REQUIRE(detectButton != nullptr);
        CHECK(detectButton->isEnabled());
        // die Spur zeigt den gesungenen Ton
        CHECK(f->lowestTone() <= 57);
        CHECK(f->highestTone() >= 58);
        CHECK(f->highestTone() - f->lowestTone() >= WaveCanvas::kAutotuneToneMin);
        const auto notes = [&b]() -> const std::vector<AutotuneSection>& { return b.wave().autotune.sections; };

        // Detect notes im Ausschnitt: eine Note A3, die Vorgabe 100 % / 20 ms; eine Stimme — Use Voice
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

        // Key und Scale
        e.setMusicalKey(2, Scale::Dur);
        CHECK(b.reported.back() == QStringLiteral("Change key"));
        CHECK(b.wave().autotune.rootNote == 2);
        CHECK(b.wave().autotune.scale == Scale::Dur);

        // Strength ohne Wahl: die Vorgabe; mit Wahl: die Note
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

        // ziehen: einen Halbton hoeher, die Zeit bleibt; mit Shift in Cent
        drag(f, QPoint(centerX, aY), QPoint(centerX, static_cast<int>(std::lround(f->yOfMidi(58.0)))));
        CHECK(b.reported.back() == QStringLiteral("Move note"));
        CHECK(notes()[0].targetPitch == 58);
        CHECK(notes()[0].start == doctest::Approx(0.5).epsilon(0.02));
        const int bY = static_cast<int>(std::lround(f->yOfMidi(58.0)));
        const int bY2 = static_cast<int>(std::lround(f->yOfMidi(58.3)));
        // erwartet: der Weg in Pixeln, in Cent umgerechnet (ein Pixel sind rund 10 Cent)
        const auto expected = static_cast<int>(std::lround((f->midiOfY(bY2) - f->midiOfY(bY)) * 100.0));
        drag(f, QPoint(centerX, bY), QPoint(centerX, bY2), Qt::ShiftModifier);
        CHECK(notes()[0].targetPitch == 58);
        CHECK(notes()[0].targetCent == expected);
        CHECK(std::abs(expected - 30) <= 11);

        // Ctrl+Klick teilt, Join with next verbindet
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

        // auf freier Flaeche aufziehen: eine neue Note mit Ton unter der Maus und der Vorgabe
        // der Ton, wie die Spur ihn vor dem Zug zeigt (danach zeigt sie auch die neue Note)
        const int newToneY = f->lowestTone() + 1;
        const int newY = static_cast<int>(std::lround(f->yOfMidi(newToneY)));
        drag(f, QPoint(static_cast<int>(f->xOfFile(1.2)), newY), QPoint(static_cast<int>(f->xOfFile(1.4)), newY));
        CHECK(b.reported.back() == QStringLiteral("Add note"));
        REQUIRE(notes().size() == 2);
        CHECK(notes()[1].targetPitch == newToneY);
        CHECK(notes()[1].start == doctest::Approx(1.2).epsilon(0.02));
        CHECK(notes()[1].end == doctest::Approx(1.4).epsilon(0.02));
        CHECK(notes()[1].strength == 0.5);  // die Vorgabe von oben
        // ein Klick auf freie Flaeche legt keine an
        const int free = static_cast<int>(f->xOfFile(1.7));
        const int previous = static_cast<int>(b.reported.size());
        mouse(f, QEvent::MouseButtonPress, QPoint(free, newY), Qt::LeftButton);
        mouse(f, QEvent::MouseButtonRelease, QPoint(free, newY), Qt::NoButton);
        CHECK(static_cast<int>(b.reported.size()) == previous);

        // Entf nimmt die gewaehlte weg, ein Doppelklick die andere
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

        // Selected section only: nur unter der gewaehlten Note neu
        e.setSelectedOnly(false);
        CHECK(e.detectNotes());
        REQUIRE(notes().size() == 1);
        f->selectNote(0);
        e.setSelectedOnly(true);
        CHECK(e.detectNotes());
        CHECK(notes().size() == 1);

        const QString image = qEnvironmentVariable("LUMIVIZ_WAVE_AUTOTUNE_BILD");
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
