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

#include "AudioCore/Loudness.hpp"
#include "HoerlisteAblage.hpp"
#include "HoerlistePegel.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/Cores.hpp"
#include "LoopOhneEngine.hpp"
#include "UI/widgets/Bedienhilfe.hpp"  // setzeDialogBeobachterFuerTests (34m-10f-6b)
#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentMeasure/BrassMeasurement.hpp"  // tonhoeheNahe (34m-10f-5 Messfall)
#include "loop/Auskunft.hpp"
#include "loop/Bearbeiten.hpp"
#include "loop/Instrument.hpp"
#include "loop/InstrumentCreator.hpp"
#include "loop/InstrumentEditor.hpp"
#include "loop/KernAnsicht.hpp"  // 34m-10h-4
#include "loop/Loop.hpp"
#include "loop/Pedalplan.hpp"
#include "loop/Rechenkern.hpp"
#include "loop/Spielweise.hpp"
#include "loop/Tastatur.hpp"
#include "loop/Wellenform.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QContextMenuEvent>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QDoubleSpinBox>
#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QSlider>
#include <QSpinBox>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <variant>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace brass = lumi::core_models::brass;

namespace
{

constexpr int kRate = 48000;

/// Die Posaune als Kern-Schicht: die Vorlage mit den gestimmten Kurven aus `werte/blech_ic.txt` und Bezug 1.
Instrument posaune()
{
    const brass::Preset* v = nullptr;
    for (const brass::Preset& x : brass::presets())
        if (x.name == "trombone") v = &x;
    REQUIRE(v != nullptr);
    core_models::Values w = brass::valuesOf(*v);
    std::ifstream f("projects/apps/LumiViz/tests/common/TestSupport/werte/blech_ic.txt");
    REQUIRE_MESSAGE(f.good(), "werte/blech_ic.txt nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    std::map<std::string, core_models::Curve> kurven;
    std::string zeile;
    while (std::getline(f, zeile))
    {
        std::istringstream z(zeile);
        std::string art, instrument, name, hex;
        int note = 0;
        double wert = 0.0;
        if (!(z >> art >> instrument) || art != "kurve" || instrument != "trombone") continue;
        z >> name >> note >> hex >> wert;
        kurven[name].points.push_back({note, wert});
    }
    REQUIRE(kurven.size() == 22);  // seit S272 dazu zehn Stufen und die Dynamik (BD1 a, BD3 a), seit S282 der Anteil der Lippe (ST1-2 a)
    for (auto& [name, k] : kurven)
    {
        k.evidenceLevel = core_models::EvidenceLevel::Calculation;
        k.origin = "werte/blech_ic.txt";
        w.set(name, k);
    }
    w.set(std::string(brass::kReference), 1.0);
    Instrument i;
    i.titel = QStringLiteral("Trombone");
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(brass::kCoreName.data(), static_cast<qsizetype>(brass::kCoreName.size()));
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
    static const std::vector<std::string> n = {"trombone", "trumpet", "alphorn"};  // das Alphorn seit S274 (LR11-2 a, RT3 e, BS3 a)
    return n;
}

const brass::Preset& vorlage(std::string_view name)
{
    for (const brass::Preset& v : brass::presets())
        if (v.name == name) return v;
    FAIL("keine Vorlage " << name);
    return brass::presets().front();
}

QString dateiVon(const brass::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

/// Ohne Pedale (ein Blech hat keinen Daempfer im Sinne der Tastatur; den Umfang traegt die Tafel, KL4 a).
Tastatur tastaturVon(const brass::BrassPerformance& s)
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
Instrument zumSchreiben(const brass::Preset& v)
{
    Instrument i;
    i.titel = QString::fromStdString(v.title);
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(brass::kCoreName.data(), static_cast<qsizetype>(brass::kCoreName.size()));
    s.kernWerte = brass::valuesOf(v);  // mit den Quellen der Vorlage (QM1 a)
    std::vector<std::string> fehler;
    richteSchicht(s, &fehler);  // meldet die leeren gestimmten — die stimmt das Werkzeug
    i.schichten[0] = s;
    i.tastatur = tastaturVon(v.performance);
    return i;
}

/// Die Stimmung und der Bezug aus `werte/blech_ic.txt` je Instrument.
struct BelegBlech
{
    std::map<std::string, std::map<std::string, std::vector<core_models::NoteValue>>> kurven;
    std::map<std::string, double> bezug;
};

const BelegBlech& belegBlech()
{
    static const BelegBlech b = [] {
        BelegBlech r;
        std::ifstream f("projects/apps/LumiViz/tests/common/TestSupport/werte/blech_ic.txt");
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
    s.kernName = QString::fromUtf8(brass::kCoreName.data(), static_cast<qsizetype>(brass::kCoreName.size()));
    s.kernWerte = brass::valuesOf(vorlage("alphorn"));
    i.schichten[0] = s;
    return i;
}

}  // namespace

TEST_CASE("Loop Blech 34m-9: Posaune, Trompete und Alphorn tragen ihre Vorlage und ihre Stimmung (LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN)")
{
    // LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1 schreibt alle, =<name>[,<name>…] nur diese (S274: das Alphorn allein)
    const QString schreiben = qEnvironmentVariable("LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN");
    if (!schreiben.isEmpty())
        for (const std::string& n : mitgeliefert())
        {
            if (schreiben != QStringLiteral("1") && !schreiben.split(QLatin1Char(',')).contains(QString::fromStdString(n))) continue;
            const brass::Preset& v = vorlage(n);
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

    const core_models::ParameterTable& tafel = brass::coreType().table;
    for (const std::string& n : mitgeliefert())
    {
        const brass::Preset& v = vorlage(n);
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
        CHECK(*ist.tastatur == tastaturVon(v.performance));
        core_models::Values gerichtet = s.kernWerte;
        CHECK(core_models::sanitizeValues(tafel, gerichtet).empty());  // vollstaendig gestimmt, mit Bezug

        // die Werte der Vorlage (gerichtet), ohne die gestimmten und den Bezug
        core_models::Values soll = brass::valuesOf(v);
        (void)core_models::sanitizeValues(tafel, soll);
        for (const core_models::ParameterSpec& a : tafel.values)
        {
            if (a.tuned || a.name == tafel.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.kernWerte.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *soll.find(a.name), "veraltet — LUMIVIZ_BLECH_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_katalog.py");
        }
        // die Stimmung des Werkzeugs gleich der des Stimmers in der Bezugsdatei, Punkt fuer Punkt; der Bezug ebenso
        int gestimmt = 0;
        for (const core_models::ParameterSpec& a : tafel.values)
        {
            if (!a.tuned) continue;
            CAPTURE(a.name);
            REQUIRE(belegBlech().kurven.count(v.name) == 1);
            CHECK_MESSAGE(s.kernWerte.curve(a.name).points == belegBlech().kurven.at(v.name).at(a.name), "veraltet — InstrumentTuneTool <datei> --all --reference");
            ++gestimmt;
        }
        CHECK(gestimmt == 22);  // seit S282 mit dem Anteil der Lippe (ST1-2 a)
        REQUIRE_MESSAGE(belegBlech().bezug.count(v.name) == 1, "bezugLv fehlt — LUMIVIZ_BLECH_BEZUG_SCHREIBEN=1");
        CHECK(s.kernWerte.number(tafel.referenceValue) == belegBlech().bezug.at(v.name));
    }
}

TEST_CASE("Loop Blech 34m-9: nicht spielbare Tasten in Auskunft, Creator und Editor (NT1 a)")
{
    // die Posaune: 34 und 41–74 (LR17 a) — die Luecke 35–40 stumm, ohne Naturtoene
    const std::vector<core_models::PlayableKey> p = kernSpielbareTasten(diePosaune());
    REQUIRE(p.size() == 35);
    CHECK(p.front().note == 34);
    CHECK(p[1].note == 41);
    CHECK(p.back().note == 74);
    CHECK(std::all_of(p.begin(), p.end(), [](const core_models::PlayableKey& t) { return t.naturalTone == 0; }));
    CHECK(tasteKlingt(p, 34));
    CHECK_FALSE(tasteKlingt(p, 37));
    CHECK_FALSE(tasteKlingt(p, 75));
    CHECK(tasteKlingt({}, 37));  // ohne Angabe klingt jede Taste

    // das Alphorn: 17 Naturtoene 2–18 (BF2 a), die Taste mit ihrer Nummer
    const Instrument alphorn = alphornOhneStimmung();
    const std::vector<core_models::PlayableKey> a = kernSpielbareTasten(alphorn);
    REQUIRE(a.size() == 17);
    CHECK(a.front().note == 42);
    CHECK(a.front().naturalTone == 2);
    CHECK(a.back().note == 80);
    CHECK(a.back().naturalTone == 18);
    CHECK(core_models::middlePlayableKey(brass::coreType(), alphorn.schichten[0].kernWerte) == 61);

    // eine ausgeschaltete Schicht zaehlt nicht; eine andere eingeschaltete hebt die Einschraenkung auf; der Versatz verschiebt
    Instrument mitVersatz = alphorn;
    mitVersatz.schichten[0].versatzHalbtoene = 12;
    CHECK(kernSpielbareTasten(mitVersatz).front().note == 30);
    Instrument mitSinus = alphorn;
    mitSinus.schichten.push_back(Schicht{});
    CHECK(kernSpielbareTasten(mitSinus).empty());

    int argc = 1;
    char name[] = "LumiViz.IntegrationTests";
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

    // SR2 a (S273): durch die Datei (Schreiben, Lesen, Richten) bleiben Harmon (3) und ein halb offenes Wah (0,5) — bis S273
    // rundete das Richten jeden Schalter auf −1 … 1
    {
        Loop mitDatei = loop;
        Muster d = m;
        d.name = QStringLiteral("Notes");
        d.zeitspuren.schalter = {SchalterSpur{QStringLiteral("mute"), {{2.0, 3.0}}}, SchalterSpur{QStringLiteral("wah"), {{4.0, 0.5}}}};
        mitDatei.muster = {d};
        mitDatei.kanaele = {{d.name, true, {{d.name, 0, 1}}}};
        Loop gelesen;
        REQUIRE(ausJson(alsJson(mitDatei), gelesen));
        gelesen.richte();
        const Muster& g = gelesen.muster.front();
        const TonAngabe ausDatei = tonImClip(gelesen, g, 1, 0, 0, a);
        REQUIRE(ausDatei.schalterVerlauf.size() == 2);
        CHECK(ausDatei.schalterVerlauf[0] == SchalterVerlauf{QStringLiteral("mute"), {{0, 0.0}, {250, 0.0}, {250, 3.0}}});
        CHECK(ausDatei.schalterVerlauf[1] == SchalterVerlauf{QStringLiteral("wah"), {{0, 1.0}, {500, 1.0}, {500, 0.5}}});
    }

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

TEST_CASE("Loop Blech 34m-10e: die Linien Atem und Lippe — Auskunft, Datei, Planung ueber den Ton, Name, Kern (AT3-1 a)")
{
    const InstrumentAuskunft a = auskunftVon(diePosaune());
    REQUIRE(a.linien.size() == 2);
    CHECK(a.linien[0] == KernLinieAngabe{QStringLiteral("breath"), 0.0, 2.0, 1.0, QString()});  // SB1 a: bis 2
    CHECK(a.linien[1] == KernLinieAngabe{QStringLiteral("lip"), -brass::kLipCentMax, brass::kLipCentMax, 0.0, QStringLiteral("cent")});
    // die Linien sind keine Schalter
    for (const KernSchalter& s : a.schalter) CHECK((s.name != QLatin1String("breath") && s.name != QLatin1String("lip")));

    // ein Takt bei 120 bpm (125 ms je Schritt), eine Note ueber den Takt; Atem ab Schritt 4 von 1 auf 0,6 bis Schritt 12,
    // Lippe −30 Cent ab dem Anfang
    Loop loop;
    loop.bpm = 120.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Notes");
    m.takte = 1;
    m.instrument = QStringLiteral("trombone");
    m.noten = {Note{0, 16, 58}};
    m.zeitspuren.linien = {LinienSpur{QStringLiteral("breath"), {{4.0, 1.0}, {12.0, 0.6}}},
                           LinienSpur{QStringLiteral("lip"), {{0.0, -30.0}}}};
    loop.muster = {m};
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};

    // die Datei: `lines` steht immer da (auch leer), Fassung 21, und kommt unverändert zurueck
    {
        const QJsonObject json = alsJson(loop);
        CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFassung);
        Loop gelesen;
        REQUIRE(ausJson(json, gelesen));
        gelesen.richte();
        CHECK(gelesen.muster.front().zeitspuren.linien == m.zeitspuren.linien);
        Loop ohne = loop;
        ohne.muster.front().zeitspuren.linien.clear();
        const QJsonObject leer = alsJson(ohne);
        const QJsonObject spuren =
            leer.value(QStringLiteral("patterns")).toArray().first().toObject().value(QStringLiteral("lanes")).toObject();
        CHECK(spuren.contains(QStringLiteral("lines")));
        // Wiederholen beim Verlaengern nimmt die Linien mit
        Loop laenger = loop;
        REQUIRE(setzeMusterTakte(laenger, QStringLiteral("Notes"), 2, true));
        REQUIRE(laenger.muster.front().zeitspuren.linien.size() == 2);
        CHECK(laenger.muster.front().zeitspuren.linien[0].punkte.size() == 4);
    }

    // die Planung: ueber die ganze Dauer (dauernde Anregung), auf der Bahn der Schalter — die Vorgabe 1 bis Schritt 4
    const TonAngabe geplant = tonImClip(loop, m, 1, 0, 0, a);
    CHECK(geplant.kernSpuren.empty());
    REQUIRE(geplant.schalterVerlauf.size() == 2);
    CHECK(geplant.schalterVerlauf[0].name == QLatin1String("breath"));
    CHECK(geplant.schalterVerlauf[0].punkte.front() == SchalterPunkt{0, 1.0});
    CHECK(std::find(geplant.schalterVerlauf[0].punkte.begin(), geplant.schalterVerlauf[0].punkte.end(), SchalterPunkt{1500, 0.6}) !=
          geplant.schalterVerlauf[0].punkte.end());
    CHECK(geplant.schalterVerlauf[1].name == QLatin1String("lip"));
    CHECK(geplant.schalterVerlauf[1].punkte.front() == SchalterPunkt{0, -30.0});
    // der Name traegt beide und zerlegt sich wieder
    const QString name = tonKlang(geplant);
    CHECK(name.contains(QStringLiteral(":zbreath@0=1")));
    CHECK(name.contains(QStringLiteral("/lip@0=-30")));
    TonAngabe zurueck;
    REQUIRE(zerlegeTon(name, zurueck));
    CHECK(zurueck.schalterVerlauf == geplant.schalterVerlauf);
    // geklemmt nach dem Kern: Lippe −5000 Cent wird −1200
    Muster weit = m;
    weit.zeitspuren.linien = {LinienSpur{QStringLiteral("lip"), {{0.0, -5000.0}}}};
    CHECK(tonImClip(loop, weit, 1, 0, 0, a).schalterVerlauf.front().punkte.front().wert == -brass::kLipCentMax);
    // ohne dauernde Anregung: der Wert am Anschlag
    InstrumentAuskunft amAnschlag = a;
    amAnschlag.schalterUeberDieZeit = false;
    const TonAngabe fest = tonImClip(loop, m, 1, 0, 0, amAnschlag);
    CHECK(fest.schalterVerlauf.empty());
    CHECK(fest.kernSpuren == std::vector<KernSpurWert>{{QStringLiteral("breath"), 1.0}, {QStringLiteral("lip"), -30.0}});

    // der Ton der App: Atem und Lippe erreichen den Kern
    const Instrument& p = diePosaune();
    TonAngabe offen = ton(58, 800);
    const Klang k0 = rendereTon(p, offen, kRate);
    TonAngabe atem = offen;
    atem.schalterVerlauf = {{QStringLiteral("breath"), {{0, 1.0}, {300, 1.0}, {600, 0.6}}}};
    TonAngabe lippe = offen;
    lippe.schalterVerlauf = {{QStringLiteral("lip"), {{0, -30.0}}}};
    CHECK(rendereTon(p, atem, kRate).daten != k0.daten);
    CHECK(rendereTon(p, lippe, kRate).daten != k0.daten);
    // eine Linie, die ueberall die Vorgabe traegt, aendert nichts
    TonAngabe vorgabe = offen;
    vorgabe.schalterVerlauf = {{QStringLiteral("breath"), {{0, 1.0}}}, {QStringLiteral("lip"), {{0, 0.0}}}};
    CHECK(rendereTon(p, vorgabe, kRate).daten == k0.daten);
}

TEST_CASE("Loop Blech 34m-10d-1: Saat je Vorkommen — Auskunft, Planung, Name, Fassung eines Clips, Ton (SA1 a)")
{
    // seit 34m-10d-2 tragen die Vorgaben Schwankung und Rauschen; die Posaune ohne Zufall setzt sie auf 0
    REQUIRE_FALSE(diePosaune().schichten.empty());
    CHECK(auskunftVon(diePosaune()).zufallJeVorkommen);
    Instrument p = diePosaune();
    for (const char* n : {"lipSpreadPp", "lipSpreadMf", "lipSpreadFf", "pressureSpreadPp", "pressureSpreadMf", "pressureSpreadFf", "jetNoisePp",
                          "jetNoiseMf", "jetNoiseFf"})
        p.schichten.front().kernWerte.set(n, 0.0);
    CHECK_FALSE(auskunftVon(p).zufallJeVorkommen);
    Instrument z = p;
    REQUIRE_FALSE(z.schichten.empty());
    z.schichten.front().kernWerte.set("lipSpreadMf", 0.003);
    for (const char* n : {"jetNoisePp", "jetNoiseMf", "jetNoiseFf"}) z.schichten.front().kernWerte.set(n, 0.02);  // in jeder Staerke
    const InstrumentAuskunft a = auskunftVon(z);
    REQUIRE(a.zufallJeVorkommen);

    // zwei Kanaele mit demselben Muster, je zwei Durchlaeufe zu zwei Noten
    Loop loop;
    loop.bpm = 120.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Notes");
    m.takte = 1;
    m.instrument = QStringLiteral("trombone");
    m.noten = {Note{0, 4, 58}, Note{8, 4, 58}};
    loop.muster = {m};
    loop.kanaele = {{QStringLiteral("A"), true, {{m.name, 0, 2}}}, {QStringLiteral("B"), true, {{m.name, 0, 2}}}};
    loop.richte();
    REQUIRE(loop.kanaele[0].kennung != loop.kanaele[1].kennung);
    const Muster& mu = loop.muster.front();
    CHECK(spieltJeVorkommen(mu, a));
    std::vector<std::uint32_t> saaten;
    for (std::size_t k = 0; k < 2; ++k)
    {
        const std::uint32_t grund = saatGrundVon(loop.kanaele[k], loop.kanaele[k].clips.front());
        for (int r = 0; r < 2; ++r)
            for (std::size_t i = 0; i < 2; ++i)
            {
                const TonAngabe t = tonImClip(loop, mu, 2, r, i, a, {}, 0, grund);
                CHECK(t.saat != 0u);
                CHECK(tonImClip(loop, mu, 2, r, i, a, {}, 0, grund) == t);  // bei jedem Planen dieselbe
                const QString name = tonKlang(t);
                CHECK(name.contains(QStringLiteral(":r%1").arg(t.saat)));
                TonAngabe zurueck;
                REQUIRE(zerlegeTon(name, zurueck));
                CHECK(zurueck == t);
                saaten.push_back(t.saat);
            }
    }
    std::vector<std::uint32_t> verschieden = saaten;
    std::sort(verschieden.begin(), verschieden.end());
    verschieden.erase(std::unique(verschieden.begin(), verschieden.end()), verschieden.end());
    CHECK(verschieden.size() == saaten.size());  // je Kanal, Durchlauf und Note eine andere
    // ohne Zufall keine Saat, derselbe Name wie bisher
    const TonAngabe ohne = tonImClip(loop, mu, 2, 0, 0, auskunftVon(p), {}, 0, saatGrundVon(loop.kanaele[0], loop.kanaele[0].clips.front()));
    CHECK(ohne.saat == 0u);
    CHECK_FALSE(tonKlang(ohne).contains(QStringLiteral(":r")));

    // die Fassung eines Clips (Freeze, Sanduhr, Bounce) nennt dieselben Klaenge wie der ganze Loop — sie setzt Kennung und
    // Anfang neu, der Grund der Saat kommt mit (`LoopClip::saatImLoop`)
    const InstrumentVon von = [&](const QString&) { return a; };
    const QStringList alle = loop.klangNamen(von);
    QStringList jeKanal[2];
    for (int k = 0; k < 2; ++k)
    {
        const std::optional<Loop> fassung = clipFassung(loop, ClipOrt{k, 0}, von);
        REQUIRE(fassung.has_value());
        for (const QString& name : fassung->klangNamen(von))
            if (name.contains(QStringLiteral(":r")))
            {
                CHECK_MESSAGE(alle.contains(name), name.toStdString());
                jeKanal[k] << name;
            }
        CHECK(jeKanal[k].size() == 4);
    }
    for (const QString& name : jeKanal[0]) CHECK_FALSE(jeKanal[1].contains(name));

    // der Ton: ohne Saat wie ohne Zufall, mit Saat wiederholbar und je Saat anders
    const TonAngabe t0 = ton(58, 600);
    const Klang k0 = rendereTon(p, t0, kRate);
    REQUIRE_FALSE(k0.daten.empty());
    CHECK(rendereTon(z, t0, kRate).daten == k0.daten);
    TonAngabe t5 = t0, t6 = t0;
    t5.saat = 5;
    t6.saat = 6;
    const Klang k5 = rendereTon(z, t5, kRate);
    CHECK(k5.daten != k0.daten);
    CHECK(rendereTon(z, t5, kRate).daten == k5.daten);
    CHECK(rendereTon(z, t6, kRate).daten != k5.daten);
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

TEST_CASE("Loop Blech 34m-10e: Atem und Lippe im Instrument-Editor nach der Skizze — ueber den Editor (LUMIVIZ_EDITOR_ATEM_BILD)")
{
    // wie im Programm: das Raster meldet, der Editor baut die neue Fassung des Loops, sie kommt mit setLoop zurueck; die
    // Posaune ist die mitgelieferte (`trombone.lvinst`)
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    Loop loop;
    loop.bpm = 120.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Notes");
    m.takte = 1;
    m.instrument = QStringLiteral("trombone");
    m.noten = {Note{0, 6, 58}, Note{8, 6, 53}};
    loop.muster = {m};
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, m.name));
    NotenRaster* raster = editor.raster();
    raster->resize(NotenRaster::kTastenBreite + 20 * NotenRaster::kSchrittBreite, 700);
    const auto notes = [&]() -> const Muster& { return *loop.findeMuster(m.name); };
    const auto klick = [](QWidget& ziel, QPoint ort) {
        QMouseEvent druck(QEvent::MouseButtonPress, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&ziel, &druck);
        QMouseEvent los(QEvent::MouseButtonRelease, QPointF(ort), QPointF(ziel.mapToGlobal(ort)), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QCoreApplication::sendEvent(&ziel, &los);
    };

    // die Zeile Lanes: breath und lip nach den Steuer-Spuren, vor den Schaltern des Kerns
    const NotenRaster::LeistenSpur atem{Steuerspur::Sustain, {}, false, QStringLiteral("breath")};
    const NotenRaster::LeistenSpur lippe{Steuerspur::Sustain, {}, false, QStringLiteral("lip")};
    const NotenRaster::LeistenSpur mute{Steuerspur::Sustain, QStringLiteral("mute")};
    const std::vector<NotenRaster::LeistenSpur> angeboten = raster->angeboteneSpuren();
    const auto platz = [&](const NotenRaster::LeistenSpur& s) { return std::find(angeboten.begin(), angeboten.end(), s) - angeboten.begin(); };
    REQUIRE(platz(atem) < static_cast<std::ptrdiff_t>(angeboten.size()));
    REQUIRE(platz(lippe) == platz(atem) + 1);
    CHECK(platz(lippe) < platz(mute));
    const std::vector<QCheckBox*>& haken = editor.spurHaken();
    REQUIRE(haken.size() == angeboten.size());
    CHECK(haken[static_cast<std::size_t>(platz(atem))]->text() == QStringLiteral("breath"));
    CHECK(haken[static_cast<std::size_t>(platz(lippe))]->text() == QStringLiteral("lip"));
    CHECK(haken[static_cast<std::size_t>(platz(atem))]->toolTip().isEmpty());  // die Posaune traegt sie
    // Bereich, Vorgabe, Wert als Text
    CHECK(raster->spurBereich(atem) == std::pair<double, double>{0.0, 2.0});  // SB1 a: bis 2
    CHECK(raster->spurBereich(lippe) == std::pair<double, double>{-brass::kLipCentMax, brass::kLipCentMax});
    CHECK(raster->vorgabeDerSpur(atem) == 1.0);
    CHECK(raster->vorgabeDerSpur(lippe) == 0.0);
    CHECK(raster->spurWertText(lippe, -35.0) == QStringLiteral("-35 cents"));
    CHECK(raster->spurWertText(atem, 0.6) == QStringLiteral("0.60"));

    // breath und lip einblenden; ein Klick in die leere Spur breath legt sie im Muster an
    haken[static_cast<std::size_t>(platz(atem))]->setChecked(true);
    haken[static_cast<std::size_t>(platz(lippe))]->setChecked(true);
    REQUIRE(raster->sichtbareSpuren().size() == 2);
    CHECK(gemeldet.isEmpty());
    CHECK(raster->spurGeste(QPoint(raster->xVonStelle(4.0) + 3, raster->yVonWert(0, 0.6))).contains(QStringLiteral("velocity × Expression × breath")));
    klick(*raster, QPoint(raster->xVonStelle(4.0) + 3, raster->yVonWert(0, 0.6)));
    REQUIRE(gemeldet.size() == 1);
    CHECK(gemeldet.back() == QStringLiteral("Add lane point"));
    REQUIRE(notes().zeitspuren.linien.size() == 1);
    CHECK(notes().zeitspuren.linien[0].name == QStringLiteral("breath"));
    REQUIRE(notes().zeitspuren.linien[0].punkte.size() == 1);
    CHECK(notes().zeitspuren.linien[0].punkte[0].stelle == 4.0);
    CHECK(notes().zeitspuren.linien[0].punkte[0].wert == doctest::Approx(0.6).epsilon(0.05));
    // lip: in ganzen Cent, um die Mittellinie
    klick(*raster, QPoint(raster->xVonStelle(8.0), raster->yVonWert(1, -300.0)));
    REQUIRE(notes().zeitspuren.linien.size() == 2);
    const LinienSpur& l = notes().zeitspuren.linien[1];
    CHECK(l.name == QStringLiteral("lip"));
    REQUIRE(l.punkte.size() == 1);
    CHECK(l.punkte[0].wert == std::round(l.punkte[0].wert));
    CHECK(l.punkte[0].wert < -200.0);
    CHECK(l.punkte[0].wert > -400.0);
    // der Loop klingt mit beiden: die Planung gibt sie in den Ton
    const TonAngabe geplant = tonImClip(loop, notes(), 1, 0, 0, auskunftVon(diePosaune()));
    REQUIRE(geplant.schalterVerlauf.size() == 2);
    CHECK(geplant.schalterVerlauf[0].name == QStringLiteral("breath"));

    // 34m-8 nachgezogen (S280): auch ein Schalter des Kerns, den das Muster noch nicht traegt, entsteht beim ersten Punkt
    haken[static_cast<std::size_t>(platz(mute))]->setChecked(true);
    const int nr = static_cast<int>(raster->sichtbareSpuren().size()) - 1;
    REQUIRE(raster->sichtbareSpuren()[static_cast<std::size_t>(nr)] == mute);
    klick(*raster, QPoint(raster->xVonStelle(2.0) + 3, raster->yVonWert(nr, 3.0)));
    REQUIRE(notes().zeitspuren.schalter.size() == 1);
    CHECK(notes().zeitspuren.schalter[0].art == QStringLiteral("mute"));
    CHECK(notes().zeitspuren.schalter[0].punkte == std::vector<SpurPunkt>{{2.0, 3.0}});

    // nach dem Schliessen und Oeffnen: die Linien mit Werten sind eingeblendet (SK1 a)
    InstrumentEditor wieder;
    REQUIRE(wieder.zeige(loop, m.name));
    const std::vector<NotenRaster::LeistenSpur> sichtbar = wieder.raster()->sichtbareSpuren();
    CHECK(std::find(sichtbar.begin(), sichtbar.end(), atem) != sichtbar.end());
    CHECK(std::find(sichtbar.begin(), sichtbar.end(), lippe) != sichtbar.end());

    if (const char* bild = std::getenv("LUMIVIZ_EDITOR_ATEM_BILD"))
    {
        Loop mitBogen = loop;
        Muster& n = mitBogen.muster.front();
        n.zeitspuren.von(Steuerspur::Expression) = {{0.0, 0.5}, {8.0, 0.5}, {12.0, 0.9}};
        n.zeitspuren.linien = {LinienSpur{QStringLiteral("breath"), {{6.0, 1.0}, {9.0, 0.6}, {12.0, 0.6}, {14.0, 1.0}}},
                               LinienSpur{QStringLiteral("lip"), {{11.0, 0.0}, {13.0, -60.0}}}};
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.zeige(mitBogen, m.name));
        gezeigt.resize(900, 700);
        CHECK(gezeigt.grab().save(QString::fromLocal8Bit(bild)));
        MESSAGE("Bild: " << bild);
    }
}

TEST_CASE("Loop Blech 34m-10f-6a: die Zeile Breath im Instrument-Editor nach der Skizze AZ1-S a — ueber den Editor "
          "(LUMIVIZ_EDITOR_BREATH_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // die mitgelieferte Alphorn-Demo ohne Atmung: dieselben Noten wie alphorn_breath_demo (S283)
    Loop loop;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    REQUIRE(loop.findeMuster(name) != nullptr);
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, name));
    const auto alphorn = [&]() -> const Muster& { return *loop.findeMuster(name); };

    // die Zeile steht da, Lungs aus, Spread aus, Vorrat 4 l
    REQUIRE(editor.atemZeile() != nullptr);
    CHECK_FALSE(editor.atemZeile()->isHidden());
    CHECK_FALSE(editor.lungeHaken()->isChecked());
    CHECK_FALSE(editor.streuHaken()->isHidden());
    CHECK_FALSE(editor.streuHaken()->isChecked());
    CHECK(editor.vorratFeld()->value() == doctest::Approx(4.0));
    CHECK(editor.atemSumme()->text() == QStringLiteral("off – sounds as before"));
    CHECK(editor.atemKnopf()->isEnabled());

    // Lungs an: ein Schritt; ohne Atemzeichen wird der Vorrat leer (die Demo braucht ein Zeichen je Alphorn; bis S295 zwei, mit der Expression nach XB1 a zehren leise Noten weniger)
    editor.lungeHaken()->click();
    REQUIRE(gemeldet == QStringList{QStringLiteral("Lungs on")});
    CHECK(alphorn().lunge.an);
    CHECK(editor.atemSumme()->text().startsWith(QStringLiteral("Lungs 4.0 l · ")));  // die Summe rechnet noch
    editor.warteAufAtem();
    const QString ohne = editor.atemSumme()->text();
    MESSAGE("ohne Atemzeichen: " << ohne.toStdString());
    CHECK(ohne.startsWith(QStringLiteral("Lungs 4.0 l · used ")));
    CHECK_FALSE(ohne.endsWith(QStringLiteral("· 0 empty")));
    CHECK(editor.atemSumme()->styleSheet().contains(QStringLiteral("color")));

    // Breathe from notes…: im Hintergrund, dann ein Schritt; dieselben Zeichen wie in der mitgelieferten Fassung
    REQUIRE(editor.atmeAusNoten());
    CHECK_FALSE(editor.atemKnopf()->isEnabled());
    CHECK_FALSE(editor.atmeAusNoten());  // laeuft schon
    editor.warteAufAtem();
    CHECK_FALSE(editor.atmetNoch());
    CHECK(editor.atemKnopf()->isEnabled());
    REQUIRE(gemeldet.size() == 2);
    CHECK(gemeldet.back() == QStringLiteral("Breathe from notes"));
    Loop geliefert;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), geliefert));
    CHECK(alphorn().zeitspuren.atem == geliefert.findeMuster(name)->zeitspuren.atem);
    const QString mit = editor.atemSumme()->text();
    MESSAGE("mit Atemzeichen: " << mit.toStdString() << " — " << editor.findChild<QLabel*>(QStringLiteral("editorBreathMessage"))->text().toStdString());
    CHECK(mit.endsWith(QStringLiteral("· 0 empty")));
    CHECK(editor.atemSumme()->styleSheet().isEmpty());
    CHECK(editor.findChild<QLabel*>(QStringLiteral("editorBreathMessage"))->text().startsWith(QStringLiteral("1 breath marks set")));
    // noch einmal: die Zeichen stehen schon, nichts aendert sich, kein Schritt
    REQUIRE(editor.atmeAusNoten());
    editor.warteAufAtem();
    CHECK(gemeldet.size() == 2);

    // Vorrat und Spread
    editor.vorratFeld()->setValue(3.0);
    REQUIRE(gemeldet.size() == 3);
    CHECK(gemeldet.back() == QStringLiteral("Lung capacity 3.0 l"));
    CHECK(alphorn().lunge.vorratL == doctest::Approx(3.0));
    editor.warteAufAtem();
    CHECK(editor.atemSumme()->text().startsWith(QStringLiteral("Lungs 3.0 l")));
    editor.streuHaken()->click();
    REQUIRE(gemeldet.size() == 4);
    CHECK(gemeldet.back() == QStringLiteral("Spread on"));
    CHECK(alphorn().streuung);
    editor.lungeHaken()->click();
    CHECK(gemeldet.back() == QStringLiteral("Lungs off"));
    CHECK(editor.atemSumme()->text() == QStringLiteral("off – sounds as before"));

    // die Summe rechnet ein eigener Faden: am laengsten Stueck mit Lunge (Kuehreihen, 734 Noten) haelt eine Aenderung
    // den Editor nicht auf (S283: synchron 124 ms je Aenderung)
    Loop kueh;
    // seit 6E-1 a (S284) atmet das Stueck selbst
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/full/kuehreihen_appenzeller_demo.lvloop"), kueh));
    InstrumentEditor langer;
    REQUIRE(langer.zeige(kueh, QStringLiteral("Alphorn")));
    const auto t0 = std::chrono::steady_clock::now();
    langer.warteAufAtem();
    const double summeMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(langer.atemSumme()->text().endsWith(QStringLiteral("· 0 empty")));
    double setLoopMs = 1e9;
    for (int i = 0; i < 3; ++i)
    {
        Loop l = kueh;
        l.muster.front().laut = 0.5 + 0.1 * i;  // eine Aenderung, die die Summe neu rechnen laesst
        const auto t1 = std::chrono::steady_clock::now();
        langer.setLoop(l);
        setLoopMs = std::min(setLoopMs, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count());
    }
    langer.warteAufAtem();
    MESSAGE("Kuehreihen: Summe auf dem Faden " << summeMs << " ms, setLoop " << setLoopMs << " ms — "
                                               << langer.atemSumme()->text().toStdString());
    CHECK(setLoopMs < 60.0);
    CHECK(langer.atemSumme()->text().endsWith(QStringLiteral("· 0 empty")));

    // ein Instrument, das nicht atmet: keine Zeile
    Loop klavier;
    Muster k;
    k.art = MusterArt::Instrument;
    k.name = QStringLiteral("Piano");
    k.takte = 1;
    k.instrument = QStringLiteral("grand_piano");
    k.noten = {Note{0, 4, 60}};
    klavier.muster = {k};
    klavier.kanaele = {{k.name, true, {{k.name, 0, 1}}}};
    klavier.richte();
    InstrumentEditor ohneAtem;
    REQUIRE(ohneAtem.zeige(klavier, k.name));
    CHECK(ohneAtem.atemZeile()->isHidden());
    CHECK_FALSE(ohneAtem.atmeAusNoten());

    if (const char* bild = std::getenv("LUMIVIZ_EDITOR_BREATH_BILD"))
    {
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.zeige(geliefert, name));
        gezeigt.warteAufAtem();
        gezeigt.resize(1100, 700);
        CHECK(gezeigt.grab().save(QString::fromLocal8Bit(bild)));
        MESSAGE("Bild: " << bild);
    }
}

namespace
{

/// 34m-10: ein mitgeliefertes Blech-Instrument, wie das Programm es liest.
Instrument blechAusDatei(const std::string& name)
{
    QFile datei(dateiVon(vorlage(name)));
    Instrument i;
    REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly), name << " nicht gefunden — die Test-Exe aus dem Projekt-Root starten");
    REQUIRE(ausJson(QJsonDocument::fromJson(datei.readAll()).object(), i));
    i.name = QString::fromStdString(name);
    return i;
}

/// Ein Muster aus Noten, ueber Planung (mit der Auskunft der Instrumente) und Rechenkern gerechnet — wie im Programm.
std::vector<float> blechWieImProgramm(const Muster& m, double bpm)
{
    Loop loop;
    loop.bpm = bpm;
    loop.muster.push_back(m);
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();
    const Ablauf ablauf = plane(loop, kRate, instrumentAuskunft());
    const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
    std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
    rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
    return aus;
}

}  // namespace

TEST_CASE("Loop Blech 34m-10 Hoerproben (LUMIVIZ_34M_WAV) — Liste fuer HoerTest_Helper: Posaune, Trompete und Alphorn, Lage, Staerke, Spielweisen")
{
    // Werkzeug (Teilplan 34m-10, AL1 a, Muster `Loop Zunge 34j-9 Hoerproben`): schreibt die Liste im Format von
    // HoerTest_Helper (Schema 1) in den Ordner der Variable — der Hoerort `…\cmake\hoerproben\LumiViz\blech_34m` (AU3), Liste
    // und Abdruecke danach auch unter `hoertest/listen/blech_34m` (AU3-1 a). Sie loest IC `07_lippe_rohr` ab (LG1 a). Gerechnet
    // wie im Programm (rendereTon aus der Datei, Legato ueber Planung und Rechenkern), jeder Klang auf einen gemeinsamen Pegel.
    // Je Instrument tief / mitte / hoch auf spielbaren Tasten (NT1 a) bei −18 / −9 / 0 (2 s), Crescendo ueber die Expression
    // (der Blasdruck, 0 → 1 in 2,5 s), Vibrato (20 Cent), Fall, Doit, Growl, Legato; an der Posaune die Daempfer und das Wah.
    // Das Alphorn seit S274 (LR11-2 a), dazu sein 2. Naturton leise und laut. Pruefen: `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
    const QString ordner = qEnvironmentVariable("LUMIVIZ_34M_WAV");
    if (ordner.isEmpty())
    {
        MESSAGE("LUMIVIZ_34M_WAV nicht gesetzt — keine Hoerproben");
        return;
    }
    const QDir dir(ordner);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kHaltenMs = 2000;
    struct Staerke
    {
        const char* name;
        int stufe;
    };
    const Staerke staerken[] = {{"a-18", -18}, {"a-9", -9}, {"a0", 0}};
    QJsonArray klaenge, messwerte, punkte;
    QStringList ids;
    std::vector<hoerliste::Klang> gerechnet;
    const auto eintragen = [&](const QString& id, std::vector<float> daten, const QJsonObject& achsen, const QString& fassung) {
        REQUIRE_FALSE(ids.contains(id));
        ids << id;
        const lumi::audio::Loudness vorher = lumi::audio::measureLoudness(daten, kRate);
        const QString datei = QStringLiteral("klaenge/") + id + QStringLiteral(".wav");
        gerechnet.push_back(hoerliste::Klang{id, datei, std::move(daten)});
        klaenge.append(QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("datei"), datei}, {QStringLiteral("fassung"), fassung},
                                   {QStringLiteral("achsen"), achsen}});
        messwerte.append(QJsonObject{{QStringLiteral("achsen"), achsen},
                                     {QStringLiteral("fassung"), fassung},
                                     {QStringLiteral("werte"), QJsonArray{QJsonObject{{QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                                                                      {QStringLiteral("wert"), vorher.silence ? -300.0 : std::round(vorher.lufs * 100.0) / 100.0},
                                                                                      {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
    };
    const auto achsenVon = [](const Instrument& inst, int hoehe, const QString& staerke, const QString& spielweise) {
        QJsonObject a{{QStringLiteral("instrument"), inst.titel}, {QStringLiteral("taste"), hoehe}, {QStringLiteral("ton"), tonName(hoehe)},
                      {QStringLiteral("staerke"), staerke}};
        if (!spielweise.isEmpty()) a[QStringLiteral("spielweise")] = spielweise;
        return a;
    };
    // 34m-10d-4: jeder Ton mit einer festen Saat aus seiner Kennung wie ein Vorkommen im Programm (SA1 a) — ohne sie
    // klingen Schwankung und Geraeusch nicht; `atem = false` rechnet ohne Saat (der Vergleich im Paar)
    const auto saatAus = [](const QString& id) {
        std::uint32_t h = 2166136261u;  // FNV-1a
        for (const QChar c : id)
        {
            h ^= c.unicode();
            h *= 16777619u;
        }
        return h == 0u ? 1u : h;
    };
    const auto ablegen = [&](const Instrument& inst, const TonAngabe& t, const Staerke& st, const QString& fassung, const QString& spielweise = {},
                             bool atem = true) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(t.hoehe) + QStringLiteral("_") + QString::fromLatin1(st.name) +
                           (spielweise.isEmpty() ? QString() : QStringLiteral("_") + spielweise);
        TonAngabe a = t;
        a.instrument = inst.name;
        a.anschlagStufe = st.stufe;
        a.saat = atem ? saatAus(id) : 0u;
        eintragen(id, rendereTon(inst, a, kRate).daten, achsenVon(inst, t.hoehe, QString::fromLatin1(st.name), spielweise), fassung);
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
    const auto paar = [&](const QString& a, const QString& b, const QString& frage) {
        punkte.append(QJsonObject{{QStringLiteral("id"), punktId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), frage}});
    };
    int geplant = 0;
    for (const std::string& name : {std::string("trombone"), std::string("trumpet"), std::string("alphorn")})
    {
        const Instrument inst = blechAusDatei(name);
        const std::vector<core_models::PlayableKey> sp = kernSpielbareTasten(inst);
        REQUIRE(sp.size() >= 7);
        const int tief = sp[2].note, mitte = sp[sp.size() / 2].note, hoch = sp[sp.size() - 3].note;
        // je Instrument drei Lagen und drei Staerken
        for (const int hoehe : {tief, mitte, hoch})
            for (const Staerke& st : staerken)
            {
                einzel(ablegen(inst, ton(hoehe, kHaltenMs), st, QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(inst.titel));
                ++geplant;
            }
        // 34m-10d-4: Schwankung und Geraeusch (AT1-1 a, AT2-3 a) — derselbe Ton mit und ohne Atem, in mf und ff
        for (const Staerke& st : {staerken[1], staerken[2]})
        {
            const QString mit = ablegen(inst, ton(mitte, 3000), st, QStringLiteral("atem"), QStringLiteral("atem"));
            const QString ohne = ablegen(inst, ton(mitte, 3000), st, QStringLiteral("atem"), QStringLiteral("ohne_atem"), false);
            paar(mit, ohne, QStringLiteral("Welcher klingt natuerlicher gespielt (Schwankung, Atemgeraeusch)?"));
            geplant += 2;
        }
        // der Blasdruck: Crescendo und Vibrato an der Mitte
        TonAngabe c = ton(mitte, 3000);
        c.ausdruckMuster = {{0, 0}, {2500, 1000}};
        einzel(ablegen(inst, c, staerken[2], QStringLiteral("blasdruck"), QStringLiteral("crescendo")),
               QStringLiteral("Waechst der Ton glaubhaft mit dem Blasdruck (lauter, heller, schmetternd im ff)?"));
        TonAngabe v = ton(mitte, kHaltenMs);
        v.vibrato = {{0, 20}};
        einzel(ablegen(inst, v, staerken[1], QStringLiteral("blasdruck"), QStringLiteral("vibrato")),
               QStringLiteral("Klingt das Vibrato (Lippe, 5,5 Hz) glaubhaft?"));
        geplant += 2;
        // Fall, Doit, Growl an der Note (BW1 a, BW2 a)
        const std::pair<int, const char*> gesten[] = {{kFall, "fall"}, {kDoit, "doit"}, {kGrowl, "growl"}};
        for (const auto& [art, wort] : gesten)
        {
            TonAngabe g = ton(mitte, 1500);
            g.artikulationen = art;
            einzel(ablegen(inst, g, staerken[1], QStringLiteral("spielweise"), QString::fromLatin1(wort)),
                   QStringLiteral("Klingt der %1 glaubhaft?").arg(QString::fromLatin1(wort)));
            ++geplant;
        }
        // Legato ueber Planung und Rechenkern: eine Sekunde, dann die naechste spielbare Taste darueber gebunden
        {
            Muster m;
            m.name = QStringLiteral("Legato");
            m.art = MusterArt::Instrument;
            m.takte = 1;
            m.instrument = inst.name;
            const auto weiter = std::find_if(sp.begin(), sp.end(), [&](const core_models::PlayableKey& t) { return t.note >= mitte + 2; });
            REQUIRE(weiter != sp.end());
            m.noten = {Note{0, 8, mitte, 0.7}, Note{8, 8, weiter->note, 0.7}};
            m.noten[1].artikulationen = kLegato;
            const QString id = inst.name + QStringLiteral("_") + QString::number(mitte) + QStringLiteral("_legato");
            eintragen(id, blechWieImProgramm(m, 60.0), achsenVon(inst, mitte, QStringLiteral("a-9"), QStringLiteral("legato")),
                      QStringLiteral("spielweise"));
            einzel(id, QStringLiteral("Klingt der gebundene Wechsel (ohne neuen Anstoss) glaubhaft?"));
            ++geplant;
        }
        // an der Posaune die Daempfer (BW3 a) und das Wah mit dem Harmon
        if (name == "trombone")
        {
            const char* daempfer[] = {"", "straight", "cup", "harmon"};
            for (int d = 1; d <= 3; ++d)
            {
                TonAngabe t = ton(mitte, kHaltenMs);
                t.schalterVerlauf = {{QStringLiteral("mute"), {{0, static_cast<double>(d)}}}};
                einzel(ablegen(inst, t, staerken[1], QStringLiteral("daempfer"), QString::fromLatin1(daempfer[d])),
                       QStringLiteral("Klingt der %1-Daempfer glaubhaft?").arg(QString::fromLatin1(daempfer[d])));
                ++geplant;
            }
            TonAngabe w = ton(mitte, 3000);
            w.schalterVerlauf = {{QStringLiteral("mute"), {{0, 3.0}}},
                                 {QStringLiteral("wah"), {{0, 0.0}, {500, 0.0}, {500, 1.0}, {1000, 1.0}, {1000, 0.0}, {1500, 0.0}, {2000, 0.5}}}};
            einzel(ablegen(inst, w, staerken[1], QStringLiteral("daempfer"), QStringLiteral("wah")),
                   QStringLiteral("Klingt das Wah (Harmon, die Hand zu, auf, halb) glaubhaft?"));
            ++geplant;
        }
        // am Alphorn der 2. Naturton (LR11-2 a: Kessel als Napf, Verlaengerung in Kegel 1) leise und laut
        if (name == "alphorn")
        {
            for (const Staerke& st : {staerken[0], staerken[2]})
            {
                einzel(ablegen(inst, ton(sp.front().note, 3000), st, QStringLiteral("naturton2")),
                       QStringLiteral("Klingt der tiefe 2. Naturton glaubhaft (spricht an, steht, Farbe)?"));
                ++geplant;
            }
        }
    }

    const hoerliste::Bereinigt bereinigt = hoerliste::bereinige(klaenge, messwerte, punkte, gerechnet, kRate);
    const hoerliste::Pegel pegel = hoerliste::gleicheAn(gerechnet, kRate, -23.0, 0.89);
    hoerliste::ohneKlaenge(klaenge, messwerte, punkte, pegel.stille);
    const QStringList summen = hoerliste::schreibeKlaenge(dir, gerechnet, kRate);
    const QJsonObject liste{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34m: Klasse 7 Lippe und Rohr — Posaune, Trompete und Alphorn")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der Instrumente des Kerns lipReed (ungemessen, Z2 a): Lage und Staerke, der "
                                                "Blasdruck (Crescendo, Vibrato), Fall, Doit, Growl, Legato, an der Posaune Daempfer und Wah, am "
                                                "Alphorn der 2. Naturton. Loest IC 07_lippe_rohr ab (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), pegel.ziel}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("vorgabe"), QStringLiteral("die mitgelieferte Datei (Kern lipReed, Rechenfassung 4, gestimmt), ungemessen")},
                     {QStringLiteral("atem"), QStringLiteral("derselbe Ton mit und ohne Schwankung und Atemgeraeusch (34m-10d)")},
                     {QStringLiteral("blasdruck"), QStringLiteral("dieselbe Datei mit Blasdruck ueber der Zeit (Expression, Vibrato; SK4 a)")},
                     {QStringLiteral("spielweise"), QStringLiteral("Fall, Doit, Growl an der Note, Legato ueber die Planung")},
                     {QStringLiteral("daempfer"), QStringLiteral("die Posaune mit Straight, Cup, Harmon und dem Wah des Harmon")},
                     {QStringLiteral("naturton2"), QStringLiteral("das Alphorn auf dem 2. Naturton (LR11-2 a), leise und laut")}}},
        {QStringLiteral("klaenge"), klaenge},
        {QStringLiteral("messwerte"), messwerte},
        {QStringLiteral("punkte"), punkte}};
    QFile aus(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(aus.write(QJsonDocument(liste).toJson(QJsonDocument::Indented)) > 0);
    aus.close();
    QFile summenDatei(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(summenDatei.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34M_WAV=<dieser Ordner> LumiViz.IntegrationTests "
                      "--test-case=\"Loop Blech 34m-10 Hoerproben*\"\n";
    for (const QString& z : summen) text += z.toUtf8() + '\n';
    REQUIRE(summenDatei.write(text) > 0);
    summenDatei.close();
    hoerliste::legeInsRepo(dir);  // AU3-1 a
    MESSAGE(klaenge.size() << " Klaenge, " << punkte.size() << " Punkte unter " << ordner.toStdString());
    MESSAGE("Pegel " << pegel.ziel << " LUFS; " << pegel.stille.size() << " still: " << pegel.stille.join(QStringLiteral(", ")).toStdString());
    MESSAGE("ohne Ton (LV6-3 a): " << bereinigt.ohneTon.join(QStringLiteral(", ")).toStdString()
                                   << "; gleich klingend (LV6-1 a): " << bereinigt.gleich.join(QStringLiteral(", ")).toStdString());
    CHECK(geplant == 3 * (9 + 4 + 2 + 3 + 1) + 4 + 2);  // 34m-10d-4: je Instrument zwei Paare mit / ohne Atem
    CHECK(bereinigt.ohneTon.isEmpty());
    CHECK(pegel.stille.isEmpty());
}

namespace
{

/// 34m-10g-3 (S293): die Klaenge des Vergleichs alte gegen neue Lippe am Alphorn — in jeder Fassung dieselben Toene mit
/// derselben Saat, dazu drei Loops ganz.
struct VergleichsTon
{
    int hoehe;
    int stufe;
    const char* art;  ///< "" = gehalten, "crescendo"
};
constexpr VergleichsTon kVergleichsToene[] = {{42, -9, ""}, {54, -9, ""}, {61, -18, ""}, {61, -9, ""}, {61, 0, ""}, {66, -18, ""},
                                              {66, -9, ""}, {66, 0, ""}, {73, -18, ""}, {73, -9, ""}, {73, 0, ""}, {78, -9, ""},
                                              {66, 0, "crescendo"}};
constexpr const char* kVergleichsLoops[] = {"Alphorn_PN_edit", "alphorn_demo", "alphorn_breath_demo"};

QString vergleichsId(const VergleichsTon& v)
{
    return QStringLiteral("ton_%1_a%2").arg(v.hoehe).arg(v.stufe) + (*v.art ? QStringLiteral("_") + QLatin1String(v.art) : QString());
}

}  // namespace

TEST_CASE("Loop Blech 34m-10g-3 Vergleich: alte gegen neue Lippe am Alphorn (LUMIVIZ_LIPPE_VERGLEICH_KLAENGE, …_LISTE)")
{
    // Werkzeug (S293; Anlass: ein Alphornspieler nannte Rechenfassung 3 „noch ziemlich synthetisch“, Offene_Punkte §7).
    // LUMIVIZ_LIPPE_VERGLEICH_KLAENGE=<ordner> rechnet Toene und Loops mit dem gebauten Kern und der Datei im Repo.
    // LUMIVIZ_LIPPE_VERGLEICH_LISTE=<hoerort> stellt aus zwei solchen Ordnern (…_ALT, …_NEU) die Liste aus Paaren zusammen.
    const QString ordner = qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_KLAENGE");
    const QString liste = qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_LISTE");
    if (ordner.isEmpty() && liste.isEmpty())
    {
        MESSAGE("LUMIVIZ_LIPPE_VERGLEICH_KLAENGE / …_LISTE nicht gesetzt — kein Vergleich");
        return;
    }
    QStringList ids;
    for (const VergleichsTon& v : kVergleichsToene) ids << vergleichsId(v);
    for (const char* l : kVergleichsLoops) ids << QStringLiteral("loop_") + QLatin1String(l);
    if (!ordner.isEmpty())
    {
        const QDir dir(ordner);
        REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
        const Instrument inst = blechAusDatei("alphorn");
        std::vector<hoerliste::Klang> gerechnet;
        const auto dazu = [&](const QString& id, std::vector<float> daten) {
            const float spitze = hoerliste::spitzeVon(daten);
            REQUIRE_MESSAGE(spitze > 0.0f, id.toStdString() << " ist still");
            for (float& x : daten) x *= 0.8f / spitze;  // 16 Bit; der Pegel der Liste kommt beim Zusammenstellen
            gerechnet.push_back({id, QStringLiteral("klaenge/") + id + QStringLiteral(".wav"), std::move(daten)});
        };
        std::uint32_t saat = 293u;
        for (const VergleichsTon& v : kVergleichsToene)
        {
            TonAngabe t = ton(v.hoehe, *v.art ? 3500 : 3000);
            t.instrument = inst.name;
            t.anschlagStufe = v.stufe;
            t.saat = saat++;
            if (*v.art) t.ausdruckMuster = {{0, 0}, {3000, 1000}};
            dazu(vergleichsId(v), rendereTon(inst, t, kRate).daten);
        }
        for (const char* l : kVergleichsLoops)
        {
            Loop loop;
            REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(l)), loop));
            const Ablauf ablauf = plane(loop, kRate, instrumentAuskunft());
            const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
            std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
            rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
            dazu(QStringLiteral("loop_") + QLatin1String(l), std::move(aus));
        }
        (void)hoerliste::schreibeKlaenge(dir, gerechnet, kRate);
        MESSAGE(gerechnet.size() << " Klaenge unter " << ordner.toStdString());
        return;
    }
    const QDir alt(qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_ALT")), neu(qEnvironmentVariable("LUMIVIZ_LIPPE_VERGLEICH_NEU"));
    const QDir dir(liste);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    std::vector<hoerliste::Klang> alle;
    QJsonArray klaenge, messwerte, punkte;
    for (const QString& id : ids)
    {
        for (const bool istNeu : {false, true})
        {
            const QString kid = id + (istNeu ? QStringLiteral("_neu") : QStringLiteral("_alt"));
            std::vector<float> daten = looptest::liesWav((istNeu ? neu : alt).filePath(QStringLiteral("klaenge/") + id + QStringLiteral(".wav"))).daten;
            REQUIRE_MESSAGE(!daten.empty(), kid.toStdString() << " fehlt");
            const QString datei = QStringLiteral("klaenge/") + kid + QStringLiteral(".wav");
            const QString fassung = istNeu ? QStringLiteral("neu") : QStringLiteral("alt");
            const QJsonObject achsen{{QStringLiteral("instrument"), QStringLiteral("Alphorn")}, {QStringLiteral("klang"), id}};
            klaenge.append(QJsonObject{{QStringLiteral("id"), kid}, {QStringLiteral("datei"), datei}, {QStringLiteral("fassung"), fassung},
                                       {QStringLiteral("achsen"), achsen}});
            messwerte.append(QJsonObject{{QStringLiteral("achsen"), achsen}, {QStringLiteral("fassung"), fassung}, {QStringLiteral("werte"), QJsonArray{QJsonObject{
                                             {QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                             {QStringLiteral("wert"), std::round(lumi::audio::measureLoudness(daten, kRate).lufs * 100.0) / 100.0},
                                             {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
            alle.push_back({kid, datei, std::move(daten)});
        }
        punkte.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("p%1").arg(punkte.size() + 1, 3, 10, QLatin1Char('0'))},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{id + QStringLiteral("_alt"), id + QStringLiteral("_neu")}},
                                  {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach einem gespielten Alphorn, weniger synthetisch?")}});
    }
    const hoerliste::Pegel pegel = hoerliste::gleicheAn(alle, kRate, -23.0, 0.89);
    CHECK(pegel.stille.isEmpty());
    const QStringList summen = hoerliste::schreibeKlaenge(dir, alle, kRate);
    const QJsonObject j{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34m-10g-3: Alphorn — Lippe mit einer gegen zwei Schwingungen")},
        {QStringLiteral("ziel"), QStringLiteral("Dieselben Toene und Loops vor und nach Rechenfassung 4 (S293), je Paar blind. Anlass: das Urteil "
                                                "eines Alphornspielers ueber Alphorn_PN_edit in Rechenfassung 3 (S285)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), pegel.ziel}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("alt"), QStringLiteral("Rechenfassung 3 (bis S292): eine Schwingung der Lippe, Luft 20 °C")},
                     {QStringLiteral("neu"), QStringLiteral("Rechenfassung 4 (S293): zwei Schwingungen nach LW1 a / NG1 a, Luft 26,85 °C")}}},
        {QStringLiteral("klaenge"), klaenge},
        {QStringLiteral("messwerte"), messwerte},
        {QStringLiteral("punkte"), punkte}};
    QFile aus(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(aus.write(QJsonDocument(j).toJson(QJsonDocument::Indented)) > 0);
    aus.close();
    QFile summenDatei(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(summenDatei.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit LUMIVIZ_LIPPE_VERGLEICH_LISTE (S293)\n";
    for (const QString& z : summen) text += z.toUtf8() + '\n';
    REQUIRE(summenDatei.write(text) > 0);
    summenDatei.close();
    hoerliste::legeInsRepo(dir);
    MESSAGE(klaenge.size() << " Klaenge, " << punkte.size() << " Paare, " << pegel.ziel << " LUFS unter " << liste.toStdString());
}

TEST_CASE("Loop Blech 34m-10h-5 Hoerproben (LUMIVIZ_BOEGEN_LISTE=<hoerort>): Solostimmen der ganzen Stuecke gebunden gegen gestossen")
{
    // Werkzeug (S297): Ausschnitte der drei Solostimmen aus den mitgelieferten Dateien, je Paar dieselben Noten mit den Boegen der
    // Vorlage und ohne jede Bindung; die Stellen in Schritten des Loops. Ohne Begleitung — sie verdeckt den Wechsel.
    const QString liste = qEnvironmentVariable("LUMIVIZ_BOEGEN_LISTE");
    if (liste.isEmpty())
    {
        MESSAGE("LUMIVIZ_BOEGEN_LISTE nicht gesetzt — keine Hoerproben");
        return;
    }
    const struct
    {
        const char *datei, *muster, *instrument, *stelle;
        double von, bis;
    } ausschnitte[] = {
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "einleitung_t9", 128, 368},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "cantabile_t24", 368, 512},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "laeufe_t33", 512, 640},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "kadenz_t45", 704, 813},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "thema_t60", 973, 1097},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "variation1_t87", 1485, 1609},
        {"arban_fantaisie_brillante_demo", "Trumpet", "Trompete", "variation2_t114", 1997, 2121},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "andante_t3", 32, 256},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "allegro_t43", 719, 911},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "dolce_t61", 935, 1127},
        {"guilmant_morceau_op88_demo", "Trombone", "Posaune", "andante2_t110", 1523, 1667},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "ruf_t1", 0, 176},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "lo_t43", 336, 472},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "laeufe_t60", 472, 624},
        {"kuehreihen_appenzeller_demo", "Alphorn", "Alphorn", "schluss_t103", 848, 1104},
    };
    const QDir dir(liste);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    std::vector<hoerliste::Klang> alle;
    QJsonArray klaenge, messwerte, punkte;
    for (const auto& a : ausschnitte)
    {
        const QString id = QLatin1String(a.instrument) + QLatin1Char('_') + QLatin1String(a.stelle);
        for (const bool gebunden : {false, true})
        {
            Loop loop;
            REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/full/%1.lvloop").arg(QLatin1String(a.datei)), loop));
            std::erase_if(loop.kanaele, [&](const Kanal& k) { return k.name != QLatin1String(a.muster); });
            REQUIRE(loop.kanaele.size() == 1);
            for (Muster& m : loop.muster)
            {
                // nur die Noten des Ausschnitts (und was davor noch klingt) rechnen
                std::erase_if(m.noten, [&](const Note& n) { return n.schritt < a.von - 32.0 || n.schritt >= a.bis; });
                if (!gebunden)
                    for (Note& n : m.noten) n.artikulationen &= ~kGebunden;
            }
            loop.limiter = false;
            const ZeitImClip zeit = loop.zeitImClip(0);
            const Ablauf ablauf = plane(loop, kRate, instrumentAuskunft());
            const Klaenge toene = looptest::klaengeOhneEngine(ablauf, true);
            std::vector<float> ganz(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
            rechne(ablauf, toene, 0, static_cast<int>(ablauf.durchlaufFrames), ganz.data());
            const auto frame = [&](double schritt) {
                return static_cast<std::size_t>(std::clamp(zeit.ms(0.0, schritt) * kRate / 1000.0, 0.0, static_cast<double>(ablauf.durchlaufFrames)));
            };
            std::vector<float> daten(ganz.begin() + static_cast<std::ptrdiff_t>(2 * frame(a.von)), ganz.begin() + static_cast<std::ptrdiff_t>(2 * frame(a.bis)));
            REQUIRE_MESSAGE(hoerliste::spitzeVon(daten) > 0.0f, id.toStdString() << " ist still");
            const QString fassung = gebunden ? QStringLiteral("gebunden") : QStringLiteral("gestossen");
            const QString kid = id + QLatin1Char('_') + fassung;
            const QString datei = QStringLiteral("klaenge/") + kid + QStringLiteral(".wav");
            const QJsonObject achsen{{QStringLiteral("instrument"), QLatin1String(a.instrument)}, {QStringLiteral("klang"), id}};
            klaenge.append(QJsonObject{{QStringLiteral("id"), kid}, {QStringLiteral("datei"), datei}, {QStringLiteral("fassung"), fassung},
                                       {QStringLiteral("achsen"), achsen}});
            messwerte.append(QJsonObject{{QStringLiteral("achsen"), achsen}, {QStringLiteral("fassung"), fassung}, {QStringLiteral("werte"), QJsonArray{QJsonObject{
                                             {QStringLiteral("name"), QStringLiteral("lufs_vorher")},
                                             {QStringLiteral("wert"), std::round(lumi::audio::measureLoudness(daten, kRate).lufs * 100.0) / 100.0},
                                             {QStringLiteral("einheit"), QStringLiteral("LUFS")}}}}});
            alle.push_back({kid, datei, std::move(daten)});
        }
        punkte.append(QJsonObject{{QStringLiteral("id"), QStringLiteral("p%1").arg(punkte.size() + 1, 3, 10, QLatin1Char('0'))},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{id + QStringLiteral("_gestossen"), id + QStringLiteral("_gebunden")}},
                                  {QStringLiteral("vorzug"), QStringLiteral("Welcher klingt mehr nach einem Spieler, der die Phrase blaest — ohne Loch und ohne Schmieren?")}});
    }
    const hoerliste::Pegel pegel = hoerliste::gleicheAn(alle, kRate, -23.0, 0.89);
    CHECK(pegel.stille.isEmpty());
    const QStringList summen = hoerliste::schreibeKlaenge(dir, alle, kRate);
    const QJsonObject j{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34m-10h-5: Blech — die ganzen Stuecke gebunden gegen gestossen")},
        {QStringLiteral("ziel"), QStringLiteral("Die Solostimmen von Arban, Guilmant und Kuehreihen mit den Boegen der Vorlage (S297) gegen dieselben Noten ohne "
                                                "Bindung, je Paar blind. Kipppunkte: BH1 a (Stoss der Posaune), BH4 a (Loecher in der 2. Variation), KH7 a (Silben)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), pegel.ziel}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"), QJsonObject{{QStringLiteral("gestossen"), QStringLiteral("jede Note neu angestossen (bis S296)")},
                                                  {QStringLiteral("gebunden"), QStringLiteral("Boegen der Vorlage, im Kuehreihen nach den Silben (S297)")}}},
        {QStringLiteral("klaenge"), klaenge},
        {QStringLiteral("messwerte"), messwerte},
        {QStringLiteral("punkte"), punkte}};
    QFile aus(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(aus.write(QJsonDocument(j).toJson(QJsonDocument::Indented)) > 0);
    aus.close();
    QFile summenDatei(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(summenDatei.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit LUMIVIZ_BOEGEN_LISTE (S297)\n";
    for (const QString& z : summen) text += z.toUtf8() + '\n';
    REQUIRE(summenDatei.write(text) > 0);
    summenDatei.close();
    hoerliste::legeInsRepo(dir);
    MESSAGE(klaenge.size() << " Klaenge, " << punkte.size() << " Paare, " << pegel.ziel << " LUFS unter " << liste.toStdString());
}

TEST_CASE("Loop Blech 34m Rechenzeit: Posaune, Trompete und Alphorn ueber den Weg der App, Anteil an der Echtzeit (nur Zahlen)")
{
    // Meldet nur Zahlen (wie `*34j-9 Rechenzeit*`): je Ton 2 s gehalten ueber rendereTon (Planung des Kerns, Ton, Nachklang),
    // bei Stufe 0, mit laufendem Crescendo und an der Posaune mit Harmon und Wah (vier Saetze je Takt, der schwerste Fall);
    // das Beste aus drei Laeufen. Die Grenze von 4,6 % prueft Claude von Hand mit der Taktprobe (RZ1-1 a); den Kern allein
    // misst `LUMIVIZ_34M7C_ZEIT`.
    double schwerst = 0.0;
    std::string welcher;
    const auto miss = [&](const Instrument& inst, const TonAngabe& t, const std::string& was) {
        double best = 1e9;
        std::size_t frames = 0;
        // 34m-10d-4: mit Saat wie ein Vorkommen im Programm (Schwankung und Geraeusch, SA1 a); abwechselnd ohne Saat
        // gemessen, damit der Anteil des Zufalls nicht an der Waerme haengt
        TonAngabe mitSaat = t;
        mitSaat.saat = 7u;
        double ohne = 1e9;
        for (int i = 0; i < 3; ++i)
        {
            auto t0 = std::chrono::steady_clock::now();
            const Klang k = rendereTon(inst, mitSaat, kRate);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
            frames = k.daten.size() / 2;
            t0 = std::chrono::steady_clock::now();
            (void)rendereTon(inst, t, kRate);
            ohne = std::min(ohne, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        const double x = best / (static_cast<double>(frames) / kRate);
        MESSAGE(inst.name.toStdString() << " " << was << " an " << t.hoehe << ": " << 100.0 * x << " % der Echtzeit (ohne Zufall "
                                        << 100.0 * ohne / (static_cast<double>(frames) / kRate) << " %)");
        if (x > schwerst)
        {
            schwerst = x;
            welcher = inst.name.toStdString() + " " + was;
        }
    };
    for (const std::string& name : {std::string("trombone"), std::string("trumpet"), std::string("alphorn")})
    {
        const Instrument inst = blechAusDatei(name);
        const std::vector<core_models::PlayableKey> sp = kernSpielbareTasten(inst);
        for (const int hoehe : {sp.front().note, sp[sp.size() / 2].note, sp.back().note})
        {
            TonAngabe t = ton(hoehe, 2000);
            t.instrument = inst.name;
            miss(inst, t, "ruhig");
        }
        TonAngabe c = ton(sp[sp.size() / 2].note, 2000);
        c.instrument = inst.name;
        c.ausdruckMuster = {{0, 0}, {2000, 1000}};
        miss(inst, c, "Crescendo");
        if (name == "trombone")
        {
            TonAngabe w = c;
            w.schalterVerlauf = {{QStringLiteral("mute"), {{0, 3.0}}}, {QStringLiteral("wah"), {{0, 0.0}, {1000, 1.0}, {2000, 0.5}}}};
            miss(inst, w, "Harmon und Wah");
        }
    }
    MESSAGE("schwerster Ton: " << welcher << " " << 100.0 * schwerst << " % der Echtzeit");
    CHECK(schwerst > 0.0);
}

TEST_CASE("Loop Blech S304 Messfall: der Kern des Alphorns, von einem und von 15 Threads zugleich verlangt (nur Zahlen)")
{
    if (std::getenv("LUMIVIZ_ALPHORN_START") == nullptr)
    {
        MESSAGE("LUMIVIZ_ALPHORN_START=1 misst die Vorbereitung des Alphorns");
        return;
    }
    const Instrument alphorn = blechAusDatei("alphorn");
    // ein leicht anderer Wert je Lauf: ein neuer Abdruck, also nichts gemerkt
    const auto lauf = [&](int threads, double plus) {
        Schicht s = alphorn.schichten.front();
        const auto wert = std::find_if(s.kernWerte.fields.begin(), s.kernWerte.fields.end(), [](const auto& f) { return f.first == "airTemperature"; });
        REQUIRE(wert != s.kernWerte.fields.end());
        std::get<double>(wert->second) += plus;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::thread> alle;
        for (int t = 0; t < threads; ++t) alle.emplace_back([&s] { (void)tonkernFuer(s); });
        for (std::thread& t : alle) t.join();
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    };
    for (int i = 0; i < 3; ++i)
    {
        const double einer = lauf(1, 1e-4 * (2 * i + 1));
        const double viele = lauf(15, 1e-4 * (2 * i + 2));
        MESSAGE("tonkernFuer(alphorn): ein Thread " << einer << " s, 15 Threads zugleich " << viele << " s");
    }
    TonAngabe t = ton(66, 395);
    t.instrument = alphorn.name;
    (void)rendereTon(alphorn, t, kRate);
    const auto t0 = std::chrono::steady_clock::now();
    (void)rendereTon(alphorn, t, kRate);
    MESSAGE("der Ton 66:395 selbst: " << std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() << " s");
}

TEST_CASE("Loop Blech 34m-10f-3: die Lunge ueber die Auskunft der Blech-Instrumente — Gesetz, Atem-Linie, Planung")
{
    // die Auskunft traegt das Gesetz des Kerns aus den Werten der Datei und die Atem-Linie `breath`
    for (const std::string& name : mitgeliefert())
    {
        CAPTURE(name);
        const Instrument i = blechAusDatei(name);
        const InstrumentAuskunft a = auskunftVon(i);
        REQUIRE(a.fluss.has_value());
        CHECK(a.fluss->atemLinie == QStringLiteral("breath"));
        const core_models::FlowLaw soll = brass::coreType().flowLawFrom(i.schichten.front().kernWerte);
        REQUIRE(soll);
        for (const core_models::PlayableKey& t : kernSpielbareTasten(i))
            CHECK((*a.fluss->gesetz)(t.note, -9.0, 0.7, 1.0) == soll(t.note, -9.0, 0.7, 1.0));
    }
    // ein anderes Instrument atmet nicht
    CHECK_FALSE(auskunftVon(Instrument{}).fluss.has_value());

    // die Trompete haelt einen langen ff-Ton mit 0,5 l nicht ganz: Atem und Stufe gehen in den Fluss ein
    const Instrument trompete = blechAusDatei("trumpet");
    const InstrumentAuskunft a = auskunftVon(trompete);
    Loop loop;
    loop.bpm = 60.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Lang");
    m.takte = 2;
    m.instrument = QStringLiteral("trumpet");
    m.noten = {Note{0, 16, 58}, Note{16, 16, 58}};  // je 4 s, ohne Luecke
    m.lunge = Lunge{true, 0.5};
    loop.muster = {m};
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();
    const LoopClip& clip = loop.kanaele[0].clips[0];
    const std::vector<int> ende = lungeImClip(loop, loop.muster[0], clip, a);
    REQUIRE(ende.size() == 2);
    CHECK(ende[0] > 0);
    CHECK(ende[0] < 4000);
    // leer setzt der Spieler ab — die Luecke bis zur naechsten Note reicht zum Atmen: sie klingt gleich lang
    CHECK(ende[1] == ende[0]);
    // ein Atem von 0 auf der Linie blaest pp: weniger Luft, der Ton haelt laenger
    Loop leise = loop;
    leise.muster[0].zeitspuren.linien = {LinienSpur{QStringLiteral("breath"), {{0.0, 0.0}}}};
    leise.richte();
    const std::vector<int> endeLeise = lungeImClip(leise, leise.muster[0], leise.kanaele[0].clips[0], a);
    REQUIRE(endeLeise.size() == 2);
    CHECK((endeLeise[0] < 0 || endeLeise[0] > ende[0]));
    // ohne Luecke (zwei Noten zu 3 s hintereinander): die zweite bekommt keinen Atem und endet, sobald der Rest verbraucht ist;
    // die Planung ueber die Auskunft spielt beide
    Loop dicht = loop;
    dicht.muster[0].noten = {Note{0, 12, 58}, Note{12, 12, 58}};
    dicht.muster[0].lunge = Lunge{true, 1.5};
    dicht.richte();
    const std::vector<int> endeDicht = lungeImClip(dicht, dicht.muster[0], dicht.kanaele[0].clips[0], a);
    REQUIRE(endeDicht.size() == 2);
    CAPTURE(endeDicht[0]);
    CAPTURE(endeDicht[1]);
    CHECK(endeDicht[0] == -1);  // 3 s ff kosten rund 1,4 l
    CHECK(endeDicht[1] > 0);    // die zweite wird leer
    const InstrumentVon von = [&](const QString&) { return a; };
    std::size_t schlaege = 0;
    for (const Stimme& s : plane(dicht, kRate, von).stimmen) schlaege += s.schlaege.size();
    CHECK(schlaege == 2);
}

TEST_CASE("Loop Blech 34m-10f-3 Messfall: die Lunge in den ganzen Stuecken gegen den Bericht S281 (LUMIVIZ_LUNGE_MESSUNG=<datei.md>)")
{
    const QString ziel = qEnvironmentVariable("LUMIVIZ_LUNGE_MESSUNG");
    if (ziel.isEmpty())
    {
        MESSAGE("LUMIVIZ_LUNGE_MESSUNG nicht gesetzt — nichts gemessen");
        return;
    }
    const InstrumentVon von = instrumentAuskunft();
    std::ostringstream aus;
    aus << "# 34m-10f-3: Lunge in den ganzen Stuecken (Messfall)\n\n"
        << "Je Stueck und Vorrat: Luft gesamt, Einatmen (Noten nach einem Atem), Noten, die leer enden, stumme Noten; "
           "ohne Atemzeichen, *Lungs* an.\n\n"
        << "| Stueck | Vorrat l | Luft l | Noten | Einatmen | leer endend | stumm |\n|---|---|---|---|---|---|---|\n";
    for (const char* datei : {"arban_fantaisie_brillante_demo", "guilmant_morceau_op88_demo", "kuehreihen_appenzeller_demo"})
        for (const double vorrat : {3.6, 4.0, 5.5})
        {
            Loop loop;
            REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/full/%1.lvloop").arg(QLatin1String(datei)), loop));
            double luft = 0.0;
            int noten = 0, einatmen = 0, leerEnde = 0, stumm = 0;
            for (Muster& m : loop.muster)
            {
                if (m.art != MusterArt::Instrument) continue;
                const InstrumentAuskunft a = von(m.instrument);
                if (!a.fluss) continue;
                m.lunge.an = true;  // der Massstab der Dynamik bleibt der des Stuecks (FS1-1 a)
                m.zeitspuren.atem.clear();  // seit 6e (S284) tragen die Stuecke Atemzeichen; gemessen wird ohne sie
                m.lunge.vorratL = vorrat;
                for (const Kanal& k : loop.kanaele)
                    for (const LoopClip& c : k.clips)
                    {
                        if (c.muster != m.name) continue;
                        const std::vector<LungenStand> st = lungenStaendeImClip(loop, m, c, a);
                        const std::vector<int> e = lungeImClip(loop, m, c, a);
                        double davor = -1.0;
                        for (std::size_t i = 0; i < st.size(); ++i)
                        {
                            ++noten;
                            if (e[i] == 0)
                            {
                                ++stumm;
                                continue;
                            }
                            if (e[i] > 0) ++leerEnde;
                            if (davor >= 0.0 && st[i].vorher > davor + 1e-9) ++einatmen;
                            luft += st[i].vorher - st[i].nachher;
                            davor = st[i].nachher;
                        }
                    }
            }
            aus << "| " << datei << " | " << vorrat << " | " << luft << " | " << noten << " | " << einatmen << " | " << leerEnde
                << " | " << stumm << " |\n";
        }
    // 34m-10f-4 (AZ2 a, AZ3 a): Breathe from notes an jedem Stueck mit 4 l, danach die Lunge noch einmal
    aus << "\n| Stueck | Zeichen an Luecken | Zeichen in Phrasen | ohne Abhilfe | danach leer endend | danach stumm | Zeit s |\n"
           "|---|---|---|---|---|---|---|\n";
    for (const char* datei : {"arban_fantaisie_brillante_demo", "guilmant_morceau_op88_demo", "kuehreihen_appenzeller_demo"})
    {
        Loop loop;
        REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/full/%1.lvloop").arg(QLatin1String(datei)), loop));
        int luecken = 0, phrasen = 0, ohne = 0, leerEnde = 0, stumm = 0;
        const auto beginn = std::chrono::steady_clock::now();
        for (Muster& m : loop.muster)
        {
            if (m.art != MusterArt::Instrument) continue;
            const InstrumentAuskunft a = von(m.instrument);
            if (!a.fluss) continue;
            m.lunge.vorratL = 4.0;
            const AtemVorbelegung vb = atemAusNoten(loop, m.name, a);
            luecken += vb.anLuecken;
            phrasen += vb.inPhrasen;
            ohne += vb.ohneAbhilfe;
            m.zeitspuren.atem = vb.atem;
            m.lunge.an = true;
            for (const Kanal& k : loop.kanaele)
                for (const LoopClip& c : k.clips)
                    if (c.muster == m.name)
                        for (const int e : lungeImClip(loop, m, c, a))
                        {
                            if (e == 0) ++stumm;
                            if (e > 0) ++leerEnde;
                        }
        }
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - beginn).count();
        aus << "| " << datei << " | " << luecken << " | " << phrasen << " | " << ohne << " | " << leerEnde << " | " << stumm << " | " << s
            << " |\n";
    }
    // die Staerke e des Kerns an der Stufe der Tafel (Iowa / TU, `make_ganze_stuecke.py` STUFEN_*) und der Fluss dort gegen
    // den Fluss bei pp / mf / ff des Gesetzes
    aus << "\n| Instrument | Taste | Dynamik | Stufe dB | e des Kerns | Fluss ueber e l/s | Fluss ueber den Pegel (FS1 a) l/s | Fluss der "
           "Dynamik l/s |\n|---|---|---|---|---|---|---|---|\n";
    const struct
    {
        const char* name;
        int taste;
        double pp, mf;
    } tafel[] = {{"trumpet", 58, -22.7, -8.9}, {"trumpet", 66, -26.1, -10.2}, {"trumpet", 74, -23.0, -9.0}, {"trumpet", 82, -15.3, -6.0},
                 {"trombone", 46, -21.8, -8.7}, {"trombone", 58, -24.3, -9.2}, {"trombone", 65, -21.1, -8.4}};
    for (const auto& z : tafel)
    {
        const Instrument i = blechAusDatei(z.name);
        const brass::BrassPerformance s = brass::performanceFrom(i.schichten.front().kernWerte);
        const core_models::FlowLaw g = brass::coreType().flowLawFrom(i.schichten.front().kernWerte);
        const std::pair<const char*, double> dyn[] = {{"pp", z.pp}, {"mf", z.mf}, {"ff", 0.0}};
        for (std::size_t k = 0; k < 3; ++k)
        {
            const int stufe = static_cast<int>(std::lround(dyn[k].second));
            const double e = brass::levelAt(s, z.taste, stufe).strength;
            aus << "| " << z.name << " | " << z.taste << " | " << dyn[k].first << " | " << stufe << " | " << e << " | "
                << brass::flowLs(s, z.taste, e) << " | " << g(z.taste, stufe, 1.0, 1.0) << " | "
                << brass::flowLs(s, z.taste, 0.5 * static_cast<double>(k)) << " |\n";
        }
    }
    std::ofstream f(ziel.toStdString());
    REQUIRE(f.good());
    f << aus.str();
    MESSAGE(aus.str());
}

TEST_CASE("Loop Blech 34m-10f-5: Spread — je Vorkommen ein fester Versatz auf lip, zwei Kanaele verschieden, aus Bit fuer Bit (ST1 a)")
{
    // die Auskunft traegt das Gesetz des Kerns aus den Werten der Datei und die Linie `lip`
    for (const std::string& name : mitgeliefert())
    {
        CAPTURE(name);
        const Instrument i = blechAusDatei(name);
        const InstrumentAuskunft a = auskunftVon(i);
        REQUIRE(a.streuung.has_value());
        CHECK(a.streuung->linie == QStringLiteral("lip"));
        const core_models::SpreadLaw soll = brass::coreType().spreadLawFrom(i.schichten.front().kernWerte);
        REQUIRE(soll);
        for (const core_models::PlayableKey& t : kernSpielbareTasten(i)) CHECK((*a.streuung->gesetz)(t.note) == soll(t.note));
    }
    CHECK_FALSE(auskunftVon(Instrument{}).streuung.has_value());

    // der Versatz: normalverteilt mit der Standardabweichung, auf 0,1 Cent; ohne Streuung 0; dieselbe Stelle, derselbe Wert
    {
        double summe = 0.0, quadrate = 0.0;
        constexpr int kZiehungen = 20000;
        for (int k = 0; k < kZiehungen; ++k)
        {
            const double c = intonationImClip(10.0, saatGrund(1 + k % 50, k / 50), k % 7, static_cast<std::size_t>(k % 13));
            CHECK(std::abs(c * 10.0 - std::round(c * 10.0)) < 1e-9);
            summe += c;
            quadrate += c * c;
        }
        const double mittel = summe / kZiehungen;
        const double sd = std::sqrt(quadrate / kZiehungen - mittel * mittel);
        MESSAGE("intonationImClip bei SD 10: Mittel " << mittel << " Cent, SD " << sd << " Cent");
        CHECK(std::abs(mittel) < 0.3);
        CHECK(sd == doctest::Approx(10.0).epsilon(0.03));
        CHECK(intonationImClip(0.0, saatGrund(3, 0), 0, 0) == 0.0);
        CHECK(intonationImClip(8.0, saatGrund(3, 0), 1, 2) == intonationImClip(8.0, saatGrund(3, 0), 1, 2));
    }

    // zwei Kanaele mit demselben Muster der Trompete
    const Instrument trompete = blechAusDatei("trumpet");
    const InstrumentAuskunft a = auskunftVon(trompete);
    Loop loop;
    loop.bpm = 120.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Zwei");
    m.takte = 1;
    m.instrument = QStringLiteral("trumpet");
    m.noten = {Note{0, 4, 58}, Note{4, 4, 66}, Note{8, 4, 72}, Note{12, 4, 78}};
    loop.muster = {m};
    loop.kanaele = {{QStringLiteral("A"), true, {{m.name, 0, 2}}}, {QStringLiteral("B"), true, {{m.name, 0, 2}}}};
    loop.kanaele[0].kennung = 1;
    loop.kanaele[1].kennung = 2;
    loop.richte();
    const auto toene = [&](const Loop& l, std::size_t k) {
        const LoopClip& clip = l.kanaele[k].clips[0];
        const Muster& mu = l.muster[0];
        const std::uint32_t grund = saatGrundVon(l.kanaele[k], clip);
        std::vector<TonAngabe> aus;
        for (int r = 0; r < clip.wiederholungen; ++r)
            for (std::size_t i = 0; i < mu.noten.size(); ++i)
                aus.push_back(tonImClip(l, mu, clip.wiederholungen, r, i, a, {}, clip.startTakt, grund));
        return aus;
    };
    const auto lippe = [](const TonAngabe& t) -> std::optional<double> {
        for (const KernSpurWert& w : t.kernSpuren)
            if (w.name == QStringLiteral("lip")) return w.wert;
        return std::nullopt;
    };
    // aus: kein Versatz — die Toene wie ohne das Feld
    const std::vector<TonAngabe> ausA = toene(loop, 0);
    for (const TonAngabe& t : ausA) CHECK_FALSE(lippe(t).has_value());

    Loop an = loop;
    an.muster[0].streuung = true;
    an.richte();
    // *Spread* meldet „je Vorkommen“ selbst (das Blech plant ohnehin je Vorkommen wegen seines Zufalls, SA1 a)
    InstrumentAuskunft ohneZufall = a;
    ohneZufall.zufallJeVorkommen = false;
    CHECK_FALSE(spieltJeVorkommen(loop.muster[0], ohneZufall));
    CHECK(spieltJeVorkommen(an.muster[0], ohneZufall));
    const std::vector<TonAngabe> anA = toene(an, 0);
    const std::vector<TonAngabe> anB = toene(an, 1);
    REQUIRE(anA.size() == 8);
    REQUIRE(anB.size() == 8);
    int verschieden = 0;
    for (std::size_t i = 0; i < anA.size(); ++i)
    {
        CAPTURE(i);
        const std::size_t note = i % 4;
        const double sd = (*a.streuung->gesetz)(an.muster[0].noten[note].hoehe);
        const int runde = static_cast<int>(i / 4);
        const double sollA = intonationImClip(sd, saatGrundVon(an.kanaele[0], an.kanaele[0].clips[0]), runde, note);
        const double sollB = intonationImClip(sd, saatGrundVon(an.kanaele[1], an.kanaele[1].clips[0]), runde, note);
        CHECK(lippe(anA[i]).value_or(0.0) == sollA);
        CHECK(lippe(anB[i]).value_or(0.0) == sollB);
        if (sollA != sollB) ++verschieden;
        // nur die Lippe aendert sich: ohne Versatz waeren die Toene gleich
        TonAngabe ohne = anA[i];
        std::erase_if(ohne.kernSpuren, [](const KernSpurWert& w) { return w.name == QStringLiteral("lip"); });
        CHECK(ohne == ausA[i]);
        // im Namen: der Versatz ist Teil des Klangs
        if (sollA != 0.0) CHECK(tonKlang(anA[i]).contains(QStringLiteral(":klip=")));
    }
    CHECK(verschieden >= 7);
    // die zweite Wiederholung zieht anders als die erste
    CHECK(lippe(anA[0]) != lippe(anA[4]));

    // mit Punkten auf lip: der Versatz kommt dazu, ueber die ganze Dauer
    Loop mitLinie = an;
    mitLinie.muster[0].zeitspuren.linien = {LinienSpur{QStringLiteral("lip"), {{0.0, -30.0}, {16.0, 20.0}}}};
    mitLinie.richte();
    Loop mitLinieAus = mitLinie;
    mitLinieAus.muster[0].streuung = false;
    const std::vector<TonAngabe> linieAn = toene(mitLinie, 0);
    const std::vector<TonAngabe> linieAus = toene(mitLinieAus, 0);
    for (std::size_t i = 0; i < linieAn.size(); ++i)
    {
        CAPTURE(i);
        const double versatz = lippe(anA[i]).value_or(0.0);
        const auto verlauf = [](const TonAngabe& t) {
            for (const SchalterVerlauf& v : t.schalterVerlauf)
                if (v.name == QStringLiteral("lip")) return v.punkte;
            return std::vector<SchalterPunkt>{};
        };
        const std::vector<SchalterPunkt> pa = verlauf(linieAn[i]);
        const std::vector<SchalterPunkt> po = verlauf(linieAus[i]);
        REQUIRE(pa.size() == po.size());
        REQUIRE_FALSE(pa.empty());
        for (std::size_t p = 0; p < pa.size(); ++p)
        {
            CHECK(pa[p].ms == po[p].ms);
            CHECK(pa[p].wert == doctest::Approx(po[p].wert + versatz).epsilon(1e-12).scale(1.0));
        }
    }

    // die Datei: `spread` steht immer da und kommt zurueck
    {
        const QJsonObject json = alsJson(an);
        const QJsonObject muster = json.value(QStringLiteral("patterns")).toArray().first().toObject();
        CHECK(muster.value(QStringLiteral("spread")).toBool());
        Loop gelesen;
        REQUIRE(ausJson(json, gelesen));
        CHECK(gelesen.muster.front().streuung);
        const QJsonObject ohne = alsJson(loop).value(QStringLiteral("patterns")).toArray().first().toObject();
        CHECK(ohne.contains(QStringLiteral("spread")));
        CHECK_FALSE(ohne.value(QStringLiteral("spread")).toBool());
        QJsonObject alt = json;
        QJsonArray muster2 = alt.value(QStringLiteral("patterns")).toArray();
        QJsonObject m0 = muster2.first().toObject();
        m0.remove(QStringLiteral("spread"));
        muster2[0] = m0;
        alt[QStringLiteral("patterns")] = muster2;
        Loop ohneFeld;
        REQUIRE(ausJson(alt, ohneFeld));
        CHECK_FALSE(ohneFeld.muster.front().streuung);
    }

    // die Planung ueber die Auskunft: beide Kanaele spielen, ihre Klaenge unterscheiden sich
    const InstrumentVon von = [&](const QString&) { return a; };
    const QStringList namen = an.klangNamen(von);
    std::size_t mitLippe = 0;
    for (const QString& n : namen) mitLippe += n.contains(QStringLiteral(":klip=")) ? 1 : 0;
    CHECK(mitLippe >= 14);
}

TEST_CASE("Loop Blech 34m-10f-5 Messfall: Versatz auf lip gegen die gespielte Tonhoehe, zwei Kanaele (LUMIVIZ_STREUUNG_MESSUNG=<datei.md>)")
{
    // Messfall, ohne Variable nur eine Meldung. Teil A: je Instrument und Taste der Kern allein (ohne Saat, 3 s gehalten, mf
    // = Stufe −9 dB und ff = 0), die Linie lip fest auf 0, +SD, −SD (SD nach dem Teilton, `streuungCent`); gemessen der
    // Grundton am Ende (`grundtonAmEnde`). Teil B: zwei Kanaele mit demselben Muster der Trompete (acht Noten zu 1 s, mf) ueber
    // Planung und Rechenkern, jeder allein gerechnet, mit und ohne *Spread*; je Note der Grundton in 0,56–0,9 s.
    const QString ziel = qEnvironmentVariable("LUMIVIZ_STREUUNG_MESSUNG");
    if (ziel.isEmpty())
    {
        MESSAGE("LUMIVIZ_STREUUNG_MESSUNG nicht gesetzt — keine Messung");
        return;
    }
    const auto cent = [](double a, double b) { return 1200.0 * std::log2(a / b); };
    // die Tonhoehe nahe am Ziel (`tonhoeheNahe`, ST1-2 a): `grundtonAmEnde` sprang im ersten Lauf S282 an tiefen Toenen auf
    // Oktaven und Obertoene
    const auto tonNahe = [](const std::vector<double>& x, double ziel, double dauerS) { return lumi::measure::pitchNear(x, ziel, dauerS); };
    std::ostringstream md;
    md.setf(std::ios::fixed);
    md.precision(1);
    md << "# Messfall 34m-10f-5: Streuung der Intonation (ST1 a, ST1-1 a, ST1-2 a)\n\n"
          "> **Sitzung:** LumiViz S282, 2026-12-17 (Anlass: der Teilplan 34m-10f-5, dann der Entscheid ST1-2)  \n"
          "> **Rechenweg:** `LumiViz.IntegrationTests` (Release-clang), Fall „Loop Blech 34m-10f-5 Messfall“ mit\n"
          "> `LUMIVIZ_STREUUNG_MESSUNG=<datei.md>`; die Instrumente aus `asset/loop/instruments`, die Tonhoehe mit `tonhoeheNahe`\n"
          "> (`InstrumentMeasure/BlechMessung`). Die Datei schreibt der Fall bei jedem Lauf neu.\n\n";
    md << "## A. Versatz auf *lip* gegen die gespielte Tonhoehe (Kern allein, ohne Saat)\n\n";
    md << "| Instrument | Taste | Teilton | SD (Cent) | Staerke | Ton bei 0 (Cent zum Ziel) | +SD | −SD | Anteil (+SD − −SD) / 2 SD "
          "| gespielte SD wie gebaut | noetige SD auf lip | Anteil auf pitch | gespielte SD auf pitch | SD auf lip nach ST1-2 a "
          "| gespielte SD nach ST1-2 a |\n";
    md << "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|\n";
    for (const std::string& name : mitgeliefert())
    {
        const Instrument inst = blechAusDatei(name);
        const brass::BrassPerformance s = brass::performanceFrom(inst.schichten.front().kernWerte);
        const auto lang = static_cast<std::int64_t>(3.0 * kRate);
        std::vector<double> anteile, gespielt, noetig, pitchAnteile, gespieltPitch, gespieltA, verhaeltnisA;
        int k = 0;
        for (const core_models::PlayableKey& t : kernSpielbareTasten(inst))
        {
            if (k++ % 3 != 0 && t.note != s.noteMax) continue;
            const double sd = brass::spreadCent(s, t.note);
            for (const auto& [staerke, stufe] : {std::pair<const char*, int>{"mf", -9}, {"ff", 0}})
            {
                const auto grundton = [&](double lippe, std::string_view spurName = brass::kLaneLip) {
                    core_models::ToneJob a = core_models::singleNote(t.note, brass::targetToneHz(s, t.note), stufe, lang, lang, kRate);
                    if (lippe != 0.0) a.lanes = {core_models::Lane{std::string(spurName), {{0, lippe}}}};
                    brass::BrassInner innen;
                    std::vector<float> ton;
                    brass::computeBrassTone(s, brass::strokeFrom(a, s), ton, lang, &innen);
                    return tonNahe(innen.sum, brass::targetToneHz(s, t.note), 1.0);
                };
                const double f0 = grundton(0.0), fp = grundton(sd), fm = grundton(-sd);
                md << "| " << name << " | " << t.note << " | " << brass::partialAt(s, t.note) << " | " << sd << " | " << staerke << " | ";
                if (f0 <= 0.0 || fp <= 0.0 || fm <= 0.0)
                {
                    md << "kein Ton | | | | | | | | | |\n";
                    continue;
                }
                const double z = brass::targetToneHz(s, t.note);
                const double anteil = (cent(fp, z) - cent(fm, z)) / (2.0 * sd);
                anteile.push_back(anteil);
                gespielt.push_back(anteil * sd);
                noetig.push_back(anteil > 1e-3 ? sd / anteil : 1e9);
                // Option b: derselbe Versatz auf pitch (Lippe und Zug)
                const double gp = grundton(sd, core_models::lane::kPitch), gm = grundton(-sd, core_models::lane::kPitch);
                const double anteilPitch = gp > 0.0 && gm > 0.0 ? (cent(gp, z) - cent(gm, z)) / (2.0 * sd) : 0.0;
                pitchAnteile.push_back(anteilPitch);
                gespieltPitch.push_back(anteilPitch * sd);
                // ST1-2 a: mit dem gestimmten Anteil — die SD auf lip ist streuungAufLippe; gemessen, was bei ±dieser SD gespielt
                // ankommt (nicht hochgerechnet: der Kern ist an manchen Tasten nicht linear)
                const double aufLippe = brass::spreadOnLip(s, t.note);
                const double ap = grundton(aufLippe), am = grundton(-aufLippe);
                const double mitAnteil = ap > 0.0 && am > 0.0 ? 0.5 * (cent(ap, z) - cent(am, z)) : 0.0;
                gespieltA.push_back(mitAnteil);
                verhaeltnisA.push_back(mitAnteil / sd);
                md << cent(f0, z) << " | " << cent(fp, f0) << " | " << cent(fm, f0) << " | ";
                md.precision(2);
                md << anteil << " | " << anteil * sd << " | " << (anteil > 1e-3 ? sd / anteil : 1e9) << " | " << anteilPitch << " | "
                   << anteilPitch * sd << " | " << brass::spreadOnLip(s, t.note) << " | " << mitAnteil << " |\n";
                md.precision(1);
            }
        }
        std::sort(anteile.begin(), anteile.end());
        std::sort(noetig.begin(), noetig.end());
        if (!anteile.empty())
        {
            const auto ueber = static_cast<long>(std::count_if(noetig.begin(), noetig.end(), [](double v) { return v > 50.0; }));
            double q = 0.0, qp = 0.0;
            for (const double g : gespielt) q += g * g;
            for (const double g : gespieltPitch) qp += g * g;
            std::sort(pitchAnteile.begin(), pitchAnteile.end());
            md.precision(2);
            md << "| **" << name << "** | | | | | | | | Median " << anteile[anteile.size() / 2] << ", kleinster " << anteile.front()
               << ", groesster " << anteile.back() << " | RMS " << std::sqrt(q / static_cast<double>(gespielt.size())) << " | groesste "
               << noetig.back() << ", ueber 50 Cent: " << ueber << " von " << noetig.size() << " | Median "
               << pitchAnteile[pitchAnteile.size() / 2] << ", kleinster " << pitchAnteile.front() << ", groesster " << pitchAnteile.back()
               << " | RMS " << std::sqrt(qp / static_cast<double>(gespieltPitch.size())) << " | | ";
            std::sort(verhaeltnisA.begin(), verhaeltnisA.end());
            const auto treffer = std::count_if(verhaeltnisA.begin(), verhaeltnisA.end(), [](double v) { return v > 0.8 && v < 1.25; });
            md << "gespielt / Ziel: Median " << verhaeltnisA[verhaeltnisA.size() / 2] << ", kleinster " << verhaeltnisA.front()
               << ", groesster " << verhaeltnisA.back() << ", in 0,8 … 1,25: " << treffer << " von " << verhaeltnisA.size() << " |\n";
            md.precision(1);
        }
    }
    md << "\nGespielte SD (Option „Lippe wie gebaut“) = Anteil × SD; noetige SD auf *lip* (Option „auf den gespielten Ton "
          "gestimmt“) = SD / Anteil; Option „auf *pitch*“ (Lippe und Zug): derselbe Versatz auf die Spur Pitch, gespielte SD = "
          "Anteil auf pitch × SD.\n";

    md << "\n## B. Zwei Kanaele mit demselben Muster der Trompete (Planung und Rechenkern)\n\n";
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Zwei");
    m.takte = 2;
    m.instrument = QStringLiteral("trumpet");
    const int tasten[8] = {58, 62, 66, 70, 74, 78, 65, 72};
    for (int i = 0; i < 8; ++i) m.noten.push_back(Note{i * 4, 4, tasten[i], 0.5754});
    const auto kanal = [&](bool spread, int kennung) {
        Loop loop;
        loop.bpm = 60.0;
        loop.schritteJeSchlag = 4;
        loop.muster = {m};
        loop.muster[0].streuung = spread;
        loop.kanaele = {{QStringLiteral("K"), true, {{m.name, 0, 1}}}};
        loop.kanaele[0].kennung = kennung;
        loop.richte();
        const Ablauf ablauf = plane(loop, kRate, instrumentAuskunft());
        const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
        std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
        rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
        std::vector<double> hz;
        for (int i = 0; i < 8; ++i)
        {
            const auto von = static_cast<std::size_t>((i + 0.2) * kRate), bis = static_cast<std::size_t>((i + 0.9) * kRate);
            std::vector<double> x;
            for (std::size_t f = von; f < bis && 2 * f < aus.size(); ++f) x.push_back(aus[2 * f]);
            hz.push_back(tonNahe(x, 440.0 * std::exp2((tasten[i] - 69) / 12.0), 0.5));
        }
        return hz;
    };
    const auto sdVon = [](const std::vector<double>& d) {
        double s = 0.0, q = 0.0;
        for (const double x : d) s += x, q += x * x;
        const double n = static_cast<double>(d.size());
        return std::sqrt(std::max(0.0, q / n - (s / n) * (s / n)));
    };
    md << "| Note | Taste | ohne *Spread* K2 − K1 (Cent) | mit *Spread* K2 − K1 (Cent) | geplant lip K2 − K1 (Cent) |\n|---|---|---|---|---|\n";
    const std::vector<double> ohne1 = kanal(false, 1), ohne2 = kanal(false, 2), mit1 = kanal(true, 1), mit2 = kanal(true, 2);
    const InstrumentAuskunft a = auskunftVon(blechAusDatei("trumpet"));
    std::vector<double> dOhne, dMit;
    for (int i = 0; i < 8; ++i)
    {
        const double sd = (*a.streuung->gesetz)(tasten[i]);
        const double geplant = intonationImClip(sd, saatGrund(2, 0), 0, static_cast<std::size_t>(i)) -
                               intonationImClip(sd, saatGrund(1, 0), 0, static_cast<std::size_t>(i));
        const bool alle = ohne1[i] > 0 && ohne2[i] > 0 && mit1[i] > 0 && mit2[i] > 0;
        md << "| " << i + 1 << " | " << tasten[i] << " | ";
        if (!alle)
        {
            md << "kein Ton | | " << geplant << " |\n";
            continue;
        }
        dOhne.push_back(cent(ohne2[i], ohne1[i]));
        dMit.push_back(cent(mit2[i], mit1[i]));
        md << dOhne.back() << " | " << dMit.back() << " | " << geplant << " |\n";
    }
    md.precision(2);
    md << "\nSD des Abstands K2 − K1 ueber die Noten: ohne *Spread* " << sdVon(dOhne) << " Cent, mit *Spread* " << sdVon(dMit)
       << " Cent.\n";
    std::ofstream f(ziel.toStdString());
    REQUIRE(f.good());
    f << md.str();
    MESSAGE(md.str());
    REQUIRE(dMit.size() >= 6);
    CHECK(sdVon(dMit) > 2.0 * sdVon(dOhne));  // zwei Kanaele mit demselben Muster messbar verschieden
}

TEST_CASE("Loop Blech 34m-10g-3 Messfall: Toene der Stuecke, die von ihrer Taste kippen (LUMIVIZ_KIPPER_MESSUNG=<datei.md>)")
{
    // Werkzeug (S293): je Stueck des Blechs jeder geplante Ton (mit Streuung, Schwankung, Spuren) allein gerechnet; gekippt ist er,
    // wenn sein Grundton ueber 40–100 % der Dauer mehr als 60 Cent neben der Taste liegt. Spur Pitch, Bend und Noten unter
    // 120 ms zaehlen nicht. Seit S297 (34m-10h-5) auch die gebundenen: eine Kette wird als ein Ton gerechnet, jede ihrer Noten
    // an ihrem Abschnitt gemessen (nicht die vor einem Slide, die schon gleitet). LUMIVIZ_KIPPER_NUR=<teil des Namens>.
    const QString ziel = qEnvironmentVariable("LUMIVIZ_KIPPER_MESSUNG");
    if (ziel.isEmpty())
    {
        MESSAGE("LUMIVIZ_KIPPER_MESSUNG nicht gesetzt — keine Messung");
        return;
    }
    const QString nur = qEnvironmentVariable("LUMIVIZ_KIPPER_NUR");
    std::ostringstream md;
    md << "# Messfall 34m-10g-3: Toene, die von ihrer Taste kippen\n\n| Stueck | Instrument | Noten | gemessen | davon gebunden | gekippt | welche (Taste: Cent, lip) "
          "|\n|---|---|---|---|---|---|---|\n";
    for (const char* stueck : {"alphorn_breath_demo", "brass_demo", "full/kuehreihen_appenzeller_demo", "full/guilmant_morceau_op88_demo",
                               "full/arban_fantaisie_brillante_demo"})
    {
        if (!nur.isEmpty() && !QLatin1String(stueck).contains(nur)) continue;
        Loop loop;
        REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(stueck)), loop));
        const Ablauf ablauf = plane(loop, 48000, instrumentAuskunft());
        for (const std::string& n : mitgeliefert())
        {
            const Instrument inst = blechAusDatei(n);
            const brass::BrassPerformance spiel = brass::performanceFrom(inst.schichten[0].kernWerte);
            std::vector<TonAngabe> toene;
            for (const QString& name : ablauf.klangNamen)
            {
                TonAngabe t;
                if (zerlegeTon(name, t) && t.instrument == inst.name) toene.push_back(t);
            }
            if (toene.empty()) continue;
            // je Ton seine Noten: eine, in einer Kette jede ab ihrem Wechsel
            struct Abschnitt
            {
                int vonMs = 0, bisMs = 0, hoehe = 60;
                bool gebunden = false, gleitet = false;
                double cent = 1e9;
            };
            std::vector<std::vector<Abschnitt>> abschnitte(toene.size());
            std::size_t noten = 0;
            for (std::size_t i = 0; i < toene.size(); ++i)
            {
                abschnitte[i].push_back({0, toene[i].dauerMs, toene[i].hoehe});
                for (const TonWechsel& w : toene[i].verlauf)
                {
                    abschnitte[i].back().bisMs = w.ms;
                    abschnitte[i].back().gleitet = w.gleitet;
                    abschnitte[i].push_back({w.ms, toene[i].dauerMs, w.hoehe, true});
                }
                noten += abschnitte[i].size();
            }
            lumi::core_models::parallelJe(toene.size(), [&](std::size_t i) {
                const TonAngabe& t = toene[i];
                if (!t.biegung.empty() || !t.tonhoehe.empty()) return;
                const auto messbar = [](const Abschnitt& a) { return !a.gleitet && a.bisMs - a.vonMs >= 120; };
                if (std::none_of(abschnitte[i].begin(), abschnitte[i].end(), messbar)) return;
                const std::vector<float> d = rendereTon(inst, t, 48000).daten;
                for (Abschnitt& a : abschnitte[i])
                {
                    if (!messbar(a)) continue;
                    const auto von = static_cast<std::size_t>(a.vonMs) * 48;
                    const auto bis = std::min(d.size() / 2, static_cast<std::size_t>(a.bisMs) * 48);
                    if (bis <= von) continue;
                    std::vector<double> x;
                    for (std::size_t f = von + 2 * (bis - von) / 5; f < bis; ++f) x.push_back(d[2 * f]);
                    const double soll = brass::targetToneHz(spiel, a.hoehe);
                    const double hz = lumi::measure::pitchNear(x, soll, static_cast<double>(x.size()) / 48000.0);
                    if (hz > 0.0) a.cent = 1200.0 * std::log2(hz / soll);
                }
            });
            std::size_t gemessen = 0, gebunden = 0, gekippt = 0;
            std::ostringstream wer;
            for (std::size_t i = 0; i < toene.size(); ++i)
            for (const Abschnitt& a : abschnitte[i])
            {
                if (a.cent > 1e8) continue;
                ++gemessen;
                if (a.gebunden) ++gebunden;
                if (std::abs(a.cent) <= 60.0) continue;
                ++gekippt;
                double lip = 0.0;
                for (const SchalterVerlauf& s : toene[i].schalterVerlauf)
                    if (s.name == QString::fromUtf8(brass::kLaneLip.data(), static_cast<qsizetype>(brass::kLaneLip.size())) && !s.punkte.empty())
                        lip = s.punkte.front().wert;
                for (const KernSpurWert& s : toene[i].kernSpuren)
                    if (s.name == QString::fromUtf8(brass::kLaneLip.data(), static_cast<qsizetype>(brass::kLaneLip.size()))) lip = s.wert;
                wer << " " << a.hoehe << (a.gebunden ? " (gebunden)" : "") << ": " << std::lround(a.cent) << ", " << std::lround(lip) << ";";
            }
            md << "| " << stueck << " | " << n << " | " << noten << " | " << gemessen << " | " << gebunden << " | " << gekippt << " |" << wer.str() << " |\n";
            MESSAGE(std::string(stueck) << " " << n << ": " << gekippt << " von " << gemessen << " Noten (" << gebunden << " gebunden) gekippt:" << wer.str());
        }
    }
    std::ofstream f(ziel.toStdString());
    REQUIRE(f.good());
    f << md.str();
}

TEST_CASE("Loop Blech 34m-10f-7 SB1-1 a: ein Schub auf der Linie breath ueber 1 zehrt die Lunge schneller")
{
    Loop loop;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    const Muster* m = loop.findeMuster(name);
    REQUIRE(m != nullptr);
    REQUIRE(m->lunge.an);
    const InstrumentAuskunft a = instrumentAuskunft()(m->instrument);
    REQUIRE(a.fluss);
    const LoopClip clip(name, 0, 1);
    const auto verbraucht = [&](double atem) {
        Muster x = *m;
        x.zeitspuren.linien = {LinienSpur{QStringLiteral("breath"), {{0.0, atem}}}};
        const std::vector<LungenStand> st = lungenStaendeImClip(loop, x, clip, a);
        REQUIRE_FALSE(st.empty());
        return st.front().vorher - st.front().nachher;  // die erste Note
    };
    const double eins = verbraucht(1.0);
    const double schub = verbraucht(1.5);
    MESSAGE("erste Note: " << eins << " l mit breath 1, " << schub << " l mit breath 1,5");
    CHECK(schub > eins);
    // die App klemmt die Linie nach dem Bereich des Kerns (0 … 2): 3 zehrt wie 2
    CHECK(verbraucht(3.0) == doctest::Approx(verbraucht(2.0)));
}

TEST_CASE("Loop Blech 34m-10f-8 EA1 a: Atemzeichen mit Menge, die Fuellung als Rampe ueber die Dauer, Datei als Tripel")
{
    Loop loop;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    const Muster* m = loop.findeMuster(name);
    REQUIRE(m != nullptr);
    REQUIRE(m->lunge.an);
    REQUIRE(m->zeitspuren.atem.size() >= 1);  // bis S295 zwei; mit der Expression nach XB1 a genuegt eines
    for (const Atemzeichen& a : m->zeitspuren.atem) CHECK(a.menge == 1.0);  // die Datei atmet ganz
    const InstrumentAuskunft a = instrumentAuskunft()(m->instrument);
    REQUIRE(a.fluss);
    const LoopClip clip = loop.kanaele.front().clips.front();  // mit seiner Expression: ohne sie ist der Vorrat am Zeichen leer
    REQUIRE(clip.muster == name);
    const double voll = m->lunge.vorratL;
    const std::vector<LungenStand> ganz = lungenStaendeImClip(loop, *m, clip, a);
    REQUIRE(ganz.size() == m->noten.size());

    // mit 100 % fuellt jedes Zeichen ganz (wie Fassung 22); die Rampe liegt vor dem Anschlag, hoechstens so lang wie der Atem,
    // nicht vor dem Ende der Note davor; eine Luecke ohne Zeichen springt am Anschlag
    int rampen = 0;
    for (std::size_t k = 1; k < ganz.size(); ++k)
    {
        const LungenStand& s = ganz[k];
        CAPTURE(k);
        CHECK(s.einVonMs <= s.einBisMs);
        CHECK(s.einBisMs <= s.anschlagMs + 1e-9);
        if (!s.eingeatmet) continue;
        CHECK(s.vorher == voll);
        if (s.einBisMs > s.einVonMs)
        {
            ++rampen;
            CHECK(s.einBisMs - s.einVonMs <= 1000.0 * kAtemDauerMaxS);
            CHECK(s.einVonMs >= ganz[k - 1].anschlagMs + ganz[k - 1].endeMs - 1e-6);
        }
        else
            CHECK((s.einBisMs == s.anschlagMs || s.einBisMs < s.anschlagMs));
    }
    MESSAGE("Rampen an Atemzeichen in Alphorn 1: " << rampen);
    CHECK(rampen >= 1);

    // mit 40 %: an jedem Zeichen der Vorrat davor plus 40 % des vollen, hoechstens voll
    Muster halb = *m;
    for (Atemzeichen& z : halb.zeitspuren.atem) z.menge = 0.4;
    const std::vector<LungenStand> teil = lungenStaendeImClip(loop, halb, clip, a);
    REQUIRE(teil.size() == ganz.size());
    int geprueft = 0;
    for (std::size_t k = 1; k < teil.size(); ++k)
    {
        if (!teil[k].eingeatmet || teil[k].einBisMs <= teil[k].einVonMs || teil[k - 1].nachher <= 0.0) continue;
        CAPTURE(k);
        CHECK(teil[k].vorher == doctest::Approx(std::min(voll, teil[k - 1].nachher + 0.4 * voll)).epsilon(1e-12));
        ++geprueft;
    }
    CHECK(geprueft >= 1);
    double weniger = 0.0;
    for (std::size_t k = 0; k < teil.size(); ++k) weniger += ganz[k].vorher - teil[k].vorher;
    CHECK(weniger > 0.0);

    // die Datei: ein Tripel [Schritt, Dauer, Menge]; ein Paar (Fassung 22) atmet ganz; Grenzen beim Richten
    Zeitspuren z;
    z.atem = {{4.0, 0.3, 0.4}};
    const QJsonObject o = zeitspurenAlsJson(z);
    REQUIRE(o.value(QStringLiteral("breaths")).toArray().size() == 1);
    CHECK(o.value(QStringLiteral("breaths")).toArray()[0].toArray().size() == 3);
    CHECK(zeitspurenAusJson(o).atem == z.atem);
    QJsonObject paar;
    QJsonArray paare;  // verschachtelt mit append: QJsonArray{QJsonArray{…}} liest MSVC als Kopie
    paare.append(QJsonArray{8.0, 0.5});
    paar[QStringLiteral("breaths")] = paare;
    REQUIRE(zeitspurenAusJson(paar).atem.size() == 1);
    CHECK(zeitspurenAusJson(paar).atem[0].menge == 1.0);
    std::vector<Atemzeichen> roh = {{2.0, 0.3, 0.0}, {6.0, 0.3, 3.0}};
    richteAtem(roh, 16.0);
    REQUIRE(roh.size() == 2);
    CHECK(roh[0].menge == kAtemMengeMin);
    CHECK(roh[1].menge == 1.0);
}

TEST_CASE("Loop Blech 34m-10f-6b: die Spur Breath marks im Instrument-Editor nach der Skizze AZ1-S a — ueber den Editor "
          "(LUMIVIZ_EDITOR_BREATH_MARKS_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    Loop loop;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_breath_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    // eigene Zeichen: die der Datei setzt "Breathe from notes" seit 34m-10h-3 anders (nicht in eine Bindung)
    for (Muster& x : loop.muster)
        if (x.name == name) x.zeitspuren.atem = {{28.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}};
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, name));
    NotenRaster* raster = editor.raster();
    raster->resize(NotenRaster::kTastenBreite + 130 * NotenRaster::kSchrittBreite, 700);
    const auto atem = [&]() -> const std::vector<Atemzeichen>& { return loop.findeMuster(name)->zeitspuren.atem; };
    const auto maus = [&](QEvent::Type art, QPoint ort, Qt::MouseButtons gedrueckt) {
        const Qt::MouseButton knopf = art == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
        QMouseEvent e(art, QPointF(ort), QPointF(raster->mapToGlobal(ort)), knopf, gedrueckt, Qt::NoModifier);
        QCoreApplication::sendEvent(raster, &e);
    };

    // die Spur steht zwischen Tab und Noten, nur weil das Alphorn atmet
    REQUIRE(raster->atmet());
    CHECK(raster->atemHoehe() == NotenRaster::kAtemHoehe);
    CHECK(raster->rasterOben() == raster->atemOben() + NotenRaster::kAtemHoehe);
    REQUIRE(atem() == std::vector<Atemzeichen>{{28.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}});
    const int y = raster->atemOben() + NotenRaster::kAtemHoehe / 2;
    CHECK(raster->atemZeichenBei(QPoint(raster->xVonStelle(28.0) + 2, y)) == 0);
    CHECK(raster->atemZeichenBei(QPoint(raster->xVonStelle(28.0) + 2, raster->rasterOben() + 3)) == -1);
    CHECK(raster->spurGeste(QPoint(raster->xVonStelle(28.0), y)).startsWith(QStringLiteral("Drag: move the breath mark")));

    // der gekuerzte Teil: eine Note, die bis in den Atem vor 28 klingt, endet um 0,3 s davor (66 bpm, 4 Schritte je Schlag)
    const Muster& m = *loop.findeMuster(name);
    const double atemSchritte = 0.3 * 66.0 / 60.0 * 4.0;
    int gekuerzt = 0;
    for (int i = 0; i < static_cast<int>(m.noten.size()); ++i)
    {
        const Note& n = m.noten[static_cast<std::size_t>(i)];
        const double ende = notenAnfang(n) + notenDauer(n);
        const double mitAtem = raster->atemEndeVon(i);
        CHECK(mitAtem <= ende);
        if (mitAtem < ende - 1e-9)
        {
            ++gekuerzt;
            // es endet vor einem der Zeichen um die Dauer des Atems (oder am Ende des Durchlaufs vor dem Zeichen bei 0)
            const bool passt = std::any_of(atem().begin(), atem().end(), [&](const Atemzeichen& a) {
                return std::abs(mitAtem - (a.stelle - atemSchritte)) < 1e-6;
            });
            CHECK(passt);
        }
    }
    MESSAGE("gekuerzte Noten in Alphorn 1: " << gekuerzt);
    CHECK(gekuerzt >= 1);

    // Klick an einer freien Stelle: ein Zeichen mit 0,3 s; Ziehen verschiebt es; je ein Schritt
    const QPoint frei(raster->xVonStelle(40.0) + 1, y);
    maus(QEvent::MouseButtonPress, frei, Qt::LeftButton);
    maus(QEvent::MouseButtonRelease, frei, Qt::NoButton);
    REQUIRE(gemeldet == QStringList{QStringLiteral("Add breath mark")});
    CHECK(atem() == std::vector<Atemzeichen>{{28.0, 0.3}, {40.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}});
    maus(QEvent::MouseButtonPress, frei, Qt::LeftButton);
    maus(QEvent::MouseMove, QPoint(raster->xVonStelle(44.0) + 1, y), Qt::LeftButton);
    maus(QEvent::MouseButtonRelease, QPoint(raster->xVonStelle(44.0) + 1, y), Qt::NoButton);
    REQUIRE(gemeldet.size() == 2);
    CHECK(gemeldet.back() == QStringLiteral("Move breath mark"));
    CHECK(atem()[1].stelle == 44.0);
    // greifen ohne ziehen aendert nichts; auf ein anderes Zeichen zieht man nicht
    maus(QEvent::MouseButtonPress, QPoint(raster->xVonStelle(44.0), y), Qt::LeftButton);
    maus(QEvent::MouseMove, QPoint(raster->xVonStelle(64.0), y), Qt::LeftButton);
    maus(QEvent::MouseButtonRelease, QPoint(raster->xVonStelle(64.0), y), Qt::NoButton);
    CHECK(gemeldet.size() == 2);

    // Doppelklick: Dauer und Menge (34m-10f-8, EA1 a) in einem Dialog, ein Schritt
    QString titel;
    lumi::ui::setzeDialogBeobachterFuerTests([&](QDialog& d) {
        auto* dauer = d.findChild<QDoubleSpinBox*>(QStringLiteral("breathDuration"));
        auto* menge = d.findChild<QSpinBox*>(QStringLiteral("breathAmount"));
        REQUIRE(dauer != nullptr);
        REQUIRE(menge != nullptr);
        titel = d.windowTitle();
        CHECK(dauer->value() == doctest::Approx(0.3));
        CHECK(menge->value() == 100);
        CHECK(menge->minimum() == 5);
        dauer->setValue(0.5);
        menge->setValue(40);
        return static_cast<int>(QDialog::Accepted);
    });
    maus(QEvent::MouseButtonDblClick, QPoint(raster->xVonStelle(44.0), y), Qt::LeftButton);
    lumi::ui::setzeDialogBeobachterFuerTests({});
    CHECK(titel == QStringLiteral("Breath mark"));
    REQUIRE(gemeldet.size() == 3);
    CHECK(gemeldet.back() == QStringLiteral("Breath mark 0.5 s, 40 %"));
    CHECK(atem()[1].dauer == doctest::Approx(0.5));
    CHECK(atem()[1].menge == doctest::Approx(0.4));
    // nur die Dauer: die Menge bleibt
    CHECK(raster->setzeAtemDauer(1, 0.6));
    CHECK(atem()[1].menge == doctest::Approx(0.4));
    CHECK(gemeldet.back() == QStringLiteral("Breath mark 0.6 s, 40 %"));
    CHECK_FALSE(raster->setzeAtemZeichen(1, 0.6, 0.4));
    REQUIRE(gemeldet.size() == 4);

    // Rechtsklick loescht; an einer freien Stelle der Spur geschieht nichts
    const QPoint aufZeichen(raster->xVonStelle(44.0), y);
    QContextMenuEvent rechts(QContextMenuEvent::Mouse, aufZeichen, raster->mapToGlobal(aufZeichen));
    QCoreApplication::sendEvent(raster, &rechts);
    REQUIRE(gemeldet.size() == 5);
    CHECK(gemeldet.back() == QStringLiteral("Delete breath mark"));
    CHECK(atem() == std::vector<Atemzeichen>{{28.0, 0.3}, {64.0, 0.3}, {96.0, 0.3}});
    const QPoint leer(raster->xVonStelle(50.0), y);
    QContextMenuEvent rechtsLeer(QContextMenuEvent::Mouse, leer, raster->mapToGlobal(leer));
    QCoreApplication::sendEvent(raster, &rechtsLeer);
    CHECK(gemeldet.size() == 5);

    // ein Instrument, das nicht atmet: keine Spur, die Noten beginnen direkt unter den Tab-Linien
    Loop klavier;
    Muster k;
    k.art = MusterArt::Instrument;
    k.name = QStringLiteral("Piano");
    k.takte = 1;
    k.instrument = QStringLiteral("grand_piano");
    k.noten = {Note{0, 4, 60}};
    klavier.muster = {k};
    klavier.kanaele = {{k.name, true, {{k.name, 0, 1}}}};
    klavier.richte();
    InstrumentEditor ohneAtem;
    REQUIRE(ohneAtem.zeige(klavier, k.name));
    CHECK_FALSE(ohneAtem.raster()->atmet());
    CHECK(ohneAtem.raster()->rasterOben() == ohneAtem.raster()->atemOben());

    if (const char* bild = std::getenv("LUMIVIZ_EDITOR_BREATH_MARKS_BILD"))
    {
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.zeige(loop, name));
        gezeigt.warteAufAtem();
        gezeigt.resize(1300, 760);
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.show();  // erst gezeigt hat das Raster seine Groesse, dann sitzt der Ausschnitt
        QCoreApplication::processEvents();
        gezeigt.raster()->zeigeHoehe(64);
        gezeigt.raster()->setRollen(16 * NotenRaster::kSchrittBreite, gezeigt.raster()->rollY());
        CHECK(gezeigt.grab().save(QString::fromLocal8Bit(bild)));
        MESSAGE("Bild: " << bild);
    }
}

TEST_CASE("Loop Blech 34m-10f-6c: die Spur Lungs im Instrument-Editor nach der Skizze AZ1-S a — ueber den Editor "
          "(LUMIVIZ_EDITOR_LUNGS_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // die Alphorn-Demo mit Lunge an, aber ohne Atemzeichen: zwei Stellen mit leerem Vorrat (6a)
    Loop loop;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_demo.lvloop"), loop));
    const QString name = QStringLiteral("Alphorn 1");
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, name));
    NotenRaster* raster = editor.raster();
    raster->resize(NotenRaster::kTastenBreite + 130 * NotenRaster::kSchrittBreite, 760);

    // Lungs aus: die Spur steht da, ausgegraut, ohne Staende
    CHECK(raster->lungeHoehe() == NotenRaster::kLungeHoehe);
    CHECK(raster->lautOben() == raster->lungeOben() - NotenRaster::kLautHoehe);
    CHECK_FALSE(raster->lungenAnzeige().an);
    CHECK(raster->vorratBei(10.0) < 0.0);

    // Lungs an: nach dem Faden je Note ein Stand; der Vorrat beginnt voll und sinkt
    editor.lungeHaken()->click();
    editor.warteAufAtem();
    const Muster& m = *loop.findeMuster(name);
    const NotenRaster::LungenAnzeige& a = raster->lungenAnzeige();
    REQUIRE(a.an);
    REQUIRE(a.staende.size() == m.noten.size());
    REQUIRE(a.enden.size() == m.noten.size());
    CHECK(raster->vorratBei(0.0) == doctest::Approx(4.0));
    CHECK(raster->vorratBei(4.0) < 4.0);
    // zwei Noten werden leer (wie die Summe sagt), sie sind rot und enden frueher
    int leer = 0;
    for (int i = 0; i < static_cast<int>(m.noten.size()); ++i)
    {
        const Note& n = m.noten[static_cast<std::size_t>(i)];
        if (!raster->lungeLeerAn(i))
        {
            CHECK(raster->lungeEndeVon(i) == doctest::Approx(notenAnfang(n) + notenDauer(n)));
            continue;
        }
        ++leer;
        CHECK(raster->lungeEndeVon(i) < notenAnfang(n) + notenDauer(n));
        CHECK(raster->vorratBei(raster->lungeEndeVon(i)) == doctest::Approx(0.0).epsilon(0.02));
    }
    CHECK(leer == 2);
    CHECK(editor.atemSumme()->text().endsWith(QStringLiteral("· 2 empty")));

    // Breathe from notes…: danach wird nichts mehr leer, und an jedem Atemzeichen fuellt sich der Vorrat wieder
    REQUIRE(editor.atmeAusNoten());
    editor.warteAufAtem();
    REQUIRE(raster->lungenAnzeige().staende.size() == m.noten.size());
    for (int i = 0; i < static_cast<int>(loop.findeMuster(name)->noten.size()); ++i) CHECK_FALSE(raster->lungeLeerAn(i));
    for (const Atemzeichen& z : loop.findeMuster(name)->zeitspuren.atem)
        CHECK(raster->vorratBei(z.stelle + 0.01) > raster->vorratBei(z.stelle - 0.5));

    // Lungs aus: wieder ausgegraut
    editor.lungeHaken()->click();
    CHECK_FALSE(raster->lungenAnzeige().an);
    CHECK_FALSE(raster->lungeLeerAn(0));

    if (const char* bild = std::getenv("LUMIVIZ_EDITOR_LUNGS_BILD"))
    {
        Loop ohne;
        REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/alphorn_demo.lvloop"), ohne));
        const_cast<Muster*>(ohne.findeMuster(name))->lunge.an = true;
        InstrumentEditor gezeigt;
        REQUIRE(gezeigt.zeige(ohne, name));
        gezeigt.resize(1300, 820);
        gezeigt.setAttribute(Qt::WA_DontShowOnScreen);
        gezeigt.show();
        QCoreApplication::processEvents();
        gezeigt.warteAufAtem();
        QCoreApplication::processEvents();  // die Summe hat neuen Text: das Layout zieht nach
        gezeigt.raster()->zeigeHoehe(66);
        gezeigt.raster()->setRollen(16 * NotenRaster::kSchrittBreite, gezeigt.raster()->rollY());
        CHECK(gezeigt.grab().save(QString::fromLocal8Bit(bild)));
        MESSAGE("Bild: " << bild);
    }
}

namespace
{
// S283 (A1 a, A2 a): die Fassungen „mit Atmung und Lippe“ zweier Blech-Loops — je Muster eines Instruments, das atmet:
// Vorrat 4 l (der Massstab der Dynamik bleibt der des Stuecks, FS1-1 a), *Breathe from notes* (AZ2 a, AZ3 a), *Lungs* an,
// *Spread* an (ST1-2 a). Die Linien *breath* und *lip* bleiben leer, die Expression am Clip bleibt.
struct AtemDemo
{
    const char* vorlage;  // relativ zu asset/loop/modelled_instruments, ohne .lvloop
    const char* ziel;
    const char* titel;
    double laut;  // Lautstaerke des Loops (LV1 a); < 0 = die der Vorlage
};
// Seit 6E-1 a (S284) atmet der Kuehreihen selbst (Fall 34m-10f-6e); die eigene Fassung mit Atmung entfaellt.
constexpr AtemDemo kAtemDemos[] = {
    {"alphorn_demo", "alphorn_breath_demo", "Alphorn demo (breath and lip)", -1.0},
};

struct AtemDemoBericht
{
    int muster = 0, anLuecken = 0, inPhrasen = 0, ohneAbhilfe = 0, noten = 0, leerEndend = 0, stumm = 0;
};

Loop atemDemoAus(const AtemDemo& d, AtemDemoBericht& b)
{
    Loop loop;
    REQUIRE(ladeLoop(QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(d.vorlage)), loop));
    if (d.titel != nullptr) loop.tags.titel = QString::fromUtf8(d.titel);  // ohne Titel der des Stuecks (6e)
    if (d.laut >= 0.0) loop.laut = d.laut;
    const InstrumentVon von = instrumentAuskunft();
    for (Muster& m : loop.muster)
    {
        if (m.art != MusterArt::Instrument) continue;
        const InstrumentAuskunft a = von(m.instrument);
        if (!a.fluss) continue;
        ++b.muster;
        m.lunge.vorratL = 4.0;
        const AtemVorbelegung vb = atemAusNoten(loop, m.name, a);
        b.anLuecken += vb.anLuecken;
        b.inPhrasen += vb.inPhrasen;
        b.ohneAbhilfe += vb.ohneAbhilfe;
        m.zeitspuren.atem = vb.atem;
        m.lunge.an = true;
        m.streuung = true;
        for (const Kanal& k : loop.kanaele)
            for (const LoopClip& c : k.clips)
                if (c.muster == m.name)
                    for (const int e : lungeImClip(loop, m, c, a))
                    {
                        ++b.noten;
                        if (e == 0) ++b.stumm;
                        if (e > 0) ++b.leerEndend;
                    }
    }
    return loop;
}
}  // namespace

TEST_CASE("Loop Blech 34m-10f-6e: die ganzen Stuecke des Blechs atmen — jede Datei wie ihr Schreiber "
          "(LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN=1)")
{
    // S284 (6E-1 a, 6E-2 a): nach `make_ganze_stuecke.py` setzt dieser Schritt an jedem Muster eines Instruments, das atmet,
    // *Breathe from notes* mit 4 l, *Lungs* an und *Spread* an (wie A1 a); Titel und Lautstaerke bleiben die des
    // Python-Schreibers. Er ist ein Fixpunkt: auf die mitgelieferte Datei angewandt aendert er nichts — laeuft der
    // Python-Schreiber neu, fehlen die Zeichen, und dieser Fall wird rot, bis der Schritt wieder gelaufen ist.
    const bool schreiben = qEnvironmentVariableIsSet("LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN");
    constexpr AtemDemo kStuecke[] = {
        {"full/arban_fantaisie_brillante_demo", "full/arban_fantaisie_brillante_demo", nullptr, -1.0},
        {"full/guilmant_morceau_op88_demo", "full/guilmant_morceau_op88_demo", nullptr, -1.0},
        {"full/kuehreihen_appenzeller_demo", "full/kuehreihen_appenzeller_demo", nullptr, -1.0},
    };
    for (const AtemDemo& d : kStuecke)
    {
        const std::string ziel = d.ziel;
        CAPTURE(ziel);
        AtemDemoBericht b;
        const Loop neu = atemDemoAus(d, b);
        CHECK(b.stumm == 0);
        CHECK(b.ohneAbhilfe == 0);
        const QString pfad = QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(d.ziel));
        if (schreiben)
            REQUIRE(speichereLoop(neu, pfad));
        else
        {
            Loop durchText;
            REQUIRE(ausJson(QJsonDocument::fromJson(loopDateiText(alsJson(neu))).object(), durchText));
            Loop geliefert;
            REQUIRE(ladeLoop(pfad, geliefert));
            CHECK_MESSAGE(alsJson(durchText) == alsJson(geliefert),
                          "nach make_ganze_stuecke.py neu schreiben mit LUMIVIZ_BLECH_GANZE_ATEM_SCHREIBEN=1");
            for (const Muster& m : geliefert.muster)
                if (m.art == MusterArt::Instrument && instrumentAuskunft()(m.instrument).fluss)
                {
                    CHECK(m.lunge.an);
                    CHECK(m.streuung);
                    CHECK_FALSE(m.zeitspuren.atem.empty());
                }
        }
        double groessteL = 0.0;
        int phrasen = 0;
        const InstrumentVon von = instrumentAuskunft();
        for (const Muster& m : neu.muster)
        {
            const InstrumentAuskunft a = von(m.instrument);
            if (m.art != MusterArt::Instrument || !a.fluss) continue;
            for (const Kanal& k : neu.kanaele)
                for (const LoopClip& c : k.clips)
                    if (c.muster == m.name)
                    {
                        double seit = 0.0;
                        for (const LungenStand& s : lungenStaendeImClip(neu, m, c, a))
                        {
                            if (s.eingeatmet)
                            {
                                ++phrasen;
                                seit = 0.0;
                            }
                            seit += s.vorher - s.nachher;
                            groessteL = std::max(groessteL, seit);
                        }
                    }
        }
        MESSAGE(std::string(d.vorlage) << ": " << b.muster << " Muster, Zeichen an Luecken " << b.anLuecken << ", in Phrasen " << b.inPhrasen
                          << ", ohne Abhilfe " << b.ohneAbhilfe << "; " << b.noten << " Noten, leer endend " << b.leerEndend << ", stumm "
                          << b.stumm << "; " << phrasen << " Mal Einatmen, groesste Phrase " << groessteL << " l");
        CHECK(b.muster > 0);
    }
}

// Der Kuehreihen mit Atmung als eigene Datei entfaellt mit 6E-1 a (S284): das Stueck selbst atmet.

TEST_CASE("Loop Blech S283 Atem-Demos: alphorn_breath_demo wie ihr Schreiber "
          "(LUMIVIZ_BLECH_ATEM_DEMOS_SCHREIBEN=1)")
{
    const bool schreiben = qEnvironmentVariableIsSet("LUMIVIZ_BLECH_ATEM_DEMOS_SCHREIBEN");
    for (const AtemDemo& d : kAtemDemos)
    {
        const std::string ziel = d.ziel;
        CAPTURE(ziel);
        AtemDemoBericht b;
        const Loop neu = atemDemoAus(d, b);
        MESSAGE(ziel << ": " << b.muster << " Muster, Zeichen an Luecken " << b.anLuecken << ", in Phrasen " << b.inPhrasen
                       << ", ohne Abhilfe " << b.ohneAbhilfe << "; " << b.noten << " Noten, leer endend " << b.leerEndend
                       << ", stumm " << b.stumm);
        CHECK(b.muster > 0);
        CHECK(b.stumm == 0);
        const QString pfad = QStringLiteral("asset/loop/modelled_instruments/%1.lvloop").arg(QLatin1String(d.ziel));
        if (schreiben)
        {
            REQUIRE(speichereLoop(neu, pfad));
            continue;
        }
        // die Datei ist die Ausgabe des Schreibers (FA1 a): einmal durch den Text, dann gegen die mitgelieferte
        Loop durchText;
        REQUIRE(ausJson(QJsonDocument::fromJson(loopDateiText(alsJson(neu))).object(), durchText));
        Loop geliefert;
        REQUIRE(ladeLoop(pfad, geliefert));
        CHECK_MESSAGE(alsJson(durchText) == alsJson(geliefert), "neu schreiben mit LUMIVIZ_BLECH_ATEM_DEMOS_SCHREIBEN=1");
    }
}

// --- 34m-10h-3 (S295): gebundene geblasene Noten in der App ---------------------------------------------------------------

namespace
{

/// Ein Loop mit einem Muster von `takte` Takten (4/4, vier Schritte je Schlag, 120 bpm: 125 ms je Schritt) und einem Clip.
Loop bindungsLoop(const QString& instrument, std::vector<Note> noten, int takte = 2)
{
    Loop loop;
    loop.bpm = 120.0;
    loop.schritteJeSchlag = 4;
    Muster m;
    m.art = MusterArt::Instrument;
    m.name = QStringLiteral("Notes");
    m.takte = takte;
    m.instrument = instrument;
    m.noten = std::move(noten);
    loop.muster = {m};
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();
    return loop;
}

Note gebundeneNote(int schritt, int laenge, int hoehe, int bits, double laut = 1.0)
{
    Note n{schritt, laenge, hoehe, laut};
    n.artikulationen = bits;
    return n;
}

/// Die Toene eines Vorkommens wie `plane` und `Loop::klangNamen`.
std::vector<TonAngabe> toeneVon(const Loop& loop, std::size_t note, const InstrumentAuskunft& a, int runde = 0)
{
    const Muster& m = loop.muster.front();
    const LoopClip& c = loop.kanaele.front().clips.front();
    return toeneImClip(loop, m, c.wiederholungen, runde, note, a, {}, c.startTakt, saatGrundVon(loop.kanaele.front(), c), lungeImClip(loop, m, c, a),
                       bindungenImMuster(loop, m, a));
}

}  // namespace

TEST_CASE("Loop Blech 34m-10h-3: welche Noten binden — Stimme, Pause, Atemzeichen, Fall, stumme Tasten (BH1 a)")
{
    const InstrumentAuskunft a = auskunftVon(diePosaune());
    CHECK(a.bindet);
    CHECK_FALSE(a.eigeneSchichten);
    CHECK(a.klingendeTasten.size() == 35);
    const auto bindungen = [&](const Loop& l) { return bindungenImMuster(l, l.muster.front(), a); };
    // ohne Bindung leer; je Art eine Bindung an die vorige
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, Note{4, 4, 60}})).empty());
    for (const int bit : {kLegato, kSlide, kWeich})
        CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, gebundeneNote(4, 4, 60, bit)})) == std::vector<int>{-1, 0});
    // Growl oder Fall allein binden nicht
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, gebundeneNote(4, 4, 60, kGrowl | kFall)})).empty());
    // eine Pause von einem Schritt bindet nicht, ein gekuerztes Ende schon (N1 a); die erste Note hat keine vorige
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {Note{0, 3, 58}, gebundeneNote(4, 4, 60, kLegato)})).empty());
    Loop gekuerzt = bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, gebundeneNote(4, 4, 60, kLegato)});
    gekuerzt.muster.front().noten[0].versatzEnde = -0.4;
    CHECK(bindungen(gekuerzt) == std::vector<int>{-1, 0});
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {gebundeneNote(0, 4, 58, kLegato)})).empty());
    // ein Atemzeichen dazwischen loest, eines danach nicht
    Loop atem = bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, gebundeneNote(4, 4, 60, kLegato), gebundeneNote(8, 4, 62, kLegato)});
    atem.muster.front().zeitspuren.atem = {Atemzeichen{4.0, 0.3}};
    CHECK(bindungen(atem) == std::vector<int>{-1, -1, 1});
    // nach einem Fall und an einer stummen Taste (37) nicht
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {gebundeneNote(0, 4, 58, kFall), gebundeneNote(4, 4, 60, kLegato)})).empty());
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 37}, gebundeneNote(4, 4, 41, kLegato)})).empty());
    // zwei Stimmen: jede fuer sich
    Loop stimmen = bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 46}, Note{0, 4, 58}, gebundeneNote(4, 4, 48, kLegato), gebundeneNote(4, 4, 60, kLegato)});
    {
        std::vector<Note>& n = stimmen.muster.front().noten;
        n[0].stimme = n[2].stimme = 1;
        n[1].stimme = n[3].stimme = 2;
    }
    CHECK(bindungen(stimmen) == std::vector<int>{-1, -1, 0, 1});
    // zwei Noten zugleich ohne Stimme: die naechste in der Tonhoehe, jede einmal
    CHECK(bindungen(bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 46}, Note{0, 4, 58}, gebundeneNote(4, 4, 48, kLegato), gebundeneNote(4, 4, 60, kLegato)})) ==
          std::vector<int>{-1, -1, 0, 1});
    // ein Instrument, dessen Kern nicht bindet, bleibt wie es war
    InstrumentAuskunft ohne = a;
    ohne.bindet = false;
    const Loop l = bindungsLoop(QStringLiteral("trombone"), {Note{0, 4, 58}, gebundeneNote(4, 4, 60, kLegato)});
    CHECK(bindungenImMuster(l, l.muster.front(), ohne).empty());
    CHECK(toeneVon(l, 1, ohne).size() == 1);
}

TEST_CASE("Loop Blech 34m-10h-3: die Kette im Ton — Verlauf, Stufe, Growl, Name, Datei (Fassung 24), Planung wie klangNamen")
{
    const InstrumentAuskunft a = auskunftVon(diePosaune());
    Loop loop = bindungsLoop(QStringLiteral("trombone"),
                             {gebundeneNote(0, 4, 58, 0, 0.8), gebundeneNote(4, 4, 62, kLegato, 0.5), gebundeneNote(8, 2, 60, kWeich | kGrowl, 1.0),
                              gebundeneNote(10, 6, 58, kSlide | kFall, 0.7), gebundeneNote(16, 4, 65, 0)});
    const std::vector<TonAngabe> kopf = toeneVon(loop, 0, a);
    REQUIRE(kopf.size() == 1);
    const TonAngabe& k = kopf.front();
    CHECK(k.hoehe == 58);
    CHECK(k.dauerMs == 2000);  // bis zum Ende der letzten gebundenen Note
    CHECK(k.artikulationen == kFall);
    CHECK(k.teil == TonTeil::Alle);
    REQUIRE(k.verlauf.size() == 3);
    CHECK(k.verlauf[0] == TonWechsel{500, 62, false, false, stufeDerNote(loop.muster.front().noten[1], true), false});
    CHECK(k.verlauf[1] == TonWechsel{1000, 60, false, true, 0, true});
    CHECK(k.verlauf[2] == TonWechsel{1250, 58, true, false, stufeDerNote(loop.muster.front().noten[3], true), false});
    for (const std::size_t i : {1u, 2u, 3u}) CHECK(toeneVon(loop, i, a).empty());  // sie klingen im Ton des Kopfes
    REQUIRE(toeneVon(loop, 4, a).size() == 1);
    CHECK(toeneVon(loop, 4, a).front().verlauf.empty());
    // der Name hin und zurueck
    const QString name = tonKlang(k);
    CHECK(name.contains(QStringLiteral(":v500l62a-6,1000w60a0g,1250g58a-3")));
    TonAngabe zurueck;
    REQUIRE(zerlegeTon(name, zurueck));
    CHECK(zurueck == k);
    // die Datei behaelt Soft tongue
    const QJsonObject json = alsJson(loop);
    CHECK(json.value(QStringLiteral("version")).toInt() == kLoopFassung);
    Loop gelesen;
    REQUIRE(ausJson(json, gelesen));
    gelesen.richte();
    CHECK(gelesen.muster.front().noten == loop.muster.front().noten);
    // die Planung nennt dieselben Klaenge wie der Loop, jeder wird angeschlagen
    const InstrumentVon von = [&](const QString&) { return a; };
    const Ablauf ablauf = plane(loop, kRate, von);
    QStringList namen = loop.klangNamen(von);
    CHECK(namen.size() == 2);
    std::size_t schlaege = 0;
    for (const Stimme& s : ablauf.stimmen) schlaege += s.schlaege.size();
    CHECK(schlaege == 2);
    CHECK(namen.contains(name));
    // eine Kette ueber 26 s setzt neu an
    std::vector<Note> lang{Note{0, 64, 58}};
    for (int i = 1; i < 5; ++i) lang.push_back(gebundeneNote(64 * i, 64, i % 2 == 0 ? 58 : 60, kLegato));
    const Loop lange = bindungsLoop(QStringLiteral("trombone"), lang, 20);  // je Note 8 s
    REQUIRE(toeneVon(lange, 0, a).size() == 1);
    CHECK(toeneVon(lange, 0, a).front().dauerMs == 24000);
    CHECK(toeneVon(lange, 2, a).empty());
    REQUIRE(toeneVon(lange, 3, a).size() == 1);
    CHECK(toeneVon(lange, 3, a).front().dauerMs == 16000);
    // klingt neben dem Kern eine Schicht, die nicht folgt, spielt sie jede Note fuer sich
    InstrumentAuskunft gemischt = a;
    gemischt.eigeneSchichten = true;
    const std::vector<TonAngabe> zwei = toeneVon(loop, 0, gemischt);
    REQUIRE(zwei.size() == 2);
    CHECK(zwei[0].teil == TonTeil::Eigen);
    CHECK(zwei[0].dauerMs == 500);
    CHECK(zwei[1].teil == TonTeil::Folgend);
    REQUIRE(toeneVon(loop, 1, gemischt).size() == 1);
    CHECK(toeneVon(loop, 1, gemischt).front().teil == TonTeil::Eigen);
}

TEST_CASE("Loop Blech 34m-10h-3: der Ton der App mit einer Kette gleicht dem Kern Abtastwert fuer Abtastwert")
{
    const Instrument& p = diePosaune();
    const Schicht& schicht = p.schichten.front();
    const InstrumentAuskunft a = auskunftVon(p);
    Loop loop = bindungsLoop(QStringLiteral("trombone"), {gebundeneNote(0, 4, 58, 0, 0.9), gebundeneNote(4, 4, 54, kLegato, 0.7), gebundeneNote(8, 4, 58, kSlide, 1.0),
                                                          gebundeneNote(12, 4, 62, kWeich, 0.8)});
    loop.muster.front().zeitspuren.linien = {LinienSpur{QStringLiteral("breath"), {{0.0, 1.0}, {14.0, 0.8}}}};
    loop.richte();
    const std::vector<TonAngabe> toene = toeneVon(loop, 0, a);
    REQUIRE(toene.size() == 1);
    TonAngabe ton = toene.front();
    const Klang klang = rendereTon(p, ton, kRate);
    REQUIRE(klang.daten.size() > 2 * 2 * static_cast<std::size_t>(kRate));
    // derselbe Auftrag von Hand
    core_models::ToneJob auftrag;
    auftrag.rate = kRate;
    auftrag.seed = ton.saat;
    auftrag.velocityLevel = ton.anschlagStufe;
    const int noten[] = {58, 54, 58, 62};
    const core_models::Slur arten[] = {core_models::Slur::New, core_models::Slur::Legato, core_models::Slur::Slide, core_models::Slur::Soft};
    for (int i = 0; i < 4; ++i)
    {
        core_models::ChainNote n;
        n.start = i * kRate / 2;
        n.end = (i + 1) * kRate / 2;
        n.note = noten[i];
        n.hz = tonHz(noten[i]);
        n.slur = arten[i];
        if (i > 0) n.velocityLevel = stufeDerNote(loop.muster.front().noten[static_cast<std::size_t>(i)], true);
        auftrag.notes.push_back(n);
    }
    REQUIRE(ton.schalterVerlauf.size() == 1);
    core_models::Lane atem{"breath", {}};
    for (const SchalterPunkt& q : ton.schalterVerlauf.front().punkte) atem.points.push_back({std::llround(q.ms * static_cast<double>(kRate) / 1000.0), q.wert});
    auftrag.lanes = {atem};
    REQUIRE(core_models::checkJob(auftrag).empty());
    const std::shared_ptr<const core_models::ToneCore> tonkern = tonkernFuer(schicht);
    REQUIRE(tonkern);
    auftrag.frames = static_cast<core_models::Frames>(klang.daten.size() / 2);
    std::vector<float> mono;
    tonkern->compute(auftrag, mono);
    // die Schicht nimmt ihren Pegel mal; sonst ist es derselbe Ton (ohne Anfang und Ende, wo die Huelle blendet)
    const std::size_t von = static_cast<std::size_t>(kRate) / 5, bis = 2 * static_cast<std::size_t>(kRate) - 100;
    double kreuz = 0.0, quadrat = 0.0, groesste = 0.0, rest = 0.0;
    for (std::size_t i = von; i < bis; ++i)
    {
        kreuz += static_cast<double>(klang.daten[2 * i]) * mono[i];
        quadrat += static_cast<double>(mono[i]) * mono[i];
    }
    const double faktor = kreuz / quadrat;
    for (std::size_t i = von; i < bis; ++i)
    {
        groesste = std::max(groesste, std::abs(static_cast<double>(klang.daten[2 * i])));
        rest = std::max(rest, std::abs(klang.daten[2 * i] - faktor * mono[i]));
    }
    MESSAGE("Faktor der Schicht " << faktor << ", groesste Abweichung " << rest / groesste << " der Spitze");
    CHECK(rest <= 1e-6 * groesste);
    // gebunden klingt anders als einzeln gestossen
    TonAngabe allein = ton;
    allein.verlauf.clear();
    CHECK(rendereTon(p, allein, kRate).daten != klang.daten);
}

TEST_CASE("Loop Blech 34m-10h-3: Lunge, Atemzeichen und Streuung ueber die Kette")
{
    const InstrumentAuskunft a = auskunftVon(diePosaune());
    REQUIRE(a.fluss);
    // sechs Noten zu je einer Sekunde, alle gebunden; ein Vorrat, der in der vierten leer wird
    std::vector<Note> noten{gebundeneNote(0, 8, 58, 0)};
    for (int i = 1; i < 6; ++i) noten.push_back(gebundeneNote(8 * i, 8, i % 2 == 0 ? 58 : 60, kLegato));
    Loop loop = bindungsLoop(QStringLiteral("trombone"), noten, 4);
    Muster& m = loop.muster.front();
    m.lunge.an = true;
    const LoopClip& clip = loop.kanaele.front().clips.front();
    m.lunge.vorratL = kLungeMaxL;
    const std::vector<LungenStand> voll = lungenStaendeImClip(loop, m, clip, a);
    REQUIRE(voll.size() == 6);
    CHECK(voll[0].eingeatmet);
    for (std::size_t i = 1; i < 6; ++i) CHECK_FALSE(voll[i].eingeatmet);
    const double jeNote = voll[0].vorher - voll[0].nachher;
    CHECK(jeNote > 0.0);
    m.lunge.vorratL = std::clamp(3.5 * jeNote, kLungeMinL, kLungeMaxL);
    const std::vector<int> enden = lungeImClip(loop, m, clip, a);
    std::size_t leer = 0;
    while (leer < enden.size() && enden[leer] < 0) ++leer;
    REQUIRE(leer < enden.size());
    REQUIRE(leer > 0);
    CHECK(enden[leer] > 0);
    for (std::size_t i = leer + 1; i < enden.size(); ++i) CHECK(enden[i] == 0);  // gebunden: kein Atem mehr
    const std::vector<TonAngabe> kopf = toeneVon(loop, 0, a);
    REQUIRE(kopf.size() == 1);
    CHECK(kopf.front().dauerMs == static_cast<int>(leer) * 1000 + enden[leer]);
    CHECK(kopf.front().verlauf.size() == leer);
    // ein Atemzeichen vor der vierten teilt die Kette und fuellt den Vorrat
    m.zeitspuren.atem = {Atemzeichen{24.0, 0.3}};
    REQUIRE(toeneVon(loop, 3, a).size() == 1);
    CHECK(toeneVon(loop, 0, a).front().verlauf.size() == 2);
    CHECK(toeneVon(loop, 0, a).front().dauerMs == 2700);  // vor dem Atem endet der Ton
    CHECK(lungenStaendeImClip(loop, m, clip, a)[3].eingeatmet);
    // eine Luecke unter einem Schritt ist keine Pause — auch im langsamen Tempo atmet dort niemand
    m.zeitspuren.atem.clear();
    m.lunge.vorratL = kLungeMaxL;
    Loop langsam = loop;
    langsam.bpm = 30.0;  // 500 ms je Schritt
    langsam.muster.front().noten[0].versatzEnde = -0.9;
    CHECK_FALSE(lungenStaendeImClip(langsam, langsam.muster.front(), clip, a)[1].eingeatmet);
    CHECK(lungenStaendeImClip(langsam, langsam.muster.front(), clip, a)[0].dauerMs == 4000.0);

    // Breathe from notes loest lieber keine Bindung: vier Paare, zwischen den Paaren eine neue Note
    std::vector<Note> paare;
    for (int i = 0; i < 8; ++i) paare.push_back(gebundeneNote(8 * i, 8, i % 2 == 0 ? 58 : 60, i % 2 == 0 ? 0 : kLegato));
    Loop phrasen = bindungsLoop(QStringLiteral("trombone"), paare, 4);
    phrasen.muster.front().lunge.vorratL = std::clamp(4.5 * jeNote, kLungeMinL, kLungeMaxL);
    const AtemVorbelegung atem = atemAusNoten(phrasen, QStringLiteral("Notes"), a);
    CHECK_FALSE(atem.atem.empty());
    for (const Atemzeichen& z : atem.atem)
    {
        CAPTURE(z.stelle);
        CHECK(static_cast<int>(z.stelle) % 16 == 0);
    }

    // Spread: je Note der Kette ihr Versatz, als Stufen auf lip — dieselben Werte wie einzeln gespielt
    m.lunge.an = false;
    m.streuung = true;
    REQUIRE(a.streuung);
    const TonAngabe mit = toeneVon(loop, 0, a).front();
    const auto lip = std::find_if(mit.schalterVerlauf.begin(), mit.schalterVerlauf.end(), [](const SchalterVerlauf& v) { return v.name == QLatin1String("lip"); });
    REQUIRE(lip != mit.schalterVerlauf.end());
    const std::uint32_t grund = saatGrundVon(loop.kanaele.front(), clip);
    for (std::size_t i = 0; i < 6; ++i)
    {
        const double soll = intonationImClip((*a.streuung->gesetz)(m.noten[i].hoehe), grund, 0, i);
        const int ms = static_cast<int>(i) * 1000;
        double ist = lip->punkte.front().wert;
        for (const SchalterPunkt& q : lip->punkte)
            if (q.ms <= ms) ist = q.wert;
        CHECK(ist == doctest::Approx(soll));
    }
    // ueber einer gezeichneten Linie kommt er dazu
    m.zeitspuren.linien = {LinienSpur{QStringLiteral("lip"), {{0.0, 0.0}, {48.0, 60.0}}}};
    const TonAngabe ueber = toeneVon(loop, 0, a).front();
    const auto linie = std::find_if(ueber.schalterVerlauf.begin(), ueber.schalterVerlauf.end(), [](const SchalterVerlauf& v) { return v.name == QLatin1String("lip"); });
    REQUIRE(linie != ueber.schalterVerlauf.end());
    double bei3 = 0.0;
    for (const SchalterPunkt& q : linie->punkte)
        if (q.ms <= 3000) bei3 = q.wert;
    CHECK(bei3 == doctest::Approx(30.0 + intonationImClip((*a.streuung->gesetz)(m.noten[3].hoehe), grund, 0, 3)));
    // der Name traegt alles
    TonAngabe zurueck;
    REQUIRE(zerlegeTon(tonKlang(ueber), zurueck));
    CHECK(tonKlang(zurueck) == tonKlang(ueber));
}

// --- S296: 34m-10h-4 (XB2 a) der Editor und der Creator, XB1 a die Expression im Ton -------------------------------------------

TEST_CASE("Loop Blech 34m-10h-4: gebundene Noten im Instrument-Editor nach der Skizze XB2 a — ueber den Editor (LUMIVIZ_EDITOR_BINDUNG_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    // G4 A4 C5 | G4 G4 F4 | E4 B4 | nach einer Pause A4 — wie die Skizze
    Loop loop = bindungsLoop(QStringLiteral("trumpet"),
                             {Note{0, 4, 67}, Note{4, 4, 69}, Note{8, 4, 72}, Note{13, 3, 67}, Note{16, 3, 67}, Note{19, 3, 65}, Note{23, 4, 64}, Note{27, 3, 71},
                              Note{32, 4, 69}, Note{36, 4, 67}},
                             3);
    const QString name = loop.muster.front().name;
    InstrumentEditor editor;
    QStringList gemeldet;
    QObject::connect(&editor, &InstrumentEditor::bearbeitet, &editor, [&](const Loop& neu, const QString& was) {
        gemeldet << was;
        loop = neu;
        editor.setLoop(loop);
    });
    REQUIRE(editor.zeige(loop, name));
    NotenRaster* raster = editor.raster();
    REQUIRE(raster->bindet());
    raster->resize(1300, 700);
    raster->zeigeHoehe(68);
    const auto artVon = [&](int schritt) {
        for (const Note& n : loop.findeMuster(name)->noten)
            if (n.schritt == schritt) return n.artikulationen;
        return -1;
    };
    const auto platzAn = [&](int schritt) {
        const std::vector<Note>& noten = raster->muster().noten;
        for (std::size_t i = 0; i < noten.size(); ++i)
            if (noten[i].schritt == schritt) return static_cast<int>(i);
        return -1;
    };
    const auto markiere = [&](std::vector<int> schritte) {
        std::vector<NotenOrt> marken;
        for (const int s : schritte) marken.push_back({s, raster->muster().noten[static_cast<std::size_t>(platzAn(s))].hoehe});
        raster->markiere(marken);
    };
    const auto rechtsklickAuf = [&](int schritt) {
        const Note& n = raster->muster().noten[static_cast<std::size_t>(platzAn(schritt))];
        const QPoint ort(raster->xVonSchritt(n.schritt) + 4, raster->yVonHoehe(n.hoehe) + 4);
        QContextMenuEvent rechts(QContextMenuEvent::Mouse, ort, raster->mapToGlobal(ort));
        QCoreApplication::sendEvent(raster, &rechts);
    };
    const auto taste = [&](int key) {
        QKeyEvent druck(QEvent::KeyPress, key, Qt::NoModifier);
        QCoreApplication::sendEvent(raster, &druck);
    };

    // das Menue: die Ueberschrift, vier Wahlen mit ihren Tasten (gestossen gilt), dann Fall, Doit, Growl; die Wahl Legato
    QStringList eintraege;
    markiere({4, 8});
    lumi::ui::setzeMenueBeobachterFuerTests([&](QMenu& menue) -> QAction* {
        for (QAction* a : menue.actions())
            if (a->isCheckable()) eintraege << a->text() + (a->isChecked() ? QStringLiteral(" [x]") : QString());
        return menue.findChild<QAction*>(QStringLiteral("instrumentBind%1").arg(kLegato));
    });
    rechtsklickAuf(4);
    CHECK(eintraege == QStringList{QStringLiteral("Tongued (not bound) [x]"), QStringLiteral("Legato"), QStringLiteral("Soft tongue"), QStringLiteral("Slide"),
                                   QStringLiteral("Fall"), QStringLiteral("Doit"), QStringLiteral("Growl")});
    CHECK(gemeldet == QStringList{QStringLiteral("Legato on")});
    CHECK(artVon(4) == kLegato);
    CHECK(artVon(8) == kLegato);
    CHECK(raster->bindungen().vorige[static_cast<std::size_t>(platzAn(8))] == platzAn(4));

    // Soft tongue und Slide ueber das Menue; eines schliesst das andere aus, Tongued nimmt alle weg
    const auto waehle = [&](int schritt, int bit) {
        markiere({schritt});
        lumi::ui::setzeMenueBeobachterFuerTests([bit](QMenu& menue) -> QAction* { return menue.findChild<QAction*>(QStringLiteral("instrumentBind%1").arg(bit)); });
        rechtsklickAuf(schritt);
    };
    waehle(16, kSlide);
    CHECK(artVon(16) == kSlide);
    waehle(16, kWeich);
    CHECK(artVon(16) == kWeich);
    waehle(16, 0);
    CHECK(artVon(16) == 0);
    CHECK(gemeldet.back() == QStringLiteral("Tongued"));
    lumi::ui::setzeMenueBeobachterFuerTests({});

    // die Tasten: T an zwei Noten, S am Slide, L schaltet an und aus
    markiere({16, 19});
    taste(Qt::Key_T);
    CHECK(artVon(16) == kWeich);
    CHECK(artVon(19) == kWeich);
    CHECK(gemeldet.back() == QStringLiteral("Soft tongue on"));
    markiere({27});
    taste(Qt::Key_S);
    CHECK(artVon(27) == kSlide);
    markiere({32});
    taste(Qt::Key_L);
    CHECK(artVon(32) == kLegato);
    taste(Qt::Key_L);
    CHECK(artVon(32) == 0);
    CHECK(gemeldet.back() == QStringLiteral("Legato off"));
    taste(Qt::Key_L);

    // was bindet und warum nicht: nach der Pause keine Bindung; Kuerzel und Tooltip
    const Bindungen b = raster->bindungen();
    CHECK(b.vorige[static_cast<std::size_t>(platzAn(32))] == -1);
    CHECK(b.hindernis[static_cast<std::size_t>(platzAn(32))] == Bindungshindernis::Pause);
    CHECK(b.hindernis[static_cast<std::size_t>(platzAn(27))] == Bindungshindernis::Keines);
    CHECK(raster->bindungsText(platzAn(32)) == QStringLiteral("Legato has no effect: there is a rest of 1 step or more before it — it starts with the tongue"));
    CHECK(raster->bindungsText(platzAn(8)) == QStringLiteral("Legato from A4: bound, without the tongue"));
    CHECK(raster->bindungsText(platzAn(0)).isEmpty());
    CHECK(NotenRaster::blechKuerzel(kLegato, true).isEmpty());
    CHECK(NotenRaster::blechKuerzel(kLegato, false) == QStringLiteral("L"));
    CHECK(NotenRaster::blechKuerzel(kWeich | kGrowl, true) == QStringLiteral("ST Gr"));
    // Atemzeichen, Fall davor, stumme Tasten, erste Note
    {
        Muster m = *loop.findeMuster(name);
        const InstrumentAuskunft a = instrumentAuskunft()(QStringLiteral("trumpet"));
        const auto grund = [&](int schritt) {
            for (std::size_t i = 0; i < m.noten.size(); ++i)
                if (m.noten[i].schritt == schritt) return bindungenMitGrund(loop, m, a).hindernis[i];
            return Bindungshindernis::Keines;
        };
        m.zeitspuren.atem = {{8.0, 0.3, 1.0}};
        CHECK(grund(8) == Bindungshindernis::Atem);
        m.zeitspuren.atem.clear();
        for (Note& n : m.noten)
        {
            if (n.schritt == 0) n.artikulationen = kLegato;
            if (n.schritt == 4) n.artikulationen |= kFall;
            if (n.schritt == 16) n.hoehe = 24;
        }
        CHECK(grund(0) == Bindungshindernis::KeineVorige);
        CHECK(grund(8) == Bindungshindernis::Endgeste);
        CHECK(grund(16) == Bindungshindernis::Stumm);
        CHECK(grund(19) == Bindungshindernis::VorigeStumm);
    }
    // die Hinweiszeile steht da; an einem Klavier nicht, und dort schalten die Tasten nichts
    auto* hinweis = editor.findChild<QLabel*>(QStringLiteral("instrumentBindHint"));
    REQUIRE(hinweis != nullptr);
    CHECK_FALSE(hinweis->isHidden());
    Loop klavier = bindungsLoop(QStringLiteral("grand_piano"), {Note{0, 4, 60}, Note{4, 4, 62}});
    InstrumentEditor anderer;
    REQUIRE(anderer.zeige(klavier, klavier.muster.front().name));
    CHECK_FALSE(anderer.raster()->bindet());
    CHECK(anderer.findChild<QLabel*>(QStringLiteral("instrumentBindHint"))->isHidden());
    anderer.raster()->markiereAlle();
    CHECK_FALSE(anderer.raster()->schalteArtikulation(kLegato));
    CHECK_FALSE(anderer.raster()->setzeBindungsart(kSlide));

    if (const QString ziel = qEnvironmentVariable("LUMIVIZ_EDITOR_BINDUNG_BILD"); !ziel.isEmpty())
    {
        markiere({36});
        (void)raster->schalteArtikulation(kFall);
        markiere({23});
        (void)raster->schalteArtikulation(kGrowl);
        raster->markiere({});
        editor.setAttribute(Qt::WA_DontShowOnScreen);
        editor.resize(1400, 860);
        editor.show();
        raster->zeigeHoehe(68);
        QCoreApplication::processEvents();
        CHECK(editor.grab().save(ziel));
    }
}

TEST_CASE("Loop Blech 34m-10h-4: die Werte gebundener Noten im Creator — Regler, grau, Defaults, Ton (LUMIVIZ_CREATOR_BINDUNG_BILD)")
{
    int argc = 1;
    char arg0[] = "UnitTests";
    char* argv[] = {arg0, nullptr};
    QApplication app(argc, argv);
    const char* alle[] = {"softTongueDepth", "softTongueWidth", "slideLegatoTongue", "glissandoTime", "slideAcceleration", "valveTime"};
    const auto wertVon = [](const InstrumentCreator& c, const char* name) {
        return std::get<double>(*c.instrument().schichten.front().kernWerte.find(name));
    };
    for (const char* instrument : {"trombone", "trumpet", "alphorn"})
    {
        CAPTURE(instrument);
        Instrument inst;
        REQUIRE(holeInstrument(QLatin1String(instrument), inst));
        InstrumentCreator creator;
        creator.oeffne(inst);
        KernAnsicht* ansicht = creator.kernAnsicht();
        REQUIRE(ansicht != nullptr);
        CHECK(ansicht->gruppen().front() == QStringLiteral("Bound notes"));
        CHECK_FALSE(ansicht->gruppeZu(QStringLiteral("Bound notes")));
        CHECK(ansicht->gruppeZu(QStringLiteral("Lip")));
        const bool zug = std::string(instrument) == "trombone", ventile = std::string(instrument) == "trumpet";
        for (const char* n : alle)
        {
            CAPTURE(n);
            QSlider* regler = ansicht->reglerVon(QLatin1String(n));
            REQUIRE(regler != nullptr);
            const std::string w = n;
            const bool wirkt = w == "valveTime" ? ventile : w == "slideLegatoTongue" || w == "slideAcceleration" ? zug : true;
            CHECK(regler->isEnabledTo(ansicht) == wirkt);
        }
        CHECK(ansicht->reglerVon(QStringLiteral("lipQ")) == nullptr);
        CHECK_FALSE(creator.geaendert());
        // ein Zug am Regler aendert den Wert der Schicht, der Regler bleibt derselbe (er wird nicht neu gebaut)
        QSlider* tiefe = ansicht->reglerVon(QStringLiteral("softTongueDepth"));
        tiefe->setValue(800);
        CHECK(wertVon(creator, "softTongueDepth") == doctest::Approx(0.8));
        CHECK(creator.geaendert());
        CHECK(ansicht->reglerVon(QStringLiteral("softTongueDepth")) == tiefe);
        CHECK(std::any_of(ansicht->zeilen().begin(), ansicht->zeilen().end(),
                          [](const QString& z) { return z == QStringLiteral("Bound notes / Soft tongue depth: 80 % [Set by you]"); }));
        ansicht->reglerVon(QStringLiteral("glissandoTime"))->setValue(0);
        CHECK(wertVon(creator, "glissandoTime") == doctest::Approx(0.025));
        // der Ton: eine weich gestossene Bindung klingt mit dem tieferen Stoss anders, ein einzelner Ton Bit fuer Bit gleich; die
        // Stimmung veraltet nicht
        TonAngabe einzeln = ton(instrument == std::string("alphorn") ? 54 : 58, 500);
        einzeln.instrument = inst.name;
        TonAngabe gebunden = einzeln;
        gebunden.verlauf.push_back(TonWechsel{250, instrument == std::string("alphorn") ? 61 : 60, false, true});
        CHECK(rendereTon(creator.instrument(), einzeln, kRate).daten == rendereTon(inst, einzeln, kRate).daten);
        CHECK(rendereTon(creator.instrument(), gebunden, kRate).daten != rendereTon(inst, gebunden, kRate).daten);
        if (const QString ziel = qEnvironmentVariable("LUMIVIZ_CREATOR_BINDUNG_BILD"); !ziel.isEmpty() && zug)
        {
            creator.setAttribute(Qt::WA_DontShowOnScreen);
            creator.resize(1500, 800);
            creator.show();
            QCoreApplication::processEvents();
            CHECK(creator.grab().save(ziel));
        }
        // Defaults: wieder die Werte des Kerns
        auto* vorgaben = creator.findChild<QPushButton*>(QStringLiteral("creatorCoreDefaults"));
        REQUIRE(vorgaben != nullptr);
        vorgaben->click();
        CHECK(creator.instrument().schichten.front().kernWerte == inst.schichten.front().kernWerte);
    }
}

TEST_CASE("Loop Blech S296 XB1 a: die Expression an Blech und Zunge im Ton — Planung, Namen, Lautheit e², Klangfarbe; ein Klavier behaelt den Pegel")
{
    const InstrumentVon von = instrumentAuskunft();
    for (const char* instrument : {"trombone", "accordion"})
    {
        CAPTURE(instrument);
        Loop loop = bindungsLoop(QLatin1String(instrument), {Note{0, 14, 58}, Note{16, 14, 58}});
        Muster& m = loop.muster.front();
        m.zeitspuren.von(Steuerspur::Expression) = {{0.0, 1.0}, {16.0, 1.0}, {16.0, 0.5}};
        loop.kanaele.front().clips.front().expression = {{0.0, 1.0}, {1.0, 1.0}, {2.0, 1.0}};
        loop.richte();
        const InstrumentAuskunft a = von(m.instrument);
        REQUIRE(expressionImTon(a));
        const Ablauf ablauf = plane(loop, kRate, von);
        CHECK(ablauf.ausdruecke.empty());  // kein Pegel mehr hinter dem Ton
        REQUIRE(ablauf.klangNamen.size() == 2);
        for (const Stimme& s : ablauf.stimmen) CHECK(s.klang >= 0);  // `klangNamen` und `plane` nennen dieselben Toene
        TonAngabe laut, leise;
        REQUIRE(zerlegeTon(ablauf.klangNamen[0], laut));
        REQUIRE(zerlegeTon(ablauf.klangNamen[1], leise));
        CHECK(laut.ausdruckMuster.empty());
        REQUIRE_FALSE(leise.ausdruckMuster.empty());
        CHECK(leise.ausdruckMuster.front().tausendstel == 500);
        CHECK(leise.ausdruckMuster.back().ms <= leise.dauerMs);
        // Lautheit wie e² (−12 dB), die Klangfarbe dunkler
        const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
        const auto teil = [&](const Klang& k) {
            return std::vector<float>(k.daten.begin() + kRate, k.daten.begin() + 3 * kRate);  // 0,5 … 1,5 s
        };
        REQUIRE(klaenge[0]);
        REQUIRE(klaenge[1]);
        const std::vector<float> x = teil(*klaenge[0]), y = teil(*klaenge[1]);
        const double unterschied = lumi::audio::measureLoudness(y, kRate).lufs - lumi::audio::measureLoudness(x, kRate).lufs;
        MESSAGE(std::string(instrument) << ": Expression 0,5 gegen 1 " << unterschied << " LU");
        CHECK(std::abs(unterschied + 12.04) < 1.5);
        // nicht nur leiser: auf gleichen Pegel gebracht ein anderer Ton
        double kreuz = 0.0, xx = 0.0, yy = 0.0;
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            kreuz += static_cast<double>(x[i]) * y[i];
            xx += static_cast<double>(x[i]) * x[i];
            yy += static_cast<double>(y[i]) * y[i];
        }
        CHECK(std::abs(kreuz) / std::sqrt(xx * yy) < 0.999);
        // nur die Kurve am Clip: auch dann je Vorkommen
        Loop nurClip = loop;
        nurClip.muster.front().zeitspuren.von(Steuerspur::Expression).clear();
        nurClip.kanaele.front().clips.front().expression = {{0.0, 1.0}, {2.0, 0.2}};
        nurClip.richte();
        const Ablauf b = plane(nurClip, kRate, von);
        CHECK(b.ausdruecke.empty());
        CHECK(b.klangNamen.size() == 2);
        for (const Stimme& s : b.stimmen) CHECK(s.klang >= 0);
        // eine Expression, die ueberall 1 ist, aendert nichts
        Loop eins = nurClip, ohne = nurClip;
        eins.kanaele.front().clips.front().expression = {{0.0, 1.0}};
        ohne.kanaele.front().clips.front().expression.clear();
        CHECK(plane(eins, kRate, von).klangNamen == plane(ohne, kRate, von).klangNamen);
    }
    Loop klavier = bindungsLoop(QStringLiteral("grand_piano"), {Note{0, 4, 60}});
    klavier.muster.front().zeitspuren.von(Steuerspur::Expression) = {{0.0, 0.5}};
    klavier.richte();
    CHECK(plane(klavier, kRate, von).ausdruecke.size() == 1);
}
