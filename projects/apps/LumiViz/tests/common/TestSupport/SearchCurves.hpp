/**
 ****************************************************************************************
 * @file   SearchCurves.hpp
 * @brief  7.5.9 (SM4 b): the curves of the search — nine quantities of the hammer string with one control point each at the
 *         measured keys, their limits and starting points (docs/audio/Spielweisen_Konzept.md §4.1; decisions Patrik
 *         S155/S157/S161: SQ2 a, ZF6 a, SP2 a, HU2 a (3), SG2 a, SG3 a)
 *
 * @details
 * The search works on the control points (`lumi::core::Curve::points`), not on deviations per key (SP2 a). Every curve
 * carries a control point at each of the 30 keys of *Salamander*: free at the keys where it has an effect (`detune`, `u
 * soft`, `u loudness` only in a course of two or more strings, `delta` only with one string), fixed at the default
 * value at the others — so the curve stays there as the default interpolates it (Claude's reading S162: the default at
 * the measured keys as fixed control points; between the measured keys the curve interpolates like any other). The
 * coordinate of the search is ln(value) for the times and `highDecay`, otherwise the value; the limits act by clamping
 * (`clamp`). Because the interpolation at the control point yields the control point itself, the control point of a key
 * affects only the tone of this key (the basis of the Jacobian per curve in 7.5.10). With `deltaInCourse` δ is free at
 * all keys (probe 7.5.11, S163: in the course δ is otherwise fixed at 0, and without δ, γ and h have no effect there —
 * for the tools only).
 *
 * 7.5.12 (V2 a): `SearchOptions` instead of the switch. A1: the search 7.5.12 frees δ at all keys, with the
 * lower limit 0.01 cents (reading S163: numerical distance from the degeneracy of both planes, not physics). A4: `detune`
 * is fixed (`detuneFixed`) — at the keys with a course of two or more strings at the start per SG3 a, which the step
 * before the search replaces per key (`setFixed`). A5: starting point 3 is the mirror image of 2; `bestPerKey`
 * assembles the best one per key from several runs. The default `SearchOptions{}` gives the search space of 7.5.9
 * bit-identically. ****************************************************************************************
 */

#pragma once

#include "InstrumentMeasure/GrandPianoMeasurement.hpp"
#include "InstrumentMeasure/StructureMeasurement.hpp"

#include "GrandPianoLayer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace modeltest
{

using CurveField = lumi::core_models::Curve lumi::core_models::hammer::HammerString::*;

/// `highDecay` after Bensa et al. 2003, eq. 37a/b, with the spread b1 × 0.5…3, b2 × 0.5…1.5 (SQ2 a); the
/// wavenumber π/L with the length from the default (assumption: the lengths of the C6 are missing).
inline std::pair<double, double> bensaBand(int midi, double lengthM)
{
    const double f0 = lumi::measure::keyFrequency(midi);
    const double b1 = std::max(1e-3, 4.4e-3 * f0 - 0.04);
    const double b2 = 1.0e-6 * f0 + 1e-5;
    const double xi2 = std::pow(std::numbers::pi / lengthM, 2.0);
    const auto hd = [&](double c1, double c2) { return (c1 * b1 + c2 * b2 * xi2) / (c1 * b1 + 100.0 * c2 * b2 * xi2); };
    return {hd(0.5, 1.5), hd(3.0, 0.5)};
}

/// A curve of the search: per free key limits and start (as a value), fixed at the other measured keys.
struct SearchCurve
{
    std::string name;
    CurveField field = nullptr;
    bool log = true;
    std::vector<int> keys;
    std::vector<double> bottom;
    std::vector<double> top;
    std::vector<double> start;
    std::vector<int> fixedKeys;
    std::vector<double> fixedValues;
    std::string origin;

    [[nodiscard]] lumi::core_models::Scale scale() const
    {
        return log ? lumi::core_models::Scale::Logarithmic : lumi::core_models::Scale::Linear;
    }
    [[nodiscard]] double coordinate(double value) const { return log ? std::log(value) : value; }
    [[nodiscard]] double value(double coordinate) const { return log ? std::exp(coordinate) : coordinate; }
    /// The width of the range of a free key in the coordinate (log: ln(oben/unten)).
    [[nodiscard]] double range(std::size_t i) const { return coordinate(top[i]) - coordinate(bottom[i]); }
};

/// All curves of the search; the parameters are stored curve after curve, per curve in the order of its keys.
struct SearchSpace
{
    lumi::core_models::hammer::HammerString basis;
    std::vector<SearchCurve> curves;

    [[nodiscard]] std::size_t number() const
    {
        std::size_t n = 0;
        for (const SearchCurve& k : curves) n += k.keys.size();
        return n;
    }
    /// The first parameter of the curve `k`.
    [[nodiscard]] std::size_t from(std::size_t k) const
    {
        std::size_t n = 0;
        for (std::size_t i = 0; i < k; ++i) n += curves[i].keys.size();
        return n;
    }
};

/// The beating of *Salamander* at a key in cents (SG3 a): the median over the partials k with beating of
/// 1200·log₂(1 + f_Hz / (k·f_Taste)); `std::nullopt` without beating. Median as in the whole measurement
/// (`detail::median`: for an even count the upper of the two middle values).
inline std::optional<double> beatingCentAt(const lumi::measure::ToneStructure& structure, int midi)
{
    std::vector<double> cent;
    for (std::size_t i = 0; i < structure.size(); ++i)
        if (structure[i].present && structure[i].isBeating && structure[i].beatingHz > 0.0)
        {
            const double k = static_cast<double>(i + 1);
            cent.push_back(1200.0 * std::log2(1.0 + structure[i].beatingHz / (k * lumi::measure::keyFrequency(midi))));
        }
    if (cent.empty()) return std::nullopt;
    return lumi::measure::detail::median(std::move(cent));
}

/// How the search space is built; the default is that of 7.5.9 (the search 7.5.12 uses `searchOptions7512()`).
struct SearchOptions
{
    bool deltaInCourse = false;     ///< δ also free at keys with two and three strings (probe 7.5.11, A1)
    double deltaLowerCent = 0.0;  ///< the lower limit of δ at every free key (A1: 0.01)
    bool detuneFixed = false;      ///< `detune` not free but fixed (A4)
    bool deltaFixed = false;       ///< δ fixed like `detune` (A4 way 2, S165: both set together)
    bool deltaStartLower = false; ///< δ starts at the lower limit instead of at the beating (A4 way 3, S165)
};

inline SearchOptions searchOptions7512()
{
    return {true, 0.01, true};
}

/// The range of `detune` at a key (table 7.5.9: up to 6 cents, from 90 on up to 7.5).
inline double detuneUpperCent(int key)
{
    return key < 90 ? 6.0 : 7.5;
}

/// The nine curves of the search at the `keys` (the measured ones of *Salamander*) around the string `basis` (the default),
/// limits and start per the table of the build order 7.5.9 §3.3 (SQ2 a, HU2 a (3), SG2 a, SG3 a), with the options
/// `options` (see file header). With `detuneFixed`, `detune` is fixed at all keys: in a course of two or more strings
/// at the start per SG3 a (clamped to the limits), otherwise at the default.
inline SearchSpace searchSpace(const lumi::core_models::hammer::HammerString& basis, const std::vector<int>& keys, const lumi::measure::Structures& structures,
                         const SearchOptions& options = {})
{
    using lumi::core_models::hammer::HammerString;
    using lumi::core_models::Scale;
    SearchSpace space;
    space.basis = basis;
    const auto log = [&basis](CurveField f, int t) { return lumi::core_models::valueAtNote(basis.*f, t, lumi::core_models::Scale::Logarithmic); };
    const auto lin = [&basis](CurveField f, int t) { return lumi::core_models::valueAtNote(basis.*f, t, lumi::core_models::Scale::Linear); };
    const auto beating = [&structures](int t) -> std::optional<double> {
        const auto it = structures.find(t);
        return it != structures.end() ? beatingCentAt(it->second, t) : std::nullopt;
    };
    // one curve: `free(t)` says whether the key is free; `limits(t)` returns lower limit, upper limit, start
    const auto curve = [&](std::string name, CurveField field, bool isLog, std::string origin, auto free, auto limits) {
        SearchCurve k;
        k.name = std::move(name);
        k.field = field;
        k.log = isLog;
        k.origin = std::move(origin);
        for (const int t : keys)
        {
            if (free(t))
            {
                const auto [u, o, s] = limits(t);
                k.keys.push_back(t);
                k.bottom.push_back(u);
                k.top.push_back(o);
                k.start.push_back(std::clamp(s, u, o));
            }
            else
            {
                k.fixedKeys.push_back(t);
                k.fixedValues.push_back(lumi::core_models::valueAtNote(basis.*field, t, k.scale()));
            }
        }
        space.curves.push_back(std::move(k));
    };
    using Limits = std::tuple<double, double, double>;
    const auto all = [](int) { return true; };
    const auto course2 = [&basis](int t) { return lumi::core_models::hammer::courseAt(basis, t) >= 2; };
    const auto deltaOpen = [&basis, &options](int t) { return options.deltaInCourse || lumi::core_models::hammer::courseAt(basis, t) == 1; };
    const auto deltaFree = [&](int t) { return !options.deltaFixed && deltaOpen(t); };
    const auto detuneFree = [&](int t) { return !options.detuneFixed && course2(t); };

    curve("decay", &HammerString::decayS, true, "ohne Quelle, Faktor 3", all, [&](int t) {
        const double s = log(&HammerString::decayS, t);
        return Limits{s / 3.0, 3.0 * s, s};
    });
    curve("lateDecay", &HammerString::decayLateS, true, "ohne Quelle, Faktor 3; nie kuerzer als decay", all, [&](int t) {
        const double s = log(&HammerString::decayLateS, t);
        return Limits{s / 3.0, 3.0 * s, s};
    });
    curve("highDecay", &HammerString::decayHigh, true, "Bensa 2003", all, [&](int t) {
        const auto [u, o] = bensaBand(t, log(&HammerString::stringLengthM, t));
        return Limits{u, o, log(&HammerString::decayHigh, t)};
    });
    const auto detuneLimits = [&](int t) {
        const std::optional<double> c = beating(t);
        return Limits{0.0, detuneUpperCent(t), c ? *c : lin(&HammerString::detuneCent, t)};
    };
    curve("detune", &HammerString::detuneCent, false, "Kirk, Cuenca, Plath; Start an der Schwebung (SG3 a)", detuneFree, detuneLimits);
    if (options.detuneFixed)
    {
        // A4: fixed at the start per SG3 a where the course has two or three strings
        SearchCurve& d = space.curves.back();
        d.origin = "fest (A4): Start nach SG3 a, je Taste an die Schwebung gesetzt";
        for (std::size_t i = 0; i < d.fixedKeys.size(); ++i)
            if (course2(d.fixedKeys[i]))
            {
                const auto [u, o, s] = detuneLimits(d.fixedKeys[i]);
                d.fixedValues[i] = std::clamp(s, u, o);
            }
    }
    for (const auto& [name, field] : {std::pair{"u leise", &HammerString::impulseSoft}, std::pair{"u laut", &HammerString::impulseLoud}})
        curve(name, field, false, "ohne Quelle, 0-1", course2, [&, field = field](int t) {
            const double v = lin(field, t);
            return Limits{0.0, 1.0, v > 0.0 ? v : 0.25};
        });
    curve("gamma", &HammerString::polarizationAngleDegrees, false, "ohne Quelle, 0-45 Grad (SG2 a), Start 30 (HU2 a (3))", all,
          [](int) { return Limits{0.0, 45.0, 30.0}; });
    const auto deltaLimits = [&](int t) {
        const double v = lin(&HammerString::polarizationCent, t);
        const std::optional<double> c = beating(t);
        return Limits{options.deltaLowerCent, 8.0, options.deltaStartLower ? options.deltaLowerCent : (v > 0.0 ? v : (c ? *c : 0.0))};
    };
    curve("delta", &HammerString::polarizationCent, false, "Tan 2017, Mori 2004; 0-8 Cent", deltaFree, deltaLimits);
    if (options.deltaFixed)
    {
        // A4 way 2: fixed at the start where δ would otherwise be free; the step sets it per key together with detune
        SearchCurve& d = space.curves.back();
        d.origin = "fest (A4 gemeinsam mit detune)";
        for (std::size_t i = 0; i < d.fixedKeys.size(); ++i)
            if (deltaOpen(d.fixedKeys[i]))
            {
                const auto [u, o, s] = deltaLimits(d.fixedKeys[i]);
                d.fixedValues[i] = std::clamp(s, u, o);
            }
    }
    curve("h", &HammerString::horizontalRatio, false, "0-1 (P7 a)", all,
          [&](int t) { return Limits{0.0, 1.0, lin(&HammerString::horizontalRatio, t)}; });
    return space;
}

/// Clamps the parameters to their limits.
inline std::vector<double> clamp(const SearchSpace& space, std::vector<double> x)
{
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            x[j] = std::clamp(x[j], k.coordinate(k.bottom[i]), k.coordinate(k.top[i]));
    return x;
}

/// Starting point 1 (the starts of the table), 2 (ZF6 a, SP2 a: log quantities × 1.6, linear ones + 0.25 of the range) or 3
/// (A5, reading S164: the mirror image of 2 — log ÷ 1.6, linear − 0.25 of the range), then clamped to the limits; as
/// coordinates.
inline std::vector<double> startPoint(const SearchSpace& space, int number)
{
    std::vector<double> x;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i)
        {
            double c = k.coordinate(k.start[i]);
            if (number == 2) c += k.log ? std::log(1.6) : 0.25 * (k.top[i] - k.bottom[i]);
            else if (number == 3) c -= k.log ? std::log(1.6) : 0.25 * (k.top[i] - k.bottom[i]);
            x.push_back(c);
        }
    return clamp(space, std::move(x));
}

/// The fixed value of the curve `name` at `key` (A4: `detune` per key after the step); false where the key is not
/// fixed there.
inline bool setFixed(SearchSpace& space, const std::string& name, int key, double value)
{
    for (SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.fixedKeys.size(); ++i)
                if (k.fixedKeys[i] == key)
                {
                    k.fixedValues[i] = value;
                    return true;
                }
    return false;
}

/// The start of the curve `name` at a free `key` (A4 way 1: detune starts at the result of A4), clamped to the limits;
/// false where the key is not free there.
inline bool setStart(SearchSpace& space, const std::string& name, int key, double value)
{
    for (SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.keys.size(); ++i)
                if (k.keys[i] == key)
                {
                    k.start[i] = std::clamp(value, k.bottom[i], k.top[i]);
                    return true;
                }
    return false;
}

/// The fixed value of the curve `name` at `key`, if it is fixed there.
inline std::optional<double> fixedValue(const SearchSpace& space, const std::string& name, int key)
{
    for (const SearchCurve& k : space.curves)
        if (k.name == name)
            for (std::size_t i = 0; i < k.fixedKeys.size(); ++i)
                if (k.fixedKeys[i] == key) return k.fixedValues[i];
    return std::nullopt;
}

/// The parameters of a key (indices in x) — one block of the search 7.5.12.
inline std::vector<std::size_t> parametersOfKey(const SearchSpace& space, int key)
{
    std::vector<std::size_t> p;
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j)
            if (k.keys[i] == key) p.push_back(j);
    return p;
}

/// A run of the search (A5): its space (with the fixed values per A4), its point and Σ r² per key.
struct SearchRun
{
    SearchSpace space;
    std::vector<double> x;
    std::vector<double> sumPerKey;  ///< in the order of `keys`
};

/// The best run assembled per key (A5): per key the one with the smallest sum (the earlier one in a tie),
/// its control points and its fixed values at this key. The runs share the same curves and keys.
struct BestPerKey
{
    SearchSpace space;
    std::vector<double> x;
    std::vector<std::size_t> origin;  ///< per key the index of the run
};

inline BestPerKey bestPerKey(const std::vector<SearchRun>& runs, const std::vector<int>& keys)
{
    BestPerKey b;
    b.space = runs.front().space;
    b.x = runs.front().x;
    for (std::size_t t = 0; t < keys.size(); ++t)
    {
        std::size_t best = 0;
        for (std::size_t l = 1; l < runs.size(); ++l)
            if (runs[l].sumPerKey[t] < runs[best].sumPerKey[t]) best = l;
        b.origin.push_back(best);
        for (const std::size_t j : parametersOfKey(b.space, keys[t])) b.x[j] = runs[best].x[j];
        for (std::size_t k = 0; k < b.space.curves.size(); ++k)
        {
            SearchCurve& target = b.space.curves[k];
            const SearchCurve& from = runs[best].space.curves[k];
            for (std::size_t i = 0; i < target.fixedKeys.size(); ++i)
                if (target.fixedKeys[i] == keys[t]) target.fixedValues[i] = from.fixedValues[i];
        }
    }
    return b;
}

/// The string with the parameters `x` (coordinates; clamped to the limits): per curve control points at all measured
/// keys, without deviations; the late stage never shorter than the early one (the string reads shorter as *Decay*).
inline lumi::core_models::hammer::HammerString stringFrom(const SearchSpace& space, const std::vector<double>& x)
{
    lumi::core_models::hammer::HammerString stringIndex = space.basis;
    const std::vector<double> xs = clamp(space, x);
    std::size_t j = 0;
    for (const SearchCurve& k : space.curves)
    {
        std::vector<lumi::core_models::NoteValue> points;
        for (std::size_t i = 0; i < k.keys.size(); ++i, ++j) points.push_back({k.keys[i], k.value(xs[j])});
        for (std::size_t i = 0; i < k.fixedKeys.size(); ++i) points.push_back({k.fixedKeys[i], k.fixedValues[i]});
        std::sort(points.begin(), points.end(), [](const lumi::core_models::NoteValue& a, const lumi::core_models::NoteValue& b) { return a.note < b.note; });
        lumi::core_models::Curve& target = stringIndex.*k.field;
        target.points = std::move(points);
        target.deviations.clear();
    }
    for (lumi::core_models::NoteValue& p : stringIndex.decayLateS.points)
        p.value = std::max(p.value, lumi::core_models::valueAtNote(stringIndex.decayS, p.note, lumi::core_models::Scale::Logarithmic));
    return stringIndex;
}

}  // namespace modeltest
