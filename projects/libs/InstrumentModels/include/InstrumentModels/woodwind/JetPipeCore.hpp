/**
 * @file JetPipeCore.hpp
 * @brief InstrumentModels, core `jetPipe` (class 9, air jet and tube): table, values ↔ performance, adapter, the presets of flute, alto flute,
 *        shakuhachi and organ pipe (stage 38-7c; FL30 a to FL33 a)
 *
 * **One core:** the table carries MIDI 21–108, each instrument its own range in `noteMin`/`noteMax` and its keys as the list `fingerings` (a key
 * without one is silent). Groups: *Keys*, *Bore* (sections, tone holes, what the time step needs of them), *Mouth*, *Blowing*, *Breath*, *Goals*,
 * *Tunable*, *Output*. The organ pipe is a stop: with `onePipePerKey` every key has its own pipe after the scale in the group *Bore*, sections and
 * holes are empty.
 *
 * The recorder runs on the same core, but its surveyed dimensions stay out of the repository until the museum agrees (FL4-1 a, FL32 a); only a local
 * test builds it.
 *
 * **Tuned** (38-7e): pressure, opening of the lips and aim of the jet per key at pp and ff, its way, the air in the mouth, the correction of the pitch
 * at pp, mf and ff, `strengthAtLevel2` … `20` with `dynamicRange` (`common/Dynamics.hpp`) and `releaseTime`.
 *
 * **Adapter:** one note from its start to its end. *Expression* times *breath* (0 … 2) acts on the velocity level in dB, at most ff (as on brass,
 * XB1 a, SB1-1 a). *Pitch* and *vibrato* in cents. *Lip* −1 … 1. Bound notes and the ways of playing follow in 38-8.
 *
 * The rate of the calculation (96 kHz) stays inside: the core puts the note out at the rate of the job.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/woodwind/JetPipe.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::woodwind::jet
{

/// The name of the core in the factory and in the `.lvinst` (FL30 a).
inline constexpr std::string_view kCoreName = "jetPipe";
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";

inline constexpr std::string_view kLaneBreath = "breath";
inline constexpr std::string_view kLaneLip = "lip";
/// FL37 a: the head in semitones, −2 (*meri*) … 0.5 (*kari*); the shakuhachi has it instead of the lips.
inline constexpr std::string_view kLaneHead = "head";
/// FL38 a: shutters of the swell box (0 closed … 1 open) and the switch of the tremulant; only an organ.
inline constexpr std::string_view kLaneSwell = "swell";
inline constexpr std::string_view kLaneTremulant = "tremulant";

/// Inner quantities: flow in the mouth [m³/s], displacement of the jet at the edge [m], what is blown [m³/s].
inline constexpr std::string_view kInnerMouth = "mouthFlow";
inline constexpr std::string_view kInnerJet = "jetDisplacement";
inline constexpr std::string_view kInnerFlow = "airFlow";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const JetPipePerformance& performance);
/// The performance from sanitized values; if a value is missing, the default of `JetPipePerformance` stays.
[[nodiscard]] JetPipePerformance performanceFrom(const Values& values);

/// The stroke for the notes of a job (see header).
[[nodiscard]] JetPipeStroke strokeFrom(const ToneJob& job, const JetPipePerformance& performance);

/// An instrument of the core — name of the file, title, the values without the tuned ones and the reference.
struct Preset
{
    std::string name;
    std::string title;
    JetPipePerformance performance;
    /// The sources of the values without a curve that are not our own default (`lumiviz`).
    SourcesPerValue sources;
};
/// Flute, alto flute, shakuhachi, organ pipe.
[[nodiscard]] const std::vector<Preset>& presets();
/// The values of a preset with their sources.
[[nodiscard]] Values valuesOf(const Preset& preset);

/// A flute behind `ToneCore`. The tubes of the keys are computed on first use.
class JetPipeCore final : public ToneCore
{
public:
    explicit JetPipeCore(JetPipePerformance performance);

    /// The tuned `releaseTime` at the key of the last note.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const JetPipePerformance& performance() const { return m_performance; }

private:
    JetPipePerformance m_performance;
    FlutePipes m_pipes;
};

}  // namespace lumi::core_models::woodwind::jet
