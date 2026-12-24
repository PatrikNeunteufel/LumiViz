/**
 ****************************************************************************************
 * @file   test_LoopZupfInstrumente.cpp
 * @brief  Stufe 34k-9: die mitgelieferten Instrumente des Kerns `pluckedString` — `harpsichord`, `concert_harp`,
 *         `classical_guitar`, `lute`, `oud` (docs/audio/Instrumente_IC_Konzept.md 34k-9, UT1 a)
 *
 * @author Patrik Neunteufel
 * @date   Dezember 2026
 *
 * @details
 * Ohne Qt-Anwendung, ohne Ton, ohne Engine. Liest vom Arbeitsordner aus — die Test-Exe aus dem Projekt-Root starten.
 *
 * - **Schreiben** (Muster `test_LoopZunge.cpp`): `LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1` schreibt die fuenf Vorlagen als
 *   `asset/loop/instruments/<name>.lvinst` mit dem Schreiber des Programms — Kern-Schicht mit den Werten der Vorlage
 *   (mit Quellen, QM1 a), Koerper `lib:<name>`, Cembalo und Harfe mit Tastatur ohne Pedale, Gitarre, Laute, Oud mit dem
 *   Saitensatz des Kerns (nur Capo, Saitenwahl, Strum in der Datei, 34k-8e); ohne die Tafel des Umlauf-Filters und ohne
 *   Bezug. Danach je Datei `InstrumentTuneTool <datei> --all --reference` (UT1 a), dann
 *   `python asset/loop/instrument_katalog.py`.
 * - **Waechter** (ohne zu stimmen): jede Datei lesbar, Kern `pluckedString`, ihr Koerper, ihre Tastatur bzw. ihr
 *   Saitensatz; jeder Wert der Tafel gleich dem des Instruments, das die Tests aus der Vorlage und der Tafel in
 *   `werte/zupf_umlauf.json` bauen (`ZupfInstrument.hpp`) — darin die vom Werkzeug gestimmte Tafel Bit fuer Bit gegen die
 *   der Tests (UT1 a) und der Bezug; kein gestimmter Wert veraltet; ein Ton ueber den Kern aus den Werten der Datei Bit
 *   fuer Bit gleich dem aus den Werten der Tests.
 ****************************************************************************************
 */

#include <doctest.h>

#include "AudioCore/Loudness.hpp"
#include "HoerlisteAblage.hpp"
#include "HoerlistePegel.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/Checksum.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "LoopOhneEngine.hpp"
#include "ZupfInstrument.hpp"
#include "loop/Instrument.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/StringSets.hpp"
#include "loop/Articulation.hpp"
#include "loop/Keyboard.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace lumi::loop;
namespace core_models = lumi::core_models;
namespace pluck = lumi::core_models::pluck;

namespace
{

QString dateiVon(const pluck::Preset& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

QString koerperVon(const pluck::Preset& v)
{
    return QStringLiteral("lib:") + QString::fromStdString(v.body.empty() ? v.name : v.body);  // GS-4-2 a
}

/// Ohne Pedale: das Cembalo hat Daempfer ohne Pedal, die Harfe keine Daempfer; den Umfang traegt die Tafel (KL4 a), die
/// Pedale der Harfe die Gruppe *Pedals* der Tafel (PD1 a).
Tastatur tastaturVon(const pluck::PluckPerformance& s)
{
    Tastatur t;
    t.links = PedalArt::Keins;
    t.mitte = PedalArt::Keins;
    t.rechts = PedalArt::Keins;
    t.bassSustainBis = s.noteMin;
    richteTastatur(t);
    return t;
}

/// Das Instrument einer Vorlage, wie es das Programm schreibt — ohne die Tafel des Umlauf-Filters und Bezug (die setzt
/// das Werkzeug, UT1 a).
Instrument zumSchreiben(const pluck::Preset& v)
{
    Instrument i;
    i.titel = QString::fromStdString(v.title);
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(pluck::kCoreName.data(), static_cast<qsizetype>(pluck::kCoreName.size()));
    s.kernWerte = pluck::valuesOf(v);  // mit den Quellen der Vorlage (QM1 a)
    s.koerper = koerperVon(v);
    std::vector<std::string> fehler;
    richteSchicht(s, &fehler);  // meldet die leere Tafel — die stimmt das Werkzeug
    i.schichten[0] = s;
    if (v.performance.perString())
        uebernimmKernSaiten(i);  // der Satz des Kerns; die Datei traegt nur Capo, Saitenwahl, Strum (34k-8e)
    else
        i.tastatur = tastaturVon(v.performance);
    return i;
}

/// Die mitgelieferte Datei einer Vorlage, wie das Programm sie liest.
Instrument liesDatei(const pluck::Preset& v)
{
    QFile datei(dateiVon(v));
    Instrument i;
    REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly), v.name << " nicht gefunden — LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1, dann InstrumentTuneTool");
    REQUIRE_MESSAGE(ausJson(QJsonDocument::fromJson(datei.readAll()).object(), i),
                    v.name << " nicht lesbar (nicht gestimmt?) — InstrumentTuneTool <datei> --all --reference");
    i.name = QString::fromStdString(v.name);
    return i;
}

/// Ein Ton ueber den Kern aus den Werten: Stufe 0 an der Mitte, 0,4 s gehalten, starrer Steg.
std::vector<float> tonVon(const core_models::Values& werte, int note)
{
    const std::shared_ptr<const core_models::ToneCore> k = core_models::cores().create(pluck::kCoreName, werte);
    REQUIRE(k != nullptr);
    std::vector<float> ton;
    k->compute(core_models::singleNote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 19200, 28800, 48000.0), ton);
    return ton;
}

constexpr int kRate = 48000;

const pluck::Preset& vorlageVon(std::string_view name)
{
    for (const pluck::Preset& v : pluck::templates())
        if (v.name == name) return v;
    FAIL("keine Vorlage " << name);
    return pluck::templates().front();
}

/// Eine mitgelieferte Datei, wie das Programm sie liest (auch ohne Kern, etwa `nylon_guitar`).
Instrument liesMitgeliefert(const QString& name)
{
    QFile datei(QStringLiteral("asset/loop/instruments/") + name + QStringLiteral(".lvinst"));
    Instrument i;
    REQUIRE_MESSAGE(datei.open(QIODevice::ReadOnly), name.toStdString());
    REQUIRE(ausJson(QJsonDocument::fromJson(datei.readAll()).object(), i));
    i.name = name;
    return i;
}

/// Die Saite fuer einen Einzelton: die hoechste, auf der er greifbar ist (der tiefste Bund); −1 ohne Saitensatz.
int saiteFuer(const Instrument& inst, int hoehe)
{
    for (int s = static_cast<int>(inst.saiten.leer.size()) - 1; s >= 0; --s)
        if (greifbarAuf(inst.saiten, s, hoehe)) return s;
    return -1;
}

/// Ein gehaltener Einzelton wie eine Note im Loop: angeschlagen, `dauerMs` gehalten, am Ende abgedaempft.
TonAngabe gehalten(const Instrument& inst, int hoehe, int dauerMs, int stufe)
{
    TonAngabe t;
    t.instrument = inst.name;
    t.hoehe = hoehe;
    t.dauerMs = dauerMs;
    t.endeMs = dauerMs;
    t.anschlagStufe = stufe;
    t.saite = saiteFuer(inst, hoehe);
    return t;
}

/// Einen Wert der Kern-Schicht setzen.
void setzeKernWert(Instrument& inst, const char* name, const core_models::Value& wert)
{
    core_models::Value* w = inst.schichten[0].kernWerte.find(name);
    REQUIRE_MESSAGE(w != nullptr, name);
    *w = wert;
}

/// Ein Akkord (ein Takt, 90 BPM, eine halbe Note) ueber Planung und Rechenkern, wie im Programm: (Hoehe, Saite) je Note,
/// der Anschlag Down oder Up. Das Instrument kommt ueber die Auskunft aus `asset/loop/instruments`.
std::vector<float> akkordWieImProgramm(const QString& instrument, const std::vector<std::pair<int, int>>& griff, Anschlagart art)
{
    Loop loop;
    loop.bpm = 90.0;
    Muster m;
    m.name = QStringLiteral("Chord");
    m.art = MusterArt::Instrument;
    m.instrument = instrument;
    m.takte = 1;
    for (const auto& [hoehe, saite] : griff)
    {
        Note n{0, 8, hoehe};
        n.laut = 0.8;
        n.saite = saite;
        m.noten.push_back(n);
    }
    m.anschlaege = {Anschlag{0, art, -1.0}};
    loop.muster.push_back(m);
    loop.kanaele = {{m.name, true, {{m.name, 0, 1}}}};
    loop.richte();
    const Ablauf ablauf = plane(loop, kRate, instrumentAuskunft());
    const Klaenge klaenge = looptest::klaengeOhneEngine(ablauf);
    std::vector<float> aus(static_cast<std::size_t>(2 * ablauf.durchlaufFrames), 0.0f);
    rechne(ablauf, klaenge, 0, static_cast<int>(ablauf.durchlaufFrames), aus.data());
    return aus;
}

// Am auf Gitarre (leer 40 45 50 55 59 64) und Laute (leer 38 41 43 48 53 57 62 67), (Hoehe, Saite ab der tiefsten)
const std::vector<std::pair<int, int>> kAmGitarre = {{45, 1}, {52, 2}, {57, 3}, {60, 4}, {64, 5}};
const std::vector<std::pair<int, int>> kAmLaute = {{45, 2}, {52, 3}, {57, 4}, {60, 5}, {64, 6}};
const std::vector<std::pair<int, int>> kEGitarre = {{40, 0}, {47, 1}, {52, 2}, {56, 3}, {59, 4}, {64, 5}};

}  // namespace

TEST_CASE("Loop Zupf 34k-9 die mitgelieferten Zupfinstrumente tragen ihre Vorlage und ihre Stimmung (UT1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN") == 1)
        for (const pluck::Preset& v : pluck::templates())
        {
            if (!v.shipped) continue;
            QFile aus(dateiVon(v));
            REQUIRE_MESSAGE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments nicht gefunden — aus dem Projekt-Root starten");
            REQUIRE(aus.write(QJsonDocument(alsJson(zumSchreiben(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst geschrieben — danach InstrumentTuneTool <datei> --all --reference, dann instrument_katalog.py");
        }

    const QJsonObject gestimmt = zupftest::gestimmteInstrumente();
    const core_models::ParameterTable& tafel = pluck::coreType().table;
    int geprueft = 0;
    for (const pluck::Preset& v : pluck::templates())
    {
        if (!v.shipped) continue;
        CAPTURE(v.name);
        const Instrument ist = liesDatei(v);
        REQUIRE(ist.schichten.size() == 1);
        const Schicht& s = ist.schichten[0];
        REQUIRE(istKernSchicht(s));
        CHECK(s.kernName == QStringLiteral("pluckedString"));
        CHECK(s.koerper == koerperVon(v));
        if (v.performance.perString())
        {
            CHECK_FALSE(ist.tastatur.has_value());
            Instrument satz = ist;
            uebernimmKernSaiten(satz);
            CHECK(satz.saiten == ist.saiten);  // geladen mit dem Satz des Kerns
            CHECK(ist.saiten.istSaiteninstrument());
        }
        else
        {
            REQUIRE(ist.tastatur.has_value());
            CHECK(*ist.tastatur == tastaturVon(v.performance));
            CHECK_FALSE(ist.saiten.istSaiteninstrument());
        }
        core_models::Values gerichtet = s.kernWerte;
        CHECK(core_models::sanitizeValues(tafel, gerichtet).empty());               // vollstaendig gestimmt, mit Bezug
        CHECK_MESSAGE(core_models::staleTunedValues(tafel, s.kernWerte).empty(), "veraltet — InstrumentTuneTool <datei> --all --reference");
        ++geprueft;

        // jeder Wert gleich dem des Instruments der Tests (Vorlage, Tafel aus werte/zupf_umlauf.json, Bezug nach der Tafel)
        const Instrument soll = zupftest::zupfInstrument(v.name, gestimmt, koerperVon(v));
        const core_models::Values& w = soll.schichten.front().kernWerte;
        for (const core_models::ParameterSpec& a : tafel.values)
        {
            CAPTURE(a.name);
            const core_models::Value* ws = w.find(a.name);
            const core_models::Value* wi = s.kernWerte.find(a.name);
            REQUIRE(ws != nullptr);
            REQUIRE(wi != nullptr);
            if (a.name == pluck::kRoundTripTable || a.name == pluck::kFourFootTable)
                CHECK_MESSAGE(*wi == *ws, "die Tafel des Werkzeugs weicht von werte/zupf_umlauf.json ab (UT1 a) — Ursache klaeren");
            else if (a.name == tafel.referenceValue)
                CHECK_MESSAGE(*wi == *ws, "Bezug veraltet — InstrumentTuneTool <datei> --reference");
            else
                CHECK_MESSAGE(*wi == *ws, "veraltet — LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_katalog.py");
        }
        // der Ton ueber den Kern aus den Werten der Datei wie aus denen der Tests
        const int mitte = (v.performance.noteMin + v.performance.noteMax) / 2;
        CHECK(core_models::fingerprint(tonVon(s.kernWerte, mitte)) == core_models::fingerprint(tonVon(w, mitte)));
    }
    CHECK(geprueft == 6);  // GS-4-1 a (S261): dazu die Gitarre in D
}

TEST_CASE("Loop Zupf 34k-10 Hoerproben (LUMIVIZ_34K_WAV) — Liste fuer HoerTest_Helper: je Instrument drei Lagen und drei Staerken, Spielweisen, Mitschwingen")
{
    // Werkzeug (Teilplan 34k-10-4, Muster `Loop Zunge 34j-9 Hoerproben`): schreibt die Liste im Format von HoerTest_Helper
    // in den Ordner der Variable — der Hoerort `…\cmake\hoerproben\LumiViz\zupf_34k` (AU3), Liste und Abdruecke
    // danach auch unter `hoertest/listen/zupf_34k` (AU3-1 a). Sie loest IC `02_zupf_saite` ab (LG1 a). Gerechnet wie im
    // Programm (Einzeltoene mit `rendereTon` aus der Datei, Akkorde ueber Planung und Rechenkern), jeder Klang auf einen
    // gemeinsamen Pegel (hoechstens −23 LUFS, ohne Spitze ueber 0,89). Ohne die Variable meldet er das und prueft nichts.
    // Pruefen: `Hoertest.exe --liste-pruefen <ordner>/liste.json`.
    const QString ordner = qEnvironmentVariable("LUMIVIZ_34K_WAV");
    if (ordner.isEmpty())
    {
        MESSAGE("LUMIVIZ_34K_WAV nicht gesetzt — keine Hoerproben");
        return;
    }
    const QDir dir(ordner);
    REQUIRE(QDir().mkpath(dir.filePath(QStringLiteral("klaenge"))));
    constexpr int kHaltenMs = 2000;
    constexpr double kZielHoechstens = -23.0;
    constexpr double kSpitzeHoechstens = 0.89;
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
        REQUIRE_MESSAGE(!ids.contains(id), "doppelt: " << id.toStdString());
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
    const auto ablegen = [&](const Instrument& inst, const TonAngabe& t, const QString& staerke, const QString& fassung, const QString& spielweise = {}) {
        const QString id = inst.name + QStringLiteral("_") + QString::number(t.hoehe) + QStringLiteral("_") + staerke +
                           (spielweise.isEmpty() ? QString() : QStringLiteral("_") + spielweise);
        eintragen(id, rendereTon(inst, t, kRate).daten, achsenVon(inst, t.hoehe, staerke, spielweise), fassung);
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
    const std::string namen[] = {"harpsichord", "concert_harp", "classical_guitar", "lute", "oud"};
    std::map<std::string, Instrument> inst;
    for (const std::string& n : namen) inst.emplace(n, liesDatei(vorlageVon(n)));
    const auto mitName = [](Instrument i, const char* zusatz) {
        i.name += QString::fromLatin1(zusatz);
        return i;
    };

    // (A) je Instrument drei Lagen und drei Staerken, 2 s gehalten
    for (const std::string& n : namen)
    {
        const Instrument& i = inst.at(n);
        const pluck::PluckPerformance& s = vorlageVon(n).performance;
        for (const int hoehe : {s.noteMin + 5, (s.noteMin + s.noteMax) / 2, s.noteMax - 5})
            for (const Staerke& st : staerken)
                einzel(ablegen(i, gehalten(i, hoehe, kHaltenMs, st.stufe), QString::fromLatin1(st.name), QStringLiteral("vorgabe")),
                       QStringLiteral("Klingt es nach %1 (ungemessen)? Farbe ueber die Staerke glaubhaft?").arg(i.titel));
    }
    // (B) das Cembalo: Lautenzug an gegen aus, Tastenstoss gegen ohne
    {
        const Instrument& c = inst.at("harpsichord");
        Instrument lautenzug = mitName(c, "_buff_stop");
        setzeKernWert(lautenzug, "buffStop", core_models::Value{std::string("on")});
        for (const int hoehe : {48, 65})
            paar(ablegen(lautenzug, gehalten(lautenzug, hoehe, kHaltenMs, -9), QStringLiteral("a-9"), QStringLiteral("lautenzug"), QStringLiteral("lautenzug")),
                 ablegen(c, gehalten(c, hoehe, kHaltenMs, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe")),
                 QStringLiteral("Welcher klingt nach einem Cembalo mit Lautenzug (gedaempft, kurz, wie gezupft)?"));
        Instrument ohneStoss = mitName(c, "_no_knock");
        setzeKernWert(ohneStoss, "knockImpulse", core_models::Value{0.0});
        paar(ablegen(c, gehalten(c, 60, 600, 0), QStringLiteral("a0"), QStringLiteral("vorgabe"), QStringLiteral("kurz")),
             ablegen(ohneStoss, gehalten(ohneStoss, 60, 600, 0), QStringLiteral("a0"), QStringLiteral("ohne_stoss"), QStringLiteral("kurz")),
             QStringLiteral("Welcher klingt mehr nach einem echten Cembalo (mit Tastenstoss: ein dumpfer Schlag beim Anschlag)?"));
    }
    // (C) laissez vibrer: kurz angeschlagen, nicht abgedaempft
    for (const std::string& n : namen)
    {
        const Instrument& i = inst.at(n);
        const pluck::PluckPerformance& s = vorlageVon(n).performance;
        TonAngabe t = gehalten(i, (s.noteMin + s.noteMax) / 2, 300, -9);
        t.endeMs = 0;
        einzel(ablegen(i, t, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("laissez_vibrer")),
               QStringLiteral("Klingt der freie Ausklang von %1 glaubhaft (Dauer, Farbe am Ende)?").arg(i.titel));
    }
    // (D) Mitschwingen an gegen aus (Gitarre, Harfe). Die Auswahl der Harfe (PD2 a) gegen alle 46 Saiten steht nicht in der
    // Liste (HA1 a, S244): der Kern kennt kein „alle Saiten“, der Vergleich ist gemessen (proben/2026-11-30_S228_harfe_pedale.txt:
    // hoechstens 0,40 LU, 1,1 dB)
    for (const auto& [n, hoehe] : {std::pair<std::string, int>{"classical_guitar", 57}, std::pair<std::string, int>{"concert_harp", 60}})
    {
        const Instrument& i = inst.at(n);
        Instrument ohne = mitName(i, "_no_sympathetic");
        setzeKernWert(ohne, "sympatheticStrings", core_models::Value{std::string("none")});
        paar(ablegen(i, gehalten(i, hoehe, 800, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("kurz")),
             ablegen(ohne, gehalten(ohne, hoehe, 800, -9), QStringLiteral("a-9"), QStringLiteral("ohne_mitschwingen"), QStringLiteral("kurz")),
             QStringLiteral("Welcher klingt natuerlicher (mit mitschwingenden Saiten: ein leiser Nachhall nach dem Abdaempfen)?"));
    }
    // (E) Doppelchor gegen eine Saite: die Laute, Chor 5 (A3, zwei Saiten im Einklang)
    {
        const Instrument& l = inst.at("lute");
        Instrument eine = mitName(l, "_single_course");
        core_models::Value* w = eine.schichten[0].kernWerte.find("stringSet");
        REQUIRE(w != nullptr);
        auto* liste = std::get_if<core_models::List>(w);
        REQUIRE(liste != nullptr);
        bool erste = false;
        const auto vorher = liste->entries.size();
        std::erase_if(liste->entries, [&](const core_models::Values& e) {
            const core_models::Value* c = e.find("course");
            const auto* chor = c != nullptr ? std::get_if<std::int64_t>(c) : nullptr;
            if (chor == nullptr || *chor != 5) return false;
            if (!erste)
            {
                erste = true;
                return false;
            }
            return true;
        });
        REQUIRE(liste->entries.size() == vorher - 1);
        uebernimmKernSaiten(eine);
        paar(ablegen(l, gehalten(l, 57, kHaltenMs, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("doppelchor")),
             ablegen(eine, gehalten(eine, 57, kHaltenMs, -9), QStringLiteral("a-9"), QStringLiteral("eine_saite"), QStringLiteral("eine_saite")),
             QStringLiteral("Welcher klingt mehr nach einer Laute (Doppelchor: zwei Saiten im Einklang, leicht schwebend)?"));
    }
    // (F) ein Akkord als Strum Down gegen Up (Gitarre, Laute), ueber Planung und Rechenkern
    for (const auto& [n, griff] : {std::pair<std::string, const std::vector<std::pair<int, int>>*>{"classical_guitar", &kAmGitarre},
                                    std::pair<std::string, const std::vector<std::pair<int, int>>*>{"lute", &kAmLaute}})
    {
        const Instrument& i = inst.at(n);
        const QString name = QString::fromStdString(n);
        const QString ab = name + QStringLiteral("_Am_strum_down"), auf = name + QStringLiteral("_Am_strum_up");
        eintragen(ab, akkordWieImProgramm(name, *griff, Anschlagart::Ab), achsenVon(i, griff->front().first, QStringLiteral("loop"), QStringLiteral("strum_down")),
                  QStringLiteral("vorgabe"));
        eintragen(auf, akkordWieImProgramm(name, *griff, Anschlagart::Auf), achsenVon(i, griff->front().first, QStringLiteral("loop"), QStringLiteral("strum_up")),
                  QStringLiteral("vorgabe"));
        paar(ab, auf, QStringLiteral("Klingen Down und Up glaubhaft verschieden (Up: hohe Saite zuerst, heller)? Welcher klingt natuerlicher?"));
    }
    // (G) Palm mute, Flageolett (12. Bund), Bend um einen Ganzton — an Gitarre, Laute, Oud
    for (const auto& [n, saite, leer] : {std::tuple<std::string, int, int>{"classical_guitar", 3, 55}, std::tuple<std::string, int, int>{"lute", 5, 57},
                                         std::tuple<std::string, int, int>{"oud", 4, 55}})
    {
        const Instrument& i = inst.at(n);
        TonAngabe pm = gehalten(i, leer + 5, 800, -9);
        pm.saite = saite;
        pm.artikulationen = kPalmMute;
        einzel(ablegen(i, pm, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("palm_mute")),
               QStringLiteral("Klingt Palm mute an %1 glaubhaft (gedaempft am Steg, kurz)?").arg(i.titel));
        TonAngabe fl = gehalten(i, leer + 12, kHaltenMs, -9);
        fl.saite = saite;
        fl.teilton = 2;
        einzel(ablegen(i, fl, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("flageolett")),
               QStringLiteral("Klingt das Flageolett am 12. Bund von %1 glaubhaft (glockig, ohne Grundton)?").arg(i.titel));
        TonAngabe bend = gehalten(i, leer + 5, kHaltenMs, -9);
        bend.saite = saite;
        bend.biegung = {{0, 0}, {300, 4}};  // die Vorlage *Bend*: ein Ganzton im ersten Drittel
        einzel(ablegen(i, bend, QStringLiteral("a-9"), QStringLiteral("vorgabe"), QStringLiteral("bend")),
               QStringLiteral("Klingt der Bend um einen Ganzton an %1 glaubhaft?").arg(i.titel));
    }
    // (H) classical_guitar (Kern) gegen nylon_guitar (Saite der App)
    {
        const Instrument& g = inst.at("classical_guitar");
        const Instrument nylon = liesMitgeliefert(QStringLiteral("nylon_guitar"));
        for (const int hoehe : {50, 57, 69})  // A2 (45) steht schon in (A)
        {
            TonAngabe tn = gehalten(nylon, hoehe, kHaltenMs, 0);
            paar(ablegen(g, gehalten(g, hoehe, kHaltenMs, -9), QStringLiteral("a-9"), QStringLiteral("vorgabe")),
                 ablegen(nylon, tn, QStringLiteral("app"), QStringLiteral("nylon_guitar")),
                 QStringLiteral("Welche klingt mehr nach einer klassischen Gitarre?"));
        }
    }

    const qsizetype punkteGeplant = punkte.size();
    const hoerliste::Bereinigt bereinigt = hoerliste::bereinige(klaenge, messwerte, punkte, gerechnet, kRate);
    const hoerliste::Pegel pegel = hoerliste::gleicheAn(gerechnet, kRate, kZielHoechstens, kSpitzeHoechstens);
    hoerliste::ohneKlaenge(klaenge, messwerte, punkte, pegel.stille);
    const QStringList summen = hoerliste::schreibeKlaenge(dir, gerechnet, kRate);
    const QJsonObject liste{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("titel"), QStringLiteral("LumiViz 34k: Klasse 2 gezupfte Saite — Cembalo, Konzertharfe, Gitarre, Laute, Oud")},
        {QStringLiteral("ziel"), QStringLiteral("Erstes Hoeren der fuenf Instrumente des Kerns pluckedString (ungemessen): Lage und Staerke, "
                                                "Lautenzug und Tastenstoss des Cembalos, laissez vibrer, Mitschwingen an / aus (die Auswahl der "
                                                "Harfe gegen alle 46 Saiten ist gemessen, HA1 a), Doppelchor der Laute, Strum Down / Up, Palm mute, Flageolett, Bend; classical_guitar "
                                                "gegen nylon_guitar. Loest IC 02_zupf_saite ab (LG1 a)")},
        {QStringLiteral("katalog"), QJsonValue::Null},
        {QStringLiteral("kontrolle"), QStringLiteral("moderat")},
        {QStringLiteral("pegel"), QJsonObject{{QStringLiteral("lufs"), pegel.ziel}, {QStringLiteral("toleranz_lu"), 1}}},
        {QStringLiteral("dauer_s"), QJsonValue::Null},
        {QStringLiteral("gruppe_nach"), QJsonArray{QStringLiteral("instrument")}},
        {QStringLiteral("fassungen"),
         QJsonObject{{QStringLiteral("vorgabe"), QStringLiteral("die mitgelieferte Datei (Kern pluckedString, gestimmt, Pegel auf dem Bezug), ungemessen")},
                     {QStringLiteral("lautenzug"), QStringLiteral("das Cembalo mit Lautenzug (buffStop on)")},
                     {QStringLiteral("ohne_stoss"), QStringLiteral("das Cembalo ohne Tastenstoss (knockImpulse 0)")},
                     {QStringLiteral("ohne_mitschwingen"), QStringLiteral("dieselbe Datei ohne mitschwingende Saiten (sympatheticStrings none)")},
                     {QStringLiteral("eine_saite"), QStringLiteral("die Laute mit nur einer Saite in Chor 5")},
                     {QStringLiteral("nylon_guitar"), QStringLiteral("nylon_guitar: die Saite der App (S133), zum Vergleich")}}},
        {QStringLiteral("klaenge"), klaenge},
        {QStringLiteral("messwerte"), messwerte},
        {QStringLiteral("punkte"), punkte}};
    QFile aus(dir.filePath(QStringLiteral("liste.json")));
    REQUIRE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate));
    REQUIRE(aus.write(QJsonDocument(liste).toJson(QJsonDocument::Indented)) > 0);
    aus.close();
    QFile summenDatei(dir.filePath(QStringLiteral("klaenge.sha256")));
    REQUIRE(summenDatei.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QByteArray text = "# Abdruck jedes Klangs (SHA-256 der WAV-Datei). Geschrieben mit: LUMIVIZ_34K_WAV=<dieser Ordner> LumiViz.ReferenceTests "
                      "--test-case=\"Loop Zupf 34k-10 Hoerproben*\"\n";
    for (const QString& z : summen) text += z.toUtf8() + '\n';
    REQUIRE(summenDatei.write(text) > 0);
    summenDatei.close();
    hoerliste::legeInsRepo(dir);  // AU3-1 a
    MESSAGE(klaenge.size() << " Klaenge, " << punkte.size() << " Punkte (davon " << paare << " Paare) unter " << ordner.toStdString());
    MESSAGE("Pegel " << pegel.ziel << " LUFS; " << pegel.stille.size() << " still: " << pegel.stille.join(QStringLiteral(", ")).toStdString());
    MESSAGE("ohne Ton (LV6-3 a): " << bereinigt.ohneTon.join(QStringLiteral(", ")).toStdString()
                                   << "; gleich klingend (LV6-1 a): " << bereinigt.gleich.join(QStringLiteral(", ")).toStdString());
    CHECK(paare == 11);
    CHECK(punkteGeplant == 45 + 3 + 5 + 2 + 1 + 2 + 9 + 3);
    CHECK(bereinigt.ohneTon.isEmpty());
    // ZD1-1 a (S224): die Harfe folgt der Stufe nur ueber Auslenkung und Abloesetempo, Neigung 0 — auf gleiche Lautheit
    // gebracht klingen ihre Staerken gleich, die Liste behaelt je Lage nur −9 (LV6-1 a)
    QStringList gleich = bereinigt.gleich;
    gleich.sort();
    CHECK(gleich == QStringList{QStringLiteral("concert_harp_30_a-18"), QStringLiteral("concert_harp_30_a0"), QStringLiteral("concert_harp_64_a-18"),
                                QStringLiteral("concert_harp_64_a0"), QStringLiteral("concert_harp_99_a-18"), QStringLiteral("concert_harp_99_a0")});
    CHECK(pegel.stille.isEmpty());
}

TEST_CASE("Loop Zupf 34k-10 Rechenzeit: Harfe mit Mitschwingen, Gitarren-Akkord mit sechs Noten, Strum der Laute — Anteil an der Echtzeit")
{
    // KR1 a: meldet nur Zahlen, ohne Grenze — die Grenze 4,6 % (RZ1-1 a) kommt nach dem Tausch der Kuehlung. Gemessen ueber
    // den Weg der App (Planung, Klaenge, Rechenkern), das Kleinere aus zwei Laeufen (der erste laedt Koerper und Tafel).
    // Daneben auf CCD2 die Taktprobe `.claude/handover/taktprobe.py` (von Hand, nicht in diesem Fall).
    const auto anteil = [](const auto& rechne, double sekunden) {
        double best = 1e9;
        for (int i = 0; i < 2; ++i)
        {
            const auto t0 = std::chrono::steady_clock::now();
            rechne();
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
        }
        return best / sekunden;
    };
    const Instrument harfe = liesDatei(vorlageVon("concert_harp"));
    std::vector<float> letzt;
    const TonAngabe t = gehalten(harfe, 60, 2000, 0);
    const double hx = anteil([&] { letzt = rendereTon(harfe, t, kRate).daten; }, 2.0);
    const double hs = static_cast<double>(letzt.size() / 2) / kRate;
    MESSAGE("Harfe C4 mit Mitschwingen, 2 s gehalten (Ton " << hs << " s): " << 100.0 * hx << " % von 2 s");
    const double gx = anteil([&] { letzt = akkordWieImProgramm(QStringLiteral("classical_guitar"), kEGitarre, Anschlagart::Ab); }, 4.0 * 60.0 / 90.0);
    MESSAGE("Gitarre E-Dur, sechs Noten, Strum Down, ein Takt bei 90 BPM: " << 100.0 * gx << " % der Echtzeit");
    const double lx = anteil([&] { letzt = akkordWieImProgramm(QStringLiteral("lute"), kAmLaute, Anschlagart::Ab); }, 4.0 * 60.0 / 90.0);
    MESSAGE("Laute Am, fuenf Choere, Strum Down, ein Takt bei 90 BPM: " << 100.0 * lx << " % der Echtzeit");
    CHECK(hx > 0.0);
    CHECK(gx > 0.0);
    CHECK(lx > 0.0);
}
