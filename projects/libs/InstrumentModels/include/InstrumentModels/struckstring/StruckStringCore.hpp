/**
 * @file StruckStringCore.hpp
 * @brief InstrumentModels, core `struckString` (class 1 rest, struck string): table, values ↔ performance, adapter, the
 *        presets of the instruments (Instrumente_IC_Konzept.md 34i-3, KL1 a, KL2 a, KL4 a, KL4-1 a)
 *
 * **One core, three instruments** (KL1 a): the clavinet (tangent: impulse and clamp, two pickups, amplifier) is
 * shipped; dulcimer and cimbalom (mallets, middle bridge, sympathetic resonance per clip) come along as presets, without a
 * file (Deluxe, like the steel drum in KS4 a). The table carries the possible key range A0–C8, each instrument its own in
 * `noteMin`/`noteMax` (group *Keys*, KS1 a); the curves span the whole table (KL4-1 a). The groups follow
 * `StringPerformance`: *Keys*, *String*, *Decay*, *Course*, *Excitation*, *Tangent*, *Damper*, *Pickups*, *Amp*, *Output*.
 * The reference `outputReference` is set by `core::normalizeByTable` (IK2-10 a, one round: the reference only divides
 * the output).
 *
 * **Adapter** (note path): the first note of the job; velocity level in dB and pitch from outside; released at the end
 * of the note (`end − start`; sustain is in the planning), the damper acts where the instrument has one. Lanes at the start
 * of the note (in the loop with 31g): `damperSlider` (0 … 1, the damper slider of the clavinet), `keyPressure` (cents
 * upward, clipped at the limit of the table — limit 0 until there is a measurement, IC F-4-1 a), `pickupSelection` (0
 * both, 1 bridge, 2 middle, 3 antiphase). Sympathetic resonance of the other courses exists only per clip
 * (`computeStringClip`; clip path with 31e/34k) — off here.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/struckstring/StruckString.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::struckstring
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`, KL1 a).
inline constexpr std::string_view kCoreName = "struckString";

/// The lanes that the core reads (§6a: the editor shows exactly these; in the loop with 31g).
inline constexpr std::string_view kLaneSlider = "damperSlider";    ///< 0 … 1 at the start of the note
inline constexpr std::string_view kLaneKeyPressure = "keyPressure";  ///< cents upward at the start of the note
inline constexpr std::string_view kLanePickup = "pickupSelection"; ///< 0 … 3 (`PickupSelection`) at the start of the note

/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table.
[[nodiscard]] Values valuesFrom(const StringPerformance& performance);
/// The performance from sanitized values; if a value is missing, the default of `StringPerformance` stays.
[[nodiscard]] StringPerformance performanceFrom(const Values& values);

/// The choice of pickups from the value of a lane `pickupSelection` (rounded, to 0 … 3).
[[nodiscard]] PickupSelection pickupSelectionFrom(double value);
/// The stroke for the first note of a job (see header).
[[nodiscard]] StringStroke strokeFrom(const StringPerformance& performance, const ToneJob& job);

/// A preset: a bundled instrument of the core — name of the file, title, the values without reference (that is set by
/// `InstrumentTuneTool`), whether it is shipped.
struct Preset
{
    std::string name;
    std::string title;
    StringPerformance performance;
    bool shipped = true;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`) (the curves carry
    /// theirs in `performance`); the table carries those of the first preset
    SourcesPerValue sources;
};
/// The presets in the order of IC `test_hammer_rest.cpp`: clavinet, hammered dulcimer, cimbalom (only the clavinet is
/// shipped, KL1 a).
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a).
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// A struck string behind `ToneCore`.
class StringCore final : public ToneCore
{
public:
    explicit StringCore(StringPerformance performance);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// One note (note path) with `job.frames` values; silent without a note. Internal quantities `contact` (contact time
    /// in s, force peak in N) and `release` (clavinet: the first partial of the whole string after the release, Hz).
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const StringPerformance& performance() const { return m_performance; }

private:
    StringPerformance m_performance;
};

}  // namespace lumi::core_models::struckstring
