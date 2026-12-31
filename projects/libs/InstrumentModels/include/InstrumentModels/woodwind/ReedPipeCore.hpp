/**
 * @file ReedPipeCore.hpp
 * @brief InstrumentModels, core `reedPipe` (class 8, reed and tube): table, values ↔ performance, adapter, the presets of the six
 *        instruments (stage 37-7d; RO14 a, RO17 a, RO20 a, RO21 a)
 *
 * **One core, six instruments:** the table carries MIDI 21–108, each instrument its own range in `noteMin`/`noteMax` and its keys as the
 * list `fingerings` (a key without a fingering is silent). Groups: *Keys*, *Bore* (sections, tone holes, channel of a double reed, what the
 * time step needs of them), *Reed*, *Blowing*, *Tunable*, *Output*. Names and kinds of the holes and `Bore::inputVolumeM3` do not take part in
 * the time step and are not in the table.
 *
 * **Tuned** (37-7f): pressure, closing pressure, opening, resonance and damping per key at pp and ff, the correction of the pitch at pp, mf
 * and ff, `strengthAtLevel2` … `20` with `dynamicRange` (`common/Dynamics.hpp`), `releaseTime` and the air flow at pp, mf and ff (37-8d; the
 * sound does not read it).
 *
 * **Adapter** (chain path): held from the start of the first note to the end of the last. *Expression* times
 * *breath* (0 … 2) acts on the velocity level in dB, at most ff (as on brass, XB1 a, SB1-1 a). *Pitch* and *vibrato* in cents. *Lip* −1 … 1.
 * The switch lane *softAttack* starts the note softly (RO21 a); without the lane the value of the table holds.
 * *Slap* is read at the first note of a chain, *Staccato* at the last; flutter tongue, growl, subtone and trill at each note (37-8b, 37-8c).
 *
 * The rate of the calculation (96 kHz) stays inside: the core puts the note out at the rate of the job, so tails, lanes and inner
 * quantities of the app need no conversion and `CoreInfo::fixedRate` stays 0.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/woodwind/ReedPipe.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::woodwind
{

/// The name of the core in the factory and in the `.lvinst` (RO17 a).
inline constexpr std::string_view kCoreName = "reedPipe";
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";

inline constexpr std::string_view kLaneBreath = "breath";
inline constexpr std::string_view kLaneLip = "lip";
/// Also the name of the value without a lane.
inline constexpr std::string_view kLaneSoft = "softAttack";

/// Inner quantities: pressure in the mouthpiece [Pa], opening of the reed [m] and air through the slit [m³/s].
inline constexpr std::string_view kInnerPressure = "mouthpiecePressure";
inline constexpr std::string_view kInnerOpening = "reedOpening";
inline constexpr std::string_view kInnerFlow = "airFlow";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const ReedPipePerformance& performance);
/// The performance from sanitized values; if a value is missing, the default of `ReedPipePerformance` stays.
[[nodiscard]] ReedPipePerformance performanceFrom(const Values& values);

/// The stroke for the notes of a job (see header).
[[nodiscard]] ReedPipeStroke strokeFrom(const ToneJob& job, const ReedPipePerformance& performance);

/// An instrument of the core — name of the file, title, the values without the tuned ones and the reference.
struct Preset
{
    std::string name;
    std::string title;
    ReedPipePerformance performance;
    /// The sources of the values without a curve that are not our own default (`lumiviz`).
    SourcesPerValue sources;
};
/// Clarinet, soprano, alto and tenor saxophone, oboe, bassoon.
[[nodiscard]] const std::vector<Preset>& presets();
/// The values of a preset with their sources.
[[nodiscard]] Values valuesOf(const Preset& preset);

/// A reed instrument behind `ToneCore`. The tubes of the keys are computed on first use.
class ReedPipeCore final : public ToneCore
{
public:
    explicit ReedPipeCore(ReedPipePerformance performance);

    /// The tuned `releaseTime` at the key of the last note.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const ReedPipePerformance& performance() const { return m_performance; }

private:
    ReedPipePerformance m_performance;
    PipeSet m_pipes;
};

}  // namespace lumi::core_models::woodwind
