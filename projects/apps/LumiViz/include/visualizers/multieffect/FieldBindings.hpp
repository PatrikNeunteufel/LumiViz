/**
 ****************************************************************************************
 * @file   FieldBindings.hpp
 * @brief  Field table: every scalar node field with script name, kind, range, class
 *
 * @details
 * Block F, stage F1 (docs/visuals/Feldsteuerung_Konzept.md): the ONE way of
 * addressing the scalar fields (number, switch, enumeration, color) of all
 * `…Params` structs — basis for the generic script runner (F2), the
 * modulation without a formula (F4), reference/highlighter (F5) and later MIDI/OSC.
 *
 * The table is **generated** (`FieldBindings.cpp`), not maintained by hand:
 *
 * @code
 * python asset/calibration/fields/harvest_field_docs.py
 * @endcode
 *
 * Its sources are the inventory (which fields), the panel (kind, range) and a small
 * class/alias list in the harvester. Every entry accesses the field through
 * `std::get<XParams>(p).field` — so a renamed or deleted field is
 * a **compiler error**, not a silent hole.
 *
 * Names (decision E2a): `name` = JSON field name in lowercase (as in the
 * preset files); colors as `<name>_r/_g/_b` (0..1, the runner splits them).
 * Previous script names that deviate (`cx`, `rot`, `n`, `life` …) stay valid as
 * `alias` — with a scale of their own where the old name was scaled differently
 * (`alphain` = `inAdjustAlpha / 255`).
 ****************************************************************************************
 */

#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <type_traits>
#include <vector>

namespace lumi::multieffect::fieldtable
{

/// Kind of the field — determines the type handling on writing back (F2).
enum class Kind : std::uint8_t
{
    Integer,     ///< rounded
    Decimal,
    Switch,     ///< >= 0.5 = an
    Enumeration,  ///< rounded, clamped to lo..hi
    Color         ///< 0x00RRGGBB; in the script as <name>_r/_g/_b
};

/// How expensive a change is (decision E3a, extended by the Beat slot in S84).
enum class FieldClass : std::uint8_t
{
    Live,      ///< readable every frame, no follow-up cost
    Structure,  ///< A change rebuilds (buffer, mesh, grid) — not from the Frame slot
    State    ///< A change resets runtime state (start value) — cheap, but visible
};

/// Who runs the node's parameter script today.
enum class Carrier : std::uint8_t
{
    ParamScript,  ///< `runParamScript` in the renderer (strand D) — F2 takes over
    OwnHost,  ///< own script host (fractals, 3D …) — stage F2b
    None        ///< no parameter script
};

struct Field
{
    std::string_view field;   ///< JSON field name (as in the inventory/preset)
    std::string_view name;   ///< Script name (lowercase)
    std::string_view alias;  ///< previous deviating script name, "" = none
    double aliasScale;       ///< Script value under `alias` = field value * aliasScale
    Kind kind;
    FieldClass fieldClass;
    double lo;               ///< Range from the panel; NaN = none known
    double hi;
    double (*read)(const EffectParams&);
    void (*write)(EffectParams&, double);
};

struct Type
{
    std::string_view typeKey;  ///< like `effectTypeKey()`
    Carrier carrier;
    std::vector<Field> fields;
};

/// Table of the node type with variant index `index`; nullptr = no entry.
[[nodiscard]] const Type* type(std::size_t index);

/// Table of the type that `p` currently holds; nullptr = no entry.
[[nodiscard]] inline const Type* type(const EffectParams& p) { return type(p.index()); }

/// All types with entries (for tests, reference).
[[nodiscard]] const std::vector<const Type*>& all();

/// Block F (F2b, S85): script names of a table field that belong to the renderer
/// in a script host of its OWN — point outputs that are named like a field
/// (SuperScope 3D `size` per point), or inputs that the renderer
/// fixes before the script (Terrain 3D `res`/`resolution`: grid and
/// megabuf mirror are created before the run). The table does not feed them in
/// and does not read them back, and the reference does not list them as a field.
[[nodiscard]] inline bool rendererOwned(std::string_view typeKey, std::string_view name)
{
    // dynamicMovement (S86): the grid is fixed before the script (`xres`/`yres`),
    // and 18 presets of the collection use `blend` as a variable of their own.
    return (typeKey == "superScope3d" && name == "size") ||
           (typeKey == "terrain3d" && (name == "res" || name == "resolution")) ||
           (typeKey == "dynamicMovement" &&
            (name == "xres" || name == "yres" || name == "blend"));
}

/// Block F, F4c (S86, decision 1c a): types WITHOUT a script carrier whose renderer
/// nevertheless runs on the frame copy — each type opened individually, as soon as the
/// image comparison without modulation is bit-identical. Still closed are hostSwitcher
/// (runs before the frame in `runHostSwitchers`, not through `renderNode`) and
/// renderScale (`divisor` is read from the chain before the frame and rebuilds
/// the buffers); movement has no live number field.
[[nodiscard]] inline bool modulationWithoutCarrier(std::string_view typeKey)
{
    // SuperScope, Effect List, Dynamic Movement, host group, Host Switcher,
    // Text and AVI have had a script carrier since S86 and no longer need this
    // exception.
    return typeKey == "debugBars";
}

/// Block F, F4 (S85, decision 1a/1b): what can be modulated are the live number fields
/// (decimal, integer) of the types with a parameter script or a host of their own,
/// since F4c also of the opened types without a carrier (`modulationWithoutCarrier`) —
/// since F4b (S86) also the live color fields (brightness, hue or one
/// channel, `ModTarget`) — no switches, enumerations, structure fields, no
/// names owned by the renderer. SSOT for runtime, "~" button and tests.
[[nodiscard]] inline bool canModulate(const Type& t, const Field& f)
{
    return (t.carrier != Carrier::None || modulationWithoutCarrier(t.typeKey)) &&
           f.fieldClass == FieldClass::Live &&
           (f.kind == Kind::Decimal || f.kind == Kind::Integer || f.kind == Kind::Color) &&
           !rendererOwned(t.typeKey, f.name);
}

/// Field of a type by its JSON name (as in the file); nullptr = none.
[[nodiscard]] inline const Field* fieldByJson(const Type& t, std::string_view json)
{
    for (const Field& f : t.fields)
        if (f.field == json) return &f;
    return nullptr;
}

// --- Type handling: field value <-> double ----------------------------------

template <typename F>
[[nodiscard]] double read(const F& x)
{
    if constexpr (std::is_enum_v<F>)
        return static_cast<double>(static_cast<std::underlying_type_t<F>>(x));
    else
        return static_cast<double>(x);
}

/// Integer from a script value: TRUNCATED toward 0, like `(int)` in
/// EEL/AVS and like the renderers before the F2 migration (decision Patrik S85).
/// Non-finite values leave the field as it is; values that are too large are limited.
template <typename I>
[[nodiscard]] bool integer(double v, I& out)
{
    if (!std::isfinite(v)) return false;
    const double lo = static_cast<double>(std::numeric_limits<I>::lowest());
    const double hi = static_cast<double>(std::numeric_limits<I>::max());
    out = static_cast<I>(std::clamp(std::trunc(v), lo, hi));
    return true;
}

template <typename F>
void set(F& x, double v)
{
    if constexpr (std::is_same_v<F, bool>)
    {
        x = v >= 0.5;
    }
    else if constexpr (std::is_enum_v<F>)
    {
        std::underlying_type_t<F> u{};
        if (integer(v, u)) x = static_cast<F>(u);
    }
    else if constexpr (std::is_integral_v<F>)
    {
        F u{};
        if (integer(v, u)) x = u;
    }
    else
    {
        x = static_cast<F>(v);
    }
}

}  // namespace lumi::multieffect::fieldtable
