/**
 * @file ParameterTable.cpp
 * @brief InstrumentCore: table and values of a core (IK2-4 a, IK2-9, IK2-11 a)
 */
#include "InstrumentCore/ParameterTable.hpp"

#include "InstrumentCore/Checksum.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace lumi::core_models
{

namespace
{

template <typename T>
const T& read(const Values& values, std::string_view name, const char* kind)
{
    const Value* w = values.find(name);
    if (w == nullptr) throw std::out_of_range("value missing: " + std::string(name));
    const T* t = std::get_if<T>(w);
    if (t == nullptr) throw std::out_of_range("value " + std::string(name) + " is not a " + kind);
    return *t;
}

ValueKind kindOf(const Value& w)
{
    switch (w.index())
    {
    case 0: return ValueKind::Number;
    case 1: return ValueKind::Integer;
    case 2: return ValueKind::Switch;
    case 3: return ValueKind::Choice;
    case 4: return ValueKind::Curve;
    default: return ValueKind::List;
    }
}

const char* kindName(ValueKind kind)
{
    switch (kind)
    {
    case ValueKind::Number: return "number";
    case ValueKind::Integer: return "integer";
    case ValueKind::Switch: return "switch";
    case ValueKind::Choice: return "choice";
    case ValueKind::Curve: return "curve";
    case ValueKind::List: return "list";
    }
    return "?";
}

bool renderingFits(ValueKind kind, Rendering d)
{
    switch (kind)
    {
    case ValueKind::Number: return d == Rendering::Control;
    case ValueKind::Integer: return d == Rendering::Control || d == Rendering::Selection;
    case ValueKind::Switch: return d == Rendering::CheckBox;
    case ValueKind::Choice: return d == Rendering::Selection;
    case ValueKind::Curve: return d == Rendering::Curve;
    case ValueKind::List: return d == Rendering::Dialog;
    }
    return false;
}

std::string hexOf(double x)
{
    char text[24];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(std::bit_cast<std::uint64_t>(x)));
    return text;
}

void checkSpecs(const std::vector<ParameterSpec>& specs, const std::vector<std::string>* groups,
                   const std::string& where, int noteMin, int noteMax, std::vector<std::string>& errors)
{
    for (std::size_t i = 0; i < specs.size(); ++i)
    {
        const ParameterSpec& a = specs[i];
        const std::string place = where + (a.name.empty() ? "#" + std::to_string(i) : a.name);
        if (a.name.empty()) errors.push_back(place + ": name empty");
        for (std::size_t j = 0; j < i; ++j)
            if (specs[j].name == a.name)
            {
                errors.push_back(place + ": name twice");
                break;
            }
        if (groups != nullptr && std::find(groups->begin(), groups->end(), a.group) == groups->end())
            errors.push_back(place + ": group not listed: " + a.group);
        if (!renderingFits(a.kind, a.rendering)) errors.push_back(place + ": display does not fit the kind");
        if (kindOf(a.defaultValue) != a.kind)
        {
            errors.push_back(place + std::string(": default is not a ") + kindName(a.kind));
            continue;
        }
        const bool withLimits = a.kind == ValueKind::Number || a.kind == ValueKind::Integer || a.kind == ValueKind::Curve;
        if (withLimits && !(a.from <= a.to)) errors.push_back(place + ": bounds reversed");
        if (a.kind == ValueKind::Number)
        {
            const double v = std::get<double>(a.defaultValue);
            if (!(v >= a.from && v <= a.to)) errors.push_back(place + ": default outside bounds");
        }
        if (a.kind == ValueKind::Integer)
        {
            const auto v = static_cast<double>(std::get<std::int64_t>(a.defaultValue));
            if (!(v >= a.from && v <= a.to)) errors.push_back(place + ": default outside bounds");
        }
        if (a.kind == ValueKind::Choice)
        {
            if (a.choices.empty()) errors.push_back(place + ": no choices");
            const std::string& v = std::get<std::string>(a.defaultValue);
            if (std::find(a.choices.begin(), a.choices.end(), v) == a.choices.end())
                errors.push_back(place + ": default not among the choices");
        }
        if (a.kind == ValueKind::Curve)
        {
            const Curve& k = std::get<Curve>(a.defaultValue);
            if (k.points.empty() && !a.tuned) errors.push_back(place + ": default curve empty");
            for (const NoteValue& p : k.points)
            {
                if (p.note < noteMin || p.note > noteMax) errors.push_back(place + ": default point outside the keys");
                if (!(p.value >= a.from && p.value <= a.to)) errors.push_back(place + ": default point outside bounds");
            }
            if (a.scale == Scale::Logarithmic && !(a.from > 0.0)) errors.push_back(place + ": logarithmic needs bounds above 0");
        }
        if (a.kind == ValueKind::List)
        {
            if (a.fields.empty()) errors.push_back(place + ": list without fields");
            if (a.entriesMin > a.entriesMax) errors.push_back(place + ": list bounds reversed");
            const List& l = std::get<List>(a.defaultValue);
            // 0.8.0 (ZK1 a): a tuned list may have an empty default, like a tuned curve
            if (!(a.tuned && l.entries.empty()) && (l.entries.size() < a.entriesMin || l.entries.size() > a.entriesMax))
                errors.push_back(place + ": default list size outside bounds");
            checkSpecs(a.fields, nullptr, place + ".", noteMin, noteMax, errors);
            for (const ParameterSpec& f : a.fields)
                if (f.tuned || !f.dependsOn.empty()) errors.push_back(place + "." + f.name + ": tuning inside a list");
        }
        if (a.tuned && a.kind != ValueKind::Curve && a.kind != ValueKind::List)
            errors.push_back(place + ": a tuned value must be a curve or a list");
        if (!a.tuned && !a.dependsOn.empty()) errors.push_back(place + ": dependencies without tuning");
    }
}

/// `withSources`: the values of an instrument (QM1 a); on the entries of a list, sources are dropped.
std::vector<std::string> sanitizeSpecs(const std::vector<ParameterSpec>& specs, int noteMin, int noteMax, const std::string& where,
                                       Values& values, bool withSources)
{
    std::vector<std::string> errors;
    for (const auto& [name, value] : values.fields)
    {
        const bool known = std::any_of(specs.begin(), specs.end(), [&](const ParameterSpec& a) { return a.name == name; });
        if (!known) errors.push_back(where + name + ": unknown");
    }
    Values sanitized;
    sanitized.tunedFrom = values.tunedFrom;
    for (const ParameterSpec& a : specs)
    {
        if (withSources && a.kind != ValueKind::Curve)
        {
            // QM1 a: the sources of the value; if they are missing, those of the spec
            const std::vector<std::string>* q = values.sourcesOf(a.name);
            sanitized.sources.emplace_back(a.name, q != nullptr ? *q : a.sources);
        }
        const std::string place = where + a.name;
        Value* w = values.find(a.name);
        if (w == nullptr)
        {
            errors.push_back(place + ": missing");
            continue;
        }
        // a value with an error stays as it is (reported, not discarded)
        if (kindOf(*w) != a.kind)
        {
            errors.push_back(place + std::string(": is not a ") + kindName(a.kind));
            sanitized.fields.emplace_back(a.name, std::move(*w));
            continue;
        }
        switch (a.kind)
        {
        case ValueKind::Number:
        {
            double& v = std::get<double>(*w);
            if (!std::isfinite(v))
                errors.push_back(place + ": not finite");
            else
                v = std::clamp(v, a.from, a.to);
            break;
        }
        case ValueKind::Integer:
        {
            auto& v = std::get<std::int64_t>(*w);
            v = std::clamp(v, static_cast<std::int64_t>(std::ceil(a.from)), static_cast<std::int64_t>(std::floor(a.to)));
            break;
        }
        case ValueKind::Switch: break;
        case ValueKind::Choice:
            if (std::find(a.choices.begin(), a.choices.end(), std::get<std::string>(*w)) == a.choices.end())
                errors.push_back(place + ": unknown choice " + std::get<std::string>(*w));
            break;
        case ValueKind::Curve:
        {
            Curve& k = std::get<Curve>(*w);
            if (a.tuned)
            {
                // a tuned curve gets no fallback (IK2-11 a)
                sanitizeCurve(k, a.from, a.to, Curve{}, noteMin, noteMax);
                if (k.points.empty()) errors.push_back(place + ": tuned value empty");
            }
            else
                sanitizeCurve(k, a.from, a.to, std::get<Curve>(a.defaultValue), noteMin, noteMax);
            break;
        }
        case ValueKind::List:
        {
            List& l = std::get<List>(*w);
            if (a.tuned && l.entries.empty() && a.entriesMin > 0)  // S304: with `entriesMin` 0 it may stay empty
                errors.push_back(place + ": tuned value empty");  // IK2-11 a, like the tuned curve (0.8.0, ZK1 a)
            else if (l.entries.size() < a.entriesMin || l.entries.size() > a.entriesMax)
                errors.push_back(place + ": " + std::to_string(l.entries.size()) + " entries, allowed " + std::to_string(a.entriesMin) +
                                 " ... " + std::to_string(a.entriesMax));
            for (std::size_t i = 0; i < l.entries.size(); ++i)
            {
                const std::vector<std::string> f =
                    sanitizeSpecs(a.fields, noteMin, noteMax, place + "[" + std::to_string(i) + "].", l.entries[i], false);
                errors.insert(errors.end(), f.begin(), f.end());
            }
            break;
        }
        }
        sanitized.fields.emplace_back(a.name, std::move(*w));
    }
    values = std::move(sanitized);
    return errors;
}

}  // namespace

bool List::operator==(const List& o) const
{
    return entries == o.entries;
}

const Value* Values::find(std::string_view name) const
{
    for (const auto& [n, w] : fields)
        if (n == name) return &w;
    return nullptr;
}

Value* Values::find(std::string_view name)
{
    for (auto& [n, w] : fields)
        if (n == name) return &w;
    return nullptr;
}

void Values::set(std::string name, Value value)
{
    if (Value* w = find(name))
        *w = std::move(value);
    else
        fields.emplace_back(std::move(name), std::move(value));
}

double Values::number(std::string_view name) const { return read<double>(*this, name, "number"); }
std::int64_t Values::integer(std::string_view name) const { return read<std::int64_t>(*this, name, "integer"); }
bool Values::switchValue(std::string_view name) const { return read<bool>(*this, name, "switch"); }
const std::string& Values::choice(std::string_view name) const { return read<std::string>(*this, name, "choice"); }
const Curve& Values::curve(std::string_view name) const { return read<Curve>(*this, name, "curve"); }
const List& Values::list(std::string_view name) const { return read<List>(*this, name, "list"); }

std::string Values::fingerprintOf(std::string_view tuned) const
{
    for (const auto& [n, a] : tunedFrom)
        if (n == tuned) return a;
    return {};
}

void Values::rememberFingerprint(std::string tuned, std::string fingerprint)
{
    for (auto& [n, a] : tunedFrom)
        if (n == tuned)
        {
            a = std::move(fingerprint);
            return;
        }
    tunedFrom.emplace_back(std::move(tuned), std::move(fingerprint));
}

const std::vector<std::string>* Values::sourcesOf(std::string_view name) const
{
    for (const auto& [n, q] : sources)
        if (n == name) return &q;
    return nullptr;
}

void Values::setSources(std::string name, std::vector<std::string> sourceKeys)
{
    for (auto& [n, q] : sources)
        if (n == name)
        {
            q = std::move(sourceKeys);
            return;
        }
    sources.emplace_back(std::move(name), std::move(sourceKeys));
}

bool Values::operator==(const Values& o) const
{
    return fields == o.fields && tunedFrom == o.tunedFrom;  // QM1 a: the sources do not count
}

Rendering renderingFor(ValueKind kind)
{
    switch (kind)
    {
    case ValueKind::Number:
    case ValueKind::Integer: return Rendering::Control;
    case ValueKind::Switch: return Rendering::CheckBox;
    case ValueKind::Choice: return Rendering::Selection;
    case ValueKind::Curve: return Rendering::Curve;
    case ValueKind::List: return Rendering::Dialog;
    }
    return Rendering::Control;
}

const ParameterSpec* findSpec(const ParameterTable& table, std::string_view name)
{
    for (const ParameterSpec& a : table.values)
        if (a.name == name) return &a;
    return nullptr;
}

std::vector<std::string> checkTable(const ParameterTable& table)
{
    std::vector<std::string> errors;
    if (table.core.empty()) errors.push_back("core name empty");
    if (table.noteMin < kNoteMin || table.noteMax > kNoteMax || table.noteMin > table.noteMax) errors.push_back("key range invalid");
    for (std::size_t i = 0; i < table.groups.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (table.groups[i] == table.groups[j]) errors.push_back("group twice: " + table.groups[i]);
    checkSpecs(table.values, &table.groups, "", table.noteMin, table.noteMax, errors);
    if (!table.referenceValue.empty())
    {
        const ParameterSpec* b = findSpec(table, table.referenceValue);
        if (b == nullptr || b->kind != ValueKind::Number || b->tuned) errors.push_back("reference is not a number of the table: " + table.referenceValue);
        if (table.referenceRounds < 1) errors.push_back("reference rounds below 1");
    }
    // KS1 a: the range per instrument — both names or none, each an integer, defaults within the range of the table
    if (table.keyRangeFrom.empty() != table.keyRangeTo.empty())
        errors.push_back("key range of the instrument needs both names");
    else if (!table.keyRangeFrom.empty())
    {
        std::int64_t keyRange[2] = {0, 0};
        bool good = true;
        for (int i = 0; i < 2; ++i)
        {
            const std::string& name = i == 0 ? table.keyRangeFrom : table.keyRangeTo;
            const ParameterSpec* b = findSpec(table, name);
            if (b == nullptr || b->kind != ValueKind::Integer || b->tuned || !std::holds_alternative<std::int64_t>(b->defaultValue))
            {
                errors.push_back("key range of the instrument is not an integer of the table: " + name);
                good = false;
                continue;
            }
            keyRange[i] = std::get<std::int64_t>(b->defaultValue);
            if (keyRange[i] < table.noteMin || keyRange[i] > table.noteMax)
            {
                errors.push_back("key range of the instrument outside the keys: " + name);
                good = false;
            }
        }
        if (good && keyRange[0] > keyRange[1]) errors.push_back("key range of the instrument reversed");
    }
    // KS2 a: a dependency is an untuned value or a tuned one that comes before the value
    for (std::size_t i = 0; i < table.values.size(); ++i)
    {
        const ParameterSpec& a = table.values[i];
        for (const std::string& from : a.dependsOn)
        {
            const auto it = std::find_if(table.values.begin(), table.values.end(), [&](const ParameterSpec& b) { return b.name == from; });
            if (it == table.values.end())
                errors.push_back(a.name + ": dependency unknown: " + from);
            else if (it->tuned && static_cast<std::size_t>(it - table.values.begin()) >= i)
                errors.push_back(a.name + ": dependency is tuned and not before it: " + from);
        }
    }
    return errors;
}

std::pair<int, int> keyRangeOf(const ParameterTable& table, const Values& values)
{
    const std::pair<int, int> whole{table.noteMin, table.noteMax};
    if (table.keyRangeFrom.empty() || table.keyRangeTo.empty()) return whole;
    const Value* from = values.find(table.keyRangeFrom);
    const Value* to = values.find(table.keyRangeTo);
    if (from == nullptr || to == nullptr || !std::holds_alternative<std::int64_t>(*from) || !std::holds_alternative<std::int64_t>(*to)) return whole;
    const auto clamp = [&](std::int64_t n) { return static_cast<int>(std::clamp<std::int64_t>(n, table.noteMin, table.noteMax)); };
    const int a = clamp(std::get<std::int64_t>(*from));
    const int b = clamp(std::get<std::int64_t>(*to));
    if (a > b) return whole;
    return {a, b};
}

Values defaults(const ParameterTable& table)
{
    Values values;
    for (const ParameterSpec& a : table.values)
    {
        values.fields.emplace_back(a.name, a.defaultValue);
        if (a.kind != ValueKind::Curve) values.sources.emplace_back(a.name, a.sources);  // QM1 a
    }
    return values;
}

std::vector<std::string> sanitizeValues(const ParameterTable& table, Values& values)
{
    // KS1 a: the curves are sanitized against the range of the instrument; if it is reversed, an error and that of the
    // table
    std::vector<std::string> errors;
    if (!table.keyRangeFrom.empty() && !table.keyRangeTo.empty())
    {
        const Value* from = values.find(table.keyRangeFrom);
        const Value* to = values.find(table.keyRangeTo);
        if (from != nullptr && to != nullptr && std::holds_alternative<std::int64_t>(*from) && std::holds_alternative<std::int64_t>(*to) &&
            std::clamp<std::int64_t>(std::get<std::int64_t>(*from), table.noteMin, table.noteMax) >
                std::clamp<std::int64_t>(std::get<std::int64_t>(*to), table.noteMin, table.noteMax))
            errors.push_back(table.keyRangeFrom + ", " + table.keyRangeTo + ": key range reversed");
    }
    // KL4-1 a (S181): the curves only to the range of the table — the range of the instrument moves no nodes
    // (otherwise a smaller range would change the sound of the keys within it); it limits playing, reference probe and view
    std::vector<std::string> f = sanitizeSpecs(table.values, table.noteMin, table.noteMax, "", values, true);
    errors.insert(errors.end(), f.begin(), f.end());
    return errors;
}

std::string valueAsText(const Value& value)
{
    struct Writer
    {
        std::string operator()(double x) const { return "d" + hexOf(x); }
        std::string operator()(std::int64_t x) const { return "i" + std::to_string(x); }
        std::string operator()(bool x) const { return x ? "b1" : "b0"; }
        std::string operator()(const std::string& x) const { return "s" + std::to_string(x.size()) + ":" + x; }
        std::string operator()(const Curve& k) const
        {
            std::string t = "k" + std::to_string(k.points.size());
            for (const NoteValue& p : k.points) t += " " + std::to_string(p.note) + "=" + hexOf(p.value);
            t += " a" + std::to_string(k.deviations.size());
            for (const NoteValue& p : k.deviations) t += " " + std::to_string(p.note) + "=" + hexOf(p.value);
            return t;
        }
        std::string operator()(const List& l) const
        {
            std::string t = "l" + std::to_string(l.entries.size()) + "[";
            for (const Values& e : l.entries)
            {
                t += "{";
                for (const auto& [n, w] : e.fields) t += n + ":" + std::visit(*this, w) + ";";
                t += "}";
            }
            return t + "]";
        }
    };
    return std::visit(Writer{}, value);
}

std::string inputsFingerprint(const ParameterTable& table, const Values& values, std::string_view tuned)
{
    const ParameterSpec* target = findSpec(table, tuned);
    if (target == nullptr || !target->tuned) return {};
    Sha256 sha;
    sha.add("core " + table.core + "\nfassung " + std::to_string(table.algorithmVersion) + "\n");
    bool beforeTarget = true;  // KS2 a: tuned values count if they come before the target
    for (const ParameterSpec& a : table.values)
    {
        if (&a == target) beforeTarget = false;
        if (a.tuned && !beforeTarget) continue;
        if (!a.inFingerprint) continue;  // 34m-10d-1: random values take no part in tuning
        if (target->dependsOn.empty() && a.name == table.referenceValue) continue;  // 34f-3: the reference depends on what is
                                                                                    // tuned
        if (!target->dependsOn.empty() &&
            std::find(target->dependsOn.begin(), target->dependsOn.end(), a.name) == target->dependsOn.end())
            continue;
        const Value* w = values.find(a.name);
        sha.add(a.name + " " + (w != nullptr ? valueAsText(*w) : std::string("-")) + "\n");
    }
    return sha.finish();
}

std::vector<std::string> staleTunedValues(const ParameterTable& table, const Values& values)
{
    std::vector<std::string> old;
    for (const ParameterSpec& a : table.values)
        if (a.tuned && values.fingerprintOf(a.name) != inputsFingerprint(table, values, a.name)) old.push_back(a.name);
    return old;
}

bool isUnmeasured(const ParameterTable& table, const Values& values)
{
    for (const ParameterSpec& a : table.values)
    {
        if (!a.definesSound) continue;
        if (a.kind == ValueKind::Curve)
        {
            const Value* w = values.find(a.name);
            const Curve* k = w != nullptr ? std::get_if<Curve>(w) : nullptr;
            if (k == nullptr || k->evidenceLevel != EvidenceLevel::Measured) return true;
        }
        else if (a.evidenceLevel != EvidenceLevel::Measured)
            return true;
    }
    return false;
}

std::string_view evidenceLevelName(EvidenceLevel evidenceLevel)
{
    switch (evidenceLevel)
    {
    case EvidenceLevel::Source: return "source";
    case EvidenceLevel::Calculation: return "computed";
    case EvidenceLevel::Measured: return "measured";
    case EvidenceLevel::Open: return "open";
    }
    return "open";
}

bool evidenceLevelFromName(std::string_view name, EvidenceLevel& evidenceLevel)
{
    for (const EvidenceLevel b : {EvidenceLevel::Source, EvidenceLevel::Calculation, EvidenceLevel::Measured, EvidenceLevel::Open})
        if (evidenceLevelName(b) == name)
        {
            evidenceLevel = b;
            return true;
        }
    return false;
}

}  // namespace lumi::core_models
