/**
 * @file test_LoopAufnahmeFenster.cpp
 * @brief Loop, Stufe 11b, Schritt 2: das Fenster „Record sample" — aufnehmen,
 *        zuschneiden, in Dauerschleife anhoeren, speichern
 *        (docs/audio/Loop_Konzept.md §4h; Skizze gebilligt, Patrik S115);
 *        seit Stufe 17a auch „Edit sample": ein bestehendes Sample oeffnen,
 *        Save und Save as... (§4k; Entscheide M1 a bis M4 a, Patrik S119)
 *
 * Ohne Ton, ohne Eingang, ohne gezeigtes Fenster: die Engine ist aus Pappe —
 * sie „nimmt auf", was der Test ihr gibt, und reicht die Quelle heraus, die
 * den Ausschnitt spielt. Eigene Samples liegen in einem Wegwerf-Ordner.
 * `LUMIVIZ_RECORD_SAMPLE_BILD=<datei.png>` legt ein Bild des Fensters ab,
 * `LUMIVIZ_EDIT_SAMPLE_BILD=<datei.png>` zwei vom Bearbeiten (das zweite mit
 * `_kit`: ein Klang des Kits). Die Dialoge selbst werden nicht gezeigt.
 */

#include <doctest.h>

#include "FakeRecording.hpp"
#include "loop/Recording.hpp"
#include "loop/RecordingWindow.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"  // KurvenBild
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

/// 0,3 s Stille, 1,5 s Ton, 0,2 s Stille — zwei Sekunden in 48000; rechts halb so laut.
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

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void drag(QWidget& target, QPoint from, QPoint to)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

/// Qt-Anwendung, eigene Einstellungen, eigene Samples in einem Wegwerf-Ordner.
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

        // ohne Daten und vor dem Start: Stille
        std::fill(out.begin(), out.end(), 1.0f);
        source.render(out.data(), 4800);
        CHECK(peakOf(out) == 0.0f);
        CHECK(source.done());

        // 0,1 s mitten im Ton, in derselben Rate: einmal, dann still und fertig
        source.setData(data, 48000, 48000);
        source.setExcerpt({24000, 28800});
        source.start();
        CHECK_FALSE(source.done());
        source.render(out.data(), 4800);
        CHECK(out[0] == 0.0f);                                      // die Blende beginnt bei null
        CHECK(out[2 * 2400] == doctest::Approx((*data)[2 * (24000 + 2400)]));
        CHECK(out[2 * 2400 + 1] == doctest::Approx((*data)[2 * (24000 + 2400) + 1]));  // rechts bleibt rechts
        CHECK(std::abs(out[2 * 4798]) < 0.02f);                     // und endet bei null
        source.render(out.data(), 4800);
        CHECK(peakOf(out) == 0.0f);
        CHECK(source.done());

        // in Dauerschleife: nach dem Ende beginnt der Ausschnitt wieder
        source.setRepeat(true);
        source.start();
        source.render(out.data(), 4800);
        source.render(out.data(), 4800);
        CHECK_FALSE(source.done());
        CHECK(peakOf(out) > 0.3f);
        CHECK(source.position() >= 24000);
        CHECK(source.position() < 28800);

        // der Ausschnitt aendert sich unter dem Spielen: die Quelle folgt im naechsten Block
        source.setExcerpt({48000, 52800});
        source.render(out.data(), 4800);
        CHECK(source.position() >= 48000);
        CHECK(source.position() <= 52800);

        // Normalize beim Anhoeren, und eine andere Ausgaberate: halb so viele Abtastwerte reichen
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

        // ein Ausschnitt ueber die Aufnahme hinaus, oder ohne Inhalt: kein Absturz, Stille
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

        RecordingWindow window;  // nicht gezeigt: kein Fenster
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
        // seit Stufe 17 (M2b a): kein Namensfeld mehr, unten Cancel, Save as..., Save
        CHECK(window.findChild<QLineEdit*>(QStringLiteral("recordName")) == nullptr);
        CHECK(saveAs->text() == QStringLiteral("Save as..."));
        CHECK(save->text() == QStringLiteral("Save"));

        // --- ohne Engine: nichts geht, und die Zeile sagt es
        CHECK_FALSE(record->isEnabled());
        CHECK_FALSE(play->isEnabled());
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(saveAs->isEnabled());
        CHECK(status->text() == QStringLiteral("No audio engine — recording is not available"));
        CHECK_FALSE(window.startRecording());

        // --- mit Engine: die Eingaenge; gewaehlt ist der Standard, der Mitschnitt ist bezeichnet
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
        CHECK_FALSE(saveAs->isEnabled());  // noch nichts aufgenommen
        CHECK_FALSE(save->isEnabled());
        CHECK_FALSE(window.changed());
        CHECK(hint->isHidden());
        CHECK(image->outsideGray());
        CHECK(image->mirrored());

        // --- Record: vom gewaehlten Eingang, 48000 Hz, hoechstens 30 Sekunden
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
        // der Takt des Fensters liest Menge und Pegel
        window.bar();
        CHECK(status->text() == QStringLiteral("1.2 s recorded · up to 30 s"));
        CHECK(level->value() > 80);  // -6 dB auf einer Leiste von -48 bis 0
        CHECK(level->value() < 95);

        // --- Stop: die Aufnahme steht im Bild, die Griffe an den Raendern des Tons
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
        // eine frische Aufnahme hat noch keinen Namen: nur Save as...
        CHECK(saveAs->isEnabled());
        CHECK_FALSE(save->isEnabled());
        CHECK(save->toolTip() == QStringLiteral("A new recording has no name yet — use Save as..."));
        CHECK(window.fresh());
        CHECK(window.changed());
        CHECK(window.save().isEmpty());
        CHECK(record->isEnabled());

        // --- die Griffe ziehen: der Anfang nach rechts, das Ende nach links; sie kreuzen sich nicht
        image->resize(500, 120);
        drag(*image, QPoint(image->xOf(image->grip(CurveImage::HandleFrom)), 50), QPoint(image->xOf(0.5), 50));
        CHECK(window.excerpt().from == doctest::Approx(48000).epsilon(0.01));
        drag(*image, QPoint(image->xOf(image->grip(CurveImage::HandleTo)), 50), QPoint(image->xOf(0.75), 50));
        CHECK(window.excerpt().to == doctest::Approx(72000).epsilon(0.01));
        drag(*image, QPoint(image->xOf(image->grip(CurveImage::HandleTo)), 50), QPoint(image->xOf(0.1), 50));
        CHECK(window.excerpt().to == window.excerpt().from + 480);  // nicht kuerzer als 10 ms
        window.setExcerpt({48000, 72000});
        CHECK(cut->text() == QStringLiteral("Trimmed: 1.00 s to 1.50 s · 0.50 s"));

        // --- Trim silence aus: die ganze Aufnahme; wieder an: die Raender des Tons
        withoutSilenceCheckBox->setChecked(false);
        CHECK(window.excerpt() == Excerpt{0, 96000});
        withoutSilenceCheckBox->setChecked(true);
        CHECK(window.excerpt() == withoutSilence(engine.recording, 48000));
        window.setExcerpt({-5, 99999999});
        CHECK(window.excerpt() == Excerpt{0, 96000});  // begrenzt

        // --- was gespeichert wuerde: der Ausschnitt; Normalize hebt ihn
        window.setExcerpt({48000, 72000});
        CHECK(window.result() == cutOut(engine.recording, 48000, {48000, 72000}, false));
        normal->setChecked(true);
        CHECK(peakOf(window.result()) == doctest::Approx(0.9f).epsilon(0.001));
        normal->setChecked(false);

        // --- eine neue Aufnahme ersetzt die alte
        engine.recording = probe(0.2f);
        REQUIRE(window.startRecording());
        CHECK_FALSE(play->isEnabled());
        engine.arrived = 96000;
        engine.running = false;  // die hoechste Laenge ist erreicht: die Engine hoert von selbst auf
        window.bar();
        CHECK_FALSE(window.isRecording());
        CHECK(peakOf(window.result()) == doctest::Approx(0.2f).epsilon(0.01));

        // --- der Eingang laesst sich nicht oeffnen, oder es kommt nichts: die Zeile sagt es
        engine.opens = false;
        CHECK_FALSE(window.startRecording());
        CHECK(status->text().startsWith(QStringLiteral("Could not open this input.")));
        CHECK_FALSE(window.isRecording());
        CHECK(window.frames() == 96000);  // die vorige Aufnahme bleibt
        engine.opens = true;
        REQUIRE(window.startRecording());
        engine.arrived = 0;
        REQUIRE(window.stopRecording());
        CHECK(status->text() == QStringLiteral("Nothing arrived from this input."));
        CHECK(window.frames() == 96000);
        CHECK_FALSE(window.stopRecording());  // es laeuft keine mehr

        // --- der gewaehlte Eingang ist gemerkt
        RecordingWindow second;
        second.setEngine(&engine);
        second.begin();
        CHECK(second.findChild<QComboBox*>(QStringLiteral("recordInput"))->currentText() == QStringLiteral("Microphone Array"));

        // --- ohne Eingang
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

        CHECK_FALSE(window.play());  // nichts aufgenommen
        CHECK(window.save().isEmpty());
        CHECK(window.saveAs(QStringLiteral("Leer")).isEmpty());
        window.setRecording(recording, 48000);
        window.setExcerpt({24000, 28800});

        // --- Play: ein Mixer mit der Quelle, sie laeuft; am Ende haelt das Fenster von selbst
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
        CHECK(image->pointer() == doctest::Approx(26400.0 / 96000.0).epsilon(0.01));  // die blaue Linie
        engine.generator->render(out.data(), 2400);
        engine.generator->render(out.data(), 2400);
        CHECK(window.source().done());
        window.bar();
        CHECK_FALSE(window.isPlaying());
        CHECK(engine.log.last() == QStringLiteral("free mixer"));
        CHECK_FALSE(play->isChecked());
        CHECK(play->text() == QStringLiteral("▶ Play"));
        CHECK(image->pointer() < 0.0);

        // --- Repeat: es hoert nicht von selbst auf, und der Ausschnitt folgt einem gezogenen Griff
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
        // Play noch einmal gedrueckt: Stop
        play->click();
        CHECK_FALSE(window.isPlaying());
        // waehrend einer Aufnahme wird nicht gespielt
        REQUIRE(window.play());
        REQUIRE(window.startRecording());
        CHECK_FALSE(window.isPlaying());
        CHECK_FALSE(window.play());
        engine.recording = recording;
        engine.arrived = 96000;
        REQUIRE(window.stopRecording());

        // --- der Dialog von Save as...: der Name und die Datei, die daraus wird
        bool possible = false;
        CHECK(RecordingWindow::fileLine(QStringLiteral("Table Knock"), &possible) == QStringLiteral("File: My files · samples · table_knock.wav"));
        CHECK(possible);
        CHECK(RecordingWindow::fileLine(QStringLiteral("???"), &possible) == QStringLiteral("Type a name with letters or digits"));
        CHECK_FALSE(possible);
        CHECK(window.saveAs(QStringLiteral("???")).isEmpty());

        // --- Save as...: der Ausschnitt liegt als WAV bei den eigenen Samples, das Fenster meldet es
        window.setExcerpt({24000, 28800});
        REQUIRE(window.play());
        CHECK(window.saveAs(QStringLiteral("Table Knock")) == QStringLiteral("user:table_knock"));
        CHECK_FALSE(window.isPlaying());  // das Anhoeren haelt
        CHECK(saved == QStringList{QStringLiteral("user:table_knock")});
        CHECK(fromFront == std::vector<double>{-1.0});  // eine Aufnahme: kein Einsatz mitzuziehen
        const QString filePath = QDir(u.folder).filePath(QStringLiteral("table_knock.wav"));
        REQUIRE(QFileInfo::exists(filePath));
        CHECK(QFileInfo(filePath).size() == 44 + 4 * 4800);  // 0,1 s Stereo in 16 Bit
        CHECK(ownSamples() == QStringList{QStringLiteral("user:table_knock")});

        // --- beim naechsten Mal: ein neuer Vorschlag; den vergebenen Namen nimmt Save as... nicht (M2 b)
        window.begin();
        CHECK(window.frames() == 0);
        CHECK(window.suggestedTitle() == QStringLiteral("Recording"));
        CHECK(RecordingWindow::fileLine(QStringLiteral("table knock"), &possible) ==
              QStringLiteral("My samples already holds table_knock.wav — choose another name"));
        CHECK_FALSE(possible);
        window.setRecording(recording, 48000);
        CHECK(window.saveAs(QStringLiteral("table knock")).isEmpty());
        CHECK(QFileInfo(filePath).size() == 44 + 4 * 4800);  // unberuehrt
        CHECK(saved.size() == 1);
        window.begin();

        if (const QString target = qEnvironmentVariable("LUMIVIZ_RECORD_SAMPLE_BILD"); !target.isEmpty())
        {
            // wie in der Skizze: eine Aufnahme, die ausklingt, zugeschnitten, mit der blauen Linie
            RecordingEngine forImage;
            forImage.inputs = {input(0, QStringLiteral("Microphone (USB Audio)"), true)};
            RecordingWindow shown;
            shown.setEngine(&forImage);
            shown.begin();
            std::vector<float> sound(2 * 153600, 0.0f);  // 3,2 Sekunden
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
            shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
            shown.stop();
            (void)shown.saveAs(QStringLiteral("Door slam"));  // sonst fragt das Schliessen nach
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

        // ein eigenes Sample, wie Save as... es ablegt
        REQUIRE(saveRecording(sound, 48000, QStringLiteral("Table Knock")) == QStringLiteral("user:table_knock"));
        const QString filePath = QDir(u.folder).filePath(QStringLiteral("table_knock.wav"));
        REQUIRE(QFileInfo(filePath).size() == 44 + 4 * 96000);

        SUBCASE("your own sample: the whole in the image; Save replaces it; the cut at the front goes out with it")
        {
            normal->setChecked(true);  // von einer Aufnahme davor stehen geblieben
            window.edit(QStringLiteral("user:table_knock"), sound, 48000);
            CHECK(window.windowTitle() == QStringLiteral("Edit sample – table_knock"));
            CHECK(window.soundRef() == QStringLiteral("user:table_knock"));
            CHECK(window.origin() == RecordingWindow::Origin::Own);
            CHECK_FALSE(window.fresh());
            CHECK(status->text() == QStringLiteral("2.00 s · My samples"));
            // oeffnen aendert nichts: kein Schnitt, kein Anheben, nichts zu verlieren
            CHECK_FALSE(withoutSilenceCheckBox->isChecked());
            CHECK_FALSE(normal->isChecked());
            CHECK(window.excerpt() == Excerpt{0, 96000});
            CHECK(image->grip(CurveImage::HandleFrom) == doctest::Approx(0.0));
            CHECK(image->grip(CurveImage::HandleTo) == doctest::Approx(1.0));
            CHECK(image->values().size() == 600);
            CHECK_FALSE(window.changed());
            CHECK(window.result() == sound);  // an keinem Ende geblendet
            CHECK(record->isEnabled());           // Record bleibt (M4 a)
            CHECK(saveAs->isEnabled());
            CHECK(save->isEnabled());
            CHECK(save->toolTip() == QStringLiteral("Replace table_knock in My samples"));
            CHECK(window.suggestedTitle() == QStringLiteral("table_knock 2"));
            CHECK(window.replacePrompt() == QStringLiteral("Replace table_knock.wav?\nWhat you cut away is gone."));

            // vorn und hinten schneiden: geblendet wird nur dort, wo geschnitten ist
            window.setExcerpt({24000, 96000});
            CHECK(window.changed());
            CHECK(window.fades().front);
            CHECK_FALSE(window.fades().back);
            CHECK(window.result() == cutOut(sound, 48000, {24000, 96000}, false, {true, false}));
            window.setExcerpt({24000, 72000});
            CHECK(window.result() == cutOut(sound, 48000, {24000, 72000}, false));

            // Save: dieselbe Nennung, die Datei ist kuerzer, 500 ms sind vorn weg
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
            CHECK(window.saveAs(QStringLiteral("table knock")).isEmpty());  // vergeben
            CHECK(window.saveAs(window.suggestedTitle()) == QStringLiteral("user:table_knock_2"));
            CHECK(saved == QStringList{QStringLiteral("user:table_knock_2")});
            CHECK(fromFront[0] == doctest::Approx(250.0));
            CHECK(QFileInfo(filePath).size() == 44 + 4 * 96000);
            CHECK(QFileInfo(QDir(u.folder).filePath(QStringLiteral("table_knock_2.wav"))).size() == 44 + 4 * 48000);
            // der naechste Vorschlag zaehlt weiter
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

            // ueber einer Datei aufgenommen: mit ihr hat das Bild nichts mehr zu tun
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
            CHECK(fromFront == std::vector<double>{-1.0});  // ein anderer Klang
            // danach von vorn: Record sample, ohne Sample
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

        if (const QString target = qEnvironmentVariable("LUMIVIZ_EDIT_SAMPLE_BILD"); !target.isEmpty())
        {
            // zwei Bilder: ein eigenes Sample, zugeschnitten — und (mit _kit) ein Klang des Kits
            for (const bool kit : {false, true})
            {
                RecordingWindow shown;
                shown.setEngine(&engine);
                std::vector<float> strike(2 * 40320, 0.0f);  // 0,84 Sekunden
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
                shown.setExcerpt({0, 40320});  // sonst fragt das Schliessen nach
            }
        }
        window.setEngine(nullptr);
        setOwnInstrumentFolderForTests(QString());
    }
}
