/**
 * @file Strings.hpp
 * @brief InstrumentModels, core `pluckedString` algorithm version 2: the strings of the five instruments
 *        (Instrumente_IC_Konzept.md GZ1-1 a, GZ2 a, KQ2 a, KQ4 a, KQ5 a, KQ22 a; derivation
 *        `docs/modellierung/gezupfte-saite/2026-11-18_S205_herleitung.md` §2; subplan 34k-7d-3)
 *
 * Per string the values of the wavenumber (`roundTrip::StringValues`: tension, mass per length, bending stiffness,
 * losses; monofilament with diameter and density, otherwise after Valette) — the same numbers as the test bench S199
 * and the reference file `werte/zupf_pruefstand.txt` (`proben/2026-11-26_S222_bezug_zupf.py`):
 *
 * - **Harp** (per key, KQ22 a): 46 strings after Bell 1988 Tab. 2.1 (nylon 00–8, gut 9–33) and Tab. 2.2 (metal 34–44:
 *   steel core, copper as a solid ring — assumption; bending from the core, losses fitted to the VCSL and TU harps
 *   below the limit from Le Carrou et al. 2009, HM2 a); E from the stress (Woodhouse & Lynch-Aird 2019 Tab. I, Eq. 16,
 *   17). The white key is its string shortened by one semitone (pedal in the middle), the black key the string below
 *   shortened by two, the lowest key the lowest string open.
 * - **Harpsichord** (per key, KQ2 a, GZ12 a): one 8′, scale length of the Taskin 1769 at eleven keys, logarithmic in
 *   between; wire after Di Veroli per range (density and E assumption); loss: air after Stokes, bending η_E = 0.001
 *   (assumption).
 * - **Guitar** (per string, GZ1-1 a): Woodhouse et al. 2012 Tab. I, set (a) nylon, scale length 650 mm, 19 frets.
 * - **Lute** (per course, KQ4 a): 8 courses in G after Woodhouse & Lynch-Aird 2019 Tab. II, scale length 625 mm, 12
 *   frets; courses 1–3 with octave string, unisons detuned against each other by ±2 cents (the length).
 * - **Oud** (per course, KQ5 a): D'Addario EJ95A (manufacturer), scale length 600 mm (assumption), 12 frets; wound
 *   strings with bending stiffness and losses of the guitar basses (transferred); unisons detuned by ±1.5 cents.
 *
 * Every string is tuned through its tension (EK1 a, S231): its first partial with stiffness lies, on the rigid bridge,
 * at the equal-tempered pitch of its open length (`tunedByTension`), the harp in the ♭ position that it has in Bell. The
 * sources give rounded values (Bell whole hertz, Woodhouse et al. 2012 rounded T and m); mass, bending stiffness and losses
 * stay as they follow from the source.
 *
 * The table of the core (34k-7d-4) carries them as curves per key (harp, harpsichord) or as a string set (the others).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/common/RoundTrip.hpp"

#include <optional>
#include <vector>

namespace lumi::core_models::pluck
{

using roundtrip::StringValues;

/// A string of a key (harp, harpsichord): its values, its vibrating length, the pluck point, the key of its bridge point
/// in the body.
struct KeyString
{
    StringValues values;
    double length = 0.0;   ///< m
    double pluckPoint = 0.0;  ///< m from the bridge: harp 0.36 of the length (Chadefaux et al. 2012), harpsichord after
                              ///< Taskin 1769
    int bridgeKey = -1;
};

/// The string of the key on the harp (KQ22 a), or `std::nullopt` outside the key range.
[[nodiscard]] std::optional<KeyString> harpString(int key);
/// The string of the key on the harpsichord (keys 29–89).
[[nodiscard]] KeyString harpsichordString(int key);
/// S304 (GZ12 a, RG3 a): the 4' string of the same key (sounds one octave higher). Scale length after Hubbard / Di
/// Veroli at six keys, logarithmic in between (matches Taskin 1769: c 605, c' 337, c'' 163 mm); wire of the Taskin 1769
/// after Di Veroli Tab. 7, 8; pluck point: the share of the 8' of the same key times the ratio of the shares 4' / 8' on
/// a Ruckers copy (Fletcher & Beebe 2010 Fig. 8.4), at most the middle.
[[nodiscard]] KeyString harpsichordFourFoot(int key);

/// A string of a course.
struct CourseString
{
    StringValues values;
    int octave = 0;              ///< semitones above the course (octave string 12)
    double lengthFactor = 1.0;  ///< detuned within the unison: the open length is scaleLength · lengthFactor
};

/// A course (a string of the set as the app counts it).
struct StringCourse
{
    int openNote = 0;  ///< MIDI of the open string
    /// GS-4-2 a (S261): the bridge point of the body to which the course is attached (the key under which the body
    /// lists it) — in standard tuning the open string; a retuned string stays attached at the place of its string
    /// (value `bridgeKeys`)
    int bridgeKey = 0;
    std::vector<CourseString> strings;
};

/// A string set (guitar, lute, oud): scale length, number of frets, the courses from the lowest up.
struct StringSet
{
    double scaleLength = 0.0;
    int frets = 0;
    /// since 34k-8b (ZG2 a, GZ1-1 a): without frets (the oud) — `frets` is then the span of the hand in semitones; for
    /// the held tone it changes nothing (the round-trip table does not depend on it), a slide glides continuously
    bool fretless = false;
    std::vector<StringCourse> courses;
};

[[nodiscard]] StringSet guitarStringSet();
/// GS-4-1 a (S261): the guitar with the sixth string in D (Tárrega, *Capricho árabe*: "6.ª en ré") — the same string,
/// tuned to D2 through its tension (EK1 a), at the bridge point of the E string (GS-4-2 a)
[[nodiscard]] StringSet guitar6DStringSet();
[[nodiscard]] StringSet luteStringSet();
[[nodiscard]] StringSet oudStringSet();

/// A monofilament string from diameter (mm), tone (Hz), length (m) and material ('N' nylon, 'F' fluorocarbon, 'D' gut;
/// Woodhouse & Lynch-Aird 2019 Tab. I, Eq. 16, 17: E from the stress).
[[nodiscard]] StringValues monofil(double diameterMm, double hz, double length, char material);
/// A wound string from tension (N), tone and length; bending stiffness and losses transferred (Woodhouse et al. 2012
/// Tab. I, strings 4–6).
[[nodiscard]] StringValues wound(double tension, double hz, double length);
/// EK1 a (S231): the string tuned through its tension — its first partial with stiffness on the rigid bridge (hinged)
/// lies at `hz`: T = 4 L² m f² − π² EI / L². Mass, bending stiffness and losses stay.
[[nodiscard]] StringValues tunedByTension(StringValues s, double length, double hz);

}  // namespace lumi::core_models::pluck
