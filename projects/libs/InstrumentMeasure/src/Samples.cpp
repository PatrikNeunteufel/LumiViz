/**
 * @file Samples.cpp
 * @brief Messkette: Zugang zu lokalen Aufnahmen (Herleitung im Kopf von `Samples.hpp`)
 */
#include "InstrumentMeasure/Samples.hpp"

#include "InstrumentCore/Checksum.hpp"

#include <cstdint>
#include <cstdlib>
#include <fstream>

namespace lumi::messung
{

std::optional<std::filesystem::path> samplesWurzelAus(const char* variable, const char* wert, std::string& meldung)
{
    const std::string name = variable != nullptr ? variable : "";
    if (wert == nullptr || *wert == '\0')
    {
        meldung = name + " ist nicht gesetzt — die Aufnahmen liegen nur lokal; " + name + " auf den Ordner des Datensatzes setzen";
        return std::nullopt;
    }
    const std::filesystem::path p(wert);
    std::error_code fehler;
    if (!std::filesystem::is_directory(p, fehler))
    {
        meldung = name + " zeigt auf keinen Ordner: " + p.string() + " (externe Festplatte nicht eingehaengt?)";
        return std::nullopt;
    }
    return p;
}

std::optional<std::filesystem::path> samplesWurzel(const char* variable, std::string& meldung)
{
    return samplesWurzelAus(variable, variable != nullptr ? std::getenv(variable) : nullptr, meldung);
}

std::vector<SummenEintrag> liesSummen(const std::filesystem::path& datei)
{
    std::vector<SummenEintrag> e;
    std::ifstream ein(datei);
    std::string zeile;
    while (std::getline(ein, zeile))
    {
        if (!zeile.empty() && zeile.back() == '\r') zeile.pop_back();
        if (zeile.size() < 66 || zeile[0] == '#') continue;
        SummenEintrag s;
        s.sha256 = zeile.substr(0, 64);
        std::size_t ab = 64;
        while (ab < zeile.size() && (zeile[ab] == ' ' || zeile[ab] == '*')) ++ab;
        s.pfad = zeile.substr(ab);
        e.push_back(s);
    }
    return e;
}

std::string sha256Datei(const std::filesystem::path& datei)
{
    std::ifstream ein(datei, std::ios::binary);
    if (!ein) return {};
    core_models::Sha256 h;
    std::vector<char> puffer(1 << 20);
    while (ein)
    {
        ein.read(puffer.data(), static_cast<std::streamsize>(puffer.size()));
        const auto n = static_cast<std::size_t>(ein.gcount());
        if (n > 0) h.add(reinterpret_cast<const std::uint8_t*>(puffer.data()), n);
    }
    return h.finish();
}

bool pruefeDatei(const std::filesystem::path& datei, const std::string& sha256)
{
    return sha256Datei(datei) == sha256;
}

}  // namespace lumi::messung
