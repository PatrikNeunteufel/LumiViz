/**
 * @file Samples.hpp
 * @note Taken over from IC `rechnung/messung/Samples.hpp` (bb7e6d6, IC session 5; Instrumente_IC_Konzept.md 34e-3,
 *       journal J22): the general part. Changed: the name of the environment variable comes from the caller (IC
 *       `IC_SAMPLES`, LumiViz e.g. `LUMIVIZ_SALAMANDER`), SHA-256 from `InstrumentCore/Pruefsumme`.
 * @brief Measurement chain: access to recordings that exist **only locally** — the root from an environment variable, the
 *        checksums of a data set (`SHA256SUMS`)
 *
 * Tools that measure or fit on recordings get the root through `samplesRoot` and abort with the message
 * if it is missing or the folder is not there (the place may be on an external drive — never
 * hard-coded). Which files belong to a data set is stated in its `SHA256SUMS` (format of `sha256sum`); the check
 * is done by `checkFile`.
 */
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace lumi::measure
{

/// The root from the value `value` of the environment variable `variable` (`value` = nullptr: not set). Without a value or
/// without the folder: empty, and `message` says what is missing.
[[nodiscard]] std::optional<std::filesystem::path> samplesRootFrom(const char* variable, const char* value, std::string& message);
/// The same from the environment.
[[nodiscard]] std::optional<std::filesystem::path> samplesRoot(const char* variable, std::string& message);

struct ChecksumEntry
{
    std::string sha256;
    std::string filePath;  ///< relative to the data set, with "/"
};

/// The lines of a `SHA256SUMS` (format of `sha256sum`: sum, two spaces or a space and `*`, path).
[[nodiscard]] std::vector<ChecksumEntry> readChecksums(const std::filesystem::path& file);

/// SHA-256 of a file (hex, lower case); empty if it is not readable.
[[nodiscard]] std::string sha256File(const std::filesystem::path& file);

/// Does the file match its sum?
[[nodiscard]] bool checkFile(const std::filesystem::path& file, const std::string& sha256);

}  // namespace lumi::measure
