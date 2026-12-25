/**
 ****************************************************************************************
 * @file   test_LoopLevelWindow.cpp
 * @brief  Loop: the level in the creator and in the window Instruments (Match level, measurement on a thread)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * The measurement itself and the bundled instruments are checked by `test_LoopLevel.cpp` (ReferenceTests);
 * until S304 (TA1 a) these cases were there.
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
    // Stage 27f (S139, decision Patrik LL14 a): Match level in the creator and in the window Instruments;
    // own instruments in a throwaway folder, the confirmation through `setDialogObserverForTests`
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

        // --- the deviation: an instrument twice as loud lies 6.02 dB above the reference
        Instrument organ = *findInstrument(QStringLiteral("organ"));
        REQUIRE(distanceToReference(organ, kRate).has_value());
        CHECK(std::abs(*distanceToReference(organ, kRate)) <= 0.05);  // bundled: on the reference
        Instrument loudness = organ;
        loudness.loudness = organ.loudness * 2.0;
        CHECK(*distanceToReference(loudness, kRate) == doctest::Approx(20.0 * std::log10(2.0)).epsilon(0.01));
        CHECK(*volumeAtReference(loudness, kRate) == doctest::Approx(organ.loudness).epsilon(0.001));
        CHECK_FALSE(distanceToReference(*findInstrument(QStringLiteral("drum_kick")), kRate).has_value());

        // --- in the creator: the display, Match
        InstrumentCreator creator;  // not shown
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
        // above 1 works too (LL6 a): a soft one is raised
        creator.change([](Instrument& i) { i.loudness = 0.05; });
        creator.measureDistance();
        CHECK(row->text().endsWith(QStringLiteral("dB quieter than the other instruments")));
        REQUIRE(creator.match());
        CHECK(std::abs(*creator.distance()) <= 0.05);

        // --- drums: not measurable, they follow the kits
        creator.openInstrument(*findInstrument(QStringLiteral("drum_kick")));
        creator.measureDistance();
        CHECK_FALSE(creator.distance().has_value());
        CHECK(row->text() == QStringLiteral("Drums follow the kits"));
        CHECK_FALSE(match->isEnabled());

        // --- on saving: if it deviates, the creator asks: Save as it is, Match and save, Cancel
        QString response;
        int prompts = 0;
        QString askText;
        lumi::ui::setDialogObserverForTests([&](QDialog& d) {
            if (d.objectName() == QStringLiteral("creatorLevelQuestion"))
            {
                ++prompts;
                auto& box = dynamic_cast<QMessageBox&>(d);
                askText = box.text();
                // empty = cancel (an empty name would find any button with findChild)
                if (response.isEmpty())
                    box.button(QMessageBox::Cancel)->click();
                else if (auto* button = d.findChild<QPushButton*>(response))
                    button->click();
                return static_cast<int>(QDialog::Accepted);
            }
            // the name of the own copy: the suggestion
            if (auto* saveButton = d.findChildren<QPushButton*>().isEmpty() ? nullptr : d.findChildren<QPushButton*>().last())
                saveButton->click();
            return static_cast<int>(QDialog::Accepted);
        });
        Instrument ownLoudness = loudness;
        ownLoudness.title = QStringLiteral("Loud Organ");
        REQUIRE(saveOwn(ownLoudness, QStringLiteral("loud_organ")));
        Instrument own;
        REQUIRE(fetchInstrument(QStringLiteral("user:loud_organ"), own));
        creator.openInstrument(own);
        creator.change([](Instrument& i) { i.description = QStringLiteral("loud"); });
        // cancel: nothing written
        response.clear();
        save->click();
        CHECK(prompts == 1);
        CHECK(askText == QStringLiteral("Loud Organ is 6.0 dB louder than the other instruments. Match its level before saving?"));
        CHECK(creator.changed());
        // leave it: written as it is
        response = QStringLiteral("creatorLevelKeep");
        save->click();
        CHECK(prompts == 2);
        CHECK_FALSE(creator.changed());
        REQUIRE(fetchInstrument(QStringLiteral("user:loud_organ"), own));
        CHECK(own.loudness == doctest::Approx(loudness.loudness));
        // in the window Instruments: the marker at this own one
        {
            InstrumentPalette window;
            window.reread();
            window.waitForDistances();  // the measurement runs on a thread (IP1 a)
            REQUIRE(window.distanceOf(QStringLiteral("user:loud_organ")).has_value());
            CHECK(*window.distanceOf(QStringLiteral("user:loud_organ")) == doctest::Approx(6.02).epsilon(0.01));
            CHECK_FALSE(window.distanceOf(QStringLiteral("organ")).has_value());  // bundled: none
            const auto* tree = window.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
            REQUIRE(tree != nullptr);
            const auto matches = tree->findItems(QStringLiteral("Loud Organ"), Qt::MatchExactly | Qt::MatchRecursive, 0);
            REQUIRE_FALSE(matches.isEmpty());
            CHECK(matches.front()->text(1) == QStringLiteral("+6.0 dB"));
            CHECK(matches.front()->text(0) == QStringLiteral("Loud Organ"));  // the name stays as it is
            if (const QString image = qEnvironmentVariable("LUMIVIZ_MATCH_LEVEL_IMAGE"); !image.isEmpty())
            {
                window.resize(330, 560);
                (void)window.select(QStringLiteral("user:loud_organ"));
                CHECK(window.grab().save(image + QStringLiteral(".instruments.png")));
            }
        }
        // match and save: on the reference; after that Save no longer asks
        creator.change([](Instrument& i) { i.description = QStringLiteral("matched"); });
        response = QStringLiteral("creatorLevelMatchSave");
        save->click();
        CHECK(prompts == 3);
        CHECK_FALSE(creator.changed());
        REQUIRE(fetchInstrument(QStringLiteral("user:loud_organ"), own));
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
        // Save as... asks as well (the button calls askForLevel before the name; the name dialog
        // runs through exec and is not opened here)
        creator.change([](Instrument& i) { i.loudness *= 4.0; });
        response = QStringLiteral("creatorLevelKeep");
        CHECK(creator.askForLevel());
        CHECK(prompts == 4);
        response.clear();
        CHECK_FALSE(creator.askForLevel());  // cancelled
        CHECK(saveAs->isEnabled());

        if (const QString image = qEnvironmentVariable("LUMIVIZ_MATCH_LEVEL_IMAGE"); !image.isEmpty())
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
        loudness.loudness *= 2.0;  // 6.02 dB above the reference
        loudness.title = QStringLiteral("Loud Organ");
        REQUIRE(saveOwn(loudness, QStringLiteral("loud_organ")));
        forgetRememberedDistances();
        const int previous = measuredDistanceCount();
        const QString soundRef = QStringLiteral("user:loud_organ");

        // built: read, nothing measured
        InstrumentPalette window;
        CHECK_FALSE(window.isStillMeasuring());
        CHECK(measuredDistanceCount() == previous);

        // shown or reread: the interface returns at once, the value is not there yet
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

        // the window's timer collects the result, the column fills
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

        // a second window: remembered, there at once, not measured again
        {
            InstrumentPalette second;
            second.reread();
            CHECK_FALSE(second.isStillMeasuring());
            REQUIRE(second.distanceOf(soundRef).has_value());
            CHECK(*second.distanceOf(soundRef) == doctest::Approx(6.02).epsilon(0.01));
            CHECK(measuredDistanceCount() == previous + 1);
        }

        // changed: a new fingerprint, hence measured again
        loudness.loudness *= 2.0;  // 12,04 dB
        REQUIRE(saveOwn(loudness, QStringLiteral("loud_organ")));
        window.reread();
        CHECK(window.isStillMeasuring());
        window.waitForDistances();
        REQUIRE(window.distanceOf(soundRef).has_value());
        CHECK(*window.distanceOf(soundRef) == doctest::Approx(12.04).epsilon(0.01));
        CHECK(measuredDistanceCount() == previous + 2);

        // if a measurement is still running when the window dies, the window cancels it and waits
        loudness.loudness *= 1.5;  // a value that is not remembered yet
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
        loudness.loudness *= 2.0;  // 6.02 dB above the reference
        forgetRememberedDistances();
        const int previous = measuredDistanceCount();

        InstrumentCreator creator;  // not shown
        creator.openInstrument(loudness);
        const auto* row = creator.findChild<QLabel*>(QStringLiteral("creatorLoudness"));
        const auto* match = creator.findChild<QPushButton*>(QStringLiteral("creatorMatch"));
        REQUIRE(row != nullptr);
        REQUIRE(match != nullptr);

        // what the timer does: not remembered, hence on the thread; the interface returns at once
        creator.startMeasurement();
        CHECK(creator.isStillMeasuring());
        CHECK_FALSE(creator.distance().has_value());
        CHECK(row->text() == QStringLiteral("Measuring loudness..."));
        CHECK_FALSE(match->isEnabled());
        // the creator's timer collects the result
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

        // remembered: a second creator with the same instrument shows it at once and does not measure again
        {
            InstrumentCreator second;
            second.openInstrument(loudness);
            second.startMeasurement();
            CHECK_FALSE(second.isStillMeasuring());
            REQUIRE(second.distance().has_value());
            CHECK(*second.distance() == doctest::Approx(6.02).epsilon(0.01));
            CHECK(measuredDistanceCount() == previous + 1);
        }

        // changed during the measurement: the result no longer counts, the instrument is measured as it is now
        creator.change([](Instrument& i) { i.loudness *= 0.75; });  // a value that is not remembered yet
        creator.startMeasurement();
        CHECK(creator.isStillMeasuring());
        creator.change([&organ](Instrument& i) { i.loudness = organ.loudness; });  // on the reference, not remembered yet
        creator.startMeasurement();  // already running: waits for the first one
        creator.waitForDistance();
        REQUIRE(creator.distance().has_value());
        CHECK(std::abs(*creator.distance()) <= 0.05);
        CHECK(row->text() == QStringLiteral("as loud as the other instruments"));
        CHECK(measuredDistanceCount() == previous + 3);

        // not measurable (drums): without a thread
        creator.openInstrument(*findInstrument(QStringLiteral("drum_kick")));
        creator.startMeasurement();
        CHECK_FALSE(creator.isStillMeasuring());
        CHECK_FALSE(creator.distance().has_value());
        CHECK(row->text() == QStringLiteral("Drums follow the kits"));

        // if a measurement is still running when the creator dies, the creator waits for it
        {
            InstrumentCreator brief;
            Instrument fresh = organ;
            fresh.loudness *= 1.25;  // not remembered yet (1.5 already is: 2 · 0.75 above)
            brief.openInstrument(fresh);
            brief.startMeasurement();
            CHECK(brief.isStillMeasuring());
        }
        forgetRememberedDistances();
    }
}
