/**
 * @file PlayerValues.hpp
 * @brief Classes 8 and 9 (reed and tube, air jet and tube): values over the strength and over time, as the players of both cores use them
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/ToneJob.hpp"

#include <cmath>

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

/// A value over time: a lane in frames from the start of the note, without points the fixed value.
struct Contour
{
    double value = 0.0;
    Lane lane;
    [[nodiscard]] double at(Frames frame) const { return laneValue(lane, frame, value); }
};

/// How a note sounds (37-8c); growl and subtone only on a reed.
struct NoteColour
{
    bool flutter = false, growl = false, subtone = false;
};

/// A further note, bound to the one before it (37-8a).
struct ChainLink
{
    double startS = 0.0;  ///< from the start of the first note
    int note = 60;
    double hz = 261.6255653005986;
    bool tongued = false;  ///< *Soft tongue*
    bool gliding = false;  ///< a fingering on the way of a glide (37-8b)
    int lipNote = -1;      ///< the lip stays as for this key; -1 = that of the note
    Contour strength{1.0, {}}, level{1.0, {}};
    NoteColour colour = {};
};

/// The pitch glides from one frequency to another, whatever the fingers do; a gesture at the end starts slowly and stays where it arrives (37-8b).
struct PitchGlide
{
    double fromS = 0.0, toS = 0.0;
    double fromHz = 440.0, toHz = 440.0;
    bool end = false;
};

/// Curves per key at pp, mf (strength 0.5) and ff, linear in between.
[[nodiscard]] inline double betweenStrengths(const Curve& pp, const Curve& mf, const Curve& ff, int note, double strength)
{
    const double middle = valueAtNote(mf, note, Scale::Linear);
    const double end = valueAtNote(strength < 0.5 ? pp : ff, note, Scale::Linear);
    return middle + (end - middle) * std::abs(2.0 * strength - 1.0);
}

}  // namespace lumi::core_models::woodwind
