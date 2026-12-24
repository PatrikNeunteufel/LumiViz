/**
 * @file Kerne.cpp
 * @brief InstrumentModels: die Fabrik der eingebauten Kerne (BK1 a)
 */
#include "InstrumentModels/Cores.hpp"

#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "InstrumentModels/drum/DrumCore.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"

#include <cassert>
#include <string>
#include <vector>

namespace lumi::core_models
{

const Factory& cores()
{
    static const Factory builtIn = [] {
        Factory f;
        [[maybe_unused]] const std::vector<std::string> errorText = f.registerType(hammer::coreType());
        assert(errorText.empty());
        [[maybe_unused]] const std::vector<std::string> errorsToneBar = f.registerType(tonebar::coreType());  // 34g: Klasse 4
        assert(errorsToneBar.empty());
        [[maybe_unused]] const std::vector<std::string> errorsDrum = f.registerType(drum::coreType());  // 34h: Klasse 5
        assert(errorsDrum.empty());
        [[maybe_unused]] const std::vector<std::string> errorsString = f.registerType(struckstring::coreType());  // 34i: Klasse 1 Rest
        assert(errorsString.empty());
        [[maybe_unused]] const std::vector<std::string> errorsReed = f.registerType(reed::coreType());  // 34j: Klasse 10
        assert(errorsReed.empty());
        [[maybe_unused]] const std::vector<std::string> errorsPluck = f.registerType(pluck::coreType());  // 34k: Klasse 2
        assert(errorsPluck.empty());
        [[maybe_unused]] const std::vector<std::string> errorsBrass = f.registerType(brass::coreType());  // 34m: Klasse 7
        assert(errorsBrass.empty());
        return f;
    }();
    return builtIn;
}

}  // namespace lumi::kern
