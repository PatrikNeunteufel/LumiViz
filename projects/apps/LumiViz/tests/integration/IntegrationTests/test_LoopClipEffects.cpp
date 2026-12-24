/**
 ****************************************************************************************
 * @file   test_LoopClipEffekte.cpp
 * @brief  Loop: das Fenster „Clip effects" und sein Weg ins Loop-Panel
 *         (docs/audio/Loop_Konzept.md §4g, Stufe 12d; §4j, Stufe 16d —
 *         die Zeile Signal path, Entscheide Patrik K3 a, K4 a, K5 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_CLIP_EFFEKTE_BILD=<datei.png>`
 * legt zwei Bilder des Fensters ab: zwei Clips mit derselben Reihe, und (mit
 * `_differ` im Namen) drei Clips mit verschiedenen Reihen.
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

/// Drums: A ab Takt 0 und noch einmal ab Takt 4; Lead: B ab Takt 0. 100 BPM.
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

void mouse(QWidget& target, QEvent::Type art, QPoint place, Qt::MouseButton key, Qt::MouseButtons keys)
{
    QMouseEvent event(art, QPointF(place), QPointF(target.mapToGlobal(place)), key, keys, Qt::NoModifier);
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

template <class Art>
bool actual(const ClipEffectBlock& effectBlock)
{
    return std::holds_alternative<Art>(effectBlock);
}

}  // namespace

TEST_CASE("Loop Clip effects: the window shows the chain of the marked clips — Add; check mark; Move; Remove; controls")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ClipEffectWindow window;  // nicht gezeigt
    Loop loop = windowLoop();
    int changes = 0;
    QString mostRecent;
    QObject::connect(&window, &ClipEffectWindow::edited, &window, [&](const Loop& fresh, const QString& was) {
        ++changes;
        mostRecent = was;
        loop = fresh;
        window.showState(loop, window.places());  // wie das Panel: die Fassung kommt zurueck
    });

    SignalPath* path = window.signalPath();
    REQUIRE(path != nullptr);
    path->resize(1200, 40);  // breit genug fuer eine Zeile
    auto* header = window.findChild<QLabel*>(QStringLiteral("fxHead"));
    auto* clips = window.findChild<QLabel*>(QStringLiteral("fxClips"));
    auto* an = window.findChild<QCheckBox*>(QStringLiteral("fxBlockOn"));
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
    auto* filterArt = window.findChild<QComboBox*>(QStringLiteral("fxFilterType"));
    auto* cutoff = window.findChild<QSlider*>(QStringLiteral("fxFilterCutoff"));
    auto* cutoffValue = window.findChild<QLabel*>(QStringLiteral("fxFilterCutoffValue"));
    auto* left = window.findChild<QPushButton*>(QStringLiteral("fxBlockLeft"));
    auto* right = window.findChild<QPushButton*>(QStringLiteral("fxBlockRight"));
    auto* remove2 = window.findChild<QPushButton*>(QStringLiteral("fxBlockRemove"));
    auto* copy = window.findChild<QPushButton*>(QStringLiteral("fxCopy"));
    auto* pasteButton = window.findChild<QPushButton*>(QStringLiteral("fxPaste"));
    auto* back = window.findChild<QPushButton*>(QStringLiteral("fxReset"));
    for (QObject* part : std::initializer_list<QObject*>{header, clips, an, pages, emptyText, showingChoice, hintLine, hint, match,
                                                         time, timeMs, feedback, decay, decayValue, mix, mixValue, drive, filterArt,
                                                         cutoff, cutoffValue, left, right, remove2, copy, pasteButton, back})
        REQUIRE(part != nullptr);
    CHECK(window.findChild<QLabel*>(QStringLiteral("fxPathHint")) != nullptr);  // sagt, dass man klicken und ziehen kann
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
        CHECK(an->isHidden());
        CHECK_FALSE(back->isEnabled());
        CHECK_FALSE(window.reset());
        CHECK_FALSE(window.newEffectBlock(ClipEcho{}));
        window.showState(loop, {{0, 9}});  // den Clip gibt es nicht
        CHECK(window.places().empty());
        CHECK(changes == 0);
    }
    SUBCASE("one clip: Add brings an effect block; its controls stand below; every change reports a new version")
    {
        window.showState(loop, {{0, 4}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 1 clip"));
        CHECK(clips->text() == QStringLiteral("Beat (bar 5)"));
        // ein Clip ohne Effekte: Clip, + Add, Out — und ein Satz, was zu tun ist
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Out")});
        CHECK(path->boxes()[0].value == QStringLiteral("dry"));
        CHECK(path->isEnabled());
        CHECK(path->addPossible());
        CHECK(window.position() == ClipEffectWindow::kPositionClip);
        CHECK(an->isHidden());
        CHECK(remove2->isHidden());
        CHECK(pages->currentIndex() == 0);
        CHECK(emptyText->text().startsWith(QStringLiteral("No effects on this clip.")));
        CHECK(hintLine->isHidden());
        CHECK(showingChoice->isHidden());

        // --- Add: ein Echo, eingeschaltet und gewaehlt
        REQUIRE(window.newEffectBlock(ClipEcho{}));
        CHECK(changes == 1);
        CHECK(mostRecent == QStringLiteral("Clip effects"));
        REQUIRE(effectsIn(loop, 0, 1).series.size() == 1);
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().an);
        CHECK(effectsIn(loop, 0, 0).series.empty());  // der andere Clip derselben Basis bleibt
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Out")});
        CHECK(window.position() == 0);
        CHECK(path->selected() == 1);
        CHECK_FALSE(an->isHidden());
        CHECK(an->text() == QStringLiteral("Echo"));
        CHECK(an->checkState() == Qt::Checked);
        CHECK(pages->currentIndex() == 3);  // die Seite Echo
        CHECK(path->boxes()[1].value == QString::fromUtf8("1/8 dotted · 35 %"));
        CHECK(time->currentText() == QStringLiteral("1/8 dotted"));
        CHECK(timeMs->text() == QStringLiteral("450 ms"));  // 0,75 Schlaege bei 100 BPM

        feedback->setValue(70);
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().feedback == doctest::Approx(0.7));
        CHECK(feedback->maximum() == 90);  // darueber klaenge ein Echo nie aus
        time->setCurrentIndex(time->findText(QStringLiteral("1/4")));
        Q_EMIT time->activated(time->currentIndex());
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().time == EchoTime::Quarter);
        CHECK(timeMs->text() == QStringLiteral("600 ms"));
        CHECK(path->boxes()[1].value == QString::fromUtf8("1/4 · 35 %"));
        CHECK(changes == 3);

        // --- ein Reverb kommt hinter den gewaehlten Baustein
        REQUIRE(window.newEffectBlock(ClipHall{}));
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Reverb"), QStringLiteral("Out")});
        CHECK(window.position() == 1);
        CHECK(an->text() == QStringLiteral("Reverb"));
        CHECK(pages->currentIndex() == 4);
        CHECK(decay->value() == 18);  // 1,8 s, die Vorgabe
        CHECK(decayValue->text() == QStringLiteral("1.8 s"));
        decay->setValue(35);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().seconds == doctest::Approx(3.5));
        CHECK(decayValue->text() == QStringLiteral("3.5 s"));
        CHECK(changes == 5);
        // derselbe Wert noch einmal meldet nichts
        decay->setValue(35);
        CHECK(changes == 5);
        // im Zug laeuft nur die Anzeige mit; gemeldet wird beim Loslassen
        mix->setSliderDown(true);
        mix->setValue(60);
        CHECK(mixValue->text() == QStringLiteral("60 %"));
        CHECK(changes == 5);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().mix == doctest::Approx(0.25));
        mix->setSliderDown(false);  // loest sliderReleased aus
        CHECK(changes == 6);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().mix == doctest::Approx(0.6));

        // --- der Haken: ausgeschaltet steht der Baustein matt in der Reihe und bleibt
        an->click();
        CHECK_FALSE(effectsIn(loop, 0, 1).value<ClipHall>().an);
        CHECK(effectsIn(loop, 0, 1).series.size() == 2);
        CHECK(path->boxes()[2].matt);
        CHECK(effectsIn(loop, 0, 1).anyOn());  // das Echo ist noch an
        an->click();
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().an);
        CHECK_FALSE(path->boxes()[2].matt);

        // --- ← Move, und ziehen zurueck
        CHECK(left->isEnabled());
        CHECK_FALSE(right->isEnabled());
        left->click();
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Reverb"), QStringLiteral("Echo"), QStringLiteral("Out")});
        CHECK(window.position() == 0);
        CHECK(actual<ClipHall>(effectsIn(loop, 0, 1).series[0]));
        drag(*path, path->boxRect(1).center(), path->boxRect(2).center());
        CHECK(names() == QStringList{QStringLiteral("Clip"), QStringLiteral("Echo"), QStringLiteral("Reverb"), QStringLiteral("Out")});
        CHECK(window.position() == 1);
        // ein Klick auf einen Kasten waehlt ihn; die festen zeigen keine Regler
        click(*path, path->boxRect(1).center());
        CHECK(window.position() == 0);
        CHECK(an->text() == QStringLiteral("Echo"));
        click(*path, path->boxRect(3).center());
        CHECK(window.position() == ClipEffectWindow::kPositionOut);
        CHECK(an->isHidden());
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

        // --- der Filter (K3 a): Type, die Grenze in Hertz, Resonance
        REQUIRE(window.newEffectBlock(ClipFilter{}));
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>() == ClipFilter{true, FilterArt::LowPass, 1000.0, 0.0});
        CHECK(pages->currentIndex() == 1);
        CHECK(an->text() == QStringLiteral("Filter"));
        CHECK(filterArt->currentText() == QStringLiteral("Low-pass"));
        CHECK(cutoffValue->text() == QStringLiteral("1.0 kHz"));
        CHECK(path->boxes()[1].value == QStringLiteral("Low-pass 1.0 kHz"));
        cutoff->setValue(cutoff->minimum());
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>().hz == doctest::Approx(kClipFilterHzMin));
        CHECK(cutoffValue->text() == QStringLiteral("40 Hz"));
        cutoff->setValue(cutoff->maximum());
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>().hz == doctest::Approx(kClipFilterHzMax));
        CHECK(cutoffValue->text() == QStringLiteral("18.0 kHz"));
        filterArt->setCurrentIndex(filterArt->findText(QStringLiteral("High-pass")));
        Q_EMIT filterArt->activated(filterArt->currentIndex());
        CHECK(effectsIn(loop, 0, 1).value<ClipFilter>().art == FilterArt::HighPass);
        CHECK(path->boxes()[1].value == QStringLiteral("High-pass 18.0 kHz"));

        // --- hoechstens acht (K4 a)
        while (effectsIn(loop, 0, 1).series.size() < static_cast<std::size_t>(kEffectBlocksMax))
            REQUIRE(window.newEffectBlock(ClipDistortion{}));
        CHECK_FALSE(window.newEffectBlock(ClipHall{}));
        CHECK(effectsIn(loop, 0, 1).series.size() == 8);
        CHECK_FALSE(path->addPossible());
        CHECK(path->addText() == QStringLiteral("8 of 8"));
        CHECK(drive->value() == 30);  // die Vorgabe der Distortion
    }
    SUBCASE("several clips with the same sequence: different values read mixed and a control sets them all")
    {
        effectsIn(loop, 0, 1).series = {ClipEcho{false, EchoTime::Half, 0.4, 0.3, 0.35}, ClipHall{true, 0.5, 4.0, 0.4, 0.5}};
        effectsIn(loop, 1, 0).series = {ClipEcho{}, ClipHall{}};
        window.showState(loop, {{0, 4}, {1, 0}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 2 clips"));
        CHECK(clips->text() == QString::fromUtf8("Beat (bar 5) · Lead (bar 1)"));
        CHECK(window.same() == std::vector<int>{0, 1});
        CHECK(hintLine->isHidden());  // dieselbe Folge: kein Hinweis, keine Wahl
        CHECK(showingChoice->isHidden());
        CHECK(window.position() == 0);  // der erste Baustein ist gewaehlt
        CHECK(an->checkState() == Qt::Unchecked);
        CHECK(time->currentIndex() == -1);
        CHECK(timeMs->text().isEmpty());
        // der Kurzwert sagt, welcher Teil abweicht: die Zeit, nicht der Mix
        // — und „≠“ davor, sobald irgendein Wert abweicht (Befund Patrik S119, X5 a)
        CHECK(path->boxes()[1].value == QString::fromUtf8("≠ mixed · 35 %"));
        CHECK(path->boxes()[2].value == QString::fromUtf8("≠ mixed"));  // Decay und Mix weichen beide ab
        CHECK(path->boxes()[1].matt);  // beim gezeigten Clip ausgeschaltet
        CHECK(path->boxes()[1].deviates);
        CHECK(path->boxes()[2].deviates);
        CHECK_FALSE(path->boxes()[0].deviates);  // Clip und Out nie
        CHECK_FALSE(path->boxes()[3].deviates);
        // der Tooltip nennt die Regler, wie sie im Fenster heissen
        CHECK(path->boxes()[1].help ==
              QStringLiteral("Switched off: it stays in the path and is skipped\nDiffers between the clips: Time"));
        CHECK(path->boxes()[2].help == QStringLiteral("Differs between the clips: On/off, Decay, Mix"));
        {
            // weicht nur ab, was der Kurzwert nicht zeigt (Damping, Feedback): der Kasten sagt es trotzdem
            Loop only = loop;
            effectsIn(only, 0, 1).series = {ClipEcho{true, EchoTime::DottedEighth, 0.16, 0.7, 0.3}};
            effectsIn(only, 1, 0).series = {ClipEcho{true, EchoTime::DottedEighth, 0.45, 0.3, 0.3}};
            window.showState(only, {{0, 4}, {1, 0}});
            CHECK(path->boxes()[1].value == QString::fromUtf8("≠ 1/8 dotted · 30 %"));
            CHECK(path->boxes()[1].deviates);
            CHECK(path->boxes()[1].help == QStringLiteral("Differs between the clips: Feedback, Damping"));
            // gleichgestellt: das Zeichen ist weg
            effectsIn(only, 0, 1).series = effectsIn(only, 1, 0).series;
            window.showState(only, {{0, 4}, {1, 0}});
            CHECK(path->boxes()[1].value == QString::fromUtf8("1/8 dotted · 30 %"));
            CHECK_FALSE(path->boxes()[1].deviates);
            CHECK(path->boxes()[1].help.isEmpty());
            // ein Clip allein weicht von nichts ab
            window.showState(only, {{0, 4}});
            CHECK_FALSE(path->boxes()[1].deviates);
            window.showState(loop, {{0, 4}, {1, 0}});
        }
        // die Flaeche ist getoent, und der Kurzwert bleibt darauf sauber zu lesen (Patrik S119):
        // der Abstand der Helligkeiten nach WCAG, im dunklen wie im hellen Design mindestens 7 zu 1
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
        CHECK(an->checkState() == Qt::PartiallyChecked);  // einer an, einer aus
        CHECK(decayValue->text() == QStringLiteral("mixed"));
        CHECK(mixValue->text() == QStringLiteral("mixed"));
        // ein Klick auf „teils an" schaltet alle an
        an->click();
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().an);
        CHECK(effectsIn(loop, 1, 0).value<ClipHall>().an);
        CHECK(an->checkState() == Qt::Checked);
        // der Regler setzt den Wert fuer beide; was er nicht beruehrt, bleibt verschieden
        decay->setValue(25);
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().seconds == doctest::Approx(2.5));
        CHECK(effectsIn(loop, 1, 0).value<ClipHall>().seconds == doctest::Approx(2.5));
        CHECK(decayValue->text() == QStringLiteral("2.5 s"));
        CHECK(mixValue->text() == QStringLiteral("mixed"));
        CHECK(effectsIn(loop, 0, 1).value<ClipHall>().mix == doctest::Approx(0.5));
        CHECK(effectsIn(loop, 0, 0).series.empty());  // nicht markiert: unberuehrt
        // Add, Move und Remove gelten fuer beide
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
        // Entscheid Patrik S118, K5 a
        effectsIn(loop, 0, 0).series = {ClipEcho{true, EchoTime::Eighth, 0.4, 0.3, 0.35}};
        effectsIn(loop, 0, 1).series = {ClipEcho{true, EchoTime::Quarter, 0.2, 0.3, 0.5}};
        effectsIn(loop, 1, 0).series = {ClipFilter{true, FilterArt::LowPass, 800.0, 0.0}, ClipHall{true, 0.5, 3.0, 0.4, 0.4}};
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

        // ein Regler stellt die beiden mit dieser Folge; der dritte bleibt, wie er ist
        feedback->setValue(60);
        CHECK(effectsIn(loop, 0, 0).value<ClipEcho>().feedback == doctest::Approx(0.6));
        CHECK(effectsIn(loop, 0, 1).value<ClipEcho>().feedback == doctest::Approx(0.6));
        CHECK(effectsIn(loop, 1, 0) == different);
        // Add auch
        REQUIRE(window.newEffectBlock(ClipHall{}));
        CHECK(effectsIn(loop, 0, 0).series.size() == 2);
        CHECK(effectsIn(loop, 0, 1).series.size() == 2);
        CHECK(effectsIn(loop, 1, 0) == different);
        CHECK(window.same() == std::vector<int>{0, 1});

        // --- Showing: der dritte Clip — seine Reihe, und nur er wird gestellt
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

        // --- Copy, Paste und Reset gelten fuer alle; Copy merkt den gezeigten
        const int previous = changes;
        copy->click();
        CHECK(changes == previous);  // merken aendert nichts

        // --- Use this path for all: die gezeigte Reihe mit ihren Werten auf alle drei
        match->click();
        CHECK(changes == previous + 1);
        CHECK(effectsIn(loop, 0, 0) == effectsIn(loop, 1, 0));
        CHECK(effectsIn(loop, 0, 1) == effectsIn(loop, 1, 0));
        CHECK(window.same() == std::vector<int>{0, 1, 2});
        CHECK(hintLine->isHidden());
        CHECK(showingChoice->isHidden());
        CHECK_FALSE(window.match());  // sie haben sie schon

        // Paste nach einer Aenderung an einem: wieder alle gleich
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
        CHECK_FALSE(pasteButton->isEnabled());  // noch nichts gemerkt
        CHECK(drive->value() == 80);
        copy->click();
        CHECK(pasteButton->isEnabled());
        CHECK(changes == 0);  // merken aendert nichts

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
        CHECK(effectsIn(loop, 0, 0).value<ClipDistortion>().an);  // nicht markiert
        back->click();  // schon zurueckgesetzt: nichts zu melden
        CHECK(changes == 2);
    }
    SUBCASE("the peak is in the header and in the box Out")
    {
        effectsIn(loop, 0, 1).series = {ClipHall{true, 0.55, 1.8, 0.4, 0.25}};
        window.showState(loop, {{0, 4}});
        CHECK(path->boxes().back().value == QString::fromUtf8("–"));
        window.setPeak(0.62);
        CHECK(path->boxes().back().value == QStringLiteral("Peak 0.62"));
        CHECK(window.position() == 0);  // die Wahl bleibt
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
        window.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        const QImage image = window.grab().toImage();
        CHECK_FALSE(image.isNull());
        const QString file = qEnvironmentVariable("LUMIVIZ_CLIP_EFFEKTE_BILD");
        if (!file.isEmpty()) CHECK(image.save(file));
        // drei Clips, einer mit einer anderen Reihe
        effectsIn(loop, 0, 0).series = {ClipFilter{true, FilterArt::LowPass, 800.0, 0.0}, ClipHall{true, 0.5, 3.0, 0.4, 0.4},
                                       ClipEcho{false, EchoTime::Quarter, 0.4, 0.3, 0.2}};
        window.showState(loop, {{0, 4}, {1, 0}, {0, 0}});
        // der Hinweis ist dazugekommen: das Fenster waechst erst, wenn das Layout neu gerechnet hat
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
    // eigene Einstellungen: das Panel merkt sich die zuletzt geladene Datei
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

        LoopPanel panel(services);  // nicht gezeigt: kein Fenster
        BarRuler* axis = panel.barRuler();
        REQUIRE(axis != nullptr);
        CHECK_FALSE(panel.openEffects(false));  // kein Loop geladen
        CHECK(panel.effectWindow() == nullptr);

        panel.fresh();
        REQUIRE(axis->newClip(0, 0));
        REQUIRE(axis->duplicateSelection());  // zwei Clips derselben Basis: Takt 0 und Takt 4
        CHECK_FALSE(axis->marked().empty());

        // „Effects..." im Menue des Clips
        int requested = 0;
        QObject::connect(axis, &BarRuler::effectsRequested, axis, [&requested] { ++requested; });
        axis->mark({});
        CHECK_FALSE(axis->requestEffects());  // ohne markierten Clip
        axis->mark({{0, 4}});
        // (das Signal oeffnete das Fenster sichtbar — hier ohne Fenster)
        REQUIRE(panel.openEffects(false));
        ClipEffectWindow* window = panel.effectWindow();
        REQUIRE(window != nullptr);
        CHECK(window->places() == std::vector<ClipPlace>{{0, 4}});

        auto* an = window->findChild<QCheckBox*>(QStringLiteral("fxBlockOn"));
        auto* header = window->findChild<QLabel*>(QStringLiteral("fxHead"));
        auto* hintLine = window->findChild<QWidget*>(QStringLiteral("fxDifferRow"));
        auto* clipRow = panel.findChild<QLabel*>(QStringLiteral("loopClip"));
        REQUIRE(an != nullptr);
        REQUIRE(header != nullptr);
        REQUIRE(hintLine != nullptr);
        REQUIRE(clipRow != nullptr);

        // eine Aenderung im Fenster laeuft ueber den CommandBus des Panels
        REQUIRE(window->newEffectBlock(ClipHall{}));
        CHECK(panel.loop().channels[0].clips[1].effects.value<ClipHall>().an);
        CHECK(panel.loop().channels[0].clips[0].effects.series.empty());
        CHECK(bus->undoDescription() == "Clip effects");
        CHECK(panel.loopPlayer().loop() == panel.loop());  // was gespielt wuerde, hat den Effekt
        CHECK(panel.unsaved());
        CHECK(an->checkState() == Qt::Checked);
        CHECK(window->position() == 0);  // die Fassung kam zurueck: der neue Baustein ist noch gewaehlt

        // das Fenster folgt den Marken: zwei Clips, einer ohne Effekte — verschiedene Reihen (K5 a)
        axis->mark({{0, 0}, {0, 4}});
        CHECK(header->text() == QString::fromUtf8("Signal path — 2 clips"));
        CHECK(window->same().size() == 1);
        CHECK_FALSE(hintLine->isHidden());
        CHECK(clipRow->text().startsWith(QStringLiteral("2 clips selected · 1 with effects")));
        axis->mark({});
        CHECK(header->text() == QStringLiteral("No clip selected"));
        CHECK(clipRow->text().contains(QStringLiteral("Ctrl+click")));

        // Undo: der Effekt ist wieder weg, das Fenster zeigt es
        axis->mark({{0, 4}});
        CHECK(window->shownChain().value<ClipHall>().an);
        REQUIRE(bus->undo());
        CHECK(panel.loop().channels[0].clips[1].effects.series.empty());
        CHECK(window->shownChain().series.empty());
        CHECK(an->isHidden());
        REQUIRE(bus->redo());
        CHECK(window->shownChain().value<ClipHall>().an);

        // die Effekte reisen mit dem Clip: verschieben und kopieren im Panel
        std::vector<ClipPlace> places = {{0, 4}};
        Loop shifted = panel.loop();
        REQUIRE(shiftClips(shifted, places, 0, 8));
        panel.edit(shifted, QStringLiteral("Move clip"));
        CHECK(panel.loop().channels[0].clips[1].startBar == 12);
        CHECK(panel.loop().channels[0].clips[1].effects.value<ClipHall>().an);

        // New: das Fenster hat keinen Clip mehr
        panel.fresh();
        CHECK(header->text() == QStringLiteral("No clip selected"));
        (void)requested;
    }
    QSettings().clear();
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(name);
}
