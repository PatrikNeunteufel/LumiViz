/**
 ****************************************************************************************
 * @file   VisualizerAutoReg.cpp
 * @brief  Application-specific visualizer registrations for LumiViz
 *
 * @author Patrik Neunteufel
 * @date   December 2025
 * @version 2.0.0
 *
 * @details
 * This file defines the **LumiViz-specific visualizers**.
 * It is called automatically by VisualizerRegistry::instance() on first access.
 *
 * ## Visualizer list
 *
 * | ID | Name | Category |
 * |----|------|-----------|
 * | pulsing | Pulsing | Basic |
 * | waveform | Waveform | Waveform |
 * | oscilloscope | Oscilloscope | Waveform |
 * | superscope | Superscope | Waveform |
 *
 * ## Separation framework vs. app
 *
 * - **VisualizerRegistry.hpp/cpp** = reusable framework
 * - **VisualizerAutoReg.cpp** = LumiViz-specific visualizers (this file)
 *
 * ## Linker guarantee
 *
 * VisualizerRegistry.cpp declares `extern void initVisualizerDefaults(VisualizerRegistry&)`.
 * This reference forces the linker to include VisualizerAutoReg.cpp,
 * even with static libraries.
 *
 * ## Adding new visualizers
 *
 * 1. Create a visualizer class (e.g. SpectrumVisualizer)
 * 2. Include the header here
 * 3. Add the registration in initVisualizerDefaults()
 ****************************************************************************************
 */

#include "services/VisualizerRegistry.hpp"
#include "visualizers/EqualizerVisualizer.hpp"
#include "visualizers/MultiEffectVisualizer.hpp"
#include "visualizers/OscilloscopeVisualizer.hpp"
#include "visualizers/PulsingVisualizer.hpp"
#include "visualizers/SuperscopeVisualizer.hpp"
#include "visualizers/WaveformVisualizer.hpp"
// TODO: include future visualizers here:
// #include "visualizers/ParticleVisualizer.hpp"

// =============================================================================
// initVisualizerDefaults - Called by VisualizerRegistry::instance() on first access
// =============================================================================

/**
 * @brief Register all default visualizers for LumiViz
 * 
 * @param registry Reference to the VisualizerRegistry singleton
 * 
 * This function is called automatically by VisualizerRegistry::instance() on first access.
 * It registers all available visualizers.
 */
void initVisualizerDefaults(VisualizerRegistry& registry)
{
    // =========================================================================
    // BASIC CATEGORY
    // =========================================================================
    
    // Pulsing Visualizer - Audio-reactive pulsing shape
    registry.registerVisualizer(
        VisualizerDescriptor{
            "pulsing",                                           // id
            "Pulsing",                                           // name
            "Audio-reactive pulsing shape with beat detection",  // description
            "shape",                                             // category
            100                                                  // order
        },
        []() -> std::unique_ptr<IVisualizer> {
            return std::make_unique<PulsingVisualizer>();
        },
        false);
    
    // =========================================================================
    // SPECTRUM CATEGORY
    // =========================================================================
    
    // Equalizer Visualizer - FFT-based spectrum bars with peak markers
    registry.registerVisualizer(
        VisualizerDescriptor{
            "equalizer",                                           // id
            "Equalizer",                                           // name
            "Spectrum analyzer with bars and peak markers",        // description
            "spectrum",                                            // category
            100                                                    // order
        },
        []() -> std::unique_ptr<IVisualizer> {
            return std::make_unique<EqualizerVisualizer>();
        },
        false);
    
    // =========================================================================
    // WAVEFORM CATEGORY
    // =========================================================================
    
    // Waveform Visualizer - Audio waveform display
    registry.registerVisualizer(
        VisualizerDescriptor{
            "waveform",                                          // id
            "Waveform",                                          // name
            "Real-time audio waveform oscilloscope display",     // description
            "waveform",                                          // category
            100                                                  // order
        },
        []() -> std::unique_ptr<IVisualizer> {
            return std::make_unique<WaveformVisualizer>();
        },
        false);
    
    // Oscilloscope Visualizer - Classic oscilloscope with trigger
    registry.registerVisualizer(
        VisualizerDescriptor{
            "oscilloscope",                                      // id
            "Oscilloscope",                                      // name
            "Classic oscilloscope with trigger synchronization", // description
            "waveform",                                          // category
            200                                                  // order
        },
        []() -> std::unique_ptr<IVisualizer> {
            return std::make_unique<OscilloscopeVisualizer>();
        },
        false);
    
    // Superscope Visualizer - Programmable point/line visualizer
    registry.registerVisualizer(
        VisualizerDescriptor{
            "superscope",                                        // id
            "Superscope",                                        // name
            "Programmable point/line visualizer with presets",   // description
            "waveform",                                          // category
            300                                                  // order
        },
        []() -> std::unique_ptr<IVisualizer> {
            return std::make_unique<SuperscopeVisualizer>();
        },
        false);
    
    // =========================================================================
    // EFFECTS CATEGORY
    // =========================================================================

    // Multi Effect Host - AVS-style effect chain (import target, Roadmap 5)
    registry.registerVisualizer(
        VisualizerDescriptor{
            "multieffect",                                       // id
            "Multi Effect",                                      // name
            "AVS-style effect chain host (import target)",       // description
            "effects",                                           // category
            100                                                  // order
        },
        []() -> std::unique_ptr<IVisualizer> {
            return std::make_unique<MultiEffectVisualizer>();
        },
        false);

    // Milkdrop: NO registry entry of its own any more (N2, decision E2) — the
    // class lives on as a chain node engine in the MultiEffect host
    // (runMilkdropNode) and in the standalone test program MilkdropStandalone.

    // =========================================================================
    // PARTICLE CATEGORY (TODO)
    // =========================================================================
    
    // TODO: Particle Visualizer - Audio-reactive particles
    // registry.registerVisualizer(
    //     VisualizerDescriptor{
    //         "particles", "Particle Storm",
    //         "Audio-reactive particle system", "Effects", 100
    //     },
    //     []() { return std::make_unique<ParticleVisualizer>(); },
    //     false);
}
