/**
 * @file test_LoopDeluxe.cpp
 * @brief Loop: die Marke *Deluxe* (docs/audio/Spielweisen_Konzept.md UF16 a, Stufe 31h-2) und die zwei gedachten
 *        Glasfluegel (UF14 a, 31h-1) — ohne Ton, ohne gezeigtes Fenster.
 *
 * Die Dateien liest der erste Fall vom Arbeitsordner aus (Projekt-Root). `LUMIVIZ_DELUXE_BILD=<datei.png>` legt ein Bild
 * des Fensters *Instruments* ab.
 */
#include <doctest.h>

#include "loop/Deluxe.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QSettings>
#include <QTemporaryDir>
#include <QTreeWidget>

using namespace lumi::loop;

namespace
{

Instrument lies(const QString& name)
{
    QFile f(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(f.open(QIODevice::ReadOnly), name.toStdString() << " nicht gefunden — aus dem Projekt-Root starten");
    REQUIRE(ausJson(QJsonDocument::fromJson(f.readAll()).object(), i));
    i.name = name;
    return i;
}

/// Das Blatt eines Instruments unter seiner Art im Baum des Fensters.
QTreeWidgetItem* blattVon(const InstrumentPalette& fenster, const QString& titel)
{
    const auto* baum = fenster.findChild<QTreeWidget*>(QStringLiteral("instrumentPaletteTree"));
    REQUIRE(baum != nullptr);
    for (int i = 0; i < baum->topLevelItemCount(); ++i)
        for (int k = 0; k < baum->topLevelItem(i)->childCount(); ++k)
            if (baum->topLevelItem(i)->child(k)->text(0) == titel) return baum->topLevelItem(i)->child(k);
    return nullptr;
}

}  // namespace

TEST_CASE("Loop Deluxe 31h-1 die Glasfluegel: der Fluegel mit den Glasboeden, sonst gleich")
{
    const Instrument holz = lies(QStringLiteral("grand_piano"));
    const std::pair<const char*, const char*> glaeser[] = {{"grand_piano_glass", "lib:steinway_d_glass"},
                                                           {"grand_piano_glass_thin", "lib:steinway_d_glass_same_mass"}};
    for (const auto& [name, koerper] : glaeser)
    {
        CAPTURE(name);
        Instrument glas = lies(QLatin1String(name));
        CHECK(glas.beschreibung.startsWith(QStringLiteral("Imagined instrument")));
        REQUIRE(glas.schichten.size() == 1);
        CHECK(glas.schichten[0].koerper == QLatin1String(koerper));
        // Saiten, Hammer, Pedale: Wert fuer Wert die des Fluegels — aendert er sich, sind die Glasfluegel neu zu schreiben
        glas.schichten[0].koerper = holz.schichten[0].koerper;
        CHECK_MESSAGE(glas.schichten == holz.schichten, "veraltet: Schicht aus grand_piano.lvinst uebernehmen, Pegel neu messen");
        CHECK(glas.tastatur == holz.tastatur);
    }
}

TEST_CASE("Loop Deluxe 31h-2 abgeleitet aus dem, was die Datei rechnet")
{
    // DX1 a (S302): dazu die gezupften Saiten mit Koerper
    for (const char* name : {"grand_piano", "grand_piano_glass", "grand_piano_glass_thin", "concert_harp", "lute", "oud",
                             "classical_guitar", "classical_guitar_6d", "harpsichord"})
    {
        CAPTURE(name);
        CHECK(deluxeVon(lies(QLatin1String(name))) != nullptr);
    }
    // eine Hammer-Saite ohne Koerper, das einfache Klavier, ein anderer Kern
    for (const char* name : {"upright_piano", "electric_grand_piano", "piano", "marimba", "trumpet", "nylon_guitar", "harp"})
    {
        CAPTURE(name);
        CHECK(deluxeVon(lies(QLatin1String(name))) == nullptr);
    }

    Instrument i = lies(QStringLiteral("grand_piano"));
    i.schichten[0].an = false;  // eine stumme Schicht rechnet nichts
    CHECK(deluxeVon(i) == nullptr);
    i.schichten[0].an = true;
    i.schichten[0].koerper.clear();
    CHECK(deluxeVon(i) == nullptr);

    // jedes Verfahren sagt, was es rechnet und warum es dauert
    REQUIRE_FALSE(deluxeVerfahren().empty());
    for (const DeluxeVerfahren& v : deluxeVerfahren())
    {
        CAPTURE(v.kern.toStdString());
        CHECK_FALSE(v.was.isEmpty());
        CHECK_FALSE(v.zeit.isEmpty());
        const QString hinweis = deluxeHinweis(v);
        CHECK(hinweis.contains(v.was));
        CHECK(hinweis.contains(v.zeit));
        CHECK(hinweis.endsWith(QLatin1Char('.')));
    }
}

TEST_CASE("Loop Deluxe 31h-2 die Marke im Fenster Instruments")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    const QApplication app(argc, argv);
    const QString org = QCoreApplication::organizationName();
    const QString programm = QCoreApplication::applicationName();
    QCoreApplication::setOrganizationName(QStringLiteral("LumiVizTest"));
    QCoreApplication::setApplicationName(QStringLiteral("LoopDeluxe"));
    QSettings().clear();
    const QTemporaryDir tmp;
    REQUIRE(tmp.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(QDir(tmp.path()).filePath(QStringLiteral("instruments")));
    {
        InstrumentPalette fenster;
        QTreeWidgetItem* fluegel = blattVon(fenster, QStringLiteral("Grand Piano"));
        REQUIRE(fluegel != nullptr);
        CHECK(fluegel->text(1) == deluxeTitel());
        CHECK(fluegel->toolTip(1) == deluxeHinweis(deluxeVerfahren().front()));
        QTreeWidgetItem* einfach = blattVon(fenster, QStringLiteral("Piano"));
        REQUIRE(einfach != nullptr);
        CHECK(einfach->text(1).isEmpty());
        CHECK(einfach->toolTip(1).isEmpty());

        // unten hinter Art und Genres, mit demselben Hinweis
        const auto* titel = fenster.findChild<QLabel*>(QStringLiteral("instrumentPaletteTitle"));
        REQUIRE(titel != nullptr);
        REQUIRE(fenster.waehle(QStringLiteral("grand_piano_glass")));
        CHECK(titel->text().contains(deluxeTitel()));
        CHECK_FALSE(titel->toolTip().isEmpty());
        if (const QString bild = qEnvironmentVariable("LUMIVIZ_DELUXE_BILD"); !bild.isEmpty())
        {
            fenster.resize(420, 620);
            CHECK(fenster.grab().save(bild));
        }
        REQUIRE(fenster.waehle(QStringLiteral("piano")));
        CHECK_FALSE(titel->text().contains(deluxeTitel()));
        CHECK(titel->toolTip().isEmpty());

        // die Suche findet die Marke
        fenster.setzeSuche(QStringLiteral("deluxe"));
        CHECK(fenster.unter(QStringLiteral("Keys")).contains(QStringLiteral("grand_piano")));
        CHECK_FALSE(fenster.unter(QStringLiteral("Keys")).contains(QStringLiteral("piano")));
    }
    QSettings().clear();
    setzeEigenenInstrumentOrdnerFuerTests(QString());
    QCoreApplication::setOrganizationName(org);
    QCoreApplication::setApplicationName(programm);
}
