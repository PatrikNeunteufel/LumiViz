/**
 * @file Bores.hpp
 * @brief Class 8 (reed and tube, stage 37): the bores with their tone holes and the fingerings (37-2, 37-3)
 *
 * - **Clarinet:** Buffet Crampon in B flat, Debut, Kergomard & Laloë 2005 Tab. 3 (p. 22): profile and 24 holes. The
 *   mouthpiece is the cylinder of 77 mm the authors use for it, so everything behind it lies 12 mm nearer to the input than in
 *   the table ("a position correction of about −12 mm"). The fingerings are those of the standard Boehm fingering chart
 *   (Woodwind Fingering Guide, chalumeau register and, since RO32 a, the first two notes of the third register); which hole a key or a ring moves is a **conclusion** from the position, the
 *   chimney (finger holes 7.4–10.8 mm, pads 5.0–7.2 mm) and the tuning of the steps — no source lists it.
 * - **Oboe:** Mönnich 1055, Nederveen & de Bruijn 1967 Tab. III (holes with the notes they open) and Fig. 1 (bore). Both
 *   count from the tip of the reed; the bore here starts behind the reed (26 mm), which counts as a volume. The
 *   octave holes 1 and 2 have no printed chimney; 6 mm like their neighbors is an **assumption**.
 * - **Bassoon:** an early Heckel after D. Rachor ("Heckel1"), eleven surveyed holes, crook after Grothe 2014 p. 34 (radius 2.1 → 4.4 mm
 *   over 328 mm). The source does not list the holes under the side keys; one hole for each missing semitone is **computed**
 *   (RO12 a): the place from the pitch, the size from the neighbors (radius times 0.8, assumed).
 * - **Saxophones (RO10 a):** a straight cone (1.74° soprano and 1.52° tenor after Chen et al. 2009, alto after Petersen et al.
 *   2020), the mouthpiece as a cylinder that holds, together with the reed, the volume of the missing tip of the cone. One hole
 *   per semitone: the size as a share of the bore as on the tenor (Jensch & Grothe 2021 Fig. 4), the place from the pitch with all
 *   other holes present — **computed**, printed by
 *   `docs/modellierung/rohrblatt-rohr/proben/2026-12-30_S325_saxophon_wege.py dump`. **Assumed:** chimneys
 *   of 4 mm, the bells of soprano and alto shaped like that of the tenor. The bow is not folded for the sound outside.
 *
 * **For the time step (37-7a)** `playedBore` gives the bore without the equivalent volume of the reed, because the reed brings its own
 * compliance: the clarinet is 6 mm shorter instead (fitted to the tuning), oboe and bassoon get the channel of the reed in front —
 * oboe 26 mm read off Almeida et al. 2007 Fig. 14 (the staple is part of the bore already), bassoon 45 mm after Grothe 2014 p. 62
 * (**assumed:** 10 mm of the reed sit over the crook).
 *
 * **Register holes of the bassoon (RO16 a):** F♯3–G♯3 with the first finger hole half open, from A3 on with the hole in the crook.
 * Players do this; the sizes (half hole 3 mm wide, crook hole 0.8 mm at 280 mm, chimney 2 mm) are **assumed**, no source gives them.
 *
 * The body around a hole counts as a cylinder with the radius bore + chimney (flange of the mouth).
 */
#pragma once

#include "InstrumentModels/common/Tube.hpp"

#include <cstddef>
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

/// What the lip does not change about a reed (`Reed.hpp`). The values of the instruments are those of the test bench (37-5, 37-6).
struct ReedShape
{
    bool twoBlades = false;
    double areaM2 = 1e-4;           ///< of the blade that the pressure moves
    double widthM = 0.012;          ///< of the slit (double reed: two thirds of the width at the tip, the slit is a parabola)
    double contact = 4.2e11;        ///< the lay [Pa/m²]; a double reed takes contact and gap from the lip
    double contactGapM = 0.036e-3;  ///< the lay is touched from this opening on
    double contactDamping = 0.0;    ///< [s/m]
};

/// One fingering: the sounding key, the resonance it plays on and the open holes.
struct Fingering
{
    int key = 60;        ///< sounding MIDI key
    int resonance = 1;   ///< which peak of the input impedance carries the note (1 = the first)
    std::vector<int> open;  ///< indices in `Bore::holes`
    int half = -1;          ///< one of `open` that is only half open (`Woodwind::halfRadiusM`); −1 = none
    double halfRadiusM = 0.0;  ///< what it leaves free, where every fingering has its own opening (shakuhachi)
};

/// An instrument: the bore with all holes closed, their names and kinds, the fingerings (ascending in the key).
struct Woodwind
{
    std::string name;
    Bore bore;
    std::vector<std::string> holeNames;  ///< as in the source, per hole of `bore`
    std::vector<HoleKind> holeKinds;
    std::vector<Fingering> fingerings;
    double halfRadiusM = 0.0;      ///< what a half open finger hole leaves free
    std::vector<Section> channel;  ///< the channel of a double reed in front of the bore (`playedBore`)
    double shortenedM = 0.0;       ///< taken off at the input for the compliance of the reed (`playedBore`)
    ReedShape reed;
    double playedVolumeM3 = 0.0;   ///< mouthpiece and compliance of the reed together at the input of `playedBore`
    double coneTipM = 0.0;         ///< the cone as a cylinder with the mass of this length (`Pipe`); 0 = a cylinder
    double coneFactor = 1.0;       ///< wave impedance of that cylinder relative to the bore at the input
    std::size_t reflectionTaps = 2048;  ///< what the reflection against it needs, at 48 kHz (`Pipe`)
};

/// The bore of `w` with the holes of the fingering open.
[[nodiscard]] Bore fingeredBore(const Woodwind& w, const Fingering& fingering);
/// The bore of the fingering as the reed sees it in the time step: channel of the reed in front, no volume at the input.
[[nodiscard]] Bore playedBore(const Woodwind& w, const Fingering& fingering);
/// The fingering for a sounding key, or nullptr if the instrument has none.
[[nodiscard]] const Fingering* fingeringFor(const Woodwind& w, int key);

/// The B flat clarinet: 35 fingerings, sounding D3–G♯4 on the first resonance, A4–A♯5 on the second, B5 and C6 on the third.
[[nodiscard]] Woodwind clarinet();
/// The equivalent volume of the reed on the oboe [m³]: **fitted** to the tuning — the first resonances lie at +12 ± 13 cents.
/// The reed itself holds about 0.25 cm³ (Mamou-Mani et al.: 253 mm³); the rest stands for its compliance, as on the bassoon,
/// where Grothe's value is about twice the volume too. Provisional until the reed is part of the core.
inline constexpr double kOboeReedVolumeM3 = 0.45e-6;
/// The oboe: 27 fingerings, B♭3–D5 on the first resonance, D♯5–C6 on the second.
[[nodiscard]] Woodwind oboe();
/// The equivalent volume of the reed on the bassoon [m³] (Grothe 2014).
inline constexpr double kBassoonReedVolumeM3 = 1.9e-6;
/// The bassoon: 32 fingerings, B♭1–F3 on the first resonance, F♯3–F4 on the second.
[[nodiscard]] Woodwind bassoon();
/// What the closed pads of the saxophones absorb (RO11-1 a): **fitted** to the Q of the first resonance on five published curves
/// of the alto with all holes present; checked on the heights of a tenor and a soprano that were not part of the fit. That it is the pads is a conclusion, no source gives the value.
inline constexpr double kSaxophonePadAbsorption = 0.010;
/// The equivalent volumes of the reeds of the saxophones [m³].
inline constexpr double kSopranoReedVolumeM3 = 1.1e-6;
inline constexpr double kAltoReedVolumeM3 = 2.3e-6;
inline constexpr double kTenorReedVolumeM3 = 3.25e-6;
/// The saxophones: 32 fingerings each, written B♭3–C♯5 on the first resonance and D5–F6 on the second; sounding from G♯3
/// (soprano), C♯3 (alto) and G♯2 (tenor). The holes carry the written notes they open.
[[nodiscard]] Woodwind sopranoSaxophone();
[[nodiscard]] Woodwind altoSaxophone();
[[nodiscard]] Woodwind tenorSaxophone();

}  // namespace lumi::core_models::woodwind
