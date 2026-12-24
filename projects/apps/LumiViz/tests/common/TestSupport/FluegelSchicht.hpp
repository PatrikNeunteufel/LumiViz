/**
 ****************************************************************************************
 * @file   FluegelSchicht.hpp
 * @brief  Tests: eine Kern-Schicht des Fluegels bauen und lesen (Stufe 34d, IK2-4 a, FU1 a, FU2 a)
 *
 * @details
 * Bis S175 trug eine Schicht `hammerSaite` (mit dem Boden darin) und die Tastatur `ungedaempftAb`. Seit 34d ist der
 * Fluegel der Kern `hammerString`: die Werte stehen in `Schicht::kernWerte` (Tafel des Kerns), der Koerper in
 * `Schicht::koerper`. Diese Hilfen bauen eine solche Schicht aus einer `HammerSaite` und lesen sie zurueck — ein Test,
 * der die Saite aendert, schreibt sie mit `setzeSaite` zurueck.
 ****************************************************************************************
 */
#pragma once

#include "InstrumentModels/hammer/HammerCore.hpp"
#include "loop/Instrument.hpp"

#include <QString>

namespace fluegeltest
{

using lumi::core_models::hammer::HammerString;
using lumi::core_models::hammer::PedalValues;

/// Die Pedalwerte einer Kern-Schicht des Fluegels (Vorgaben, wenn ein Wert fehlt).
inline PedalValues pedaleVon(const lumi::loop::Schicht& s)
{
    return lumi::core_models::hammer::pedalValuesFrom(s.kernWerte);
}

/// Die Hammer-Saite einer Kern-Schicht des Fluegels.
inline HammerString saiteVon(const lumi::loop::Schicht& s)
{
    return lumi::core_models::hammer::stringFrom(s.kernWerte);
}

/// Die Hammer-Saite in die Schicht schreiben (die Pedalwerte bleiben), gerichtet.
inline void setzeSaite(lumi::loop::Schicht& s, const HammerString& saite)
{
    s.kernName = QString::fromUtf8(lumi::core_models::hammer::kCoreName.data(), static_cast<qsizetype>(lumi::core_models::hammer::kCoreName.size()));
    s.kernWerte = lumi::core_models::hammer::valuesFrom(saite, pedaleVon(s));
    lumi::loop::richteSchicht(s);
}

/// Die erste Taste ohne Daempfer setzen (bis 34d `Tastatur::ungedaempftAb`, seit FU2 a in der Tafel).
inline void setzeUngedaempftAb(lumi::loop::Schicht& s, int taste)
{
    PedalValues p = pedaleVon(s);
    p.undampedFrom = taste;
    s.kernWerte = lumi::core_models::hammer::valuesFrom(saiteVon(s), p);
    lumi::loop::richteSchicht(s);
}

/// Eine Kern-Schicht des Fluegels: die Saite (Vorgabe ohne Angabe), der Koerper (leer = ohne), die erste Taste ohne
/// Daempfer.
inline lumi::loop::Schicht fluegelSchicht(const HammerString& saite = lumi::core_models::hammer::defaultHammerString(),
                                          const QString& koerper = {},
                                          int ungedaempftAb = lumi::core_models::hammer::kDefaultUndampedFrom)
{
    lumi::loop::Schicht s;
    s.koerper = koerper;
    PedalValues p;
    p.undampedFrom = ungedaempftAb;
    s.kernName = QString::fromUtf8(lumi::core_models::hammer::kCoreName.data(), static_cast<qsizetype>(lumi::core_models::hammer::kCoreName.size()));
    s.kernWerte = lumi::core_models::hammer::valuesFrom(saite, p);
    lumi::loop::richteSchicht(s);
    return s;
}

}  // namespace fluegeltest
