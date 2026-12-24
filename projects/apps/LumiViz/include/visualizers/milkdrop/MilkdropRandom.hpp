/**
 ****************************************************************************************
 * @file   MilkdropRandom.hpp
 * @brief  The random data of the MilkDrop core — SHARED source for LumiViz and
 *         MilkdropRef (Session 80): noise textures, rand_preset, rot_* parameters
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 * @version 1.0.0
 *
 * @details
 * **Why this should be shared** (modelled on `ColdStartSeed.hpp`, S75): the original
 * rolls the dice in three places that visibly shape a preset —
 *
 * - the noise textures `noise_lq/lq_lite/mq/hq` and `noisevol_lq/hq`
 *   (`plugin.cpp:2427`, `AddNoiseTex`/`AddNoiseVol`) from
 *   `srand(QueryPerformanceCounter ^ rand())` — that is, from the CLOCK;
 * - `rand_preset` and the `rot_*` parameters (`state.cpp:1875`,
 *   `RandomizePresetVars`) from `rand()` on every load;
 * - `rand_frame` every frame (`milkdropfs.cpp:779`).
 *
 * So for presets that live on this, the reference ITSELF is not
 * reproducible — two runs show different images, and a comparison
 * with us mostly measures the dice. Finding S80 on `martin - stratospheric
 * turbulences` (tunnel and "window" in a different place).
 *
 * LumiViz derives the same quantities deterministically. The formulas are here,
 * Qt-free and C++14, so that `MilkdropRef --zufall-lumiviz` can write them into
 * the core after loading — the core itself stays untouched (same way as
 * `--saat`). After that both sides roll the same.
 *
 * **Limit:** the core sets `rand_frame` anew in the MIDDLE of the frame; the host cannot
 * get at it there. Presets that use `rand_frame` stay incomparable in this
 * point.
 *
 * The code was MOVED here from `MilkdropVisualizer.cpp` (S80), not
 * rewritten: LumiViz computes bit-identically to before.
 ****************************************************************************************
 */

#ifndef LUMI_MILKDROP_RANDOM_HPP
#define LUMI_MILKDROP_RANDOM_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace lumi {
namespace randomness {

/// Start value of the rand_preset/rot generator (before the first load).
constexpr unsigned int kRandSeedInit = 0x9e3779b9u;

/// One step of the LCG that LumiViz uses for rand_preset/rot/rand_frame.
inline unsigned int lcg(unsigned int s)
{
    return s * 1664525u + 1013904223u;
}

/// Random number 0..1 from the LCG (the state is advanced).
inline float rand01(unsigned int& s)
{
    s = lcg(s);
    return static_cast<float>(s >> 8) / 16777216.0f;
}

/// Four random numbers in the order that LumiViz unintentionally had up to
/// S80: the old code drew them as function arguments
/// (`QVector4D(rand01(s), rand01(s), …)`), and both MSVC and clang (MSVC ABI)
/// evaluate arguments from RIGHT to left — the first number ended up in w.
/// Fixed in place so that existing looks stay bit-identical.
inline std::array<float, 4> fourBackward(unsigned int& s)
{
    const float d = rand01(s);
    const float c = rand01(s);
    const float b = rand01(s);
    const float a = rand01(s);
    return {{a, b, c, d}};
}

/// rand_preset from the load seed (LumiViz: m_randSeed after loading).
inline std::array<float, 4> randPreset(unsigned int seed)
{
    unsigned int rs = seed;
    return fourBackward(rs);
}

/// Parameters of a rot_* matrix (state.cpp:RandomizePresetVars).
struct RotValues
{
    float base[3];   ///< Start angles x/y/z
    float speed[3];  ///< Angle per second x/y/z
    float xlate[3];  ///< Shift x/y/z
};

/// The 20 rot_* parameter sets from the load seed. The rotation speed
/// grows with the index — 0.9*(k/8)^3.2 makes rot_s1 practically static.
inline std::array<RotValues, 20> rotationValues(unsigned int seed)
{
    std::array<RotValues, 20> out{};
    unsigned int s = seed;
    const auto frand = [&s]() {
        s = lcg(s);
        return static_cast<float>(s >> 8) / 16777216.0f;
    };
    for (std::size_t k = 0; k < out.size(); ++k)
    {
        const float rotMult = 0.9f * std::pow(static_cast<float>(k) / 8.0f, 3.2f);
        RotValues& p = out[k];
        for (int a = 0; a < 3; ++a)
        {
            p.xlate[a] = frand() * 2.0f - 1.0f;
            p.base[a] = frand() * 6.28f;
            p.speed[a] = (frand() * 2.0f - 1.0f) * rotMult;
        }
    }
    return out;
}

/// One generated noise texture: RGBA bytes, rows (or slices) one after the other.
struct NoiseImage
{
    int size = 0;               ///< Edge length (2D: n×n, 3D: n×n×n)
    std::vector<unsigned char> rgba;
};

/// All six noise textures in the order of the original:
/// [0] noise_lq 256/1 · [1] noise_lq_lite 32/1 · [2] noise_mq 256/4 ·
/// [3] noise_hq 256/8 · [4] noisevol_lq 32³/1 · [5] noisevol_hq 32³/4.
///
/// AddNoiseTex/AddNoiseVol port (C2/C3, plugin.cpp:2427-2717): random bytes in the
/// range [RANGE/2, RANGE*1.5) mod 256 (RANGE 216 for zoom>1, otherwise 256), then
/// for zoom>1 cubic interpolation — X on the main rows, then Y (and Z)
/// (Catmull-Rom with clamp; PORT: approximation of dwCubicInterpolate).
inline std::array<NoiseImage, 6> noiseImages()
{
    std::array<NoiseImage, 6> out;
    unsigned int seed = 0x1234567u;
    const auto nextRand = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return seed >> 8;
    };
    const auto catmull = [](int p0, int p1, int p2, int p3, float t) {
        const float y = p1 + 0.5f * t *
                                 (p2 - p0 +
                                  t * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 +
                                       t * (3.0f * (p1 - p2) + p3 - p0)));
        // (std::min)/(std::max) in parentheses: windows.h defines min/max as
        // macros, and MilkdropRef includes both
        return static_cast<unsigned char>(
            (std::min)((std::max)(static_cast<int>(y + 0.5f), 0), 255));
    };
    struct Spec
    {
        int size;
        int zoom;
    };
    const std::array<Spec, 4> specs = {{{256, 1}, {32, 1}, {256, 4}, {256, 8}}};
    for (std::size_t i = 0; i < specs.size(); ++i)
    {
        const int n = specs[i].size;
        const int zoom = specs[i].zoom;
        const unsigned int range = (zoom > 1) ? 216u : 256u;
        std::vector<unsigned char>& pixels = out[i].rgba;
        out[i].size = n;
        pixels.resize(static_cast<std::size_t>(n) * n * 4);
        for (unsigned char& p : pixels)
        {
            p = static_cast<unsigned char>((nextRand() % range + range / 2) & 0xFFu);
        }
        if (zoom > 1)
        {
            const auto px = [&](int x, int y, int c) -> unsigned char& {
                return pixels[(static_cast<std::size_t>(y) * n + x) * 4 +
                              static_cast<std::size_t>(c)];
            };
            // X pass only on the main rows (y % zoom == 0)
            for (int y = 0; y < n; y += zoom)
            {
                for (int x = 0; x < n; ++x)
                {
                    if (x % zoom == 0) continue;
                    const int baseX = (x / zoom) * zoom + n;
                    const float t = static_cast<float>(x % zoom) / zoom;
                    for (int c = 0; c < 4; ++c)
                    {
                        px(x, y, c) = catmull(px((baseX - zoom) % n, y, c),
                                              px(baseX % n, y, c),
                                              px((baseX + zoom) % n, y, c),
                                              px((baseX + zoom * 2) % n, y, c), t);
                    }
                }
            }
            // Y pass on all columns
            for (int x = 0; x < n; ++x)
            {
                for (int y = 0; y < n; ++y)
                {
                    if (y % zoom == 0) continue;
                    const int baseY = (y / zoom) * zoom + n;
                    const float t = static_cast<float>(y % zoom) / zoom;
                    for (int c = 0; c < 4; ++c)
                    {
                        px(x, y, c) = catmull(px(x, (baseY - zoom) % n, c),
                                              px(x, baseY % n, c),
                                              px(x, (baseY + zoom) % n, c),
                                              px(x, (baseY + zoom * 2) % n, c), t);
                    }
                }
            }
        }
    }

    // Volume: 32^3, zoom 1 (LQ) and 4 (HQ); same random stream as above.
    // Cubic smoothing for zoom>1: X on the main rows of the main slices,
    // Y on the main slices, Z everywhere.
    const std::array<Spec, 2> volSpecs = {{{32, 1}, {32, 4}}};
    for (std::size_t i = 0; i < volSpecs.size(); ++i)
    {
        const int n = volSpecs[i].size;
        const int zoom = volSpecs[i].zoom;
        const unsigned int range = (zoom > 1) ? 216u : 256u;
        std::vector<unsigned char>& voxels = out[4 + i].rgba;
        out[4 + i].size = n;
        voxels.resize(static_cast<std::size_t>(n) * n * n * 4);
        for (unsigned char& p : voxels)
        {
            p = static_cast<unsigned char>((nextRand() % range + range / 2) & 0xFFu);
        }
        if (zoom > 1)
        {
            const auto vx = [&](int x, int y, int z, int c) -> unsigned char& {
                return voxels[((static_cast<std::size_t>(z) * n + y) * n + x) * 4 +
                              static_cast<std::size_t>(c)];
            };
            for (int z = 0; z < n; z += zoom)
                for (int y = 0; y < n; y += zoom)
                    for (int x = 0; x < n; ++x)
                    {
                        if (x % zoom == 0) continue;
                        const int baseX = (x / zoom) * zoom + n;
                        const float t = static_cast<float>(x % zoom) / zoom;
                        for (int c = 0; c < 4; ++c)
                        {
                            vx(x, y, z, c) = catmull(vx((baseX - zoom) % n, y, z, c),
                                                     vx(baseX % n, y, z, c),
                                                     vx((baseX + zoom) % n, y, z, c),
                                                     vx((baseX + zoom * 2) % n, y, z, c), t);
                        }
                    }
            for (int z = 0; z < n; z += zoom)
                for (int x = 0; x < n; ++x)
                    for (int y = 0; y < n; ++y)
                    {
                        if (y % zoom == 0) continue;
                        const int baseY = (y / zoom) * zoom + n;
                        const float t = static_cast<float>(y % zoom) / zoom;
                        for (int c = 0; c < 4; ++c)
                        {
                            vx(x, y, z, c) = catmull(vx(x, (baseY - zoom) % n, z, c),
                                                     vx(x, baseY % n, z, c),
                                                     vx(x, (baseY + zoom) % n, z, c),
                                                     vx(x, (baseY + zoom * 2) % n, z, c), t);
                        }
                    }
            for (int x = 0; x < n; ++x)
                for (int y = 0; y < n; ++y)
                    for (int z = 0; z < n; ++z)
                    {
                        if (z % zoom == 0) continue;
                        const int baseZ = (z / zoom) * zoom + n;
                        const float t = static_cast<float>(z % zoom) / zoom;
                        for (int c = 0; c < 4; ++c)
                        {
                            vx(x, y, z, c) = catmull(vx(x, y, (baseZ - zoom) % n, c),
                                                     vx(x, y, baseZ % n, c),
                                                     vx(x, y, (baseZ + zoom) % n, c),
                                                     vx(x, y, (baseZ + zoom * 2) % n, c), t);
                        }
                    }
        }
    }
    return out;
}

}  // namespace randomness
}  // namespace lumi

#endif  // LUMI_MILKDROP_RANDOM_HPP
