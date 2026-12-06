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

namespace lumi::kern
{

const Fabrik& kerne()
{
    static const Fabrik eingebaut = [] {
        Fabrik f;
        [[maybe_unused]] const std::vector<std::string> fehler = f.registriere(hammer::kernTyp());
        assert(fehler.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerStab = f.registriere(stab::kernTyp());  // 34g: Klasse 4
        assert(fehlerStab.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerTrommel = f.registriere(trommel::kernTyp());  // 34h: Klasse 5
        assert(fehlerTrommel.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerSaite = f.registriere(saite::kernTyp());  // 34i: Klasse 1 Rest
        assert(fehlerSaite.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerZunge = f.registriere(zunge::kernTyp());  // 34j: Klasse 10
        assert(fehlerZunge.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerZupf = f.registriere(zupf::kernTyp());  // 34k: Klasse 2
        assert(fehlerZupf.empty());
        [[maybe_unused]] const std::vector<std::string> fehlerBlech = f.registriere(blech::kernTyp());  // 34m: Klasse 7
        assert(fehlerBlech.empty());
        return f;
    }();
    return eingebaut;
}

}  // namespace lumi::kern
