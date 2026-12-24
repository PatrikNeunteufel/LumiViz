/**
 * @file PluckTuning.cpp
 * @brief Tuning at the `pluckedString` core (derivation in the header of `PluckTuning.hpp`)
 */
#include "InstrumentMeasure/PluckTuning.hpp"

#include "InstrumentMeasure/Cancellation.hpp"
#include "InstrumentCore/Pool.hpp"
#include "InstrumentModels/pluck/PluckCore.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace lumi::measure
{

Tuner pluckTuner()
{
    using namespace core_models::pluck;
    return Tuner{std::string(kCoreName), [](const core_models::Factory&, const core_models::Values& values, const std::vector<std::string>& names) {
                       TunedValues out;
                       const auto asked = [&](std::string_view name) { return std::find(names.begin(), names.end(), std::string(name)) != names.end(); };
                       const PluckPerformance s = performanceFrom(values);
                       if (asked(kRoundTripTable))
                       {
                           RoundTripTableDesign e =
                               s.perString() ? designRoundTripPerString(s.stringSet)
                                           : designRoundTripPerKey(s.noteMin, s.noteMax, [&](int t) { return keyStringFrom(s, t); });
                           if (!s.perString() && s.hasPedals)
                               for (RoundTripEntry& u : designRoundTripPedals(s, s.noteMin, s.noteMax).entries) e.entries.push_back(std::move(u));
                           out.emplace_back(std::string(kRoundTripTable), roundTripTableList(e.entries));
                       }
                       if (asked(kFourFootTable))  // S304 (RG1 a): the strings of the 4', empty without the register
                           out.emplace_back(std::string(kFourFootTable),
                                            roundTripTableList(designRoundTripPerKey(s.noteMin, s.noteMax, [&](int t) { return fourFootFrom(s, t); }).entries));
                       return out;
                   }};
}

// ---------------------------------------------------------------- Algorithm version 2 (34k-7d-3, ZK1 a)

namespace
{
double secondsSince(std::chrono::steady_clock::time_point t0)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
}

/// Designs a string and appends the entry.
void designString(RoundTripTableDesign& e, const std::string& name, const core_models::pluck::KeyString& s, int key, int stringKey)
{
    checkCancel();
    const std::optional<roundtrip::TableKey> t = roundtrip::designPerKey(s.values, s.length);
    if (!t)
    {
        e.errorText.push_back(name);
        return;
    }
    core_models::pluck::RoundTripEntry u;
    u.key = key;
    u.stringKey = stringKey;
    u.filter.rate = t->filter.rate;  // SU1 a: the sample rate of the design
    u.filter.termOrder = t->filter.termOrder;
    u.filter.chain = t->filter.chain;
    u.filter.loss = t->filter.loss;
    e.entries.push_back(std::move(u));
    e.ratings.emplace_back(name, t->rating);
}
}  // namespace

RoundTripTableDesign designRoundTripPerKey(int from, int to, const std::function<std::optional<core_models::pluck::KeyString>(int)>& stringIndex)
{
    const auto t0 = std::chrono::steady_clock::now();
    RoundTripTableDesign e;
    for (int key = from; key <= to; ++key)
    {
        const std::optional<core_models::pluck::KeyString> s = stringIndex(key);
        if (s) designString(e, "T" + std::to_string(key), *s, key, -1);
    }
    e.seconds = secondsSince(t0);
    return e;
}

RoundTripTableDesign designRoundTripPedals(const core_models::pluck::PluckPerformance& performance, int from, int to)
{
    const auto t0 = std::chrono::steady_clock::now();
    RoundTripTableDesign e;
    for (const core_models::pluck::HarpString& h : core_models::pluck::pedalPositions(performance))
    {
        if (h.naturalNote < from || h.naturalNote > to) continue;
        if (const std::optional<core_models::pluck::KeyString> s = core_models::pluck::keyStringFrom(performance, h))
            designString(e, "String " + std::to_string(h.naturalNote) + (h.pedal < 0 ? " b" : " #"), *s, h.key(), h.naturalNote);
    }
    e.seconds = secondsSince(t0);
    return e;
}

RoundTripTableDesign designRoundTripPerString(const core_models::pluck::StringSet& set, int courseFrom, int courseTo)
{
    const auto t0 = std::chrono::steady_clock::now();
    RoundTripTableDesign e;
    const std::size_t from = static_cast<std::size_t>(std::max(0, courseFrom));
    const std::size_t to = courseTo < 0 ? set.courses.size() : std::min(set.courses.size(), static_cast<std::size_t>(courseTo) + 1);
    for (std::size_t c = from; c < to; ++c)
        for (std::size_t j = 0; j < set.courses[c].strings.size(); ++j)
        {
            const core_models::pluck::CourseString& z = set.courses[c].strings[j];
            const core_models::pluck::CourseString& first = set.courses[c].strings.front();
            if (j > 0 && z.octave == first.octave && z.values == first.values) continue;  // in unison: the table of the first
            checkCancel();
            const std::string name = "Chor " + std::to_string(c + 1) + "." + std::to_string(j + 1);
            const std::optional<roundtrip::TableString> t = roundtrip::designPerString(z.values, set.scaleLength, set.frets);
            if (!t)
            {
                e.errorText.push_back(name);
                continue;
            }
            core_models::pluck::RoundTripEntry u;
            u.course = static_cast<int>(c);
            u.string = static_cast<int>(j);
            u.table = static_cast<const core_models::roundtrip::StringTable&>(*t);
            u.table.frets = 0;  // come from the string set
            u.table.scaleLength = 0.0;
            e.entries.push_back(std::move(u));
            e.ratings.emplace_back(name + " frets", t->fretsRating);
            e.ratings.emplace_back(name + " half", t->halfRating);
            e.ratings.emplace_back(name + " eighth", t->eighthRating);
            e.ratings.emplace_back(name + " foreign", t->foreignRating);
        }
    e.seconds = secondsSince(t0);
    return e;
}

}  // namespace lumi::measure
