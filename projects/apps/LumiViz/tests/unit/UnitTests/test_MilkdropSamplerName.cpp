/**
 ****************************************************************************************
 * @file   test_MilkdropSamplerName.cpp
 * @brief  Gates for the sampler naming rule (S52), pinned to the source text of the
 *         reference: ref/winamp_orig/…/vis_milk2/plugin.cpp:2955
 *
 * Three findings from the error log of a browsing run:
 *  - `sampler MilkDrop3_001` (without prefix) became `3_001` — file not found
 *  - `sampler tex` (3 characters) threw `std::out_of_range`
 *  - Filter prefixes were detected only in lower case and only in one order
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 ****************************************************************************************
 */

#include <doctest.h>

#include "visualizers/milkdrop/MilkdropSamplerName.hpp"

using lumi::milkdrop::parseSamplerName;

TEST_SUITE("MilkdropSamplerName")
{
    TEST_CASE("sampler_ is only cut off if it is there")
    {
        // plugin.cpp:2955 — if (!strncmp(cd.Name,"sampler_",8)) … else Name pur
        CHECK(parseSamplerName("sampler_billy").root == "billy");

        // The finding: without a prefix is valid, the name stays complete.
        // Before, substr(8) returned "3_001" here and the texture was missing.
        CHECK(parseSamplerName("MilkDrop3_001").root == "MilkDrop3_001");
    }

    TEST_CASE("Short names are no crash")
    {
        // `sampler tex` is in 25 presets of the pack; substr(8) on three
        // characters is std::out_of_range, not merely a wrong name.
        CHECK(parseSamplerName("tex").root == "tex");
        CHECK(parseSamplerName("").root.empty());
        CHECK(parseSamplerName("a").root == "a");
        CHECK(parseSamplerName("sampler_").root.empty());
    }

    TEST_CASE("Filter/wrap prefix: both notations and both orders")
    {
        struct Case
        {
            const char* name;
            bool bilinear;
            bool wrap;
        };
        // FW = bilinear+wrap, FC = bilinear+clamp, PW = point+wrap, PC = point+clamp
        const Case cases[] = {
            {"sampler_fw_bild", true, true},   {"sampler_FW_bild", true, true},
            {"sampler_fc_bild", true, false},  {"sampler_FC_bild", true, false},
            {"sampler_pw_bild", false, true},  {"sampler_PW_bild", false, true},
            {"sampler_pc_bild", false, false}, {"sampler_PC_bild", false, false},
            // Reversed forms — the reference explicitly allows them
            {"sampler_wf_bild", true, true},   {"sampler_cf_bild", true, false},
            {"sampler_wp_bild", false, true},  {"sampler_cp_bild", false, false},
            // Also without the sampler_ prefix
            {"PC_bild", false, false},
        };
        for (const Case& f : cases)
        {
            CAPTURE(f.name);
            const auto parsed = parseSamplerName(f.name);
            CHECK(parsed.root == "bild");
            CHECK(parsed.bilinear == f.bilinear);
            CHECK(parsed.wrap == f.wrap);
        }
    }

    TEST_CASE("A foreign pair of two letters stays part of the name")
    {
        // Only FW/FC/PW/PC (+ reversals) are prefixes — everything else belongs
        // to the file name, otherwise `sampler_ab_bild` would look for the file `image`.
        const auto parsed = parseSamplerName("sampler_ab_bild");
        CHECK(parsed.root == "ab_bild");
        CHECK(parsed.bilinear);  // Preset values: bilinear + wrap
        CHECK(parsed.wrap);

        // Exactly three characters after the prefix test: "fw_" alone is too short
        // (the condition is size() > 3), so it stays unchanged.
        CHECK(parseSamplerName("fw_").root == "fw_");
        // The underscore must be at position 2.
        CHECK(parseSamplerName("f_wbild").root == "f_wbild");
    }
}
