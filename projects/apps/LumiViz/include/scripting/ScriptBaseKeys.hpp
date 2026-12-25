/**
 ****************************************************************************************
 * @file   ScriptBaseKeys.hpp
 * @brief  SSOT of the reserved names of the unified Lumi script set, with
 *         origin — basis of the import collision rule (decision D2)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * `Vereinheitlichung_Konzept.md` §4: "reserved" acts **relative to the
 * import format**. A name that has a builtin meaning in the source format itself
 * is never renamed — it binds to the builtin, which IS the original semantics.
 * Renamed is only what has NO builtin meaning in the source format and collides
 * with the Lumi set.
 *
 * That is why every entry carries an origin field. For the .avs import exactly the
 * non-`Avs` entries are candidates for renaming.
 *
 * Evidenced by the AVS source (`ref/vis_avs`, `registerVar`): NO AVS effect
 * registers `bass`, `mid`, `treb`, `treble`, `vol`, `time` or `dt` — there
 * these are ordinary preset variables. `beat` is registered only by r_list
 * (r_list.cpp:378); the effect list codes take a path of their own in the
 * translator and are therefore not renamed.
 *
 * Occasion (S51): "Alien Alloy" runs a low-pass in `vol`
 * (`vol=vol*0.9+getspec(0.5,1,0)`) that drives the swirl strength and time step of the
 * Dynamic Movement. Because the injection layer sets `vol` per frame,
 * the accumulator could never grow: the content moved only half as far into the
 * image (34184 versus 59043 drawn pixels).
 *
 * Scope: this header starts with the VARIABLES because that is where collisions
 * measurably occurred. Function and constant categories come with the
 * unification package (concept §4, consumers: both importers, the
 * injection layer, the script editor, tests).
 ****************************************************************************************
 */

#pragma once

#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace lumi::scripting {

/// Where a reserved name comes from — decides the collision rule.
enum class KeyOrigin
{
    Avs,   ///< Builtin in AVS (r_*.cpp registerVar)
    Milk,  ///< Builtin in MilkDrop
    Lumi   ///< LumiViz extension, builtin in neither of the two formats
};

struct BaseKey
{
    std::string_view name;
    KeyOrigin origin;
};

/**
 * @brief The names that the injection layer sets on EVERY script module.
 *
 * `beat` is included as `Avs` because r_list registers it — the
 * effect list semantics are thus the original semantics and must not
 * be renamed.
 */
inline constexpr std::array<BaseKey, 8> kInjectedKeys = {{
    {"bass", KeyOrigin::Milk},
    {"mid", KeyOrigin::Milk},
    {"treb", KeyOrigin::Milk},
    {"treble", KeyOrigin::Milk},
    {"vol", KeyOrigin::Milk},
    {"beat", KeyOrigin::Avs},
    {"time", KeyOrigin::Milk},
    {"dt", KeyOrigin::Lumi},
}};

/// @brief EEL is case-insensitive — comparisons use ASCII lower case.
[[nodiscard]] inline bool equalsIgnoreCase(std::string_view a, std::string_view b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        const auto ca = static_cast<unsigned char>(a[i]);
        const auto cb = static_cast<unsigned char>(b[i]);
        if (std::tolower(ca) != std::tolower(cb)) return false;
    }
    return true;
}

/**
 * @brief Is @p name a candidate for renaming in the .avs import?
 *
 * True for reserved names that have no builtin meaning in AVS. This
 * keeps the read-before-write case exact: a renamed variable that is never
 * written still starts uninitialized (= 0) instead of delivering the injection
 * value (concept §4, "semantics-preserving").
 */
[[nodiscard]] inline bool collidesOnAvsImport(std::string_view name)
{
    for (const BaseKey& key : kInjectedKeys)
    {
        if (key.origin != KeyOrigin::Avs && equalsIgnoreCase(name, key.name))
        {
            return true;
        }
    }
    return false;
}

/**
 * @brief The registry spelling of a reserved name (otherwise @p name).
 *
 * Rename targets MUST be canonical: EEL is case-insensitive, the
 * transpiled Lua is not. If a preset wrote `VOL` in one slot and `vol` in
 * another, `VOL_p` and `vol_p` would be two different
 * Lua variables — the state would be split again.
 */
[[nodiscard]] inline std::string_view canonicalKey(std::string_view name)
{
    for (const BaseKey& key : kInjectedKeys)
    {
        if (equalsIgnoreCase(name, key.name)) return key.name;
    }
    return name;
}

/// @brief Rename scheme D2: `name` → `name_p`, on a further collision
///        `name_p2`, `name_p3`, … (@p attempt 0 = `_p`). Always canonical.
[[nodiscard]] inline std::string privateName(std::string_view name, int attempt)
{
    std::string out(canonicalKey(name));
    out += "_p";
    if (attempt > 0) out += std::to_string(attempt + 1);
    return out;
}

}  // namespace lumi::scripting
