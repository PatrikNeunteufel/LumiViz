/**
 ****************************************************************************************
 * @file   test_LoopCreatorSpielweise.cpp
 * @brief  Spielweisen, Stufe 24d: der Instrument-Creator — die Zeile Strum unter Tuning
 *         (N), die Gruppe Playing (O), Play as an der Klaviatur (P)
 *         (docs/audio/Saiten_Konzept.md §4b; Skizze gebilligt, Patrik S134: S-W8 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_CREATOR_SPIEL_BILD=<datei.png>` legt ein
 * Bild des Creators mit Strum und Playing ab (die Gruppen String und Body eingeklappt).
 ****************************************************************************************
 */

#include <doctest.h>

#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/StrumRow.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QToolButton>

using namespace lumi::loop;

namespace
{

struct Application
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

/// Eine Gitarre mit einer Saite des Verfahrens und der Standardstimmung.
Instrument guitar(StringModel model)
{
    Instrument instrument;
    instrument.title = QStringLiteral("Strummer");
    instrument.layers[0].oscillation = Oscillation::String;
    instrument.layers[0].stringModel = model;
    instrument.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 648.0};
    return instrument;
}

}  // namespace

TEST_SUITE("LoopCreatorArticulation")
{
    TEST_CASE("Loop Creator articulation: what is shown for which instrument — Strum; Playing; Play as")
    {
        Application application;
        InstrumentCreator creator;  // nicht gezeigt: kein Fenster
        auto* row = creator.strumRow();
        auto* performance = creator.findChild<QToolButton*>(QStringLiteral("creatorGroup_playing"));
        auto* mute = creator.findChild<QSlider*>(QStringLiteral("creatorMute"));
        auto* playAs = creator.findChild<QComboBox*>(QStringLiteral("creatorPlayAs"));
        REQUIRE(row != nullptr);
        REQUIRE(performance != nullptr);
        REQUIRE(mute != nullptr);
        REQUIRE(playAs != nullptr);
        for (const char* id : {"creatorUpLevel", "creatorTapLevel", "creatorTouch"})
            CHECK(creator.findChild<QSlider*>(QLatin1String(id)) != nullptr);

        // --- Waveguide mit Tuning: alles da
        creator.openInstrument(guitar(StringModel::Waveguide));
        CHECK_FALSE(row->isHidden());
        CHECK_FALSE(performance->isHidden());
        CHECK_FALSE(mute->isHidden());
        CHECK_FALSE(playAs->isHidden());
        CHECK(creator.findChild<QLabel*>(QStringLiteral("creatorStrumHint"))->text() == QStringLiteral("default for new patterns"));
        CHECK(playAs->count() == 9);  // seit 26g mit Hammer-on, Slide, Bend

        // --- Extended KS: dasselbe; Classic: Strum und Play as ja, Playing nein (S-W6 a)
        creator.openInstrument(guitar(StringModel::ExtendedKs));
        CHECK_FALSE(performance->isHidden());
        creator.openInstrument(guitar(StringModel::Classic));
        CHECK(performance->isHidden());
        CHECK(mute->isHidden());
        CHECK_FALSE(row->isHidden());
        CHECK_FALSE(playAs->isHidden());

        // --- ohne Tuning: nichts davon (S-W5 a)
        Instrument without = guitar(StringModel::Waveguide);
        without.strings = StringSet{};
        creator.openInstrument(without);
        CHECK(row->isHidden());
        CHECK(performance->isHidden());
        CHECK(playAs->parentWidget()->isHidden());  // die Zeile Play as
    }

    TEST_CASE("Loop Creator articulation: N — the row Strum sets the default of the instrument")
    {
        Application application;
        InstrumentCreator creator;
        creator.openInstrument(guitar(StringModel::Waveguide));
        StrumRow* row = creator.strumRow();

        // 1/2 beat bei 4/4: acht Stellen, ↓ ↑ ↓ ↑ …, keine hinterlegt
        CHECK(row->positions() == 8);
        CHECK(row->field(0)->text() == QStringLiteral("↓"));
        CHECK(row->field(1)->text() == QStringLiteral("↑"));
        CHECK(row->field(8) == nullptr);
        for (int s = 0; s < 8; ++s) CHECK_FALSE(row->deviates(s));
        CHECK_FALSE(creator.findChild<QPushButton*>(QStringLiteral("creatorStrumAlternate"))->isEnabled());

        // ein Klick auf die sechste Stelle: Down statt Up — hinterlegt, am Instrument
        row->field(5)->click();
        CHECK(row->deviates(5));
        CHECK(row->field(5)->isChecked());
        CHECK(row->field(5)->text() == QStringLiteral("↓"));
        CHECK(handAlsText(creator.instrument().strings.strum.hand) == QStringLiteral("DUDUDD"));
        CHECK(creator.changed());
        // noch einmal: zurueck, nichts mehr abweichend
        row->field(5)->click();
        CHECK(creator.instrument().strings.strum.hand.empty());

        // Spread und Hand
        row->field(2)->click();
        auto* spread = creator.findChild<QDoubleSpinBox*>(QStringLiteral("creatorStrumSpread"));
        REQUIRE(spread != nullptr);
        CHECK(spread->value() == doctest::Approx(kDefaultSpreadMs));
        CHECK(spread->maximum() == doctest::Approx(kSpreadMaxMs));
        spread->setValue(12.5);
        CHECK(creator.instrument().strings.strum.spreadMs == doctest::Approx(12.5));
        auto* hand = creator.findChild<QComboBox*>(QStringLiteral("creatorStrumHand"));
        REQUIRE(hand != nullptr);
        hand->setCurrentIndex(hand->findData(static_cast<int>(HandGrid::Step)));
        Q_EMIT hand->activated(hand->currentIndex());
        CHECK(creator.instrument().strings.strum.grid == HandGrid::Step);
        CHECK(row->positions() == 16);
        CHECK(row->deviates(2));  // die gedrehte Stelle bleibt

        // Alternate: alle zurueck
        creator.findChild<QPushButton*>(QStringLiteral("creatorStrumAlternate"))->click();
        CHECK(creator.instrument().strings.strum.hand.empty());
        CHECK(creator.instrument().strings.strum.grid == HandGrid::Step);  // das Raster bleibt
    }

    TEST_CASE("Loop Creator articulation: O — the group Playing sets the layer in plain text")
    {
        Application application;
        InstrumentCreator creator;
        creator.openInstrument(guitar(StringModel::Waveguide));
        const auto slider = [&](const char* id) {
            auto* s = creator.findChild<QSlider*>(QLatin1String(id));
            REQUIRE(s != nullptr);
            return s;
        };
        slider("creatorUpLevel")->setValue(70);
        CHECK(creator.layer().upstrokeLevel == doctest::Approx(0.7));
        slider("creatorMute")->setValue(80);
        CHECK(creator.layer().handDamping == doctest::Approx(0.8));
        slider("creatorTapLevel")->setValue(50);
        CHECK(creator.layer().tappingLevel == doctest::Approx(0.5));
        slider("creatorTouch")->setValue(40);
        CHECK(creator.layer().nodePressure == doctest::Approx(0.4));
        // daneben, was es bewirkt: Mute nennt die Klingdauer (Bericht S134 §1.4: 0,8 mit 3,2 s → 0,55 s)
        QStringList texts;
        for (QLabel* label : creator.findChildren<QLabel*>()) texts << label->text();
        CHECK(texts.contains(QStringLiteral("80 % · rings 0.55 s at 220 Hz")));
        CHECK(texts.contains(QStringLiteral("70 % · starts from the other side")));
        CHECK(texts.contains(QStringLiteral("50 % · at the fret, at 220 Hz")));  // S-W18 a
        CHECK(texts.contains(QStringLiteral("40 % · finger on the node")));

        // --- Stufe 25c (S-L10 a, S-L11 a): Slide time und Legato level
        auto* glide = slider("creatorSlideTime");
        CHECK(glide->minimum() == static_cast<int>(kGlideMsMin));
        CHECK(glide->maximum() == static_cast<int>(kGlideMsMax));
        CHECK(glide->value() == static_cast<int>(kGlideMsDefault));
        glide->setValue(35);
        CHECK(creator.layer().glideMsPerSemitone == doctest::Approx(35.0));
        slider("creatorLegatoLevel")->setValue(60);
        CHECK(creator.layer().legatoLevel == doctest::Approx(0.6));
        texts.clear();
        for (QLabel* label : creator.findChildren<QLabel*>()) texts << label->text();
        CHECK(texts.contains(QStringLiteral("35 ms per semitone")));
        CHECK(texts.contains(QStringLiteral("60 % · hammer-on, pull-off")));
        // bei Classic nicht da, wie die uebrigen Spielweisen
        creator.openInstrument(guitar(StringModel::Classic));
        CHECK(glide->isHidden());

        // --- Fretless in der Zeile Tuning (S-L9 a): die Vorlage Violin setzt es, ein Klick schaltet
        creator.openInstrument(guitar(StringModel::Waveguide));
        auto* fretless = creator.findChild<QCheckBox*>(QStringLiteral("creatorFretless"));
        REQUIRE(fretless != nullptr);
        CHECK_FALSE(fretless->isHidden());
        CHECK_FALSE(fretless->isChecked());
        auto* templateValue = creator.findChild<QComboBox*>(QStringLiteral("creatorTuning"));
        REQUIRE(templateValue != nullptr);
        const int violin = templateValue->findText(QStringLiteral("Violin"));
        REQUIRE(violin >= 0);
        templateValue->setCurrentIndex(violin);
        Q_EMIT templateValue->activated(violin);
        CHECK(creator.instrument().strings.fretless);
        CHECK(fretless->isChecked());
        fretless->click();
        CHECK_FALSE(creator.instrument().strings.fretless);
        // ohne Tuning: kein Haken
        Instrument without = guitar(StringModel::Waveguide);
        without.strings = StringSet{};
        creator.openInstrument(without);
        CHECK(fretless->isHidden());
    }

    TEST_CASE("Loop Creator articulation: P — Play as and what the keys then play")
    {
        Application application;
        InstrumentCreator creator;
        Instrument instrument = guitar(StringModel::Waveguide);
        instrument.strings.capo = 2;
        instrument.strings.strum.spreadMs = 15.0;
        creator.openInstrument(instrument);
        std::vector<Pattern> played;
        QObject::connect(&creator, &InstrumentCreator::previewRequested, &creator,
                         [&](const QString&, const Pattern& notes, int) { played.push_back(notes); });

        // Normal: eine Note, ohne Artikulation; Strum des Instruments wie ein neues Muster
        REQUIRE(creator.audition(57));
        REQUIRE(played.size() == 1);
        REQUIRE(played[0].notes.size() == 1);
        CHECK(played[0].notes[0].height == 57);
        CHECK(played[0].notes[0].articulations == 0);
        CHECK(played[0].strum.spreadMs == doctest::Approx(15.0));
        CHECK(played[0].strokes.empty());

        auto* choice = creator.findChild<QComboBox*>(QStringLiteral("creatorPlayAs"));
        const auto select = [&](InstrumentCreator::PlayAs as) {
            choice->setCurrentIndex(choice->findData(static_cast<int>(as)));
            Q_EMIT choice->activated(choice->currentIndex());
            CHECK(creator.playAs() == as);
        };
        select(InstrumentCreator::PlayAs::Up);
        CHECK(creator.previewNotes(57).strokes == std::vector<Stroke>{Stroke{0, StrokeKind::Up}});
        select(InstrumentCreator::PlayAs::PalmMute);
        CHECK(creator.previewNotes(57).notes[0].articulations == kPalmMute);
        select(InstrumentCreator::PlayAs::Tapping);
        CHECK(creator.previewNotes(57).notes[0].articulations == kTapping);
        select(InstrumentCreator::PlayAs::Harmonic);
        CHECK(creator.previewNotes(64).notes[0].articulations == kHarmonic);
        // Strum chord: die leeren Saiten mit Capo, jede auf ihrer — gleich, welche Taste
        select(InstrumentCreator::PlayAs::Chord);
        const Pattern chord = creator.previewNotes(30);
        REQUIRE(chord.notes.size() == 6);
        for (int s = 0; s < 6; ++s)
        {
            CHECK(chord.notes[static_cast<std::size_t>(s)].stringIndex == s);
            CHECK(chord.notes[static_cast<std::size_t>(s)].height == instrument.strings.openNote[static_cast<std::size_t>(s)] + 2);
        }
        REQUIRE(creator.audition(30));
        CHECK(played.back().notes.size() == 6);

        // Stufe 26g: Hammer-on, Slide, Bend — sie kommen auf dem angeklickten Ton an
        CHECK(choice->count() == 9);
        select(InstrumentCreator::PlayAs::HammerOn);
        {
            const Pattern m = creator.previewNotes(57);
            REQUIRE(m.notes.size() == 2);
            CHECK(m.notes[0] == Note{0, 2, 55, 1.0});
            CHECK(m.notes[1].step == 2);
            CHECK(m.notes[1].height == 57);
            CHECK(m.notes[1].articulations == kLegato);
        }
        select(InstrumentCreator::PlayAs::Slide);
        CHECK(creator.previewNotes(57).notes.back().articulations == kSlide);
        select(InstrumentCreator::PlayAs::Bend);
        {
            const Pattern m = creator.previewNotes(57);
            REQUIRE(m.notes.size() == 1);
            CHECK(m.notes[0].height == 55);
            CHECK(m.notes[0].bend == bendTemplate(BendTemplate::Bend, 2.0));
        }
        // ganz unten gibt es keinen Ganzton darunter: der Ton allein
        select(InstrumentCreator::PlayAs::HammerOn);
        CHECK(creator.previewNotes(kPitchMin + 1).notes.size() == 1);
        CHECK(creator.previewNotes(kPitchMin + 1).notes[0].articulations == 0);
        select(InstrumentCreator::PlayAs::Normal);

        // ohne Tuning spielt jede Taste ihren Ton, wie immer
        Instrument without = instrument;
        without.strings = StringSet{};
        creator.openInstrument(without);
        CHECK(creator.previewNotes(30).notes.size() == 1);
        CHECK(creator.previewNotes(30).notes[0].height == 30);
    }

    TEST_CASE("Loop Creator articulation 25c-4: In a legato in the box Source; \"~\" in the list (S-L13 a)")
    {
        Application application;
        InstrumentCreator creator;
        auto* choice = creator.findChild<QComboBox*>(QStringLiteral("creatorInALegato"));
        auto* hint = creator.findChild<QLabel*>(QStringLiteral("creatorInALegatoHint"));
        auto* list = creator.findChild<QListWidget*>();
        REQUIRE(choice != nullptr);
        REQUIRE(hint != nullptr);
        REQUIRE(list != nullptr);

        Instrument instrument = guitar(StringModel::Waveguide);
        Layer area;
        area.name = QStringLiteral("Pad");
        area.oscillation = Oscillation::Sinus;
        instrument.layers.push_back(area);
        creator.openInstrument(instrument);

        // --- A/B: die Saite folgt immer — grau, „Follow string (always)“; die Liste zeigt „~“
        creator.select(0);
        CHECK_FALSE(choice->isHidden());
        CHECK_FALSE(choice->isEnabled());
        CHECK(choice->currentText() == QStringLiteral("Follow string (always)"));
        CHECK(hint->text() == QStringLiteral("The string itself carries the legato"));
        CHECK(list->item(0)->text().section(QLatin1Char('\n'), 0, 0).endsWith(QStringLiteral(" ~")));
        CHECK_FALSE(list->item(1)->text().section(QLatin1Char('\n'), 0, 0).endsWith(QStringLiteral(" ~")));

        // --- die Flaeche: Own note, waehlbar; Follow string setzt das Feld, mit Undo
        creator.select(1);
        CHECK(choice->isEnabled());
        CHECK(choice->currentText() == QStringLiteral("Own note"));
        CHECK(hint->text().startsWith(QStringLiteral("Each joined note plays this layer anew")));
        choice->setCurrentIndex(1);
        Q_EMIT choice->activated(1);
        CHECK(creator.instrument().layers[1].followsString);
        CHECK(creator.changed());
        CHECK(choice->currentText() == QStringLiteral("Follow string"));
        CHECK(hint->text().startsWith(QStringLiteral("Goes with the string as one tone")));
        CHECK(list->item(1)->text().section(QLatin1Char('\n'), 0, 0).endsWith(QStringLiteral(" ~")));
        CHECK(list->item(1)->toolTip().contains(QStringLiteral("~ follows the string")));

        // --- nur im Kasten Source: ein anderer Kasten blendet die Zeile aus
        creator.selectPosition(InstrumentCreator::kPositionLevel);
        CHECK(choice->isHidden());
        creator.selectPosition(InstrumentCreator::kPositionSource);
        CHECK_FALSE(choice->isHidden());

        // --- ohne Tuning: keine Zeile und kein „~“
        Instrument without = creator.instrument();
        without.strings = StringSet{};
        creator.openInstrument(without);
        creator.select(1);
        CHECK(choice->isHidden());
        CHECK(hint->isHidden());
        CHECK_FALSE(list->item(1)->text().section(QLatin1Char('\n'), 0, 0).endsWith(QStringLiteral(" ~")));

        // --- Bild: der Kasten Source der Flaeche mit Follow string
        if (const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_LEGATO_BILD"); !target.isEmpty())
        {
            InstrumentCreator shown;
            Instrument with = instrument;
            with.layers[1].followsString = true;
            shown.openInstrument(with);
            shown.select(1);
            shown.setAttribute(Qt::WA_DontShowOnScreen);
            shown.resize(1280, 900);
            shown.show();
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(target));
        }
    }

    TEST_CASE("Loop Creator articulation: image (LUMIVIZ_CREATOR_SPIEL_BILD)")
    {
        const QString target = qEnvironmentVariable("LUMIVIZ_CREATOR_SPIEL_BILD");
        if (target.isEmpty())
        {
            MESSAGE("LUMIVIZ_CREATOR_SPIEL_BILD not set — no image");
            return;
        }
        Application application;
        InstrumentCreator shown;
        Instrument wg = guitar(StringModel::Waveguide);
        wg.title = QStringLiteral("Strummer");
        wg.strings.strum.hand = handFromText(QStringLiteral("DUDUDD"));
        shown.openInstrument(wg);
        shown.setPlayAs(InstrumentCreator::PlayAs::PalmMute);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.resize(1280, 900);
        shown.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        shown.setGroupClosed(QStringLiteral("string"), true);
        shown.setGroupClosed(QStringLiteral("body"), true);
        shown.setGroupClosed(QStringLiteral("pickups"), true);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
        shown.setGroupClosed(QStringLiteral("string"), false);
        shown.setGroupClosed(QStringLiteral("body"), false);
        shown.setGroupClosed(QStringLiteral("pickups"), false);
    }
}
