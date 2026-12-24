/**
 ****************************************************************************************
 * @file   test_LoopPegelFenster.cpp
 * @brief  Loop: der Pegel im Creator und im Fenster Instruments (Match level, Messung auf einem Thread)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Die Messung selbst und die mitgelieferten Instrumente prueft `test_LoopPegel.cpp` (ReferenceTests);
 * bis S304 (TA1 a) standen diese Faelle dort.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "AudioCore/Loudness.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/PedalPlan.hpp"
#include "loop/Level.hpp"
#include "UI/widgets/OperationHelp.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QEventLoop>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QTreeWidget>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <vector>

using namespace lumi::loop;

namespace
{

constexpr int kRate = 44100;

}  // namespace

TEST_SUITE("LoopLevelWindow")
{
    // Stufe 27f (S139, Entscheid Patrik LL14 a): Match level im Creator und im Fenster Instruments —
    // eigene Instrumente in einem Wegwerf-Ordner, die Rueckfrage ueber `setzeDialogBeobachterFuerTests`
    TEST_CASE("Loop level 27f: Match in the Creator; the confirmation when saving; the marker in the window Instruments")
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
            ~Restore()
            {
                setOwnInstrumentFolderForTests(QString());
                lumi::ui::setDialogObserverForTests({});
            }
        } back;

        // --- die Abweichung: ein Instrument doppelt so laut liegt 6,02 dB ueber dem Bezug
        Instrument organ = *findInstrument(QStringLiteral("organ"));
        REQUIRE(distanceToReference(organ, kRate).has_value());
        CHECK(std::abs(*distanceToReference(organ, kRate)) <= 0.05);  // mitgeliefert: auf dem Bezug
        Instrument loudness = organ;
        loudness.loudness = organ.loudness * 2.0;
        CHECK(*distanceToReference(loudness, kRate) == doctest::Approx(20.0 * std::log10(2.0)).epsilon(0.01));
        CHECK(*volumeAtReference(loudness, kRate) == doctest::Approx(organ.loudness).epsilon(0.001));
        CHECK_FALSE(distanceToReference(*findInstrument(QStringLiteral("drum_kick")), kRate).has_value());

        // --- im Creator: die Anzeige, Match
        InstrumentCreator creator;  // nicht gezeigt
        creator.openInstrument(loudness);
        auto* row = creator.findChild<QLabel*>(QStringLiteral("creatorLoudness"));
        auto* match = creator.findChild<QPushButton*>(QStringLiteral("creatorMatch"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        auto* saveAs = creator.findChild<QPushButton*>(QStringLiteral("creatorSaveAs"));
        REQUIRE(row != nullptr);
        REQUIRE(match != nullptr);
        REQUIRE(save != nullptr);
        REQUIRE(saveAs != nullptr);
        creator.measureDistance();
        REQUIRE(creator.distance().has_value());
        CHECK(*creator.distance() == doctest::Approx(6.02).epsilon(0.01));
        CHECK(row->text() == QStringLiteral("6.0 dB louder than the other instruments"));
        CHECK(match->isEnabled());
        match->click();
        CHECK(std::abs(*creator.distance()) <= 0.05);
        CHECK(creator.instrument().loudness == doctest::Approx(organ.loudness).epsilon(0.001));
        CHECK(row->text() == QStringLiteral("as loud as the other instruments"));
        CHECK_FALSE(match->isEnabled());
        // ueber 1 geht es auch (LL6 a): ein leises wird angehoben
        creator.change([](Instrument& i) { i.loudness = 0.05; });
        creator.measureDistance();
        CHECK(row->text().endsWith(QStringLiteral("dB quieter than the other instruments")));
        REQUIRE(creator.match());
        CHECK(std::abs(*creator.distance()) <= 0.05);

        // --- Drums: nicht zu messen, sie folgen den Kits
        creator.openInstrument(*findInstrument(QStringLiteral("drum_kick")));
        creator.measureDistance();
        CHECK_FALSE(creator.distance().has_value());
        CHECK(row->text() == QStringLiteral("Drums follow the kits"));
        CHECK_FALSE(match->isEnabled());

        // --- beim Speichern: weicht es ab, fragt der Creator — Save as it is, Match and save, Cancel
        QString response;
        int prompts = 0;
        QString askText;
        lumi::ui::setDialogObserverForTests([&](QDialog& d) {
            if (d.objectName() == QStringLiteral("creatorLevelQuestion"))
            {
                ++prompts;
                auto& box = dynamic_cast<QMessageBox&>(d);
                askText = box.text();
                // leer = abbrechen (ein leerer Name faende mit findChild jeden Knopf)
                if (response.isEmpty())
                    box.button(QMessageBox::Cancel)->click();
                else if (auto* button = d.findChild<QPushButton*>(response))
                    button->click();
                return static_cast<int>(QDialog::Accepted);
            }
            // der Name der eigenen Kopie: der Vorschlag
            if (auto* saveButton = d.findChildren<QPushButton*>().isEmpty() ? nullptr : d.findChildren<QPushButton*>().last())
                saveButton->click();
            return static_cast<int>(QDialog::Accepted);
        });
        Instrument ownLoudness = loudness;
        ownLoudness.title = QStringLiteral("Loud Organ");
        REQUIRE(saveOwn(ownLoudness, QStringLiteral("loud_organ")));
        Instrument own;
        REQUIRE(holeInstrument(QStringLiteral("user:loud_organ"), own));
        creator.openInstrument(own);
        creator.change([](Instrument& i) { i.description = QStringLiteral("loud"); });
        // abbrechen: nichts geschrieben
        response.clear();
        save->click();
        CHECK(prompts == 1);
        CHECK(askText == QStringLiteral("Loud Organ is 6.0 dB louder than the other instruments. Match its level before saving?"));
        CHECK(creator.changed());
        // so lassen: geschrieben, wie es ist
        response = QStringLiteral("creatorLevelKeep");
        save->click();
        CHECK(prompts == 2);
        CHECK_FALSE(creator.changed());
        REQUIRE(holeInstrument(QStringLiteral("user:loud_organ"), own));
        CHECK(own.loudness == doctest::Approx(loudness.loudness));
        // im Fenster Instruments: die Marke bei diesem eigenen
        {
            InstrumentPalette window;
            window.reread();
            window.waitForDistances();  // gemessen wird auf einem Thread (IP1 a)
            REQUIRE(window.distanceOf(QStringLiteral("user:loud_organ")).has_value());
            CHECK(*window.distanceOf(QStringLiteral("user:loud_organ")) == doctest::Approx(6.02).epsilon(0.01));
            CHECK_FALSE(window.distanceOf(QStringLiteral("organ")).has_value());  // mitgeliefert: keine
            const auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
            REQUIRE(tree != nullptr);
            const auto matches = tree->findItems(QStringLiteral("Loud Organ"), Qt::MatchExactly | Qt::MatchRecursive, 0);
            REQUIRE_FALSE(matches.isEmpty());
            CHECK(matches.front()->text(1) == QStringLiteral("+6.0 dB"));
            CHECK(matches.front()->text(0) == QStringLiteral("Loud Organ"));  // der Name bleibt, wie er ist
            if (const QString image = qEnvironmentVariable("LUMIVIZ_MATCH_LEVEL_BILD"); !image.isEmpty())
            {
                window.resize(330, 560);
                (void)window.select(QStringLiteral("user:loud_organ"));
                CHECK(window.grab().save(image + QStringLiteral(".instruments.png")));
            }
        }
        // angleichen und speichern: auf dem Bezug; danach fragt Save nicht mehr
        creator.change([](Instrument& i) { i.description = QStringLiteral("matched"); });
        response = QStringLiteral("creatorLevelMatchSave");
        save->click();
        CHECK(prompts == 3);
        CHECK_FALSE(creator.changed());
        REQUIRE(holeInstrument(QStringLiteral("user:loud_organ"), own));
        CHECK(own.loudness == doctest::Approx(organ.loudness).epsilon(0.001));
        creator.change([](Instrument& i) { i.description = QStringLiteral("again"); });
        save->click();
        CHECK(prompts == 3);
        CHECK_FALSE(creator.changed());
        {
            InstrumentPalette window;
            window.reread();
            window.waitForDistances();
            CHECK_FALSE(window.distanceOf(QStringLiteral("user:loud_organ")).has_value());
        }
        // Save as... fragt ebenso (der Knopf ruft frageNachPegel vor dem Namen; der Name-Dialog
        // laeuft ueber exec und wird hier nicht geoeffnet)
        creator.change([](Instrument& i) { i.loudness *= 4.0; });
        response = QStringLiteral("creatorLevelKeep");
        CHECK(creator.askForLevel());
        CHECK(prompts == 4);
        response.clear();
        CHECK_FALSE(creator.askForLevel());  // abgebrochen
        CHECK(saveAs->isEnabled());

        if (const QString image = qEnvironmentVariable("LUMIVIZ_MATCH_LEVEL_BILD"); !image.isEmpty())
        {
            creator.resize(1500, 1020);
            creator.measureDistance();
            CHECK(creator.grab().save(image));
        }
    }

    TEST_CASE("Loop level IP1: the window Instruments measures on a thread and remembers the values")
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

        Instrument loudness = *findInstrument(QStringLiteral("organ"));
        loudness.loudness *= 2.0;  // 6,02 dB ueber dem Bezug
        loudness.title = QStringLiteral("Loud Organ");
        REQUIRE(saveOwn(loudness, QStringLiteral("loud_organ")));
        forgetRememberedDistances();
        const int previous = measuredDistanceCount();
        const QString soundRef = QStringLiteral("user:loud_organ");

        // gebaut: gelesen, nichts gemessen
        InstrumentPalette window;
        CHECK_FALSE(window.isStillMeasuring());
        CHECK(measuredDistanceCount() == previous);

        // gezeigt bzw. neu gelesen: die Oberflaeche kommt sofort zurueck, der Wert noch nicht
        window.reread();
        CHECK(window.isStillMeasuring());
        CHECK_FALSE(window.distanceOf(soundRef).has_value());
        const auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(tree != nullptr);
        const auto row = [tree] {
            const auto matches = tree->findItems(QStringLiteral("Loud Organ"), Qt::MatchExactly | Qt::MatchRecursive, 0);
            return matches.isEmpty() ? nullptr : matches.front();
        };
        REQUIRE(row() != nullptr);
        CHECK(row()->text(1).isEmpty());

        // der Takt des Fensters sammelt das Ergebnis ein, die Spalte fuellt sich
        for (int round = 0; round < 600 && window.isStillMeasuring(); ++round)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(50);
        }
        REQUIRE_FALSE(window.isStillMeasuring());
        REQUIRE(window.distanceOf(soundRef).has_value());
        CHECK(*window.distanceOf(soundRef) == doctest::Approx(6.02).epsilon(0.01));
        CHECK(row()->text(1) == QStringLiteral("+6.0 dB"));
        CHECK(measuredDistanceCount() == previous + 1);

        // ein zweites Fenster: gemerkt, sofort da, nicht noch einmal gemessen
        {
            InstrumentPalette second;
            second.reread();
            CHECK_FALSE(second.isStillMeasuring());
            REQUIRE(second.distanceOf(soundRef).has_value());
            CHECK(*second.distanceOf(soundRef) == doctest::Approx(6.02).epsilon(0.01));
            CHECK(measuredDistanceCount() == previous + 1);
        }

        // geaendert: ein neuer Abdruck, also neu gemessen
        loudness.loudness *= 2.0;  // 12,04 dB
        REQUIRE(saveOwn(loudness, QStringLiteral("loud_organ")));
        window.reread();
        CHECK(window.isStillMeasuring());
        window.waitForDistances();
        REQUIRE(window.distanceOf(soundRef).has_value());
        CHECK(*window.distanceOf(soundRef) == doctest::Approx(12.04).epsilon(0.01));
        CHECK(measuredDistanceCount() == previous + 2);

        // laeuft noch eine Messung, wenn das Fenster stirbt, bricht es sie ab und wartet
        loudness.loudness *= 1.5;  // ein Wert, der noch nicht gemerkt ist
        REQUIRE(saveOwn(loudness, QStringLiteral("loud_organ")));
        {
            InstrumentPalette brief;
            brief.reread();
            CHECK(brief.isStillMeasuring());
        }
        forgetRememberedDistances();
    }

    TEST_CASE("Loop level CR1: after a change the Creator measures on a thread and remembers the values")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        const Instrument organ = *findInstrument(QStringLiteral("organ"));
        Instrument loudness = organ;
        loudness.loudness *= 2.0;  // 6,02 dB ueber dem Bezug
        forgetRememberedDistances();
        const int previous = measuredDistanceCount();

        InstrumentCreator creator;  // nicht gezeigt
        creator.openInstrument(loudness);
        const auto* row = creator.findChild<QLabel*>(QStringLiteral("creatorLoudness"));
        const auto* match = creator.findChild<QPushButton*>(QStringLiteral("creatorMatch"));
        REQUIRE(row != nullptr);
        REQUIRE(match != nullptr);

        // was der Takt tut: nicht gemerkt, also auf dem Thread — die Oberflaeche kommt sofort zurueck
        creator.startMeasurement();
        CHECK(creator.isStillMeasuring());
        CHECK_FALSE(creator.distance().has_value());
        CHECK(row->text() == QStringLiteral("Measuring loudness..."));
        CHECK_FALSE(match->isEnabled());
        // der Takt des Creators sammelt das Ergebnis ein
        for (int round = 0; round < 600 && creator.isStillMeasuring(); ++round)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(50);
        }
        REQUIRE_FALSE(creator.isStillMeasuring());
        REQUIRE(creator.distance().has_value());
        CHECK(*creator.distance() == doctest::Approx(6.02).epsilon(0.01));
        CHECK(row->text() == QStringLiteral("6.0 dB louder than the other instruments"));
        CHECK(match->isEnabled());
        CHECK(measuredDistanceCount() == previous + 1);

        // gemerkt: ein zweiter Creator mit demselben Instrument zeigt es sofort, misst nicht noch einmal
        {
            InstrumentCreator second;
            second.openInstrument(loudness);
            second.startMeasurement();
            CHECK_FALSE(second.isStillMeasuring());
            REQUIRE(second.distance().has_value());
            CHECK(*second.distance() == doctest::Approx(6.02).epsilon(0.01));
            CHECK(measuredDistanceCount() == previous + 1);
        }

        // waehrend der Messung geaendert: das Ergebnis gilt nicht mehr, gemessen wird das Instrument, wie es jetzt ist
        creator.change([](Instrument& i) { i.loudness *= 0.75; });  // ein Wert, der noch nicht gemerkt ist
        creator.startMeasurement();
        CHECK(creator.isStillMeasuring());
        creator.change([&organ](Instrument& i) { i.loudness = organ.loudness; });  // auf dem Bezug, noch nicht gemerkt
        creator.startMeasurement();  // laeuft schon: wartet auf die erste
        creator.waitForDistance();
        REQUIRE(creator.distance().has_value());
        CHECK(std::abs(*creator.distance()) <= 0.05);
        CHECK(row->text() == QStringLiteral("as loud as the other instruments"));
        CHECK(measuredDistanceCount() == previous + 3);

        // nicht messbar (Drums): ohne Thread
        creator.openInstrument(*findInstrument(QStringLiteral("drum_kick")));
        creator.startMeasurement();
        CHECK_FALSE(creator.isStillMeasuring());
        CHECK_FALSE(creator.distance().has_value());
        CHECK(row->text() == QStringLiteral("Drums follow the kits"));

        // laeuft noch eine Messung, wenn der Creator stirbt, wartet er auf sie
        {
            InstrumentCreator brief;
            Instrument fresh = organ;
            fresh.loudness *= 1.25;  // noch nicht gemerkt (1,5 ist es schon: 2 · 0,75 oben)
            brief.openInstrument(fresh);
            brief.startMeasurement();
            CHECK(brief.isStillMeasuring());
        }
        forgetRememberedDistances();
    }
}
