/**
 * @file Strings.hpp
 * @brief InstrumentModels, family 3 (bow and string): the strings of violin, viola, cello and double bass
 *        (Instrumente_IC_Konzept.md stage 36-4, BO7 a, BO8 a, BO9 a)
 *
 * Tension and mass: violin Pickering 1985 p. 7 (measured), cello Mansour 2016 Tab. 2.1 (measured), viola and double bass
 * from the maker's tension (catalogue Thomastik). Bending stiffness, losses after Valette and torsion with their sources
 * and what is transferred rather than measured: `docs/modellierung/bogen-saite/2026-12-27_S313_saiten.md` §2 to §5. The
 * losses are those of the open string alone; what the body takes comes with the body, what the finger takes with `Finger`.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/bow/BowedString.hpp"

#include <span>

namespace lumi::core_models::bow
{

enum class Instrument { Violin, Viola, Cello, Bass };

struct InstrumentString
{
    int openKey = 0;       ///< MIDI of the open string
    int highest = 24;      ///< the highest semitone above the open string (BO9 a)
    double length = 0.0;   ///< the open string, m
    roundtrip::StringValues values;
    Torsion torsion;
};

/// The four strings of the instrument, the lowest first.
[[nodiscard]] std::span<const InstrumentString> stringsOf(Instrument instrument);

}  // namespace lumi::core_models::bow
