/**
 ****************************************************************************************
 * @file   ColdStartSeed.hpp
 * @brief  The cold-start noise seed of the MilkDrop feedback buffer — SHARED
 *         source for LumiViz and MilkdropRef (Session 75).
 *
 * @author Patrik Neunteufel
 * @date   August 2026
 * @version 1.0.0
 *
 * @details
 * **Why this should be shared** (modeled on `SynthAudio.hpp`, S74): on a cold
 * start LumiViz scatters noise into the feedback buffer so that amplifier presets
 * ignite at all (S63). The original core has no counterpart and starts
 * with zeroed VRAM. In a reference comparison we therefore draw while the
 * reference stays black — proven in S75 on `Starfield`, `Helix`,
 * `The Beauty and the Math`.
 *
 * Until S74 this went unnoticed because the MilkDrop comparison ran as a BATCH: there
 * every preset inherits the image of its predecessor and therefore always shows something.
 * Evidence: `A_Blank.milk` + `B_Starfield.milk` — both report the same
 * mean, the "Starfield image" was the inherited Blank image.
 *
 * So that BOTH sides can begin in the same start state, the formula lives
 * here: Qt-free and C++14, so that the 32-bit D3D9 `MilkdropRef` compiles it
 * just as the app does.
 *
 * **Reservation about bit equality:** the seed is identical only for the same
 * buffer size. The core does not necessarily keep its feedback texture (`m_lpVS`)
 * at window size; the same formula then yields the same
 * noise statistics, but not the same image. That is enough for "does the preset
 * ignite", but not for a pixel comparison of the first frames.
 ****************************************************************************************
 */

#ifndef LUMI_COLD_START_SEED_HPP
#define LUMI_COLD_START_SEED_HPP

#include <cstddef>
#include <vector>

namespace lumi
{
namespace seed
{

/// Start value of the app since S63 — the default, so that the app's image does not change.
const unsigned int kSeed = 0x5EED63u;

/// No noise: black buffer like the zeroed VRAM of the reference.
const unsigned int kSeedOff = 0u;

/**
 * @brief A selection of start values for measurement series (requirement by Patrik, S75).
 *
 * A SINGLE seed only answers "do the images match for this one
 * noise pattern". More interesting is **how strongly a preset depends on the
 * start state at all**: if its image spreads more across several seeds
 * than the difference between the renderers, it is fundamentally
 * not comparable pixel by pixel — exactly the question of the S67 dark class, where the look
 * depends on non-zeroed VRAM. Measuring across several seeds separates "we
 * compute differently" from "the preset depends on the start state".
 *
 * `kSeedOff` belongs in every series: it is the state of the reference.
 */
inline std::vector<unsigned int> series()
{
    return {kSeedOff, kSeed, 0x13579BDFu, 0xA5A5A5A5u};
}

/**
 * @brief Noise base for the feedback buffer, 4 bytes per pixel (RGBA).
 *
 * xorshift32, one draw per pixel, RGB from the lower bytes, alpha opaque.
 * @p seed == `kSeedOff` yields a black (zeroed) base — the
 * reference start state and at the same time the defined semantics of the
 * buffer change "Clear" on the test bench.
 *
 * xorshift32 must never run with 0 (it would stay 0) — which is why 0 is taken as
 * "off" and not used as a noise start value.
 */
inline std::vector<unsigned char> basis(int w, int h, unsigned int seed)
{
    std::vector<unsigned char> noise(static_cast<std::size_t>(w) * h * 4);
    if (seed == kSeedOff) return noise;
    unsigned int s = seed;
    for (std::size_t i = 0; i < noise.size(); i += 4)
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        noise[i + 0] = static_cast<unsigned char>(s);
        noise[i + 1] = static_cast<unsigned char>(s >> 8);
        noise[i + 2] = static_cast<unsigned char>(s >> 16);
        noise[i + 3] = 255;
    }
    return noise;
}

}  // namespace seed
}  // namespace lumi

#endif  // LUMI_COLD_START_SEED_HPP
