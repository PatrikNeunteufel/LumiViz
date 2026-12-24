/**
 ****************************************************************************************
 * @file   test_LoopCreatorTuning.cpp
 * @brief  Saiteninstrumente, Stufe 23e: die Zeile Tuning des Instrument-Creators
 *         (docs/audio/Saiten_Konzept.md §4; Skizze gebilligt, Patrik S132: S-U1 a, S-U3 a)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Ohne Ton und ohne gezeigtes Fenster. `LUMIVIZ_CREATOR_TUNING_BILD=<datei.png>` legt
 * zwei Bilder ab: den Creator mit Guitar standard, und (mit `_schmal` im Namen) die
 * Zeile in einer schmalen Breite, umgebrochen.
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

/// Eine Qt-Anwendung fuer einen Fall.
struct Anwendung
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
};

int platzVon(const char* schluessel)
{
    const std::vector<TuningTemplate>& vorlagen = tuningTemplates();
    for (std::size_t i = 0; i < vorlagen.size(); ++i)
        if (QLatin1String(vorlagen[i].key) == QLatin1String(schluessel)) return static_cast<int>(i);
    return -99;
}

}  // namespace

TEST_CASE("Loop Instrument Creator Tuning: ein Tonfeld liest Namen und Zahlen")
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
    CHECK(ToneField::pitchFrom(QStringLiteral("G9")) == 127);  // der hoechste
    CHECK(ToneField::pitchFrom(QStringLiteral("G#9")) == -1);  // 128
    CHECK(ToneField::pitchFrom(QStringLiteral("200")) == -1);
}

TEST_CASE("Loop Instrument Creator Tuning: die Zeile — None, Vorlage, Custom, Strings, Capo, Scale, String choice")
{
    Anwendung anwendung;
    StringRow zeile;
    int meldungen = 0;
    StringSet zuletzt;
    QObject::connect(&zeile, &StringRow::changed, [&](const StringSet& s) {
        ++meldungen;
        zuletzt = s;
    });
    auto* tuning = zeile.findChild<QComboBox*>(QStringLiteral("creatorTuning"));
    auto* anzahl = zeile.findChild<QSpinBox*>(QStringLiteral("creatorStringCount"));
    auto* capo = zeile.findChild<QSpinBox*>(QStringLiteral("creatorCapo"));
    auto* mensur = zeile.findChild<QDoubleSpinBox*>(QStringLiteral("creatorScale"));
    auto* wahl = zeile.findChild<QComboBox*>(QStringLiteral("creatorStringChoice"));
    auto* erste = zeile.findChild<ToneField*>(QStringLiteral("creatorString1"));
    auto* siebte = zeile.findChild<ToneField*>(QStringLiteral("creatorString7"));
    REQUIRE(tuning != nullptr);
    REQUIRE(anzahl != nullptr);
    REQUIRE(capo != nullptr);
    REQUIRE(mensur != nullptr);
    REQUIRE(wahl != nullptr);
    REQUIRE(erste != nullptr);
    REQUIRE(siebte != nullptr);

    // None: kein Saiteninstrument, nur die Auswahl
    CHECK(zeile.templateSlot() == StringRow::kNone);
    CHECK(tuning->currentText() == QStringLiteral("None"));
    CHECK(anzahl->parentWidget()->isHidden());
    CHECK(erste->isHidden());
    CHECK(capo->parentWidget()->isHidden());
    CHECK(wahl->parentWidget()->isHidden());
    // was es ohne Saiten nicht gibt, aendert nichts
    zeile.setCapo(3);
    zeile.setCount(4);
    CHECK(meldungen == 0);
    // die Auswahl: None, die sechs Vorlagen, Custom (nicht waehlbar)
    CHECK(tuning->count() == static_cast<int>(tuningTemplates().size()) + 2);
    CHECK(tuning->itemText(tuning->count() - 1) == QStringLiteral("Custom"));

    // Guitar standard: sechs Saiten, die Mensur der Vorlage
    zeile.selectTemplate(platzVon("guitar"));
    CHECK(meldungen == 1);
    CHECK(zuletzt.openNote == std::vector<int>{40, 45, 50, 55, 59, 64});
    CHECK(zuletzt.scaleLengthMm == 648.0);
    CHECK(tuning->currentText() == QStringLiteral("Guitar standard"));
    CHECK(anzahl->value() == 6);
    CHECK_FALSE(anzahl->parentWidget()->isHidden());
    CHECK(erste->text() == QStringLiteral("E2"));
    CHECK_FALSE(zeile.findChild<ToneField*>(QStringLiteral("creatorString6"))->isHidden());
    CHECK(siebte->isHidden());
    CHECK(mensur->value() == 648.0);

    // ein Ton anders: die Vorlage ist dann Custom
    erste->setValue(38);  // wie ein Klick auf den Pfeil hinunter, zweimal
    CHECK(zuletzt.openNote.front() == 38);
    CHECK(zeile.templateSlot() == platzVon("dropD"));  // D2 A2 D3 G3 B3 E4 ist Drop D
    CHECK(tuning->currentText() == QStringLiteral("Drop D"));
    zeile.setTone(5, 63);
    CHECK(zeile.templateSlot() == StringRow::kOwn);
    CHECK(tuning->currentText() == QStringLiteral("Custom"));

    // Strings: mehr = eine Quarte ueber der hoechsten, weniger = die obersten fallen weg
    anzahl->setValue(7);
    CHECK(zuletzt.count() == 7);
    CHECK(zuletzt.openNote.back() == 68);  // 63 + 5
    CHECK_FALSE(siebte->isHidden());
    CHECK(siebte->text() == QStringLiteral("G#4"));
    anzahl->setValue(4);
    CHECK(zuletzt.openNote == std::vector<int>{38, 45, 50, 55});
    CHECK(siebte->isHidden());

    // Capo, Scale, String choice
    capo->setValue(2);
    CHECK(zuletzt.capo == 2);
    capo->setValue(99);
    CHECK(zuletzt.capo == kCapoMax);
    mensur->setValue(864.0);
    CHECK(zuletzt.scaleLengthMm == 864.0);
    zeile.setChoice(StringChoice::Hand);
    CHECK(zuletzt.choice == StringChoice::Hand);
    CHECK(wahl->currentText() == QStringLiteral("Follow hand"));

    // eine andere Vorlage: ihre Toene und ihre Mensur, Capo und String choice bleiben
    zeile.selectTemplate(platzVon("ukulele"));
    CHECK(zuletzt.openNote == std::vector<int>{67, 60, 64, 69});
    CHECK(zuletzt.scaleLengthMm == 381.0);
    CHECK(zuletzt.capo == kCapoMax);
    CHECK(zuletzt.choice == StringChoice::Hand);
    // Custom laesst sich nicht waehlen
    const int vorher = meldungen;
    zeile.selectTemplate(StringRow::kOwn);
    CHECK(meldungen == vorher);

    // zeige: ohne Meldung
    StringSet bass;
    bass.openNote = {28, 33, 38, 43};
    zeile.showState(bass);
    CHECK(meldungen == vorher);
    CHECK(tuning->currentText() == QStringLiteral("Bass 4"));
    CHECK(mensur->value() == kScaleLengthDefaultMm);  // keine gesetzt: die Vorgabe

    // None: keine Saiten mehr
    zeile.selectTemplate(StringRow::kNone);
    CHECK_FALSE(zuletzt.isStringInstrument());
    CHECK(erste->isHidden());
}

TEST_CASE("Loop Instrument Creator Tuning: im Creator — die Saiten gehoeren dem Instrument, die Zeile bricht um")
{
    Anwendung anwendung;
    InstrumentCreator creator;  // nicht gezeigt: kein Fenster
    REQUIRE(creator.stringRow() != nullptr);

    Instrument ohne;
    ohne.title = QStringLiteral("Plain");
    creator.openInstrument(ohne);
    CHECK(creator.stringRow()->templateSlot() == StringRow::kNone);
    CHECK_FALSE(creator.changed());

    creator.stringRow()->selectTemplate(platzVon("guitar"));
    CHECK(creator.instrument().strings.openNote == std::vector<int>{40, 45, 50, 55, 59, 64});
    CHECK(creator.instrument().strings.scaleLengthMm == 648.0);
    CHECK(creator.changed());
    // Reset: zurueck ohne Saiten, die Zeile zieht nach
    creator.reset();
    CHECK_FALSE(creator.instrument().strings.isStringInstrument());
    CHECK(creator.stringRow()->templateSlot() == StringRow::kNone);

    // ein Instrument mit Saiten: die Zeile zeigt sie
    Instrument violine;
    violine.title = QStringLiteral("Fiddle");
    violine.strings = StringSet{{55, 62, 69, 76}, 0, StringChoice::PerSound, 327.0};
    creator.openInstrument(violine);
    CHECK(creator.stringRow()->templateSlot() == platzVon("violin"));
    CHECK(creator.stringRow()->strings() == violine.strings);
    CHECK_FALSE(creator.changed());

    // der Umbruch: schmal braucht die Zeile mehr Hoehe als breit
    creator.openInstrument([] {
        Instrument zwoelf;
        zwoelf.strings.openNote = {40, 52, 45, 57, 50, 62, 55, 67, 59, 59, 64, 64};
        return zwoelf;
    }());
    StringRow* zeile = creator.stringRow();
    REQUIRE(zeile->hasHeightForWidth());
    const int breit = zeile->heightForWidth(2400);
    const int schmal = zeile->heightForWidth(420);
    MESSAGE("Tuning mit zwoelf Saiten: Hoehe " << breit << " bei 2400 px, " << schmal << " bei 420 px");
    CHECK(schmal > breit);

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_TUNING_BILD"); !ziel.isEmpty())
    {
        InstrumentCreator gezeigt;
        Instrument gitarre;
        gitarre.title = QStringLiteral("Nylon");
        gitarre.strings = StringSet{{40, 45, 50, 55, 59, 64}, 0, StringChoice::PerSound, 650.0};
        gezeigt.openInstrument(gitarre);
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.resize(1280, 820);
        gezeigt.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
        QCoreApplication::processEvents();
        CHECK(gezeigt.grab().save(ziel));
        // schmal: die Zeile allein, zwoelf Saiten, umgebrochen
        StringRow allein;
        StringSet zwoelf;
        zwoelf.openNote = {40, 52, 45, 57, 50, 62, 55, 67, 59, 59, 64, 64};
        allein.showState(zwoelf);
        allein.setAttribute(Qt::WA_DontShowOnScreen);
        allein.resize(420, allein.heightForWidth(420));
        allein.show();
        QCoreApplication::processEvents();
        const QFileInfo info(ziel);
        CHECK(allein.grab().save(info.dir().filePath(info.completeBaseName() + QStringLiteral("_schmal.") + info.suffix())));
    }
}
