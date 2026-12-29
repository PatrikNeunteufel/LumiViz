/**
 * @file WavFile.hpp
 * @brief Write and read a WAV file: stereo, 32-bit float, 24 or
 *        16 bits (docs/audio/Spielweisen_Konzept.md §4.4, stage 30b; decisions
 *        WX2 a, F5 a)
 *
 * For *Export audio…* and Freeze. Without engine. Written is RIFF/WAVE with
 * the section `fmt ` — PCM (format 1) for 16 and 24 bits, IEEE float
 * (format 3, with the section `fact`) for 32-bit float —, which every
 * program reads. Read is what is written here, plus mono and
 * `WAVE_FORMAT_EXTENSIBLE` with the same kinds.
 *
 * 32-bit float keeps every value, also above 0 dB. 24 and 16 bits clip at
 * ±1 and count how many values that hit; 16 bits is written with dither on
 * request (TPDF, ±1 LSB, from a fixed seed — the same values
 * give the same file).
 *
 * The parsing when reading is in `WavFormat.hpp`, without Qt (WL1 a); here only the opening.
 */
#pragma once

#include "AudioCore/WavFormat.hpp"

#include <QString>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace lumi::audio
{

/// What happened while writing.
struct WavResult
{
    bool written = false;
    /// This many values were above ±1 and were clipped (always 0 for 32-bit float).
    std::int64_t truncated = 0;
    /// The largest magnitude before writing.
    float peak = 0.0f;
};

/// Write `stereo` (left and right alternating) to `filePath`. `dither` applies only to
/// 16 bits. The file comes into being only when everything is written (`QSaveFile`); what would
/// exceed the limit of RIFF (4 GB) is not written. `lead` > 0: the chunk `lvld` (`WavContent::lead`, 36-9d).
[[nodiscard]] WavResult writeWav(const QString& filePath, std::span<const float> stereo, int rate, WavDepth depth,
                                      bool dither = false, std::int64_t lead = 0);

/// Read what `writeWav` writes (also mono), via `readWavBytes`. Empty = not readable.
[[nodiscard]] std::optional<WavContent> readWav(const QString& filePath);

}  // namespace lumi::audio
