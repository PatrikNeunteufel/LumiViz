/**
 * @file Slur.hpp
 * @brief Measuring the transition between two slurred notes of a blown tone (34m-10h-1; taken over from the probe
 *        `docs/modellierung/lippe-rohr/proben/2026-12-20_S294_bindung_auswertung.py`, derivation
 *        `…/2026-12-20_S294_herleitung_bindung.md` §4)
 *
 * Measured on a tone of two notes with the change at `changeS`: the level on the radiated sound, the pitch
 * on the pressure in the cup.
 *
 * - **Level:** moving RMS over two periods of the lower tone (at least 10 ms), step 1 ms; the sustained tones
 *   from 0.28 s before the change and 0.28 s at the end.
 * - **Pitch:** autocorrelation over four periods of 0.45 times the lower tone, step 2 ms; the first peak above 0.8
 *   of the highest, parabolic; no peak above 0.5 = no tone. At the octave it flips between fundamental and octave during
 *   the transition — there `anMs` is uncertain (derivation §4).
 *
 * Without Qt, deterministic.
 */
#pragma once

#include <vector>

namespace lumi::measure
{

/// The transition (see header).
struct SlurMeasure
{
    double level1Db = 0.0, level2Db = 0.0;  ///< the sustained tones before the change and at the end (dB re 1)
    double hz1 = 0.0, hz2 = 0.0;            ///< their pitches (median; 0 = no tone)
    double dipDb = 0.0;                   ///< lowest level from 50 ms before the change on, against the softer
                                          ///< sustained tone
    double below10Ms = 0.0;                 ///< this long more than 10 dB below the softer sustained tone …
    double below20Ms = 0.0;                 ///< … more than 20 dB
    double onMs = -1.0;                     ///< from the change until the second pitch stays within ±25 cents; −1 = never
    double settledMs = 0.0;                   ///< from the change until the level stays within ±3 dB of the second
                                              ///< sustained tone
    double peakDb = 0.0;                  ///< largest magnitude in the 60 ms after the change against that of the
                                          ///< sustained tones
    double jumpDb = 0.0;                  ///< largest step from sample to sample around the change against that of the
                                          ///< sustained tones (click)

    /// Does the tone break off (longer than 20 ms more than 20 dB below the softer sustained tone)?
    [[nodiscard]] bool breaksOff() const { return below20Ms > 20.0; }
};

/// Measures a tone of `soundPressure.size() / rate` seconds (`soundPressure` radiated, `cup` of equal length) with the
/// target tones `f1` and `f2` on either side of the change. At least 0.35 s are needed before and after the change;
/// otherwise everything stays at the defaults.
[[nodiscard]] SlurMeasure measureSlur(const std::vector<double>& soundPressure, const std::vector<double>& cup, int rate, double changeS, double f1,
                                       double f2);

/// Level (dB re 1) and pitch of the last 0.28 s of a tone with the same methods — the note alone as a comparison. The
/// pitch search works as in `measureSlur` with the target tones `f1` and `f2`.
struct EndTone
{
    double levelDb = -300.0, hz = 0.0;
};
[[nodiscard]] EndTone measureEnd(const std::vector<double>& soundPressure, const std::vector<double>& cup, int rate, double f1, double f2);

}  // namespace lumi::measure
