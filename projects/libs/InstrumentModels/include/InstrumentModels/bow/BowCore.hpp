/**
 * @file BowCore.hpp
 * @brief InstrumentModels, core `bowedString` (family 3, bow and string): parameter table, values ↔ performance, presets
 *        (Instrumente_IC_Konzept.md stage 36-7)
 *
 * What the core computes stands in `Bow.hpp`; this is its table and its place in the factory.
 *
 * - **Table**: *Keys*, *Strings* (the list `strings`, the lowest first), *Finger*, *Rosin* (friction and hair), *Bowing* (the
 *   way of the strength the tuner starts from, bow length, vibrato), *Fluctuation*, *Tunable*, *Output*.
 * - **Tuned** (`kBowPath`): one entry per string with curves over the key — the loudest strength, and per strength pp to ff
 *   distance, force, acceleration and level. They depend on the body: the least force of the bow is set by what the body
 *   takes from the string. `kBodyChecksum` names the body they were tuned with (`setBody`), so another body makes them
 *   stale like any other input.
 * - **Section** (36-9d, BO40 a): the players and how they differ. One player is the instrument alone, bit for bit; from two
 *   on the factory builds a `SectionCore`. `createWithBodies` gives it further bodies, each with its own tuned lists
 *   (`CoreType::perBody`); the reference of the output is that of one player and the same for all.
 * - **Path of the app**: `bridgeInJob` (the core has the body in its loop and gives the force at the bridge point of the
 *   string), `continuousExcitation` with the lanes expression, pitch and vibrato, a fixed rate of 48 kHz (`kBowRate`).
 * - **Inner quantities**: `kInnerSlips`, the moments at which the string starts to slip, and `kInnerChanges`, those at which
 *   the bow turns (s from the start of the note) — the guard "one slip per period" reads them.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/bow/Bow.hpp"

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models::bow
{

/// The name of the core in the factory and in the `.lvinst`.
inline constexpr std::string_view kCoreName = "bowedString";
/// The tuned list.
inline constexpr std::string_view kBowPath = "bowPath";
/// The same for *Tasto*, with the mute, and both.
inline constexpr std::string_view kBowPathTasto = "bowPathTasto";
inline constexpr std::string_view kBowPathMuted = "bowPathMuted";
inline constexpr std::string_view kBowPathTastoMuted = "bowPathTastoMuted";
/// The spiccato (36-8d).
inline constexpr std::string_view kBowSpiccato = "bowSpiccato";
/// The body the list was tuned with, see `bodyChecksum`.
inline constexpr std::string_view kBodyChecksum = "bodyChecksum";
/// The reference of the output.
inline constexpr std::string_view kReference = "outputReference";
inline constexpr std::string_view kInnerSlips = "slips";
inline constexpr std::string_view kInnerChanges = "bowChanges";

/// The kind of the core: table, info and `create`.
[[nodiscard]] const CoreType& coreType();

/// The values of a performance in the order of the table (without fingerprints).
[[nodiscard]] Values valuesFrom(const BowPerformance& performance);
/// The performance from sanitized values.
[[nodiscard]] BowPerformance performanceFrom(const Values& values);

/// A number for the modes of the body at the bridge points of the strings; 0 without a body.
[[nodiscard]] int bodyChecksum(const BowPerformance& performance, const Bridge* bridge);
/// Writes the checksum of `bridge` into the values; the tuned list is stale if it was tuned with another body.
void setBody(Values& values, const Bridge* bridge);

/// A preset: an instrument of the core without its tuned values.
struct Preset
{
    std::string name;
    std::string title;
    BowPerformance performance;
    SourcesPerValue sources;  ///< of the values that are not our own default
};
/// Violin, viola, cello, double bass.
[[nodiscard]] const std::vector<Preset>& templates();
/// The values of a preset with their sources (QM1 a).
[[nodiscard]] Values valuesOf(const Preset& preset);

/// A bowed string behind `ToneCore`.
class BowCore final : public ToneCore
{
public:
    explicit BowCore(BowPerformance performance);

    /// Until the string alone is 60 dB down.
    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    /// The force on the bridge as a tone.
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;
    void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities = nullptr) const override;
    [[nodiscard]] std::unique_ptr<BridgeCalculation> beginAtBridge(const ToneJob& job) const override;

    [[nodiscard]] const BowPerformance& performance() const { return m_performance; }

private:
    BowPerformance m_performance;
    std::shared_ptr<const SteadyFriction> m_steady;
};

}  // namespace lumi::core_models::bow
