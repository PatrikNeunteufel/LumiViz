/**
 * @file ReedCore.hpp
 * @brief InstrumentModels, core `freeReed` (class 10, free reed): table, values ↔ performance, adapter, the
 *        presets of the instruments (Instrumente_IC_Konzept.md 34j-2, IK2-3 a, IK2-4 a, IK2-8 a, IK2-10 a, IK2-11 a)
 *
 * **One core, four instruments** (KS1 a): the table carries the possible key range MIDI 21–108, each instrument its
 * own in `noteMin`/`noteMax` (group *Keys*, plus `bassBelow`: below it the bass side of the accordion plays, 0 =
 * none). The groups follow the sections of `ReedPerformance` (Keys, Reed, Chamber, Wind, Ranks, Bass ranks, Case,
 * Tunable, Output); the courses are lists. **Algorithm version 2** (34j-6): the quantities of the reed (*Reed*) and of
 * the chamber (*Chamber*) are curves per key with evidence level and sources per curve; *Wind* is one pressure range
 * for all keys (`windMin`, `windMax`, ZV2 a). **Tuned** (IK2-11 a) are f₀ of the reed per note (`reedFrequency`) at the
 * mean pressure (ZV5 a), the bend via the valve per key (ZV8 a: `bendStep1` … `bendStep7` at the openings 2^(−k/4), plus
 * `bendLimitOpening`, `bendLimitCent`), velocity level → strength per key (ZV10 a: `strengthAtLevel2` …
 * `strengthAtLevel20`) and the release tail per key (ZV11 a: `releaseTime`) — the tuner
 * `InstrumentMeasure/ZungeStimmen`. Up to algorithm version 1 it also tuned a pressure window per note in which the
 * expression selected (IC); the window is now a check quantity ("every key covers the wind range"). The reference
 * `outputReference` is set by `core::normalizeByTable` with the probe of LumiViz (middle of the key range, 1 s).
 *
 * **Adapter** (note path): the first note of the job; the strength is the strength of the velocity level at the played
 * key (`strengthAt`, ZV10 a) times the expression (lane `expression`, 1 without a lane — SK4 a) and selects the
 * pressure in the wind range; `vibrato` (cents) modulates the pressure at 5 Hz; it is held until the end of the note,
 * then the wind drops off in 30 ms. `pitch` (cents, ZV9 a) closes the valve via the tuned curve of the key
 * (`valveForCent`: downward only, clipped at its limit; ZV7 a, ZV8 a). If the lanes run (more than one point), the core
 * reads them over time, plus `bellows` (34j-7, ZV3 a). The pitch comes from the note, not from `hz`. The tail is the tuned
 * release tail of the key (ZV11 a).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/reed/Reed.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::reed
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`, IK2-8 a: after the method).
inline constexpr std::string_view kCoreName = "freeReed";

/// The names of the tuned values, in the order of the table.
inline constexpr std::string_view kNaturalFrequency = "reedFrequency";
/// ZV8 a: the bend per key — `bendStep1` … `bendStep7` (cents at the openings `bendStep(k)`) and the limit.
inline constexpr std::string_view kBendLimitOpening = "bendLimitOpening";
inline constexpr std::string_view kBendLimitCent = "bendLimitCent";
[[nodiscard]] std::string bendStepName(int k);  ///< k = 0 … kBendSteps − 1
/// ZV10 a: velocity level → strength per key — `strengthAtLevel2` … `strengthAtLevel20` (the strength at −2 … −20 dB).
[[nodiscard]] std::string strengthLevelName(int k);  ///< k = 0 … kStrengthLevels − 1
/// ZV11 a: the release tail per key after the wind (seconds).
inline constexpr std::string_view kTail = "releaseTime";
/// All tuned values in the order of the table.
[[nodiscard]] std::vector<std::string> tunedNames();
/// The lane of the bellows direction (34j-7, ZV3 a): 0/1, at the change the pressure dips; in the loop only with 31g
/// (like `motor`).
inline constexpr std::string_view kLaneBellows = "bellows";
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";
/// The internal quantity: the peak of the displacement of the first reed / its length.
inline constexpr std::string_view kInnerTip = "reedTip";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const ReedPerformance& performance);
/// The performance from sanitized values; if a value is missing, the default of `ReedPerformance` stays.
[[nodiscard]] ReedPerformance performanceFrom(const Values& values);

/// The stroke for the first note of a job (see header); the velocity level via the tuned curves of the performance.
[[nodiscard]] ReedStroke strokeFrom(const ReedPerformance& performance, const ToneJob& job);

/// A preset: an instrument of the core — name of the file, title, the values without tuned values and reference (those
/// are set by `InstrumentTuneTool`). The files come with 34j-8 (IK2-8 a), as far as 34j-5 supports them.
struct Preset
{
    std::string name;
    std::string title;
    ReedPerformance performance;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`); the table carries
    /// those of the first preset; the curves carry their sources themselves (34j-6)
    SourcesPerValue sources;
};
/// The four presets in the order of the IC defaults (accordion, harmonium, melodica, harmonica).
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a): `valuesFrom(performance)`, plus for each value without a curve
/// the sources of the preset, otherwise `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// A reed behind `ToneCore`.
class ReedCore final : public ToneCore
{
public:
    explicit ReedCore(ReedPerformance performance);

    /// The tuned release tail of the played key (`releaseTime`, ZV11 a), at most `maximum`.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// One note (note path) with `job.frames` values; silent without a note. Internal quantity `reedTip`.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const ReedPerformance& performance() const { return m_performance; }

private:
    ReedPerformance m_performance;
};

}  // namespace lumi::core_models::reed
