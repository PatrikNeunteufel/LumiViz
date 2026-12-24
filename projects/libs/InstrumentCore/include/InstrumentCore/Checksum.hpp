/**
 * @file Checksum.hpp
 * @brief InstrumentCore: SHA-256 per FIPS 180-4 without Qt — the fingerprint of a tone as a bit-identity guard and the
 *        fingerprint of the inputs of tuned values (Instrumente_IC_Konzept.md IK2-2 a, IK2-11 a, KN2 a)
 *
 * From IC `rechnung/gemeinsam/Werkzeug.hpp`/`.cpp` (`bb7e6d6`), written there per FIPS 180-4; only namespace and
 * place changed. The Qt layer of the app still computes its fingerprints with `QCryptographicHash` (soundboard, body,
 * freeze); the core needs one without Qt.
 *
 * Pure C++ without Qt.
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace lumi::core_models
{

/// SHA-256 piece by piece (for large inputs).
class Sha256
{
public:
    Sha256();
    void add(const std::uint8_t* data, std::size_t n);
    void add(std::string_view text);
    /// The fingerprint (64 hex characters, lower case); after that the object is used up.
    [[nodiscard]] std::string finish();

private:
    std::uint32_t m_h[8];
    std::uint8_t m_buffer[64];
    std::size_t m_inBuffer = 0;
    std::uint64_t m_length = 0;
};

/// SHA-256 (hex) over bytes.
[[nodiscard]] std::string sha256(std::span<const std::uint8_t> bytes);
/// SHA-256 (hex) over the bytes of a text.
[[nodiscard]] std::string sha256(std::string_view text);
/// SHA-256 (hex) over the float values of a tone (per value the four bytes in little-endian).
[[nodiscard]] std::string fingerprint(std::span<const float> values);

}  // namespace lumi::core_models
