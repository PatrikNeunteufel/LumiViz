/**
 * @file BodyBuildPlan.hpp
 * @brief The file `.lvinstbodyplan`: the build plan of an instrument body as JSON,
 *        and where the bundled ones are (docs/audio/Spielweisen_Konzept.md §4.1;
 *        decisions Patrik S147: BM3 a, BM3-1 a, BM3-2 a, BM5 a; stage 31c-1)
 *
 * What a build plan is, is described in the library `InstrumentBody`
 * (`InstrumentBody/BuildPlan.hpp`, pure C++). Here only the file: reading and
 * writing with Qt JSON, once for both the app and the tool
 * `InstrumentBodyTool`, which compiles this file in directly (BM5 a).
 *
 * Bundled build plans are under `asset/loop/instrument_bodies/` next to the
 * computed body (`.lvinstbody`) and go by the name of the file without its
 * extension (`steinway_d`); an `.lvinst` names the body `lib:steinway_d`.
 * Own bodies will only exist once there is an editor.
 *
 * Every field is always written, even if it is empty (memory "Datei-Felder
 * immer schreiben"). No widget, no Qt application needed.
 */
#pragma once

#include "InstrumentBody/BuildPlan.hpp"

#include <QJsonObject>
#include <QString>

namespace lumi::loop
{

/// The extension of a build plan, with the dot (BM3-2 a).
inline constexpr const char* kBuildPlanExtension = ".lvinstbodyplan";
/// The extension of a computed body, with the dot (BM3-2 a).
inline constexpr const char* kBodyExtension = ".lvinstbody";
/// `format` in the build plan.
inline constexpr const char* kBuildPlanFormat = "lumiviz-instrument-body-plan";

/// The build plan as JSON, all fields.
[[nodiscard]] QJsonObject alsJson(const body::BuildPlan& plan);
/// Reads a build plan. false = not a build plan (wrong `format`) or a
/// version this program does not know — then `tooNew` is set; `plan`
/// stays as it was. Whether the build plan is consistent in itself is told by `body::check`.
bool fromJson(const QJsonObject& root, body::BuildPlan& plan, bool* tooNew = nullptr);
bool saveBuildPlan(const body::BuildPlan& plan, const QString& filePath);
bool loadBuildPlan(const QString& filePath, body::BuildPlan& plan, bool* tooNew = nullptr);

/// The folder of the bundled bodies: `asset/loop/instrument_bodies`.
/// Empty = not found.
[[nodiscard]] QString bundledBodyFolder();

}  // namespace lumi::loop
