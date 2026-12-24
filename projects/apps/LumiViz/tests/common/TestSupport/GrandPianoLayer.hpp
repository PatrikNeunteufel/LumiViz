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

namespace grandpianotest
{

using lumi::core_models::hammer::HammerString;
using lumi::core_models::hammer::PedalValues;

/// Die Pedalwerte einer Kern-Schicht des Fluegels (Vorgaben, wenn ein Wert fehlt).
inline PedalValues pedalsOf(const lumi::loop::Layer& s)
{
    return lumi::core_models::hammer::pedalValuesFrom(s.coreValues);
}

/// Die Hammer-Saite einer Kern-Schicht des Fluegels.
inline HammerString stringOf(const lumi::loop::Layer& s)
{
    return lumi::core_models::hammer::stringFrom(s.coreValues);
}

/// Die Hammer-Saite in die Schicht schreiben (die Pedalwerte bleiben), gerichtet.
inline void setString(lumi::loop::Layer& s, const HammerString& stringIndex)
{
    s.coreName = QString::fromUtf8(lumi::core_models::hammer::kCoreName.data(), static_cast<qsizetype>(lumi::core_models::hammer::kCoreName.size()));
    s.coreValues = lumi::core_models::hammer::valuesFrom(stringIndex, pedalsOf(s));
    lumi::loop::sanitizeLayer(s);
}

/// Die erste Taste ohne Daempfer setzen (bis 34d `Tastatur::ungedaempftAb`, seit FU2 a in der Tafel).
inline void setUndampedFrom(lumi::loop::Layer& s, int key)
{
    PedalValues p = pedalsOf(s);
    p.undampedFrom = key;
    s.coreValues = lumi::core_models::hammer::valuesFrom(stringOf(s), p);
    lumi::loop::sanitizeLayer(s);
}

/// Eine Kern-Schicht des Fluegels: die Saite (Vorgabe ohne Angabe), der Koerper (leer = ohne), die erste Taste ohne
/// Daempfer.
inline lumi::loop::Layer grandPianoLayer(const HammerString& stringIndex = lumi::core_models::hammer::defaultHammerString(),
                                          const QString& body = {},
                                          int undampedFrom = lumi::core_models::hammer::kDefaultUndampedFrom)
{
    lumi::loop::Layer s;
    s.bodyRef = body;
    PedalValues p;
    p.undampedFrom = undampedFrom;
    s.coreName = QString::fromUtf8(lumi::core_models::hammer::kCoreName.data(), static_cast<qsizetype>(lumi::core_models::hammer::kCoreName.size()));
    s.coreValues = lumi::core_models::hammer::valuesFrom(stringIndex, p);
    lumi::loop::sanitizeLayer(s);
    return s;
}

}  // namespace fluegeltest
