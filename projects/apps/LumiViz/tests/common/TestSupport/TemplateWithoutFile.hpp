/**
 ****************************************************************************************
 * @file   TemplateWithoutFile.hpp
 * @brief  Tests: a preset without a bundled file (Deluxe) like a file of the program (S186, LG1 a)
 *
 * @author Patrik Neunteufel
 * @date   November 2026
 *
 * @details
 * Hammered dulcimer, cimbalom (`struckString`, KL1 a) and the steel drum (`bar`, KS4 a) are not shipped, but enter the
 * listening lists of LumiViz (LG1 a). `asFromFile` turns the instrument that the writer of the test builds (without
 * tuned values and reference) into what `InstrumentTuneTool <file> --all --reference` makes of it, and loads it
 * via `alsJson`/`fromJson` as the program loads a file — the sounds are those of a file that does not exist.
 ****************************************************************************************
 */
#pragma once

#include <doctest.h>

#include "InstrumentMeasure/Tuning.hpp"
#include "InstrumentModels/Cores.hpp"
#include "loop/Instrument.hpp"

#include <QJsonObject>
#include <QString>

#include <string>

namespace preset
{

/// The instrument tuned and with reference, as if read from a file; `name` becomes its name (id of the sounds).
inline lumi::loop::Instrument asFromFile(lumi::loop::Instrument raw, const QString& name)
{
    for (lumi::loop::Layer& s : raw.layers)
    {
        if (!lumi::loop::isCoreLayer(s)) continue;
        const lumi::measure::TuningReport b = lumi::measure::tuneAndNormalize(lumi::core_models::cores(), lumi::measure::tuners(),
                                                                               s.coreName.toStdString(), s.coreValues, true, true);
        for (const std::string& e : b.errorText) FAIL_CHECK(name.toStdString() << ": " << e);
    }
    lumi::loop::Instrument i;
    REQUIRE_MESSAGE(lumi::loop::fromJson(lumi::loop::alsJson(raw), i), name.toStdString() << " not readable after tuning");
    i.name = name;
    return i;
}

}  // namespace preset
