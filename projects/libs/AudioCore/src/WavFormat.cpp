/**
 * @file WavFormat.cpp
 * @brief Read a WAV file, without Qt (stage 31d-2, WL1 a)
 */

#include "AudioCore/WavFormat.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string_view>

namespace lumi::audio
{

namespace
{

constexpr std::uint16_t kFormatPcm = 1;
constexpr std::uint16_t kFormatFloat = 3;
constexpr std::uint16_t kFormatExtended = 0xFFFE;

/// A number in the byte order of the file (little-endian), independent of the machine.
template <typename T>
T read(const std::byte* position)
{
    std::uint64_t value = 0;
    for (std::size_t i = 0; i < sizeof(T); ++i)
        value |= static_cast<std::uint64_t>(std::to_integer<std::uint8_t>(position[i])) << (8 * i);
    return static_cast<T>(value);
}

float readFloat(const std::byte* position)
{
    const auto bits = read<std::uint32_t>(position);
    float value;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

bool isId(const std::byte* position, std::string_view id)
{
    for (std::size_t i = 0; i < id.size(); ++i)
        if (std::to_integer<char>(position[i]) != id[i]) return false;
    return true;
}

}  // namespace

std::optional<WavContent> readWavBytes(std::span<const std::byte> raw)
{
    if (raw.size() < 12 || !isId(raw.data(), "RIFF") || !isId(raw.data() + 8, "WAVE")) return std::nullopt;
    std::uint16_t format = 0;
    std::uint16_t channels = 0;
    std::uint16_t bits = 0;
    WavContent content;
    std::size_t position = 12;
    while (position + 8 <= raw.size())
    {
        const std::byte* header = raw.data() + position;
        const auto size = read<std::uint32_t>(header + 4);
        const std::byte* start = header + 8;
        const std::size_t available = std::min<std::size_t>(size, raw.size() - position - 8);
        if (isId(header, "fmt ") && available >= 16)
        {
            format = read<std::uint16_t>(start);
            channels = read<std::uint16_t>(start + 2);
            content.rate = static_cast<int>(read<std::uint32_t>(start + 4));
            bits = read<std::uint16_t>(start + 14);
            if (format == kFormatExtended && available >= 26) format = read<std::uint16_t>(start + 24);  // the subtype
        }
        else if (isId(header, "lvld") && available >= 4)
            content.lead = read<std::uint32_t>(start);
        else if (isId(header, "data"))
        {
            if (channels < 1 || channels > 2 || content.rate <= 0) return std::nullopt;
            if (format == kFormatFloat && bits == 32)
                content.depth = WavDepth::Float32;
            else if (format == kFormatPcm && bits == 24)
                content.depth = WavDepth::Pcm24;
            else if (format == kFormatPcm && bits == 16)
                content.depth = WavDepth::Pcm16;
            else
                return std::nullopt;
            const std::size_t bytes = bits / 8;
            const std::size_t frames = available / (bytes * channels);
            content.stereo.reserve(2 * frames);
            const auto value = [&](const std::byte* p) -> float {
                if (content.depth == WavDepth::Float32) return readFloat(p);
                if (content.depth == WavDepth::Pcm16) return static_cast<float>(read<std::int16_t>(p) / 32767.0);
                // 24 bit: shift the three bytes to the top, the sign comes along
                const auto three = static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[0])) |
                                  static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[1])) << 8 |
                                  static_cast<std::uint32_t>(std::to_integer<std::uint8_t>(p[2])) << 16;
                const auto whole = static_cast<std::int32_t>(three << 8) >> 8;
                return static_cast<float>(whole / 8388607.0);
            };
            for (std::size_t f = 0; f < frames; ++f)
            {
                const std::byte* p = start + f * bytes * channels;
                content.stereo.push_back(value(p));
                content.stereo.push_back(value(p + (channels - 1) * bytes));
            }
            return content;
        }
        position += 8 + static_cast<std::size_t>(size) + (size % 2);
    }
    return std::nullopt;
}

std::optional<WavContent> readWavFile(const std::filesystem::path& filePath)
{
    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file) return std::nullopt;
    const std::streamoff length = file.tellg();
    if (length <= 0) return std::nullopt;
    std::vector<std::byte> raw(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(raw.data()), length)) return std::nullopt;
    return readWavBytes(raw);
}

}  // namespace lumi::audio
