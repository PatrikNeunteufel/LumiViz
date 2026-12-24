/**
 * @file HammerCore.hpp
 * @brief InstrumentModels, core `hammerString`: the grand piano as the first core behind `ToneCore` — table, values ↔
 *        performance, adapter (Instrumente_IC_Konzept.md 34d, IK2-3 a, IK2-4 a, FU1 a, FU2 a)
 *
 * The table carries the key range per instrument (group *Keys*, `noteMin`/`noteMax`, KL4 a — the curves span the
 * whole table A0–C8, KL4-1 a), the 22 curves from `curveSpecs()` (groups *String*, *Choir*, *Decay*, *Hammer*,
 * *Damper*) and the group *Pedals* (FU2 a): `undampedFrom`, `softFactor`, `moderatorStiffness`, `moderatorExponent`. The
 * soundboard is not in the table but on the layer (FU1 a) — the app convolves it.
 *
 * The adapter holds the performance (`HammerString`, `PedalValues`) and computes one note per job with `computeHammerTone`.
 * *Soft*, *Practice* and *Una corda* are pressed through the lanes `soft`, `practice` and `unaCorda` (value ≥ 0.5 at the
 * start of the note);
 * sustain and sostenuto are in the planning (`hold`); a half-pressed sustain comes as the lane `damper` (S306).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentModels/hammer/HammerString.hpp"
#include "InstrumentModels/hammer/HammerTone.hpp"
#include "InstrumentCore/ToneCore.hpp"

#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace lumi::core_models::hammer
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`).
inline constexpr std::string_view kCoreName = "hammerString";

/// The lanes that the core reads (FU2 a): pedal *Soft* and *Practice* pressed (0/1).
inline constexpr std::string_view kLaneSoft = "soft";
inline constexpr std::string_view kLanePractice = "practice";
/// Since 31f (UF11 a): *Una corda* pressed (0/1) — the hammer hits N − 1 strings of the course.
inline constexpr std::string_view kLaneUnaCorda = "unaCorda";
/// Since S306 (HP7-3 a): the position of the damper above the string, 0 (resting on it) … 1 (free), rounded to
/// `kDamperSteps` steps. A staircase: every point holds until the next. The first point is the release of the key (at
/// the latest the end of the note); without the lane the damper rests on the string from the end of the note. The
/// planning forms it from *Sustain*.
inline constexpr std::string_view kLaneMute = "damper";

/// The first key without a damper in the default: F6 — the top 20 keys (SFZ of *Salamander*: *Notes without
/// dampers* from `lokey=89`; D1 a, S152).
inline constexpr int kDefaultUndampedFrom = 89;

/// The values of the group *Pedals* (FU2 a; from IC `Keyboard`, class 1 rest).
struct PedalValues
{
    /// the first key without a damper; `kKeyMax` + 1 = every key has one
    int undampedFrom = kDefaultUndampedFrom;
    /// *Soft*: the hammer hits this much slower (1 = as without; open, IC K1 F-4-1 a)
    double softFactor = 1.0;
    /// *Practice*: the felt of the moderator in series, F = Q_m·δ_m^p_m (open, IC design §2.1)
    double moderatorStiffness = 2.0;
    double moderatorExponent = 2.0;

    [[nodiscard]] bool operator==(const PedalValues&) const = default;
};

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a hammer string (the key range `noteMin`/`noteMax` after KL4 a, all curves, plus the pedal values) in the
/// order of the table.
[[nodiscard]] Values valuesFrom(const HammerString& stringIndex, const PedalValues& pedals = {},
                             std::pair<int, int> keyRange = {kKeyMin, kKeyMax});
/// The hammer string from sanitized values (`sanitizeValues` without errors); if a curve is missing, it stays empty.
[[nodiscard]] HammerString stringFrom(const Values& values);
/// The pedal values from sanitized values; if one is missing, the default applies.
[[nodiscard]] PedalValues pedalValuesFrom(const Values& values);

/// A preset: a bundled instrument of the core besides the grand piano (34i, KL2 a) — name of the file, title, string
/// and pedal values, whether it is shipped. The grand piano itself is the table (`defaultHammerString`), not a preset.
struct Preset
{
    std::string name;
    std::string title;
    HammerString stringIndex;
    PedalValues pedals;
    /// the key range of the instrument (KL4 a), lowest and highest key
    std::pair<int, int> keyRange{kKeyMin, kKeyMax};
    bool shipped = true;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`) (the curves carry theirs
    /// in `stringIndex`)
    SourcesPerValue sources;
};
/// The presets from IC `VorgabenRest.cpp` in its order: Upright, Honky-tonk, CP-70 (34i-1).
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a): `valuesFrom(stringIndex, pedals)`, plus for each value without a
/// curve the sources of the preset, otherwise `lumiviz`.
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// The stroke for the first note of a job: key, pitch, velocity level, hold time (end − start), damper according to
/// `undampedFrom`, rate; Soft, Practice and Una corda from the lanes at the start of the note.
[[nodiscard]] HammerStrike strokeFrom(const ToneJob& job, const PedalValues& pedals);

/// The grand piano behind `ToneCore`.
class HammerCore final : public ToneCore
{
public:
    HammerCore(HammerString stringIndex, PedalValues pedals);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// One note (note path): the tone from `computeHammerTone` with `job.frames` values, in units of
    /// `kHammerForceReference` newtons at the bridge. Without a note it stays silent. Internal quantity `contact`:
    /// contact time in s and force peak in N. With a body in the job (`ToneJob::bridge`) the body brakes the string
    /// (31i-8, `backReaction`).
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;

    [[nodiscard]] const HammerString& stringIndex() const { return m_string; }
    [[nodiscard]] const PedalValues& pedals() const { return m_pedals; }

private:
    /// The braking of a key by this body, computed and remembered once per body and key.
    [[nodiscard]] std::vector<double> brakingFor(const std::shared_ptr<const Bridge>& bridge, int key) const;

    HammerString m_string;
    PedalValues m_pedals;
    mutable std::mutex m_mutex;
    mutable std::map<std::pair<std::shared_ptr<const Bridge>, int>, std::vector<double>> m_braking;
};

}  // namespace lumi::core_models::hammer
