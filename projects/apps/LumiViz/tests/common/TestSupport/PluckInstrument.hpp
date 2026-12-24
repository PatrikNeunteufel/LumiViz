/**
 ****************************************************************************************
 * @file   PluckInstrument.hpp
 * @brief  Tests: an instrument with the core `pluckedString` from a preset, with the tuned table
 *         from `werte/zupf_umlauf.json` (stage 34k-7d, 34k-7e; shared since 34k-8e)
 *
 * @details
 * Until 34k-8e these helpers were in `test_InstrumentModelsPluckReference.cpp`. The app cases for 34k-8e
 * (`test_LoopPluckCore.cpp`) build the same instrument: a core layer `pluckedString` from the preset, the table of the
 * round-trip filter from the file of the tests, the reference of the output after the table.
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "loop/Instrument.hpp"
#include "loop/CoreFile.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <filesystem>
#include <string>

namespace plucktest
{

/// A table with only the tuned list (until 34k-7d-4, when the table of the core carries it).
inline lumi::core_models::ParameterTable tableOfList()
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

/// The file of the tuned table of all five instruments.
inline std::filesystem::path roundTripFile()
{
    return testpaths::folder() / "werte" / "zupf_umlauf.json";
}

/// The tables per instrument from `roundTripFile` (the block `instruments`).
inline QJsonObject tunedInstruments()
{
    QFile file(QString::fromStdString(roundTripFile().string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    return QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
}

/// The performance of the preset `body` with the tuned table from `werte/zupf_umlauf.json` (the path of the core).
inline lumi::core_models::pluck::PluckPerformance performanceWithTable(const std::string& body, const QJsonObject& instruments)
{
    namespace kz = lumi::core_models::pluck;
    const kz::Preset* v = nullptr;
    for (const kz::Preset& x : kz::templates())
        if (x.name == body) v = &x;
    REQUIRE(v != nullptr);
    kz::PluckPerformance s = v->performance;
    s.roundTrip = kz::roundTripTableEntries(
        lumi::loop::valuesFromJson(tableOfList(), instruments.value(QString::fromStdString(body)).toObject()).list(kz::kRoundTripTable));
    // S304 (RG1 a): the table of the 4' is in the file as an instrument of its own
    if (const QString four = QString::fromStdString(body) + QStringLiteral("_four_foot"); s.hasRegisters && instruments.contains(four))
        s.fourRoundTrip = kz::roundTripTableEntries(
            lumi::loop::valuesFromJson(tableOfList(), instruments.value(four).toObject()).list(kz::kRoundTripTable));
    return s;
}

/// An instrument with a core layer `pluckedString` from the preset with tuned table and reference. It does not adopt
/// the string set (`lumi::loop::adoptCoreStrings` does that, since 34k-8e).
inline lumi::loop::Instrument pluckInstrument(const std::string& name, const QJsonObject& inst, const QString& body)
{
    namespace kz = lumi::core_models::pluck;
    lumi::loop::Instrument i;
    i.layers.resize(1);
    lumi::loop::Layer& s = i.layers.front();
    s.coreName = QStringLiteral("pluckedString");
    kz::PluckPerformance performance = performanceWithTable(name, inst);
    const lumi::core_models::Values w = kz::valuesFrom(performance);
    performance.outputReference = lumi::core_models::normalizeByTable(lumi::core_models::cores(), "pluckedString", w);
    s.coreValues = kz::valuesFrom(performance);
    s.bodyRef = body;
    lumi::loop::sanitizeLayer(s);
    return i;
}

}  // namespace plucktest
