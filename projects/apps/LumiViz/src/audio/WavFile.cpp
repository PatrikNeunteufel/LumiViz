/**
 * @file WavFile.cpp
 * @brief Write and read a WAV file (stage 30b)
 */

#include "audio/WavFile.hpp"

#include <QByteArray>
#include <QFile>
#include <QSaveFile>
#include <QtEndian>

#include <algorithm>
#include <cmath>
#include <limits>

namespace lumi::audio
{

namespace
{

constexpr quint16 kChannels = 2;
constexpr quint16 kFormatPcm = 1;
constexpr quint16 kFormatFloat = 3;
/// This many frames are converted and written in one go.
constexpr std::size_t kBlockFrames = 65536;
/// The seed of the dither — fixed, so that the same values give the same file.
constexpr std::uint32_t kDitherStart = 0x4C56u;

template <typename T>
void append(QByteArray& target, T value)
{
    const T tiny = qToLittleEndian(value);
    target.append(reinterpret_cast<const char*>(&tiny), sizeof(T));
}

int bitsOf(WavDepth depth)
{
    switch (depth)
    {
    case WavDepth::Pcm16: return 16;
    case WavDepth::Pcm24: return 24;
    case WavDepth::Float32: break;
    }
    return 32;
}

/// Uniformly distributed in [-0.5, 0.5) from a small generator with its own arithmetic — a
/// distribution of the standard library may compute differently per compiler.
class Dice
{
public:
    double next()
    {
        m_state = m_state * 1664525u + 1013904223u;
        return static_cast<double>(m_state >> 8) / static_cast<double>(1u << 24) - 0.5;
    }

private:
    std::uint32_t m_state = kDitherStart;
};

}  // namespace

WavResult writeWav(const QString& filePath, std::span<const float> stereo, int rate, WavDepth depth, bool dither, std::int64_t lead)
{
    WavResult result;
    const std::size_t frames = stereo.size() / 2;
    if (frames == 0 || rate <= 0) return result;
    const int bits = bitsOf(depth);
    const quint16 blockBytes = static_cast<quint16>(kChannels * bits / 8);
    const bool asFloat = depth == WavDepth::Float32;
    const quint32 header = (asFloat ? 4 + (8 + 18) + (8 + 4) + 8 : 4 + (8 + 16) + 8) + (lead > 0 ? 8 + 4 : 0);
    const std::uint64_t dataBytes = static_cast<std::uint64_t>(frames) * blockBytes;
    if (dataBytes + header > std::numeric_limits<quint32>::max()) return result;

    QByteArray data;
    data.append("RIFF", 4);
    append<quint32>(data, header + static_cast<quint32>(dataBytes));
    data.append("WAVE", 4);
    data.append("fmt ", 4);
    append<quint32>(data, asFloat ? 18 : 16);  // Length of the section
    append<quint16>(data, asFloat ? kFormatFloat : kFormatPcm);
    append<quint16>(data, kChannels);
    append<quint32>(data, static_cast<quint32>(rate));
    append<quint32>(data, static_cast<quint32>(rate) * blockBytes);  // Bytes per second
    append<quint16>(data, blockBytes);                               // Bytes per sample of both sides
    append<quint16>(data, static_cast<quint16>(bits));
    if (asFloat)
    {
        append<quint16>(data, 0);  // no further details
        // a format other than PCM carries the number of frames
        data.append("fact", 4);
        append<quint32>(data, 4);
        append<quint32>(data, static_cast<quint32>(frames));
    }
    if (lead > 0)
    {
        data.append("lvld", 4);
        append<quint32>(data, 4);
        append<quint32>(data, static_cast<quint32>(lead));
    }
    data.append("data", 4);
    append<quint32>(data, static_cast<quint32>(dataBytes));

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) return result;

    Dice dice;
    const bool withDither = dither && depth == WavDepth::Pcm16;
    const double full = depth == WavDepth::Pcm16 ? 32767.0 : 8388607.0;
    for (std::size_t from = 0; from < frames; from += kBlockFrames)
    {
        const std::size_t n = std::min(kBlockFrames, frames - from);
        data.clear();
        data.reserve(static_cast<qsizetype>(n * blockBytes));
        for (std::size_t i = 2 * from; i < 2 * (from + n); ++i)
        {
            const float raw = stereo[i];
            result.peak = std::max(result.peak, std::abs(raw));
            if (asFloat)
            {
                append<float>(data, raw);
                continue;
            }
            if (std::abs(raw) > 1.0f) ++result.truncated;
            double value = std::clamp(static_cast<double>(raw), -1.0, 1.0) * full;
            // TPDF: the sum of two uniformly distributed numbers, together ±1 LSB
            if (withDither) value += dice.next() + dice.next();
            const auto whole = static_cast<qint32>(std::clamp<long>(std::lround(value), static_cast<long>(-full), static_cast<long>(full)));
            if (depth == WavDepth::Pcm16)
                append<qint16>(data, static_cast<qint16>(whole));
            else
            {
                const qint32 tiny = qToLittleEndian(whole);
                data.append(reinterpret_cast<const char*>(&tiny), 3);  // the lower three bytes
            }
        }
        if (file.write(data) != data.size()) return WavResult{};
    }
    result.written = file.commit();
    return result;
}

std::optional<WavContent> readWav(const QString& filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return std::nullopt;
    const QByteArray raw = file.readAll();
    return readWavBytes(std::as_bytes(std::span(raw.constData(), static_cast<std::size_t>(raw.size()))));
}

}  // namespace lumi::audio
