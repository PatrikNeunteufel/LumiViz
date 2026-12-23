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

#include "LoopOhneEngine.hpp"
#include "AudioCore/Lautheit.hpp"
#include "loop/DrumKit.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Pedalplan.hpp"
#include "loop/Pegel.hpp"
#include "UI/widgets/Bedienhilfe.hpp"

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

TEST_SUITE("LoopPegelFenster")
{
    // Stufe 27f (S139, Entscheid Patrik LL14 a): Match level im Creator und im Fenster Instruments —
    // eigene Instrumente in einem Wegwerf-Ordner, die Rueckfrage ueber `setzeDialogBeobachterFuerTests`
    TEST_CASE("Loop Pegel 27f: Match im Creator, die Rueckfrage beim Speichern, die Marke im Fenster Instruments")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setzeEigenenInstrumentOrdnerFuerTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck()
            {
                setzeEigenenInstrumentOrdnerFuerTests(QString());
                lumi::ui::setzeDialogBeobachterFuerTests({});
            }
        } zurueck;

        // --- die Abweichung: ein Instrument doppelt so laut liegt 6,02 dB ueber dem Bezug
        Instrument orgel = *findeInstrument(QStringLiteral("organ"));
        REQUIRE(abstandZumBezug(orgel, kRate).has_value());
        CHECK(std::abs(*abstandZumBezug(orgel, kRate)) <= 0.05);  // mitgeliefert: auf dem Bezug
        Instrument laut = orgel;
        laut.laut = orgel.laut * 2.0;
        CHECK(*abstandZumBezug(laut, kRate) == doctest::Approx(20.0 * std::log10(2.0)).epsilon(0.01));
        CHECK(*lautAufBezug(laut, kRate) == doctest::Approx(orgel.laut).epsilon(0.001));
        CHECK_FALSE(abstandZumBezug(*findeInstrument(QStringLiteral("drum_kick")), kRate).has_value());

        // --- im Creator: die Anzeige, Match
        InstrumentCreator creator;  // nicht gezeigt
        creator.oeffne(laut);
        auto* zeile = creator.findChild<QLabel*>(QStringLiteral("creatorLoudness"));
        auto* angleichen = creator.findChild<QPushButton*>(QStringLiteral("creatorMatch"));
        auto* save = creator.findChild<QPushButton*>(QStringLiteral("creatorSave"));
        auto* saveAs = creator.findChild<QPushButton*>(QStringLiteral("creatorSaveAs"));
        REQUIRE(zeile != nullptr);
        REQUIRE(angleichen != nullptr);
        REQUIRE(save != nullptr);
        REQUIRE(saveAs != nullptr);
        creator.messeAbstand();
        REQUIRE(creator.abstand().has_value());
        CHECK(*creator.abstand() == doctest::Approx(6.02).epsilon(0.01));
        CHECK(zeile->text() == QStringLiteral("6.0 dB louder than the other instruments"));
        CHECK(angleichen->isEnabled());
        angleichen->click();
        CHECK(std::abs(*creator.abstand()) <= 0.05);
        CHECK(creator.instrument().laut == doctest::Approx(orgel.laut).epsilon(0.001));
        CHECK(zeile->text() == QStringLiteral("as loud as the other instruments"));
        CHECK_FALSE(angleichen->isEnabled());
        // ueber 1 geht es auch (LL6 a): ein leises wird angehoben
        creator.aendere([](Instrument& i) { i.laut = 0.05; });
        creator.messeAbstand();
        CHECK(zeile->text().endsWith(QStringLiteral("dB quieter than the other instruments")));
        REQUIRE(creator.gleicheAn());
        CHECK(std::abs(*creator.abstand()) <= 0.05);

        // --- Drums: nicht zu messen, sie folgen den Kits
        creator.oeffne(*findeInstrument(QStringLiteral("drum_kick")));
        creator.messeAbstand();
        CHECK_FALSE(creator.abstand().has_value());
        CHECK(zeile->text() == QStringLiteral("Drums follow the kits"));
        CHECK_FALSE(angleichen->isEnabled());

        // --- beim Speichern: weicht es ab, fragt der Creator — Save as it is, Match and save, Cancel
        QString antwort;
        int fragen = 0;
        QString frageText;
        lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
            if (d.objectName() == QStringLiteral("creatorLevelQuestion"))
            {
                ++fragen;
                auto& box = dynamic_cast<QMessageBox&>(d);
                frageText = box.text();
                // leer = abbrechen (ein leerer Name faende mit findChild jeden Knopf)
                if (antwort.isEmpty())
                    box.button(QMessageBox::Cancel)->click();
                else if (auto* knopf = d.findChild<QPushButton*>(antwort))
                    knopf->click();
                return static_cast<int>(QDialog::Accepted);
            }
            // der Name der eigenen Kopie: der Vorschlag
            if (auto* sichern = d.findChildren<QPushButton*>().isEmpty() ? nullptr : d.findChildren<QPushButton*>().last())
                sichern->click();
            return static_cast<int>(QDialog::Accepted);
        });
        Instrument eigenesLaut = laut;
        eigenesLaut.titel = QStringLiteral("Loud Organ");
        REQUIRE(speichereEigenes(eigenesLaut, QStringLiteral("loud_organ")));
        Instrument eigenes;
        REQUIRE(holeInstrument(QStringLiteral("user:loud_organ"), eigenes));
        creator.oeffne(eigenes);
        creator.aendere([](Instrument& i) { i.beschreibung = QStringLiteral("loud"); });
        // abbrechen: nichts geschrieben
        antwort.clear();
        save->click();
        CHECK(fragen == 1);
        CHECK(frageText == QStringLiteral("Loud Organ is 6.0 dB louder than the other instruments. Match its level before saving?"));
        CHECK(creator.geaendert());
        // so lassen: geschrieben, wie es ist
        antwort = QStringLiteral("creatorLevelKeep");
        save->click();
        CHECK(fragen == 2);
        CHECK_FALSE(creator.geaendert());
        REQUIRE(holeInstrument(QStringLiteral("user:loud_organ"), eigenes));
        CHECK(eigenes.laut == doctest::Approx(laut.laut));
        // im Fenster Instruments: die Marke bei diesem eigenen
        {
            InstrumentPalette fenster;
            fenster.liesNeu();
            fenster.warteAufAbstaende();  // gemessen wird auf einem Thread (IP1 a)
            REQUIRE(fenster.abstandVon(QStringLiteral("user:loud_organ")).has_value());
            CHECK(*fenster.abstandVon(QStringLiteral("user:loud_organ")) == doctest::Approx(6.02).epsilon(0.01));
            CHECK_FALSE(fenster.abstandVon(QStringLiteral("organ")).has_value());  // mitgeliefert: keine
            const auto* baum = fenster.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
            REQUIRE(baum != nullptr);
            const auto treffer = baum->findItems(QStringLiteral("Loud Organ"), Qt::MatchExactly | Qt::MatchRecursive, 0);
            REQUIRE_FALSE(treffer.isEmpty());
            CHECK(treffer.front()->text(1) == QStringLiteral("+6.0 dB"));
            CHECK(treffer.front()->text(0) == QStringLiteral("Loud Organ"));  // der Name bleibt, wie er ist
            if (const QString bild = qEnvironmentVariable("LUMIVIZ_MATCH_LEVEL_BILD"); !bild.isEmpty())
            {
                fenster.resize(330, 560);
                (void)fenster.waehle(QStringLiteral("user:loud_organ"));
                CHECK(fenster.grab().save(bild + QStringLiteral(".instruments.png")));
            }
        }
        // angleichen und speichern: auf dem Bezug; danach fragt Save nicht mehr
        creator.aendere([](Instrument& i) { i.beschreibung = QStringLiteral("matched"); });
        antwort = QStringLiteral("creatorLevelMatchSave");
        save->click();
        CHECK(fragen == 3);
        CHECK_FALSE(creator.geaendert());
        REQUIRE(holeInstrument(QStringLiteral("user:loud_organ"), eigenes));
        CHECK(eigenes.laut == doctest::Approx(orgel.laut).epsilon(0.001));
        creator.aendere([](Instrument& i) { i.beschreibung = QStringLiteral("again"); });
        save->click();
        CHECK(fragen == 3);
        CHECK_FALSE(creator.geaendert());
        {
            InstrumentPalette fenster;
            fenster.liesNeu();
            fenster.warteAufAbstaende();
            CHECK_FALSE(fenster.abstandVon(QStringLiteral("user:loud_organ")).has_value());
        }
        // Save as... fragt ebenso (der Knopf ruft frageNachPegel vor dem Namen; der Name-Dialog
        // laeuft ueber exec und wird hier nicht geoeffnet)
        creator.aendere([](Instrument& i) { i.laut *= 4.0; });
        antwort = QStringLiteral("creatorLevelKeep");
        CHECK(creator.frageNachPegel());
        CHECK(fragen == 4);
        antwort.clear();
        CHECK_FALSE(creator.frageNachPegel());  // abgebrochen
        CHECK(saveAs->isEnabled());

        if (const QString bild = qEnvironmentVariable("LUMIVIZ_MATCH_LEVEL_BILD"); !bild.isEmpty())
        {
            creator.resize(1500, 1020);
            creator.messeAbstand();
            CHECK(creator.grab().save(bild));
        }
    }

    TEST_CASE("Loop Pegel IP1: das Fenster Instruments misst auf einem Thread und merkt sich die Werte")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        QTemporaryDir tmp;
        REQUIRE(tmp.isValid());
        setzeEigenenInstrumentOrdnerFuerTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
        struct Zurueck
        {
            ~Zurueck() { setzeEigenenInstrumentOrdnerFuerTests(QString()); }
        } zurueck;

        Instrument laut = *findeInstrument(QStringLiteral("organ"));
        laut.laut *= 2.0;  // 6,02 dB ueber dem Bezug
        laut.titel = QStringLiteral("Loud Organ");
        REQUIRE(speichereEigenes(laut, QStringLiteral("loud_organ")));
        vergissGemerkteAbstaende();
        const int vorher = gemesseneAbstaende();
        const QString nennung = QStringLiteral("user:loud_organ");

        // gebaut: gelesen, nichts gemessen
        InstrumentPalette fenster;
        CHECK_FALSE(fenster.misstNoch());
        CHECK(gemesseneAbstaende() == vorher);

        // gezeigt bzw. neu gelesen: die Oberflaeche kommt sofort zurueck, der Wert noch nicht
        fenster.liesNeu();
        CHECK(fenster.misstNoch());
        CHECK_FALSE(fenster.abstandVon(nennung).has_value());
        const auto* baum = fenster.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
        REQUIRE(baum != nullptr);
        const auto zeile = [baum] {
            const auto treffer = baum->findItems(QStringLiteral("Loud Organ"), Qt::MatchExactly | Qt::MatchRecursive, 0);
            return treffer.isEmpty() ? nullptr : treffer.front();
        };
        REQUIRE(zeile() != nullptr);
        CHECK(zeile()->text(1).isEmpty());

        // der Takt des Fensters sammelt das Ergebnis ein, die Spalte fuellt sich
        for (int runde = 0; runde < 600 && fenster.misstNoch(); ++runde)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(50);
        }
        REQUIRE_FALSE(fenster.misstNoch());
        REQUIRE(fenster.abstandVon(nennung).has_value());
        CHECK(*fenster.abstandVon(nennung) == doctest::Approx(6.02).epsilon(0.01));
        CHECK(zeile()->text(1) == QStringLiteral("+6.0 dB"));
        CHECK(gemesseneAbstaende() == vorher + 1);

        // ein zweites Fenster: gemerkt, sofort da, nicht noch einmal gemessen
        {
            InstrumentPalette zweites;
            zweites.liesNeu();
            CHECK_FALSE(zweites.misstNoch());
            REQUIRE(zweites.abstandVon(nennung).has_value());
            CHECK(*zweites.abstandVon(nennung) == doctest::Approx(6.02).epsilon(0.01));
            CHECK(gemesseneAbstaende() == vorher + 1);
        }

        // geaendert: ein neuer Abdruck, also neu gemessen
        laut.laut *= 2.0;  // 12,04 dB
        REQUIRE(speichereEigenes(laut, QStringLiteral("loud_organ")));
        fenster.liesNeu();
        CHECK(fenster.misstNoch());
        fenster.warteAufAbstaende();
        REQUIRE(fenster.abstandVon(nennung).has_value());
        CHECK(*fenster.abstandVon(nennung) == doctest::Approx(12.04).epsilon(0.01));
        CHECK(gemesseneAbstaende() == vorher + 2);

        // laeuft noch eine Messung, wenn das Fenster stirbt, bricht es sie ab und wartet
        laut.laut *= 1.5;  // ein Wert, der noch nicht gemerkt ist
        REQUIRE(speichereEigenes(laut, QStringLiteral("loud_organ")));
        {
            InstrumentPalette kurz;
            kurz.liesNeu();
            CHECK(kurz.misstNoch());
        }
        vergissGemerkteAbstaende();
    }

    TEST_CASE("Loop Pegel CR1: der Creator misst nach einer Aenderung auf einem Thread und merkt sich die Werte")
    {
        int argc = 1;
        char arg0[10] = "UnitTests";
        char* argv[2] = {arg0, nullptr};
        QApplication app{argc, argv};
        const Instrument orgel = *findeInstrument(QStringLiteral("organ"));
        Instrument laut = orgel;
        laut.laut *= 2.0;  // 6,02 dB ueber dem Bezug
        vergissGemerkteAbstaende();
        const int vorher = gemesseneAbstaende();

        InstrumentCreator creator;  // nicht gezeigt
        creator.oeffne(laut);
        const auto* zeile = creator.findChild<QLabel*>(QStringLiteral("creatorLoudness"));
        const auto* angleichen = creator.findChild<QPushButton*>(QStringLiteral("creatorMatch"));
        REQUIRE(zeile != nullptr);
        REQUIRE(angleichen != nullptr);

        // was der Takt tut: nicht gemerkt, also auf dem Thread — die Oberflaeche kommt sofort zurueck
        creator.starteMessung();
        CHECK(creator.misstNoch());
        CHECK_FALSE(creator.abstand().has_value());
        CHECK(zeile->text() == QStringLiteral("Measuring loudness..."));
        CHECK_FALSE(angleichen->isEnabled());
        // der Takt des Creators sammelt das Ergebnis ein
        for (int runde = 0; runde < 600 && creator.misstNoch(); ++runde)
        {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
            QThread::msleep(50);
        }
        REQUIRE_FALSE(creator.misstNoch());
        REQUIRE(creator.abstand().has_value());
        CHECK(*creator.abstand() == doctest::Approx(6.02).epsilon(0.01));
        CHECK(zeile->text() == QStringLiteral("6.0 dB louder than the other instruments"));
        CHECK(angleichen->isEnabled());
        CHECK(gemesseneAbstaende() == vorher + 1);

        // gemerkt: ein zweiter Creator mit demselben Instrument zeigt es sofort, misst nicht noch einmal
        {
            InstrumentCreator zweiter;
            zweiter.oeffne(laut);
            zweiter.starteMessung();
            CHECK_FALSE(zweiter.misstNoch());
            REQUIRE(zweiter.abstand().has_value());
            CHECK(*zweiter.abstand() == doctest::Approx(6.02).epsilon(0.01));
            CHECK(gemesseneAbstaende() == vorher + 1);
        }

        // waehrend der Messung geaendert: das Ergebnis gilt nicht mehr, gemessen wird das Instrument, wie es jetzt ist
        creator.aendere([](Instrument& i) { i.laut *= 0.75; });  // ein Wert, der noch nicht gemerkt ist
        creator.starteMessung();
        CHECK(creator.misstNoch());
        creator.aendere([&orgel](Instrument& i) { i.laut = orgel.laut; });  // auf dem Bezug, noch nicht gemerkt
        creator.starteMessung();  // laeuft schon: wartet auf die erste
        creator.warteAufAbstand();
        REQUIRE(creator.abstand().has_value());
        CHECK(std::abs(*creator.abstand()) <= 0.05);
        CHECK(zeile->text() == QStringLiteral("as loud as the other instruments"));
        CHECK(gemesseneAbstaende() == vorher + 3);

        // nicht messbar (Drums): ohne Thread
        creator.oeffne(*findeInstrument(QStringLiteral("drum_kick")));
        creator.starteMessung();
        CHECK_FALSE(creator.misstNoch());
        CHECK_FALSE(creator.abstand().has_value());
        CHECK(zeile->text() == QStringLiteral("Drums follow the kits"));

        // laeuft noch eine Messung, wenn der Creator stirbt, wartet er auf sie
        {
            InstrumentCreator kurz;
            Instrument neu = orgel;
            neu.laut *= 1.25;  // noch nicht gemerkt (1,5 ist es schon: 2 · 0,75 oben)
            kurz.oeffne(neu);
            kurz.starteMessung();
            CHECK(kurz.misstNoch());
        }
        vergissGemerkteAbstaende();
    }
}
