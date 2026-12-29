/**
 * @file WavFormat.hpp
 * @brief Read a WAV file, without Qt (docs/audio/Spielweisen_Konzept.md §4.1, stage 31d-2;
 *        decisions Patrik S152: WL1 a, after IK1; since S177 in the library `AudioCore`,
 *        Instrumente_IC_Konzept.md ME1 a)
 *
 * The one piece of code that parses the format: RIFF/WAVE with `fmt ` and `data`, PCM 16 and 24 bit,
 * IEEE float 32 bit, mono or stereo, also `WAVE_FORMAT_EXTENSIBLE` with the same kinds.
 * Since AudioCore 0.2.0 a chunk of our own, `lvld`, says how many frames lie before the beat (36-9d); every other program
 * skips it. `audio::readWav` (WavFile.hpp) opens the file with Qt and calls `readWavBytes`; the measurement
 * (`PartialMeasurement.hpp`) reads with `readWavFile`. Pure C++.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace lumi::audio
{

/// The kind of the samples in the file (WX2 a).
enum class WavDepth
{
    Float32,  ///< 32-bit float — the default, lossless
    Pcm24,
    Pcm16,
};

/// A WAV file that was read: always stereo, values as written (16 and 24 bit scaled to ±1).
struct WavContent
{
    std::vector<float> stereo;
    int rate = 0;
    WavDepth depth = WavDepth::Float32;
    std::int64_t lead = 0;  ///< so many frames lie before the beat the file belongs to (chunk `lvld`); 0 = none
};

/// Parse the content of a WAV file. Mono goes to both sides. Empty = not readable.
[[nodiscard]] std::optional<WavContent> readWavBytes(std::span<const std::byte> raw);

/// Read a WAV file from disk (`readWavBytes`). Empty = missing or not readable.
[[nodiscard]] std::optional<WavContent> readWavFile(const std::filesystem::path& filePath);

}  // namespace lumi::audio
