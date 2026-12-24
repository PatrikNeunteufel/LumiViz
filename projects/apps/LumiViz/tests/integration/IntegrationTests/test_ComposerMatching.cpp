/**
 ****************************************************************************************
 * @file   test_ComposerMatching.cpp
 * @brief  Composer, volume matching G5: the model and the dialog Match
 *         loudness (docs/ui/Composer_Konzept.md §9g, G5-1 a to G5-4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - The model without a window: rows, suggestion relative to the clip and to Fixed level,
 *   peak with suggestion, Use suggestions, re-reading after a change.
 * - The dialog in the real panel, with the fake engine (it "decodes"
 *   one sine per file): button next to Gain, Edit grayed out, measuring in the background,
 *   previewing without undo, lists A/B, ▶, Ctrl+Z with the dialog open, OK as one
 *   step, right-click with target, remembered songs, Cancel. No audio; the
 *   window of the Composer opens (screen 2 with
 *   `LUMIVIZ_REF_BILDSCHIRM`). `LUMIVIZ_MATCH_LOUDNESS_BILD=<datei.png>` stores
 *   an image of the dialog.
 ****************************************************************************************
 */

#include <doctest.h>

#include "LoopWithoutEngine.hpp"
#include "FakeTone.hpp"
#include "TestWindow.hpp"
#include "UI/widgets/VisualizerWidget.hpp"
#include "composer/Matching.hpp"
#include "composer/Editing.hpp"
#include "composer/ClipLoudness.hpp"
#include "composer/ComposerPanel.hpp"
#include "composer/Composition.hpp"
#include "composer/LoudnessDialog.hpp"
#include "composer/Session.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QFile>
#include <QPushButton>
#include <QSettings>
#include <QTemporaryDir>
#include <QThread>

#include <cstdlib>
#include <functional>

using namespace lumi::composer;
using lumi::audio::kLufsSilence;
using lumi::audio::Loudness;
using lumi::audio::LoudnessMeasurement;
using lumi::audio::measureLoudness;

namespace
{

struct OwnSettings
{
    QString org = QCoreApplication::organizationName();
    QString name = QCoreApplication::applicationName();
    OwnSettings()
    {
        QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
        QCoreApplication::setApplicationName(QStringLiteral("ComposerMatching"));
        QSettings().clear();
    }
    ~OwnSettings()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(name);
    }
};

Clip clipOf(const QString& file, std::int64_t start, std::int64_t end)
{
    Clip c;
    c.file = file;
    c.startMs = start;
    c.endMs = end;
    return c;
}

Loudness loudness(double lufs, double peak)
{
    Loudness l;
    l.lufs = lufs;
    l.peakDb = peak;
    l.silence = false;
    return l;
}

bool wait(const std::function<bool()>& condition, int maxMs = 15000)
{
    QElapsedTimer clock;
    clock.start();
    while (!condition())
    {
        if (clock.elapsed() > maxMs) return false;
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(2);
    }
    return true;
}

/// Image channel, A1 with two songs, A2 with a third song.
Composition probe()
{
    Composition k;
    Channel image;
    image.name = QStringLiteral("CH1");
    image.clips = {clipOf(QStringLiteral("C:/p/rot.lvfx"), 0, 60000)};
    Channel a1;
    a1.name = QStringLiteral("A1");
    a1.kind = ChannelKind::Audio;
    a1.clips = {clipOf(QStringLiteral("C:/m/eins.mp3"), 0, 30000), clipOf(QStringLiteral("C:/m/zwei.mp3"), 32000, 60000)};
    a1.clips[1].onsetMs = 5000;
    Channel a2;
    a2.name = QStringLiteral("A2");
    a2.kind = ChannelKind::Audio;
    a2.on = false;
    a2.clips = {clipOf(QStringLiteral("C:/m/drei.mp3"), 10000, 20000)};
    k.channels = {image, a1, a2};
    return k;
}

}  // namespace

TEST_SUITE("ComposerMatching")
{
    TEST_CASE("G5 Matching: rows; suggestion for the clip and for Fixed level; peak; Use suggestions")
    {
        Matching a(probe());
        REQUIRE(a.rows().size() == 3);  // only audio clips
        CHECK(a.rows()[0].channel == 1);
        CHECK(a.rows()[1].clip == 1);
        CHECK(a.rows()[1].onsetMs == 5000);
        CHECK(a.rows()[1].durationMs == 28000);
        CHECK(a.rows()[1].name() == QStringLiteral("zwei"));
        CHECK_FALSE(a.rows()[2].isPlaying);  // A2 is off: grayed out, measured anyway
        CHECK(a.rowOf(1, 1) == 1);
        CHECK(a.rowOf(0, 0) == -1);

        // without a measurement: no suggestion, no loudest one
        CHECK(a.loudest() == -1);
        CHECK_FALSE(a.suggestion(0).has_value());

        a.rows()[0].measurement = loudness(-9.0, -0.5);
        a.rows()[1].measurement = loudness(-21.04, -8.0);
        a.rows()[2].measurement = loudness(-14.0, -1.0);
        CHECK(a.loudest() == 0);

        // target is a clip: 0 dB for it, the distance for the others, to one tenth
        a.setTarget(0);
        CHECK(*a.suggestion(0) == 0.0);
        CHECK(*a.suggestion(1) == doctest::Approx(12.0));
        CHECK(*a.suggestion(2) == doctest::Approx(5.0));
        // the peak with suggestion — above 0 dB the dialog warns (L4 a)
        CHECK(*a.peakWithSuggestion(1) == doctest::Approx(4.0));
        CHECK(*a.peakWithSuggestion(2) == doctest::Approx(4.0));
        CHECK(*a.peakWithSuggestion(0) == doctest::Approx(-0.5));

        // Fixed level
        a.setTarget(-1);
        a.setFixedLufs(-14.0);
        CHECK(*a.suggestion(0) == doctest::Approx(-5.0));
        CHECK(*a.suggestion(2) == doctest::Approx(0.0));
        // clamped to ±24 dB
        a.rows()[1].measurement = loudness(-60.0, -50.0);
        CHECK(*a.suggestion(1) == doctest::Approx(kGainMaxDb));
        // silent or not measured: no suggestion; a silent target: none for all
        Loudness silent;
        a.rows()[1].measurement = silent;
        CHECK_FALSE(a.suggestion(1).has_value());
        a.setTarget(1);
        CHECK_FALSE(a.suggestion(0).has_value());
        a.rows()[1].measurement = loudness(-21.04, -8.0);

        // Use suggestions, withGains, changed
        a.setTarget(0);
        CHECK_FALSE(a.changed());
        CHECK(a.applySuggestions() == 2);
        CHECK(a.changed());
        CHECK(a.applySuggestions() == 0);
        const Composition with = a.withGains(probe(), true);
        CHECK(with.channels[1].clips[1].gainDb == doctest::Approx(12.0));
        CHECK(with.channels[2].clips[0].gainDb == doctest::Approx(5.0));
        CHECK(with.channels[0].clips[0].gainDb == 0.0);  // an image clip stays
        const Composition without = a.withGains(with, false);
        CHECK(without.channels[1].clips[1].gainDb == 0.0);
        CHECK(same(without, probe()));
    }

    TEST_CASE("G5 Matching: read again after a change — measurement and gain in the dialog and target follow their clip")
    {
        Composition k = probe();
        k.channels[1].clips[0].gainDb = 6.0;
        Matching a(k);
        a.rows()[0].measurement = loudness(-9.0, -0.5);
        a.rows()[1].measurement = loudness(-21.0, -8.0);
        a.rows()[2].measurement = loudness(-14.0, -1.0);
        a.setTarget(2);
        a.rows()[1].gainDb = 12.0;  // changed in the dialog

        // Ctrl+Z: one back at 0 dB, three now lies before one in A1
        Composition after = k;
        after.channels[1].clips[0].gainDb = 0.0;
        Clip three = after.channels[2].clips[0];
        after.channels[2].clips.clear();
        Clip fresh = clipOf(QStringLiteral("C:/m/vier.mp3"), 0, 5000);
        after.channels[2].clips = {fresh};
        after.channels[1].clips.insert(after.channels[1].clips.begin(), three);
        after.channels[1].clips[1].startMs = 22000;  // one moved: the same excerpt, same clip
        after.channels[1].clips[1].endMs = 52000;
        after.channels[1].clips[2].startMs = 53000;
        after.channels[1].clips[2].endMs = 81000;

        const std::vector<int> toMeasure = a.reread(after);
        REQUIRE(a.rows().size() == 4);
        // three, one, two in A1, four in A2
        CHECK(a.rows()[0].name() == QStringLiteral("drei"));
        CHECK(a.rows()[1].name() == QStringLiteral("eins"));
        CHECK(a.rows()[3].name() == QStringLiteral("vier"));
        CHECK(a.rows()[0].measurement.has_value());
        CHECK(a.rows()[1].measurement.has_value());
        CHECK(toMeasure == std::vector<int>{3});  // only four is new
        // one: "before" is now 0 dB (the undo), not changed in the dialog — follows
        CHECK(a.rows()[1].gainBeforeDb == 0.0);
        CHECK(a.rows()[1].gainDb == 0.0);
        // two: changed in the dialog — stays
        CHECK(a.rows()[2].gainDb == doctest::Approx(12.0));
        // the target follows three
        CHECK(a.target() == 0);

        // the target disappears: then the loudest
        Composition withoutThree = after;
        withoutThree.channels[1].clips.erase(withoutThree.channels[1].clips.begin());
        (void)a.reread(withoutThree);
        CHECK(a.target() == a.loudest());
        CHECK(a.rows()[a.target()].name() == QStringLiteral("eins"));
        // Fixed level stays Fixed level
        a.setTarget(-1);
        (void)a.reread(after);
        CHECK(a.target() == -1);
    }

    TEST_CASE("G5 Dialog Match loudness in the panel: measure; preview; A/B; Play; Ctrl+Z; OK; target; Cancel")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        OwnSettings settings;

        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        SongLoudnesses::setFileForTests(dir.filePath(QStringLiteral("cache/loudness.json")));
        struct Restore
        {
            ~Restore() { SongLoudnesses::setFileForTests({}); }
        } back;

        // a preset for the image channel
        lumi::multieffect::ChainNode root;
        root.params = lumi::multieffect::ListParams{};
        const QString red = dir.filePath(QStringLiteral("Rot.lvfx"));
        REQUIRE(lumi::multieffect::saveChainToFile(root, red));
        const QString one = dir.filePath(QStringLiteral("Titanium.mp3"));
        const QString two = dir.filePath(QStringLiteral("Leise.mp3"));
        for (const QString& filePath : {one, two})
        {
            QFile f(filePath);
            REQUIRE(f.open(QIODevice::WriteOnly));
        }
        const QString loop = looptest::repoRoot().filePath(QStringLiteral("asset/loop/effects_demo.lvloop"));
        REQUIRE(QFile::exists(loop));

        Composition k;
        Channel image;
        image.name = QStringLiteral("CH1");
        image.clips = {clipOf(red, 0, 60000)};
        Channel a1;
        a1.name = QStringLiteral("A1");
        a1.kind = ChannelKind::Audio;
        a1.clips = {clipOf(one, 0, 30000), clipOf(two, 32000, 60000)};
        a1.clips[0].sourceMs = 30000;
        a1.clips[1].sourceMs = 28000;
        Channel a2;
        a2.name = QStringLiteral("A2");
        a2.kind = ChannelKind::Audio;
        a2.clips = {clipOf(loop, 0, 20000)};
        k.channels = {image, a1, a2};
        const QString file = dir.filePath(QStringLiteral("abgleich.lvcomp"));
        REQUIRE(saveComposition(k, file));

        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        services.registerSingleton<IAudioEngine>(
            [](ServiceContainer&) { return std::unique_ptr<IAudioEngine>(new fake::FakeEngine); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        auto* engine = dynamic_cast<fake::FakeEngine*>(services.tryResolve<IAudioEngine>());
        REQUIRE(bus != nullptr);
        REQUIRE(engine != nullptr);
        engine->lengths = {{one, 30000}, {two, 28000}};
        engine->levelDbfs = {{one, -14.0}, {two, -23.0}};

        VisualizerWidget widget(services);
        widget.setFrameMode(RenderPacing::Unlimited, 60);
        widget.resize(200, 150);
        testwindow::placeWindow(widget);
        widget.show();
        if (!widget.hasVisualizer() || !wait([&] { return widget.isVisible(); }))
        {
            MESSAGE("No visualizer or no visible window (headless?) — skipped");
            return;
        }
        ComposerPanel panel(services);
        panel.setVisualizerWindow(&widget);
        panel.resize(900, 420);
        testwindow::placeWindow(panel);
        panel.show();
        REQUIRE(wait([&] { return panel.timeline()->width() > 400; }));
        Session* session = panel.session();
        Timeline* axis = panel.timeline();
        auto* edit = panel.findChild<QCheckBox*>(QStringLiteral("composerEdit"));
        auto* button = panel.findChild<QPushButton*>(QStringLiteral("composerMatchLoudness"));
        REQUIRE(edit != nullptr);
        REQUIRE(button != nullptr);
        REQUIRE(session->load(file));
        const auto gainOf = [&](int channel, int c) {
            return session->composition().channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(c)].gainDb;
        };
        const auto select = [&](std::int64_t ms, int row) {
            const QPoint a(axis->xOf(ms), axis->yOfRow(row));
            QMouseEvent pressure(QEvent::MouseButtonPress, QPointF(a), QPointF(axis->mapToGlobal(a)), Qt::LeftButton,
                              Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &pressure);
            QMouseEvent release(QEvent::MouseButtonRelease, QPointF(a), QPointF(axis->mapToGlobal(a)), Qt::LeftButton,
                            Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &release);
        };

        // --- the button: always there once a composition is loaded (Patrik's request
        //     after G5-4 a), selectable only with Edit
        CHECK(button->isVisible());  // nothing clicked
        CHECK_FALSE(button->isEnabled());
        select(10000, 0);
        CHECK(button->isVisible());  // an image clip
        select(40000, 1);
        REQUIRE(axis->selectedClip() == 1);
        CHECK(button->isVisible());
        CHECK_FALSE(button->isEnabled());
        CHECK(panel.openMatching(1, 1, false) == nullptr);  // not without Edit
        edit->click();
        REQUIRE(axis->edit());
        // with an image clip clicked: selectable, no row marked
        select(10000, 0);
        CHECK(button->isEnabled());
        button->click();
        REQUIRE(panel.matchingDialog() != nullptr);
        CHECK(panel.matchingDialog()->marked() == -1);
        REQUIRE(wait([&] { return !panel.matchingDialog()->isMeasuring(); }));  // the songs are remembered afterwards
        panel.matchingDialog()->reject();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        // a step of its own beforehand: one to +6 dB (for Ctrl+Z with the dialog open)
        select(10000, 1);
        panel.gainField()->setValue(6.0);
        REQUIRE(gainOf(1, 0) == doctest::Approx(6.0));
        select(40000, 1);
        CHECK(button->isEnabled());
        const std::size_t stepsBefore = bus->undoCount();
        button->click();
        LoudnessDialog* dialog = panel.matchingDialog();
        REQUIRE(dialog != nullptr);

        // --- open: Edit grayed out, the check mark stays, the timeline does not edit
        CHECK_FALSE(edit->isEnabled());
        CHECK(edit->isChecked());
        CHECK_FALSE(axis->edit());
        CHECK_FALSE(panel.gainField()->isEnabled());

        // --- measuring in the background
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        const Matching& a = dialog->matching();
        REQUIRE(a.rows().size() == 3);
        CHECK(dialog->marked() == 1);  // two, the clip next to whose gain the click was made
        REQUIRE(a.rows()[0].measurement.has_value());
        REQUIRE(a.rows()[1].measurement.has_value());
        REQUIRE(a.rows()[2].measurement.has_value());
        CHECK(a.rows()[0].measurement->lufs == doctest::Approx(-14.0).epsilon(0.01));
        CHECK(a.rows()[1].measurement->lufs == doctest::Approx(-23.0).epsilon(0.01));
        CHECK(a.rows()[2].loop);
        CHECK_FALSE(a.rows()[2].measurement->silence);
        MESSAGE("effects_demo in the dialog: " << a.rows()[2].measurement->lufs << " LUFS");
        CHECK(a.target() == a.loudest());  // L3 a: the loudest first
        const int decodedFirstTime = engine->decoded.load();
        CHECK(decodedFirstTime == 2);  // two songs, on the first opening; now from the cache

        // --- target one (via the list): +9 dB is suggested for two
        auto* target = dialog->findChild<QComboBox*>(QStringLiteral("matchTarget"));
        REQUIRE(target != nullptr);
        CHECK(target->count() == 4);  // three clips and Fixed level
        target->setCurrentIndex(0);
        Q_EMIT target->activated(0);
        CHECK(a.target() == 0);
        CHECK(*a.suggestion(1) == doctest::Approx(9.0));
        // −23 + 9 = −14 dBFS peak: no warning for the soft one; but the loop would go
        // above 0 dB with its suggestion (its peak lies far above its loudness)
        CHECK_FALSE(dialog->warnText().contains(QStringLiteral("Leise")));
        CHECK(*a.peakWithSuggestion(2) > 0.0);
        CHECK(dialog->warnText().startsWith(QStringLiteral("effects_demo: peak would reach +")));
        CHECK(dialog->warnText().endsWith(QStringLiteral("the limiter keeps it below 0 dB.")));

        // --- previewing: immediately in the session, no undo step
        dialog->setGain(1, 9.0);
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));
        CHECK(bus->undoCount() == stepsBefore);
        CHECK(session->unsaved());
        // Lists A/B
        auto* from = dialog->findChild<QPushButton*>(QStringLiteral("matchListenAB"));
        REQUIRE(from != nullptr);
        CHECK(from->text() == QStringLiteral("Hearing: B (dialog)"));
        from->click();
        CHECK(dialog->isListeningBefore());
        CHECK(from->text() == QStringLiteral("Hearing: A (before)"));
        CHECK(gainOf(1, 1) == 0.0);
        CHECK(gainOf(1, 0) == doctest::Approx(6.0));
        from->click();
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));

        // --- ▶: the middle of two, the Composer plays
        dialog->playRow(1);
        CHECK(session->running());
        CHECK(std::llabs(session->positionMs() - 46000) < 1000);
        session->pause();

        // --- Use suggestions: the loop and one (the target: 0 dB) are added
        dialog->takeSuggestions();
        CHECK(gainOf(1, 0) == 0.0);  // one is the target
        CHECK(gainOf(2, 0) == doctest::Approx(*a.suggestion(2)));
        CHECK(bus->undoCount() == stepsBefore);

        if (const QString image = qEnvironmentVariable("LUMIVIZ_MATCH_LOUDNESS_BILD"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(dialog->grab().save(image));
            CHECK(panel.grab().save(image + QStringLiteral(".panel.png")));
        }

        // --- Ctrl+Z with the dialog open: one back to 0 dB — the list is new, nothing is decoded again
        REQUIRE(bus->undo());
        CHECK(a.rows().size() == 3);
        CHECK(a.rows()[0].gainBeforeDb == 0.0);
        CHECK(a.rows()[1].gainDb == doctest::Approx(9.0));  // what is in the dialog stays there
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));         // and the preview with it
        CHECK(engine->decoded.load() == decodedFirstTime);

        // --- OK: ONE step "Match loudness"
        const std::size_t beforeOk = bus->undoCount();
        auto* ok = dialog->findChild<QPushButton*>(QStringLiteral("matchOk"));
        REQUIRE(ok != nullptr);
        ok->click();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        CHECK(bus->undoCount() == beforeOk + 1);
        CHECK(bus->undoDescription() == "Match loudness");
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));
        CHECK(edit->isEnabled());
        CHECK(axis->edit());
        REQUIRE(bus->undo());
        CHECK(gainOf(1, 1) == 0.0);
        CHECK(gainOf(2, 0) == 0.0);
        REQUIRE(bus->redo());
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));

        // --- right-click "Match loudness to this clip...": two is the target; the songs come from the cache
        dialog = panel.openMatching(1, 1, true);
        REQUIRE(dialog != nullptr);
        CHECK(dialog->matching().target() == 1);
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        CHECK(engine->decoded.load() == decodedFirstTime);
        CHECK(dialog->matching().target() == 1);  // chosen by hand: stays, even if another one is louder
        CHECK(*dialog->matching().suggestion(0) == doctest::Approx(-9.0));
        // Measure again: measures the songs anew
        dialog->remeasure();
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        CHECK(engine->decoded.load() == decodedFirstTime + 2);

        // --- Cancel: the gains from before, no step
        const std::size_t beforeCancel = bus->undoCount();
        dialog->setGain(0, -3.0);
        CHECK(gainOf(1, 0) == doctest::Approx(-3.0));
        auto* cancel = dialog->findChild<QPushButton*>(QStringLiteral("matchCancel"));
        REQUIRE(cancel != nullptr);
        cancel->click();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        CHECK(gainOf(1, 0) == 0.0);
        CHECK(bus->undoCount() == beforeCancel);
        CHECK(edit->isEnabled());

        // --- the dialog remembers the choice Fixed level (L3 a)
        dialog = panel.openMatching(1, 0, false);
        REQUIRE(dialog != nullptr);
        auto* targetList = dialog->findChild<QComboBox*>(QStringLiteral("matchTarget"));
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        targetList->setCurrentIndex(targetList->count() - 1);
        Q_EMIT targetList->activated(targetList->count() - 1);
        CHECK(dialog->matching().target() == -1);
        dialog->reject();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        CHECK(QSettings().value(QLatin1String(LoudnessDialog::kSettingFixed)).toBool());
        dialog = panel.openMatching(1, 0, false);
        REQUIRE(dialog != nullptr);
        CHECK(dialog->matching().target() == -1);
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        REQUIRE(dialog->matching().suggestion(1).has_value());
        CHECK(*dialog->matching().suggestion(1) == doctest::Approx(kMatchingFixedLufs + 23.0));
        dialog->reject();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));

        // --- another composition: the dialog closes without writing anything
        dialog = panel.openMatching(1, 0, false);
        REQUIRE(dialog != nullptr);
        session->fresh();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        // a composition without an audio clip: the button is there, but grayed out
        CHECK(button->isVisible());
        CHECK_FALSE(button->isEnabled());
    }
}
