/**
 * @file RoundTripTable.cpp
 * @brief InstrumentModels, core `pluckedString`: the table of the round-trip filter as a list (see header of
 *        `RoundTripTable.hpp`)
 */
#include "InstrumentModels/pluck/RoundTripTable.hpp"

#include <algorithm>
#include <cstdint>
#include <numbers>
#include <string>
#include <tuple>

namespace lumi::core_models::pluck
{

namespace
{

ParameterSpec spec(std::string_view name, std::string_view title, ValueKind kind, Value defaultValue, double from = 0.0, double to = 1.0)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(title);
    a.kind = kind;
    a.rendering = renderingFor(kind);
    a.from = from;
    a.to = to;
    a.defaultValue = std::move(defaultValue);
    a.evidenceLevel = EvidenceLevel::Calculation;
    a.sources = {"lumiviz"};
    return a;
}

ParameterSpec list(std::string_view name, std::string_view title, std::vector<ParameterSpec> fields, std::size_t max)
{
    ParameterSpec a = spec(name, title, ValueKind::List, List{});
    a.fields = std::move(fields);
    a.entriesMax = max;
    return a;
}

/// A number sequence: a list of entries with the field `value`.
ParameterSpec numbers(std::string_view name, std::string_view title)
{
    return list(name, title, {spec("value", "Value", ValueKind::Number, 0.0, -1e12, 1e12)}, 256);
}

List listOf(const std::vector<double>& v)
{
    List l;
    for (const double x : v)
    {
        Values e;
        e.set("value", x);
        l.entries.push_back(std::move(e));
    }
    return l;
}

std::vector<double> sequenceOf(const Values& w, std::string_view name)
{
    std::vector<double> v;
    if (const Value* x = w.find(name))
        if (const List* l = std::get_if<List>(x))
            for (const Values& e : l->entries) v.push_back(e.number("value"));
    return v;
}

const List* listIn(const Values& w, std::string_view name)
{
    const Value* x = w.find(name);
    return x != nullptr ? std::get_if<List>(x) : nullptr;
}

int whole(const Values& w, std::string_view name, int fallback)
{
    if (const Value* x = w.find(name))
        if (const auto* g = std::get_if<std::int64_t>(x)) return static_cast<int>(*g);
    return fallback;
}

}  // namespace

ParameterSpec roundTripTableSpec()
{
    constexpr double kPi = std::numbers::pi;
    std::vector<ParameterSpec> f;
    f.push_back(spec("key", "Key", ValueKind::Integer, std::int64_t{-1}, -1, 127));
    f.push_back(spec("stringKey", "Key of the string (harp pedals)", ValueKind::Integer, std::int64_t{-1}, -1, 127));
    f.push_back(spec("course", "Course", ValueKind::Integer, std::int64_t{-1}, -1, 63));
    f.push_back(spec("string", "String in the course", ValueKind::Integer, std::int64_t{0}, 0, 7));
    f.push_back(spec("rate", "Rate the entry is designed for", ValueKind::Integer, std::int64_t{48000}, 8000, 384000));
    f.push_back(spec("order", "Order of the fractional delay", ValueKind::Integer, std::int64_t{5}, 1, 9));
    f.push_back(spec("degree", "Degree of the series", ValueKind::Integer, std::int64_t{3}, 0, 9));
    f.push_back(list("biquads", "Biquads",
                      {spec("radius", "Pole radius", ValueKind::Number, 0.5, 0.0, 1.0), spec("angle", "Pole angle", ValueKind::Number, 1.0, 0.0, kPi)},
                      256));
    f.push_back(list("series", "Series per biquad", {numbers("radius", "logit(r / 0.99)"), numbers("angle", "logit(θ / π)")}, 256));
    f.push_back(spec("lossGain", "Gain of the loss filter", ValueKind::Number, 1.0, 0.0, 1e6));
    f.push_back(list("lossSections", "Sections of the loss filter",
                      {spec("b1", "b1", ValueKind::Number, 0.0, -2.0, 2.0), spec("b2", "b2", ValueKind::Number, 0.0, -1.0, 1.0),
                       spec("a1", "a1", ValueKind::Number, 0.0, -2.0, 2.0), spec("a2", "a2", ValueKind::Number, 0.0, -1.0, 1.0)},
                      16));
    f.push_back(numbers("lossGainSeries", "Series of the gain of the loss filter (ln)"));
    f.push_back(list("lossSeries", "Series per section of the loss filter",
                      {numbers("zeroP", "Zeros: p"), numbers("zeroQ", "Zeros: q"), numbers("poleP", "Poles: p"), numbers("poleQ", "Poles: q")}, 16));
    ParameterSpec t = list(kRoundTripTable, "Loop filter table", std::move(f), 512);
    t.entriesMin = 1;
    t.origin = "tuned from the strings (ZK1 a): per key the chain, loss and order of the Thiran stage (harp, harpsichord); per "
                 "string the Legendre series of the chain and of the loss (guitar, lute, oud) — "
                 "Abel & Smith; the delay N and D are set at the fundamental when the core plays";
    return t;
}

List roundTripTableList(const std::vector<RoundTripEntry>& entries)
{
    // fixed order (S244): tuner and writer of the reference give the same list, no matter in which sequence they design
    std::vector<const RoundTripEntry*> sequence;
    sequence.reserve(entries.size());
    for (const RoundTripEntry& u : entries) sequence.push_back(&u);
    std::stable_sort(sequence.begin(), sequence.end(), [](const RoundTripEntry* a, const RoundTripEntry* b) {
        return std::tie(a->key, a->stringKey, a->course, a->string) < std::tie(b->key, b->stringKey, b->course, b->string);
    });
    List l;
    for (const RoundTripEntry* pointer : sequence)
    {
        const RoundTripEntry& u = *pointer;
        Values e;
        e.set("key", std::int64_t{u.key});
        e.set("stringKey", std::int64_t{u.stringKey});
        e.set("course", std::int64_t{u.course});
        e.set("string", std::int64_t{u.string});
        e.set("rate", static_cast<std::int64_t>(std::llround(u.rate())));
        e.set("order", std::int64_t{u.key >= 0 ? u.filter.termOrder : 5});
        e.set("degree", std::int64_t{u.key >= 0 ? 0 : u.table.degree});
        List biquads, series, sections, lossSeries;
        if (u.key >= 0)
        {
            for (const roundtrip::Biquad& q : u.filter.chain)
            {
                Values b;
                b.set("radius", q.radius);
                b.set("angle", q.angle);
                biquads.entries.push_back(std::move(b));
            }
            for (const roundtrip::LossSection& s : u.filter.loss.sections)
            {
                Values v;
                v.set("b1", s.b1);
                v.set("b2", s.b2);
                v.set("a1", s.a1);
                v.set("a2", s.a2);
                sections.entries.push_back(std::move(v));
            }
        }
        else
        {
            for (std::size_t m = 0; m < u.table.radiusSeries.size(); ++m)
            {
                Values r;
                r.set("radius", listOf(u.table.radiusSeries[m]));
                r.set("angle", listOf(u.table.angleSeries[m]));
                series.entries.push_back(std::move(r));
            }
            for (const roundtrip::StringTable::LossSeries& s : u.table.loss)
            {
                Values v;
                v.set("zeroP", listOf(s.numeratorP));
                v.set("zeroQ", listOf(s.numeratorQ));
                v.set("poleP", listOf(s.denominatorP));
                v.set("poleQ", listOf(s.denominatorQ));
                lossSeries.entries.push_back(std::move(v));
            }
        }
        e.set("biquads", std::move(biquads));
        e.set("series", std::move(series));
        e.set("lossGain", u.key >= 0 ? u.filter.loss.gain : 1.0);
        e.set("lossSections", std::move(sections));
        e.set("lossGainSeries", u.key >= 0 ? List{} : listOf(u.table.lossLevel));
        e.set("lossSeries", std::move(lossSeries));
        l.entries.push_back(std::move(e));
    }
    return l;
}

std::vector<RoundTripEntry> roundTripTableEntries(const List& list)
{
    std::vector<RoundTripEntry> out;
    for (const Values& e : list.entries)
    {
        RoundTripEntry u;
        u.key = whole(e, "key", -1);
        u.stringKey = whole(e, "stringKey", -1);
        u.course = whole(e, "course", -1);
        u.string = whole(e, "string", 0);
        const double rate = whole(e, "rate", 48000);  // without the field: a table up to S225, designed at 48 kHz
        u.filter.rate = rate;
        u.table.rate = rate;
        if (u.key >= 0)
        {
            u.filter.termOrder = whole(e, "order", 5);
            if (const List* b = listIn(e, "biquads"))
                for (const Values& q : b->entries) u.filter.chain.push_back({q.number("radius"), q.number("angle")});
            u.filter.loss.gain = e.number("lossGain");
            if (const List* l = listIn(e, "lossSections"))
                for (const Values& s : l->entries) u.filter.loss.sections.push_back({s.number("b1"), s.number("b2"), s.number("a1"), s.number("a2")});
        }
        else
        {
            u.table.degree = whole(e, "degree", 3);
            if (const List* r = listIn(e, "series"))
                for (const Values& m : r->entries)
                {
                    u.table.radiusSeries.push_back(sequenceOf(m, "radius"));
                    u.table.angleSeries.push_back(sequenceOf(m, "angle"));
                }
            u.table.lossLevel = sequenceOf(e, "lossGainSeries");
            if (const List* l = listIn(e, "lossSeries"))
                for (const Values& s : l->entries)
                    u.table.loss.push_back({sequenceOf(s, "zeroP"), sequenceOf(s, "zeroQ"), sequenceOf(s, "poleP"), sequenceOf(s, "poleQ")});
        }
        out.push_back(std::move(u));
    }
    return out;
}

}  // namespace lumi::core_models::pluck
