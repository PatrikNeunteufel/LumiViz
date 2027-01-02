/**
 * @file TableTools.hpp
 * @brief What the tables of the cores `reedPipe` and `jetPipe` share: a value of a struct as a value of the table, lists, bore and fingerings;
 *        internal to the library (from `ReedPipeCore.cpp`, 38-7c)
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentModels/woodwind/Bores.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace lumi::core_models::woodwind::table
{

inline constexpr int kKeyRangeMin = 21;   // A0
inline constexpr int kKeyRangeMax = 108;  // C8

inline ParameterSpec spec(std::string_view name, std::string_view title, std::string_view group, ValueKind kind, std::string_view unit = {}, double from = 0.0,
                   double to = 1.0)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(title);
    a.group = std::string(group);
    a.kind = kind;
    a.rendering = renderingFor(kind);
    a.unit = std::string(unit);
    a.from = from;
    a.to = to;
    a.evidenceLevel = EvidenceLevel::Open;
    a.sources = {"lumiviz"};
    return a;
}

/// A value of S in the table: spec, reading, setting.
template <typename S>
struct Field
{
    ParameterSpec spec;
    std::function<Value(const S&)> read;
    std::function<void(S&, const Value&)> set;
};

/// `at` gives the field for a changeable S.
template <typename S, typename T>
Field<S> field(ParameterSpec a, std::function<T&(S&)> at)
{
    using Stored = std::conditional_t<std::is_same_v<T, bool>, bool, std::conditional_t<std::is_integral_v<T>, std::int64_t, T>>;
    return {std::move(a), [at](const S& s) { return Value{static_cast<Stored>(at(const_cast<S&>(s)))}; },  // read only
            [at](S& s, const Value& w) {
                if (const auto* x = std::get_if<Stored>(&w)) at(s) = static_cast<T>(*x);
            }};
}
template <typename S>
Field<S> number(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to, double S::* m)
{
    return field<S, double>(spec(name, title, group, ValueKind::Number, unit, from, to), [m](S& s) -> double& { return s.*m; });
}
template <typename S>
Field<S> integer(std::string_view name, std::string_view title, std::string_view group, std::string_view unit, double from, double to, int S::* m)
{
    return field<S, int>(spec(name, title, group, ValueKind::Integer, unit, from, to), [m](S& s) -> int& { return s.*m; });
}
[[nodiscard]] const std::vector<Field<Section>>& sectionFields();
[[nodiscard]] const std::vector<Field<ToneHole>>& holeFields();

/// An entry of the list `fingerings`; bit k of `open` is hole k; `halfRadiusM` only at the flutes.
struct FingeringRow
{
    int key = 60, resonance = 1, open = 0, half = -1;
    double halfRadiusM = 0.0;
};

[[nodiscard]] std::vector<FingeringRow> rowsOf(const std::vector<Fingering>& fingerings);
/// Holes that the instrument does not have are dropped, of a key named twice the first fingering holds.
[[nodiscard]] std::vector<Fingering> fingeringsOf(const std::vector<FingeringRow>& rows, int holes);

template <typename E>
List listFrom(const std::vector<E>& entries, const std::vector<Field<E>>& entryFields)
{
    List l;
    for (const E& x : entries)
    {
        Values e;
        for (const Field<E>& f : entryFields) e.fields.emplace_back(f.spec.name, f.read(x));
        l.entries.push_back(std::move(e));
    }
    return l;
}

template <typename E>
std::vector<E> entriesFrom(const Value& w, const std::vector<Field<E>>& entryFields)
{
    std::vector<E> v;
    if (const List* l = std::get_if<List>(&w))
        for (const Values& e : l->entries)
        {
            E x{};
            for (const Field<E>& f : entryFields)
                if (const Value* y = e.find(f.spec.name)) f.set(x, *y);
            v.push_back(x);
        }
    return v;
}

template <typename E>
ParameterSpec list(std::string_view name, std::string_view title, std::string_view group, const std::vector<Field<E>>& entryFields, std::size_t min,
                   std::size_t max, const std::vector<E>& entries)
{
    ParameterSpec l = spec(name, title, group, ValueKind::List);
    for (const Field<E>& f : entryFields)
    {
        ParameterSpec e = f.spec;
        e.defaultValue = f.read(E{});
        l.fields.push_back(std::move(e));
    }
    l.entriesMin = min;
    l.entriesMax = max;
    l.defaultValue = listFrom(entries, entryFields);
    return l;
}

}  // namespace lumi::core_models::woodwind::table
