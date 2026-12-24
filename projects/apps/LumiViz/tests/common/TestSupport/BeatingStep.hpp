/**
 ****************************************************************************************
 * @file   BeatingStep.hpp
 * @brief  7.5.12 (V2 a, A4): `detune` per key set to the beating frequency of *Salamander* before the search, then
 *         fixed (docs/audio/Spielweisen_Konzept.md §4.1, "partial plan per V2 a"; build order 7.5.12 §5)
 *
 * @details
 * Probe 7.5.11 (S163): the target over `detune` is wavy (2–4 minima, edges) — Levenberg–Marquardt does not find
 * the global minimum there. `detune` is therefore set one-dimensionally per key beforehand. The measured quantity is the
 * beating frequency of the model per partial k = 1…3, measured with the same chain as the target (`structureFrom` per layer
 * of the search at the channel mean, `condenseStructure` over the layers). Target (reading S164): g = Σ_k (ln f_Modell,k /
 * f_Salamander,k)² over the partials with beating in the target; a partial that beats in the target but not in the
 * model counts (ln 3)². Method: 15 grid points over the range, then golden section in the interval of the neighbors of
 * the best grid point, until the half width is below 0.01 cents or after at most 8 steps; finally the center of the
 * last interval — the best evaluated point counts (`minimize1D`, pure C++). All keys go into one call per
 * step: a "column" is a string that carries its own value at every key (a key depends only on
 * its control point, reading S161). Set are the keys with a course of two or more strings and beating in the target; the
 * others keep the start per SG3 a.
 ****************************************************************************************
 */

#pragma once

#include "ModelTone.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"
#include "Search.hpp"
#include "SearchCurves.hpp"

#include "GrandPianoLayer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <numeric>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace modeltest
{

// ---- the one-dimensional solver (without tone) ----------------------------------------------------------------------

/// Many tasks at once: `columns[s][i]` is the value for task i in column s; returns g in the same form.
using Target1DColumns = std::function<std::vector<std::vector<double>>(const std::vector<std::vector<double>>& columns)>;

struct Minimum1D
{
    double x = 0.0;
    double g = 0.0;
    int evaluations = 0;
};

/// Per task i the minimum of g over [unten[i], oben[i]] (see file header). `callCount` (if given) counts the
/// calls of `target`.
inline std::vector<Minimum1D> minimize1D(const std::vector<double>& bottom, const std::vector<double>& top, const Target1DColumns& target,
                                          int gridPoints = 15, double precision = 0.01, int maxSteps = 8, int* callCount = nullptr)
{
    const std::size_t n = bottom.size();
    std::vector<Minimum1D> m(n);
    if (n == 0) return m;
    const auto callTarget = [&](const std::vector<std::vector<double>>& columns) {
        if (callCount != nullptr) ++*callCount;
        for (Minimum1D& e : m) e.evaluations += static_cast<int>(columns.size());
        return target(columns);
    };
    const auto remember = [&m](std::size_t i, double x, double g) {
        if (g < m[i].g)
        {
            m[i].x = x;
            m[i].g = g;
        }
    };

    // the grid
    std::vector<std::vector<double>> grid(static_cast<std::size_t>(gridPoints), std::vector<double>(n));
    for (int s = 0; s < gridPoints; ++s)
        for (std::size_t i = 0; i < n; ++i)
            grid[static_cast<std::size_t>(s)][i] = bottom[i] + (top[i] - bottom[i]) * static_cast<double>(s) / (gridPoints - 1);
    const std::vector<std::vector<double>> gr = callTarget(grid);
    std::vector<double> a(n), b(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        std::size_t best = 0;
        for (std::size_t s = 1; s < grid.size(); ++s)
            if (gr[s][i] < gr[best][i]) best = s;
        m[i].x = grid[best][i];
        m[i].g = gr[best][i];
        a[i] = grid[best > 0 ? best - 1 : 0][i];
        b[i] = grid[std::min(best + 1, grid.size() - 1)][i];
    }

    // the golden section in [a, b]
    const double phi = (std::sqrt(5.0) - 1.0) / 2.0;
    std::vector<double> c(n), d(n), gc(n), gd(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        c[i] = b[i] - phi * (b[i] - a[i]);
        d[i] = a[i] + phi * (b[i] - a[i]);
    }
    {
        const std::vector<std::vector<double>> g = callTarget({c, d});
        for (std::size_t i = 0; i < n; ++i)
        {
            gc[i] = g[0][i];
            gd[i] = g[1][i];
            remember(i, c[i], gc[i]);
            remember(i, d[i], gd[i]);
        }
    }
    for (int step = 0; step < maxSteps; ++step)
    {
        bool advance = false;
        for (std::size_t i = 0; i < n; ++i) advance = advance || (b[i] - a[i]) / 2.0 >= precision;
        if (!advance) break;
        std::vector<double> fresh(n);
        std::vector<bool> left(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            left[i] = gc[i] < gd[i];
            if (left[i])
            {
                b[i] = d[i];
                d[i] = c[i];
                gd[i] = gc[i];
                c[i] = b[i] - phi * (b[i] - a[i]);
                fresh[i] = c[i];
            }
            else
            {
                a[i] = c[i];
                c[i] = d[i];
                gc[i] = gd[i];
                d[i] = a[i] + phi * (b[i] - a[i]);
                fresh[i] = d[i];
            }
        }
        const std::vector<double> g = callTarget({fresh}).front();
        for (std::size_t i = 0; i < n; ++i)
        {
            (left[i] ? gc[i] : gd[i]) = g[i];
            remember(i, fresh[i], g[i]);
        }
    }

    // the center of the last interval
    std::vector<double> center(n);
    for (std::size_t i = 0; i < n; ++i) center[i] = (a[i] + b[i]) / 2.0;
    const std::vector<double> g = callTarget({center}).front();
    for (std::size_t i = 0; i < n; ++i) remember(i, center[i], g[i]);
    return m;
}

// ---- the beating of the model -------------------------------------------------------------------------------

/// Per string and key the structure of the model (partials 1–3), measured like the target: `structureFrom` per layer of the
/// search at the channel mean, `condenseStructure` over the layers. All tones on one pool, the longest first.
inline std::vector<std::vector<lumi::measure::ToneStructure>> structuresOfModel(const std::vector<lumi::core_models::hammer::HammerString>& strings,
                                                                                 const std::vector<int>& keys,
                                                                                 const lumi::measure::Structures& structures)
{
    std::vector<lumi::loop::Instrument> instruments;
    for (const lumi::core_models::hammer::HammerString& s : strings) instruments.push_back(grandPianoWith(s));
    std::vector<int> duration;
    for (const int m : keys)
    {
        const auto it = structures.find(m);
        duration.push_back(durationMsFrom(it != structures.end() ? it->second : lumi::measure::ToneStructure{}));
    }
    const std::size_t per = kSearchLayers.size();
    const std::size_t number = strings.size() * keys.size() * per;
    std::vector<std::size_t> series(number);
    std::iota(series.begin(), series.end(), std::size_t{0});
    std::stable_sort(series.begin(), series.end(), [&](std::size_t a, std::size_t b) { return duration[(a / per) % keys.size()] > duration[(b / per) % keys.size()]; });
    std::vector<lumi::measure::ToneEnvelopes> envelopes(number);
    parallelPer(number, [&](std::size_t i) {
        const std::size_t job = series[i];
        const std::size_t key = (job / per) % keys.size();
        const std::size_t stringIndex = job / (per * keys.size());
        envelopes[job] = measureLayer(instruments[stringIndex], keys[key], kSearchLayers[job % per], duration[key]).envelopes;
    }, poolThreads());
    std::vector<std::vector<lumi::measure::ToneStructure>> all(strings.size(), std::vector<lumi::measure::ToneStructure>(keys.size()));
    for (std::size_t s = 0; s < strings.size(); ++s)
        for (std::size_t t = 0; t < keys.size(); ++t)
            for (int k = 1; k <= lumi::measure::kCurvePartials; ++k)
            {
                std::vector<lumi::measure::PartialStructure> perLayer;
                for (std::size_t e = 0; e < per; ++e)
                    if (const lumi::measure::Partial* tt = lumi::measure::partialK(envelopes[(s * keys.size() + t) * per + e].mean, k); tt != nullptr)
                        perLayer.push_back(lumi::measure::structureFrom(*tt, lumi::measure::keyFrequency(keys[t])));
                all[s][t][static_cast<std::size_t>(k - 1)] = lumi::measure::condenseStructure(perLayer);
            }
    return all;
}

/// Does the target have beating at the key (at least one partial 1–3)?
inline bool beatsInTarget(const lumi::measure::ToneStructure& target)
{
    for (const lumi::measure::PartialStructure& s : target)
        if (s.present && s.isBeating && s.beatingHz > 0.0) return true;
    return false;
}

/// The penalty of a partial that beats in the target and not in the model (reading S164, like r = 10 in 7.5.9).
inline const double kBeatingMissing = std::log(3.0) * std::log(3.0);

/// g = Σ_k (ln f_Modell,k / f_Ziel,k)² over the partials with beating in the target (see file header).
inline double beatingDistance(const lumi::measure::ToneStructure& model, const lumi::measure::ToneStructure& target)
{
    double g = 0.0;
    for (std::size_t k = 0; k < target.size(); ++k)
    {
        if (!(target[k].present && target[k].isBeating && target[k].beatingHz > 0.0)) continue;
        if (model[k].present && model[k].isBeating && model[k].beatingHz > 0.0)
        {
            const double l = std::log(model[k].beatingHz / target[k].beatingHz);
            g += l * l;
        }
        else
            g += kBeatingMissing;
    }
    return g;
}

// ---- the step ------------------------------------------------------------------------------------------------

/// Per key, what the step has done; the frequencies per partial 1–3 (0 = no beating).
struct DetuneKey
{
    int key = 0;
    bool isSet = false;   ///< Course of two or more strings and beating in the target
    std::string reason;      ///< why not set
    double previous = 0.0;    ///< cents, at the start per SG3 a
    double after = 0.0;   ///< Cent
    double gBefore = 0.0;
    double gAfter = 0.0;
    std::array<double, lumi::measure::kCurvePartials> targetHz{};
    std::array<double, lumi::measure::kCurvePartials> modelBeforeHz{};
    std::array<double, lumi::measure::kCurvePartials> modelAfterHz{};
    bool withDelta = false;  ///< A4 way 2 (S165): δ set together with detune
    double deltaBefore = 0.0;
    double deltaAfter = 0.0;
};

struct DetuneStep
{
    SearchSpace space;  ///< set per key with `detune`
    std::vector<DetuneKey> keys;
    int callCount = 0;
    int evaluations = 0;  ///< strings × keys that were set
    double seconds = 0.0;
};

inline std::array<double, lumi::measure::kCurvePartials> beatingHz(const lumi::measure::ToneStructure& s)
{
    std::array<double, lumi::measure::kCurvePartials> hz{};
    for (std::size_t k = 0; k < s.size(); ++k) hz[k] = s[k].present && s[k].isBeating ? s[k].beatingHz : 0.0;
    return hz;
}

/// The string for `x` in the space `space` with `detune` set to `values` at the keys `keys`.
inline lumi::core_models::hammer::HammerString stringWithDetune(SearchSpace space, const std::vector<double>& x, const std::vector<int>& keys, const std::vector<double>& values)
{
    for (std::size_t i = 0; i < keys.size(); ++i) setFixed(space, "detune", keys[i], values[i]);
    return stringFrom(space, x);
}

/// A4: `detune` set per key of the task, the other parameters at the point `x` (starting point of the search). The
/// space of the task must have `detune` fixed (`SearchOptions::detuneFixed`).
inline DetuneStep stepDetune(const SearchTask& a, const std::vector<double>& x)
{
    const auto startTime = std::chrono::steady_clock::now();
    DetuneStep st;
    st.space = a.space;
    std::vector<int> isSet;
    std::vector<double> bottom, top, start;
    std::vector<lumi::measure::ToneStructure> target;
    for (const int t : a.keys)
    {
        DetuneKey d;
        d.key = t;
        d.previous = fixedValue(a.space, "detune", t).value_or(0.0);
        d.after = d.previous;
        const auto z = a.structures.find(t);
        if (z != a.structures.end()) d.targetHz = beatingHz(z->second);
        if (lumi::core_models::hammer::courseAt(a.space.basis, t) < 2) d.reason = "eine Saite";
        else if (z == a.structures.end() || !beatsInTarget(z->second)) d.reason = "keine Schwebung im Ziel";
        else if (!fixedValue(a.space, "detune", t)) d.reason = "detune nicht fest";
        else
        {
            d.isSet = true;
            isSet.push_back(t);
            bottom.push_back(0.0);
            top.push_back(detuneUpperCent(t));
            start.push_back(d.previous);
            target.push_back(z->second);
        }
        st.keys.push_back(d);
    }
    if (!isSet.empty())
    {
        // one string per column; the first column of the grid call is also the start (g before)
        std::vector<lumi::measure::ToneStructure> atStart;
        bool startOpen = true;
        const Target1DColumns g = [&](const std::vector<std::vector<double>>& columns) {
            std::vector<lumi::core_models::hammer::HammerString> strings;
            if (startOpen) strings.push_back(stringWithDetune(a.space, x, isSet, start));
            for (const std::vector<double>& s : columns) strings.push_back(stringWithDetune(a.space, x, isSet, s));
            const auto m = structuresOfModel(strings, isSet, a.structures);
            st.evaluations += static_cast<int>(strings.size() * isSet.size());
            std::size_t from = 0;
            if (startOpen)
            {
                atStart = m.front();
                startOpen = false;
                from = 1;
            }
            std::vector<std::vector<double>> values;
            for (std::size_t s = from; s < m.size(); ++s)
            {
                values.emplace_back();
                for (std::size_t i = 0; i < isSet.size(); ++i) values.back().push_back(beatingDistance(m[s][i], target[i]));
            }
            return values;
        };
        const std::vector<Minimum1D> min = minimize1D(bottom, top, g, 15, 0.01, 8, &st.callCount);
        std::size_t i = 0;
        for (DetuneKey& d : st.keys)
        {
            if (!d.isSet) continue;
            d.gBefore = beatingDistance(atStart[i], target[i]);
            d.modelBeforeHz = beatingHz(atStart[i]);
            // the start stays if it is no worse than what was found
            if (min[i].g < d.gBefore) d.after = min[i].x;
            d.gAfter = std::min(min[i].g, d.gBefore);
            setFixed(st.space, "detune", d.key, d.after);
            ++i;
        }
        // the frequencies of the model at the result (for the report)
        const auto m = structuresOfModel({stringFrom(st.space, x)}, isSet, a.structures);
        st.evaluations += static_cast<int>(isSet.size());
        ++st.callCount;
        i = 0;
        for (DetuneKey& d : st.keys)
            if (d.isSet) d.modelAfterHz = beatingHz(m.front()[i++]);
    }
    st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
    return st;
}

/// The beating at the point `x` measured per key of the task (after the search, report only): g and the frequencies.
inline std::vector<DetuneKey> beatingAt(const SearchTask& a, const std::vector<double>& x, const std::vector<DetuneKey>& afterStep)
{
    std::vector<int> isSet;
    for (const DetuneKey& d : afterStep)
        if (d.isSet) isSet.push_back(d.key);
    std::vector<DetuneKey> end = afterStep;
    if (isSet.empty()) return end;
    const auto m = structuresOfModel({stringFrom(a.space, x)}, isSet, a.structures);
    std::size_t i = 0;
    for (DetuneKey& d : end)
    {
        if (!d.isSet) continue;
        d.gAfter = beatingDistance(m.front()[i], a.structures.at(d.key));
        d.modelAfterHz = beatingHz(m.front()[i]);
        ++i;
    }
    return end;
}

// ---- the file a4_<start>.txt ---------------------------------------------------------------------------------

inline std::string stepText(const std::vector<DetuneKey>& keys)
{
    std::ostringstream s;
    s << std::setprecision(17)
      << "# taste\tgesetzt\tdetune_vorher\tdetune_nachher\tg_vorher\tg_nachher\tziel_hz_1..3\tmodell_vorher_hz_1..3\tmodell_nachher_hz_1..3\tgrund"
         "\tmit_delta\tdelta_vorher\tdelta_nachher\n";
    for (const DetuneKey& d : keys)
    {
        s << d.key << '\t' << (d.isSet ? 1 : 0) << '\t' << d.previous << '\t' << d.after << '\t' << d.gBefore << '\t' << d.gAfter;
        for (const auto* hz : {&d.targetHz, &d.modelBeforeHz, &d.modelAfterHz})
            for (const double v : *hz) s << '\t' << v;
        s << '\t' << (d.reason.empty() ? "-" : d.reason) << '\t' << (d.withDelta ? 1 : 0) << '\t' << d.deltaBefore << '\t' << d.deltaAfter << '\n';
    }
    return s.str();
}

/// Reads what `stepText` has written (resume: A4 is not computed again).
inline std::optional<std::vector<DetuneKey>> readStep(const std::filesystem::path& filePath)
{
    std::ifstream in(filePath, std::ios::binary);
    if (!in) return std::nullopt;
    std::vector<DetuneKey> keys;
    std::string row;
    while (std::getline(in, row))
    {
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row.front() == '#') continue;
        std::istringstream s(row);
        std::vector<std::string> f;
        std::string part;
        while (std::getline(s, part, '\t')) f.push_back(part);
        if (f.size() < 16) continue;
        DetuneKey d;
        d.key = std::stoi(f[0]);
        d.isSet = f[1] == "1";
        d.previous = std::stod(f[2]);
        d.after = std::stod(f[3]);
        d.gBefore = std::stod(f[4]);
        d.gAfter = std::stod(f[5]);
        for (std::size_t k = 0; k < 3; ++k)
        {
            d.targetHz[k] = std::stod(f[6 + k]);
            d.modelBeforeHz[k] = std::stod(f[9 + k]);
            d.modelAfterHz[k] = std::stod(f[12 + k]);
        }
        d.reason = f[15] == "-" ? std::string() : f[15];
        if (f.size() >= 19)
        {
            d.withDelta = f[16] == "1";
            d.deltaBefore = std::stod(f[17]);
            d.deltaAfter = std::stod(f[18]);
        }
        keys.push_back(d);
    }
    if (keys.empty()) return std::nullopt;
    return keys;
}

/// The space with `detune` (and δ, where set together) as in the step.
inline SearchSpace spaceAfterStep(SearchSpace space, const std::vector<DetuneKey>& keys)
{
    for (const DetuneKey& d : keys)
        if (d.isSet)
        {
            setFixed(space, "detune", d.key, d.after);
            if (d.withDelta) setFixed(space, "delta", d.key, d.deltaAfter);
        }
    return space;
}

/// A4 way 1 (S165): `detune` starts at the result of the step and stays free — the space `free` (detune free) receives the
/// starts.
inline SearchSpace spaceWithStartFromStep(SearchSpace free, const std::vector<DetuneKey>& keys)
{
    for (const DetuneKey& d : keys)
        if (d.isSet) setStart(free, "detune", d.key, d.after);
    return free;
}

/// A4 way 2 (S165): `detune` and δ together per key to the beating, then both fixed. Reading S165: a 7 × 7 grid
/// over both ranges (detune 0 to 6 or 7.5 cents, δ from the lower limit to 8 cents), then two rounds
/// alternating per coordinate `minimize1D` (5 grid points, golden section) in the interval ± one grid step around the
/// best point, in the second round ± a quarter; the start stays if it is no worse. The space must
/// have `detune` and δ fixed (`SearchOptions::detuneFixed`, `deltaFixed`).
inline DetuneStep stepDetuneDelta(const SearchTask& a, const std::vector<double>& x)
{
    const auto startTime = std::chrono::steady_clock::now();
    DetuneStep st;
    st.space = a.space;
    std::vector<int> isSet;
    std::vector<double> dLower, dUpper, pLower, pUpper;
    std::vector<lumi::measure::ToneStructure> target;
    for (const int t : a.keys)
    {
        DetuneKey d;
        d.key = t;
        d.previous = fixedValue(a.space, "detune", t).value_or(0.0);
        d.after = d.previous;
        d.deltaBefore = fixedValue(a.space, "delta", t).value_or(0.0);
        d.deltaAfter = d.deltaBefore;
        const auto z = a.structures.find(t);
        if (z != a.structures.end()) d.targetHz = beatingHz(z->second);
        if (lumi::core_models::hammer::courseAt(a.space.basis, t) < 2) d.reason = "eine Saite";
        else if (z == a.structures.end() || !beatsInTarget(z->second)) d.reason = "keine Schwebung im Ziel";
        else if (!fixedValue(a.space, "detune", t) || !fixedValue(a.space, "delta", t)) d.reason = "detune oder delta nicht fest";
        else
        {
            d.isSet = true;
            d.withDelta = true;
            isSet.push_back(t);
            dLower.push_back(0.0);
            dUpper.push_back(detuneUpperCent(t));
            pLower.push_back(0.01);  // the lower limit of A1
            pUpper.push_back(8.0);
            target.push_back(z->second);
        }
        st.keys.push_back(d);
    }
    if (isSet.empty())
    {
        st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
        return st;
    }
    const std::size_t n = isSet.size();
    const auto stringIndex = [&](const std::vector<double>& detune, const std::vector<double>& delta) {
        SearchSpace r = a.space;
        for (std::size_t i = 0; i < n; ++i)
        {
            setFixed(r, "detune", isSet[i], detune[i]);
            setFixed(r, "delta", isSet[i], delta[i]);
        }
        return stringFrom(r, x);
    };
    // per column a pair (detune, δ) per key; returns g per column and key
    const auto values = [&](const std::vector<std::vector<double>>& detune, const std::vector<std::vector<double>>& delta) {
        std::vector<lumi::core_models::hammer::HammerString> strings;
        for (std::size_t s = 0; s < detune.size(); ++s) strings.push_back(stringIndex(detune[s], delta[s]));
        const auto m = structuresOfModel(strings, isSet, a.structures);
        ++st.callCount;
        st.evaluations += static_cast<int>(strings.size() * n);
        std::vector<std::vector<double>> g(m.size(), std::vector<double>(n));
        for (std::size_t s = 0; s < m.size(); ++s)
            for (std::size_t i = 0; i < n; ++i) g[s][i] = beatingDistance(m[s][i], target[i]);
        return g;
    };
    std::vector<double> startD, startP;
    for (const DetuneKey& d : st.keys)
        if (d.isSet)
        {
            startD.push_back(d.previous);
            startP.push_back(d.deltaBefore);
        }

    // the 7 × 7 grid and the start in one call
    constexpr int kGrid = 7;
    std::vector<std::vector<double>> rd, rp;
    rd.push_back(startD);
    rp.push_back(startP);
    for (int u = 0; u < kGrid; ++u)
        for (int v = 0; v < kGrid; ++v)
        {
            rd.emplace_back(n);
            rp.emplace_back(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                rd.back()[i] = dLower[i] + (dUpper[i] - dLower[i]) * u / (kGrid - 1);
                rp.back()[i] = pLower[i] + (pUpper[i] - pLower[i]) * v / (kGrid - 1);
            }
        }
    const std::vector<std::vector<double>> gr = values(rd, rp);
    std::vector<double> gStart(n), bestD(n), bestP(n), bestG(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        gStart[i] = gr[0][i];
        std::size_t b = 1;
        for (std::size_t s = 2; s < gr.size(); ++s)
            if (gr[s][i] < gr[b][i]) b = s;
        bestD[i] = rd[b][i];
        bestP[i] = rp[b][i];
        bestG[i] = gr[b][i];
    }
    // two rounds per coordinate
    for (int round = 0; round < 2; ++round)
    {
        const double share = round == 0 ? 1.0 : 0.25;
        for (int coordinate = 0; coordinate < 2; ++coordinate)
        {
            std::vector<double> bottom(n), top(n);
            for (std::size_t i = 0; i < n; ++i)
            {
                const double step = share * (coordinate == 0 ? (dUpper[i] - dLower[i]) : (pUpper[i] - pLower[i])) / (kGrid - 1);
                const double center = coordinate == 0 ? bestD[i] : bestP[i];
                bottom[i] = std::max(coordinate == 0 ? dLower[i] : pLower[i], center - step);
                top[i] = std::min(coordinate == 0 ? dUpper[i] : pUpper[i], center + step);
            }
            const Target1DColumns g = [&](const std::vector<std::vector<double>>& columns) {
                std::vector<std::vector<double>> d, p;
                for (const std::vector<double>& s : columns)
                {
                    d.push_back(coordinate == 0 ? s : bestD);
                    p.push_back(coordinate == 0 ? bestP : s);
                }
                return values(d, p);
            };
            const std::vector<Minimum1D> m = minimize1D(bottom, top, g, 5, 0.01, 8);
            for (std::size_t i = 0; i < n; ++i)
                if (m[i].g < bestG[i])
                {
                    (coordinate == 0 ? bestD[i] : bestP[i]) = m[i].x;
                    bestG[i] = m[i].g;
                }
        }
    }
    std::size_t i = 0;
    for (DetuneKey& d : st.keys)
    {
        if (!d.isSet) continue;
        d.gBefore = gStart[i];
        if (bestG[i] < gStart[i])
        {
            d.after = bestD[i];
            d.deltaAfter = bestP[i];
        }
        d.gAfter = std::min(bestG[i], gStart[i]);
        setFixed(st.space, "detune", d.key, d.after);
        setFixed(st.space, "delta", d.key, d.deltaAfter);
        ++i;
    }
    // the frequencies at the start and at the result (for the report)
    {
        std::vector<double> nd, np;
        for (const DetuneKey& d : st.keys)
            if (d.isSet)
            {
                nd.push_back(d.after);
                np.push_back(d.deltaAfter);
            }
        const auto m = structuresOfModel({stringIndex(startD, startP), stringIndex(nd, np)}, isSet, a.structures);
        ++st.callCount;
        st.evaluations += static_cast<int>(2 * n);
        i = 0;
        for (DetuneKey& d : st.keys)
            if (d.isSet)
            {
                d.modelBeforeHz = beatingHz(m[0][i]);
                d.modelAfterHz = beatingHz(m[1][i]);
                ++i;
            }
    }
    st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - startTime).count();
    return st;
}

}  // namespace modeltest
