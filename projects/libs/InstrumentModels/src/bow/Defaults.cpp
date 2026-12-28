/**
 * @file Defaults.cpp
 * @brief InstrumentModels, family 3: violin, viola, cello and double bass as performances (sources in the table, `BowCore.cpp`)
 */
#include "InstrumentModels/bow/Bow.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace lumi::core_models::bow
{

namespace
{
BowPerformance performanceOf(std::string name, Instrument instrument, double forceLimit, double cent, double db)
{
    BowPerformance s;
    s.name = std::move(name);
    const auto strings = stringsOf(instrument);
    s.strings.assign(strings.begin(), strings.end());
    s.noteMin = s.strings.front().openKey;
    s.noteMax = 0;
    for (const InstrumentString& x : s.strings) s.noteMax = std::max(s.noteMax, x.openKey + x.highest);
    s.forceLimit = forceLimit;
    s.fluctuationCent = cent;
    s.fluctuationDb = db;
    return s;
}
}  // namespace

BowPerformance defaultViolin() { return performanceOf("violin", Instrument::Violin, 3.0, 3.5, 1.7); }
BowPerformance defaultViola() { return performanceOf("viola", Instrument::Viola, 3.5, 1.9, 1.55); }
BowPerformance defaultCello() { return performanceOf("cello", Instrument::Cello, 4.0, 3.1, 1.65); }
BowPerformance defaultBass() { return performanceOf("double_bass", Instrument::Bass, 8.0, 4.0, 1.45); }

}  // namespace lumi::core_models::bow
