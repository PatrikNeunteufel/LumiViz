/**
 * @file DrumCore.hpp
 * @brief InstrumentModels, core `membrane` (class 5, membrane): table, values ↔ performance, adapter, the presets of the
 *        instruments (Instrumente_IC_Konzept.md 34h-3, IK2-3 a, IK2-4 a, TM1 a, TM2 a, TM4 a)
 *
 * **One core, seven drums:** the table carries the possible key range MIDI 21–108, each instrument its own in
 * `noteMin`/`noteMax` (group *Keys*, KS1 a); a fixed drum has one note (the role in the kit), the timpani a key range
 * and `tunable`. The groups follow the sections of `DrumPerformance` (Keys, Heads, Shell, Stroke, Glide, Snares, Noise,
 * Roll, Output); the membranes are a list (one or two, each with padding as values). There are no tuned values; the
 * reference `outputReference` is set by `core::normalizeByTable` in two rounds (the noise shares depend on the
 * reference, IK2-10 a). One tone for the whole instrument: no curves.
 *
 * **Adapter** (note path): the first note of the job. The velocity of the stick head follows the velocity level in dB
 * as for hammer and tone bar (TM1 a): tempoFf · 10^(level/20) — `tempoPp` from IC is not in the table. The
 * articulations are lanes at the start of the note (TM2 a): `stroke` (0 normal, 1 middle, 2 rim, 3 rimshot, 4
 * hoop/cross-stick, 5 damped), `roll` (≥ 0.5: roll over the length of the note), `snaresOff` (≥ 0.5: the snares off);
 * `pitch` (cents) is the pedal of the timpani over the tone. The tone rings out after the end of the note, no damper.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/drum/Drum.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::drum
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`, TM4 a).
inline constexpr std::string_view kCoreName = "membrane";

/// The lanes that the core reads (TM2 a; fixed values per kit role and drum track, per step with 31g).
inline constexpr std::string_view kLaneStrike = "stroke";          ///< 0 … 5 (`Strike`), at the start of the note
inline constexpr std::string_view kLaneRoll = "roll";            ///< 0/1 at the start of the note
inline constexpr std::string_view kLaneWithoutSnares = "snaresOff";  ///< 0/1 at the start of the note

/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const DrumPerformance& performance);
/// The performance from sanitized values (without `prepare`); if a value is missing, the default of `DrumPerformance`
/// stays.
[[nodiscard]] DrumPerformance performanceFrom(const Values& values);

/// The strike of a lane `stroke` (rounded, to 0 … 5).
[[nodiscard]] Strike strikeFrom(double value);
/// The stroke for the first note of a job (see header).
[[nodiscard]] DrumStrike strokeFrom(const DrumPerformance& performance, const ToneJob& job);

/// A preset: a bundled instrument of the core (TM4 a) — name of the file, title, the values without reference (that is
/// set by `InstrumentTuneTool --reference`).
struct Preset
{
    std::string name;
    std::string title;
    DrumPerformance performance;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`); the table carries
    /// those of the first preset
    SourcesPerValue sources;
};
/// The seven presets in the order of the IC defaults (tom, timpani, bass drum, snare, tabla, conga, bongo).
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a): `valuesFrom(performance)`, plus for each value without a curve
/// the sources of the preset, otherwise `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// A drum behind `ToneCore` (prepares its modes on construction, `prepare`).
class DrumCore final : public ToneCore
{
public:
    explicit DrumCore(DrumPerformance performance);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// One note (note path) with `job.frames` values; silent without a note. Internal quantities `contact` (contact time in
    /// s, force peak in N) and `glide` (the glide of the lowest mode in cents).
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const DrumPerformance& performance() const { return m_performance; }

private:
    DrumPerformance m_performance;
};

}  // namespace lumi::core_models::drum
