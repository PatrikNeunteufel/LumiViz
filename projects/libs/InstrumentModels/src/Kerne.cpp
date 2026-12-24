/**
 * @file Kerne.cpp
 * @brief InstrumentModels: die Fabrik der eingebauten Kerne (BK1 a)
 */
#include "InstrumentModels/Kerne.hpp"

#include "InstrumentModels/blech/BlechKern.hpp"
#include "InstrumentModels/hammer/HammerKern.hpp"
#include "InstrumentModels/saite/SaiteKern.hpp"
#include "InstrumentModels/stab/StabKern.hpp"
#include "InstrumentModels/trommel/TrommelKern.hpp"
#include "InstrumentModels/zunge/ZungeKern.hpp"
#include "InstrumentModels/zupf/ZupfKern.hpp"

#include <cassert>
#include <string>
#include <vector>

namespace lumi::core_models
{

const Factory& kerne()
{
    static const Factory eingebaut = [] {
        Factory f;
        [[maybe_unused]] const std::vector<std::string> fehler = f.registerType(hammer::kernTyp());
        assert(fehler.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerStab = f.registerType(stab::kernTyp());  // 34g: Klasse 4
        assert(fehlerStab.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerTrommel = f.registerType(trommel::kernTyp());  // 34h: Klasse 5
        assert(fehlerTrommel.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerSaite = f.registerType(saite::kernTyp());  // 34i: Klasse 1 Rest
        assert(fehlerSaite.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerZunge = f.registerType(zunge::kernTyp());  // 34j: Klasse 10
        assert(fehlerZunge.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerZupf = f.registerType(zupf::kernTyp());  // 34k: Klasse 2
        assert(fehlerZupf.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerBlech = f.registerType(blech::kernTyp());  // 34m: Klasse 7
        assert(fehlerBlech.empty());
        return f;
    }();
    return eingebaut;
}

}  // namespace lumi::kern
