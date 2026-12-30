/**
 * @file ReedPipe.hpp
 * @brief Class 8 (reed and tube, stage 37): one note of a reed instrument — what the player does over time, on the reed and the tube
 *        of `Reed.hpp` and `Pipe.hpp` (37-7d; RO14 a, RO20 a, RO21 a)
 *
 * **Strength (RO14 a):** blowing pressure, closing pressure, opening and damping run geometrically between their tuned values at pp
 * (strength 0) and ff (strength 1); the resonance of the reed stays. Towards pp the lip closes the reed.
 *
 * **Pitch:** the fingering is fixed, and a lip alone moves a reed instrument by a fraction of a semitone before the register breaks. So that a
 * pitch in cents is met exactly, the time of the calculation runs faster or slower than that of the note — the same as an instrument of
 * another size, or warmer air. Vibrato, the tuned correction of the fingering and the tuning of the app (`hz`) take the same way.
 *
 * **Lip:** the line −1 … 1 closes (+) or opens (−) the reed by up to the factor `lipReach` at the same closing pressure: firmer sounds darker and
 * softer, looser brighter and louder, the pitch moves by a few cents. If the closing pressure followed the opening, as it does on the way of
 * the strength, one note in four would leave its register (37-7d).
 *
 * **Attack:** the tongue holds the reed on the lay while the pressure rises and lets go at time 0 (the hold lies before the note and is not
 * heard). **Soft (RO21 a):** the note is tongued at no more than `softStrength` and grows to its own strength within `softS`; a pressure that
 * rises without the tongue starts the higher register too often (37-7c §5).
 *
 * **Fluctuation and breath noise (37-7e):** only with a seed. Two slow random processes (`common/Fluctuation`, smoothed at 10 Hz: their steps
 * would sound as noise between the partials) move the pitch in cents and the strength — a fluctuation of the pressure alone acts very unevenly over the keys; the noise is the turbulence of the jet, a jump of the pressure ε·½ρU²·ξ in the mouthpiece with the smoothed velocity U of the jet
 * and ξ through a band-pass centred at K·U, drawn at half the rate of the calculation. All between pp, mf and ff over the strength.
 *
 * **Rate:** computed at 96 kHz (RO20 a), put out at the rate of the stroke; one band-limited filter reads the sound at the places of the output.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Dynamics.hpp"
#include "InstrumentModels/woodwind/Reed.hpp"

#include <cstdint>
#include <vector>

namespace lumi::core_models::woodwind
{

/// A value at pp, mf and ff.
struct PerStrength
{
    double pp = 0.0, mf = 0.0, ff = 0.0;
    /// Linear in between.
    [[nodiscard]] double at(double strength) const { return strength < 0.5 ? pp + 2.0 * strength * (mf - pp) : mf + (2.0 * strength - 1.0) * (ff - mf); }
    [[nodiscard]] bool any() const { return pp > 0.0 || mf > 0.0 || ff > 0.0; }
};

/// An instrument with everything the player does; the curves are tuned (per key, at pp and ff).
struct ReedPipePerformance
{
    Woodwind instrument;
    int noteMin = 21;
    int noteMax = 108;
    double airC = 26.85;
    double jetLoss = kJetLoss;     ///< in the register hole

    double attackS = 0.005;        ///< rise of the pressure behind the tongue
    double tongueS = 0.002;        ///< the tongue leaves the reed
    double releaseS = 0.05;        ///< the pressure falls after the end of the note
    int soft = 0;                  ///< 1 = every note starts softly unless a lane says otherwise
    double softStrength = 0.25;    ///< RO21 a: p
    double softS = 0.06;
    double lipReach = 1.25;
    double vibratoHz = 5.0;

    /// 37-7e, at pp, mf (strength 0.5) and ff; they act only with a seed
    PerStrength pitchSpreadCent;       ///< standard deviation of the pitch
    PerStrength strengthSpread;        ///< standard deviation of the strength
    PerStrength spreadCornerHz{1.0, 1.0, 1.0};
    PerStrength jetNoise;              ///< ε
    double jetNoiseQ = 1.0;
    double jetNoisePerU = 8.0;         ///< K [Hz per m/s]

    Curve pressurePp, pressureFf;  ///< in the mouth [Pa]
    Curve closingPp, closingFf;    ///< `Lip::closingPressurePa`
    Curve openingPp, openingFf;    ///< `Lip::openingM`
    Curve resonance;               ///< `Lip::resonanceHz`
    Curve dampingPp, dampingFf;    ///< `Lip::damping`
    Curve correctionPp, correctionMf, correctionFf;  ///< the fingering sounds this many cents too low
    Curve tail;                    ///< after the end of the note until −60 dB [s]
    std::vector<Curve> strengthPerLevel = std::vector<Curve>(static_cast<std::size_t>(dynamics::kLevels));
    Curve dynamicsDb;
    double outputReference = 1.0;  ///< the sound outside [Pa at 1 m] is divided by it
};

/// Pressure and lip of a key at a strength (0 … 1) and a position of the line *lip* (−1 … 1).
struct Embouchure
{
    double pressurePa = 0.0;
    Lip lip;
};
[[nodiscard]] Embouchure embouchureAt(const ReedPipePerformance& p, int note, double strength, double lip = 0.0);
/// The correction of the pitch in cents, linear between pp, mf (strength 0.5) and ff.
[[nodiscard]] double correctionAt(const ReedPipePerformance& p, int note, double strength);

/// One note. Values over time: a lane in frames at `rate` from the start of the note, without points the fixed value.
struct ReedPipeStroke
{
    struct Contour
    {
        double value = 0.0;
        Lane lane;
        [[nodiscard]] double at(Frames frame) const { return laneValue(lane, frame, value); }
    };
    int rate = 48000;
    int note = 60;
    double hz = 261.6255653005986;
    double holdS = 1.0;
    bool soft = false;
    Contour strength{1.0, {}}, level{1.0, {}}, lip, pitchCent, vibratoCent;
    double vibratoHz = 5.0;
    double vibratoPhase = 0.0;
    std::uint32_t seed = 0;  ///< of fluctuation and breath noise; 0 = without
};

/// What the reed does, a value per frame of the note.
struct ReedPipeInner
{
    std::vector<double> mouthpiecePa;
    std::vector<double> openingM;
};

/// The note from its start, `frames` values at `stroke.rate`; silent if the instrument has no fingering for it or is not tuned.
void computeReedPipe(const ReedPipePerformance& p, const PipeSet& pipes, const ReedPipeStroke& stroke, Frames frames, std::vector<float>& tone,
                     ReedPipeInner* inner = nullptr);

}  // namespace lumi::core_models::woodwind
