/**
 ****************************************************************************************
 * @file   test_LoopCreatorTuning.cpp
 * @brief  String instruments, stage 23e: the row Tuning of the instrument Creator
 *         (docs/audio/Saiten_Konzept.md §4; sketch approved, Patrik S132: S-U1 a, S-U3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Without sound and without a shown window. `LUMIVIZ_CREATOR_TUNING_IMAGE=<datei.png>` stores
 * two images: the Creator with Guitar standard, and (with `_schmal` in the name) the
 * row at a narrow width, wrapped.
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/StringSets.hpp"
#include "loop/StringRow.hpp"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFileInfo>
#include <QSpinBox>

#include <vector>

using namespace lumi::loop;

namespace
{

/// A Qt application for one case.
struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

int slotOf(const char* key)
{
    const std::vector<TuningTemplate>& templates = tuningTemplates();
    for (std::size_t i = 0; i < templates.size(); ++i)
        if (QLatin1String(templates[i].key) == QLatin1String(key)) return static_cast<int>(i);
    return -99;
}

}  // namespace

TEST_CASE("Loop Instrument Creator tuning: a tone field reads names and numbers")
{
    CHECK(ToneField::pitchFrom(QStringLiteral("E2")) == 40);
    CHECK(ToneField::pitchFrom(QStringLiteral("C4")) == 60);
    CHECK(ToneField::pitchFrom(QStringLiteral("C#4")) == 61);
    CHECK(ToneField::pitchFrom(QStringLiteral("Bb3")) == 58);
    CHECK(ToneField::pitchFrom(QStringLiteral("eb3")) == 51);
    CHECK(ToneField::pitchFrom(QStringLiteral("g4")) == 67);
    CHECK(ToneField::pitchFrom(QStringLiteral("C-1")) == 0);
    CHECK(ToneField::pitchFrom(QStringLiteral(" A4 ")) == 69);
    CHECK(ToneField::pitchFrom(QStringLiteral("64")) == 64);
    CHECK(ToneField::pitchFrom(QStringLiteral("H2")) == -1);
    CHECK(ToneField::pitchFrom(QStringLiteral("E")) == -1);
    CHECK(ToneField::pitchFrom(QStringLiteral("G9")) == 127);  // the highest
    CHECK(ToneField::pitchFrom(QStringLiteral("G#9")) == -1);  // 128
    CHECK(ToneField::pitchFrom(QStringLiteral("200")) == -1);
}

TEST_CASE("Loop Instrument Creator tuning: the row — None; template; Custom; Strings; Capo; Scale; String choice")
{
    Application application;
    StringRow row;
    int messages = 0;
    StringSet mostRecent;
    QObject::connect(&row, &StringRow::changed, [&](const StringSet& s) {
        ++messages;
        mostRecent = s;
    });
    auto* tuning = row.findChild<QComboBox*>(QStringLiteral("creatorTuning"));
    auto* count = row.findChild<QSpinBox*>(QStringLiteral("creatorStringCount"));
    auto* capo = row.findChild<QSpinBox*>(QStringLiteral("creatorCapo"));
    auto* scaleLength = row.findChild<QDoubleSpinBox*>(QStringLiteral("creatorScale"));
    auto* choice = row.findChild<QComboBox*>(QStringLiteral("creatorStringChoice"));
    auto* first = row.findChild<ToneField*>(QStringLiteral("creatorString1"));
    auto* seventh = row.findChild<ToneField*>(QStringLiteral("creatorString7"));
    REQUIRE(tuning != nullptr);
    REQUIRE(count != nullptr);
    REQUIRE(capo != nullptr);
    REQUIRE(scaleLength != nullptr);
    REQUIRE(choice != nullptr);
    REQUIRE(first != nullptr);
    REQUIRE(seventh != nullptr);

    // None: not a string instrument, only the selection
    CHECK(row.templateSlot() == StringRow::kNone);
    CHECK(tuning->currentText() == QStringLiteral("None"));
    CHECK(count->parentWidget()->isHidden());
    CHECK(first->isHidden());
    CHECK(capo->parentWidget()->isHidden());
    CHECK(choice->parentWidget()->isHidden());
    // what does not exist without strings changes nothing
    row.setCapo(3);
    row.setCount(4);
    CHECK(messages == 0);
    // the selection: None, the six templates, Custom (not selectable)
    CHECK(tuning->count() == static_cast<int>(tuningTemplates().size()) + 2);
    CHECK(tuning->itemText(tuning->count() - 1) == QStringLiteral("Custom"));

    // Guitar standard: six strings, the scale length of the template
    row.selectTemplate(slotOf("guitar"));
    CHECK(messages == 1);
    CHECK(mostRecent.openNote == std::vector<int>{40, 45, 50, 55, 59, 64});
    CHECK(mostRecent.scaleLengthMm == 648.0);
    CHECK(tuning->currentText() == QStringLiteral("Guitar standard"));
    CHECK(count->value() == 6);
    CHECK_FALSE(count->parentWidget()->isHidden());
    CHECK(first->text() == QStringLiteral("E2"));
    CHECK_FALSE(row.findChild<ToneField*>(QStringLiteral("creatorString6"))->isHidden());
    CHECK(seventh->isHidden());
    CHECK(scaleLength->value() == 648.0);

    // one tone different: the template is then Custom
    first->setValue(38);  // like a click on the down arrow, twice
    CHECK(mostRecent.openNote.front() == 38);
    CHECK(row.templateSlot() == slotOf("dropD"));  // D2 A2 D3 G3 B3 E4 is Drop D
    CHECK(tuning->currentText() == QStringLiteral("Drop D"));
    row.setTone(5, 63);
    CHECK(row.templateSlot() == StringRow::kOwn);
    CHECK(tuning->currentText() == QStringLiteral("Custom"));

    // Strings: more = a fourth above the highest, fewer = the top ones are dropped
    count->setValue(7);
    CHECK(mostRecent.count() == 7);
    CHECK(mostRecent.openNote.back() == 68);  // 63 + 5
    CHECK_FALSE(seventh->isHidden());
    CHECK(seventh->text() == QStringLiteral("G#4"));
    count->setValue(4);
    CHECK(mostRecent.openNote == std::vector<int>{38, 45, 50, 55});
    CHECK(seventh->isHidden());

    // Capo, Scale, String choice
    capo->setValue(2);
    CHECK(mostRecent.capo == 2);
    capo->setValue(99);
    CHECK(mostRecent.capo == kCapoMax);
    scaleLength->setValue(864.0);
    CHECK(mostRecent.scaleLengthMm == 864.0);
    row.setChoice(StringChoice::Hand);
    CHECK(mostRecent.choice == StringChoice::Hand);
    CHECK(choice->currentText() == QStringLiteral("Follow hand"));

    // a different template: its tones and its scale length, Capo and String choice stay
    row.selectTemplate(slotOf("ukulele"));
    CHECK(mostRecent.openNote == std::vector<int>{67, 60, 64, 69});
    CHECK(mostRecent.scaleLengthMm == 381.0);
    CHECK(mostRecent.capo == kCapoMax);
    CHECK(mostRecent.choice == StringChoice::Hand);
    // Custom cannot be selected
    const int previous = messages;
    row.selectTemplate(StringRow::kOwn);
    CHECK(messages == previous);

    // show: without a message
    StringSet bass;
    bass.openNote = {28, 33, 38, 43};
    row.showState(bass);
    CHECK(messages == previous);
    CHECK(tuning->currentText() == QStringLiteral("Bass 4"));
    CHECK(scaleLength->value() == kScaleLengthDefaultMm);  // none set: the default

    // None: no strings any more
    row.selectTemplate(StringRow::kNone);
    CHECK_FALSE(mostRecent.isStringInstrument());
    CHECK(first->isHidden());
}

TEST_CASE("Loop Instrument Creator tuning: in the Creator — the strings belong to the instrument and the row wraps")
{
    Application application;
    InstrumentCreator creator;  // not shown: no window
    REQUIRE(creator.stringRow() != nullptr);

    Instrument without;
    without.title = QStringLiteral("Plain");
    creator.openInstrument(without);
    CHECK(creator.stringRow()->templateSlot() == StringRow::kNone);
    CHECK_FALSE(creator.changed());

    creator.stringRow()->selectTemplate(slotOf("guitar"));
    CHECK(creator.instrument().strings.openNote == std::vector<int>{40, 45, 50, 55, 59, 64});
    CHECK(creator.instrument().strings.scaleLengthMm == 648.0);
    CHECK(creator.changed());
    // Reset: back without strings, the row follows
    creator.reset();
    CHECK_FALSE(creator.instrument().strings.isStringInstrument());
    CHECK(creator.stringRow()->templateSlot() == StringRow::kNone);

    // an instrument with strings: the row shows them
    Instrument violin;
    violin.title = QStringLiteral("Fiddle");
    violin.strings = StringSet{{55, 62, 69, 76}, 0, StringChoice::PerSound, 327.0};
    creator.openInstrument(violin);
    CHECK(creator.stringRow()->templateSlot() == slotOf("violin"));
    CHECK(creator.stringRow()->strings() == violin.strings);
    CHECK_FALSE(creator.changed());

    // the wrapping: when narrow the row needs more height than when wide
    creator.openInstrument([] {
        Instrument twelve;
        twelve.strings.openNote = {40, 52, 45, 57, 50, 62, 55, 67, 59, 59, 64, 64};
        return twelve;
    }());
    StringRow* row = creator.stringRow();
    REQUIRE(row->hasHeightForWidth());
    const int wide = row->heightForWidth(2400);
    const int narrow = row->heightForWidth(420);
    MESSAGE("Tuning with twelve strings: height " << wide << " at 2400 px, " << narrow << " at 420 px");
    CHECK(narrow > wide);

    if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_TUNING_IMAGE"); !target.isEmpty())
    {
        InstrumentCreator shown;
        Instrument guitar;
        guitar.title = QStringLiteral("Nylon");
        guitar.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 650.0};
        shown.openInstrument(guitar);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 820);
        shown.show();  // the layout is only settled after showing; nothing appears on the screen
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
        // narrow: the row alone, twelve strings, wrapped
        StringRow alone;
        StringSet twelve;
        twelve.openNote = {40, 52, 45, 57, 50, 62, 55, 67, 59, 59, 64, 64};
        alone.showState(twelve);
        alone.setAttribute(Qt::WA_DontShowOnScreen);
        alone.resize(420, alone.heightForWidth(420));
        alone.show();
        QCoreApplication::processEvents();
        const QFileInfo info(target);
        CHECK(alone.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_schmal.") + info.suffix())));
    }
}
