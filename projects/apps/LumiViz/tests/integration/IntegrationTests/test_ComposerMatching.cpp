/**
 ****************************************************************************************
 * @file   test_ComposerAbgleich.cpp
 * @brief  Composer, Lautstaerke-Abgleich G5: das Modell und der Dialog Match
 *         loudness (docs/ui/Composer_Konzept.md §9g, G5-1 a bis G5-4 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * - Das Modell ohne Fenster: Zeilen, Vorschlag zum Clip und zu Fixed level,
 *   Spitze mit Vorschlag, Use suggestions, Neu-Lesen nach einer Aenderung.
 * - Der Dialog im echten Panel, mit der Engine aus Pappe (sie „dekodiert"
 *   einen Sinus je Datei): Knopf neben Gain, Edit grau, Messen im Hintergrund,
 *   Vorhoeren ohne Undo, Listen A/B, ▶, Ctrl+Z bei offenem Dialog, OK als ein
 *   Schritt, Rechtsklick mit Ziel, gemerkte Songs, Cancel. Kein Ton; das
 *   Fenster des Composers oeffnet sich (Bildschirm 2 mit
 *   `LUMIVIZ_REF_BILDSCHIRM`). `LUMIVIZ_MATCH_LOUDNESS_BILD=<datei.png>` legt
 *   ein Bild des Dialogs ab.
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

/// Bild-Kanal, A1 mit zwei Songs, A2 mit einem dritten Song.
Composition probe()
{
    Composition k;
    Channel image;
    image.name = QStringLiteral("CH1");
    image.clips = {clipOf(QStringLiteral("C:/p/rot.lvfx"), 0, 60000)};
    Channel a1;
    a1.name = QStringLiteral("A1");
    a1.art = ChannelKind::Audio;
    a1.clips = {clipOf(QStringLiteral("C:/m/eins.mp3"), 0, 30000), clipOf(QStringLiteral("C:/m/zwei.mp3"), 32000, 60000)};
    a1.clips[1].onsetMs = 5000;
    Channel a2;
    a2.name = QStringLiteral("A2");
    a2.art = ChannelKind::Audio;
    a2.an = false;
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
        REQUIRE(a.rows().size() == 3);  // nur Ton-Clips
        CHECK(a.rows()[0].channel == 1);
        CHECK(a.rows()[1].clip == 1);
        CHECK(a.rows()[1].onsetMs == 5000);
        CHECK(a.rows()[1].durationMs == 28000);
        CHECK(a.rows()[1].name() == QStringLiteral("zwei"));
        CHECK_FALSE(a.rows()[2].isPlaying);  // A2 ist aus: grau, gemessen wird trotzdem
        CHECK(a.rowOf(1, 1) == 1);
        CHECK(a.rowOf(0, 0) == -1);

        // ohne Messung: kein Vorschlag, keine lauteste
        CHECK(a.loudest() == -1);
        CHECK_FALSE(a.suggestion(0).has_value());

        a.rows()[0].measurement = loudness(-9.0, -0.5);
        a.rows()[1].measurement = loudness(-21.04, -8.0);
        a.rows()[2].measurement = loudness(-14.0, -1.0);
        CHECK(a.loudest() == 0);

        // Ziel ein Clip: er 0 dB, die anderen der Abstand, auf ein Zehntel
        a.setTarget(0);
        CHECK(*a.suggestion(0) == 0.0);
        CHECK(*a.suggestion(1) == doctest::Approx(12.0));
        CHECK(*a.suggestion(2) == doctest::Approx(5.0));
        // die Spitze mit Vorschlag — ueber 0 dB warnt der Dialog (L4 a)
        CHECK(*a.peakWithSuggestion(1) == doctest::Approx(4.0));
        CHECK(*a.peakWithSuggestion(2) == doctest::Approx(4.0));
        CHECK(*a.peakWithSuggestion(0) == doctest::Approx(-0.5));

        // Fixed level
        a.setTarget(-1);
        a.setFixedLufs(-14.0);
        CHECK(*a.suggestion(0) == doctest::Approx(-5.0));
        CHECK(*a.suggestion(2) == doctest::Approx(0.0));
        // geklemmt auf ±24 dB
        a.rows()[1].measurement = loudness(-60.0, -50.0);
        CHECK(*a.suggestion(1) == doctest::Approx(kGainMaxDb));
        // still oder nicht gemessen: kein Vorschlag; ein stilles Ziel: keiner fuer alle
        Loudness still;
        a.rows()[1].measurement = still;
        CHECK_FALSE(a.suggestion(1).has_value());
        a.setTarget(1);
        CHECK_FALSE(a.suggestion(0).has_value());
        a.rows()[1].measurement = loudness(-21.04, -8.0);

        // Use suggestions, mitGains, geaendert
        a.setTarget(0);
        CHECK_FALSE(a.changed());
        CHECK(a.applySuggestions() == 2);
        CHECK(a.changed());
        CHECK(a.applySuggestions() == 0);
        const Composition with = a.withGains(probe(), true);
        CHECK(with.channels[1].clips[1].gainDb == doctest::Approx(12.0));
        CHECK(with.channels[2].clips[0].gainDb == doctest::Approx(5.0));
        CHECK(with.channels[0].clips[0].gainDb == 0.0);  // ein Bild-Clip bleibt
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
        a.rows()[1].gainDb = 12.0;  // im Dialog geaendert

        // Ctrl+Z: eins wieder auf 0 dB, drei liegt jetzt vor eins in A1
        Composition after = k;
        after.channels[1].clips[0].gainDb = 0.0;
        Clip three = after.channels[2].clips[0];
        after.channels[2].clips.clear();
        Clip fresh = clipOf(QStringLiteral("C:/m/vier.mp3"), 0, 5000);
        after.channels[2].clips = {fresh};
        after.channels[1].clips.insert(after.channels[1].clips.begin(), three);
        after.channels[1].clips[1].startMs = 22000;  // eins verschoben: derselbe Ausschnitt, gleicher Clip
        after.channels[1].clips[1].endMs = 52000;
        after.channels[1].clips[2].startMs = 53000;
        after.channels[1].clips[2].endMs = 81000;

        const std::vector<int> toMeasure = a.reread(after);
        REQUIRE(a.rows().size() == 4);
        // drei, eins, zwei in A1, vier in A2
        CHECK(a.rows()[0].name() == QStringLiteral("drei"));
        CHECK(a.rows()[1].name() == QStringLiteral("eins"));
        CHECK(a.rows()[3].name() == QStringLiteral("vier"));
        CHECK(a.rows()[0].measurement.has_value());
        CHECK(a.rows()[1].measurement.has_value());
        CHECK(toMeasure == std::vector<int>{3});  // nur vier ist neu
        // eins: „vorher" ist jetzt 0 dB (das Undo), im Dialog nicht geaendert — folgt
        CHECK(a.rows()[1].gainBeforeDb == 0.0);
        CHECK(a.rows()[1].gainDb == 0.0);
        // zwei: im Dialog geaendert — bleibt
        CHECK(a.rows()[2].gainDb == doctest::Approx(12.0));
        // das Ziel folgt drei
        CHECK(a.target() == 0);

        // das Ziel verschwindet: dann der lauteste
        Composition withoutThree = after;
        withoutThree.channels[1].clips.erase(withoutThree.channels[1].clips.begin());
        (void)a.reread(withoutThree);
        CHECK(a.target() == a.loudest());
        CHECK(a.rows()[a.target()].name() == QStringLiteral("eins"));
        // Fixed level bleibt Fixed level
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

        // ein Preset fuer den Bild-Kanal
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
        a1.art = ChannelKind::Audio;
        a1.clips = {clipOf(one, 0, 30000), clipOf(two, 32000, 60000)};
        a1.clips[0].quellMs = 30000;
        a1.clips[1].quellMs = 28000;
        Channel a2;
        a2.name = QStringLiteral("A2");
        a2.art = ChannelKind::Audio;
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
            QMouseEvent los(QEvent::MouseButtonRelease, QPointF(a), QPointF(axis->mapToGlobal(a)), Qt::LeftButton,
                            Qt::NoButton, Qt::NoModifier);
            QCoreApplication::sendEvent(axis, &los);
        };

        // --- der Knopf: immer da, sobald eine Komposition geladen ist (Wunsch Patrik
        //     nach G5-4 a), waehlbar nur mit Edit
        CHECK(button->isVisible());  // nichts angeklickt
        CHECK_FALSE(button->isEnabled());
        select(10000, 0);
        CHECK(button->isVisible());  // ein Bild-Clip
        select(40000, 1);
        REQUIRE(axis->selectedClip() == 1);
        CHECK(button->isVisible());
        CHECK_FALSE(button->isEnabled());
        CHECK(panel.openMatching(1, 1, false) == nullptr);  // ohne Edit nicht
        edit->click();
        REQUIRE(axis->edit());
        // mit einem Bild-Clip angeklickt: waehlbar, keine Zeile markiert
        select(10000, 0);
        CHECK(button->isEnabled());
        button->click();
        REQUIRE(panel.matchingDialog() != nullptr);
        CHECK(panel.matchingDialog()->marked() == -1);
        REQUIRE(wait([&] { return !panel.matchingDialog()->isMeasuring(); }));  // die Songs sind danach gemerkt
        panel.matchingDialog()->reject();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        // vorher ein eigener Schritt: eins auf +6 dB (fuer Ctrl+Z bei offenem Dialog)
        select(10000, 1);
        panel.gainField()->setValue(6.0);
        REQUIRE(gainOf(1, 0) == doctest::Approx(6.0));
        select(40000, 1);
        CHECK(button->isEnabled());
        const std::size_t stepsBefore = bus->undoCount();
        button->click();
        LoudnessDialog* dialog = panel.matchingDialog();
        REQUIRE(dialog != nullptr);

        // --- offen: Edit grau, der Haken bleibt, die Zeitachse bearbeitet nicht
        CHECK_FALSE(edit->isEnabled());
        CHECK(edit->isChecked());
        CHECK_FALSE(axis->edit());
        CHECK_FALSE(panel.gainField()->isEnabled());

        // --- messen im Hintergrund
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        const Matching& a = dialog->matching();
        REQUIRE(a.rows().size() == 3);
        CHECK(dialog->marked() == 1);  // zwei, der Clip neben dessen Gain geklickt wurde
        REQUIRE(a.rows()[0].measurement.has_value());
        REQUIRE(a.rows()[1].measurement.has_value());
        REQUIRE(a.rows()[2].measurement.has_value());
        CHECK(a.rows()[0].measurement->lufs == doctest::Approx(-14.0).epsilon(0.01));
        CHECK(a.rows()[1].measurement->lufs == doctest::Approx(-23.0).epsilon(0.01));
        CHECK(a.rows()[2].loop);
        CHECK_FALSE(a.rows()[2].measurement->silence);
        MESSAGE("effects_demo in the dialog: " << a.rows()[2].measurement->lufs << " LUFS");
        CHECK(a.target() == a.loudest());  // L3 a: zuerst der lauteste
        const int decodedFirstTime = engine->decoded.load();
        CHECK(decodedFirstTime == 2);  // zwei Songs, beim ersten Oeffnen; jetzt aus dem Speicher

        // --- Ziel eins (ueber die Liste): zwei bekommt +9 dB vorgeschlagen
        auto* target = dialog->findChild<QComboBox*>(QStringLiteral("matchTarget"));
        REQUIRE(target != nullptr);
        CHECK(target->count() == 4);  // drei Clips und Fixed level
        target->setCurrentIndex(0);
        Q_EMIT target->activated(0);
        CHECK(a.target() == 0);
        CHECK(*a.suggestion(1) == doctest::Approx(9.0));
        // −23 + 9 = −14 dBFS Spitze: keine Warnung fuer Leise; der Loop aber kaeme
        // mit seinem Vorschlag ueber 0 dB (seine Spitze liegt weit ueber seiner Lautheit)
        CHECK_FALSE(dialog->warnText().contains(QStringLiteral("Leise")));
        CHECK(*a.peakWithSuggestion(2) > 0.0);
        CHECK(dialog->warnText().startsWith(QStringLiteral("effects_demo: peak would reach +")));
        CHECK(dialog->warnText().endsWith(QStringLiteral("the limiter keeps it below 0 dB.")));

        // --- vorhoeren: sofort in der Sitzung, kein Undo-Schritt
        dialog->setGain(1, 9.0);
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));
        CHECK(bus->undoCount() == stepsBefore);
        CHECK(session->unsaved());
        // Listen A/B
        auto* ab = dialog->findChild<QPushButton*>(QStringLiteral("matchListenAB"));
        REQUIRE(ab != nullptr);
        CHECK(ab->text() == QStringLiteral("Hearing: B (dialog)"));
        ab->click();
        CHECK(dialog->isListeningBefore());
        CHECK(ab->text() == QStringLiteral("Hearing: A (before)"));
        CHECK(gainOf(1, 1) == 0.0);
        CHECK(gainOf(1, 0) == doctest::Approx(6.0));
        ab->click();
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));

        // --- ▶: die Mitte von zwei, der Composer spielt
        dialog->playRow(1);
        CHECK(session->running());
        CHECK(std::llabs(session->positionMs() - 46000) < 1000);
        session->pause();

        // --- Use suggestions: der Loop und eins (das Ziel: 0 dB) kommen dazu
        dialog->takeSuggestions();
        CHECK(gainOf(1, 0) == 0.0);  // eins ist das Ziel
        CHECK(gainOf(2, 0) == doctest::Approx(*a.suggestion(2)));
        CHECK(bus->undoCount() == stepsBefore);

        if (const QString image = qEnvironmentVariable("LUMIVIZ_MATCH_LOUDNESS_BILD"); !image.isEmpty())
        {
            QCoreApplication::processEvents();
            CHECK(dialog->grab().save(image));
            CHECK(panel.grab().save(image + QStringLiteral(".panel.png")));
        }

        // --- Ctrl+Z bei offenem Dialog: eins zurueck auf 0 dB — die Liste neu, nichts neu dekodiert
        REQUIRE(bus->undo());
        CHECK(a.rows().size() == 3);
        CHECK(a.rows()[0].gainBeforeDb == 0.0);
        CHECK(a.rows()[1].gainDb == doctest::Approx(9.0));  // im Dialog bleibt, was dort steht
        CHECK(gainOf(1, 1) == doctest::Approx(9.0));         // und die Vorschau mit ihm
        CHECK(engine->decoded.load() == decodedFirstTime);

        // --- OK: EIN Schritt „Match loudness"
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

        // --- Rechtsklick „Match loudness to this clip...": zwei ist das Ziel; die Songs kommen aus dem Speicher
        dialog = panel.openMatching(1, 1, true);
        REQUIRE(dialog != nullptr);
        CHECK(dialog->matching().target() == 1);
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        CHECK(engine->decoded.load() == decodedFirstTime);
        CHECK(dialog->matching().target() == 1);  // von Hand gewaehlt: bleibt, auch wenn ein anderer lauter ist
        CHECK(*dialog->matching().suggestion(0) == doctest::Approx(-9.0));
        // Measure again: misst die Songs neu
        dialog->remeasure();
        REQUIRE(wait([&] { return !dialog->isMeasuring(); }));
        CHECK(engine->decoded.load() == decodedFirstTime + 2);

        // --- Cancel: die Gains von vorher, kein Schritt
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

        // --- die Wahl Fixed level merkt sich der Dialog (L3 a)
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

        // --- eine andere Komposition: der Dialog geht zu, ohne etwas zu schreiben
        dialog = panel.openMatching(1, 0, false);
        REQUIRE(dialog != nullptr);
        session->fresh();
        REQUIRE(wait([&] { return panel.matchingDialog() == nullptr; }));
        // eine Komposition ohne Ton-Clip: der Knopf ist da, aber grau
        CHECK(button->isVisible());
        CHECK_FALSE(button->isEnabled());
    }
}
