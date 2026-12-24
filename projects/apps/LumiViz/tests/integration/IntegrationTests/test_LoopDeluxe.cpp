/**
 * @file test_LoopDeluxe.cpp
 * @brief Loop: die Marke *Deluxe* (docs/audio/Spielweisen_Konzept.md UF16 a, Stufe 31h-2) und die zwei gedachten
 *        Glasfluegel (UF14 a, 31h-1) — ohne Ton, ohne gezeigtes Fenster.
 *
 * Die Dateien liest der erste Fall vom Arbeitsordner aus (Projekt-Root). `LUMIVIZ_DELUXE_BILD=<datei.png>` legt ein Bild
 * des Fensters *Instruments* ab.
 *
 * Dazu der Schreiber der Hoerliste der Stufe 31 (UF17 a): `LUMIVIZ_31H_WAV=<…\cmake\hoerproben\LumiViz\stufe_31h>`.
 */
#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "HoerlisteAblage.hpp"
#include "HoerlistePegel.hpp"
#include "LoopOhneEngine.hpp"
#include "loop/Deluxe.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentPalette.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Keyboard.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPixmap>
#include <QSettings>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <algorithm>
#include <cmath>
#include <vector>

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

TEST_CASE("Loop Stufe 31h Hoerproben (LUMIVIZ_31H_WAV) - Liste fuer HoerTest_Helper: Fluegel, Glasfluegel, Una corda, Geraeusche, Register des Cembalos")
{
    // Werkzeug (UF17 a, Muster `Loop Zupf 34k-10 Hoerproben`): schreibt die Liste an den Hoerort
    // `…\cmake\hoerproben\LumiViz\stufe_31h` und legt sie ins Repo (AU3-1 a). Jeder Klang ueber Planung und Rechenkern wie im
    // Programm, auf einen gemeinsamen Pegel (hoechstens −23 LUFS, Spitze hoechstens 0,89). Ohne die Variable nur eine Meldung.
    const QString ordner = qEnvironmentVariable("LUMIVIZ_31H_WAV");
    if (ordner.isEmpty())
    {
        MESSAGE("LUMIVIZ_31H_WAV nicht gesetzt — keine Hoerproben");
        return;
    }
    const QDir dir(ordner);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    const QTemporaryDir eigene;
    REQUIRE(eigene.isValid());
    setzeEigenenInstrumentOrdnerFuerTests(eigene.path());
    {
        Instrument ohne = lies(QStringLiteral("grand_piano"));
        REQUIRE(ohne.tastatur.has_value());
        REQUIRE(ohne.tastatur->geraeusche == TastenGeraeusche::Fluegel);
        ohne.tastatur->geraeusche = TastenGeraeusche::Keine;
        REQUIRE(speichereInstrument(ohne, QDir(eigene.path()).filePath(QStringLiteral("no_noises.lvinst"))));
    }

    /// Ein Ausschnitt eines Loops in Schritten, gerechnet wie im Programm.
    const auto rendere = [&](const Loop& loop, double vonSchritt, double schritte) {
        const Ablauf ablauf = plane(loop, kRate, instrumentAuskunft());
        const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
        const double jeSchritt = 60.0 / loop.bpm / loop.schritteJeSchlag * kRate;
        const auto von = static_cast<std::size_t>(std::llround(vonSchritt * jeSchritt));
        const auto zahl = static_cast<std::size_t>(std::llround(schritte * jeSchritt));
        std::vector<float> alles(2 * (von + zahl), 0.0f);
        rechne(ablauf, klaenge, 0, static_cast<int>(von + zahl), alles.data());
        std::vector<float> aus(alles.begin() + static_cast<std::ptrdiff_t>(2 * von), alles.end());
        // 10 ms ausblenden: ein Ausschnitt endet sonst mit einem Knack
        const std::size_t rampe = std::min<std::size_t>(zahl, kRate / 100);
        for (std::size_t i = 0; i < rampe; ++i)
            for (std::size_t c = 0; c < 2; ++c) aus[2 * (zahl - 1 - i) + c] *= static_cast<float>(i) / static_cast<float>(rampe);
        return aus;
    };
    /// Eine Note, 2 s gehalten, dazu der Nachklang (zusammen 4 s).
    const auto note = [&](const QString& instrument, int taste, int staerkeDb, bool unaCorda) {
        Loop loop;
        loop.bpm = 120.0;  // ein Schritt = 125 ms
        Muster m;
        m.name = QStringLiteral("Note");
        m.art = MusterArt::Instrument;
        m.instrument = instrument;
        m.takte = 4;
        m.noten = {Note{0, 16, taste, std::pow(10.0, staerkeDb / 20.0)}};
        if (unaCorda) m.zeitspuren.schalter = {SchalterSpur{QStringLiteral("unaCorda"), {{0.0, 1.0}}}};
        loop.muster = {m};
        loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
        loop.richte();
        return rendere(loop, 0.0, 32.0);
    };

    QJsonArray klaenge, messwerte, punkte;
    QStringList ids;
    std::vector<hoerliste::Klang> gerechnet;
    const auto ablegen = [&](const QString& id, std::vector<float> daten, QJsonObject achsen, const QString& fassung) {
        REQUIRE_MESSAGE(!ids.contains(id), "doppelt: " << id.toStdString());
        ids << id;
        const lumi::audio::Loudness vorher = lumi::audio::measureLoudness(daten, kRate);
        const QString datei = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        gerechnet.push_back(hoerliste::Klang{id, datei, std::move(daten)});
        klaenge.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), datei}, {QStringLiteral("fassung"), fassung},
                                   {QStringLiteral("achsen"), achsen}});
        messwerte.append(QJsonObject{{QStringLiteral("achsen"), achsen},
                                     {QStringLiteral("fassung"), fassung},
                                     {QStringLiteral("werte"), QJsonArray{QJsonValue(QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), vorher.silence ? -300.0 : std::round(vorher.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}})}}});
        return id;
    };
    const auto punktId = [&] { return QStringLiteral("p%1").arg(punkte.size() + 1, 3, 10, QLatin1Char('0')); };
    const auto einzel = [&](const QString& id, const QString& frage) {
        punkte.append(QJsonObject{{QStringLiteral("id"), punktId()},
                                  {QStringLiteral("art"), QStringLiteral("einzel")},
                                  {QStringLiteral("klang"), id},
                                  {QStringLiteral("frage"), frage},
                                  {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    };
    int paare = 0;
    const auto paar = [&](const QString& a, const QString& b, const QString& frage) {
        punkte.append(QJsonObject{{QStringLiteral("id"), punktId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), frage}});
        ++paare;
    };
    const auto achsen = [](const QString& instrument, const QString& taste, const QString& staerke, const QString& spielweise = {}) {
        QJsonObject a{{QStringLiteral("instrument"), instrument}, {QStringLiteral("ton"), taste}, {QStringLiteral("staerke"), staerke}};
        if (!spielweise.isEmpty()) a[QStringLiteral("spielweise")] = spielweise;
        return a;
    };
    const QString vorgabe = QStringLiteral("vorgabe");
    const QString holz = QStringLiteral("grand_piano");
    const std::pair<QString, QString> glaeser[] = {{QStringLiteral("grand_piano_glass"), QStringLiteral("glas")},
                                                   {QStringLiteral("grand_piano_glass_thin"), QStringLiteral("glas_duenn")}};

    // (A) der Fluegel in drei Lagen und drei Staerken
    for (const int taste : {33, 60, 84})
        for (const int db : {-24, -10, 0})
        {
            const QString staerke = QStringLiteral("a%1").arg(db);
            einzel(ablegen(QStringLiteral("grand_piano_%1_%2").arg(taste).arg(staerke), note(holz, taste, db, false),
                           achsen(lies(holz).titel, tonName(taste), staerke), vorgabe),
                   QStringLiteral("Klingt es nach einem Fluegel? Farbe ueber die Staerke glaubhaft?"));
        }
    // (B) die Glasfluegel gegen ihn, Ton fuer Ton (UF14 a: auf c kippt es, wenn sie nicht vorzeigbar sind)
    for (const auto& [name, fassung] : glaeser)
        for (const int taste : {33, 60, 84})
            paar(ablegen(QStringLiteral("%1_%2_a-10").arg(name).arg(taste), note(name, taste, -10, false),
                         achsen(lies(name).titel, tonName(taste), QStringLiteral("a-10")), fassung),
                 QStringLiteral("grand_piano_%1_a-10").arg(taste), QStringLiteral("Welcher Ton klingt mehr nach einem Fluegel?"));
    // (C) zwei Takte des Beispiels: Holz, Glas, duennes Glas, ohne Geraeusche der Mechanik
    Loop demo;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/grand_piano_demo.lvloop"), demo));
    REQUIRE(demo.muster.size() == 1);
    const auto beispiel = [&](const QString& instrument) {
        Loop l = demo;
        l.muster.front().instrument = instrument;
        l.richte();
        return rendere(l, 0.0, 2.0 * l.schritteJeTakt());
    };
    const QString stueck = QStringLiteral("Beispiel, Takte 1 und 2"), imLoop = QStringLiteral("loop");
    const QString demoHolz = ablegen(QStringLiteral("demo_grand_piano"), beispiel(holz), achsen(lies(holz).titel, stueck, imLoop), vorgabe);
    for (const auto& [name, fassung] : glaeser)
    {
        const QString id = ablegen(QStringLiteral("demo_") + name, beispiel(name), achsen(lies(name).titel, stueck, imLoop), fassung);
        einzel(id, QStringLiteral("Ein gedachter Fluegel mit Boden aus Glas: vorzeigbar als eigenes Instrument?"));
        paar(id, demoHolz, QStringLiteral("Welcher klingt mehr nach einem Fluegel?"));
    }
    paar(demoHolz,
         ablegen(QStringLiteral("demo_grand_piano_no_noises"), beispiel(QStringLiteral("user:no_noises")), achsen(lies(holz).titel, stueck, imLoop),
                 QStringLiteral("ohne_geraeusche")),
         QStringLiteral("Welcher klingt natuerlicher (mit leisen Geraeuschen von Taste und Pedal)?"));
    // (D) Una corda, auf gleiche Lautheit gebracht: es bleibt die Farbe und der laengere Nachklang
    for (const int taste : {55, 72, 84})
    {
        const QString mit = ablegen(QStringLiteral("grand_piano_%1_a-10_una_corda").arg(taste), note(holz, taste, -10, true),
                                    achsen(lies(holz).titel, tonName(taste), QStringLiteral("a-10"), QStringLiteral("una_corda")), QStringLiteral("una_corda"));
        const QString ohne = taste == 84 ? QStringLiteral("grand_piano_84_a-10")
                                         : ablegen(QStringLiteral("grand_piano_%1_a-10").arg(taste), note(holz, taste, -10, false),
                                                   achsen(lies(holz).titel, tonName(taste), QStringLiteral("a-10")), vorgabe);
        paar(mit, ohne, QStringLiteral("Welcher klingt nach getretenem linken Pedal (weicher, laenger singend)?"));
    }
    // (E) die Registrierungen des Cembalos aus seinem Loop, je ein Dreiklang (RG1 a bis RG3 a)
    {
        Loop cembalo;
        REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/harpsichord.lvloop"), cembalo));
        std::erase_if(cembalo.muster, [](const Muster& m) { return m.name != QStringLiteral("Techniques"); });
        REQUIRE(cembalo.muster.size() == 1);
        cembalo.kanaele = {{QStringLiteral("Techniques"), true, {{QStringLiteral("Techniques"), 0, 1}}}};
        cembalo.richte();
        const std::vector<float> alle = rendere(cembalo, 0.0, 64.0);
        const std::size_t halb = alle.size() / 8;
        const std::pair<const char*, const char*> stand[] = {
            {"8_back", "8' back: klingt es nach einem Cembalo?"},
            {"8_front", "8' front allein: klingt es nach dem anderen 8' desselben Cembalos (naeher am Sattel gezupft oder weiter weg)?"},
            {"8_8", "Beide 8': klingt es glaubhaft voller, ohne auseinanderzufallen?"},
            {"8_4", "8' und 4': steht das 4' (eine Oktave hoeher) richtig, nicht zu schwach und nicht zu laut?"},
            {"full", "Alle drei: klingt es nach dem vollen Werk?"},
            {"buff_stop", "Buff stop: klingt es nach Lautenzug (gedaempft, kurz)?"}};
        const QString titel = lies(QStringLiteral("harpsichord")).titel;
        for (std::size_t i = 0; i < std::size(stand); ++i)
        {
            const QString art = QLatin1String(stand[i].first);
            einzel(ablegen(QStringLiteral("harpsichord_") + art,
                           std::vector<float>(alle.begin() + static_cast<std::ptrdiff_t>(i * halb), alle.begin() + static_cast<std::ptrdiff_t>((i + 1) * halb)),
                           achsen(titel, QStringLiteral("Dreiklang"), imLoop, art), i == 0 ? vorgabe : QStringLiteral("register")),
                   QString::fromUtf8(stand[i].second));
        }
        paar(QStringLiteral("harpsichord_8_back"), QStringLiteral("harpsichord_8_front"), QStringLiteral("Welches 8' klingt heller und naeselnder?"));
    }
    // (F) das halbe Pedal an G3 (S306): 1 s gehalten, das Pedal kommt vor dem Loslassen
    {
        const auto mitPedal = [&](double stellung) {
            Loop loop;
            loop.bpm = 120.0;  // ein Schritt = 125 ms
            Muster m;
            m.name = QStringLiteral("Note");
            m.art = MusterArt::Instrument;
            m.instrument = holz;
            m.takte = 4;
            m.noten = {Note{0, 8, 55, std::pow(10.0, -10 / 20.0)}};
            if (stellung > 0.0) m.zeitspuren.von(Steuerspur::Sustain) = {{0.0, stellung}};
            loop.muster = {m};
            loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
            loop.richte();
            return rendere(loop, 0.0, 32.0);
        };
        const auto lege = [&](const char* art, double stellung, const QString& fassung) {
            return ablegen(QStringLiteral("grand_piano_55_pedal_") + QLatin1String(art), mitPedal(stellung),
                           achsen(lies(holz).titel, tonName(55), QStringLiteral("a-10"), QStringLiteral("pedal_") + QLatin1String(art)), fassung);
        };
        const QString ohne = lege("ohne", 0.0, vorgabe), halb = lege("halb", 0.5, QStringLiteral("halbes_pedal")),
                      ganz = lege("ganz", 1.0, QStringLiteral("ganzes_pedal"));
        paar(halb, ohne, QStringLiteral("Welcher klingt nach halb getretenem Pedal (der Ton wird beim Loslassen leiser und klingt kurz nach)?"));
        paar(halb, ganz, QStringLiteral("Welcher klingt nach halb getretenem Pedal (nicht frei weiter wie mit ganzem)?"));
        paar(ganz, ohne, QStringLiteral("Welcher klingt nach ganz getretenem Pedal?"));
    }
    setzeEigenenInstrumentOrdnerFuerTests(QString());

    const qsizetype punkteGeplant = punkte.size();
    const hoerliste::Bereinigt bereinigt = hoerliste::bereinige(klaenge, messwerte, punkte, gerechnet, kRate);
    const hoerliste::Pegel pegel = hoerliste::gleicheAn(gerechnet, kRate, -23.0, 0.89);
    hoerliste::ohneKlaenge(klaenge, messwerte, punkte, pegel.stille);
    const QStringList summen = hoerliste::schreibeKlaenge(dir, gerechnet, kRate);
    const QJsonObject liste{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz Stufe 31: Fluegel, Glasfluegel, Una corda, Mechanik, Register des Cembalos")},
        {QStringLiteral("ziel"), QStringLiteral("Abschluss der Stufe 31 (UF17 a): der Fluegel nach Lage und Staerke, die zwei Glasfluegel gegen ihn, "
                                                "Geraeusche der Mechanik, Una corda, die Registrierungen des Cembalos, das halbe Pedal")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), pegel.ziel}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QJsonValue(QStringLiteral("instrument"))}},
        {QStringLiteral("fassungen"),
         QJsonObject{{vorgabe, QStringLiteral("die mitgelieferte Datei, gerechnet wie im Programm")},
                     {QStringLiteral("glas"), QStringLiteral("grand_piano_glass: derselbe Fluegel mit Boden aus Glas")},
                     {QStringLiteral("glas_duenn"), QStringLiteral("grand_piano_glass_thin: duennes Glas mit der Masse des Holzbodens")},
                     {QStringLiteral("ohne_geraeusche"), QStringLiteral("der Fluegel ohne Mechanical noises")},
                     {QStringLiteral("una_corda"), QStringLiteral("der Fluegel mit getretenem linken Pedal (Spur unaCorda)")},
                     {QStringLiteral("halbes_pedal"), QStringLiteral("der Fluegel mit halb getretenem Pedal (Sustain 0,5)")},
                     {QStringLiteral("ganzes_pedal"), QStringLiteral("der Fluegel mit ganz getretenem Pedal (Sustain 1)")},
                     {QStringLiteral("register"), QStringLiteral("das Cembalo mit einer anderen Registrierung")}}},
        {QStringLiteral("klaenge"), klaenge},
        {QStringLiteral("messwerte"), messwerte},
        {QStringLiteral("punkte"), punkte}};
    QFile aus(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(aus.write(QJsonDocument(liste).toJson(QJsonDocument::Indented)) > 0);
    aus.close();
    QFile summenDatei(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(summenDatei.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_31H_WAV=<dieser Ordner> LumiViz.IntegrationTests "
                      "--test-case=\"Loop Stufe 31h Hoerproben*\"\n";
    for (const QString& z : summen) text += z.toUtf8() + '\n';
    REQUIRE(summenDatei.write(text) > 0);
    summenDatei.close();
    hoerliste::legeInsRepo(dir);
    MESSAGE(klaenge.size() << " Klaenge, " << punkte.size() << " Punkte (davon " << paare << " Paare), " << pegel.ziel << " LUFS; still: "
                           << pegel.stille.join(QStringLiteral(", ")).toStdString() << "; ohne Ton: " << bereinigt.ohneTon.join(QStringLiteral(", ")).toStdString()
                           << "; gleich klingend: " << bereinigt.gleich.join(QStringLiteral(", ")).toStdString());
    CHECK(paare == 6 + 3 + 3 + 1 + 3);
    CHECK(punkteGeplant == 9 + 6 + 5 + 3 + 7 + 3);
    CHECK(bereinigt.ohneTon.isEmpty());
    CHECK(pegel.stille.isEmpty());
}
