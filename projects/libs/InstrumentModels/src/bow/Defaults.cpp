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
BowPerformance performanceOf(std::string name, Instrument instrument, double forceLimit, double cent, double db, double muteMass, double pluckForce, double tremoloRate)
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
    s.muteMass = muteMass;
    s.pluckForce = pluckForce;
    s.tremoloRate = tremoloRate;
    return s;
}
}  // namespace

BowPerformance defaultViolin() { return performanceOf("violin", Instrument::Violin, 3.0, 3.5, 1.7, 0.0064, 6.0, 12.5); }
BowPerformance defaultViola() { return performanceOf("viola", Instrument::Viola, 3.5, 1.9, 1.55, 0.0084, 7.0, 10.0); }
BowPerformance defaultCello()
{
    BowPerformance s = performanceOf("cello", Instrument::Cello, 4.0, 3.1, 1.65, 0.006, 14.0, 10.0);
    // the median of six cellists (Zenodo 17207713): 132 mm and 17.6 mm on 695 mm
    s.tasto = 0.19;
    s.ponticello = 0.0253;
    return s;
}
BowPerformance defaultBass() { return performanceOf("double_bass", Instrument::Bass, 8.0, 4.0, 1.45, 0.012, 27.0, 10.0); }

}  // namespace lumi::core_models::bow
