/**
 ****************************************************************************************
 * @file   DialogAutoReg.cpp
 * @brief  Application-specific dialog registrations for LumiViz
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.0.0
 *
 * @details
 * This file defines the **LumiViz-specific dialogs**.
 * It is called automatically by DialogRegistry::instance() on first access.
 *
 * ## Dialog list
 *
 * | ID | Title | Menu path | Shortcut |
 * |----|-------|-----------|----------|
 * | about | About LumiViz | Help | F1 |
 *
 * ## Separation of framework and app
 *
 * - **DialogRegistry.hpp/cpp** = reusable framework
 * - **DialogAutoReg.cpp** = LumiViz-specific dialogs (this file)
 *
 * ## Linker guarantee
 *
 * DialogRegistry.cpp declares `extern void initDialogDefaults(DialogRegistry&)`.
 * This reference forces the linker to include DialogAutoReg.cpp,
 * even with static libraries.
 *
 * ## Adding new dialogs
 *
 * 1. Create the dialog class (derive from QDialog)
 * 2. Include the header here
 * 3. Add the registration in initDialogDefaults()
 ****************************************************************************************
 */

#include "services/DialogRegistry.hpp"

// Dialog Headers
#include "UI/dialogs/AboutDialog.hpp"

// =============================================================================
// initDialogDefaults - Called by DialogRegistry::instance() on first access
// =============================================================================

/**
 * @brief Register all default dialogs for LumiViz
 * 
 * @param registry Reference to the DialogRegistry singleton
 * 
 * This function is called automatically by DialogRegistry::instance() on first access.
 * It registers all available dialogs.
 */
void initDialogDefaults(DialogRegistry& registry)
{
    // =========================================================================
    // ABOUT DIALOG
    // =========================================================================
    // Application information dialog (Help → About)
    
    registry.registerDialog(
        DialogDescriptor{
            "about",            // id
            "About LumiViz",      // title
            900,                // order (last in Help menu)
            true,               // modal
            "Help",             // menuPath
            "F1"                // shortcut
        },
        [](ServiceContainer& svc, QWidget* parent) -> std::unique_ptr<QDialog> {
            return std::make_unique<AboutDialog>(svc, parent);
        },
        false);
    
    // =========================================================================
    // SETTINGS DIALOG (TODO)
    // =========================================================================
    // Application settings dialog
    // 
    // registry.registerDialog(
    //     DialogDescriptor{
    //         "settings", "Settings", 500, true, "File", "Ctrl+,"
    //     },
    //     [](ServiceContainer& svc, QWidget* parent) {
    //         return std::make_unique<SettingsDialog>(svc, parent);
    //     },
    //     false);
}
