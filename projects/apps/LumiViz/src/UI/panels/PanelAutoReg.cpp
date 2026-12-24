/**
 ****************************************************************************************
 * @file   PanelAutoReg.cpp
 * @brief  Application-specific panel registrations for LumiViz
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.1.0
 *
 * @details
 * This file defines the **LumiViz-specific panels**.
 * It is called automatically by PanelRegistry::instance() on first access.
 *
 * ## Panel list
 *
 * | ID | Title | Default Visible | Description |
 * |----|-------|-----------------|--------------|
 * | player | Player | true | Audio Player Controls |
 * | playlist | Playlist | true | Playlist Management |
 * | config | Visualizer Config | false | Active Visualizer Configuration |
 * | settings | Settings | false | Audio & Performance Settings |
 * | visual_select | Visualizers | true | Visualizer Selection |
 *
 * ## Separation of framework and app
 *
 * - **PanelRegistry.hpp/cpp** = reusable framework
 * - **PanelAutoReg.cpp** = LumiViz-specific panels (this file)
 *
 * ## Linker guarantee
 *
 * PanelRegistry.cpp declares `extern void initPanelDefaults(PanelRegistry&)`.
 * This reference forces the linker to include PanelAutoReg.cpp,
 * even with static libraries.
 *
 * ## Adding new panels
 *
 * 1. Create the panel class (derive from PanelBase)
 * 2. Include the header here
 * 3. Add the registration in initPanelDefaults()
 ****************************************************************************************
 */

#include "services/PanelRegistry.hpp"

// Panel Headers
#include "UI/panels/PlayerPanel.hpp"
#include "UI/panels/PlaylistPanel.hpp"
#include "UI/panels/AudioBrowserPanel.hpp"
#include "UI/panels/TagViewPanel.hpp"
#include "UI/panels/LyricsSyncPanel.hpp"
#include "UI/panels/KaraokePanel.hpp"
#include "UI/panels/ImportBrowserPanel.hpp"
#include "UI/panels/ShadertoyBrowserPanel.hpp"
#include "UI/panels/ConfigPanel.hpp"
#include "UI/panels/MultiEffectPanel.hpp"
#include "UI/panels/SettingsPanel.hpp"
#include "UI/panels/VisualSelectPanel.hpp"
#include "composer/ComposerPanel.hpp"  // Composer seam N8
#include "loop/LoopPanel.hpp"

// =============================================================================
// initPanelDefaults - Called by PanelRegistry::instance() on first access
// =============================================================================

/**
 * @brief Register all default panels for LumiViz
 * 
 * @param registry Reference to the PanelRegistry singleton
 * 
 * This function is called automatically by PanelRegistry::instance() on first access.
 * It registers all available panels.
 */
void initPanelDefaults(PanelRegistry& registry)
{
    // =========================================================================
    // PLAYER PANEL
    // =========================================================================
    // Audio playback controls (Play/Pause/Stop, Volume, Seek)
    
    registry.registerPanel(
        PanelDescriptor{
            "player",           // id
            "Player",           // title
            100,                // order
            true,               // defaultVisible
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<PlayerPanel>(svc);
        },
        false);
    
    // =========================================================================
    // PLAYLIST PANEL
    // =========================================================================
    // Playlist management (Add, Remove, Reorder tracks)
    
    registry.registerPanel(
        PanelDescriptor{
            "playlist",         // id
            "Playlist",         // title
            200,                // order
            true,               // defaultVisible
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<PlaylistPanel>(svc);
        },
        false);
    
    // =========================================================================
    // EFFECT BROWSER PANEL (.avs/.milk/.lvfx preset folder browser)
    // =========================================================================
    // Browse a folder of presets; double-click loads into the host. Title since
    // S82 "Effect Browser" (also loads the user's own .lvfx) — the id stays
    // "import_browser": the dock layout and the saved folder depend on it.

    registry.registerPanel(
        PanelDescriptor{
            "import_browser",   // id (deliberately unchanged, see above)
            "Effect Browser",   // title
            250,                // order
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<ImportBrowserPanel>(svc);
        },
        false);

    // =========================================================================
    // AUDIO BROWSER PANEL (S84) — folder of music, counterpart to the Effect
    // Browser: double-click plays, dragging into playlist/player/visualization.
    // =========================================================================

    registry.registerPanel(
        PanelDescriptor{
            "audio_browser",    // id
            "Audio Browser",    // title
            240,                // order (before the Effect Browser)
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<AudioBrowserPanel>(svc);
        },
        false);

    // =========================================================================
    // TAG VIEW PANEL (S86) — tags and cover of the running title, display only
    // =========================================================================

    registry.registerPanel(
        PanelDescriptor{
            "tag_view",         // id
            "Tag View",         // title
            245,                // order (after the Audio Browser)
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<TagViewPanel>(svc);
        },
        false);

    // =========================================================================
    // LYRICS SYNC PANEL (S87) — resynchronize lyrics (times per line)
    // =========================================================================

    registry.registerPanel(
        PanelDescriptor{
            "lyrics_sync",      // id
            "Lyrics Sync",      // title
            246,                // order (after Tag View)
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<LyricsSyncPanel>(svc);
        },
        false);

    // =========================================================================
    // KARAOKE PANEL (S89, KE2) — lyrics on top of every preset: switches,
    // karaoke presets, appearance of the line
    // =========================================================================

    registry.registerPanel(
        PanelDescriptor{
            "karaoke",          // id
            "Karaoke",          // title
            247,                // order (after Lyrics Sync)
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<KaraokePanel>(svc);
        },
        false);

    // =========================================================================
    // SHADERTOY BROWSER PANEL (strand S3)
    // =========================================================================
    // Shadertoy API search with preview images; double-click loads the shader
    // as a one-node chain (AppData/shadertoy, LoadEffectChainEvent).

    registry.registerPanel(
        PanelDescriptor{
            "shadertoy_browser",  // id
            "Shadertoy Browser",  // title
            260,                  // order
            false,                // defaultVisible (hidden by default)
            "View/Panels"         // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<ShadertoyBrowserPanel>(svc);
        },
        false);

    // =========================================================================
    // CONFIG PANEL (Visualizer Config)
    // =========================================================================
    // Configuration for the currently active visualizer

    registry.registerPanel(
        PanelDescriptor{
            "config",           // id
            "Visualizer Config", // title
            300,                // order
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<ConfigPanel>(svc);
        },
        false);
    
    // =========================================================================
    // MULTI EFFECT CHAIN PANEL (Import Roadmap 5.7b)
    // =========================================================================
    // Tree editor for the Multi Effect host's effect chain

    registry.registerPanel(
        PanelDescriptor{
            "multieffect_chain",      // id
            "Effect Chain",           // title
            320,                      // order
            false,                    // defaultVisible (hidden by default)
            "View/Panels"             // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<MultiEffectPanel>(svc);
        },
        false);

    // =========================================================================
    // COMPOSER PANEL — Composer seam N8 (docs/ui/Composer_Konzept.md §12.2)
    // =========================================================================
    // Visuals over time: transport, timeline, channels and clips

    registry.registerPanel(
        PanelDescriptor{
            "composer",         // id
            "Composer",         // title
            330,                // order (after Effect Chain)
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<lumi::composer::ComposerPanel>(svc);
        },
        false);

    // =========================================================================
    // LOOP PANEL (docs/audio/Loop_Konzept.md) — a loop from a `.lvloop`:
    // load and play; the grid follows
    // =========================================================================

    registry.registerPanel(
        PanelDescriptor{
            "loop",             // id
            "Loop",             // title
            335,                // order (after the Composer)
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<lumi::loop::LoopPanel>(svc);
        },
        false);

    // =========================================================================
    // SETTINGS PANEL
    // =========================================================================
    // Global application settings (Audio, Performance)
    
    registry.registerPanel(
        PanelDescriptor{
            "settings",         // id
            "Settings",         // title
            350,                // order
            false,              // defaultVisible (hidden by default)
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<SettingsPanel>(svc);
        },
        false);
    
    // =========================================================================
    // VISUAL SELECT PANEL (Visualizers)
    // =========================================================================
    // Visualizer selection panel
    
    registry.registerPanel(
        PanelDescriptor{
            "visual_select",    // id
            "Visualizers",      // title
            400,                // order
            true,               // defaultVisible
            "View/Panels"       // menuPath
        },
        [](ServiceContainer& svc) -> std::unique_ptr<QWidget> {
            return std::make_unique<VisualSelectPanel>(svc);
        },
        false);
}
