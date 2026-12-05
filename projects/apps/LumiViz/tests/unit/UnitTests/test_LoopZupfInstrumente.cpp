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

#include "InstrumentCore/Parametertafel.hpp"
#include "InstrumentCore/Pruefsumme.hpp"
#include "InstrumentModels/Kerne.hpp"
#include "InstrumentModels/zupf/ZupfKern.hpp"
#include "ZupfInstrument.hpp"
#include "loop/Instrument.hpp"
#include "loop/Tastatur.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace lumi::loop;
namespace kern = lumi::kern;
namespace zupf = lumi::kern::zupf;

namespace
{

QString dateiVon(const zupf::Vorlage& v)
{
    return QStringLiteral("asset/loop/instruments/") + QString::fromStdString(v.name) + QStringLiteral(".lvinst");
}

QString koerperVon(const zupf::Vorlage& v)
{
    return QStringLiteral("lib:") + QString::fromStdString(v.name);
}

/// Ohne Pedale: das Cembalo hat Daempfer ohne Pedal, die Harfe keine Daempfer; den Umfang traegt die Tafel (KL4 a), die
/// Pedale der Harfe die Gruppe *Pedals* der Tafel (PD1 a).
Tastatur tastaturVon(const zupf::ZupfSpiel& s)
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
Instrument zumSchreiben(const zupf::Vorlage& v)
{
    Instrument i;
    i.titel = QString::fromStdString(v.titel);
    Schicht s;
    s.name = i.titel;
    s.kernName = QString::fromUtf8(zupf::kKernName.data(), static_cast<qsizetype>(zupf::kKernName.size()));
    s.kernWerte = zupf::werteVon(v);  // mit den Quellen der Vorlage (QM1 a)
    s.koerper = koerperVon(v);
    std::vector<std::string> fehler;
    richteSchicht(s, &fehler);  // meldet die leere Tafel — die stimmt das Werkzeug
    i.schichten[0] = s;
    if (v.spiel.jeSaite())
        uebernimmKernSaiten(i);  // der Satz des Kerns; die Datei traegt nur Capo, Saitenwahl, Strum (34k-8e)
    else
        i.tastatur = tastaturVon(v.spiel);
    return i;
}

/// Die mitgelieferte Datei einer Vorlage, wie das Programm sie liest.
Instrument liesDatei(const zupf::Vorlage& v)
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
std::vector<float> tonVon(const kern::Werte& werte, int note)
{
    const std::shared_ptr<const kern::Tonkern> k = kern::kerne().erzeuge(zupf::kKernName, werte);
    REQUIRE(k != nullptr);
    std::vector<float> ton;
    k->rechne(kern::einzelnote(note, 440.0 * std::exp2((note - 69) / 12.0), 0, 19200, 28800, 48000.0), ton);
    return ton;
}

}  // namespace

TEST_CASE("Loop Zupf 34k-9 die mitgelieferten Zupfinstrumente tragen ihre Vorlage und ihre Stimmung (UT1 a)")
{
    if (qEnvironmentVariableIntValue("LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN") == 1)
        for (const zupf::Vorlage& v : zupf::vorlagen())
        {
            if (!v.ausgeliefert) continue;
            QFile aus(dateiVon(v));
            REQUIRE_MESSAGE(aus.open(QIODevice::WriteOnly | QIODevice::Truncate), "asset/loop/instruments nicht gefunden — aus dem Projekt-Root starten");
            REQUIRE(aus.write(QJsonDocument(alsJson(zumSchreiben(v))).toJson(QJsonDocument::Indented)) > 0);
            MESSAGE(v.name << ".lvinst geschrieben — danach InstrumentTuneTool <datei> --all --reference, dann instrument_katalog.py");
        }

    const QJsonObject gestimmt = zupftest::gestimmteInstrumente();
    const kern::Parametertafel& tafel = zupf::kernTyp().tafel;
    int geprueft = 0;
    for (const zupf::Vorlage& v : zupf::vorlagen())
    {
        if (!v.ausgeliefert) continue;
        CAPTURE(v.name);
        const Instrument ist = liesDatei(v);
        REQUIRE(ist.schichten.size() == 1);
        const Schicht& s = ist.schichten[0];
        REQUIRE(istKernSchicht(s));
        CHECK(s.kernName == QStringLiteral("pluckedString"));
        CHECK(s.koerper == koerperVon(v));
        if (v.spiel.jeSaite())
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
            CHECK(*ist.tastatur == tastaturVon(v.spiel));
            CHECK_FALSE(ist.saiten.istSaiteninstrument());
        }
        kern::Werte gerichtet = s.kernWerte;
        CHECK(kern::richteWerte(tafel, gerichtet).empty());               // vollstaendig gestimmt, mit Bezug
        CHECK_MESSAGE(kern::veralteteGestimmte(tafel, s.kernWerte).empty(), "veraltet — InstrumentTuneTool <datei> --all --reference");
        ++geprueft;

        // jeder Wert gleich dem des Instruments der Tests (Vorlage, Tafel aus werte/zupf_umlauf.json, Bezug nach der Tafel)
        const Instrument soll = zupftest::zupfInstrument(v.name, gestimmt, koerperVon(v));
        const kern::Werte& w = soll.schichten.front().kernWerte;
        for (const kern::ParameterAngabe& a : tafel.werte)
        {
            CAPTURE(a.name);
            const kern::Wert* ws = w.finde(a.name);
            const kern::Wert* wi = s.kernWerte.finde(a.name);
            REQUIRE(ws != nullptr);
            REQUIRE(wi != nullptr);
            if (a.name == zupf::kUmlaufTafel)
                CHECK_MESSAGE(*wi == *ws, "die Tafel des Werkzeugs weicht von werte/zupf_umlauf.json ab (UT1 a) — Ursache klaeren");
            else if (a.name == tafel.bezugWert)
                CHECK_MESSAGE(*wi == *ws, "Bezug veraltet — InstrumentTuneTool <datei> --reference");
            else
                CHECK_MESSAGE(*wi == *ws, "veraltet — LUMIVIZ_ZUPF_INSTRUMENTE_SCHREIBEN=1, InstrumentTuneTool, instrument_katalog.py");
        }
        // der Ton ueber den Kern aus den Werten der Datei wie aus denen der Tests
        const int mitte = (v.spiel.noteMin + v.spiel.noteMax) / 2;
        CHECK(kern::abdruck(tonVon(s.kernWerte, mitte)) == kern::abdruck(tonVon(w, mitte)));
    }
    CHECK(geprueft == 5);
}
