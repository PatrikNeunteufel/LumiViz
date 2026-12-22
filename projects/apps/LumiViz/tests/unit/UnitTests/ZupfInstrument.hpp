/**
 ****************************************************************************************
 * @file   ZupfInstrument.hpp
 * @brief  Tests: ein Instrument mit dem Kern `pluckedString` aus einer Vorlage, mit der gestimmten Tafel
 *         aus `werte/zupf_umlauf.json` (Stufe 34k-7d, 34k-7e; seit 34k-8e geteilt)
 *
 * @details
 * Bis 34k-8e standen diese Hilfen in `test_InstrumentModelsZupfBezug.cpp`. Die Faelle der App zu 34k-8e
 * (`test_LoopZupfKern.cpp`) bauen dasselbe Instrument: eine Kern-Schicht `pluckedString` aus der Vorlage, die Tafel des
 * Umlauf-Filters aus der Datei der Tests, der Bezug des Ausgangs nach der Tafel.
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include "InstrumentCore/Parametertafel.hpp"
#include "InstrumentCore/Tonkern.hpp"
#include "InstrumentModels/Kerne.hpp"
#include "InstrumentModels/zupf/UmlaufTafel.hpp"
#include "InstrumentModels/zupf/ZupfKern.hpp"
#include "loop/Instrument.hpp"
#include "loop/KernDatei.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <filesystem>
#include <string>

namespace zupftest
{

/// Eine Tafel nur mit der gestimmten Liste (bis 34k-7d-4 die Tafel des Kerns sie traegt).
inline lumi::kern::Parametertafel tafelDerListe()
{
    lumi::kern::Parametertafel t;
    t.kern = "pluckedString";
    t.titel = "Plucked string";
    t.noteMin = 21;
    t.noteMax = 108;
    t.gruppen = {"Tunable"};
    lumi::kern::ParameterAngabe a = lumi::kern::zupf::umlaufTafelAngabe();
    a.gruppe = "Tunable";
    a.gestimmt = true;
    t.werte.push_back(a);
    return t;
}

/// Die Datei der gestimmten Tafel aller fuenf Instrumente.
inline std::filesystem::path umlaufDatei()
{
    return std::filesystem::path(__FILE__).parent_path() / "werte" / "zupf_umlauf.json";
}

/// Die Tafeln je Instrument aus `umlaufDatei` (der Block `instruments`).
inline QJsonObject gestimmteInstrumente()
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    return QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
}

/// Das Spiel der Vorlage `koerper` mit der gestimmten Tafel aus `werte/zupf_umlauf.json` (der Weg des Kerns).
inline lumi::kern::zupf::ZupfSpiel spielMitTafel(const std::string& koerper, const QJsonObject& instrumente)
{
    namespace kz = lumi::kern::zupf;
    const kz::Vorlage* v = nullptr;
    for (const kz::Vorlage& x : kz::vorlagen())
        if (x.name == koerper) v = &x;
    REQUIRE(v != nullptr);
    kz::ZupfSpiel s = v->spiel;
    s.umlauf = kz::umlaufTafelEintraege(
        lumi::loop::werteAusJson(tafelDerListe(), instrumente.value(QString::fromStdString(koerper)).toObject()).liste(kz::kUmlaufTafel));
    // S304 (RG1 a): die Tafel des 4' steht in der Datei als eigenes Instrument
    if (const QString vier = QString::fromStdString(koerper) + QStringLiteral("_four_foot"); s.hatRegister && instrumente.contains(vier))
        s.vierUmlauf = kz::umlaufTafelEintraege(
            lumi::loop::werteAusJson(tafelDerListe(), instrumente.value(vier).toObject()).liste(kz::kUmlaufTafel));
    return s;
}

/// Ein Instrument mit einer Kern-Schicht `pluckedString` aus der Vorlage mit gestimmter Tafel und Bezug. Den Saitensatz
/// uebernimmt es nicht (das tut `lumi::loop::uebernimmKernSaiten`, seit 34k-8e).
inline lumi::loop::Instrument zupfInstrument(const std::string& name, const QJsonObject& inst, const QString& koerper)
{
    namespace kz = lumi::kern::zupf;
    lumi::loop::Instrument i;
    i.schichten.resize(1);
    lumi::loop::Schicht& s = i.schichten.front();
    s.kernName = QStringLiteral("pluckedString");
    kz::ZupfSpiel spiel = spielMitTafel(name, inst);
    const lumi::kern::Werte w = kz::werteAus(spiel);
    spiel.ausgangBezug = lumi::kern::normiereNachTafel(lumi::kern::kerne(), "pluckedString", w);
    s.kernWerte = kz::werteAus(spiel);
    s.koerper = koerper;
    lumi::loop::richteSchicht(s);
    return i;
}

}  // namespace zupftest
