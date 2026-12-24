/**
 ****************************************************************************************
 * @file   test_LoopClipEffects.cpp
 * @brief  Loop: the window "Clip effects" and its way into the loop panel
 *         (docs/audio/Loop_Konzept.md §4g, stage 12d; §4j, stage 16d —
 *         the row Signal path, decisions Patrik K3 a, K4 a, K5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window. `LUMIVIZ_CLIP_EFFECTS_IMAGE=<datei.png>`
 * stores two images of the window: two clips with the same chain, and (with
 * `_differ` in the name) three clips with different chains.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Editing.hpp"
#include "loop/ClipEffectWindow.hpp"
#include "loop/Loop.hpp"
#include "loop/LoopPanel.hpp"
#include "loop/SignalPath.hpp"

#include <QPalette>

#include <algorithm>
#include <cmath>
#include "loop/BarRuler.hpp"
#include "services/CommandBus.hpp"
#include "services/ICommandBus.hpp"
#include "services/ServiceContainer.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QStackedWidget>

#include <memory>
#include <variant>
#include <vector>

using namespace lumi::loop;

namespace
{

/// Drums: A from bar 0 and once more from bar 4; Lead: B from bar 0. 100 BPM.
Loop windowLoop()
{
    Loop loop;
    loop.bpm = 100.0;
    Pattern a;
    a.name = QStringLiteral("Beat");
    Pattern b;
    b.name = QStringLiteral("Lead");
    loop.pattern = {a, b};
    loop.channels = {{QStringLiteral("Drums"), true, {{QStringLiteral("Beat"), 0, 1}, {QStringLiteral("Beat"), 4, 1}}},
                    {QStringLiteral("Lead"), true, {{QStringLiteral("Lead"), 0, 1}}}};
    loop.sanitize();
    return loop;
}

const ClipEffects& effectsIn(const Loop& loop, int channel, int clip)
{
    return loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)].effects;
}

ClipEffects& effectsIn(Loop& loop, int channel, int clip)
{
    return loop.channels[static_cast<std::size_t>(channel)].clips[static_cast<std::size_t>(clip)].effects;
}

void mouse(QWidget& target, QEvent::Type kind, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(kind, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
    QCoreApplication::sendEvent(&target, &event);
}

void click(QWidget& target, QPoint place)
{
    mouse(target, QEvent::MouseButtonPress, place, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, place, Qt::LeftButton, Qt::NoButton);
}

void drag(QWidget& target, QPoint from, QPoint to)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton);
}

template <class Kind>
bool actual(const ClipEffectBlock& effectBlock)
{
    return std::holds_alternative<Kind>(effectBlock);
}

}  // namespace

TEST_CASE("Loop Clip effects: the window shows the chain of the marked clips — Add; check mark; Move; Remove; controls")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ClipEffectWindow window;  // not shown
    Loop loop = windowLoop();
    int changes = 0;
    QString mostRecent;
    QObject::connect(&window, &ClipEffectWindow::edited, &window, [&](const Loop& fresh, const QString& what) {
        ++changes;
        mostRecent = what;
        loop = fresh;
        window.showState(loop, window.places());  // like the panel: the version comes back
    });

    SignalPath* path = window.signalPath();
    REQUIRE(path != nullptr);
    path->resize(1200, 40);  // wide enough for one row
    auto* header = window.findChild<QLabel*>(QStringLiteral("fxHead"));
    auto* clips = window.findChild<QLabel*>(QStringLiteral("fxClips"));
    auto* on = window.findChild<QCheckBox*>(QStringLiteral("fxBlockOn"));
    auto* pages = window.findChild<QStackedWidget*>(QStringLiteral("fxPages"));
    auto* emptyText = window.findChild<QLabel*>(QStringLiteral("fxEmpty"));
    auto* showingChoice = window.findChild<QComboBox*>(QStringLiteral("fxShowing"));
    auto* hintLine = window.findChild<QWidget*>(QStringLiteral("fxDifferRow"));
    auto* hint = window.findChild<QLabel*>(QStringLiteral("fxDiffer"));
    auto* match = window.findChild<QPushButton*>(QStringLiteral("fxUseForAll"));
    auto* time = window.findChild<QComboBox*>(QStringLiteral("fxEchoTime"));
    auto* timeMs = window.findChild<QLabel*>(QStringLiteral("fxEchoTimeValue"));
    auto* feedback = window.findChild<QSlider*>(QStringLiteral("fxEchoFeedback"));
    auto* decay = window.findChild<QSlider*>(QStringLiteral("fxReverbDecay"));
    auto* decayValue = window.findChild<QLabel*>(QStringLiteral("fxReverbDecayValue"));
    auto* mix = window.findChild<QSlider*>(QStringLiteral("fxReverbMix"));
    auto* mixValue = window.findChild<QLabel*>(QStringLiteral("fxReverbMixValue"));
    auto* drive = window.findChild<QSlider*>(QStringLiteral("fxDistDrive"));
    auto* filterKind = window.findChild<QComboBox*>(QStringLiteral("fxFilterType"));
    auto* cutoff = window.findChild<QSlider*>(QStringLiteral("fxFilterCutoff"));
    auto* cutoffValue = window.findChild<QLabel*>(QStringLiteral("fxFilterCutoffValue"));
    auto* left = window.findChild<QPushButton*>(QStringLiteral("fxBlockLeft"));
    auto* right = window.findChild<QPushButton*>(QStringLiteral("fxBlockRight"));
    auto* remove2 = window.findChild<QPushButton*>(QStringLiteral("fxBlockRemove"));
    auto* copy = window.findChild<QPushButton*>(QStringLiteral("fxCopy"));
    auto* pasteButton = window.findChild<QPushButton*>(QStringLiteral("fxPaste"));
    auto* back = window.findChild<QPushButton*>(QStringLiteral("fxReset"));
    for (QObject* part : std::initializer_list<QObject*>{header, clips, on, pages, emptyText, showingChoice, hintLine, hint, match,
                                                         time, timeMs, feedback, decay, decayValue, mix, mixValue, drive, filterKind,
                                                         cutoff, cutoffValue, left, right, remove2, copy, pasteButton, back})
        REQUIRE(part != nullptr);
    CHECK(window.findChild<QLabel*>(QStringLiteral("fxPathHint")) != nullptr);  // says that it can be clicked and dragged
    const auto names = [&] {
        QStringList all;
        for (const PathBox& single : path->boxes()) all << single.title;
        return all;
    };

    SUBCASE("without a clip it is locked and says what to do")
    {
        CHECK(header->text() == QStringLiteral("No clip selected"));
        CHECK(clips->text() == QStringLiteral("Select one or more clips in the Loop panel"));
        CHECK_FALSE(path->isEnabled());
        CHECK(on->isHidden());
        CHECK_FALSE(back->isEnabled());
        CHECK_FALSE(window.reset());
        CHECK_FALSE(window.newEffectBlock(ClipEcho{}));
        window.showState(loop, {{0, 9}});  // the clip does not exist
        CHECK(window.places().empty());
        CHECK(changes == 0);
    }
    SUBCASE("one clip: Add brings an effect block; its controls stand below; every change reports a new version")
    {
        window.showState(loop, {{0, 4}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 1 clip"));
        CHECK(clips->text() == QStringLiteral("Beat (bar 5)"));
        // a clip without effects: Clip, + Add, Out — and a sentence saying what to do
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Out")});
        CHECK(path->boxes()[0].value == QStringLiteral("dry"));
        CHECK(path->isEnabled());
        CHECK(path->addPossible());
        CHECK(window.position() == ClipEffectWindow::kPositionClip);
        CHECK(on->isHidden());
        CHECK(remove2->isHidden());
        CHECK(pages->currentIndex() == 0);
        CHECK(emptyText->text().startsWith(QStringLiteral("No effects on this clip.")));
        CHECK(hintLine->isHidden());
        CHECK(showingChoice->isHidden());

        // --- Add: an echo, switched on and selected
        REQUIRE(window.newEffectBlock(ClipEcho{}));
        CHECK(changes == 1);
        CHECK(mostRecent == QStringLiteral("Clip effects"));
        REQUIRE(effectsIn(loop, 0, 1).series.size() == 1);
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().on);
        CHECK(effectsIn(loop, 0, 0).series.empty());  // the other clip of the same base stays
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Out")});
        CHECK(window.position() == 0);
        CHECK(path->selected() == 1);
        CHECK_FALSE(on->isHidden());
        CHECK(on->text() == QStringLiteral("Echo"));
        CHECK(on->checkState() == Qt::Checked);
        CHECK(pages->currentIndex() == 3);  // the page Echo
        CHECK(path->boxes()[1].value == QString::fromUtf8("1/8 dotted · 35 %"));
        CHECK(time->currentText() == QStringLiteral("1/8 dotted"));
        CHECK(timeMs->text() == QStringLiteral("450 ms"));  // 0.75 beats at 100 BPM

        feedback->setValue(70);
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().feedback == doctest::Approx(0.7));
        CHECK(feedback->maximum() == 90);  // above that an echo would never fade away
        time->setCurrentIndex(time->findText(QStringLiteral("1/4")));
        Q_EMIT time->activated(time->currentIndex());
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().time == EchoTime::Quarter);
        CHECK(timeMs->text() == QStringLiteral("600 ms"));
        CHECK(path->boxes()[1].value == QString::fromUtf8("1/4 · 35 %"));
        CHECK(changes == 3);

        // --- a reverb goes behind the selected effect block
        REQUIRE(window.newEffectBlock(ClipHall{}));
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Reverb"), QStringLiteral("Out")});
        CHECK(window.position() == 1);
        CHECK(on->text() == QStringLiteral("Reverb"));
        CHECK(pages->currentIndex() == 4);
        CHECK(decay->value() == 18);  // 1.8 s, the default
        CHECK(decayValue->text() == QStringLiteral("1.8 s"));
        decay->setValue(35);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().seconds == doctest::Approx(3.5));
        CHECK(decayValue->text() == QStringLiteral("3.5 s"));
        CHECK(changes == 5);
        // the same value once more reports nothing
        decay->setValue(35);
        CHECK(changes == 5);
        // during the drag only the display follows; it is reported on release
        mix->setSliderDown(true);
        mix->setValue(60);
        CHECK(mixValue->text() == QStringLiteral("60 %"));
        CHECK(changes == 5);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().mix == doctest::Approx(0.25));
        mix->setSliderDown(false);  // triggers sliderReleased
        CHECK(changes == 6);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().mix == doctest::Approx(0.6));

        // --- the check box: switched off, the effect block is dimmed in the chain and stays
        on->click();
        CHECK_FALSE(effectsIn(loop, 0, 1).value<ClipHall>().on);
        CHECK(effectsIn(loop, 0, 1).series.size() == 2);
        CHECK(path->boxes()[2].dimmed);
        CHECK(effectsIn(loop, 0, 1).anyOn());  // the echo is still on
        on->click();
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().on);
        CHECK_FALSE(path->boxes()[2].dimmed);

        // --- ← Move, and dragging back
        CHECK(left->isEnabled());
        CHECK_FALSE(right->isEnabled());
        left->click();
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Reverb"), QStringLiteral("Echo"), QStringLiteral("Out")});
        CHECK(window.position() == 0);
        CHECK(actual<ClipHall>(effectsIn(loop, 0, 1).series[0]));
        drag(*path, path->boxRect(1).center(), path->boxRect(2).center());
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Reverb"), QStringLiteral("Out")});
        CHECK(window.position() == 1);
        // a click on a box selects it; the fixed ones show no controls
        click(*path, path->boxRect(1).center());
        CHECK(window.position() == 0);
        CHECK(on->text() == QStringLiteral("Echo"));
        click(*path, path->boxRect(3).center());
        CHECK(window.position() == ClipEffectWindow::kPositionOut);
        CHECK(on->isHidden());
        CHECK(pages->currentIndex() == 0);
        CHECK(emptyText->text() == QStringLiteral("Click a block in the path to see its controls."));

        // --- Remove
        click(*path, path->boxRect(2).center());
        remove2->click();
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Out")});
        CHECK(window.position() == 0);
        remove2->click();
        CHECK(effectsIn(loop, 0, 1) == ClipEffects{});
        CHECK(window.position() == ClipEffectWindow::kPositionClip);
        CHECK_FALSE(window.removeEffectBlock());

        // --- the Filter (K3 a): Type, the cutoff in hertz, Resonance
        REQUIRE(window.newEffectBlock(ClipFilter{}));
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>() == ClipFilter{true, FilterKind::LowPass, 1000.0, 0.0});
        CHECK(pages->currentIndex() == 1);
        CHECK(on->text() == QStringLiteral("Filter"));
        CHECK(filterKind->currentText() == QStringLiteral("Low-pass"));
        CHECK(cutoffValue->text() == QStringLiteral("1.0 kHz"));
        CHECK(path->boxes()[1].value == QStringLiteral("Low-pass 1.0 kHz"));
        cutoff->setValue(cutoff->minimum());
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>().hz == doctest::Approx(kClipFilterHzMin));
        CHECK(cutoffValue->text() == QStringLiteral("40 Hz"));
        cutoff->setValue(cutoff->maximum());
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>().hz == doctest::Approx(kClipFilterHzMax));
        CHECK(cutoffValue->text() == QStringLiteral("18.0 kHz"));
        filterKind->setCurrentIndex(filterKind->findText(QStringLiteral("High-pass")));
        Q_EMIT filterKind->activated(filterKind->currentIndex());
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>().kind == FilterKind::HighPass);
        CHECK(path->boxes()[1].value == QStringLiteral("High-pass 18.0 kHz"));

        // --- at most eight (K4 a)
        while (effectsIn(loop, 0, 1).series.size() < static_cast<std::size_t>(kEffectBlocksMax))
            REQUIRE(window.newEffectBlock(ClipDistortion{}));
        CHECK_FALSE(window.newEffectBlock(ClipHall{}));
        CHECK(effectsIn(loop, 0, 1).series.size() == 8);
        CHECK_FALSE(path->addPossible());
        CHECK(path->addText() == QStringLiteral("8 of 8"));
        CHECK(drive->value() == 30);  // the default of the Distortion
    }
    SUBCASE("several clips with the same sequence: different values read mixed and a control sets them all")
    {
        effectsIn(loop, 0, 1).series = {ClipEcho{false, EchoTime::Half, 0.4, 0.3, 0.35}, ClipHall{true, 0.5, 4.0, 0.4, 0.5}};
        effectsIn(loop, 1, 0).series = {ClipEcho{}, ClipHall{}};
        window.showState(loop, {{0, 4}, {1, 0}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 2 clips"));
        CHECK(clips->text() == QString::fromUtf8("Beat (bar 5) · Lead (bar 1)"));
        CHECK(window.same() == std::vector<int>{0, 1});
        CHECK(hintLine->isHidden());  // the same order: no hint, no selection
        CHECK(showingChoice->isHidden());
        CHECK(window.position() == 0);  // the first effect block is selected
        CHECK(on->checkState() == Qt::Unchecked);
        CHECK(time->currentIndex() == -1);
        CHECK(timeMs->text().isEmpty());
        // the short value says which part differs: the time, not the mix
        // — and "≠" before it as soon as any value differs (finding Patrik S119, X5 a)
        CHECK(path->boxes()[1].value == QString::fromUtf8("≠ mixed · 35 %"));
        CHECK(path->boxes()[2].value == QString::fromUtf8("≠ mixed"));  // Decay and Mix both differ
        CHECK(path->boxes()[1].dimmed);  // switched off at the clip shown
        CHECK(path->boxes()[1].deviates);
        CHECK(path->boxes()[2].deviates);
        CHECK_FALSE(path->boxes()[0].deviates);  // Clip and Out never
        CHECK_FALSE(path->boxes()[3].deviates);
        // the tooltip names the controls as they are called in the window
        CHECK(path->boxes()[1].help ==
              QStringLiteral("Switched off: it stays in the path and is skipped\nDiffers between the clips: Time"));
        CHECK(path->boxes()[2].help == QStringLiteral("Differs between the clips: On/off, Decay, Mix"));
        {
            // only something differs that the short value does not show (Damping, Feedback): the box says so all the same
            Loop only = loop;
            effectsIn(only, 0, 1).series = {ClipEcho{true, EchoTime::DottedEighth, 0.16, 0.7, 0.3}};
            effectsIn(only, 1, 0).series = {ClipEcho{true, EchoTime::DottedEighth, 0.45, 0.3, 0.3}};
            window.showState(only, {{0, 4}, {1, 0}});
            CHECK(path->boxes()[1].value == QString::fromUtf8("≠ 1/8 dotted · 30 %"));
            CHECK(path->boxes()[1].deviates);
            CHECK(path->boxes()[1].help == QStringLiteral("Differs between the clips: Feedback, Damping"));
            // made equal: the sign is gone
            effectsIn(only, 0, 1).series = effectsIn(only, 1, 0).series;
            window.showState(only, {{0, 4}, {1, 0}});
            CHECK(path->boxes()[1].value == QString::fromUtf8("1/8 dotted · 30 %"));
            CHECK_FALSE(path->boxes()[1].deviates);
            CHECK(path->boxes()[1].help.isEmpty());
            // a clip alone differs from nothing
            window.showState(only, {{0, 4}});
            CHECK_FALSE(path->boxes()[1].deviates);
            window.showState(loop, {{0, 4}, {1, 0}});
        }
        // the area is tinted, and the short value stays cleanly readable on it (Patrik S119):
        // the contrast ratio according to WCAG, at least 7 to 1 in both the dark and the light theme
        const auto bright = [](const QColor& color) {
            const auto channel = [](double value) { return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4); };
            return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) + 0.0722 * channel(color.blueF());
        };
        const auto distance = [&bright](const QColor& a, const QColor& b) {
            const double x = bright(a);
            const double y = bright(b);
            return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
        };
        QPalette dark;
        dark.setColor(QPalette::Window, QColor(0x20, 0x20, 0x20));
        dark.setColor(QPalette::Base, QColor(0x2A, 0x2A, 0x2A));
        QPalette lightPalette;
        lightPalette.setColor(QPalette::Window, QColor(0xF0, 0xF0, 0xF0));
        lightPalette.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
        for (const QPalette& colors : {dark, lightPalette, path->palette()})
        {
            CHECK(SignalPath::deviationArea(colors) != colors.color(QPalette::Base));
            const double readable = distance(SignalPath::deviationText(colors), SignalPath::deviationArea(colors));
            MESSAGE("Short value on a tinted area: " << readable << " to 1");
            CHECK(readable >= 7.0);
        }

        window.selectPosition(1);
        CHECK(on->checkState() == Qt::PartiallyChecked);  // one on, one off
        CHECK(decayValue->text() == QStringLiteral("mixed"));
        CHECK(mixValue->text() == QStringLiteral("mixed"));
        // a click on "partly on" switches all on
        on->click();
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().on);
        CHECK(effectsIn(loop, 1, 0).value<ClipHall>().on);
        CHECK(on->checkState() == Qt::Checked);
        // the control sets the value for both; what it does not touch stays different
        decay->setValue(25);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().seconds == doctest::Approx(2.5));
        CHECK(effectsIn(loop, 1, 0).value<ClipHall>().seconds == doctest::Approx(2.5));
        CHECK(decayValue->text() == QStringLiteral("2.5 s"));
        CHECK(mixValue->text() == QStringLiteral("mixed"));
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().mix == doctest::Approx(0.5));
        CHECK(effectsIn(loop, 0, 0).series.empty());  // not marked: untouched
        // Add, Move and Remove apply to both
        REQUIRE(window.newEffectBlock(ClipFilter{}));
        CHECK(effectsIn(loop, 0, 1).series.size() == 3);
        CHECK(effectsIn(loop, 1, 0).series.size() == 3);
        REQUIRE(window.shiftEffectBlock(-1));
        CHECK(actual<ClipFilter>(effectsIn(loop, 0, 1).series[1]));
        CHECK(actual<ClipFilter>(effectsIn(loop, 1, 0).series[1]));
        REQUIRE(window.removeEffectBlock());
        CHECK(effectsIn(loop, 1, 0).series.size() == 2);
    }
    SUBCASE("several clips with different chains: the row shows one; those with the same sequence are set")
    {
        // Decision Patrik S118, K5 a
        effectsIn(loop, 0, 0).series = {ClipEcho{true, EchoTime::Eighth, 0.4, 0.3, 0.35}};
        effectsIn(loop, 0, 1).series = {ClipEcho{true, EchoTime::Quarter, 0.2, 0.3, 0.5}};
        effectsIn(loop, 1, 0).series = {ClipFilter{true, FilterKind::LowPass, 800.0, 0.0}, ClipHall{true, 0.5, 3.0, 0.4, 0.4}};
        const ClipEffects different = effectsIn(loop, 1, 0);
        window.showState(loop, {{0, 0}, {0, 4}, {1, 0}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 3 clips"));
        CHECK(window.showing() == 0);
        CHECK(window.same() == std::vector<int>{0, 1});
        CHECK_FALSE(hintLine->isHidden());
        CHECK(hint->text() == QStringLiteral("2 of 3 clips have this path.\nNot changed from here: Lead (bar 1)"));
        CHECK(match->text() == QStringLiteral("Use this path for all 3"));
        CHECK_FALSE(showingChoice->isHidden());
        CHECK(showingChoice->count() == 3);
        CHECK(showingChoice->currentText() == QStringLiteral("Beat (bar 1)"));
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Out")});

        // a control sets the two with this order; the third stays as it is
        feedback->setValue(60);
        CHECK(effectsIn(loop, 0, 0).value<ClipEcho>().feedback == doctest::Approx(0.6));
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().feedback == doctest::Approx(0.6));
        CHECK(effectsIn(loop, 1, 0) == different);
        // Add too
        REQUIRE(window.newEffectBlock(ClipHall{}));
        CHECK(effectsIn(loop, 0, 0).series.size() == 2);
        CHECK(effectsIn(loop, 0, 1).series.size() == 2);
        CHECK(effectsIn(loop, 1, 0) == different);
        CHECK(window.same() == std::vector<int>{0, 1});

        // --- Showing: the third clip — its chain, and only it is set
        showingChoice->setCurrentIndex(2);
        Q_EMIT showingChoice->activated(2);
        CHECK(window.showing() == 2);
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Filter"), QStringLiteral("Reverb"), QStringLiteral("Out")});
        CHECK(path->boxes()[1].value == QStringLiteral("Low-pass 800 Hz"));
        CHECK(window.same() == std::vector<int>{2});
        CHECK(hint->text() == QStringLiteral("1 of 3 clips has this path.\nNot changed from here: Beat (bar 1), Beat (bar 5)"));
        const ClipEffects first = effectsIn(loop, 0, 0);
        window.selectPosition(1);
        decay->setValue(50);
        CHECK(effectsIn(loop, 1, 0).value<ClipHall>().seconds == doctest::Approx(5.0));
        CHECK(effectsIn(loop, 0, 0) == first);

        // --- Copy, Paste and Reset apply to all; Copy remembers the one shown
        const int previous = changes;
        copy->click();
        CHECK(changes == previous);  // remembering changes nothing

        // --- Use this path for all: the chain shown with its values to all three
        match->click();
        CHECK(changes == previous + 1);
        CHECK(effectsIn(loop, 0, 0) == effectsIn(loop, 1, 0));
        CHECK(effectsIn(loop, 0, 1) == effectsIn(loop, 1, 0));
        CHECK(window.same() == std::vector<int>{0, 1, 2});
        CHECK(hintLine->isHidden());
        CHECK(showingChoice->isHidden());
        CHECK_FALSE(window.match());  // they already have it

        // Paste after a change to one: all the same again
        window.showState(loop, {{0, 0}});
        REQUIRE(window.reset());
        window.showState(loop, {{0, 0}, {0, 4}, {1, 0}});
        CHECK_FALSE(hintLine->isHidden());
        pasteButton->click();
        CHECK(effectsIn(loop, 0, 0) == effectsIn(loop, 1, 0));
        CHECK(hintLine->isHidden());
        back->click();
        CHECK(effectsIn(loop, 0, 0) == ClipEffects{});
        CHECK(effectsIn(loop, 0, 1) == ClipEffects{});
        CHECK(effectsIn(loop, 1, 0) == ClipEffects{});
    }
    SUBCASE("Copy; Paste and Reset")
    {
        effectsIn(loop, 0, 0).series = {ClipDistortion{true, 0.8, 0.2, 0.6}};
        window.showState(loop, {{0, 0}});
        CHECK_FALSE(pasteButton->isEnabled());  // nothing remembered yet
        CHECK(drive->value() == 80);
        copy->click();
        CHECK(pasteButton->isEnabled());
        CHECK(changes == 0);  // remembering changes nothing

        window.showState(loop, {{0, 4}, {1, 0}});
        pasteButton->click();
        CHECK(changes == 1);
        CHECK(effectsIn(loop, 0, 1) == effectsIn(loop, 0, 0));
        CHECK(effectsIn(loop, 1, 0) == effectsIn(loop, 0, 0));
        window.selectPosition(0);
        CHECK(drive->value() == 80);

        back->click();
        CHECK(changes == 2);
        CHECK(effectsIn(loop, 0, 1) == ClipEffects{});
        CHECK(effectsIn(loop, 1, 0) == ClipEffects{});
        CHECK(effectsIn(loop, 0, 0).value<ClipDistortion>().on);  // not marked
        back->click();  // already reset: nothing to report
        CHECK(changes == 2);
    }
    SUBCASE("the peak is in the header and in the box Out")
    {
        effectsIn(loop, 0, 1).series = {ClipHall{true, 0.55, 1.8, 0.4, 0.25}};
        window.showState(loop, {{0, 4}});
        CHECK(path->boxes().back().value == QString::fromUtf8("–"));
        window.setPeak(0.62);
        CHECK(path->boxes().back().value == QStringLiteral("Peak 0.62"));
        CHECK(window.position() == 0);  // the selection stays
        window.setPeak(-1.0);
        CHECK(path->boxes().back().value == QString::fromUtf8("–"));
    }
    SUBCASE("the image of the window")
    {
        effectsIn(loop, 0, 1).series = {ClipEcho{true, EchoTime::DottedEighth, 0.45, 0.3, 0.35}, ClipHall{true, 0.55, 1.8, 0.4, 0.25}};
        effectsIn(loop, 1, 0).series = {ClipEcho{true, EchoTime::DottedEighth, 0.45, 0.3, 0.2}, ClipHall{true, 0.55, 3.0, 0.4, 0.25}};
        window.showState(loop, {{0, 4}, {1, 0}});
        window.setPeak(0.62);
        window.setAttribute(Qt::WA_DontShowOnScreen);
        window.show();  // the layout is only settled after showing; nothing appears on the screen
        QCoreApplication::processEvents();
        const QImage image = window.grab().toImage();
        CHECK_FALSE(image.isNull());
        const QString file = qEnvironmentVariable("LUMIVIZ_CLIP_EFFECTS_IMAGE");
        if (!file.isEmpty()) CHECK(image.save(file));
        // three clips, one with a different chain
        effectsIn(loop, 0, 0).series = {ClipFilter{true, FilterKind::LowPass, 800.0, 0.0}, ClipHall{true, 0.5, 3.0, 0.4, 0.4},
                                       ClipEcho{false, EchoTime::Quarter, 0.4, 0.3, 0.2}};
        window.showState(loop, {{0, 4}, {1, 0}, {0, 0}});
        // the hint has been added: the window only grows once the layout has been computed anew
        for (int i = 0; i < 3; ++i) QCoreApplication::processEvents();
        if (!file.isEmpty())
        {
            const QFileInfo info(file);
            CHECK(window.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_differ.") + info.suffix())));
        }
    }
}

TEST_CASE("Loop Clip effects in the panel: Effects opens the window; it follows the markers; Undo brings back")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    // own settings: the panel remembers the most recently loaded file
    const QString org = QCoreApplication::organizationName();
    const QString name = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopClipEffekte"));
    QSettings().clear();
    {
        ServiceContainer services;
        services.registerSingleton<ICommandBus>([](ServiceContainer&) { return std::make_unique<CommandBus>(); });
        ICommandBus* bus = services.tryResolve<ICommandBus>();
        REQUIRE(bus != nullptr);

        LoopPanel panel(services);  // not shown: no window
        BarRuler* axis = panel.barRuler();
        REQUIRE(axis != nullptr);
        CHECK_FALSE(panel.openEffects(false));  // no loop loaded
        CHECK(panel.effectWindow() == nullptr);

        panel.fresh();
        REQUIRE(axis->newClip(0, 0));
        REQUIRE(axis->duplicateSelection());  // two clips of the same base: bar 0 and bar 4
        CHECK_FALSE(axis->marked().empty());

        // "Effects..." in the menu of the clip
        int requested = 0;
        QObject::connect(axis, &BarRuler::effectsRequested, axis, [&requested] { ++requested; });
        axis->mark({});
        CHECK_FALSE(axis->requestEffects());  // without a marked clip
        axis->mark({{0, 4}});
        // (the signal would open the window visibly — here without a window)
        REQUIRE(panel.openEffects(false));
        ClipEffectWindow* window = panel.effectWindow();
        REQUIRE(window != nullptr);
        CHECK(window->places() == std::vector<ClipPlace>{{0, 4}});

        auto* on = window->findChild<QCheckBox*>(QStringLiteral("fxBlockOn"));
        auto* header = window->findChild<QLabel*>(QStringLiteral("fxHead"));
        auto* hintLine = window->findChild<QWidget*>(QStringLiteral("fxDifferRow"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(on != nullptr);
        REQUIRE(header != nullptr);
        REQUIRE(hintLine != nullptr);
        REQUIRE(clipRow != nullptr);

        // a change in the window goes through the CommandBus of the panel
        REQUIRE(window->newEffectBlock(ClipHall{}));
        CHECK(panel.loop().channels[0].clips[1].effects.value<ClipHall>().on);
        CHECK(panel.loop().channels[0].clips[0].effects.series.empty());
        CHECK(bus->undoDescription() == "Clip effects");
        CHECK(panel.loopPlayer().loop() == panel.loop());  // what would be played has the effect
        CHECK(panel.unsaved());
        CHECK(on->checkState() == Qt::Checked);
        CHECK(window->position() == 0);  // the version came back: the new effect block is still selected

        // the window follows the marks: two clips, one without effects — different chains (K5 a)
        axis->mark({{0, 0}, {0, 4}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 2 clips"));
        CHECK(window->same().size() == 1);
        CHECK_FALSE(hintLine->isHidden());
        CHECK(clipRow->text().startsWith(QStringLiteral("2 clips selected · 1 with effects")));
        axis->mark({});
        CHECK(header->text() == QStringLiteral("No clip selected"));
        CHECK(clipRow->text().contains(QStringLiteral("Ctrl+click")));

        // Undo: the effect is gone again, the window shows it
        axis->mark({{0, 4}});
        CHECK(window->shownChain().value<ClipHall>().on);
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].clips[1].effects.series.empty());
        CHECK(window->shownChain().series.empty());
        CHECK(on->isHidden());
        REQUIRE(bus->redo());
        CHECK(window->shownChain().value<ClipHall>().on);

        // the effects travel with the clip: moving and copying in the panel
        std::vector<ClipPlace> places = {{0, 4}};
        Loop shifted = panel.loop();
        REQUIRE(shiftClips(shifted, places, 0, 8));
        panel.edit(shifted, QStringLiteral("Move clip"));
        CHECK(panel.loop().channels[0].clips[1].startBar == 12);
        CHECK(panel.loop().channels[0].clips[1].effects.value<ClipHall>().on);

        // New: the window no longer has a clip
        panel.fresh();
        CHECK(header->text() == QStringLiteral("No clip selected"));
        (void)requested;
    }
    QSettings().clear();
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(name);
}
