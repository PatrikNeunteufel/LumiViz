/**
 * @file Body.hpp
 * @brief The file `.lvinstbody`: a computed instrument body as JSON
 *        (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik S147/S148: BM3 a, BM5 a,
 *        PL31c-5 a; stage 31c-5d)
 *
 * What a body is, is described in the library `InstrumentBody` (`InstrumentBody/Body.hpp`).
 * Here only the file: reading and writing with Qt JSON, once for both the app and the tool
 * `InstrumentBodyTool`, which compiles this file in directly (BM5 a), plus the fingerprint of a
 * build plan — the guard compares it with the one the body carries.
 *
 * Every field is always written. Qt writes numbers as short as possible while they still come back
 * exactly: there and back gives the same body. The seed of the statistical part
 * is stored as text (64 bits do not fit into a JSON number). No widget, no Qt application needed.
 */
#pragma once

#include "InstrumentBody/BuildPlan.hpp"
#include "InstrumentBody/Body.hpp"

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace lumi::loop
{

/// `format` in the body.
inline constexpr const char* kBodyFormat = "lumiviz-instrument-body";

/// The body as JSON, all fields.
[[nodiscard]] QJsonObject asJson(const body::Body& body);
/// Reads a body. false = not a body (wrong `format`, broken fields) or a version
/// this program does not know — then `tooNew` is set; `body` stays as it was.
bool fromJson(const QJsonObject& root, body::Body& body, bool* tooNew = nullptr);
bool saveBody(const body::Body& body, const QString& filePath);
bool loadBody(const QString& filePath, body::Body& body, bool* tooNew = nullptr);

/// The fingerprint of a build plan: SHA-256 (hex) over its JSON in compact form — the same as long
/// as nothing in the build plan changes that is in the file.
[[nodiscard]] QString buildPlanFingerprint(const body::BuildPlan& plan);

/// `format` in the description of a modal fit `.lvinstbodyfit` (KQ25 a): where a measured body comes from
/// (data set, channels, placement of strike and sensors, settings of the fit, bridge points, listening points,
/// assumptions). Written by the scripts `make_guitar.py`, `make_violin.py`, `make_cello.py` and `make_viola.py` in
/// `asset/loop/instrument_bodies/`; the program does not read it, only the guard does.
inline constexpr const char* kFitFormat = "lumiviz-instrument-body-fit";
inline constexpr const char* kFitExtension = ".lvinstbodyfit";

/// The fingerprint of a description `.lvinstbodyfit`: SHA-256 (hex) over the bytes of the file without carriage returns —
/// that way it does not depend on the line endings Git checks the file out with.
[[nodiscard]] QString measurementFingerprint(const QByteArray& content);

}  // namespace lumi::loop
