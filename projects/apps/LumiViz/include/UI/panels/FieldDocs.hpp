#pragma once

#include <QString>

/**
 * @file FieldDocs.hpp
 * @brief Explanatory text per node field — the tooltip source of the panel.
 *
 * Knoten-Parameter-Konzept §10: every field explains itself on hover.
 * The text is NOT maintained by hand here — it is a Doxygen comment
 * at the field of the `…Params` struct in `EffectChain.hpp` and is thus where
 * whoever changes the code also reads it. `FieldDocs.cpp` is **generated** from it:
 *
 * @code
 * python asset/calibration/fields/harvest_field_docs.py
 * @endcode
 *
 * The watchdog for this is `test_FieldDocs.cpp`: it does not regenerate the table in the
 * test, but checks that every field from `nodepresets::fieldNames()`
 * has an entry — except for a named exception list that may only shrink.
 * A new field without a comment is thus noticed immediately.
 */
namespace lumi::multieffect::fielddocs
{

/**
 * Explanatory text for `<typkey>.<field>`; empty if none is stored.
 *
 * @param typeKey node type as in `effectTypeKey()` (e.g. `"mirror"`).
 * @param field   field name as in `nodeToJson()` (e.g. `"slower"`).
 */
[[nodiscard]] QString tooltip(const QString& typeKey, const QString& field);

/** All stored keys as `<typkey>.<field>` — for the watchdog. */
[[nodiscard]] QStringList documentedKeys();

}  // namespace lumi::multieffect::fielddocs
