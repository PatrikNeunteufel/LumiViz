/**
 * @file PitchCache.hpp
 * @brief Loop: measure and remember the pitch contour of a file once (docs/audio/Loop_Konzept.md
 *        §4p, WV8 a, stage 15g)
 *
 * pYIN needs the whole file (`measurePitchContour`). Each file is measured once and remembered
 * under the **fingerprint of its content** (SHA-1 of the bytes and the version of the measurement) — in
 * memory and as a small file in the folder `pitch` of the user area, next to `frozen`.
 * A cache, not a work: it can be measured anew at any time and is not in the backup. A
 * renamed file has the same fingerprint, a changed one a new one.
 *
 * The measurement runs at the rate that the caller requests and at which the decoder delivers; the
 * contour states its rate and its step, its times do not depend on the rate.
 * Thread-safe.
 */
#pragma once

#include "loop/PYin.hpp"
#include "loop/ToneJob.hpp"

#include <QByteArray>
#include <QString>

#include <optional>

namespace lumi::loop
{

/// The version of the measurement: if the calculation changes, there is a new one — old files are no longer valid.
/// 2 since PY2 a (S170, valley rule in stage 1 of pYIN).
inline constexpr int kPitchVersion = 2;

/// The folder `pitch` in the user area; empty = none.
[[nodiscard]] QString pitchFolder();
/// For tests only: a throwaway folder instead of the user area; empty = the real one again.
void setPitchFolderForTests(const QString& folder);

/// The fingerprint of a file: SHA-1 over `kPitchVersion` and its content, 40 hex characters.
/// Empty = not readable.
[[nodiscard]] QByteArray pitchFingerprint(const QString& filePath);

/// Get the contour of a file: from memory, from `pitch/<fingerprint>.lvpitch` or measured
/// anew (with `decoder` at `rate`, then remembered). Empty if the file is not readable.
[[nodiscard]] std::optional<PitchContour> pitchContourOf(const QString& filePath, const Decoder& decoder, int rate);

/// Write and read the file of a contour (for tests also separately): header `LVPITCH`, version,
/// rate, step, number of frames, then per frame hz and voicing as float.
bool writePitchContour(const QString& file, const PitchContour& contour);
[[nodiscard]] std::optional<PitchContour> readPitchContour(const QString& file);

/// Clear the memory (tests); the files stay.
void forgetPitchContours();

}  // namespace lumi::loop
