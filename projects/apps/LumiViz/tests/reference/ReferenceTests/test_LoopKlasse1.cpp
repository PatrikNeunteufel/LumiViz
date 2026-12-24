/**
 ****************************************************************************************
 * @file   test_LoopKlasse1.cpp
 * @brief  Loop, Stufe 34i: die mitgelieferten Instrumente der Klasse 1 ohne Fluegel — `upright_piano`,
 *         `honky_tonk_piano`, `electric_grand_piano` (Kern `hammerString`) und `clavinet_modal` (Kern `struckString`)
 *         (docs/audio/Instrumente_IC_Konzept.md 34i-4, KL1 a, KL2 a, KL4 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Schreiben** (Muster `test_LoopStab.cpp`): `LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1` schreibt die vier
 *   ausgelieferten Vorlagen als `asset/loop/instruments/<name>.lvinst` mit dem Schreiber des Programms. Danach
 *   `InstrumentTuneTool asset/loop/instruments/clavinet_modal.lvinst --reference` (der Bezug des Clavinets; der Kern
 *   des Fluegels hat keinen) und `python asset/loop/instrument_katalog.py`.
 * - **Waechter** (ohne zu stimmen): jede Datei lesbar, ihr Kern, ihre Werte die der Vorlage (bis auf den Bezug), die
 *   Tastatur nach IC `tastaturUpright`/`tastaturCp70`, ungemessen; der Ton aus den Werten der Datei Bit fuer Bit gleich
 *   dem IC-Abdruck (`werte/klasse1_ic.txt`), beim Clavinet mit dem Bezug der Datei gleich dem aus IC `normiere`.
 ****************************************************************************************
 */

#include <doctest.h>

#include "TestPfade.hpp"
#include "AudioCore/Loudness.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"
#include "loop/Recording.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "HoerlisteAblage.hpp"
#include "HoerlistePegel.hpp"
#include "VorlageOhneDatei.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace hammer = lumi::core_models::hammer;
namespace struckstring = lumi::core_models::struckstring;

namespace
{

QString dateiVon(const std::string& name)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(name) + QStringLiteral(".lvinst");
}

/// Die Tastatur nach IC: das Upright (und Honky-tonk) links *Soft*, Mitte *Practice*, rechts *Sustain* (F-2 a); der
/// CP-70 nur *Sustain*; das Clavinet ohne Pedal (das Garn daempft, IC `daempfer = false`).
Tastatur tastaturVon(const std::string& name)
{
    Tastatur t;
    if (name == "upright_piano" || name == "honky_tonk_piano")
    {
        t.links = PedalArt::Leise;
        t.mitte = PedalArt::Moderator;
        t.rechts = PedalArt::Sustain;
    }
    else if (name == "electric_grand_piano")
    {
        t.links = PedalArt::Keins;
        t.mitte = PedalArt::Keins;
        t.rechts = PedalArt::Sustain;
    }
    else
    {
        t.links = PedalArt::Keins;
        t.mitte = PedalArt::Keins;
        t.rechts = PedalArt::Keins;
    }
    richteTastatur(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt.
Instrument instrumentVon(const std::string& titel, std::string_view kernName, const core_models::Values& werte, const std::string& name)
{
    Instrument i;
    i.titel = QString::fromStdString(titel);
    Schicht s;
    s.name = QString::fromStdString(titel);
    s.kernName = QString::fromUtf8(kernName.data(), static_cast<qsizetype>(kernName.size()));
    s.kernWerte = werte;  // mit den Quellen der Vorlage (QM1 a)
    std::vector<std::string> fehler;
    richteSchicht(s, &fehler);  // der Bezug des Clavinets fehlt noch — den setzt das Werkzeug
    i.schichten[0] = s;
    i.tastatur = tastaturVon(name);
    return i;
}

std::map<std::string, std::string> icAbdruecke()
{
    std::map<std::string, std::string> r;
    std::ifstream f(testpfade::ordner() / "werte" / "klasse1_ic.txt");
    std::string zeile;
    while (std::getline(f, zeile))
    {
        std::istringstream z(zeile);
        std::string art, name;
        z >> art >> name;
        if (art == "abdruck") z >> r[name];
    }
    return r;
}

/// Der Bezug wie IC `SaitenVorgaben.cpp` `normiere` (siehe test_InstrumentModelsKlasse1.cpp).
double icBezug(struckstring::StringPerformance s)
{
    s.outputReference = 1.0;
    struckstring::StringStroke a;
    a.note = (s.noteMin + s.noteMax) / 2;
    a.hz = 440.0 * std::exp2((a.note - 69) / 12.0);
    a.velocityLevel = 0;
    a.hold = a.rate / 2;
    std::vector<float> ton;
    struckstring::computeStringTone(s, a, ton, a.rate / 2);
    double sp = 0.0;
    for (const float x : ton) sp = std::max(sp, static_cast<double>(std::abs(x)));
    return sp > 0.0 ? sp / 0.5 : 1.0;
}

Instrument liesDatei(const std::string& name)
{
    QFile datei(dateiVon(name));
    Instrument ist;
    REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly), name << " nicht gefunden — LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1, dann InstrumentTuneTool");
    REQUIRE_MESSAGE(ausJson(QJsonDocument::fromJson(datei.readAll()).object(), ist),
                    name << " nicht lesbar (ohne Bezug?) — InstrumentTuneTool <datei> --reference");
    return ist;
}

}  // namespace

TEST_CASE("Loop Klasse1 34i die mitgelieferten Instrumente der Klasse 1 tragen ihre Vorlage, der Ton wie IC")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN") == 1)
    {
        const auto schreib = [](const std::string& name, const Instrument& i) {
            QFile aus(dateiVon(name));
            REQUIRE_MESSAGE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments nicht gefunden — aus dem Projekt-Root starten");
            REQUIRE(aus.write(QJsonDocument(alsJson(i)).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(name << ".lvinst geschrieben — danach InstrumentTuneTool (Clavinet --reference), dann instrument_katalog.py");
        };
        for (const hammer::Preset& v : hammer::templates())
            if (v.shipped) schreib(v.name, instrumentVon(v.title, hammer::kCoreName, hammer::valuesOf(v), v.name));
        for (const struckstring::Preset& v : struckstring::templates())
            if (v.shipped) schreib(v.name, instrumentVon(v.title, struckstring::kCoreName, struckstring::valuesOf(v), v.name));
    }

    const std::map<std::string, std::string> ic = icAbdruecke();
    REQUIRE_MESSAGE(ic.size() == 12, "werte/klasse1_ic.txt fehlt");
    int geprueft = 0;

    // die drei auf dem Kern des Fluegels: Werte wie die Vorlage, der Ton an Taste 60 Bit fuer Bit wie IC
    const std::map<std::string, std::string> hammerNamen = {
        {"upright_piano", "klasse1_Upright_m60_a-12"}, {"honky_tonk_piano", "klasse1_Honkytonk_m60_a-12"}, {"electric_grand_piano", "klasse1_CP70_m60_a-12"}};
    const core_models::ParameterTable& htafel = hammer::coreType().table;
    for (const hammer::Preset& v : hammer::templates())
    {
        CAPTURE(v.name);
        const Instrument ist = liesDatei(v.name);
        REQUIRE(ist.schichten.size() == 1);
        const Schicht& s = ist.schichten[0];
        REQUIRE(istKernSchicht(s));
        CHECK(s.kernName == QStringLiteral("hammerString"));
        REQUIRE(ist.tastatur.has_value());
        CHECK(*ist.tastatur == tastaturVon(v.name));
        CHECK(core_models::isUnmeasured(htafel, s.kernWerte));
        core_models::Values soll = hammer::valuesOf(v);
        REQUIRE(core_models::sanitizeValues(htafel, soll).empty());
        for (const core_models::ParameterSpec& a : htafel.values)
        {
            CAPTURE(a.name);
            const core_models::Value* w = s.kernWerte.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *soll.find(a.name), "veraltet — LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1, instrument_katalog.py");
        }
        CHECK(core_models::keyRangeOf(htafel, s.kernWerte) == v.keyRange);
        hammer::HammerStrike a;
        a.key = 60;
        a.hz = 440.0 * std::exp2((60 - 69) / 12.0);
        a.velocityLevel = -12;
        a.hold = 24000;
        a.damped = 60 < hammer::pedalValuesFrom(s.kernWerte).undampedFrom;
        std::vector<float> ton;
        hammer::computeHammerTone(hammer::stringFrom(s.kernWerte), a, ton, 48000);
        CHECK(core_models::fingerprint(ton) == ic.at(hammerNamen.at(v.name)));
        ++geprueft;
    }

    // das Clavinet auf `struckString`: der Bezug der Datei gleich IC `normiere`, der Ton wie IC
    const core_models::ParameterTable& stafel = struckstring::coreType().table;
    for (const struckstring::Preset& v : struckstring::templates())
    {
        CAPTURE(v.name);
        if (!v.shipped)
        {
            CHECK_FALSE(QFile::exists(dateiVon(v.name)));  // KL1 a: Hackbrett und Cimbalom gehen nicht mit
            continue;
        }
        const Instrument ist = liesDatei(v.name);
        REQUIRE(ist.schichten.size() == 1);
        const Schicht& s = ist.schichten[0];
        REQUIRE(istKernSchicht(s));
        CHECK(s.kernName == QStringLiteral("struckString"));
        REQUIRE(ist.tastatur.has_value());
        CHECK(*ist.tastatur == tastaturVon(v.name));
        CHECK(core_models::isUnmeasured(stafel, s.kernWerte));
        core_models::Values soll = struckstring::valuesOf(v);
        (void)core_models::sanitizeValues(stafel, soll);
        for (const core_models::ParameterSpec& a : stafel.values)
        {
            if (a.name == stafel.referenceValue) continue;
            CAPTURE(a.name);
            const core_models::Value* w = s.kernWerte.find(a.name);
            REQUIRE(w != nullptr);
            CHECK_MESSAGE(*w == *soll.find(a.name), "veraltet — LUMIVIZ_KLASSE1_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_katalog.py");
        }
        const struckstring::StringPerformance spiel = struckstring::performanceFrom(s.kernWerte);
        CHECK(spiel.outputReference == icBezug(v.performance));
        struckstring::StringStroke a;
        a.note = 60;
        a.hz = 440.0 * std::exp2((60 - 69) / 12.0);
        a.velocityLevel = -12;
        a.hold = 24000;
        std::vector<float> ton;
        struckstring::computeStringTone(spiel, a, ton, 48000);
        CHECK(core_models::fingerprint(ton) == ic.at("klasse1_Clavinet_m60_a-12"));
        ++geprueft;
    }
    CHECK(geprueft == 4);
}

TEST_CASE("Loop Klasse1 34i Hoerproben (LUMIVIZ_34I_WAV) — Liste fuer HoerTest_Helper: je Instrument drei Lagen und drei Staerken, Paare")
{
    // Werkzeug (Teilplan 34i-6, Muster `Loop Stab 34g Hoerproben`): schreibt die Liste im Format von HoerTest_Helper
    // (dessen Konzept §11, §12, Schema 1) in den Ordner der Variable — der Hoerort `…\cmake\hoerproben\LumiViz\klasse1_34i` (AU3, S182; Liste
    // und Abdruecke danach auch versioniert unter `hoertest/listen/klasse1_34i`, AU3-1 a):
    // `liste.json`, `klaenge/` (gitignored) und `klaenge.sha256`. Gerechnet wie im Programm (rendereTon aus der Datei),
    // 2 s gehalten, jeder Klang auf einen gemeinsamen Pegel (hoechstens −23 LUFS, ohne Spitze ueber 0,89). Paare:
    // `clavinet_modal` gegen `clavinet` (IK2-8 a: das bessere behaelt den Namen), das Upright gegen `grand_piano`,
    // Practice am Upright (Spur `practice`), die Tonabnehmer des Clavinets (Steg gegen Mitte). Dazu Hackbrett und Cimbalom
    // ohne Datei (Deluxe, LG1 a: die Liste von LumiViz loest IC 01 ab). Ohne die Variable meldet er
    // das und prueft nichts. Pruefen: `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
    const QString ordner = qEnvironmentVariable("LUMIVIZ_34I_WAV");
    if (ordner.isEmpty())
    {
        MESSAGE("LUMIVIZ_34I_WAV nicht gesetzt — keine Hoerproben");
        return;
    }
    const QDir dir(ordner);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kRate = 48000;
    constexpr int kHaltenMs = 2000;
    constexpr double kZielHoechstens = -23.0;
    constexpr double kSpitzeHoechstens = 0.89;
    const auto lies = [](const QString& name) {
        Instrument i = liesDatei(name.toStdString());
        i.name = name;
        return i;
    };
    struct Staerke
    {
        const char* name;
        int stufe;
    };
    const Staerke staerken[] = {{"a-30", -30}, {"a-12", -12}, {"a0", 0}};
    QJsonArray klaenge, messwerte, punkte;
    QStringList ids;
    std::vector<hoerliste::Klang> gerechnet;
    const auto eintragen = [&](const QString& id, std::vector<float> daten, const QJsonObject& achsen, const QString& fassung) {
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
    const auto ablegen = [&](const Instrument& inst, const QString& instrument, int hoehe, const Staerke& st, const QString& fassung,
                             const QString& zusatz = {}, const std::vector<KernSpurWert>& spuren = {}) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(hoehe) + QStringLiteral("_") + QString::fromLatin1(st.name) + zusatz;
        if (ids.contains(id)) return id;
        ids << id;
        TonAngabe t;
        t.instrument = inst.name;
        t.hoehe = hoehe;
        t.dauerMs = kHaltenMs;
        t.anschlagStufe = st.stufe;
        t.kernSpuren = spuren;
        Klang k = rendereTon(inst, t, kRate);
        eintragen(id, std::move(k.daten),
                  QJsonObject{{QStringLiteral("instrument"), instrument},
                              {QStringLiteral("taste"), hoehe},
                              {QStringLiteral("ton"), tonName(hoehe)},
                              {QStringLiteral("staerke"), QString::fromLatin1(st.name)}},
                  fassung);
        return id;
    };
    const auto punktId = [&] { return QStringLiteral("p%1").arg(punkte.size() + 1, 3, 10, QLatin1Char('0')); };
    const auto einzel = [&](const QString& id, const QString& titel) {
        punkte.append(QJsonObject{{QStringLiteral("id"), punktId()},
                                  {QStringLiteral("art"), QStringLiteral("einzel")},
                                  {QStringLiteral("klang"), id},
                                  {QStringLiteral("frage"), QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(titel)},
                                  {QStringLiteral("pole"), QJsonArray{QStringLiteral("nein"), QStringLiteral("ja")}}});
    };
    const auto paar = [&](const QString& a, const QString& b, const QString& frage) {
        punkte.append(QJsonObject{{QStringLiteral("id"), punktId()},
                                  {QStringLiteral("art"), QStringLiteral("paar")},
                                  {QStringLiteral("klaenge"), QJsonArray{a, b}},
                                  {QStringLiteral("vorzug"), frage}});
    };
    // je Instrument drei Lagen und drei Staerken
    std::map<QString, std::pair<int, int>> umfang;
    for (const hammer::Preset& v : hammer::templates()) umfang[QString::fromStdString(v.name)] = v.keyRange;
    for (const struckstring::Preset& v : struckstring::templates())
        if (v.shipped) umfang[QString::fromStdString(v.name)] = {v.performance.noteMin, v.performance.noteMax};
    for (const QString name : {QStringLiteral("upright_piano"), QStringLiteral("honky_tonk_piano"), QStringLiteral("electric_grand_piano"),
                               QStringLiteral("clavinet_modal")})
    {
        const Instrument inst = lies(name);
        const auto [von, bis] = umfang.at(name);
        for (const int hoehe : {von + 5, (von + bis) / 2, bis - 5})
            for (const Staerke& st : staerken) einzel(ablegen(inst, inst.titel, hoehe, st, QStringLiteral("ic")), inst.titel);
    }
    int paare = 0;
    // blind: das Clavinet aus IC gegen das heutige (IK2-8 a) und das Upright gegen den Fluegel
    const Instrument modal = lies(QStringLiteral("clavinet_modal"));
    const Instrument waveguide = lies(QStringLiteral("clavinet"));
    for (const int hoehe : {41, 58, 76})
    {
        paar(ablegen(modal, QStringLiteral("Clavinet"), hoehe, staerken[1], QStringLiteral("ic")),
             ablegen(waveguide, QStringLiteral("Clavinet"), hoehe, staerken[1], QStringLiteral("waveguide")),
             QStringLiteral("Welcher klingt mehr nach einem Clavinet?"));
        ++paare;
    }
    const Instrument upright = lies(QStringLiteral("upright_piano"));
    const Instrument fluegel = lies(QStringLiteral("grand_piano"));
    for (const int hoehe : {33, 60, 84})
    {
        paar(ablegen(upright, QStringLiteral("Piano"), hoehe, staerken[1], QStringLiteral("ic")),
             ablegen(fluegel, QStringLiteral("Piano"), hoehe, staerken[1], QStringLiteral("grand")),
             QStringLiteral("Welcher klingt mehr nach einem Upright (Klavier) als nach einem Fluegel?"));
        ++paare;
    }
    // Practice am Upright (der Filz des Moderators) und die Tonabnehmer des Clavinets
    paar(ablegen(upright, upright.titel, 60, staerken[1], QStringLiteral("ic")),
         ablegen(upright, upright.titel, 60, staerken[1], QStringLiteral("practice"), QStringLiteral("_practice"),
                 {KernSpurWert{QStringLiteral("practice"), 1.0}}),
         QStringLiteral("Welcher klingt nach dem Moderator (Practice: gedaempft, dunkler)?"));
    ++paare;
    paar(ablegen(modal, modal.titel, 41, staerken[1], QStringLiteral("steg"), QStringLiteral("_steg"),
                 {KernSpurWert{QStringLiteral("pickupSelection"), 1.0}}),
         ablegen(modal, modal.titel, 41, staerken[1], QStringLiteral("mitte"), QStringLiteral("_mitte"),
                 {KernSpurWert{QStringLiteral("pickupSelection"), 2.0}}),
         QStringLiteral("Welcher klingt heller (Tonabnehmer am Steg)?"));
    ++paare;

    // Deluxe (LG1 a, S186): Hackbrett und Cimbalom gehen nicht mit (KL1 a), werden aber gehoert (am Ende, damit die Kennungen der uebrigen Punkte bleiben) — aus dem Kern von
    // LumiViz, gestimmt wie vom Werkzeug; dazu je eine Folge je Clip mit und ohne Mitschwingen der anderen Choere (wie IC
    // `hoerproben.cpp`: C4 E4 G4 C5 im Abstand 0,25 s, Stufe −12, ohne Daempfer, 4 s)
    int deluxe = 0;
    for (const struckstring::Preset& v : struckstring::templates())
    {
        if (v.shipped) continue;
        const Instrument inst = vorlage::wieAusDerDatei(instrumentVon(v.title, struckstring::kCoreName, struckstring::valuesOf(v), v.name),
                                                        QString::fromStdString(v.name));
        for (const int hoehe : {v.performance.noteMin + 5, (v.performance.noteMin + v.performance.noteMax) / 2, v.performance.noteMax - 5})
            for (const Staerke& st : staerken) einzel(ablegen(inst, inst.titel, hoehe, st, QStringLiteral("deluxe")), inst.titel);
        const struckstring::StringPerformance spiel = struckstring::performanceFrom(inst.schichten[0].kernWerte);
        std::vector<struckstring::StringClipNote> clip;
        for (const int d : {0, 4, 7, 12})
        {
            struckstring::StringStroke a;
            a.note = 60 + d;
            a.hz = 440.0 * std::exp2((a.note - 69) / 12.0);
            a.velocityLevel = -12;
            a.hold = 4 * kRate;
            a.damped = false;
            clip.push_back({0.25 * d / 4.0, a});
        }
        std::vector<float> mit;
        struckstring::computeStringClip(spiel, clip, mit, 4 * kRate);
        std::vector<double> summe(mit.size(), 0.0);
        for (const struckstring::StringClipNote& cn : clip)
        {
            const auto ab = static_cast<std::size_t>(std::llround(cn.abS * kRate));
            std::vector<float> t;
            struckstring::computeStringTone(spiel, cn.stroke, t, static_cast<std::int64_t>(mit.size() - ab));
            for (std::size_t i = 0; i < t.size(); ++i) summe[ab + i] += t[i];
        }
        const auto stereo = [](const auto& mono) {
            std::vector<float> s(2 * mono.size());
            for (std::size_t i = 0; i < mono.size(); ++i) s[2 * i] = s[2 * i + 1] = static_cast<float>(mono[i]);
            return s;
        };
        const auto folge = [&](const char* art, const auto& mono) {
            const QString id = inst.name + QStringLiteral("_60_folge_clip_") + QString::fromLatin1(art);
            eintragen(id, stereo(mono),
                      QJsonObject{{QStringLiteral("instrument"), inst.titel},
                                  {QStringLiteral("taste"), 60},
                                  {QStringLiteral("ton"), tonName(60)},
                                  {QStringLiteral("staerke"), QStringLiteral("a-12")},
                                  {QStringLiteral("spielweise"), QStringLiteral("folge_clip_") + QString::fromLatin1(art)}},
                      QStringLiteral("deluxe"));
            return id;
        };
        paar(folge("mitschwingen", mit), folge("ohne", summe),
             QStringLiteral("Welcher klingt glaubhafter (Mitschwingen der anderen Choere, Kopplung offen)?"));
        ++paare;
        ++deluxe;
    }
    // LV6-2 a (S186): das Honky-tonk auch an der ersten verstimmten Saite (MIDI 41, `hammer/Vorgaben.cpp`) — an seiner
    // tiefen Lage 26 ist es nach Vorgabe das Upright (dort faellt es nach LV6-1 a heraus); am Ende, damit die Kennungen bleiben
    {
        const Instrument honky = lies(QStringLiteral("honky_tonk_piano"));
        for (const Staerke& st : staerken) einzel(ablegen(honky, honky.titel, 41, st, QStringLiteral("ic")), honky.titel);
    }

    // der gemeinsame Pegel, jeder Klang nachgeregelt, stille nicht in der Liste (wie 34g; PN1 a, PN2 a, KZ1 a); vorher
    // ohne Ton und gleich klingend heraus (LV6-3 a, LV6-1 a)
    const qsizetype punkteGeplant = punkte.size();
    const hoerliste::Bereinigt bereinigt = hoerliste::bereinige(klaenge, messwerte, punkte, gerechnet, kRate);
    const hoerliste::Pegel pegel = hoerliste::gleicheAn(gerechnet, kRate, kZielHoechstens, kSpitzeHoechstens);
    const double ziel = pegel.ziel;
    const QStringList& stille = pegel.stille;
    hoerliste::ohneKlaenge(klaenge, messwerte, punkte, stille);
    const QStringList summen = hoerliste::schreibeKlaenge(dir, gerechnet, kRate);
    const QJsonObject liste{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34i: Klasse 1 ohne Fluegel — Upright, Honky-tonk, CP-70, Clavinet; Deluxe Hackbrett, Cimbalom")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der vier Instrumente aus IC (ungemessen, Z2 a); welches Clavinet den Namen behaelt "
                                                "(IK2-8 a); ob das Upright sich vom Fluegel abhebt; Hackbrett und Cimbalom (nicht ausgeliefert, "
                                                "KL1 a) als Beleg fuer Deluxe (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), ziel}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("ic"), QStringLiteral("die Vorgabe aus InstrumentsCalculation (LumiViz Stufe 34i), ungemessen")},
                     {QStringLiteral("waveguide"), QStringLiteral("das heutige Clavinet (Waveguide-Saite mit zwei Tonabnehmern)")},
                     {QStringLiteral("grand"), QStringLiteral("der Fluegel grand_piano (gemessen an Salamander, mit Boden)")},
                     {QStringLiteral("practice"), QStringLiteral("das Upright mit dem Moderator (Spur practice)")},
                     {QStringLiteral("steg"), QStringLiteral("Clavinet modal, nur der Tonabnehmer am Steg")},
                     {QStringLiteral("mitte"), QStringLiteral("Clavinet modal, nur der mittlere Tonabnehmer")},
                     {QStringLiteral("deluxe"), QStringLiteral("Vorgabe des Kerns struckString ohne mitgelieferte Datei (Deluxe, KL1 a), ungemessen")}}},
        {QStringLiteral("klaenge"), klaenge},
        {QStringLiteral("messwerte"), messwerte},
        {QStringLiteral("punkte"), punkte}};
    QFile aus(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(aus.write(QJsonDocument(liste).toJson(QJsonDocument::Indented)) > 0);
    aus.close();
    QFile summenDatei(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(summenDatei.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34I_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop Klasse1 34i Hoerproben*\"\n";
    for (const QString& z : summen) text += z.toUtf8() + '\n';
    REQUIRE(summenDatei.write(text) > 0);
    summenDatei.close();
    hoerliste::legeInsRepo(dir);  // AU3-1 a: Liste und Abdruecke auch versioniert unter hoertest/listen/<liste>
    MESSAGE(klaenge.size() << " Klaenge, " << punkte.size() << " Punkte (davon " << paare << " Paare) unter " << ordner.toStdString());
    MESSAGE("Pegel " << ziel << " LUFS; " << stille.size() << " still (unter −70 LUFS, nicht in der Liste, PN2 a): "
                     << stille.join(QStringLiteral(", ")).toStdString());
    MESSAGE("ohne Ton (LV6-3 a): " << bereinigt.ohneTon.join(QStringLiteral(", ")).toStdString()
                                   << "; gleich klingend, nicht in der Liste (LV6-1 a): " << bereinigt.gleich.join(QStringLiteral(", ")).toStdString());
    CHECK(deluxe == 2);
    CHECK(paare == 8 + 2);
    CHECK(punkteGeplant == 36 + 18 + 8 + 2 + 3);
    // LV6-3 a: bis HS-3 a kam im Diskant bei a-30 nur ein Puls (Upright und Honky-tonk 103, CP-70 95); mit dem Hammer
    // nach Kartofelev & Stulov 2014 (S187) klingen sie. LV6-1 a: das Honky-tonk 26 ist das Upright 26
    CHECK(bereinigt.ohneTon.isEmpty());
    CHECK(bereinigt.gleich == QStringList{QStringLiteral("honky_tonk_piano_26_a-30"), QStringLiteral("honky_tonk_piano_26_a-12"),
                                          QStringLiteral("honky_tonk_piano_26_a0")});
}
