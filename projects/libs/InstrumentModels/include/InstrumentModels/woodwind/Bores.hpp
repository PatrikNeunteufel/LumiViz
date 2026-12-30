/**
 * @file Bores.hpp
 * @brief Class 8 (reed and tube, stage 37): the surveyed bores with their tone holes and the fingerings (37-2)
 *
 * - **Clarinet:** Buffet Crampon in B flat, Debut, Kergomard & Laloë 2005 Tab. 3 (p. 22): profile and 24 holes. The
 *   mouthpiece is the cylinder of 77 mm the authors use for it, so everything behind it lies 12 mm nearer to the input than in
 *   the table ("a position correction of about −12 mm"). The fingerings are those of the standard Boehm fingering chart
 *   (Woodwind Fingering Guide, chalumeau register); which hole a key or a ring moves is a **conclusion** from the position, the
 *   chimney (finger holes 7.4–10.8 mm, pads 5.0–7.2 mm) and the tuning of the steps — no source lists it.
 * - **Oboe:** Mönnich 1055, Nederveen & de Bruijn 1967 Tab. III (holes with the notes they open) and Fig. 1 (bore). Both
 *   count from the tip of the reed; the bore here starts behind the reed (26 mm), which counts as a volume. The
 *   octave holes 1 and 2 have no printed chimney; 6 mm like their neighbors is an **assumption**.
 * - **Bassoon:** an early Heckel after D. Rachor ("Heckel1"), eleven holes, crook after Grothe 2014 p. 34 (radius 2.1 → 4.4 mm
 *   over 328 mm). The holes under the side keys are missing in the source, so only the notes of the eleven holes exist.
 *
 * The body around a hole counts as a cylinder with the radius bore + chimney (flange of the mouth).
 */
#pragma once

#include "InstrumentModels/common/Tube.hpp"

#include <string>
#include <vector>

namespace lumi::core_models::woodwind
{

/// How a hole is moved.
enum class HoleKind
{
    Finger,     ///< covered by a finger or by a key that stands open (also pads moved by rings)
    ClosedKey,  ///< under a key that stands closed
    Register,   ///< a small hole that helps the second register
};

/// One fingering: the sounding key, the resonance it plays on and the open holes.
struct Fingering
{
    int key = 60;        ///< sounding MIDI key
    int resonance = 1;   ///< which peak of the input impedance carries the note (1 = the first)
    std::vector<int> open;  ///< indices in `Bore::holes`
};

/// An instrument: the bore with all holes closed, their names and kinds, the fingerings (ascending in the key).
struct Woodwind
{
    std::string name;
    Bore bore;
    std::vector<std::string> holeNames;  ///< as in the source, per hole of `bore`
    std::vector<HoleKind> holeKinds;
    std::vector<Fingering> fingerings;
};

/// The bore of `w` with the holes of the fingering open.
[[nodiscard]] Bore fingeredBore(const Woodwind& w, const Fingering& fingering);
/// The fingering for a sounding key, or nullptr if the instrument has none.
[[nodiscard]] const Fingering* fingeringFor(const Woodwind& w, int key);

/// The B flat clarinet: 33 fingerings, sounding D3–G♯4 on the first resonance and A4–A♯5 on the second.
[[nodiscard]] Woodwind clarinet();
/// The equivalent volume of the reed on the oboe [m³]: **fitted** to the tuning — the first resonances lie at +12 ± 13 cents.
/// The reed itself holds about 0.25 cm³ (Mamou-Mani et al.: 253 mm³); the rest stands for its compliance, as on the bassoon,
/// where Grothe's value is about twice the volume too. Provisional until the reed is part of the core.
inline constexpr double kOboeReedVolumeM3 = 0.45e-6;
/// The oboe: 27 fingerings, B♭3–D5 on the first resonance, D♯5–C6 on the second.
[[nodiscard]] Woodwind oboe();
/// The equivalent volume of the reed on the bassoon [m³] (Grothe 2014).
inline constexpr double kBassoonReedVolumeM3 = 1.9e-6;
/// The bassoon: 12 fingerings, B♭1–F3 in the notes of the eleven holes.
[[nodiscard]] Woodwind bassoon();

}  // namespace lumi::core_models::woodwind
