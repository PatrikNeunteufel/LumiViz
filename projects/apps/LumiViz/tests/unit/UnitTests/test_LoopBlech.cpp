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

#include "InstrumentModels/Kerne.hpp"
#include "InstrumentModels/blech/BlechKern.hpp"
#include "loop/Auskunft.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/Loop.hpp"
#include "loop/Pedalplan.hpp"
#include "loop/Spielweise.hpp"
#include "loop/Tastatur.hpp"

#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMouseEvent>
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

// --- 34m-9: die mitgelieferten Dateien (LR11-1 a: Posaune und Trompete; das Alphorn wartet auf die Herleitung) ---------

const std::vector<std::string>& mitgeliefert()
{
    static const std::vector<std::string> n = {"trombone", "trumpet"};
    return n;
}

const blech::Vorlage& vorlage(std::string_view name)
{
    for (const blech::Vorlage& v : blech::vorlagen())
        if (v.name == name) return v;
    FAIL("keine Vorlage " << name);
    return blech::vorlagen().front();
}

QString dateiVon(const blech::Vorlage& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// Ohne Pedale (ein Blech hat keinen Daempfer im Sinne der Tastatur; den Umfang traegt die Tafel, KL4 a).
Tastatur tastaturVon(const blech::BlechSpiel& s)
{
    Tastatur t;
    t.links = PedalArt::Keins;
    t.mitte = PedalArt::Keins;
    t.rechts = PedalArt::Keins;
    t.bassSustainBis = s.noteMin;
    richteTastatur(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt — ohne gestimmte Werte und Bezug (die setzt das Werkzeug).
Instrument zumSchreiben(const blech::Vorlage& v)
{
    Instrument i;
    i.titel = QString::fromStdString(v.titel);
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(blech::kKernName.data(), static_cast<qsizetype>(blech::kKernName.size()));
    s.kernWerte = blech::werteVon(v);  // mit den Quellen der Vorlage (QM1 a)
    std::vector<std::string> fehler;
    richteSchicht(s, &fehler);  // meldet die leeren gestimmten — die stimmt das Werkzeug
    i.schichten[0] = s;
    i.tastatur = tastaturVon(v.spiel);
    return i;
}

/// Die Stimmung und der Bezug aus `werte/blech_ic.txt` je Instrument.
struct BelegBlech
{
    std::map<std::string, std::map<std::string, std::vector<kern::NotenWert>>> kurven;
    std::map<std::string, double> bezug;
};

const BelegBlech& belegBlech()
{
    static const BelegBlech b = [] {
        BelegBlech r;
        std::ifstream f("projects/apps/LumiViz/tests/unit/UnitTests/werte/blech_ic.txt");
        std::string zeile;
        while (std::getline(f, zeile))
        {
            std::istringstream z(zeile);
            std::string art, instrument;
            if (!(z >> art >> instrument)) continue;
            if (art == "kurve")
            {
                std::string name, hex;
                int note = 0;
                double wert = 0.0;
                z >> name >> note >> hex >> wert;
                std::uint64_t bits = std::stoull(hex, nullptr, 16);
                std::memcpy(&wert, &bits, sizeof wert);
                r.kurven[instrument][name].push_back({note, wert});
            }
            else if (art == "bezugLv")
            {
                std::string hex;
                z >> hex;
                double wert = 0.0;
                std::uint64_t bits = std::stoull(hex, nullptr, 16);
                std::memcpy(&wert, &bits, sizeof wert);
                r.bezug[instrument] = wert;
            }
        }
        return r;
    }();
    return b;
}

/// Das Alphorn als Kern-Schicht aus der Vorlage (ohne Stimmung: die spielbaren Tasten haengen nur an der Liste).
Instrument alphornOhneStimmung()
{
    Instrument i;
    i.titel = QStringLiteral("Alphorn");
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(blech::kKernName.data(), static_cast<qsizetype>(blech::kKernName.size()));
    s.kernWerte = blech::werteVon(vorlage("alphorn"));
    i.schichten[0] = s;
    return i;
}

}  // namespace

TEST_CASE("Loop Blech 34m-9: Posaune und Trompete tragen ihre Vorlage und ihre Stimmung (LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN") == 1)
        for (const std::string& n : mitgeliefert())
        {
            const blech::Vorlage& v = vorlage(n);
            QFile aus(dateiVon(v));
            REQUIRE_MESSAGE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments nicht gefunden — aus dem Projekt-Root starten");
            REQUIRE(aus.write(QJsonDocument(alsJson(zumSchreiben(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst geschrieben — danach InstrumentTuneTool <datei> --all --reference, dann instrument_katalog.py");
        }
    // Zwischenstand zum Ausprobieren (S273, nicht mitgeliefert, LR11-1 a): das Alphorn als Datei ausserhalb des Repos
    if (const QString demo = qEnvironmentVariable("LUMIVIZ_BLECH_DEMO_ALPHORN"); !demo.isEmpty())
    {
        Instrument i = zumSchreiben(vorlage("alphorn"));
        i.titel = QStringLiteral("Alphorn (demo)");
        i.schichten[0].name = i.titel;
        QFile aus(demo);
        REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
        REQUIRE(aus.write(QJsonDocument(alsJson(i)).toJson(QJsonDocument::Indented)) > 0);
        MESSAGE("Demo geschrieben: " << demo.toStdString() << " — danach InstrumentTuneTool <datei> --all --reference");
    }

    const kern::Parametertafel& tafel = blech::kernTyp().tafel;
    for (const std::string& n : mitgeliefert())
    {
        const blech::Vorlage& v = vorlage(n);
        CAPTURE(v.name);
        QFile datei(dateiVon(v));
        REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly), v.name << " nicht gefunden — LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1, dann InstrumentTuneTool");
        Instrument ist;
        REQUIRE_MESSAGE(ausJson(QJsonDocument::fromJson(datei.readAll()).object(), ist),
                        v.name << " nicht lesbar (nicht gestimmt?) — InstrumentTuneTool <datei> --all --reference");
        REQUIRE(ist.schichten.size() == 1);
        const Schicht& s = ist.schichten[0];
        REQUIRE(istKernSchicht(s));
        CHECK(s.kernName == QStringLiteral("lipReed"));
        REQUIRE(ist.tastatur.has_value());
        CHECK(*ist.tastatur == tastaturVon(v.spiel));
        kern::Werte gerichtet = s.kernWerte;
        CHECK(kern::richteWerte(tafel, gerichtet).empty());  // vollstaendig gestimmt, mit Bezug

        // die Werte der Vorlage (gerichtet), ohne die gestimmten und den Bezug
        kern::Werte soll = blech::werteVon(v);
        (void)kern::richteWerte(tafel, soll);
        for (const kern::ParameterAngabe& a : tafel.werte)
        {
            if (a.gestimmt || a.name == tafel.bezugWert) continue;
            CAPTURE(a.name);
            const kern::Wert* w = s.kernWerte.finde(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *soll.finde(a.name), "veraltet — LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_katalog.py");
        }
        // die Stimmung des Werkzeugs gleich der des Stimmers in der Bezugsdatei, Punkt fuer Punkt; der Bezug ebenso
        int gestimmt = 0;
        for (const kern::ParameterAngabe& a : tafel.werte)
        {
            if (!a.gestimmt) continue;
            CAPTURE(a.name);
            REQUIRE(belegBlech().kurven.count(v.name) == 1);
            CHECK_MESSAGE(s.kernWerte.kurve(a.name).punkte == belegBlech().kurven.at(v.name).at(a.name), "veraltet — InstrumentTuneTool <datei> --all --reference");
            ++gestimmt;
        }
        CHECK(gestimmt == 21);
        REQUIRE_MESSAGE(belegBlech().bezug.count(v.name) == 1, "bezugLv fehlt — LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1");
        CHECK(s.kernWerte.zahl(tafel.bezugWert) == belegBlech().bezug.at(v.name));
    }
}

TEST_CASE("Loop Blech 34m-9: nicht spielbare Tasten in Auskunft, Creator und Editor (NT1 a)")
{
    // die Posaune: 34 und 41–74 (LR17 a) — die Luecke 35–40 stumm, ohne Naturtoene
    const std::vector<kern::SpielbareTaste> p = kernSpielbareTasten(diePosaune());
    REQUIRE(p.size() == 35);
    CHECK(p.front().note == 34);
    CHECK(p[1].note == 41);
    CHECK(p.back().note == 74);
    CHECK(std::all_of(p.begin(), p.end(), [](const kern::SpielbareTaste& t) { return t.naturton == 0; }));
    CHECK(tasteKlingt(p, 34));
    CHECK_FALSE(tasteKlingt(p, 37));
    CHECK_FALSE(tasteKlingt(p, 75));
    CHECK(tasteKlingt({}, 37));  // ohne Angabe klingt jede Taste

    // das Alphorn: 20 Naturtoene 2–21 (LR19 a), die Taste mit ihrer Nummer
    const Instrument alphorn = alphornOhneStimmung();
    const std::vector<kern::SpielbareTaste> a = kernSpielbareTasten(alphorn);
    REQUIRE(a.size() == 20);
    CHECK(a.front().note == 42);
    CHECK(a.front().naturton == 2);
    CHECK(a.back().note == 83);
    CHECK(a.back().naturton == 21);
    CHECK(kern::mittlereSpielbareTaste(blech::kernTyp(), alphorn.schichten[0].kernWerte) == 61);

    // eine ausgeschaltete Schicht zaehlt nicht; eine andere eingeschaltete hebt die Einschraenkung auf; der Versatz verschiebt
    Instrument mitVersatz = alphorn;
    mitVersatz.schichten[0].versatzHalbtoene = 12;
    CHECK(kernSpielbareTasten(mitVersatz).front().note == 30);
    Instrument mitSinus = alphorn;
    mitSinus.schichten.push_back(Schicht{});
    CHECK(kernSpielbareTasten(mitSinus).empty());

    int argc = 1;
    char name[] = "LumiViz.UnitTests";
    char* argv[] = {name, nullptr};
    std::unique_ptr<QApplication> eigene;
    if (QApplication::instance() == nullptr) eigene = std::make_unique<QApplication>(argc, argv);

    // Creator: die Klaviatur C3–C5 — am Alphorn klingen nur die Naturtoene, eine stumme Taste gibt keinen Ton
    Tastenleiste leiste;
    leiste.resize(300, 48);
    leiste.setSpielbar(a);
    CHECK(leiste.klingt(54));
    CHECK_FALSE(leiste.klingt(55));
    CHECK(leiste.hinweisVon(54).isEmpty());
    CHECK(leiste.hinweisVon(55).contains(QStringLiteral("natural tone")));
    int verlangt = -1;
    QObject::connect(&leiste, &Tastenleiste::taste, [&](int h) { verlangt = h; });
    const auto klick = [&](int hoehe) {
        QMouseEvent druck(QEvent::MouseButtonPress, QPointF(leiste.ortVon(hoehe)), QPointF(leiste.mapToGlobal(leiste.ortVon(hoehe))), Qt::LeftButton,
                          Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&leiste, &druck);
        QMouseEvent los(QEvent::MouseButtonRelease, QPointF(leiste.ortVon(hoehe)), QPointF(leiste.mapToGlobal(leiste.ortVon(hoehe))), Qt::LeftButton,
                        Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&leiste, &los);
    };
    klick(55);
    CHECK(verlangt == -1);
    klick(54);
    CHECK(verlangt == 54);

    // Editor: eine Note auf G4 (67) ist stumm, der Hinweis nennt die beiden naechsten Naturtoene
    NotenRaster raster;
    raster.setzeSpielbar(a);
    CHECK(raster.tasteKlingtHier(66));
    CHECK_FALSE(raster.tasteKlingtHier(67));
    CHECK(raster.stummHinweis(66).isEmpty());
    CHECK(raster.stummHinweis(67) == QStringLiteral("This instrument plays only its natural tones — this note stays silent. Nearest: F#4 (8) or G#4 (9)"));
    raster.setzeSpielbar(p);
    CHECK(raster.stummHinweis(37) == QStringLiteral("The core does not play this key — this note stays silent. Nearest: A#1 or F2"));

    // Bild fuer die Sichtpruefung (wie die Skizze): LUMIVIZ_EDITOR_BLECH_BILD=<datei.png> legt dazu <datei>_stumm.png ab
    if (const QString bild = qEnvironmentVariable("LUMIVIZ_EDITOR_BLECH_BILD"); !bild.isEmpty())
    {
        Muster m;
        m.art = MusterArt::Instrument;
        m.takte = 1;
        m.noten = {Note{0, 4, 66, 0.8}, Note{4, 4, 68, 0.8}, Note{8, 4, 67, 0.8}, Note{12, 4, 70, 0.8}};
        raster.setzeSpielbar(a);
        raster.resize(900, 420);
        raster.setMuster(m, 4, 4);
        raster.setRollen(0, std::max(0, raster.rollYMax() / 2));
        QPixmap px(raster.size());
        raster.render(&px);
        QString pfad = bild;
        pfad.replace(QStringLiteral(".png"), QStringLiteral("_stumm.png"));
        CHECK(px.save(pfad));
        Tastenleiste nurBild;
        nurBild.resize(420, 60);
        nurBild.setSpielbar(a);
        QPixmap pk(nurBild.size());
        nurBild.render(&pk);
        pfad.replace(QStringLiteral("_stumm.png"), QStringLiteral("_tasten.png"));
        CHECK(pk.save(pfad));
    }
}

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
