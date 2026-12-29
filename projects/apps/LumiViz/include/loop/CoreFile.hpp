/**
 * @file CoreFile.hpp
 * @brief Loop: the values of a core in the file — `coreParams` of a layer, generic according to the parameter table
 *        (Instrumente_IC_Konzept.md IK2-4 a, IK2-11 a; stage 34d)
 *
 * No code per core: what a parameter table names is written and read like this —
 * - number → number, integer → whole number, switch → `true`/`false`, choice → text;
 * - curve → `{"points": [[note, value], …], "overrides": [[note, value], …], "evidence": "measured" | "source" |
 *   "computed" | "open", "source": "<origin>"}` (up to version 20 without `evidence` and `source` in the block
 *   `hammerString`);
 * - list → `[{…}, …]` per entry with the fields of its spec.
 * All values are always written, in the order of the parameter table. The fingerprints of tuned values are next to them
 * under `tuned` (`{"<name>": "<sha256>"}`), only if there are any.
 *
 * Since version 23 (QM1 a, S180) the block `coreSources` is next to `coreParams`: per value without a curve the keys
 * of its sources in the register (`{"<name>": ["<key>", …]}`), always written, in the order of the parameter
 * table, even if empty; a curve carries its own in `sources`.
 *
 * Reading does not sanitize: whatever the file does not carry as the kind in the parameter table is missing afterwards —
 * `sanitizeValues` reports it. A name the parameter table does not know is read as well and reported by `sanitizeValues`.
 * If `coreSources` is missing (up to version 22) or a name in it, `sanitizeValues` sets the sources of the spec.
 *
 * No Qt widget, no audio engine.
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneCore.hpp"

#include <QJsonObject>
#include <QJsonValue>

namespace lumi::loop
{

/// A curve as JSON (with evidence level and origin) and back (not sanitized; if `evidence` is missing, *Open* applies).
[[nodiscard]] QJsonObject curveToJson(const core_models::Curve& curve);
[[nodiscard]] core_models::Curve curveFromJson(const QJsonValue& value);

/// Since 36-9d: the table with only the values an instrument has once per body (`core::CoreType::perBody`).
[[nodiscard]] core_models::ParameterTable perBodyTable(const core_models::CoreType& type);

/// The values according to the parameter table as `coreParams`; plus `tuned` if a tuned value has a fingerprint.
[[nodiscard]] QJsonObject valuesToJson(const core_models::ParameterTable& table, const core_models::Values& values);
/// Read `coreParams` according to the parameter table (not sanitized, `core::sanitizeValues` afterwards).
[[nodiscard]] core_models::Values valuesFromJson(const core_models::ParameterTable& table, const QJsonObject& o);

/// QM1 a: the sources of the values without a curve as `coreSources` (every value of the parameter table, also without
/// sources: `[]`).
[[nodiscard]] QJsonObject sourcesToJson(const core_models::ParameterTable& table, const core_models::Values& values);
/// Read `coreSources` into the values (per name of the parameter table without a curve that is in `o`; not sanitized).
void sourcesFromJson(const core_models::ParameterTable& table, const QJsonObject& o, core_models::Values& values);

}  // namespace lumi::loop
