/**
 ****************************************************************************************
 * @file   test_LoopKernEditor.cpp
 * @brief  Loop, Stufe 31g: eine Kern-Schicht im Creator bearbeiten — Regler, Liste,
 *         Haken, Zahlenfeld, Kurveneditor, Koerper, Retune, Play at
 *         (docs/audio/Instrumente_IC_Konzept.md §6a, Spielweisen_Konzept.md UF12 a)
 *
 * @author Patrik Neunteufel
 * @date   December 2026
 *
 * @details
 * Durch den Creator, wie im Programm; ohne Ton und ohne gezeigtes Fenster.
 * `LUMIVIZ_KERN_EDITOR_BILD=<datei.png>` legt zwei Bilder ab: den Fluegel mit einer
 * geaenderten Kurve und (mit `_retune`) die Marimba mit veralteten gestimmten Werten.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentCore/Strike.hpp"
#include "InstrumentModels/Cores.hpp"
#include "UI/widgets/OperationHelp.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/CoreView.hpp"
#include "loop/CoreCurveEditor.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTemporaryDir>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <thread>
#include <variant>

using namespace lumi::loop;
namespace core_models = lumi::core_models;

namespace
{

void mouse(QWidget& target, QEvent::Type art, QPointF place, Qt::MouseButton key, Qt::MouseButtons keys,
          Qt::KeyboardModifiers add = Qt::NoModifier)
{
    QMouseEvent event(art, place, target.mapToGlobal(place), key, keys, add);
    QCoreApplication::sendEvent(&target, &event);
}

void drag(QWidget& target, QPointF from, QPointF to, Qt::KeyboardModifiers add = Qt::NoModifier)
{
    mouse(target, QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseMove, to, Qt::NoButton, Qt::LeftButton, add);
    mouse(target, QEvent::MouseButtonRelease, to, Qt::LeftButton, Qt::NoButton, add);
}

/// Rechtsklick; gewaehlt wird der Eintrag, der so beginnt.
void right(QWidget& target, QPointF place, const QString& entry)
{
    bool found = false;
    lumi::ui::setMenuObserverForTests([&](QMenu& menu) -> QAction* {
        for (QAction* a : menu.actions())
            if (a->text().startsWith(entry) && a->isEnabled())
            {
                found = true;
                return a;
            }
        return nullptr;
    });
    QContextMenuEvent event(QContextMenuEvent::Mouse, place.toPoint(), target.mapToGlobal(place.toPoint()));
    QCoreApplication::sendEvent(&target, &event);
    lumi::ui::setMenuObserverForTests({});
    CAPTURE(entry.toStdString());
    CHECK(found);
}

const core_models::Values& values(const InstrumentCreator& c)
{
    return c.instrument().layers.front().coreValues;
}

QString marker(const CoreView& view, const char* name)
{
    const auto* m = view.findChild<QLabel*>(QStringLiteral("creatorCoreEvidence_") + QLatin1String(name));
    return m != nullptr ? m->text() : QStringLiteral("(keine)");
}

struct OwnFolder
{
    QTemporaryDir tmp;
    OwnFolder() { setOwnInstrumentFolderForTests(QDir(tmp.path()).filePath(QStringLiteral("instruments"))); }
    ~OwnFolder() { setOwnInstrumentFolderForTests(QString()); }
};

}  // namespace

TEST_CASE("Loop core editor 31g: the grand piano — controls; number field; curve editor with the mouse; Reset; body; Play at; Save as (LUMIVIZ_KERN_EDITOR_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFolder folder;
    Instrument grandPiano;
    REQUIRE_MESSAGE(holeInstrument(QStringLiteral("grand_piano"), grandPiano), "grand_piano not found — start from the project root");

    InstrumentCreator creator;
    creator.openInstrument(grandPiano);
    CoreView* view = creator.coreView();
    REQUIRE(view != nullptr);
    CHECK_FALSE(creator.changed());

    // --- eine Zahl: der Regler, die Marke, zurueck auf den alten Wert mit dem alten Beleg
    QSlider* soft = view->sliderOf(QStringLiteral("softFactor"));
    REQUIRE(soft != nullptr);
    const double softBefore = values(creator).number("softFactor");
    const QString evidenceBefore = marker(*view, "softFactor");
    soft->setValue(soft->value() > 500 ? 200 : 800);
    CHECK(values(creator).number("softFactor") != softBefore);
    CHECK(marker(*view, "softFactor") == QStringLiteral("Set by you"));
    CHECK(view->sliderOf(QStringLiteral("softFactor")) == soft);  // nicht neu gebaut
    CHECK(creator.changed());

    // --- eine Taste: das Zahlenfeld
    auto* ab = view->findChild<QSpinBox*>(QStringLiteral("creatorCoreNumber_undampedFrom"));
    REQUIRE(ab != nullptr);
    CHECK(ab->value() == 89);
    CHECK(ab->text() == QStringLiteral("F6 (89)"));
    ab->setValue(91);
    CHECK(values(creator).integer("undampedFrom") == 91);
    creator.reset();
    CHECK_FALSE(creator.changed());
    CHECK(ab->value() == 89);
    CHECK(marker(*view, "softFactor") == evidenceBefore);

    // --- eine Kurve: ein Klick auf ihre Zeile oeffnet sie rechts
    CHECK_FALSE(view->selectedCurve().isEmpty());  // die erste steht schon da
    auto* image = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_decay"));
    REQUIRE(image != nullptr);
    mouse(*image, QEvent::MouseButtonPress, {5, 5}, Qt::LeftButton, Qt::LeftButton);
    CHECK(view->selectedCurve() == QStringLiteral("decay"));
    CHECK_FALSE(view->curveField()->isHidden());
    CoreCurveEditor* editor = view->curveEditor();
    editor->resize(600, 260);
    const core_models::Curve previous = values(creator).curve("decay");
    REQUIRE(previous.points.size() >= 3);
    CHECK(editor->curve() == previous);
    const core_models::ParameterSpec& spec = *core_models::findSpec(core_models::cores().type("hammerString")->table, "decay");

    // ein Zug an einem Punkt mit Shift: nur der Wert; gemeldet beim Loslassen
    const core_models::NoteValue point = previous.points[1];
    const QPointF place = editor->placeOf(point.note, point.value);
    CHECK(editor->noteAn(place.x()) == point.note);
    drag(*editor, place, place + QPointF(80, -30), Qt::ShiftModifier);
    const core_models::Curve dragged = values(creator).curve("decay");
    REQUIRE(dragged.points.size() == previous.points.size());
    CHECK(dragged.points[1].note == point.note);
    CHECK(dragged.points[1].value > point.value);
    CHECK(dragged.points[0] == previous.points[0]);
    CHECK(dragged.evidenceLevel == core_models::EvidenceLevel::Open);
    CHECK(marker(*view, "decay") == QStringLiteral("Set by you"));
    auto* origin = creator.findChild<QLabel*>(QStringLiteral("creatorCoreCurveOrigin"));
    REQUIRE(origin != nullptr);
    CHECK(origin->text().contains(QStringLiteral("by hand")));

    // waagrecht haelt ein Punkt vor seinem Nachbarn an
    const core_models::NoteValue here = dragged.points[1];
    drag(*editor, editor->placeOf(here.note, here.value), {editor->width() - 1.0, 60.0});
    CHECK(values(creator).curve("decay").points[1].note == previous.points[2].note - 1);
    CHECK(values(creator).curve("decay").points.size() == previous.points.size());

    // Doppelklick: ein neuer Punkt; Rechtsklick: ihn entfernen, einer Taste einen eigenen Wert geben und nehmen
    auto* back = creator.findChild<QPushButton*>(QStringLiteral("creatorCoreCurveReset"));
    REQUIRE(back != nullptr);
    CHECK(back->isEnabled());
    back->click();
    CHECK(values(creator).curve("decay") == previous);
    CHECK(values(creator).curve("decay").evidenceLevel == previous.evidenceLevel);
    CHECK(values(creator).curve("decay").sources == previous.sources);
    CHECK_FALSE(back->isEnabled());
    CHECK_FALSE(creator.changed());
    int free = 40;  // eine Taste ohne Punkt weit genug daneben
    const auto nearest = [&](int note) {
        return std::any_of(previous.points.begin(), previous.points.end(), [note](const core_models::NoteValue& p) { return std::abs(p.note - note) < 3; });
    };
    while (nearest(free)) ++free;
    const QPointF beside = editor->placeOf(free, core_models::valueAtNote(previous, free, spec.scale)) + QPointF(0, -25);
    mouse(*editor, QEvent::MouseButtonDblClick, beside, Qt::LeftButton, Qt::LeftButton);
    REQUIRE(values(creator).curve("decay").points.size() == previous.points.size() + 1);
    right(*editor, editor->placeOf(free, core_models::valueAtNote(values(creator).curve("decay"), free, spec.scale)), QStringLiteral("Remove point"));
    CHECK(values(creator).curve("decay") == previous);
    right(*editor, beside, QStringLiteral("Give"));
    REQUIRE(values(creator).curve("decay").deviations.size() == previous.deviations.size() + 1);
    CHECK(core_models::valueAtNote(values(creator).curve("decay"), free, spec.scale) > core_models::valueAtNote(previous, free, spec.scale));
    CHECK(core_models::valueAtNote(values(creator).curve("decay"), free + 1, spec.scale) == core_models::valueAtNote(previous, free + 1, spec.scale));

    // CK2 a: Ctrl+Klick legt eine zweite Kurve blass dahinter, noch einmal nimmt sie weg
    auto* stiffness = view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_hammerStiffness"));
    REQUIRE(stiffness != nullptr);
    mouse(*stiffness, QEvent::MouseButtonPress, {5, 5}, Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    CHECK(view->selectedCurve() == QStringLiteral("decay"));
    CHECK(editor->comparison() == values(creator).curve("hammerStiffness"));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_KERN_EDITOR_BILD"); !target.isEmpty())
    {
        creator.resize(1500, 950);
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.show();
        QCoreApplication::processEvents();
        CHECK(creator.grab().save(target));
        creator.selectPosition(InstrumentCreator::kPositionBody);
        QCoreApplication::processEvents();
        const QFileInfo info(target);
        CHECK(creator.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_body.") + info.suffix())));
        creator.selectPosition(InstrumentCreator::kPositionSource);
    }

    mouse(*view->findChild<CoreCurveImage*>(QStringLiteral("creatorCoreCurve_hammerStiffness")), QEvent::MouseButtonPress, {5, 5},
         Qt::LeftButton, Qt::LeftButton, Qt::ControlModifier);
    CHECK(editor->comparison().points.empty());

    // --- Save as: der eigene Wert und sein Beleg stehen in der Datei; der Ton der Taste ist ein anderer
    REQUIRE(creator.saveAsOwn(QStringLiteral("Mein Fluegel")));
    Instrument loaded;
    REQUIRE(loadInstrument(creator.file(), loaded));
    CHECK(loaded.layers == creator.instrument().layers);
    CHECK(loaded.layers[0].coreValues.curve("decay").sources == std::vector<std::string>{CoreView::kByHand});
    CHECK(renderTone(loaded, free, 300.0, 48000).data != renderTone(grandPiano, free, 300.0, 48000).data);
    CHECK(renderTone(loaded, free + 1, 300.0, 48000).data == renderTone(grandPiano, free + 1, 300.0, 48000).data);

    // --- Body: aus der Liste, „none“, die Hoerorte genannt; der Kurveneditor ist weg
    creator.selectPosition(InstrumentCreator::kPositionBody);
    CHECK(view->curveField()->isHidden());
    auto* body = view->findChild<QComboBox*>(QStringLiteral("creatorCoreBody"));
    REQUIRE(body != nullptr);
    CHECK(body->currentData().toString() == QStringLiteral("lib:steinway_d"));
    auto* places = view->findChild<QLabel*>(QStringLiteral("creatorCoreBodyPlaces"));
    REQUIRE(places != nullptr);
    CHECK(places->text().contains(QStringLiteral("left")));
    const int glass = body->findData(QStringLiteral("lib:steinway_d_glass"));
    REQUIRE(glass >= 0);
    body->setCurrentIndex(glass);
    CHECK(creator.instrument().layers.front().bodyRef == QStringLiteral("lib:steinway_d_glass"));
    body->setCurrentIndex(body->findData(QString()));
    CHECK(creator.instrument().layers.front().bodyRef.isEmpty());
    CHECK(view->rows().front().contains(QStringLiteral("none")));

    // --- Play at: die Stufe als Lautstaerke der gespielten Note
    auto* velocityLevel = creator.findChild<QSlider*>(QStringLiteral("creatorPlayAt"));
    REQUIRE(velocityLevel != nullptr);
    CHECK_FALSE(velocityLevel->parentWidget()->isHidden());
    CHECK(creator.previewNotes(60).notes.front().loudness == 1.0);
    velocityLevel->setValue(-12);
    CHECK(core_models::velocityLevelOf(creator.previewNotes(60).notes.front().loudness) == -12);
}

TEST_CASE("Loop core editor 31g: Retune on the harp — Cancel; other instrument; closing and end in under 2 s; the values stay")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFolder folder;
    Instrument harp, marimba;
    REQUIRE(holeInstrument(QStringLiteral("concert_harp"), harp));
    REQUIRE(holeInstrument(QStringLiteral("marimba"), marimba));
    auto creator = std::make_unique<InstrumentCreator>();
    // eine Kurve, aus der die Tafel gestimmt wird, ein wenig anders: ihr Entwurf dauerte rund eine Stunde
    const core_models::ParameterTable& table = core_models::cores().type("pluckedString")->table;
    const auto makeStale = [&] {
        creator->openInstrument(harp);
        const core_models::ParameterSpec* tuned = core_models::findSpec(table, "loopFilterTable");
        REQUIRE(tuned != nullptr);
        for (const core_models::ParameterSpec& a : table.values)
        {
            const bool ofThese = !a.tuned && (tuned->dependsOn.empty() || std::find(tuned->dependsOn.begin(), tuned->dependsOn.end(), a.name) != tuned->dependsOn.end());
            const auto* k = std::get_if<core_models::Curve>(values(*creator).find(a.name));
            if (!ofThese || k == nullptr || k->points.size() < 2) continue;
            const core_models::NoteValue p = k->points[1];
            creator->coreView()->selectCurve(QString::fromStdString(a.name));
            if (creator->coreView()->curveEditor()->insertPoint(p.note, 1.01 * p.value) && creator->changed()) break;
        }
        REQUIRE_FALSE(core_models::staleTunedValues(table, values(*creator)).empty());
        REQUIRE(creator->retune());
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));  // mitten in den Entwurf
        REQUIRE(creator->isTuning());
    };
    const auto seconds = [](const std::function<void()>& tu) {
        const auto t0 = std::chrono::steady_clock::now();
        tu();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };

    makeStale();
    const core_models::Values previous = values(*creator);
    auto* button = creator->coreView()->findChild<QPushButton*>(QStringLiteral("creatorCoreRetune"));
    REQUIRE(button != nullptr);
    const double cancel = seconds([&] {
        button->click();
        CHECK_FALSE(button->isEnabled());
        creator->waitForTuning();
    });
    CHECK(cancel < 2.0);
    CHECK(values(*creator) == previous);
    CHECK(creator->coreView()->tuningHint().startsWith(QStringLiteral("Retune cancelled")));
    CHECK(button->text() == QStringLiteral("Retune"));

    makeStale();
    const double otherOne = seconds([&] { creator->openInstrument(marimba); });
    CHECK(otherOne < 2.0);
    CHECK_FALSE(creator->isTuning());

    makeStale();
    creator->reset();  // sonst fragt das Schliessen nach dem Speichern
    const double closeSeconds = seconds([&] {
        QCloseEvent zu;
        QCoreApplication::sendEvent(creator.get(), &zu);
    });
    CHECK(closeSeconds < 2.0);
    CHECK_FALSE(creator->isTuning());

    // das Ende des Programms: der Creator stirbt mit seinem Panel (Bootstrap_Integration.md §6.8). Vorher ist seine Messung
    // des Pegels fertig — sie laesst sich nicht abbrechen und zaehlte sonst mit
    makeStale();
    creator->waitForDistance();
    const double end = seconds([&] { creator.reset(); });
    CHECK(end < 2.0);
    MESSAGE("Cancel " << cancel << " s, other instrument " << otherOne << " s, closing " << closeSeconds << " s, end " << end << " s");
}

TEST_CASE("Loop core editor 31g: the membranes of the snare — Edit...; number; Add; Remove; Cancel")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFolder folder;
    Instrument snare;
    REQUIRE(holeInstrument(QStringLiteral("snare_drum"), snare));
    InstrumentCreator creator;
    creator.openInstrument(snare);
    CoreView* view = creator.coreView();
    const core_models::ParameterSpec& spec = *core_models::findSpec(core_models::cores().type("membrane")->table, "heads");
    auto* button = view->findChild<QPushButton*>(QStringLiteral("creatorCoreList_heads"));
    REQUIRE(button != nullptr);

    // OK ohne Aenderung und Cancel nach einer: nichts geschieht
    const auto with = [&](int output, const std::function<void(QDialog&, QTableWidget&)>& tu) {
        lumi::ui::setDialogObserverForTests([&](QDialog& dialog) {
            auto* table = dialog.findChild<QTableWidget*>(QStringLiteral("creatorCoreListTable"));
            REQUIRE(table != nullptr);
            tu(dialog, *table);
            return output;
        });
        button->click();
        lumi::ui::setDialogObserverForTests({});
    };
    int column = 0;  // die erste Zahl
    while (spec.fields[static_cast<std::size_t>(column)].art != core_models::ValueKind::Number) ++column;
    const core_models::ParameterSpec& field = spec.fields[static_cast<std::size_t>(column)];
    with(QDialog::Accepted, [&](QDialog&, QTableWidget& t) {
        CHECK(t.rowCount() == 2);
        CHECK(t.columnCount() == static_cast<int>(spec.fields.size()));
    });
    CHECK_FALSE(creator.changed());
    const double old = snare.layers.front().coreValues.list("heads").entries[0].number(field.name);
    const double fresh = std::clamp(1.02 * old, field.from, field.to);
    REQUIRE(fresh != old);
    with(QDialog::Rejected, [&](QDialog&, QTableWidget& t) { t.item(0, column)->setText(QString::number(fresh)); });
    CHECK_FALSE(creator.changed());

    with(QDialog::Accepted, [&](QDialog&, QTableWidget& t) { t.item(0, column)->setText(QString::number(fresh, 'g', 12)); });
    CHECK(values(creator).list("heads").entries[0].number(field.name) == doctest::Approx(fresh));
    CHECK(values(creator).list("heads").entries[1] == snare.layers.front().coreValues.list("heads").entries[1]);
    CHECK(marker(*view, "heads") == QStringLiteral("Set by you"));
    creator.reset();
    CHECK_FALSE(creator.changed());

    // entfernen und verdoppeln in den Grenzen der Tafel
    with(QDialog::Rejected, [&](QDialog& d, QTableWidget& t) {
        auto* path = d.findChild<QPushButton*>(QStringLiteral("creatorCoreListRemove"));
        auto* add = d.findChild<QPushButton*>(QStringLiteral("creatorCoreListAdd"));
        REQUIRE(path != nullptr);
        REQUIRE(add != nullptr);
        CHECK(add->isEnabled() == (spec.entriesMax > 2));
        REQUIRE(spec.entriesMin == 1);
        path->click();
        CHECK(t.rowCount() == 1);
        CHECK_FALSE(path->isEnabled());  // eines muss bleiben
        CHECK(add->isEnabled());
        add->click();
        CHECK(t.rowCount() == 2);
        CHECK(t.item(0, column)->text() == t.item(1, column)->text());
    });
    CHECK_FALSE(creator.changed());
}

TEST_CASE("Loop core editor 31g: the marimba — list and check marks; stale tuned values; Retune; the key range (LUMIVIZ_KERN_EDITOR_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const OwnFolder folder;
    Instrument marimba;
    REQUIRE(holeInstrument(QStringLiteral("marimba"), marimba));
    InstrumentCreator creator;
    creator.openInstrument(marimba);
    CoreView* view = creator.coreView();
    REQUIRE(view != nullptr);
    CHECK(view->tuningHint().isEmpty());

    // der Bezug des Ausgangs und die gestimmten Kurven stellt niemand von Hand
    CHECK(view->sliderOf(QStringLiteral("outputReference")) == nullptr);
    view->selectCurve(QStringLiteral("partnerGain"));
    CHECK_FALSE(view->curveEditor()->insertPoint(60, 1.0));

    // ein Haken und eine Liste; zurueck
    auto* contact = view->findChild<QCheckBox*>(QStringLiteral("creatorCoreCheck_malletHuntCrossley"));
    REQUIRE(contact != nullptr);
    CHECK_FALSE(contact->isChecked());
    contact->setChecked(true);
    CHECK(values(creator).switchValue("malletHuntCrossley"));
    contact->setChecked(false);
    CHECK_FALSE(creator.changed());
    auto* damper = view->findChild<QComboBox*>(QStringLiteral("creatorCoreChoice_damper"));
    REQUIRE(damper != nullptr);
    CHECK(damper->currentText() == QStringLiteral("none"));
    REQUIRE(damper->count() > 1);
    damper->setCurrentIndex(1);
    CHECK(values(creator).choice("damper") == damper->itemText(1).toStdString());
    creator.reset();
    CHECK(damper->currentText() == QStringLiteral("none"));
    CHECK(view->tuningHint().isEmpty());

    // eine Groesse, aus der gestimmt wird: der Hinweis nennt sie, Retune rechnet im Hintergrund
    const core_models::Curve tuned = values(creator).curve("partnerGain");
    view->sliderOf(QStringLiteral("partnerGainDb"))->setValue(300);
    const double target = values(creator).number("partnerGainDb");
    CHECK(target != 15.0);
    CAPTURE(view->tuningHint().toStdString());
    CHECK(view->tuningHint().contains(QStringLiteral("no longer fit")));
    auto* to = view->findChild<QPushButton*>(QStringLiteral("creatorCoreRetune"));
    REQUIRE(to != nullptr);
    CHECK(to->isEnabled());
    if (const QString file = qEnvironmentVariable("LUMIVIZ_KERN_EDITOR_BILD"); !file.isEmpty())
    {
        creator.resize(1500, 950);
        creator.setAttribute(Qt::WA_DontShowOnScreen);
        creator.show();
        QCoreApplication::processEvents();
        const QFileInfo info(file);
        CHECK(creator.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_retune.") + info.suffix())));
    }
    to->click();
    CHECK(creator.isTuning());
    CHECK(to->text() == QStringLiteral("Cancel"));
    creator.waitForTuning();
    CHECK_FALSE(creator.isTuning());
    CHECK(values(creator).number("partnerGainDb") == target);
    CHECK_FALSE(values(creator).curve("partnerGain") == tuned);
    CHECK(view->tuningHint() == QStringLiteral("Tuned values fit"));
    CHECK(core_models::staleTunedValues(core_models::cores().type("bar")->table, values(creator)).empty());

    CHECK(to->text() == QStringLiteral("Retune"));

    // wer waehrenddessen weiter stellt, bekommt das alte Ergebnis nicht
    view->sliderOf(QStringLiteral("partnerGainDb"))->setValue(500);
    REQUIRE(creator.retune());
    view->sliderOf(QStringLiteral("partnerGainDb"))->setValue(600);
    const core_models::Values between = values(creator);
    creator.waitForTuning();
    CHECK(values(creator) == between);
    CHECK(view->tuningHint().contains(QStringLiteral("dropped")));

    // der Umfang: ein Ende haelt vor dem anderen an, der Kopf folgt
    auto* low = view->findChild<QSpinBox*>(QStringLiteral("creatorCoreNumber_noteMin"));
    REQUIRE(low != nullptr);
    low->setValue(48);
    CHECK(view->subtitle().contains(QStringLiteral("C3 (48)")));
    low->setValue(low->maximum());
    CHECK(values(creator).integer("noteMin") == 96);
    CHECK(low->value() == 96);
}
