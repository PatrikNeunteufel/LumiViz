/**
 * @file UmlaufTafel.cpp
 * @brief InstrumentModels, Kern `pluckedString`: die Tafel des Umlauf-Filters als Liste (siehe Kopf von `UmlaufTafel.hpp`)
 */
#include "InstrumentModels/pluck/RoundTripTable.hpp"

#include <algorithm>
#include <cstdint>
#include <numbers>
#include <string>
#include <tuple>

namespace lumi::core_models::zupf
{

namespace
{

ParameterSpec angabe(std::string_view name, std::string_view titel, ValueKind art, Value vorgabe, double von = 0.0, double bis = 1.0)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(titel);
    a.art = art;
    a.rendering = renderingFor(art);
    a.from = von;
    a.to = bis;
    a.defaultValue = std::move(vorgabe);
    a.evidenceLevel = EvidenceLevel::Calculation;
    a.sources = {"lumiviz"};
    return a;
}

ParameterSpec liste(std::string_view name, std::string_view titel, std::vector<ParameterSpec> felder, std::size_t max)
{
    ParameterSpec a = angabe(name, titel, ValueKind::List, List{});
    a.fields = std::move(felder);
    a.entriesMax = max;
    return a;
}

/// Eine Zahlenfolge: eine Liste von Eintraegen mit dem Feld `value`.
ParameterSpec zahlen(std::string_view name, std::string_view titel)
{
    return liste(name, titel, {angabe("value", "Value", ValueKind::Number, 0.0, -1e12, 1e12)}, 256);
}

List listeVon(const std::vector<double>& v)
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

std::vector<double> folgeVon(const Values& w, std::string_view name)
{
    std::vector<double> v;
    if (const Value* x = w.find(name))
        if (const List* l = std::get_if<List>(x))
            for (const Values& e : l->entries) v.push_back(e.number("value"));
    return v;
}

const List* listeIn(const Values& w, std::string_view name)
{
    const Value* x = w.find(name);
    return x != nullptr ? std::get_if<List>(x) : nullptr;
}

int ganz(const Values& w, std::string_view name, int sonst)
{
    if (const Value* x = w.find(name))
        if (const auto* g = std::get_if<std::int64_t>(x)) return static_cast<int>(*g);
    return sonst;
}

}  // namespace

ParameterSpec umlaufTafelAngabe()
{
    constexpr double kPi = std::numbers::pi;
    std::vector<ParameterSpec> f;
    f.push_back(angabe("key", "Key", ValueKind::Integer, std::int64_t{-1}, -1, 127));
    f.push_back(angabe("stringKey", "Key of the string (harp pedals)", ValueKind::Integer, std::int64_t{-1}, -1, 127));
    f.push_back(angabe("course", "Course", ValueKind::Integer, std::int64_t{-1}, -1, 63));
    f.push_back(angabe("string", "String in the course", ValueKind::Integer, std::int64_t{0}, 0, 7));
    f.push_back(angabe("rate", "Rate the entry is designed for", ValueKind::Integer, std::int64_t{48000}, 8000, 384000));
    f.push_back(angabe("order", "Order of the fractional delay", ValueKind::Integer, std::int64_t{5}, 1, 9));
    f.push_back(angabe("degree", "Degree of the series", ValueKind::Integer, std::int64_t{3}, 0, 9));
    f.push_back(liste("biquads", "Biquads",
                      {angabe("radius", "Pole radius", ValueKind::Number, 0.5, 0.0, 1.0), angabe("angle", "Pole angle", ValueKind::Number, 1.0, 0.0, kPi)},
                      256));
    f.push_back(liste("series", "Series per biquad", {zahlen("radius", "logit(r / 0.99)"), zahlen("angle", "logit(θ / π)")}, 256));
    f.push_back(angabe("lossGain", "Gain of the loss filter", ValueKind::Number, 1.0, 0.0, 1e6));
    f.push_back(liste("lossSections", "Sections of the loss filter",
                      {angabe("b1", "b1", ValueKind::Number, 0.0, -2.0, 2.0), angabe("b2", "b2", ValueKind::Number, 0.0, -1.0, 1.0),
                       angabe("a1", "a1", ValueKind::Number, 0.0, -2.0, 2.0), angabe("a2", "a2", ValueKind::Number, 0.0, -1.0, 1.0)},
                      16));
    f.push_back(zahlen("lossGainSeries", "Series of the gain of the loss filter (ln)"));
    f.push_back(liste("lossSeries", "Series per section of the loss filter",
                      {zahlen("zeroP", "Zeros: p"), zahlen("zeroQ", "Zeros: q"), zahlen("poleP", "Poles: p"), zahlen("poleQ", "Poles: q")}, 16));
    ParameterSpec t = liste(kUmlaufTafel, "Loop filter table", std::move(f), 512);
    t.entriesMin = 1;
    t.origin = "tuned from the strings (ZK1 a): per key the chain, loss and order of the Thiran stage (harp, harpsichord); per "
                 "string the Legendre series of the chain and of the loss (guitar, lute, oud) — "
                 "Abel & Smith; the delay N and D are set at the fundamental when the core plays";
    return t;
}

List umlaufTafelListe(const std::vector<UmlaufEintrag>& eintraege)
{
    // feste Reihenfolge (S244): Stimmer und Schreiber des Bezugs geben dieselbe Liste, gleich in welcher Folge sie entwerfen
    std::vector<const UmlaufEintrag*> folge;
    folge.reserve(eintraege.size());
    for (const UmlaufEintrag& u : eintraege) folge.push_back(&u);
    std::stable_sort(folge.begin(), folge.end(), [](const UmlaufEintrag* a, const UmlaufEintrag* b) {
        return std::tie(a->taste, a->saitenTaste, a->chor, a->saite) < std::tie(b->taste, b->saitenTaste, b->chor, b->saite);
    });
    List l;
    for (const UmlaufEintrag* zeiger : folge)
    {
        const UmlaufEintrag& u = *zeiger;
        Values e;
        e.set("key", std::int64_t{u.taste});
        e.set("stringKey", std::int64_t{u.saitenTaste});
        e.set("course", std::int64_t{u.chor});
        e.set("string", std::int64_t{u.saite});
        e.set("rate", static_cast<std::int64_t>(std::llround(u.rate())));
        e.set("order", std::int64_t{u.taste >= 0 ? u.filter.gliedOrdnung : 5});
        e.set("degree", std::int64_t{u.taste >= 0 ? 0 : u.tafel.grad});
        List biquads, reihen, abschnitte, verlustReihen;
        if (u.taste >= 0)
        {
            for (const umlauf::Biquad& q : u.filter.kette)
            {
                Values b;
                b.set("radius", q.radius);
                b.set("angle", q.winkel);
                biquads.entries.push_back(std::move(b));
            }
            for (const umlauf::Verlustabschnitt& s : u.filter.verlust.abschnitte)
            {
                Values v;
                v.set("b1", s.b1);
                v.set("b2", s.b2);
                v.set("a1", s.a1);
                v.set("a2", s.a2);
                abschnitte.entries.push_back(std::move(v));
            }
        }
        else
        {
            for (std::size_t m = 0; m < u.tafel.radiusReihe.size(); ++m)
            {
                Values r;
                r.set("radius", listeVon(u.tafel.radiusReihe[m]));
                r.set("angle", listeVon(u.tafel.winkelReihe[m]));
                reihen.entries.push_back(std::move(r));
            }
            for (const umlauf::Saitentafel::Verlustreihe& s : u.tafel.verlust)
            {
                Values v;
                v.set("zeroP", listeVon(s.zaehlerP));
                v.set("zeroQ", listeVon(s.zaehlerQ));
                v.set("poleP", listeVon(s.nennerP));
                v.set("poleQ", listeVon(s.nennerQ));
                verlustReihen.entries.push_back(std::move(v));
            }
        }
        e.set("biquads", std::move(biquads));
        e.set("series", std::move(reihen));
        e.set("lossGain", u.taste >= 0 ? u.filter.verlust.verstaerkung : 1.0);
        e.set("lossSections", std::move(abschnitte));
        e.set("lossGainSeries", u.taste >= 0 ? List{} : listeVon(u.tafel.verlustPegel));
        e.set("lossSeries", std::move(verlustReihen));
        l.entries.push_back(std::move(e));
    }
    return l;
}

std::vector<UmlaufEintrag> umlaufTafelEintraege(const List& liste)
{
    std::vector<UmlaufEintrag> out;
    for (const Values& e : liste.entries)
    {
        UmlaufEintrag u;
        u.taste = ganz(e, "key", -1);
        u.saitenTaste = ganz(e, "stringKey", -1);
        u.chor = ganz(e, "course", -1);
        u.saite = ganz(e, "string", 0);
        const double rate = ganz(e, "rate", 48000);  // ohne das Feld: eine Tafel bis S225, bei 48 kHz entworfen
        u.filter.rate = rate;
        u.tafel.rate = rate;
        if (u.taste >= 0)
        {
            u.filter.gliedOrdnung = ganz(e, "order", 5);
            if (const List* b = listeIn(e, "biquads"))
                for (const Values& q : b->entries) u.filter.kette.push_back({q.number("radius"), q.number("angle")});
            u.filter.verlust.verstaerkung = e.number("lossGain");
            if (const List* l = listeIn(e, "lossSections"))
                for (const Values& s : l->entries) u.filter.verlust.abschnitte.push_back({s.number("b1"), s.number("b2"), s.number("a1"), s.number("a2")});
        }
        else
        {
            u.tafel.grad = ganz(e, "degree", 3);
            if (const List* r = listeIn(e, "series"))
                for (const Values& m : r->entries)
                {
                    u.tafel.radiusReihe.push_back(folgeVon(m, "radius"));
                    u.tafel.winkelReihe.push_back(folgeVon(m, "angle"));
                }
            u.tafel.verlustPegel = folgeVon(e, "lossGainSeries");
            if (const List* l = listeIn(e, "lossSeries"))
                for (const Values& s : l->entries)
                    u.tafel.verlust.push_back({folgeVon(s, "zeroP"), folgeVon(s, "zeroQ"), folgeVon(s, "poleP"), folgeVon(s, "poleQ")});
        }
        out.push_back(std::move(u));
    }
    return out;
}

}  // namespace lumi::kern::zupf
