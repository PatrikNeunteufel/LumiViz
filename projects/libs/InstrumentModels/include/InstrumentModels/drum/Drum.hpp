/**
 * @file Drum.hpp
 * @brief InstrumentModels, class 5 membrane: a strike on a drum — modal membranes with air load and kettle
 *        (`gemeinsam/Membran`), mallet or stick with Hertz contact (`applyImpulse`), pitch glide from the energy,
 *        snares as a hybrid, articulations per step, roll over the duration (`klassen/Klasse 5 -
 *        Membran/modell-entwurf.md`; decisions Patrik 2026-10-29: F-1 … F-8 a via FRAGEN_KONSOLIDIERT T6, T7, T8)
 *
 * **Strike:** the head of the stick (mass, contact K·δ^α — Bilbao et al.: 0.028 kg, K = 1.6·10⁸, α = 2.54, report only)
 * hits the batter head at the strike position with the impact velocity of the strength (F-2 a: stepped in the name, the
 * rest level); contact on the model (Dahl 2011: "5–8 ms for a mezzoforte stroke", checked, PDF p. 2).
 *
 * **Pitch glide** (Marogna, Avanzini & Bank 2010 Eq. 20, checked): T_qs = E·h/(2πR²(1 − ν²)T₀)·E(t), the
 * energy E(t) of the membrane every 32 samples; every mode ×√(1 + T_qs/T₀).
 *
 * **Snares** (F-6 a, hybrid — simplified): a noise, gated by the motion of the resonant head in the middle
 * (the wires strike when the head moves away), band 2–8 kHz; **without** wire modes (open). **High frequencies**
 * above `toHz`: a decaying noise (statistical part, KB1 a), level with the force (open).
 *
 * **Output:** the sound at 45°: per mode acceleration × far-field strength × (−i)^m.
 *
 * Taken from IC `rechnung/klassen/05_membran/` (`bb7e6d6`) verbatim except for namespace, header and includes;
 * changed (Instrumente_IC_Konzept.md 34h-3, TM1 a, TM2 a; port journal J44): `label` is dropped (IK2-9);
 * `DrumStrike::tempo` sets the velocity from outside (the adapter: tempoFf · 10^(level/20)); the glissando
 * follows the lane `pitch` (without points the IC ramp `glissandoCent`); the padding of a membrane is stored as values in
 * `DrumPerformance::paddings` (`paddingFunction` builds `Fell::padding` from it); new is `drumTail`.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/Modal.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/common/Membrane.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace lumi::core_models::drum
{

enum class Strike
{
    Normal,     ///< at the strike position of the kind
    Center,      ///< in the middle (only m = 0; on the timpani a toneless strike — Packer, content only)
    Rim,       ///< near the rim (r = 0.85·a)
    Rimshot, ///< rimshot: membrane and hoop at the same time (click of the hoop open)
    Hoop,     ///< cross-stick: only the hoop (click), the membrane weak
    Damped,  ///< the hand rests on it: damping ×6 (open)
};

/// The padding of a membrane as values (IC: a function in `Fell::padding`, `Defaults.cpp` tabla): the density relative
/// to the membrane 1 + (σ² − 1)·½(1 − tanh((x − edge)/width)) over x = r/a (Sathej & Adhikari 2008 — report only; the
/// interpretation of σ² open).
struct Padding
{
    bool an = false;
    double sigma = 1.0;
    double edge = 0.5;
    double width = 0.1;
};

/// The density of the padding over r/a as a function for `Fell::padding` (empty if it is not on).
[[nodiscard]] std::function<double(double)> paddingFunction(const Padding& padding);

struct DrumPerformance
{
    std::string name;
    int note = 36;                    ///< the role in the kit (fixed note); timpani: lowest note of the key range
    int noteMax = 36;                 ///< timpani: highest note (pedal); otherwise = note
    bool tunable = false;            ///< timpani (F-5 a): the note selects the tension, (1,1) on the note
    std::vector<Fell> membranes;          ///< batter head, (resonant head)
    std::vector<Padding> paddings;       ///< per membrane the padding as values (shorter = without); `padding` of the
                                         ///< membranes follows it
    Kettle kettle;
    double strikePositionRel = 0.4;     ///< r/a (timpani ¼ radius from the rim: 0.75 — report only)
    ImpulseExciter mallet;
    double tempoPp = 1.0, tempoFf = 8.0;  ///< m/s (Dahl: accent ≈ double velocity; Torin 5 m/s; open)
    double toHz = 4000.0;
    // --- glide (Marogna et al. 2010): E·h, ν of the membrane ---
    double youngH = 3.5e9 * 0.2e-3;  ///< E·h in N/m (Avanzini & Marogna p. 898: 3.5 GPa, 0.2 mm — report only)
    double nu = 0.2;
    // --- snares (snare drum) ---
    bool snares = false;
    // the noise shares relative to the normalized output (an ff strike has the peak 0.5):
    double snaresLevel = 0.0;       ///< per particle velocity of the resonant head / impact velocity (open)
    double highLevel = 0.02;         ///< statistical part above `toHz`, per 100 N of force (open)
    double clickLevel = 0.3;         ///< hoop (rimshot, cross-stick) at ff — semi-physical (open)
    // --- roll ---
    double rollHz = 14.0;          ///< strikes per s (open)
    int bounces = 1;                 ///< bounces per strike (snare buzz 4–9, Miura — report only)
    double outputReference = 1.0;
    /// the computed modes (at the tension of the default); shared so that copies are cheap
    std::shared_ptr<const std::vector<FellMode>> modes;
    double referenceHz = 0.0;         ///< timpani: (1,1) at the tension of the default
};

struct DrumStrike
{
    double strength = 0.5;     ///< 0 … 1 (velocity geometric between pp and ff)
    double tempo = 0.0;       ///< > 0: the velocity of the stick head in m/s instead of from `strength` (TM1 a, the
                              ///< adapter)
    Strike strike = Strike::Normal;
    int note = 0;             ///< timpani: the note; otherwise irrelevant
    double glissandoCent = 0.0;  ///< timpani: pedal over the duration (F-5 a, pitch lane)
    Lane pitch;               ///< with points (cents, frames from the strike) instead of `glissandoCent` (34h-3)
    double rollS = 0.0;     ///< > 0: roll over this duration (F-4 a)
    bool withoutSnares = false; ///< snare drum: snares off
    int rate = 48000;
};

struct DrumMeasurement
{
    double contactS = 0.0;
    double forcePeakN = 0.0;
    double glideCent = 0.0;  ///< the pitch of the lowest mode 10 ms after the strike against 1 s after it
};

/// Compute the modes once (at the tension of the default).
void prepare(DrumPerformance& s);
void computeDrumTone(const DrumPerformance& s, const DrumStrike& a, std::vector<float>& mono, std::int64_t frames,
                      DrumMeasurement* measurement = nullptr);
/// How many frames the tone sounds from the strike until the slowest mode has fallen by 60 dB (after the strikes
/// of a roll), at most `maximum` (34h-3; IC knows no tail).
[[nodiscard]] std::int64_t drumTail(const DrumPerformance& s, const DrumStrike& a, std::int64_t maximum);

[[nodiscard]] DrumPerformance buildDefaultTom();
[[nodiscard]] DrumPerformance buildDefaultTimpani();
[[nodiscard]] DrumPerformance buildDefaultBassDrum();
[[nodiscard]] DrumPerformance buildDefaultSnare();
[[nodiscard]] DrumPerformance buildDefaultTabla();
[[nodiscard]] DrumPerformance buildDefaultConga();
[[nodiscard]] DrumPerformance buildDefaultBongo();

}  // namespace lumi::core_models::drum
