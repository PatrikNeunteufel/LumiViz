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

#include "TestPfade.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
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
inline lumi::core_models::ParameterTable tafelDerListe()
{
    lumi::core_models::ParameterTable t;
    t.core = "pluckedString";
    t.title = "Plucked string";
    t.noteMin = 21;
    t.noteMax = 108;
    t.groups = {"Tunable"};
    lumi::core_models::ParameterSpec a = lumi::core_models::pluck::roundTripTableSpec();
    a.group = "Tunable";
    a.tuned = true;
    t.values.push_back(a);
    return t;
}

/// Die Datei der gestimmten Tafel aller fuenf Instrumente.
inline std::filesystem::path umlaufDatei()
{
    return testpfade::ordner() / "werte" / "zupf_umlauf.json";
}

/// Die Tafeln je Instrument aus `umlaufDatei` (der Block `instruments`).
inline QJsonObject gestimmteInstrumente()
{
    QFile datei(QString::fromStdString(umlaufDatei().string()));
    REQUIRE(datei.open(QIODevice::ReadOnly));
    return QJsonDocument::fromJson(datei.readAll()).object().value(QStringLiteral("instruments")).toObject();
}

/// Das Spiel der Vorlage `koerper` mit der gestimmten Tafel aus `werte/zupf_umlauf.json` (der Weg des Kerns).
inline lumi::core_models::pluck::PluckPerformance spielMitTafel(const std::string& koerper, const QJsonObject& instrumente)
{
    namespace kz = lumi::core_models::pluck;
    const kz::Preset* v = nullptr;
    for (const kz::Preset& x : kz::templates())
        if (x.name == koerper) v = &x;
    REQUIRE(v != nullptr);
    kz::PluckPerformance s = v->performance;
    s.roundTrip = kz::roundTripTableEntries(
        lumi::loop::werteAusJson(tafelDerListe(), instrumente.value(QString::fromStdString(koerper)).toObject()).list(kz::kRoundTripTable));
    // S304 (RG1 a): die Tafel des 4' steht in der Datei als eigenes Instrument
    if (const QString vier = QString::fromStdString(koerper) + QStringLiteral("_four_foot"); s.hasRegisters && instrumente.contains(vier))
        s.fourRoundTrip = kz::roundTripTableEntries(
            lumi::loop::werteAusJson(tafelDerListe(), instrumente.value(vier).toObject()).list(kz::kRoundTripTable));
    return s;
}

/// Ein Instrument mit einer Kern-Schicht `pluckedString` aus der Vorlage mit gestimmter Tafel und Bezug. Den Saitensatz
/// uebernimmt es nicht (das tut `lumi::loop::uebernimmKernSaiten`, seit 34k-8e).
inline lumi::loop::Instrument zupfInstrument(const std::string& name, const QJsonObject& inst, const QString& koerper)
{
    namespace kz = lumi::core_models::pluck;
    lumi::loop::Instrument i;
    i.schichten.resize(1);
    lumi::loop::Schicht& s = i.schichten.front();
    s.kernName = QStringLiteral("pluckedString");
    kz::PluckPerformance spiel = spielMitTafel(name, inst);
    const lumi::core_models::Values w = kz::valuesFrom(spiel);
    spiel.outputReference = lumi::core_models::normalizeByTable(lumi::core_models::cores(), "pluckedString", w);
    s.kernWerte = kz::valuesFrom(spiel);
    s.koerper = koerper;
    lumi::loop::richteSchicht(s);
    return i;
}

}  // namespace zupftest
