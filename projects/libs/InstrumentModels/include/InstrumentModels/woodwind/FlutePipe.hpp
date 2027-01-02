/**
 * @file FlutePipe.hpp
 * @brief Class 9 (air jet and tube, stage 38): the tube of one fingering in the time domain, seen from the mouth (38-7a)
 *
 * The same filters and the same time step as at the reeds (`Pipe.hpp`): p = `Pipe::previous()` + `Pipe::passThrough()`·u with the flow u in the
 * mouth. What differs is the other end of the tube — at a flute the mouth is open too, and the jet works on a mass of air in it:
 *
 * - **In the time step** stay that mass (`lumpedMass`) and the resistance of its radiation, because the jet drives across them and the player
 *   moves the lips.
 * - **In the filter** is everything behind them. At a window (recorder, shakuhachi, organ pipe) this is the bore. At a mouth hole (flute) it is the
 *   hole with the piece up to the cork and `kFixedLipM` of the pipe that stands for the lips; the rest of that pipe is the mass.
 *
 * **Sound outside:** mean pressure at 1 m of mouth, open holes and end together (`radiatingFlow`), as a minimum-phase filter on the forward wave
 * behind the mouth. The flow in the mouth alone would not do: where it has a zero, the other openings still sound.
 *
 * **Divided tube:** a fingering with the thumb hole as its register hole (recorder, `Flute::divides`) is divided there like the reeds, with the loss of
 * the jet in the hole (S327). The sound then follows the wave below the hole, with the hole taken as linear.
 *
 * Pure C++ without Qt, deterministic. Checks: `docs/modellierung/luftstrahl-rohr/2027-01-01_S331_rohr_und_strahl.md`.
 */
#pragma once

#include "InstrumentModels/woodwind/Flutes.hpp"
#include "InstrumentModels/woodwind/Pipe.hpp"

#include <memory>
#include <mutex>
#include <optional>
#include <span>

namespace lumi::core_models::woodwind
{

/// Of the pipe that stands for the lips, in the filter [m]; an alto flute has it larger by its scale (`fixedLipM`).
inline constexpr double kFixedLipM = 2e-3;
[[nodiscard]] double fixedLipM(const Mouth& mouth);
/// The mass in the time step per density [1/m]: of a window all of it, of a mouth hole that of the lips beyond the fixed part.
[[nodiscard]] double lumpedMass(const Mouth& mouth);
/// The resistance of the radiation beside a mass per density [Pa·s/m³]: in parallel to it, it gives ρω²/(4πc) at low frequencies.
[[nodiscard]] double radiationResistance(double massPerDensity, const Air& air);

/// The filters behind the lumped mass for a fingering.
[[nodiscard]] PipeFilter flutePipeFilter(const Flute& flute, const Fingering& fingering, const Air& air, int rate = kPipeRate, const PipeTaps& taps = {});

/// The filters of an instrument, each fingering computed once on first use; usable from any thread.
class FlutePipes
{
public:
    explicit FlutePipes(Flute instrument);
    /// A rank of organ pipes, one for each key from `from` to `to`.
    FlutePipes(const PipeScale& scale, int from, int to);

    /// The instrument of a sounding key and its fingering; nullptr if there is none.
    struct Note
    {
        std::shared_ptr<const Flute> flute;
        const Fingering* fingering = nullptr;
        std::shared_ptr<const PipeFilter> filter;
    };
    [[nodiscard]] const Note* at(int key) const;
    /// Computes these keys on the pool (unknown ones are skipped).
    void prepare(std::span<const int> keys) const;
    [[nodiscard]] const Air& air() const { return m_air; }

private:
    struct Slot
    {
        std::once_flag once;
        Note note;
    };
    static constexpr int kKeys = 128;
    std::shared_ptr<const Flute> m_instrument;  // nullptr for a rank
    PipeScale m_scale;
    int m_from = 0, m_to = kKeys - 1;
    Air m_air;
    std::unique_ptr<Slot[]> m_slots;
};

}  // namespace lumi::core_models::woodwind
