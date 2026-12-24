/**
 * @file ToneBarCore.hpp
 * @brief InstrumentModels, core `bar` (class 4, plate and tone bar): table, values ↔ performance, adapter, the presets
 *        of the instruments (Instrumente_IC_Konzept.md 34g-3, IK2-3 a, IK2-4 a, KS1 a–KS4 a)
 *
 * **One core, many instruments** (KS1 a): the table carries the possible key range MIDI 21–108, each instrument its
 * own in `noteMin`/`noteMax` (group *Keys*). The groups follow the sections of `ToneBarPerformance` (Bar, Partner,
 * Mallet, Damper, Motor, Pickup, Bow, Output). **Tuned** are `partnerGain` (the level of the partner, with target
 * `partnerGainDb` at `partnerGainNote`, KS2 a) and after it the six windows of the bow (`bowForceLowPp` …, KS3 a); the
 * reference `outputReference` is set by `core::normalizeByTable` (IK2-10 a). Instruments without partner or without bow
 * carry a value without effect there (the tuner writes it with origin) — a tuned value is never missing (IK2-11 a).
 *
 * **Adapter** (note path): the first note of the job; velocity level and pitch from outside; the damper acts from the
 * end of the note (`end − start`, as on the grand piano — sustain and sostenuto are in the planning), with the contact
 * pressure of the lane `damperPressure` (default 1); the lane `motor` (rev/s) becomes the passage lane of the motor
 * (without a lane no motor — the phase of the discs starts at 0, so that equal notes stay equal tones); `malletOffset`
 * shifts the strike position; `bowed` (≥ 0.5 at the start) bows the note from `bowedFrom` on, with the expression as
 * the path of the bow.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/tonebar/ToneBar.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::tonebar
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`, KS4 a).
inline constexpr std::string_view kCoreName = "bar";

/// The lanes that the core reads (§6a: the editor shows exactly these; in the loop with 31g).
inline constexpr std::string_view kLaneMotor = "motor";                  ///< rotation speed in rev/s
inline constexpr std::string_view kLaneBowed = "bowed";             ///< 0/1 at the start of the note
inline constexpr std::string_view kLaneMalletPlace = "malletOffset";    ///< deviation of the strike position, x/L
inline constexpr std::string_view kLaneDamperPressure = "damperPressure";  ///< 0 … 1 (half pedal)

/// The names of the tuned values, in the order of the table.
inline constexpr std::string_view kPartnerLevel = "partnerGain";
inline constexpr std::string_view kBowLow[3] = {"bowForceLowPp", "bowForceLowMf", "bowForceLowFf"};
inline constexpr std::string_view kBowHigh[3] = {"bowForceHighPp", "bowForceHighMf", "bowForceHighFf"};
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const ToneBarPerformance& performance);
/// The performance from sanitized values; if a value is missing, the default of `ToneBarPerformance` stays.
[[nodiscard]] ToneBarPerformance performanceFrom(const Values& values);

/// The stroke for the first note of a job (see header).
[[nodiscard]] ToneBarStroke strokeFrom(const ToneBarPerformance& performance, const ToneJob& job);

/// A preset: a bundled instrument of the core (KS4 a) — name of the file, title, the values without tuned values
/// and reference (those are set by `InstrumentTuneTool`), whether it is shipped.
struct Preset
{
    std::string name;
    std::string title;
    ToneBarPerformance performance;
    bool shipped = true;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`) (the curves carry
    /// theirs in `performance`); the table carries those of the first preset
    SourcesPerValue sources;
};
/// The ten presets in the order of IC `allToneBarPerformances` (the steel drum not shipped, KS4 a).
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a): `valuesFrom(performance)`, plus for each value without a curve
/// the sources of the preset, otherwise `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// A bar percussion instrument behind `ToneCore`.
class ToneBarCore final : public ToneCore
{
public:
    explicit ToneBarCore(ToneBarPerformance performance);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// One note (note path) with `job.frames` values; silent without a note. Internal quantity `contact`: contact time
    /// in s and force peak in N.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const ToneBarPerformance& performance() const { return m_performance; }

private:
    ToneBarPerformance m_performance;
};

}  // namespace lumi::core_models::tonebar
