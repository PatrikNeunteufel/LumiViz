/**
 * @file test_LoopRecordingWindow.cpp
 * @brief Loop, stage 11b, step 2: the window "Record sample" — recording,
 *        trimming, previewing in a continuous loop, saving
 *        (docs/audio/Loop_Konzept.md §4h; sketch approved, Patrik S115);
 *        since stage 17a also "Edit sample": opening an existing sample,
 *        Save and Save as... (§4k; decisions M1 a to M4 a, Patrik S119)
 *
 * Without sound, without an input, without a shown window: the engine is a fake —
 * it "records" what the test gives it, and hands out the source that plays
 * the excerpt. Own samples are in a throwaway folder.
 * `LUMIVIZ_RECORD_SAMPLE_IMAGE=<datei.png>` stores an image of the window,
 * `LUMIVIZ_EDIT_SAMPLE_IMAGE=<datei.png>` two of the editing (the second with
 * `_kit`: a sound of the kit). The dialogs themselves are not shown.
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/Recording.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"  // CurveImage
#include "loop/Sample.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr double kPi = 3.14159265358979323846;

using fake::RecordingEngine;
using fake::input;

/// 0.3 s silence, 1.5 s tone, 0.2 s silence — two seconds at 48000; the right side half as loud.
std::vector<float> probe(float level = 0.4f)
{
    std::vector<float> data(2 * 96000, 0.0f);
    for (std::size_t t = 14400; t < 86400; ++t)
    {
        const auto value = level * static_cast<float>(std::sin(2.0 * kPi * 330.0 * static_cast<double>(t) / 48000.0 + 1.0));
        data[2 * t] = value;
        data[2 * t + 1] = 0.5f * value;
    }
    return data;
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void drag(QWidget& target, QPoint from, QPoint to)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

/// Qt application, own settings, own samples in a throwaway folder.
struct Environment
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    QTemporaryDir tmp;
    QString folder;

    Environment()
    {
        REQUIRE(tmp.isValid());
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("LoopRecordSample"));
        QSettings().clear();
        folder = QDir(tmp.path()).filePath(QStringLiteral("samples"));
        setOwnSampleFolderForTests(folder);
        forgetSampleData();
    }
    ~Environment()
    {
        QSettings().clear();
        setOwnSampleFolderForTests(QString());
        forgetSampleData();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

float peakOf(const std::vector<float>& data)
{
    float largest = 0.0f;
    for (const float value : data) largest = std::max(largest, std::abs(value));
    return largest;
}

}  // namespace

TEST_SUITE("Loop recording window")
{
    TEST_CASE("Loop Record sample: the source plays the excerpt — once or in a continuous loop with a fade at the ends")
    {
        auto data = std::make_shared<const std::vector<float>>(probe());
        ExcerptSource source;
        std::vector<float> out(2 * 4800);

        // without data and before the start: silence
        std::fill(out.begin(), out.end(), 1.0f);
        source.render(out.data(), 4800);
        CHECK(peakOf(out) == 0.0f);
        CHECK(source.done());

        // 0.1 s in the middle of the tone, at the same rate: once, then silent and done
        source.setData(data, 48000, 48000);
        source.setExcerpt({24000, 28800});
        source.start();
        CHECK_FALSE(source.done());
        source.render(out.data(), 4800);
        CHECK(out[0] == 0.0f);                                      // the fade starts at zero
        CHECK(out[2 * 2400] == doctest::Approx((*data)[2 * (24000 + 2400)]));
        CHECK(out[2 * 2400 + 1] == doctest::Approx((*data)[2 * (24000 + 2400) + 1]));  // right stays right
        CHECK(std::abs(out[2 * 4798]) < 0.02f);                     // and ends at zero
        source.render(out.data(), 4800);
        CHECK(peakOf(out) == 0.0f);
        CHECK(source.done());

        // in a continuous loop: after the end the excerpt starts again
        source.setRepeat(true);
        source.start();
        source.render(out.data(), 4800);
        source.render(out.data(), 4800);
        CHECK_FALSE(source.done());
        CHECK(peakOf(out) > 0.3f);
        CHECK(source.position() >= 24000);
        CHECK(source.position() < 28800);

        // the excerpt changes during playback: the source follows in the next block
        source.setExcerpt({48000, 52800});
        source.render(out.data(), 4800);
        CHECK(source.position() >= 48000);
        CHECK(source.position() <= 52800);

        // Normalize during preview, and a different output rate: half as many samples are enough
        source.setRepeat(false);
        source.setGain(2.0f);
        source.setData(data, 48000, 24000);
        source.setExcerpt({24000, 28800});
        source.start();
        source.render(out.data(), 2400);
        CHECK(peakOf(out) == doctest::Approx(0.8f).epsilon(0.02));
        CHECK_FALSE(source.done());
        source.render(out.data(), 2400);
        CHECK(source.done());

        // an excerpt beyond the recording, or without content: no crash, silence
        source.setGain(1.0f);
        source.setExcerpt({95000, 99999999});
        source.start();
        source.render(out.data(), 4800);
        CHECK(peakOf(out) == 0.0f);
        source.setExcerpt({5000, 5000});
        source.start();
        source.render(out.data(), 4800);
        CHECK(peakOf(out) == 0.0f);
    }

    TEST_CASE("Loop Record sample: record — inputs; Record and Stop; the image with the two handles")
    {
        Environment u;
        RecordingEngine engine;
        engine.inputs = {input(0, QStringLiteral("Default"), true), input(1, QStringLiteral("Microphone Array"), true),
                            input(2, QStringLiteral("Lautsprecher"), false, true)};
        engine.recording = probe();

        RecordingWindow window;  // not shown: no window
        auto* choice = window.findChild<QComboBox*>(QStringLiteral("recordInput"));
        auto* record = window.findChild<QPushButton*>(QStringLiteral("recordStart"));
        auto* stop = window.findChild<QPushButton*>(QStringLiteral("recordStop"));
        auto* status = window.findChild<QLabel*>(QStringLiteral("recordState"));
        auto* level = window.findChild<QProgressBar*>(QStringLiteral("recordLevel"));
        auto* image = window.findChild<CurveImage*>(QStringLiteral("recordPicture"));
        auto* play = window.findChild<QPushButton*>(QStringLiteral("recordPlay"));
        auto* repeat = window.findChild<QCheckBox*>(QStringLiteral("recordRepeat"));
        auto* cut = window.findChild<QLabel*>(QStringLiteral("recordTrimmed"));
        auto* withoutSilenceCheckBox = window.findChild<QCheckBox*>(QStringLiteral("recordTrimSilence"));
        auto* normal = window.findChild<QCheckBox*>(QStringLiteral("recordNormalize"));
        auto* saveAs = window.findChild<QPushButton*>(QStringLiteral("recordSaveAs"));
        auto* save = window.findChild<QPushButton*>(QStringLiteral("recordSave"));
        auto* hint = window.findChild<QLabel*>(QStringLiteral("recordHint"));
        for (QObject* part : std::initializer_list<QObject*>{choice, record, stop, status, level, image, play, repeat, cut,
                                                              withoutSilenceCheckBox, normal, saveAs, save, hint})
            REQUIRE(part != nullptr);
        CHECK(window.windowTitle() == QStringLiteral("Record sample"));
        // since stage 17 (M2b a): no name field any more, at the bottom Cancel, Save as..., Save
        CHECK(window.findChild<QLineEdit*>(QStringLiteral("recordName")) == nullptr);
        CHECK(saveAs->text() == QStringLiteral("Save as..."));
        CHECK(save->text() == QStringLiteral("Save"));

        // --- without an engine: nothing works, and the line says so
        CHECK_FALSE(record->isEnabled());
        CHECK_FALSE(play->isEnabled());
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(saveAs->isEnabled());
        CHECK(status->text() == QStringLiteral("No audio engine — recording is not available"));
        CHECK_FALSE(window.startRecording());

        // --- with an engine: the inputs; the default is selected, the loopback is labelled
        window.setEngine(&engine);
        window.begin();
        REQUIRE(choice->count() == 3);
        CHECK(choice->currentText() == QStringLiteral("Default"));
        CHECK(choice->itemText(2) == QStringLiteral("Lautsprecher — what the computer plays"));
        CHECK(record->isEnabled());
        CHECK_FALSE(stop->isEnabled());
        CHECK(status->text() == QStringLiteral("Press Record — up to 30 s"));
        CHECK(window.suggestedTitle() == QStringLiteral("Recording"));
        CHECK(window.origin() == RecordingWindow::Origin::Recording);
        CHECK_FALSE(saveAs->isEnabled());  // nothing recorded yet
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(window.changed());
        CHECK(hint->isHidden());
        CHECK(image->outsideGray());
        CHECK(image->mirrored());

        // --- Record: from the selected input, 48000 Hz, at most 30 seconds
        choice->setCurrentIndex(1);
        Q_EMIT choice->activated(1);
        record->click();
        CHECK(window.isRecording());
        CHECK(engine.calls == QStringList{QStringLiteral("start 1 48000 30")});
        CHECK_FALSE(record->isEnabled());
        CHECK(stop->isEnabled());
        CHECK_FALSE(choice->isEnabled());
        CHECK_FALSE(play->isEnabled());
        engine.arrived = 57600;
        engine.level = 0.5f;
        // the timer of the window reads amount and level
        window.bar();
        CHECK(status->text() == QStringLiteral("1.2 s recorded · up to 30 s"));
        CHECK(level->value() > 80);  // -6 dB on a bar from -48 to 0
        CHECK(level->value() < 95);

        // --- Stop: the recording is in the image, the handles at the borders of the tone
        engine.arrived = 96000;
        stop->click();
        CHECK_FALSE(window.isRecording());
        CHECK(engine.calls.last() == QStringLiteral("stop"));
        CHECK(window.frames() == 96000);
        CHECK(window.rate() == 48000);
        CHECK(status->text() == QStringLiteral("2.0 s recorded"));
        CHECK(level->value() == 0);
        CHECK(image->values().size() == 600);
        CHECK(withoutSilenceCheckBox->isChecked());
        CHECK(window.excerpt() == withoutSilence(engine.recording, 48000));
        CHECK(window.excerpt().from == doctest::Approx(14400 - 240).epsilon(0.01));
        CHECK(window.excerpt().to == doctest::Approx(86400 + 1440).epsilon(0.01));
        CHECK(image->grip(CurveImage::HandleFrom) == doctest::Approx(0.1475).epsilon(0.02));
        CHECK(image->grip(CurveImage::HandleTo) == doctest::Approx(0.915).epsilon(0.01));
        CHECK(image->grip(CurveImage::HandleStart) < 0.0);
        CHECK(cut->text().startsWith(QStringLiteral("Trimmed: 0.")));
        CHECK(cut->text().contains(QStringLiteral(" s to 1.83 s · 1.5")));
        CHECK_FALSE(hint->isHidden());
        CHECK(play->isEnabled());
        // a fresh recording has no name yet: only Save as...
        CHECK(saveAs->isEnabled());
        CHECK_FALSE(save->isEnabled());
        CHECK(save->toolTip() == QStringLiteral("A new recording has no name yet — use Save as..."));
        CHECK(window.fresh());
        CHECK(window.changed());
        CHECK(window.save().isEmpty());
        CHECK(record->isEnabled());

        // --- dragging the handles: the start to the right, the end to the left; they do not cross
        image->resize(500, 120);
        drag(*image, QPoint(image->xOf(image->grip(CurveImage::HandleFrom)), 50), QPoint(image->xOf(0.5), 50));
        CHECK(window.excerpt().from == doctest::Approx(48000).epsilon(0.01));
        drag(*image, QPoint(image->xOf(image->grip(CurveImage::HandleTo)), 50), QPoint(image->xOf(0.75), 50));
        CHECK(window.excerpt().to == doctest::Approx(72000).epsilon(0.01));
        drag(*image, QPoint(image->xOf(image->grip(CurveImage::HandleTo)), 50), QPoint(image->xOf(0.1), 50));
        CHECK(window.excerpt().to == window.excerpt().from + 480);  // not shorter than 10 ms
        window.setExcerpt({48000, 72000});
        CHECK(cut->text() == QStringLiteral("Trimmed: 1.00 s to 1.50 s · 0.50 s"));

        // --- Trim silence off: the whole recording; on again: the borders of the tone
        withoutSilenceCheckBox->setChecked(false);
        CHECK(window.excerpt() == Excerpt{0, 96000});
        withoutSilenceCheckBox->setChecked(true);
        CHECK(window.excerpt() == withoutSilence(engine.recording, 48000));
        window.setExcerpt({-5, 99999999});
        CHECK(window.excerpt() == Excerpt{0, 96000});  // clamped

        // --- what would be saved: the excerpt; Normalize raises it
        window.setExcerpt({48000, 72000});
        CHECK(window.result() == cutOut(engine.recording, 48000, {48000, 72000}, false));
        normal->setChecked(true);
        CHECK(peakOf(window.result()) == doctest::Approx(0.9f).epsilon(0.001));
        normal->setChecked(false);

        // --- a new recording replaces the old one
        engine.recording = probe(0.2f);
        REQUIRE(window.startRecording());
        CHECK_FALSE(play->isEnabled());
        engine.arrived = 96000;
        engine.running = false;  // the maximum length is reached: the engine stops by itself
        window.bar();
        CHECK_FALSE(window.isRecording());
        CHECK(peakOf(window.result()) == doctest::Approx(0.2f).epsilon(0.01));

        // --- the input cannot be opened, or nothing arrives: the line says so
        engine.opens = false;
        CHECK_FALSE(window.startRecording());
        CHECK(status->text().startsWith(QStringLiteral("Could not open this input.")));
        CHECK_FALSE(window.isRecording());
        CHECK(window.frames() == 96000);  // the previous recording stays
        engine.opens = true;
        REQUIRE(window.startRecording());
        engine.arrived = 0;
        REQUIRE(window.stopRecording());
        CHECK(status->text() == QStringLiteral("Nothing arrived from this input."));
        CHECK(window.frames() == 96000);
        CHECK_FALSE(window.stopRecording());  // none is running any more

        // --- the selected input is remembered
        RecordingWindow second;
        second.setEngine(&engine);
        second.begin();
        CHECK(second.findChild<QComboBox*>(QStringLiteral("recordInput"))->currentText() == QStringLiteral("Microphone Array"));

        // --- without an input
        RecordingEngine empty;
        RecordingWindow third;
        third.setEngine(&empty);
        third.begin();
        CHECK(third.findChild<QLabel*>(QStringLiteral("recordState"))->text() == QStringLiteral("No input found"));
        CHECK_FALSE(third.findChild<QPushButton*>(QStringLiteral("recordStart"))->isEnabled());
        CHECK_FALSE(third.startRecording());
    }

    TEST_CASE("Loop Record sample: Play and Repeat — the excerpt follows the handles; Save as stores the sample")
    {
        Environment u;
        RecordingEngine engine;
        engine.inputs = {input(0, QStringLiteral("Default"), true)};
        const std::vector<float> recording = probe();

        RecordingWindow window;
        window.setEngine(&engine);
        window.begin();
        QStringList saved;
        std::vector<double> fromFront;
        QObject::connect(&window, &RecordingWindow::saved, &window, [&](const QString& soundRef, double ms) {
            saved << soundRef;
            fromFront.push_back(ms);
        });
        auto* play = window.findChild<QPushButton*>(QStringLiteral("recordPlay"));
        auto* repeat = window.findChild<QCheckBox*>(QStringLiteral("recordRepeat"));
        auto* image = window.findChild<CurveImage*>(QStringLiteral("recordPicture"));

        CHECK_FALSE(window.play());  // nothing recorded
        CHECK(window.save().isEmpty());
        CHECK(window.saveAs(QStringLiteral("Leer")).isEmpty());
        window.setRecording(recording, 48000);
        window.setExcerpt({24000, 28800});

        // --- Play: a mixer with the source, it is running; at the end the window stops by itself
        play->click();
        REQUIRE(window.isPlaying());
        CHECK(engine.log == QStringList{QStringLiteral("mixer"), QStringLiteral("add generator"), QStringLiteral("run <generator>")});
        REQUIRE(engine.generator == &window.source());
        CHECK(play->isChecked());
        CHECK(play->text() == QStringLiteral("■ Stop playing"));
        std::vector<float> out(2 * 2400);
        engine.generator->render(out.data(), 2400);
        CHECK(peakOf(out) > 0.3f);
        window.bar();
        CHECK(image->pointer() == doctest::Approx(26400.0 / 96000.0).epsilon(0.01));  // the blue line
        engine.generator->render(out.data(), 2400);
        engine.generator->render(out.data(), 2400);
        CHECK(window.source().done());
        window.bar();
        CHECK_FALSE(window.isPlaying());
        CHECK(engine.log.last() == QStringLiteral("free mixer"));
        CHECK_FALSE(play->isChecked());
        CHECK(play->text() == QStringLiteral("▶ Play"));
        CHECK(image->pointer() < 0.0);

        // --- Repeat: it does not stop by itself, and the excerpt follows a dragged handle
        repeat->setChecked(true);
        REQUIRE(window.play());
        for (int i = 0; i < 6; ++i) engine.generator->render(out.data(), 2400);
        window.bar();
        CHECK(window.isPlaying());
        image->resize(500, 120);
        window.setExcerpt({48000, 52800});
        engine.generator->render(out.data(), 2400);
        CHECK(window.source().position() >= 48000);
        CHECK(window.source().position() <= 52800);
        // Play pressed once more: Stop
        play->click();
        CHECK_FALSE(window.isPlaying());
        // nothing is played during a recording
        REQUIRE(window.play());
        REQUIRE(window.startRecording());
        CHECK_FALSE(window.isPlaying());
        CHECK_FALSE(window.play());
        engine.recording = recording;
        engine.arrived = 96000;
        REQUIRE(window.stopRecording());

        // --- the dialog of Save as...: the name and the file it becomes
        bool possible = false;
        CHECK(RecordingWindow::fileLine(QStringLiteral("Table Knock"), &possible) == QStringLiteral("File: My files · samples · table_knock.wav"));
        CHECK(possible);
        CHECK(RecordingWindow::fileLine(QStringLiteral("???"), &possible) == QStringLiteral("Type a name with letters or digits"));
        CHECK_FALSE(possible);
        CHECK(window.saveAs(QStringLiteral("???")).isEmpty());

        // --- Save as...: the excerpt is stored as WAV with the own samples, the window reports it
        window.setExcerpt({24000, 28800});
        REQUIRE(window.play());
        CHECK(window.saveAs(QStringLiteral("Table Knock")) == QStringLiteral("user:table_knock"));
        CHECK_FALSE(window.isPlaying());  // the preview stops
        CHECK(saved == QStringList{QStringLiteral("user:table_knock")});
        CHECK(fromFront == std::vector<double>{-1.0});  // a recording: no onset to move along
        const QString filePath = QDir(u.folder).filePath(QStringLiteral("table_knock.wav"));
        REQUIRE(QFileInfo::exists(filePath));
        CHECK(QFileInfo(filePath).size() == 44 + 4 * 4800);  // 0,1 s Stereo in 16 Bit
        CHECK(ownSamples() == QStringList{QStringLiteral("user:table_knock")});

        // --- the next time: a new suggestion; Save as... does not accept the taken name (M2 b)
        window.begin();
        CHECK(window.frames() == 0);
        CHECK(window.suggestedTitle() == QStringLiteral("Recording"));
        CHECK(RecordingWindow::fileLine(QStringLiteral("table knock"), &possible) ==
              QStringLiteral("My samples already holds table_knock.wav — choose another name"));
        CHECK_FALSE(possible);
        window.setRecording(recording, 48000);
        CHECK(window.saveAs(QStringLiteral("table knock")).isEmpty());
        CHECK(QFileInfo(filePath).size() == 44 + 4 * 4800);  // untouched
        CHECK(saved.size() == 1);
        window.begin();

        if (const QString target = qEnvironmentVariable("LUMIVIZ_RECORD_SAMPLE_IMAGE"); !target.isEmpty())
        {
            // as in the sketch: a recording that fades away, trimmed, with the blue line
            RecordingEngine forImage;
            forImage.inputs = {input(0, QStringLiteral("Microphone (USB Audio)"), true)};
            RecordingWindow shown;
            shown.setEngine(&forImage);
            shown.begin();
            std::vector<float> sound(2 * 153600, 0.0f);  // 3.2 seconds
            for (std::size_t t = 22000; t < 153600; ++t)
            {
                const double since = static_cast<double>(t - 22000);
                sound[2 * t] = sound[2 * t + 1] = static_cast<float>(0.7 * std::sin(2.0 * kPi * 180.0 * since / 48000.0) *
                                                                     std::exp(-since / 22000.0) * std::min(1.0, since / 300.0));
            }
            shown.setRecording(std::move(sound), 48000);
            shown.setRepeat(true);
            REQUIRE(shown.play());
            std::vector<float> muted(2 * 30000);
            forImage.generator->render(muted.data(), 30000);
            shown.bar();
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.show();  // the layout is only settled after showing; nothing appears on the screen
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
            shown.stop();
            (void)shown.saveAs(QStringLiteral("Door slam"));  // otherwise closing asks for confirmation
        }
    }

    TEST_CASE("Loop Edit sample: open an existing sample — Save replaces your own; kit and file are read-only")
    {
        Environment u;
        QTemporaryDir instruments;
        REQUIRE(instruments.isValid());
        setOwnInstrumentFolderForTests(instruments.path());
        RecordingEngine engine;
        engine.inputs = {input(0, QStringLiteral("Default"), true)};
        const std::vector<float> sound = probe();

        RecordingWindow window;
        window.setEngine(&engine);
        QStringList saved;
        std::vector<double> fromFront;
        QObject::connect(&window, &RecordingWindow::saved, &window, [&](const QString& soundRef, double ms) {
            saved << soundRef;
            fromFront.push_back(ms);
        });
        auto* status = window.findChild<QLabel*>(QStringLiteral("recordState"));
        auto* image = window.findChild<CurveImage*>(QStringLiteral("recordPicture"));
        auto* withoutSilenceCheckBox = window.findChild<QCheckBox*>(QStringLiteral("recordTrimSilence"));
        auto* normal = window.findChild<QCheckBox*>(QStringLiteral("recordNormalize"));
        auto* record = window.findChild<QPushButton*>(QStringLiteral("recordStart"));
        auto* saveAs = window.findChild<QPushButton*>(QStringLiteral("recordSaveAs"));
        auto* save = window.findChild<QPushButton*>(QStringLiteral("recordSave"));

        // an own sample, as Save as... stores it
        REQUIRE(saveRecording(sound, 48000, QStringLiteral("Table Knock")) == QStringLiteral("user:table_knock"));
        const QString filePath = QDir(u.folder).filePath(QStringLiteral("table_knock.wav"));
        REQUIRE(QFileInfo(filePath).size() == 44 + 4 * 96000);

        SUBCASE("your own sample: the whole in the image; Save replaces it; the cut at the front goes out with it")
        {
            normal->setChecked(true);  // left over from an earlier recording
            window.edit(QStringLiteral("user:table_knock"), sound, 48000);
            CHECK(window.windowTitle() == QStringLiteral("Edit sample – table_knock"));
            CHECK(window.soundRef() == QStringLiteral("user:table_knock"));
            CHECK(window.origin() == RecordingWindow::Origin::Own);
            CHECK_FALSE(window.fresh());
            CHECK(status->text() == QStringLiteral("2.00 s · My samples"));
            // opening changes nothing: no cut, no raising, nothing to lose
            CHECK_FALSE(withoutSilenceCheckBox->isChecked());
            CHECK_FALSE(normal->isChecked());
            CHECK(window.excerpt() == Excerpt{0, 96000});
            CHECK(image->grip(CurveImage::HandleFrom) == doctest::Approx(0.0));
            CHECK(image->grip(CurveImage::HandleTo) == doctest::Approx(1.0));
            CHECK(image->values().size() == 600);
            CHECK_FALSE(window.changed());
            CHECK(window.result() == sound);  // not faded at either end
            CHECK(record->isEnabled());           // Record stays (M4 a)
            CHECK(saveAs->isEnabled());
            CHECK(save->isEnabled());
            CHECK(save->toolTip() == QStringLiteral("Replace table_knock in My samples"));
            CHECK(window.suggestedTitle() == QStringLiteral("table_knock 2"));
            CHECK(window.replacePrompt() == QStringLiteral("Replace table_knock.wav?\nWhat you cut away is gone."));

            // cutting at the front and the back: a fade is applied only where a cut was made
            window.setExcerpt({24000, 96000});
            CHECK(window.changed());
            CHECK(window.fades().front);
            CHECK_FALSE(window.fades().back);
            CHECK(window.result() == cutOut(sound, 48000, {24000, 96000}, false, {true, false}));
            window.setExcerpt({24000, 72000});
            CHECK(window.result() == cutOut(sound, 48000, {24000, 72000}, false));

            // Save: the same ref, the file is shorter, 500 ms are gone at the front
            CHECK(window.save() == QStringLiteral("user:table_knock"));
            CHECK(saved == QStringList{QStringLiteral("user:table_knock")});
            REQUIRE(fromFront.size() == 1);
            CHECK(fromFront[0] == doctest::Approx(500.0));
            CHECK(QFileInfo(filePath).size() == 44 + 4 * 48000);
            CHECK(ownSamples() == QStringList{QStringLiteral("user:table_knock")});
        }

        SUBCASE("Save as... places a copy beside it and the original stays")
        {
            window.edit(QStringLiteral("user:table_knock"), sound, 48000);
            window.setExcerpt({12000, 60000});
            CHECK(window.saveAs(QStringLiteral("table knock")).isEmpty());  // taken
            CHECK(window.saveAs(window.suggestedTitle()) == QStringLiteral("user:table_knock_2"));
            CHECK(saved == QStringList{QStringLiteral("user:table_knock_2")});
            CHECK(fromFront[0] == doctest::Approx(250.0));
            CHECK(QFileInfo(filePath).size() == 44 + 4 * 96000);
            CHECK(QFileInfo(QDir(u.folder).filePath(QStringLiteral("table_knock_2.wav"))).size() == 44 + 4 * 48000);
            // the next suggestion counts on
            window.edit(QStringLiteral("user:table_knock"), sound, 48000);
            CHECK(window.suggestedTitle() == QStringLiteral("table_knock 3"));
        }

        SUBCASE("a sound of the kit and a file at a free place: Save is gray")
        {
            window.edit(QStringLiteral("kit:kick"), sound, 48000);
            CHECK(window.windowTitle() == QStringLiteral("Edit sample – kick"));
            CHECK(window.origin() == RecordingWindow::Origin::Bundled);
            CHECK(status->text() == QStringLiteral("2.00 s · Built-in, read-only"));
            CHECK_FALSE(save->isEnabled());
            CHECK(save->toolTip() == QStringLiteral("Built-in sounds and files stay as they are — use Save as..."));
            CHECK(saveAs->isEnabled());
            CHECK(window.save().isEmpty());
            CHECK(window.suggestedTitle() == QStringLiteral("kick 2"));
            window.setExcerpt({0, 48000});
            CHECK(window.saveAs(QStringLiteral("kick 2")) == QStringLiteral("user:kick_2"));
            CHECK(fromFront == std::vector<double>{0.0});

            const QString free = QDir(u.tmp.path()).filePath(QStringLiteral("cello.mp3"));
            window.edit(free, sound, 48000);
            CHECK(window.windowTitle() == QStringLiteral("Edit sample – cello.mp3"));
            CHECK(window.origin() == RecordingWindow::Origin::File);
            CHECK(status->text() == QStringLiteral("2.00 s · File, read-only"));
            CHECK_FALSE(save->isEnabled());
            CHECK(window.suggestedTitle() == QStringLiteral("cello 2"));

            // recorded over a file: the image has nothing to do with it any more
            window.setRecording(probe(0.2f), 48000);
            CHECK(window.soundRef().isEmpty());
            CHECK(window.windowTitle() == QStringLiteral("Record sample"));
            CHECK(withoutSilenceCheckBox->isChecked());
            CHECK(window.excerpt() == withoutSilence(probe(0.2f), 48000));
            CHECK(window.suggestedTitle() == QStringLiteral("Recording"));
            CHECK_FALSE(save->isEnabled());
        }

        SUBCASE("recorded anew over your own sample: Save writes under the same name")
        {
            window.edit(QStringLiteral("user:table_knock"), sound, 48000);
            engine.recording = probe(0.2f);
            REQUIRE(window.startRecording());
            engine.arrived = 96000;
            REQUIRE(window.stopRecording());
            CHECK(window.soundRef() == QStringLiteral("user:table_knock"));
            CHECK(window.windowTitle() == QStringLiteral("Edit sample – table_knock"));
            CHECK(window.fresh());
            CHECK(status->text() == QStringLiteral("2.0 s recorded"));
            CHECK(withoutSilenceCheckBox->isChecked());
            CHECK(save->isEnabled());
            CHECK(window.replacePrompt() == QStringLiteral("Replace table_knock.wav with the new recording?"));
            CHECK(window.save() == QStringLiteral("user:table_knock"));
            CHECK(fromFront == std::vector<double>{-1.0});  // a different sound
            // after that from the start: Record sample, without a sample
            window.begin();
            CHECK(window.soundRef().isEmpty());
            CHECK(window.windowTitle() == QStringLiteral("Record sample"));
            CHECK(image->values().empty());
        }

        SUBCASE("the confirmation names your own instruments that play the sample")
        {
            const auto place = [](const QString& title, const QString& sample) {
                Instrument instrument;
                instrument.title = title;
                instrument.layers[0].oscillation = Oscillation::Sample;
                instrument.layers[0].sample = sample;
                REQUIRE(saveOwn(instrument, ownName(title)));
            };
            place(QStringLiteral("Table Kit"), QStringLiteral("user:table_knock"));
            place(QStringLiteral("Other"), QStringLiteral("user:something_else"));
            CHECK(ownInstrumentsWithSample(QStringLiteral("user:table_knock")) == QStringList{QStringLiteral("Table Kit")});
            CHECK(ownInstrumentsWithSample(QString()).isEmpty());
            window.edit(QStringLiteral("user:table_knock"), sound, 48000);
            CHECK(window.replacePrompt() ==
                  QStringLiteral("Replace table_knock.wav?\nWhat you cut away is gone.\nUsed by: Table Kit — they will play the new version."));
            place(QStringLiteral("Knock Bass"), QStringLiteral("user:table_knock"));
            place(QStringLiteral("Alpha"), QStringLiteral("user:table_knock"));
            place(QStringLiteral("Zed"), QStringLiteral("user:table_knock"));
            place(QStringLiteral("Yak"), QStringLiteral("user:table_knock"));
            CHECK(window.replacePrompt().endsWith(
                QStringLiteral("Used by: Alpha, Knock Bass, Table Kit and 2 more — they will play the new version.")));
        }

        if (const QString target = qEnvironmentVariable("LUMIVIZ_EDIT_SAMPLE_IMAGE"); !target.isEmpty())
        {
            // two images: an own sample, trimmed — and (with _kit) a sound of the kit
            for (const bool kit : {false, true})
            {
                RecordingWindow shown;
                shown.setEngine(&engine);
                std::vector<float> strike(2 * 40320, 0.0f);  // 0.84 seconds
                for (std::size_t t = 3800; t < 40320; ++t)
                {
                    const double since = static_cast<double>(t - 3800);
                    strike[2 * t] = strike[2 * t + 1] =
                        static_cast<float>(0.7 * std::sin(2.0 * kPi * 140.0 * since / 48000.0) * std::exp(-since / 6000.0));
                }
                shown.edit(kit ? QStringLiteral("kit:kick") : QStringLiteral("user:table_knock"), std::move(strike), 48000);
                shown.setExcerpt({kit ? 0 : 3800, 31700});
                shown.setAttribute(Qt::WA_DontShowOnScreen);
                shown.show();
                QCoreApplication::processEvents();
                QString file = target;
                if (kit) file.replace(QStringLiteral(".png"), QStringLiteral("_kit.png"));
                CHECK(shown.grab().save(file));
                shown.setExcerpt({0, 40320});  // otherwise closing asks for confirmation
            }
        }
        window.setEngine(nullptr);
        setOwnInstrumentFolderForTests(QString());
    }
}
