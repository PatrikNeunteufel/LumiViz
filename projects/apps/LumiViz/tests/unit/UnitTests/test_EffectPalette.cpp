/**
 ****************************************************************************************
 * @file   test_EffectPalette.cpp
 * @brief  Guard of the palette table (S79): search and filter data complete
 *
 * @author Patrik Neunteufel
 * @date   September 2026
 *
 * @details
 * The palette window searches in name, original name and short description and
 * filters by origin and role. A new entry without a description could be found
 * only by its name; a duplicate name would confuse favorites and
 * "Recently used" (they remember names, not indices).
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/panels/EffectPalette.hpp"

#include <set>
#include <string>

using namespace lumi::ui;

TEST_CASE("EffectPalette: starts with a category header")
{
    const auto& palette = effectPalette();
    REQUIRE_FALSE(palette.empty());
    CHECK(palette.front().isHeader());
    CHECK(paletteCategoryTitle(palette.front()) == QStringLiteral("Structure & Control"));
}

TEST_CASE("EffectPalette: every entry is described and unique")
{
    std::set<std::string> names;
    std::set<std::size_t> variantIndices;
    int entries = 0;
    for (const EffectType& t : effectPalette())
    {
        if (t.isHeader()) continue;
        ++entries;
        INFO(t.name);
        CHECK(names.insert(t.name).second);  // name unique
        CHECK(std::string(t.summary).size() > 10);
        if (t.origin == Origin::Avs) CHECK_FALSE(std::string(t.originalName).empty());
        // type only once — except "from file" entries (S82), which deliberately
        // build a host group and fill it from a preset file
        if (t.make != nullptr && !t.fromFile)
            CHECK(variantIndices.insert(t.make().index()).second);
    }
    CHECK(entries >= 85);
}

TEST_CASE("EffectPalette: Preset as Group / Preset Reference build a host group (S82)")
{
    int fromFile = 0;
    int references = 0;
    for (const EffectType& t : effectPalette())
    {
        if (!t.fromFile) continue;
        ++fromFile;
        INFO(t.name);
        REQUIRE(t.make != nullptr);
        CHECK(std::holds_alternative<lumi::multieffect::HostGroupParams>(t.make()));
        // the origin of a group node stays that of the host group entry
        CHECK(originForParams(t.make()) == Origin::Native);
        if (t.asReference) ++references;
    }
    CHECK(fromFile == 2);  // copy + link
    CHECK(references == 1);
    // asReference only together with fromFile
    for (const EffectType& t : effectPalette())
        if (t.asReference) CHECK(t.fromFile);
}
