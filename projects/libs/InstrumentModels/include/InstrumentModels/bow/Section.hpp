/**
 * @file Section.hpp
 * @brief InstrumentModels, core `bowedString` (family 3): a section of players as one tone — every voice computed in full, the
 *        forces summed at the bridge (Instrumente_IC_Konzept.md stage 36-9b; BO36 a, BO37 a)
 *
 * - **Voices**: each is the note of the job played by the same core with its own tuning, vibrato and seed (`voiceJob`).
 *   Because the core and the body are linear in the force, the sum goes through the body once.
 * - **Tuning**: per voice and note, normal with `detuneCent` (BO37 a; Mattheij 2010).
 * - **Vibrato**: rate and width belong to the player and stay the same from note to note (`seatsOf`); who swings slower
 *   swings narrower (Li et al. 2017, four violinists). Their mean over the section is the rate of the instrument and the
 *   width of the lane. The phase is new for every note, evenly spread (assumed, not measured).
 * - **Level**: the sum divided by √N — voices of independent phase add up in power, so a section is as loud as one player.
 * - **One voice** is the player alone, bit for bit.
 * - **Seed 0** (tuner, reference, measurement): the voices still differ, always in the same way, but none of them fluctuates.
 *
 * All voices begin together and share one body; spread onsets and several bodies follow in 36-9c.
 *
 * Pure C++ without Qt, deterministic.
 */
#pragma once

#include "InstrumentCore/ToneCore.hpp"

#include <memory>
#include <vector>

namespace lumi::core_models::bow
{

inline constexpr int kSectionVoicesMax = 16;

/// How the players of a section differ.
struct SectionValues
{
    int voices = 8;                   ///< 1 … `kSectionVoicesMax`
    double detuneCent = 10.0;         ///< standard deviation of the tuning per voice and note
    double vibratoRateSpread = 0.55;  ///< standard deviation of the rate between the players, Hz
    double vibratoWidthSpread = 0.12; ///< … of the width, as a share of it (3 of 25 cents)
    double vibratoCoupling = 0.9;     ///< correlation of rate and width, −1 … 1

    [[nodiscard]] bool operator==(const SectionValues&) const = default;
};

/// What stays with a player from note to note.
struct Seat
{
    double vibratoRate = 5.5;   ///< Hz
    double vibratoWidth = 1.0;  ///< factor on the lane
};

/// The players of a section around the rate of the instrument. Mean and standard deviation over the section are exactly those of
/// the values, whatever its size (from two players on).
[[nodiscard]] std::vector<Seat> seatsOf(const SectionValues& values, double vibratoRate);

/// The job of the voice `voice` of a section: `job` with its own pitches, vibrato and seed.
[[nodiscard]] ToneJob voiceJob(const ToneJob& job, const SectionValues& values, const Seat& seat, int voice);

/// A section behind `ToneCore`.
class SectionCore final : public ToneCore
{
public:
    /// `player`: the core of one voice; `vibratoRate`: that of the instrument, Hz.
    SectionCore(std::shared_ptr<const ToneCore> player, double vibratoRate, SectionValues values);

    [[nodiscard]] Frames tail(const ToneJob& job, Frames maximum) const override;
    void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const override;
    /// The inner quantities are those of the first voice.
    void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities = nullptr) const override;
    [[nodiscard]] std::unique_ptr<BridgeCalculation> beginAtBridge(const ToneJob& job) const override;

    /// The jobs of the voices; one voice plays the job as it is.
    [[nodiscard]] std::vector<ToneJob> voicesOf(const ToneJob& job) const;

private:
    std::shared_ptr<const ToneCore> m_player;
    SectionValues m_values;
    std::vector<Seat> m_seats;
};

}  // namespace lumi::core_models::bow
