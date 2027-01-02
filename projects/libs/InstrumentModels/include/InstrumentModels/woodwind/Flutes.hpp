/**
 * @file Flutes.hpp
 * @brief Class 9 (air jet and tube, stage 38): the mouth as the second open end, the bores of the flutes and their fingerings (38-2)
 *
 * The jet drives the air in the mouth, so the tube counts from there: `mouthResponse` gives the impedance of mouth and bore in series
 * and the flows out of mouth, open holes and end per Pa of a source in the mouth. The notes lie near its minima.
 *
 * **Mouths**
 * - **Window** (recorder, organ pipe, shakuhachi): a mass of air in front of the bore. `windowMass` after Ernoult & Fabre 2017 eqs. (28) to
 *   (30) for recorders (checked on their Fig. 10); `pipeMouthMass` after Verge et al. eq. (11) for organ pipes without ears. The
 *   shakuhachi takes one length of 46 mm for all fingerings: **fitted** to the frequencies of Yoshikawa & Kajiwara 2015 (Table 1 and the
 *   modes measured with a loudspeaker, the latter then lie at −1 ± 15 cents).
 * - **Mouth hole** (flute): a side hole next to the closed end at the cork, widening towards the bore; the lips and the face stand for a
 *   pipe of 6.0 mm with a radius of 3.9 mm (Wolfe et al. 2001 section 3.4). Nothing is fitted.
 * Every mouth radiates like a small source in the open, ρω²/(4πc); lips and labium do not shade it (**simplified**).
 *
 * **Bores**
 * - **Flute:** Pearl PF-661 with C foot, Dickens 2007 (`ModernFlute.xml`), 16 holes. Hanging pads lengthen open holes after Dalmont et al. 2001.
 *   37 fingerings, C4–C7: the keywork follows from the open holes in Wolfe & Smith 2003 Table II. Against the impedances measured at
 *   UNSW the minimum that plays lies at −11 ± 8 cents (C4–E♭5), all 154 minima below 2600 Hz at −9 ± 15.
 * - **Alto flute:** every dimension of the flute times 4/3 (FL5 a), sounding a fourth lower.
 * - **Shakuhachi:** 1.8 shaku, Yoshikawa & Kajiwara 2015: bore and five holes. A finger in a closed hole does not count here. The
 *   fingerings without half holes are the common ones; **assumed** are the half holes, each opened so far that the key is in tune with 46 mm of air
 *   at the mouth (FL26 a), and D6 with all holes open.
 * - **Organ pipe:** one pipe per key, no holes: `PipeScale` gives diameter, mouth and cut-up, the length follows from the pitch.
 *
 * The recorder is not here yet: its surveyed dimensions stay out of the repository until the museum agrees (FL4-1 a).
 * Probes: `docs/modellierung/luftstrahl-rohr/proben/2027-01-01_S327_*.py`.
 */
#pragma once

#include "InstrumentModels/common/Tube.hpp"
#include "InstrumentModels/woodwind/Bores.hpp"

#include <string>
#include <vector>

namespace lumi::core_models::woodwind
{

/// The mouth of a flute: a mass of air, or a hole in the side of the head if `holeInRadiusM` > 0.
struct Mouth
{
    double massPerDensity = 0.0;  ///< window: inertance / density [1/m]
    double holeInRadiusM = 0.0;   ///< mouth hole at the bore
    double holeOutRadiusM = 0.0;  ///< and outside
    double riserM = 0.0;
    double corkRadiusM = 0.0;     ///< the closed piece between the mouth hole and the cork
    double corkLengthM = 0.0;
    double lipRadiusM = 0.0;      ///< the pipe that stands for lips and face
    double lipLengthM = 0.0;
};

/// An instrument: the bore from the mouth on with all holes closed, its mouth and the fingerings (ascending in the key).
struct Flute
{
    std::string name;
    Bore bore;
    Mouth mouth;
    std::vector<std::string> holeNames;
    std::vector<Fingering> fingerings;  ///< `resonance` counts the minima of the impedance, 1 = the lowest
    double celsius = 26.85;  ///< of the air in the tube
    bool divides = false;    ///< the thumb hole is a register hole: fingerings on the second minimum play with the tube divided there (`FlutePipe.hpp`)
};

/// The mass of the window of a recorder [1/m]: angle of the labium [rad], height of the ears, radius of the bore, width and length of the window.
[[nodiscard]] double windowMass(double angle, double earsM, double boreRadiusM, double widthM, double lengthM);
/// The mass of the mouth of an organ pipe [1/m]: radius, width, cut-up.
[[nodiscard]] double pipeMouthMass(double radiusM, double widthM, double cutUpM);
/// What a hanging pad adds to the end of an open hole [m]: radii of hole and pad, radius of the hole in the pad (0 = none), height.
[[nodiscard]] double padLength(double holeRadiusM, double padRadiusM, double padHoleRadiusM, double heightM);

/// The bore with the holes of the fingering open.
[[nodiscard]] Bore fingeredBore(const Flute& flute, const Fingering& fingering);
/// The fingering for a sounding key, or nullptr.
[[nodiscard]] const Fingering* fingeringFor(const Flute& flute, int key);

/// Index of the mouth in `OpeningFlow::hole` (−1 is the end).
inline constexpr int kMouthOpening = -2;
/// Impedance of mouth and bore in series, as a source in the mouth sees it, and the flows out of mouth (first), open holes and end per Pa.
[[nodiscard]] TubeResponse mouthResponse(const Mouth& mouth, const Bore& bore, double hz, const Air& air);
/// The minima of that impedance (peaks of its admittance), at most `maximum` (0 = all).
[[nodiscard]] std::vector<ImpedanceMode> mouthModes(const Mouth& mouth, const Bore& bore, double fromHz, double toHz, const Air& air,
                                                    double stepHz = 2.0, std::size_t maximum = 0);

[[nodiscard]] Flute flute();
[[nodiscard]] Flute altoFlute();
/// D4–D6, 25 fingerings.
[[nodiscard]] Flute shakuhachi();

/// How the dimensions of a rank of organ pipes run over the keys. The defaults are those of an open principal: the normal scale of Töpfer,
/// narrowed by four keys like the surveyed principals (Castellengo 1999: 2.4 and 4.4 keys), their width of the mouth, and a cut-up of a third of it (FL15 a).
struct PipeScale
{
    double diameterAtC2M = 0.1555;     ///< normal scale (Töpfer): 155.5 mm at 8' C
    double halvedAfterKeys = 16.0;     ///< the diameter
    double narrowerByKeys = 4.0;       ///< a pipe is as wide as the normal one this many keys higher
    double mouthShare = 0.24;          ///< width of the mouth as a share of the girth
    double cutUpShare = 0.32;          ///< cut-up as a share of the width
    double celsius = 20.0;
};
/// The pipe of one key at a' = 440 Hz: its length puts the first minimum of the impedance on the key. Mouth and end tuned together;
/// the jet moves the sounding pitch later.
[[nodiscard]] Flute organPipe(int key, const PipeScale& scale = {});

}  // namespace lumi::core_models::woodwind
