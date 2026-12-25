/**
 ****************************************************************************************
 * @file   ShortcutRegistry.hpp
 * @brief  SSOT of the hotkey actions: identifier, default assignment, category,
 *         reservation (concept: docs/ui/Hotkey_Konzept.md)
 *
 * @author LumiPulse Team
 * @date   July 2026
 * @version 1.0.0
 *
 * @details
 * An action is a STABLE identifier, not a key (§3 of the concept). The
 * assignment is data, not code — it is in a table here, and a
 * change is a one-liner.
 *
 * Qt-free on purpose: the sequences are text in the `QKeySequence` format
 * ("PageDown", "Ctrl+Right"), so that the registry stays testable without Qt.
 * Translating and matching is done by the `ShortcutManager` in the UI layer.
 *
 * **Reservation (§2):** the standard transport keys permanently belong to the
 * audio player — even as long as they do nothing yet. Presets therefore get
 * their own, unmodified keys and explicitly NOT `Space`.
 ****************************************************************************************
 */

#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace lumi::services {

/// Structures the editor and carries the reservation rule.
enum class ShortcutCategory
{
    Transport,  ///< Audio playback (reserved, §2)
    Preset,     ///< Preset navigation (active directory / later playlist)
    View        ///< Window/view
};

struct ShortcutAction
{
    std::string_view id;               ///< e.g. "preset.next" — never moves
    std::string_view label;            ///< Display name in the editor
    ShortcutCategory category;
    std::string_view defaultSequence;  ///< QKeySequence text; empty = no key
    /// true = this key may only carry an action of THIS category (§2)
    bool reserved = false;
    /// false = registered and reserved, but without effect yet (stage 2)
    bool wired = true;
    /// true = rests in text fields ALSO as a Ctrl combination (S92, decision
    /// Patrik 4a). Otherwise: in a text field unmodified keys belong to the
    /// text, modified ones work everywhere. For switches that should not be
    /// triggered accidentally while writing a script.
    bool notWhileTyping = false;
};

/**
 * @brief The action table.
 *
 * Transport is deliberately complete already although `wired=false`:
 * this way the keys are occupied from now on and cannot accidentally be
 * assigned to preset actions.
 */
[[nodiscard]] inline const std::vector<ShortcutAction>& shortcutActions()
{
    static const std::vector<ShortcutAction> kActions = {
        // --- Transport: reserved (§2), wired since stage 2 --------------------
        {"transport.playPause", "Play / Pause", ShortcutCategory::Transport,
         "Space", true},
        {"transport.next", "Next Song", ShortcutCategory::Transport,
         "Ctrl+Right", true},
        {"transport.previous", "Previous Song", ShortcutCategory::Transport,
         "Ctrl+Left", true},
        {"transport.volumeUp", "Volume Up", ShortcutCategory::Transport,
         "Ctrl+Up", true},
        {"transport.volumeDown", "Volume Down", ShortcutCategory::Transport,
         "Ctrl+Down", true},

        // --- Preset: stage 1, acts on the active directory --------------------
        // Page down/page up instead of arrow keys (every list and every
        // editor needs those) and instead of Space/Backspace of the MilkDrop convention (Space is
        // transport according to §2). CAUTION: the sequences are QKeySequence text —
        // Qt knows these keys as "PgDown"/"PgUp", "PageDown" gives
        // Key_unknown and thus a dead default assignment (session 52).
        {"preset.next", "Next Preset", ShortcutCategory::Preset, "PgDown"},
        {"preset.previous", "Previous Preset", ShortcutCategory::Preset, "PgUp"},

        // --- View -------------------------------------------------------------
        // Wired since S129 (§9.5): F11 triggers here, the menu View →
        // Fullscreen only displays the key — and it now also works in the
        // fullscreen window, which the menu does not reach
        {"view.fullscreen", "Fullscreen", ShortcutCategory::View, "F11"},
        // Print: captures the visual instead of the screen. Windows may open the
        // Snipping Tool on the same key — that is a
        // Windows setting and outside of the app.
        {"view.screenshot", "Screenshot of the Visual", ShortcutCategory::View, "Print"},
        // S89 (KE4): karaoke layer on/off — the same switch as in the Karaoke
        // panel and in the menu View
        // … and it rests in text fields and in the script editor (S92, 4a): Ctrl+K
        // is easily pressed by accident there
        {"view.karaoke", "Karaoke On / Off", ShortcutCategory::View, "Ctrl+K", false, true, true},
    };
    return kActions;
}

/// @brief Action by identifier; nullptr if unknown.
[[nodiscard]] inline const ShortcutAction* shortcutAction(std::string_view id)
{
    for (const ShortcutAction& a : shortcutActions())
    {
        if (a.id == id) return &a;
    }
    return nullptr;
}

/// @brief Display name of a category (grouping in the editor).
[[nodiscard]] inline std::string_view shortcutCategoryLabel(ShortcutCategory c)
{
    switch (c)
    {
        case ShortcutCategory::Transport: return "Playback";
        case ShortcutCategory::Preset: return "Presets";
        case ShortcutCategory::View: return "View";
    }
    return "";
}

/**
 * @brief May @p id get the sequence @p sequence, or is it reserved?
 *
 * Reserved means: ANOTHER action holds it as its default assignment and its
 * category is protected. Then only an action of the same category may carry
 * it (§2) — otherwise a preset key takes `Space` away from the transport.
 * The comparison uses the canonical text form that the caller delivers.
 */
[[nodiscard]] inline bool shortcutSequenceReservedFor(std::string_view sequence,
                                                     std::string_view id)
{
    if (sequence.empty()) return false;
    const ShortcutAction* target = shortcutAction(id);
    for (const ShortcutAction& a : shortcutActions())
    {
        if (!a.reserved || a.id == id) continue;
        if (a.defaultSequence != sequence) continue;
        if (target == nullptr || target->category != a.category) return true;
    }
    return false;
}

}  // namespace lumi::services
