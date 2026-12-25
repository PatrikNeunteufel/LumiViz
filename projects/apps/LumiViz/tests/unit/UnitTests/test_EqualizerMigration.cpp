/**
 ****************************************************************************************
 * @file   test_EqualizerMigration.cpp
 * @brief  Unit tests for the equalizer key migration (phase 4 step 5.1):
 *         alias map old->new, formatVersion gate, round trip old preset ->
 *         target keys -> save/load in the new schema (Parameter_Key_Migration.md §6/§9)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/EqualizerVisualizer.hpp"
#include "visualizers/VisualizerPresetManager.hpp"
#include "visualizers/modules/IModule.hpp"

#include <QTemporaryDir>

#include <string>

using lumi::VisualizerPreset;
using lumi::VisualizerPresetManager;
using lumi::modules::Color4f;
using lumi::modules::ParamValue;
using lumi::modules::PipelineStage;

namespace
{

/// Old-schema preset (formatVersion 1) with representatives of all key families from §6
VisualizerPreset makeLegacyPreset()
{
    VisualizerPreset p;
    p.name = "LegacyEq";
    p.visualizerId = "equalizer";
    p.formatVersion = 1;
    p.parameters["audio.gain"] = 1.5f;              // stage 1, unchanged (E1!)
    p.parameters["eq.bands"] = 32;                  // -> map.bands (E2)
    p.parameters["eq.orientation"] = 1;             // -> map.orientation
    p.parameters["eq.barGap"] = 5.0f;               // -> render.barGap
    p.parameters["color.domain"] = 1;               // -> color.main.domain
    p.parameters["color.angle"] = 45.0f;            // -> color.main.angle
    p.parameters["thickness.base"] = 7.0f;          // -> peak.thickness.base
    p.parameters["spring.enabled"] = true;          // -> peak.spring.enabled
    p.parameters["spring.k"] = 80.0f;               // -> peak.spring.k
    p.parameters["peak.holdDelay"] = 300.0f;        // unchanged (identity)
    p.parameters["particle.maxPerBand"] = 16;       // unchanged (identity)
    p.parameters["peakColor.auto"] = false;         // -> peak.color.auto
    p.parameters["peakColor.fixed"] =
        lumi::modules::makeColorValue(Color4f{0.1f, 0.2f, 0.3f, 0.4f});
    return p;
}

} // namespace

TEST_CASE("Equalizer 5.1: alias map is registered on instantiation")
{
    EqualizerVisualizer viz;  // the constructor registers the alias map (once)

    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "eq.bands")
          == "map.bands");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "audio.bands")
          == "map.bands");  // E2: both old keys -> map.bands
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "eq.barGap")
          == "render.barGap");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "color.domain")
          == "color.main.domain");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "color.gradientData")
          == "color.main.gradientData");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "thickness.mode")
          == "peak.thickness.mode");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "spring.useDelay")
          == "peak.spring.useDelay");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "peakColor.fixed")
          == "peak.color.fixed");
    // Identity entries: unchanged keys stay
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "audio.gain")
          == "audio.gain");
    CHECK(VisualizerPresetManager::translateLegacyKey("equalizer", "peak.enabled")
          == "peak.enabled");
}

TEST_CASE("Equalizer 5.1: paramDescs only target keys and every stage set")
{
    EqualizerVisualizer viz;

    bool sawMapBands = false;
    bool sawHeightScale = false;
    for (const auto& desc : viz.paramDescs())
    {
        CAPTURE(desc.id);
        // No parameter left in the old schema
        CHECK(desc.id.rfind("eq.", 0) != 0);
        CHECK(desc.id.rfind("thickness.", 0) != 0);
        CHECK(desc.id.rfind("spring.", 0) != 0);
        CHECK(desc.id.rfind("peakColor.", 0) != 0);
        CHECK(desc.id != "color.domain");
        CHECK(desc.id != "audio.bands");
        // Migrated = every stage explicit (ConfigPanel sorts by stage)
        CHECK(desc.stage != PipelineStage::None);

        sawMapBands |= (desc.id == "map.bands");
        sawHeightScale |= (desc.id == "render.heightScale");
    }
    CHECK(sawMapBands);
    CHECK(sawHeightScale);  // E1: new parameter without an old key
}

TEST_CASE("Equalizer 5.1: old preset (formatVersion 1) lands on target keys")
{
    EqualizerVisualizer viz;
    VisualizerPresetManager mgr;

    REQUIRE(mgr.applyPreset(&viz, makeLegacyPreset()));

    ParamValue v;
    REQUIRE(viz.getParam("audio.gain", v));
    CHECK(std::get<float>(v) == doctest::Approx(1.5f));
    REQUIRE(viz.getParam("map.bands", v));
    CHECK(std::get<int>(v) == 32);
    REQUIRE(viz.getParam("map.orientation", v));
    CHECK(std::get<int>(v) == 1);
    REQUIRE(viz.getParam("render.barGap", v));
    CHECK(std::get<float>(v) == doctest::Approx(5.0f));
    REQUIRE(viz.getParam("color.main.domain", v));
    CHECK(std::get<int>(v) == 1);
    REQUIRE(viz.getParam("color.main.angle", v));
    CHECK(std::get<float>(v) == doctest::Approx(45.0f));
    REQUIRE(viz.getParam("peak.thickness.base", v));
    CHECK(std::get<float>(v) == doctest::Approx(7.0f));
    REQUIRE(viz.getParam("peak.spring.enabled", v));
    CHECK(std::get<bool>(v) == true);
    REQUIRE(viz.getParam("peak.spring.k", v));
    CHECK(std::get<float>(v) == doctest::Approx(80.0f));
    REQUIRE(viz.getParam("peak.holdDelay", v));
    CHECK(std::get<float>(v) == doctest::Approx(300.0f));
    REQUIRE(viz.getParam("particle.maxPerBand", v));
    CHECK(std::get<int>(v) == 16);
    REQUIRE(viz.getParam("peak.color.auto", v));
    CHECK(std::get<bool>(v) == false);
    REQUIRE(viz.getParam("peak.color.fixed", v));
    REQUIRE(lumi::modules::holdsColor(v));
    CHECK(lumi::modules::getColor(v)[2] == doctest::Approx(0.3f));

    // map.bands drives BOTH modules (buffer resize coupling §7.2)
    CHECK(viz.audioSource()->bandCount() == 32);
    CHECK(viz.equalizerModule().bandCount() == 32);
}

TEST_CASE("Equalizer 5.1: eq.bands wins against contradicting audio.bands (§7.1)")
{
    EqualizerVisualizer viz;
    VisualizerPresetManager mgr;

    VisualizerPreset preset;
    preset.name = "Konflikt";
    preset.visualizerId = "equalizer";
    preset.formatVersion = 1;
    preset.parameters["audio.bands"] = 16;
    preset.parameters["eq.bands"] = 48;  // effective UI key -> wins

    REQUIRE(mgr.applyPreset(&viz, preset));
    CHECK(viz.equalizerModule().bandCount() == 48);
}

TEST_CASE("Equalizer 5.1: render.heightScale takes effect and can be persisted (E1)")
{
    EqualizerVisualizer viz;

    ParamValue v;
    REQUIRE(viz.getParam("render.heightScale", v));
    CHECK(std::get<float>(v) == doctest::Approx(1.0f));  // Default: neutral

    REQUIRE(viz.setParam("render.heightScale", 2.5f));
    CHECK(viz.equalizerModule().heightScale() == doctest::Approx(2.5f));
}

TEST_CASE("Equalizer 5.1: capture/save/load round trip only in the new schema")
{
    QTemporaryDir tmp;
    REQUIRE(tmp.isValid());

    EqualizerVisualizer viz;
    VisualizerPresetManager mgr;
    mgr.setPresetsDirectory(tmp.path());

    // Apply the old preset, then capture the state
    REQUIRE(mgr.applyPreset(&viz, makeLegacyPreset()));
    VisualizerPreset captured = mgr.capturePreset(&viz, "Migriert");

    // Saving happens exclusively in the new schema (no dual write, §9)
    for (const auto& [key, value] : captured.parameters)
    {
        CAPTURE(key);
        CHECK(key.rfind("eq.", 0) != 0);
        CHECK(key.rfind("thickness.", 0) != 0);
        CHECK(key.rfind("spring.", 0) != 0);
        CHECK(key.rfind("peakColor.", 0) != 0);
        CHECK(key != "color.domain");
    }

    REQUIRE(mgr.savePreset(captured));
    auto loaded = mgr.loadPreset("equalizer", "Migriert");
    REQUIRE(loaded.has_value());

    // Freshly loaded: current format -> no translation needed any more
    CHECK(loaded->formatVersion == VisualizerPresetManager::CURRENT_FORMAT_VERSION);
    REQUIRE(mgr.applyPreset(&viz, *loaded));

    ParamValue v;
    REQUIRE(viz.getParam("map.bands", v));
    CHECK(std::get<int>(v) == 32);
    REQUIRE(viz.getParam("render.barGap", v));
    CHECK(std::get<float>(v) == doctest::Approx(5.0f));
    REQUIRE(viz.getParam("peak.spring.k", v));
    CHECK(std::get<float>(v) == doctest::Approx(80.0f));
}
