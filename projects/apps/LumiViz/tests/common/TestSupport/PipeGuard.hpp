/**
 ****************************************************************************************
 * @file   PipeGuard.hpp
 * @brief  What the reference tests of the cores with a tube share (`reedPipe`, `jetPipe`): files under `werte/`, loudness over the keys, known
 *         deviations, fingerprints, the comparison of the rates
 *
 * @author Patrik Neunteufel
 * @date   January 2027
 ****************************************************************************************
 */

#pragma once

#include <doctest.h>

#include "InstrumentCore/Pool.hpp"
#include "InstrumentCore/ToneCore.hpp"
#include "InstrumentModels/woodwind/Bores.hpp"
#include "TestPaths.hpp"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace pipeguard
{

inline std::string env(const char* name)
{
    return qEnvironmentVariable(name).toStdString();
}

inline std::vector<std::string> readLines(const char* name)
{
    std::vector<std::string> v;
    std::ifstream f(testpaths::folder() / "werte" / name);
    for (std::string line; std::getline(f, line);)
        if (!line.empty() && line[0] != '#') v.push_back(line);
    return v;
}

inline void writeLines(const std::filesystem::path& path, const std::string& head, const std::vector<std::string>& lines)
{
    std::ofstream f(path, std::ios::binary);
    f << head;
    for (const std::string& l : lines) f << l << '\n';
}

inline double median(std::vector<double> x)
{
    if (x.empty()) return 0.0;
    std::sort(x.begin(), x.end());
    return x.size() % 2 == 1 ? x[x.size() / 2] : 0.5 * (x[x.size() / 2 - 1] + x[x.size() / 2]);
}

/// Loudness over the keys against its line of best fit: slope per octave, range, largest step within four semitones, mean step.
struct OverKeys
{
    double slope = 0.0, range = 0.0, largest = 0.0, mean = 0.0;
};

inline OverKeys overKeys(const std::vector<std::pair<int, double>>& at)
{
    double n = 0, x = 0, y = 0, xx = 0, xy = 0;
    for (const auto& [key, db] : at) n += 1, x += key / 12.0, y += db, xx += key / 12.0 * key / 12.0, xy += key / 12.0 * db;
    OverKeys o;
    o.slope = (n * xy - x * y) / (n * xx - x * x);
    std::vector<double> rest;
    for (const auto& [key, db] : at) rest.push_back(db - y / n - o.slope * (key / 12.0 - x / n));
    o.range = *std::max_element(rest.begin(), rest.end()) - *std::min_element(rest.begin(), rest.end());
    for (std::size_t i = 0; i < at.size(); ++i)
        for (std::size_t j = i + 1; j < at.size() && at[j].first - at[i].first <= 4; ++j) o.largest = std::max(o.largest, std::abs(rest[j] - rest[i]));
    for (std::size_t i = 1; i < rest.size(); ++i) o.mean += std::abs(rest[i] - rest[i - 1]) / static_cast<double>(rest.size() - 1);
    return o;
}

/// A figure outside its threshold; `beyond` is how far.
struct Deviation
{
    std::string what;
    double beyond = 0.0;
};

inline std::string text(double x, int digits = 1)
{
    char t[32];
    std::snprintf(t, sizeof t, "%.*f", digits, x);
    return t;
}

/// Every deviation must stand in the file `werte/<file>`, no larger than there, and none of the file may be gone.
inline void checkKnown(const std::vector<Deviation>& found, const char* file)
{
    std::map<std::string, double> known;
    for (const std::string& l : readLines(file))
        if (const auto at = l.rfind(" = "); at != std::string::npos) known[l.substr(0, at)] = std::stod(l.substr(at + 3));
    for (const Deviation& d : found)
    {
        const auto k = known.find(d.what);
        CHECK_MESSAGE(k != known.end(), "new: " << d.what << " " << d.beyond);
        if (k == known.end()) continue;
        CHECK_MESSAGE(std::abs(d.beyond) < std::abs(k->second) + 0.3, "grew: " << d.what << " " << k->second << " to " << d.beyond);
        known.erase(k);
    }
    for (const auto& [what, value] : known) CHECK_MESSAGE(false, "holds now: " << what << " (" << value << ")");
}

/// Instrument, key, sum over the bits of the tone (48 kHz), level per 100 ms.
inline std::string fingerprintOf(const std::string& name, int key, const std::vector<float>& tone)
{
    std::uint64_t h = 1469598103934665603ULL;
    std::string levels;
    double square = 0.0;
    for (std::size_t i = 0; i < tone.size(); ++i)
    {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &tone[i], sizeof bits);
        h = (h ^ bits) * 1099511628211ULL;
        square += static_cast<double>(tone[i]) * tone[i];
        if (i % 4800 != 4799) continue;
        levels += " " + text(10.0 * std::log10(square / 4800.0 + 1e-20), 3);
        square = 0.0;
    }
    char head[96];
    std::snprintf(head, sizeof head, "%s %d %016llx", name.c_str(), key, static_cast<unsigned long long>(h));
    return head + levels;
}

/// Every key at 44.1, 48 and 96 kHz: partials alike, nothing mirrored.
inline void checkRates(const std::string& name, const lumi::core_models::ToneCore& core, const std::vector<lumi::core_models::woodwind::Fingering>& keys)
{
    using namespace lumi::core_models;
    constexpr int kRates[3] = {48000, 44100, 96000};
    struct Spectrum
    {
        std::vector<double> partials;  ///< dB, up to 16 kHz
        std::vector<double> folded;    ///< dB where a partial above half of 44.1 or 48 kHz would fold to: at the rate itself, then at 96 kHz
    };
    std::vector<Spectrum> s(3 * keys.size());
    parallelPer(s.size(), [&](std::size_t i) {
        const int key = keys[i / 3].key, rate = kRates[i % 3];
        const double hz = 440.0 * std::exp2((key - 69) / 12.0);
        std::vector<float> tone;
        core.compute(singleNote(key, hz, 0, rate, rate, rate), tone);
        // Blackman-Harris over 0.4 s: side lobes under -92 dB
        const auto n = static_cast<std::size_t>(0.4 * rate), from = tone.size() - n;
        std::vector<double> x(n);
        double power = 0.0;
        for (std::size_t k = 0; k < n; ++k)
        {
            const double at = 2.0 * 3.14159265358979323846 * static_cast<double>(k) / static_cast<double>(n);
            x[k] = tone[from + k] * (0.35875 - 0.48829 * std::cos(at) + 0.14128 * std::cos(2 * at) - 0.01168 * std::cos(3 * at));
            power += static_cast<double>(tone[from + k]) * tone[from + k] / static_cast<double>(n);
        }
        const auto level = [&](double f) {
            const double w = 2.0 * std::cos(2.0 * 3.14159265358979323846 * f / rate);
            double a = 0.0, b = 0.0;
            for (const double v : x)
            {
                const double c = v + w * a - b;
                b = a, a = c;
            }
            const double amplitude = 2.0 * std::sqrt(std::max(0.0, a * a + b * b - w * a * b)) / (0.35875 * static_cast<double>(n));
            return 10.0 * std::log10(0.5 * amplitude * amplitude / power + 1e-20);
        };
        for (int h = 1; h * hz < 16000.0; ++h) s[i].partials.push_back(level(h * hz));
        for (const int fold : {48000, 44100})
        {
            if (rate != fold && rate != 96000) continue;
            for (int h = static_cast<int>(0.5 * fold / hz) + 1; h * hz < 0.5 * fold + 8000.0; ++h)
            {
                const double folded = fold - h * hz, beside = std::abs(folded / hz - std::round(folded / hz)) * hz;
                if (beside > 25.0) s[i].folded.push_back(level(folded));
            }
        }
    });
    double furthest = 0.0, mirrored = -200.0;
    for (std::size_t k = 0; k < keys.size(); ++k)
    {
        // what stands there at 96 kHz too belongs to the tone
        const std::vector<double>&at48 = s[3 * k].folded, &at44 = s[3 * k + 1].folded, &at96 = s[3 * k + 2].folded;
        REQUIRE(at96.size() == at48.size() + at44.size());
        for (std::size_t j = 0; j < at96.size(); ++j)
            if (const double x = j < at48.size() ? at48[j] : at44[j - at48.size()]; x > at96[j] + 3.0) mirrored = std::max(mirrored, x);
    }
    for (std::size_t i = 0; i < s.size(); ++i)
    {
        const std::vector<double>& at48 = s[i - i % 3].partials;
        REQUIRE(at48.size() == s[i].partials.size());
        for (std::size_t h = 0; h < at48.size(); ++h)
            if (at48[h] > -60.0) furthest = std::max(furthest, std::abs(s[i].partials[h] - at48[h]));
    }
    std::fprintf(stderr, "%s: partials to 16 kHz differ by at most %.3f dB between the rates, mirrored at most %.0f dB\n", name.c_str(), furthest, mirrored);
    CHECK(furthest < 0.2);
    CHECK(mirrored < -60.0);
}

}  // namespace pipeguard
