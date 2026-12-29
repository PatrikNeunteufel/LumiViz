/**
 ****************************************************************************************
 * @file   BowInstrument.hpp
 * @brief  Tests: an instrument with the core `bowedString` from a preset, with the tuned way of the strength from
 *         `werte/bow_path.json` and its body (stage 36-8e)
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include "TestPaths.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/Cores.hpp"
#include "InstrumentModels/bow/BowCore.hpp"
#include "loop/CoreFile.hpp"
#include "loop/Instrument.hpp"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <algorithm>
#include <string>
#include <variant>

namespace bowtest
{

/// Where the tuned ways of a preset are: in the repo, for the double bass only on this computer (BO16 a, 36-10d).
inline QString tunedWaysFile(const std::string& name)
{
    if (name == "double_bass") return QStringLiteral("asset/loop/local/bow_path.json");
    return QString::fromStdString((testpaths::folder() / "werte" / "bow_path.json").string());
}

/// `violin`, `viola`, `cello` or, where its files are, `double_bass`.
inline lumi::loop::Instrument bowedInstrument(const std::string& name)
{
    namespace kb = lumi::core_models::bow;
    const kb::Preset* preset = nullptr;
    for (const kb::Preset& p : kb::templates())
        if (p.name == name) preset = &p;
    REQUIRE(preset != nullptr);
    QFile file(tunedWaysFile(name));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject tuned =
        QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject().value(QString::fromStdString(name)).toObject();
    lumi::core_models::ParameterTable table = kb::coreType().table;
    std::erase_if(table.values, [](const lumi::core_models::ParameterSpec& a) { return !a.tuned && a.name != kb::kBodyChecksum; });
    lumi::core_models::Values values = kb::valuesOf(*preset);
    for (const auto& [field, value] : lumi::loop::valuesFromJson(table, tuned).fields) values.set(field, value);
    // the file carries no fingerprints: they are those of a tuning just made
    for (const lumi::core_models::ParameterSpec& a : table.values)
        if (a.tuned) values.rememberFingerprint(a.name, lumi::core_models::inputsFingerprint(kb::coreType().table, values, a.name));
    std::sort(values.tunedFrom.begin(), values.tunedFrom.end());  // as a file gives them back
    kb::BowPerformance performance = kb::performanceFrom(values);
    REQUIRE_FALSE(performance.path.empty());
    values.set(std::string(kb::kReference), lumi::core_models::normalizeByTable(lumi::core_models::cores(), std::string(kb::kCoreName), values));

    lumi::loop::Instrument i;
    i.layers.resize(1);
    lumi::loop::Layer& s = i.layers.front();
    s.coreName = QString::fromLatin1(kb::kCoreName.data(), static_cast<qsizetype>(kb::kCoreName.size()));
    s.coreValues = values;
    s.bodyRef = name == "violin" ? QStringLiteral("lib:violin_stoppani") : QStringLiteral("lib:") + QString::fromStdString(name);
    std::vector<std::string> errors;
    lumi::loop::sanitizeLayer(s, &errors);
    CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    lumi::loop::adoptCoreStrings(i);
    return i;
}

/// Since 36-9d: the first violins as a section — the violin with `players` players, who take the three violin bodies in turn
/// (BO39 a), each body with its own tuned way of the strength.
inline lumi::loop::Instrument violinSection(int players)
{
    namespace kb = lumi::core_models::bow;
    const lumi::core_models::CoreType& type = kb::coreType();
    lumi::loop::Instrument i = bowedInstrument("violin");
    lumi::loop::Layer& s = i.layers.front();
    s.coreValues.set("sectionPlayers", static_cast<std::int64_t>(players));
    QFile file(QString::fromStdString((testpaths::folder() / "werte" / "bow_path.json").string()));
    REQUIRE(file.open(QIODevice::ReadOnly));
    const QJsonObject all = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("instruments")).toObject();
    const lumi::core_models::ParameterTable table = lumi::loop::perBodyTable(type);
    for (const char* name : {"violin_levaggi", "violin_klimke"})
    {
        lumi::core_models::Values there = s.coreValues;
        for (const auto& [field, value] : lumi::loop::valuesFromJson(table, all.value(QLatin1String(name)).toObject()).fields) there.set(field, value);
        for (const lumi::core_models::ParameterSpec& a : table.values)
            if (a.tuned) there.rememberFingerprint(a.name, lumi::core_models::inputsFingerprint(type.table, there, a.name));
        std::sort(there.tunedFrom.begin(), there.tunedFrom.end());
        s.otherBodies.push_back({QStringLiteral("lib:") + QLatin1String(name), lumi::core_models::perBodyOf(type, there)});
    }
    std::vector<std::string> errors;
    lumi::loop::sanitizeLayer(s, &errors);
    CHECK_MESSAGE(errors.empty(), (errors.empty() ? std::string() : errors.front()));
    return i;
}

}  // namespace bowtest
