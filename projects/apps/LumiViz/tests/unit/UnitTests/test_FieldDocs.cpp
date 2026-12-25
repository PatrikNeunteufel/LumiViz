/**
 ****************************************************************************************
 * @file   test_FieldDocs.cpp
 * @brief  Guard: no node field without an explanation (node parameter concept §10)
 *
 * @author Patrik Neunteufel
 * @date   July 2026
 *
 * @details
 * The tooltip text of a field stands as a Doxygen comment at the field of the
 * `…Params` struct in `EffectChain.hpp`; `harvest_field_docs.py` harvests it into
 * the generated table `FieldDocs.cpp`, and the panel reads it there. This way
 * a text cannot be maintained twice — but it can be MISSING, and without a guard
 * nobody notices exactly that: the panel then simply shows no
 * hint, and the node looks like any other.
 *
 * The guard is HARD: **all 717 fields** have a text (S56). There is
 * no list of exceptions — a new field without a Doxygen comment fails
 * immediately, and that is the whole purpose.
 *
 * On the day of introduction 178 texts were missing. 163 of them were real gaps and
 * were written; **15 were not** — the harvester just could not
 * read them. Until then it saw only `///` lines at SINGLE-LINE
 * declarations. It missed: Doxygen block comments, multi-line
 * declarations (`std::array<int, 49> kernel = {…}` spans four lines),
 * field lengths (`uint32_t colors[5]`), brace initializers
 * (`colors{0xFFFFFF}`) and strings containing a `;`.
 *
 * Whoever adds a field: Doxygen at the field in `EffectChain.hpp`, then
 * `python asset/calibration/fields/harvest_field_docs.py` (rewrites
 * `FieldDocs.cpp`) — otherwise this test turns red.
 ****************************************************************************************
 */

#include <doctest.h>

#include "UI/panels/FieldDocs.hpp"
#include "visualizers/multieffect/ChainSerializer.hpp"
#include "visualizers/multieffect/EffectChain.hpp"
#include "visualizers/multieffect/NodePresetStore.hpp"

#include <QString>
#include <QStringList>

#include <set>
#include <string>
#include <utility>
#include <variant>

using namespace lumi::multieffect;
namespace np = lumi::multieffect::nodepresets;
namespace fd = lumi::multieffect::fielddocs;

namespace
{

/// `<typkey>.<field>` for every field of every node type — without an enumeration by hand.
template <std::size_t... I>
std::set<QString> allFieldsImpl(std::index_sequence<I...>)
{
    std::set<QString> out;
    const auto collect = [&out](const EffectParams& params) {
        const QString key = effectTypeKey(params);
        for (const QString& f : np::fieldNames(params)) out.insert(key + QLatin1Char('.') + f);
    };
    (collect(EffectParams(std::in_place_index<I>)), ...);
    return out;
}

std::set<QString> allFields()
{
    return allFieldsImpl(std::make_index_sequence<std::variant_size_v<EffectParams>>{});
}

} // namespace

TEST_CASE("Field tooltips: every field has a text")
{
    for (const QString& key : allFields())
    {
        const int point = key.indexOf(QLatin1Char('.'));
        const QString text = fd::tooltip(key.left(point), key.mid(point + 1));
        CHECK_MESSAGE(!text.isEmpty(),
                      "field without an explanation: " << key.toStdString()
                      << " — write Doxygen at the field in EffectChain.hpp and "
                         "run harvest_field_docs.py");
    }
}

TEST_CASE("Field tooltips: the table names no field that does not exist")
{
    const std::set<QString> fields = allFields();
    for (const QString& key : fd::documentedKeys())
        CHECK_MESSAGE(fields.count(key) == 1,
                      "FieldDocs.cpp knows an unknown field: " << key.toStdString()
                      << " — run harvest_field_docs.py again");
}
