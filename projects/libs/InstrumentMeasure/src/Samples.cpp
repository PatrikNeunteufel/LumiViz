/**
 * @file Samples.cpp
 * @brief Measurement chain: access to local recordings (derivation in the header of `Samples.hpp`)
 */
#include "InstrumentMeasure/Samples.hpp"

#include "InstrumentCore/Checksum.hpp"

#include <cstdint>
#include <cstdlib>
#include <fstream>

namespace lumi::measure
{

std::optional<std::filesystem::path> samplesRootFrom(const char* variable, const char* value, std::string& message)
{
    const std::string name = variable != nullptr ? variable : "";
    if (value == nullptr || *value == '\0')
    {
        message = name + " ist nicht gesetzt — die Aufnahmen liegen nur lokal; " + name + " auf den Ordner des Datensatzes setzen";
        return std::nullopt;
    }
    const std::filesystem::path p(value);
    std::error_code errorText;
    if (!std::filesystem::is_directory(p, errorText))
    {
        message = name + " zeigt auf keinen Ordner: " + p.string() + " (externe Festplatte nicht eingehaengt?)";
        return std::nullopt;
    }
    return p;
}

std::optional<std::filesystem::path> samplesRoot(const char* variable, std::string& message)
{
    return samplesRootFrom(variable, variable != nullptr ? std::getenv(variable) : nullptr, message);
}

std::vector<ChecksumEntry> readChecksums(const std::filesystem::path& file)
{
    std::vector<ChecksumEntry> e;
    std::ifstream in(file);
    std::string row;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.size() < 66 || row[0] == '#') continue;
        ChecksumEntry s;
        s.sha256 = row.substr(0, 64);
        std::size_t ab = 64;
        while (ab < row.size() && (row[ab] == ' ' || row[ab] == '*')) ++ab;
        s.filePath = row.substr(ab);
        e.push_back(s);
    }
    return e;
}

std::string sha256File(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) return {};
    core_models::Sha256 h;
    std::vector<char> buffer(1 << 20);
    while (in)
    {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const auto n = static_cast<std::size_t>(in.gcount());
        if (n > 0) h.add(reinterpret_cast<const std::uint8_t*>(buffer.data()), n);
    }
    return h.finish();
}

bool checkFile(const std::filesystem::path& file, const std::string& sha256)
{
    return sha256File(file) == sha256;
}

}  // namespace lumi::measure
