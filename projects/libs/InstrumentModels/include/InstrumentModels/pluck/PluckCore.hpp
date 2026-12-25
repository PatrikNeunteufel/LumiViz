/**
 * @file PluckCore.hpp
 * @brief InstrumentModels, core `pluckedString` (family 2, plucked string) algorithm version 2: table, values ↔
 *        performance, adapter, the presets of the instruments (Instrumente_IC_Konzept.md IK2-3 a, IK2-8 a, IK2-10 a,
 *        IK2-11 a, GZ1-1 a, GZ5 a, GZ7 a, ZK1 a, ZK2 a, ZB1 a; cut sequence 34k-7d-4 (c), (e))
 *
 * **One core, five instruments** (KS1 a): the table carries the possible key range MIDI 21–108, each instrument its
 * own in `noteMin`/`noteMax` (group *Keys*). Groups: *Strings* (harp, harpsichord: the strings per key as curves; guitar,
 * lute, oud: the string set `stringSet` as a list, one entry per string with its course, plus scale length and frets),
 * *Pluck* (place, displacement or force, law per velocity level, angle, width, release velocity, end of the note),
 * *Tunable* (the table of the round-trip filter `loopFilterTable`, tuned from the strings — ZK1 a), *Output*
 * (reference), since 34k-7d-5 *Sympathetic strings* (which unplayed strings resonate), since 34k-7d-6 *Key knock* (the
 * key impulse), *Buff stop* and *Pedals* (the diagram of the harp). Like every value, the curves of the strings carry
 * the default of the first preset (the harpsichord); an instrument with a string set carries them but does not read
 * them — the set takes precedence (`PluckPerformance::perString`).
 *
 * **Adapter** (calculation path note): the first note of the job, string and fret from it (ZK2 a), held until its end,
 * after which the damper at the nut damps by 60 dB in `dampingTime` (ZN1 a). The core computes the body at the bridge
 * in its string loop (`bridgeInJob`, GZ5 a, GZ7 a): `computeAtBridge` outputs the force normal to the top plate per
 * bridge point — that of the note first, then those of the sympathetic strings (34k-7d-5) — divided by the reference;
 * without `Bridge` in the job (or without the bridge point of the note in it) it computes with a rigid bridge and
 * without sympathetic resonance (nothing couples the strings); a sympathetic string without a bridge point is dropped.
 * `compute` gives the sum of the forces as the tone (for reference and probes). The tone sets in `kPreRoll` after the
 * start of the note. The strength comes from the velocity level (TM1 a). At the end of the note the core damps only the
 * plucked strings, the sympathetic ones ring out freely (NF1 a). The key impulse (GZ10 a) hits the soundboard at the
 * bridge point of the note; with a rigid bridge there is none. The buff stop (GZ11 a) sits on the plucked strings. The
 * pedals of the harp determine the string played and tune the sympathetic ones (PD2 a, PD3 a).
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/pluck/Pluck.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::pluck
{

/// The name of the core in the factory and in the `.lvinst` (`"core"`, IK2-8 a: after the method).
inline constexpr std::string_view kCoreName = "pluckedString";
/// The version of the algorithm (ZB1 a: 2 since 34k-7d-4).
inline constexpr int kAlgorithmVersion = 2;
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const PluckPerformance& performance);
/// The performance from sanitized values; if a value is missing, the default of `PluckPerformance` stays.
[[nodiscard]] PluckPerformance performanceFrom(const Values& values);
/// 34k-8b (ZG2 a): the string set of the performance for the app — per course the open string, scale length, frets,
/// fretless; empty without a set (harp, harpsichord).
[[nodiscard]] CoreStringSet stringSetOf(const PluckPerformance& performance);

/// A preset: an instrument of the core — name of the file, title, the values without tuned table and reference (set by
/// `InstrumentTuneTool`). The files come with 34k-9.
struct Preset
{
    std::string name;
    std::string title;
    PluckPerformance performance;
    /// QM1 a: the sources of the values without a curve that are not our own default (`lumiviz`)
    SourcesPerValue sources;
    /// with a file under `asset/loop/instruments/` (like KL1 a): since 34k-9 all five (`test_LoopPluckInstruments.cpp`)
    bool shipped = true;
    /// GS-4-2 a (S261): the body under `asset/loop/instrument_bodies/`, empty = the same name (the guitar in D sounds
    /// on the body of the guitar)
    std::string body;
};
/// The presets (harpsichord, harp, guitar, guitar in D, lute, oud; GZ1 a, GZ1-1 a, GS-4-1 a).
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a).
[[nodiscard]] Values valuesOf(const Preset& templateValue);

/// A plucked string behind `ToneCore`.
class PluckCore final : public ToneCore
{
public:
    explicit PluckCore(PluckPerformance performance);

    /// After the end of the note: pre-roll, `dampingTime`, the slowest mode of the bridge in the job until −60 dB
    /// (ln 1000 / (π f η)), plus 20 ms; with a bridge and sympathetic strings at least until the slowest of them has
    /// fallen by 60 dB from the end of the note (`freeToSilence`, NF1 a).
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// The sum of the forces at the bridge points as the tone (`job.frames` values); silent without a note.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;
    /// The force per bridge point: that of the note first, then those of the sympathetic strings (without a note one,
    /// key −1, silent).
    void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities = nullptr) const override;
    /// The same in pieces, together identical bit for bit (NK1 a).
    [[nodiscard]] std::unique_ptr<BridgeCalculation> beginAtBridge(const ToneJob& job) const override;

    [[nodiscard]] const PluckPerformance& performance() const { return m_performance; }

private:
    PluckPerformance m_performance;
};

}  // namespace lumi::core_models::pluck
