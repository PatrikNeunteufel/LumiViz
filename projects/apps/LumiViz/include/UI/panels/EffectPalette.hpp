/**
 ****************************************************************************************
 * @file   EffectPalette.hpp
 * @brief  The effect palette: which modules can be inserted into a chain,
 *         with category, origin, role and short description
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * Until S79 the table was anonymous in `MultiEffectPanel.cpp` and only knew name,
 * factory and origin — enough for a combo, too little for a search. Since
 * S79 the palette window (`EffectPaletteWindow`) reads it as well, and
 * each entry carries role, short description and the original name (AVS/APE),
 * so that "Trans / Movement" can be found too.
 *
 * Entries with `make == nullptr` and without `milkElement` are category headers.
 ****************************************************************************************
 */
#pragma once

#include "visualizers/multieffect/EffectChain.hpp"

#include <QIcon>
#include <QString>

#include <vector>

namespace lumi::ui {

/// Where a module comes from. Avs = Nullsoft AVS builtin, Ape = AVS community
/// plugin (APE), MilkDrop = ported from MilkDrop, Native = LumiViz's own.
enum class Origin
{
    Avs,
    Ape,
    MilkDrop,
    Native
};

/// What a module does with the image (request Patrik 2026-08-06: Mesh Warp alone
/// in the chain stayed black — it was not visible that it is a transformer).
enum class Role
{
    Render,     ///< draws new content
    Transform,  ///< moves, deforms or feeds back the existing image
    Color,      ///< changes colors/pixels of the existing image
    Control,    ///< draws nothing: structure, beat, buffers, state
};

/// Content elements of a Milkdrop node (N3.1/N3.3): not a chain effect — they
/// end up in the PresetState of the selected Milkdrop node.
enum class MilkElement
{
    None,
    Wave,
    Shape,
    Sprite
};

struct EffectType
{
    const char* name;
    lumi::multieffect::EffectParams (*make)() = nullptr;
    Role role = Role::Control;
    Origin origin = Origin::Avs;
    const char* summary = "";       ///< one sentence, English (UI language)
    const char* originalName = "";  ///< name in the original (AVS menu, APE title)
    MilkElement milkElement = MilkElement::None;
    /// "Preset as Group" (S82): choose a preset file before inserting
    /// (.avs/.milk/.lvfx) — `make` provides the host group, its content comes
    /// from the file (MultiEffectVisualizer::buildPresetTree).
    bool fromFile = false;
    /// "Preset Reference" (S82): like fromFile, but as a preset reference — the
    /// chain only saves the path (HostGroupParams::link)
    bool asReference = false;

    [[nodiscard]] bool isHeader() const
    {
        return make == nullptr && milkElement == MilkElement::None;
    }
};

/// Trail of the karaoke layer (S89, KE3 — decision K1 a): only modules that
/// transform or color the existing image are allowed. What draws or
/// controls (also lists, groups, presets from files, Milkdrop elements)
/// does not belong in the trail.
[[nodiscard]] inline bool karaokeTrailAllowed(const EffectType& t)
{
    return t.make != nullptr && !t.fromFile && t.milkElement == MilkElement::None &&
           (t.role == Role::Transform || t.role == Role::Color);
}

/// The palette in display order (headers and entries mixed).
[[nodiscard]] const std::vector<EffectType>& effectPalette();

/// Category title without decorative dashes ("— Fractals —" -> "Fractals").
[[nodiscard]] QString paletteCategoryTitle(const EffectType& header);

/// Origin of an existing node, resolved via the palette.
[[nodiscard]] Origin originForParams(const lumi::multieffect::EffectParams& params);

[[nodiscard]] const QIcon& originIcon(Origin origin);
[[nodiscard]] QString originText(Origin origin);
[[nodiscard]] QString originToolTip(Origin origin);
[[nodiscard]] QString roleText(Role role);

}  // namespace lumi::ui
