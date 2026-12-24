/**
 ****************************************************************************************
 * @file   WidgetAutoReg.cpp
 * @brief  Application-specific widget registrations for LumiViz
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.0.0
 *
 * @details
 * This file defines the **LumiViz-specific widgets**.
 * It is called automatically by WidgetRegistry::instance() on first access.
 *
 * ## Widget list
 *
 * | ID | Name | Category | Multiple | Description |
 * |----|------|-----------|----------|--------------|
 * | visualizer | Visualizer | Visualizers | true | OpenGL visualization widget |
 *
 * ## allowMultiple flag
 *
 * Widgets with `allowMultiple = true` can be instantiated several times,
 * similar to documents in Word. Widgets with `allowMultiple = false` are
 * singletons (e.g. Volume Control, Settings Panel).
 *
 * ## Separation of framework and app
 *
 * - **WidgetRegistry.hpp/cpp** = reusable framework
 * - **WidgetAutoReg.cpp** = LumiViz-specific widgets (this file)
 *
 * ## Linker guarantee
 *
 * WidgetRegistry.cpp declares `extern void initWidgetDefaults(WidgetRegistry&)`.
 * This reference forces the linker to include WidgetAutoReg.cpp,
 * even with static libraries.
 *
 * ## Adding new widgets
 *
 * 1. Create the widget class (derive from WidgetBase or QWidget)
 * 2. Include the header here
 * 3. Add the registration in initWidgetDefaults()
 ****************************************************************************************
 */

#include "services/WidgetRegistry.hpp"

// Widget Headers
#include "UI/widgets/VisualizerWidget.hpp"
// TODO: include future widgets here:
// #include "UI/widgets/VolumeWidget.hpp"
// #include "UI/widgets/WaveformWidget.hpp"
// #include "UI/widgets/SpectrumWidget.hpp"

// =============================================================================
// initWidgetDefaults - Called by WidgetRegistry::instance() on first access
// =============================================================================

/**
 * @brief Register all default widgets for LumiViz
 * 
 * @param registry Reference to the WidgetRegistry singleton
 * 
 * This function is called automatically by WidgetRegistry::instance() on first access.
 * It registers all available widgets.
 */
void initWidgetDefaults(WidgetRegistry& registry)
{
    // =========================================================================
    // VISUALIZERS CATEGORY
    // =========================================================================
    
    // VisualizerWidget - OpenGL canvas for audio visualization
    // allowMultiple = true: Users can open multiple visualizer windows
    registry.registerWidget(
        WidgetDescriptor{
            "visualizer",                                       // id
            "Visualizer",                                       // name
            "Visualizers",                                      // category
            "OpenGL visualization widget for audio effects",    // description
            100,                                                // order
            false                                                // allowMultiple
        },
        [](ServiceContainer& svc, QWidget* parent) -> std::unique_ptr<QWidget> {
            return std::make_unique<VisualizerWidget>(svc, parent);
        },
        false);
    
    // =========================================================================
    // CONTROLS CATEGORY (TODO)
    // =========================================================================
    
    // TODO: Volume Widget - Audio volume control
    // allowMultiple = false: Only one volume control needed
    // registry.registerWidget(
    //     WidgetDescriptor{
    //         "volume", "Volume Control", "Controls",
    //         "Audio volume slider with mute button", 100, false
    //     },
    //     [](ServiceContainer& svc, QWidget* parent) {
    //         return std::make_unique<VolumeWidget>(svc, parent);
    //     },
    //     false);
    
    // =========================================================================
    // DISPLAY CATEGORY (TODO)
    // =========================================================================
    
    // TODO: Waveform Widget - Audio waveform display
    // allowMultiple = true: Can display different audio sources
    // registry.registerWidget(
    //     WidgetDescriptor{
    //         "waveform", "Waveform Display", "Display",
    //         "Real-time audio waveform visualization", 100, true
    //     },
    //     [](ServiceContainer& svc, QWidget* parent) {
    //         return std::make_unique<WaveformWidget>(svc, parent);
    //     },
    //     false);
    
    // TODO: Spectrum Widget - Frequency spectrum bars
    // allowMultiple = true: Can show different frequency ranges
    // registry.registerWidget(
    //     WidgetDescriptor{
    //         "spectrum", "Spectrum Analyzer", "Display",
    //         "FFT-based frequency spectrum display", 200, true
    //     },
    //     [](ServiceContainer& svc, QWidget* parent) {
    //         return std::make_unique<SpectrumWidget>(svc, parent);
    //     },
    //     false);
}
