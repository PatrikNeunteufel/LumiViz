/**
 ****************************************************************************************
 * @file   MilkdropSamplerName.hpp
 * @brief  Splits a Milkdrop sampler identifier into file base name and
 *         filter/wrap state (S52 — replica of `plugin.cpp:2955`)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * SSOT for three places that used to have a rule of their own each: loading
 * the texture files, the question "does the preamble already declare it?" and
 * the choice of the sampler object when binding.
 *
 * The rule is in the source text of the reference
 * (`ref/winamp_orig/…/vis_milk2/plugin.cpp:2955`) and deviates in three points from
 * what we did before — each point cost us presets:
 *
 * 1. **`sampler_` is only cut off if it is there.** An unconditional
 *    `substr(8)` turned `sampler MilkDrop3_001` into the name `3_001` (file
 *    not found) and threw `std::out_of_range` on `sampler tex` — three characters, in 25 presets
 *    of the pack.
 * 2. **The filter/wrap prefix is case-insensitive** (`FW_` counts like `fw_`).
 * 3. **The reversed forms `WF_ CF_ WP_ CP_` count too.**
 *
 * The prefix is detected by `name[2] == '_'` at a length > 3 — exactly two
 * letters, nothing else. A pair of letters that does not match stays part of the
 * name (`ab_bild` looks for the file `ab_bild`).
 ****************************************************************************************
 */

#pragma once

#include <string>

namespace lumi::milkdrop {

/// Sampler identifier, split
struct SamplerName
{
    std::string root;      ///< Base name for the file search
    bool bilinear = true;  ///< false = point sampling (`P?_`)
    bool wrap = true;      ///< false = clamping (`?C_`)
};

/// @brief Split the identifier; see the file header for the rule.
[[nodiscard]] inline SamplerName parseSamplerName(const std::string& name)
{
    SamplerName out;
    out.root = (name.rfind("sampler_", 0) == 0) ? name.substr(8) : name;

    if (out.root.size() > 3 && out.root[2] == '_')
    {
        const auto up = [](char c) {
            return static_cast<char>((c >= 'a' && c <= 'z') ? c - ('a' - 'A') : c);
        };
        const char a = up(out.root[0]);
        const char b = up(out.root[1]);
        bool matched = true;
        if ((a == 'F' && b == 'W') || (a == 'W' && b == 'F'))
        {
            out.bilinear = true;
            out.wrap = true;
        }
        else if ((a == 'F' && b == 'C') || (a == 'C' && b == 'F'))
        {
            out.bilinear = true;
            out.wrap = false;
        }
        else if ((a == 'P' && b == 'W') || (a == 'W' && b == 'P'))
        {
            out.bilinear = false;
            out.wrap = true;
        }
        else if ((a == 'P' && b == 'C') || (a == 'C' && b == 'P'))
        {
            out.bilinear = false;
            out.wrap = false;
        }
        else
        {
            matched = false;
        }
        if (matched) out.root = out.root.substr(3);
    }
    return out;
}

}  // namespace lumi::milkdrop
