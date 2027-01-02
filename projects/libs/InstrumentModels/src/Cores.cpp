/**
 * @file Cores.cpp
 * @brief InstrumentModels: the factory of the built-in cores (BK1 a)
 */
#include "InstrumentModels/Cores.hpp"

#include "InstrumentModels/bow/BowCore.hpp"
#include "InstrumentModels/brass/BrassCore.hpp"
#include "InstrumentModels/hammer/HammerCore.hpp"
#include "InstrumentModels/struckstring/StruckStringCore.hpp"
#include "InstrumentModels/tonebar/ToneBarCore.hpp"
#include "InstrumentModels/drum/DrumCore.hpp"
#include "InstrumentModels/reed/ReedCore.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"
#include "InstrumentModels/woodwind/JetPipeCore.hpp"
#include "InstrumentModels/woodwind/ReedPipeCore.hpp"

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
        [[maybe_unused]] const std::vector<std::string> errorsToneBar = f.registerType(tonebar::coreType());  // 34g: family 4
        assert(errorsToneBar.empty());
        [[maybe_unused]] const std::vector<std::string> errorsDrum = f.registerType(drum::coreType());  // 34h: family 5
        assert(errorsDrum.empty());
        [[maybe_unused]] const std::vector<std::string> errorsString = f.registerType(struckstring::coreType());  // 34i: family 1 rest
        assert(errorsString.empty());
        [[maybe_unused]] const std::vector<std::string> errorsReed = f.registerType(reed::coreType());  // 34j: family 10
        assert(errorsReed.empty());
        [[maybe_unused]] const std::vector<std::string> errorsPluck = f.registerType(pluck::coreType());  // 34k: family 2
        assert(errorsPluck.empty());
        [[maybe_unused]] const std::vector<std::string> errorsBrass = f.registerType(brass::coreType());  // 34m: family 7
        assert(errorsBrass.empty());
        [[maybe_unused]] const std::vector<std::string> errorsBow = f.registerType(bow::coreType());  // 36-7: family 3
        assert(errorsBow.empty());
        [[maybe_unused]] const std::vector<std::string> errorsReedPipe = f.registerType(woodwind::coreType());  // 37-7: family 8
        assert(errorsReedPipe.empty());
        [[maybe_unused]] const std::vector<std::string> errorsJetPipe = f.registerType(woodwind::jet::coreType());  // 38-7: family 9
        assert(errorsJetPipe.empty());
        return f;
    }();
    return builtIn;
}

}  // namespace lumi::core_models
