/**
 ****************************************************************************************
 * @file   GrandPianoLayer.hpp
 * @brief  Tests: build and read a core layer of the grand piano (stage 34d, IK2-4 a, FU1 a, FU2 a)
 *
 * @details
 * Until S175 a layer carried `hammerSaite` (with the soundboard in it) and the keyboard `undampedFrom`. Since 34d the
 * grand piano is the core `hammerString`: the values are in `Layer::coreValues` (parameter table of the core), the body in
 * `Layer::body`. These helpers build such a layer from a `HammerString` and read it back — a test
 * that changes the string writes it back with `setString`.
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

/// The pedal values of a core layer of the grand piano (defaults where a value is missing).
inline PedalValues pedalsOf(const lumi::loop::Layer& s)
{
    return lumi::core_models::hammer::pedalValuesFrom(s.coreValues);
}

/// The hammer string of a core layer of the grand piano.
inline HammerString stringOf(const lumi::loop::Layer& s)
{
    return lumi::core_models::hammer::stringFrom(s.coreValues);
}

/// Writes the hammer string into the layer (the pedal values stay), sanitized.
inline void setString(lumi::loop::Layer& s, const HammerString& stringIndex)
{
    s.coreName = QString::fromUtf8(lumi::core_models::hammer::kCoreName.data(), static_cast<qsizetype>(lumi::core_models::hammer::kCoreName.size()));
    s.coreValues = lumi::core_models::hammer::valuesFrom(stringIndex, pedalsOf(s));
    lumi::loop::sanitizeLayer(s);
}

/// Sets the first key without a damper (until 34d `Keyboard::undampedFrom`, since FU2 a in the parameter table).
inline void setUndampedFrom(lumi::loop::Layer& s, int key)
{
    PedalValues p = pedalsOf(s);
    p.undampedFrom = key;
    s.coreValues = lumi::core_models::hammer::valuesFrom(stringOf(s), p);
    lumi::loop::sanitizeLayer(s);
}

/// A core layer of the grand piano: the string (default if not given), the body (empty = none), the first key without a
/// damper.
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

}  // namespace grandpianotest
