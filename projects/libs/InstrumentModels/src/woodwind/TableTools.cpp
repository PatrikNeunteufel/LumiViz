/**
 * @file TableTools.cpp
 * @brief The lists of a bore and its fingerings in the table of a core (see the header)
 */
#include "TableTools.hpp"

#include <algorithm>

namespace lumi::core_models::woodwind::table
{

const std::vector<Field<Section>>& sectionFields()
{
    static const std::vector<Field<Section>> f = {
        number<Section>("length", "Length", "", "m", 0.0, 20.0, &Section::lengthM),
        number<Section>("radiusIn", "Radius at the start", "", "m", 1e-5, 1.0, &Section::radiusInM),
        number<Section>("radiusOut", "Radius at the end", "", "m", 1e-5, 1.0, &Section::radiusOutM),
    };
    return f;
}

const std::vector<Field<ToneHole>>& holeFields()
{
    static const std::vector<Field<ToneHole>> f = {
        number<ToneHole>("position", "Distance from the input", "", "m", 0.0, 20.0, &ToneHole::positionM),
        number<ToneHole>("radius", "Radius", "", "m", 1e-5, 0.1, &ToneHole::radiusM),
        number<ToneHole>("chimney", "Chimney height", "", "m", 0.0, 0.2, &ToneHole::chimneyM),
        number<ToneHole>("outerRadius", "Radius of the body (0 = flat)", "", "m", 0.0, 1.0, &ToneHole::outerRadiusM),
        number<ToneHole>("mouthExtra", "Extra length under the open pad", "", "m", 0.0, 0.1, &ToneHole::mouthExtraM),
        number<ToneHole>("padAbsorption", "Absorption of the closed pad", "", "", 0.0, 1.0, &ToneHole::padAbsorption),
        number<ToneHole>("place", "Place along the body (-1 = distance)", "", "m", -1.0, 20.0, &ToneHole::placeM),
    };
    return f;
}

std::vector<FingeringRow> rowsOf(const std::vector<Fingering>& fingerings)
{
    std::vector<FingeringRow> rows;
    for (const Fingering& f : fingerings)
    {
        FingeringRow r{f.key, f.resonance, 0, f.half, f.halfRadiusM};
        for (const int hole : f.open) r.open |= 1 << hole;
        rows.push_back(r);
    }
    return rows;
}

std::vector<Fingering> fingeringsOf(const std::vector<FingeringRow>& rows, int holes)
{
    std::vector<Fingering> all;
    for (const FingeringRow& r : rows)
    {
        if (std::any_of(all.begin(), all.end(), [&](const Fingering& f) { return f.key == r.key; })) continue;
        Fingering f{r.key, r.resonance, {}, -1, r.halfRadiusM};
        for (int k = 0; k < std::min(holes, 31); ++k)
            if ((r.open >> k & 1) != 0) f.open.push_back(k);
        if (std::find(f.open.begin(), f.open.end(), r.half) != f.open.end()) f.half = r.half;
        all.push_back(std::move(f));
    }
    std::sort(all.begin(), all.end(), [](const Fingering& a, const Fingering& b) { return a.key < b.key; });
    return all;
}

}  // namespace lumi::core_models::woodwind::table
