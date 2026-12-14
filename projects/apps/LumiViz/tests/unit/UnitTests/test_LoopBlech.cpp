/**
 ****************************************************************************************
 * @file   test_LoopBlech.cpp
 * @brief  Stufe 34m-8: der Kern `lipReed` im Ton der App — Schalter-Spuren ueber die Zeit (BW5 a), Fall, Doit und Growl
 *         an der Note (BW1 a, BW2 a), der Daempfer als Spur `mute` (BW3 a) (docs/audio/Instrumente_IC_Konzept.md 34m-8)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Die Posaune als Kern-Schicht mit der Stimmung aus `werte/blech_ic.txt` (die
 * `.lvinst` kommen mit 34m-9). Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 ****************************************************************************************
 */

#include <doctest.h>

#include "InstrumentModels/blech/BlechKern.hpp"
#include "loop/Auskunft.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/Pedalplan.hpp"
#include "loop/Spielweise.hpp"

#include <QApplication>
#include <QPixmap>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace kern = lumi::kern;
namespace blech = lumi::kern::blech;

namespace
{

constexpr int kRate = 48000;

/// Die Posaune als Kern-Schicht: die Vorlage mit den gestimmten Kurven aus `werte/blech_ic.txt` und Bezug 1.
Instrument posaune()
{
    const blech::Vorlage* v = nullptr;
    for (const blech::Vorlage& x : blech::vorlagen())
        if (x.name == "trombone") v = &x;
    REQUIRE(v != nullptr);
    kern::Werte w = blech::werteVon(*v);
    std::ifstream f("projects/apps/LumiViz/tests/unit/UnitTests/werte/blech_ic.txt");
    REQUIRE_MESSAGE(f.good(), "werte/blech_ic.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    std::map<std::string, kern::Kurve> kurven;
    std::string zeile;
    while (std::getline(f, zeile))
    {
        std::istringstream z(zeile);
        std::string art, instrument, name, hex;
        int note = 0;
        double wert = 0.0;
        if (!(z >> art >> instrument) || art != "kurve" || instrument != "trombone") continue;
        z >> name >> note >> hex >> wert;
        kurven[name].punkte.push_back({note, wert});
    }
    REQUIRE(kurven.size() == 21);  // seit S272 dazu zehn Stufen und die Dynamik (BD1 a, BD3 a)
    for (auto& [name, k] : kurven)
    {
        k.belegkraft = kern::Belegkraft::Rechnung;
        k.herkunft = "werte/blech_ic.txt";
        w.setze(name, k);
    }
    w.setze(std::string(blech::kBezug), 1.0);
    Instrument i;
    i.titel = QStringLiteral("Trombone");
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(blech::kKernName.data(), static_cast<qsizetype>(blech::kKernName.size()));
    s.kernWerte = w;
    std::vector<std::string> fehler;
    richteSchicht(s, &fehler);
    REQUIRE_MESSAGE(fehler.empty(), (fehler.empty() ? std::string() : fehler.front()));
    i.schichten[0] = s;
    return i;
}

const Instrument& diePosaune()
{
    static const Instrument i = posaune();
    return i;
}

TonAngabe ton(int hoehe, int dauerMs)
{
    TonAngabe t;
    t.instrument = QStringLiteral("trombone");
    t.hoehe = hoehe;
    t.dauerMs = dauerMs;
    return t;
}

}  // namespace

TEST_CASE("Loop Blech 34m-8: Auskunft, Name des Tons und Planung der Schalter-Spuren ueber die Zeit (BW5 a)")
{
    const InstrumentAuskunft a = auskunftVon(diePosaune());
    CHECK(a.schalterUeberDieZeit);
    CHECK(a.geblasen);
    const auto k = [&](const char* name) {
        const auto it = std::find_if(a.schalter.begin(), a.schalter.end(), [&](const KernSchalter& s) { return s.name == QLatin1String(name); });
        REQUIRE(it != a.schalter.end());
        return *it;
    };
    CHECK(k("mute").ganzzahl);
    CHECK(k("mute").vorgabe == 0.0);
    CHECK(k("wah").vorgabe == 1.0);

    // der Name traegt Verlauf und Spielweise und zerlegt sich wieder
    TonAngabe t = ton(58, 800);
    t.artikulationen = kFall | kGrowl;
    t.schalterVerlauf = {{QStringLiteral("mute"), {{0, 3.0}}}, {QStringLiteral("wah"), {{0, 1.0}, {200, 1.0}, {200, 0.0}, {400, 0.0}, {400, 1.0}}}};
    const QString name = tonKlang(t);
    CHECK(name.contains(QStringLiteral(":f")));
    CHECK(name.contains(QStringLiteral(":g")));
    CHECK(name.contains(QStringLiteral(":zmute@0=3/wah@0=1,200=1,200=0,400=0,400=1")));
    TonAngabe zurueck;
    REQUIRE(zerlegeTon(name, zurueck));
    CHECK(zurueck == t);

    // die Planung: ein Takt bei 120 bpm (125 ms je Schritt), eine Note ueber den ganzen Takt, Wah ab Schritt 4 zu, ab 8 offen,
    // dazu Fall und Growl an der Note; die Spur mute erst ab Schritt 2 — davor der Wert ohne Spur
    Loop loop;
    loop.bpm = 120.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.takte = 1;
    m.instrument = QStringLiteral("trombone");
    m.noten = {Note{0, 16, 58}};
    m.noten.front().artikulationen = kFall | kGrowl | kPalmMute;
    m.zeitspuren.schalter = {SchalterSpur{QStringLiteral("mute"), {{2.0, 3.0}}},
                             SchalterSpur{QStringLiteral("wah"), {{4.0, 0.0}, {8.0, 1.0}}}};
    const TonAngabe geplant = tonImClip(loop, m, 1, 0, 0, a);
    CHECK(geplant.artikulationen == (kFall | kGrowl));  // Palm mute liest der Kern nicht
    CHECK(geplant.kernSpuren.empty());
    REQUIRE(geplant.schalterVerlauf.size() == 2);
    CHECK(geplant.schalterVerlauf[0] == SchalterVerlauf{QStringLiteral("mute"), {{0, 0.0}, {250, 0.0}, {250, 3.0}}});
    CHECK(geplant.schalterVerlauf[1] == SchalterVerlauf{QStringLiteral("wah"), {{0, 1.0}, {500, 1.0}, {500, 0.0}, {1000, 0.0}, {1000, 1.0}}});

    // ohne dauernde Anregung (Harfe, Pedale): weiter der Wert am Anschlag
    InstrumentAuskunft ohne = a;
    ohne.schalterUeberDieZeit = false;
    ohne.geblasen = false;
    const TonAngabe amAnschlag = tonImClip(loop, m, 1, 0, 0, ohne);
    CHECK(amAnschlag.schalterVerlauf.empty());
    CHECK(amAnschlag.artikulationen == 0);
}

TEST_CASE("Loop Blech 34m-8: Wah, Daempfer, Fall und Growl erreichen den Kern ueber den Ton der App")
{
    const Instrument& p = diePosaune();
    TonAngabe offen = ton(58, 800);
    const Klang k0 = rendereTon(p, offen, kRate);
    REQUIRE_FALSE(k0.daten.empty());
    // der Harmon (3) mit der Hand: zu ab 200 ms, offen ab 400 ms — anders als der Harmon ohne Hand
    TonAngabe harmon = offen;
    harmon.schalterVerlauf = {{QStringLiteral("mute"), {{0, 3.0}}}};
    TonAngabe wah = offen;
    wah.schalterVerlauf = {{QStringLiteral("mute"), {{0, 3.0}}}, {QStringLiteral("wah"), {{0, 1.0}, {200, 1.0}, {200, 0.0}, {400, 0.0}, {400, 1.0}}}};
    const Klang kh = rendereTon(p, harmon, kRate), kw = rendereTon(p, wah, kRate);
    CHECK(kh.daten != k0.daten);
    CHECK(kw.daten != kh.daten);
    // Fall und Growl an der Note
    for (const int bit : {kFall, kDoit, kGrowl})
    {
        CAPTURE(bit);
        TonAngabe t = offen;
        t.artikulationen = bit;
        CHECK(rendereTon(p, t, kRate).daten != k0.daten);
    }
}

TEST_CASE("Loop Blech 34m-8: der Editor nach der Skizze — Spuren mute und wah, Fall, Doit, Growl (LUMIVIZ_EDITOR_BLECH_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const InstrumentAuskunft a = auskunftVon(diePosaune());
    NotenRaster raster;
    Muster m;
    m.art = MusterArt::Instrument;
    m.takte = 1;
    m.instrument = QStringLiteral("trombone");
    m.noten = {Note{0, 6, 58}, Note{8, 6, 53}};
    m.zeitspuren.schalter = {SchalterSpur{QStringLiteral("mute"), {{4.0, 3.0}}},
                             SchalterSpur{QStringLiteral("wah"), {{4.0, 0.0}, {6.0, 1.0}, {10.0, 0.0}, {12.0, 1.0}}}};
    raster.setMuster(m, 4, 4);
    raster.setzeKernSchalter(a.schalter, a.geblasen);
    raster.resize(NotenRaster::kTastenBreite + 20 * NotenRaster::kSchrittBreite, 600);
    CHECK(raster.spieltGeblasen());

    // die Zeile Lanes bietet beide Schalter an; mute in Stufen bis Harmon, wah von 0 bis 1
    const NotenRaster::LeistenSpur mute{Steuerspur::Sustain, QStringLiteral("mute")}, wah{Steuerspur::Sustain, QStringLiteral("wah")};
    const std::vector<NotenRaster::LeistenSpur> angeboten = raster.angeboteneSpuren();
    CHECK(std::find(angeboten.begin(), angeboten.end(), mute) != angeboten.end());
    CHECK(std::find(angeboten.begin(), angeboten.end(), wah) != angeboten.end());
    CHECK(raster.spurBereich(mute) == std::pair<double, double>{0.0, 3.0});
    CHECK(raster.spurBereich(wah) == std::pair<double, double>{0.0, 1.0});
    CHECK(raster.spurWertText(mute, 0.0) == QStringLiteral("Open"));
    CHECK(raster.spurWertText(mute, 3.0) == QStringLiteral("Harmon"));
    CHECK(raster.spurWertText(wah, 0.25) == QStringLiteral("0.25"));

    // Fall, Doit, Growl an der markierten Note; Fall und Doit schliessen sich aus
    raster.markiereAlle();
    REQUIRE(raster.schalteArtikulation(kFall));
    REQUIRE(raster.schalteArtikulation(kGrowl));
    CHECK(raster.muster().noten[0].artikulationen == (kFall | kGrowl));
    REQUIRE(raster.schalteArtikulation(kDoit));
    CHECK(raster.muster().noten[0].artikulationen == (kDoit | kGrowl));
    CHECK(NotenRaster::artikulationsKuerzel(kDoit | kGrowl) == QString::fromUtf8("Gr ↗"));
    // an einem Instrument ohne geblasene Spielweise nicht
    NotenRaster ohne;
    ohne.setMuster(m, 4, 4);
    ohne.markiereAlle();
    CHECK_FALSE(ohne.schalteArtikulation(kFall));

    if (const char* bild = std::getenv("LUMIVIZ_EDITOR_BLECH_BILD"))
    {
        raster.zeigeSpurenMitWerten();
        CHECK(raster.grab().save(QString::fromLocal8Bit(bild)));
        MESSAGE("Bild: " << bild);
    }
}
