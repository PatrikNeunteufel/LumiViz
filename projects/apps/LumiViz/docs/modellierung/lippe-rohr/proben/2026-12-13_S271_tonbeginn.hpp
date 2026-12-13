// S271, 34m-8 Tonbeginn (TB1 a): Schalter der Probe am Kern lipReed — gesetzt von `2026-12-13_S271_tonbeginn.cpp`,
// gelesen von der Kopie `2026-12-13_S271_tonbeginn_blech.cpp` (ohne Schalter Bit fuer Bit wie der Kern, Stand ec86ca0a).
#pragma once

#include <vector>

namespace lumi::kern::blech
{

struct Tonbeginn
{
    bool kosinus = false;       ///< Anstieg als halbe Kosinuswelle statt linear (fuer die lineare Wachstumsrate)
    double stossFaktor = 1.0;   ///< Ueberschwinger: Blasdruck beim Loesen mal diesem Faktor, linear zurueck in stossS
    double stossS = 0.02;
    double y0 = 0.0, v0 = 0.0;  ///< Anfangszustand der Lippe (m, m/s)
    std::vector<double>* lippe = nullptr;  ///< Spur y je Frame
};
extern thread_local Tonbeginn tonbeginn;

}  // namespace lumi::kern::blech
