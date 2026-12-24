/**
 * @file ZungeKern.cpp
 * @brief InstrumentModels, Kern `freeReed`: Tafel, Werte ↔ Spiel, Adapter, Vorlagen (34j-2, Rechenfassung 2 seit 34j-6;
 *        Herleitung im Kopf von `ZungeKern.hpp`)
 */
#include "InstrumentModels/zunge/ZungeKern.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::zunge
{

namespace
{

constexpr int kUmfangMin = 21;   // A0
constexpr int kUmfangMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kNameBassUnter = "bassBelow";
constexpr std::string_view kChoere = "ranks";
constexpr std::string_view kBassChoere = "bassRanks";
constexpr std::string_view kChorHalbtoene = "semitones";
constexpr std::string_view kChorSchwebung = "beatA4";
constexpr std::string_view kChorPegel = "level";
constexpr std::string_view kWindMin = "windMin";
constexpr std::string_view kWindMax = "windMax";
constexpr std::string_view kBendVentil = "palletBend";

/// Die Gruppen der Tafel in ihrer Reihenfolge (`werteAus` schreibt in derselben).
constexpr std::string_view kGruppen[] = {"Keys", "Reed", "Chamber", "Wind", "Ranks", "Bass ranks", "Case", "Tunable", "Output"};

ParameterSpec angabe(std::string_view name, std::string_view titel, std::string_view gruppe, ValueKind art, std::string_view einheit = {},
                       double von = 0.0, double bis = 1.0)
{
    ParameterSpec a;
    a.name = std::string(name);
    a.title = std::string(titel);
    a.group = std::string(gruppe);
    a.art = art;
    a.rendering = renderingFor(art);
    a.unit = std::string(einheit);
    a.from = von;
    a.to = bis;
    a.evidenceLevel = EvidenceLevel::Open;
    a.sources = {"lumiviz"};
    return a;
}

/// Ein Wert des Spiels (oder eines Chors) in der Tafel: Angabe, Lesen, Setzen.
template <typename S>
struct Feld
{
    ParameterSpec angabe;
    std::function<Value(const S&)> lies;
    std::function<void(S&, const Value&)> setze;
};

template <typename S>
Feld<S> zahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
             double S::* feld)
{
    return Feld<S>{angabe(name, titel, gruppe, ValueKind::Number, einheit, von, bis), [feld](const S& s) { return Value{s.*feld}; },
                   [feld](S& s, const Value& w) {
                       if (const auto* d = std::get_if<double>(&w)) s.*feld = *d;
                   }};
}

template <typename S>
Feld<S> ganzzahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
                 int S::* feld)
{
    return Feld<S>{angabe(name, titel, gruppe, ValueKind::Integer, einheit, von, bis),
                   [feld](const S& s) { return Value{static_cast<std::int64_t>(s.*feld)}; },
                   [feld](S& s, const Value& w) {
                       if (const auto* g = std::get_if<std::int64_t>(&w)) s.*feld = static_cast<int>(*g);
                   }};
}

template <typename S>
Feld<S> schalter(std::string_view name, std::string_view titel, std::string_view gruppe, bool S::* feld)
{
    return Feld<S>{angabe(name, titel, gruppe, ValueKind::Switch), [feld](const S& s) { return Value{s.*feld}; },
                   [feld](S& s, const Value& w) {
                       if (const auto* b = std::get_if<bool>(&w)) s.*feld = *b;
                   }};
}

/// Die Felder eines Chors (ein Eintrag der Listen `ranks` und `bassRanks`).
const std::vector<Feld<Chor>>& chorFelder()
{
    static const std::vector<Feld<Chor>> f = {
        ganzzahl<Chor>(kChorHalbtoene, "Footage in semitones", "", "", -36, 36, &Chor::halbtoene),
        zahl<Chor>(kChorSchwebung, "Beating at A4", "", "Hz", -20.0, 20.0, &Chor::schwebungA4Hz),
        zahl<Chor>(kChorPegel, "Level", "", "", 0.0, 10.0, &Chor::pegel),
    };
    return f;
}

/// Die Werte des Spiels ohne Kurve, ausser den Listen der Choere, in der Reihenfolge der Tafel.
const std::vector<Feld<ZungenSpiel>>& felder()
{
    static const std::vector<Feld<ZungenSpiel>> f = {
        ganzzahl<ZungenSpiel>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &ZungenSpiel::noteMin),
        ganzzahl<ZungenSpiel>(kNameNoteMax, "Highest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &ZungenSpiel::noteMax),
        ganzzahl<ZungenSpiel>(kNameBassUnter, "Bass side below key", "Keys", "MIDI", 0, kUmfangMax + 1, &ZungenSpiel::bassAb),
        zahl<ZungenSpiel>(kWindMin, "Wind at expression 0", "Wind", "Pa", 1.0, 20000.0, &ZungenSpiel::windMinPa),
        zahl<ZungenSpiel>(kWindMax, "Wind at expression 1", "Wind", "Pa", 1.0, 20000.0, &ZungenSpiel::windMaxPa),
        schalter<ZungenSpiel>(kBendVentil, "Bend by the pallet", "Wind", &ZungenSpiel::bendUeberVentil),
        zahl<ZungenSpiel>("caseLowpass", "Case low-pass", "Case", "Hz", 0.0, 20000.0, &ZungenSpiel::gehaeuseTiefpassHz),
    };
    return f;
}

/// Eine Kurve je Taste des Spiels in der Tafel (34j-6): ueber die Tonhoehe der Zunge, logarithmisch; Belegkraft,
/// Herkunft und Quellen traegt die Kurve der Vorlage.
struct KurvenFeld
{
    std::string_view name, titel, gruppe, einheit;
    double von, bis;
    Curve ZungenSpiel::* feld;
};

const std::vector<KurvenFeld>& kurvenFelder()
{
    static const std::vector<KurvenFeld> f = {
        {"reedLength", "Reed length", "Reed", "m", 1e-3, 0.3, &ZungenSpiel::laengeM},
        {"reedWidth", "Reed width", "Reed", "m", 1e-4, 0.05, &ZungenSpiel::breiteM},
        {"reedMassPerArea", "Reed mass per area", "Reed", "kg/m²", 1e-3, 100.0, &ZungenSpiel::flaechenmasse},
        {"reedDamping", "Reed damping ratio", "Reed", "", 1e-5, 0.5, &ZungenSpiel::zeta},
        {"reedRest", "Rest opening", "Reed", "m", 1e-6, 0.01, &ZungenSpiel::ruheM},
        {"sideGap", "Side gap", "Reed", "m", 1e-7, 0.01, &ZungenSpiel::seitenspaltM},
        {"chamberVolume", "Chamber volume", "Chamber", "m³", 1e-9, 0.1, &ZungenSpiel::kanzelleM3},
        {"channelLength", "Channel length", "Chamber", "m", 1e-4, 1.0, &ZungenSpiel::kanalLaengeM},
        {"channelArea", "Channel area", "Chamber", "m²", 1e-8, 0.01, &ZungenSpiel::kanalFlaecheM2},
        {"valveArea", "Pallet opening", "Chamber", "m²", 1e-8, 0.01, &ZungenSpiel::ventilFlaecheM2},
    };
    return f;
}

/// Eine gestimmte Kurve des Spiels in der Tafel (IK2-11 a), in der Reihenfolge des Stimmers.
struct GestimmtFeld
{
    std::string name, titel, einheit, herkunft;
    Scale skala;
    double von, bis;
    std::function<Curve&(ZungenSpiel&)> zu;
};

const std::vector<GestimmtFeld>& gestimmtFelder()
{
    static const std::vector<GestimmtFeld> f = [] {
        std::vector<GestimmtFeld> v = {
            {std::string(kEigenfrequenz), "Reed frequency per key", "Hz",
             "tuned through the model: f0 of the reed so that it plays the key at the middle wind (ZV5 a; it sounds \"somewhat below\" "
             "f0, Cottingham)",
             Scale::Logarithmic, 1.0, 20000.0, [](ZungenSpiel& s) -> Curve& { return s.eigenfrequenzJeNote; }},
        };
        for (int k = 0; k < kBendStufen; ++k)
        {
            char titel[64];
            std::snprintf(titel, sizeof titel, "Bend at pallet %.2f", bendStufe(k));
            v.push_back({bendStufenName(k), titel, "cent",
                         "tuned through the model (ZV8 a): the pitch against the open pallet at the middle wind with the pallet opening "
                         "2^(-k/4); below the key's limit the value of the limit; 0 without bend",
                         Scale::Linear, -1200.0, 0.0,
                         [k](ZungenSpiel& s) -> Curve& { return s.bendCentJeStufe[static_cast<std::size_t>(k)]; }});
        }
        v.push_back({std::string(kBendGrenzeOeffnung), "Bend limit, pallet opening", "",
                     "tuned through the model (ZV8 a): the smallest pallet opening at which the reed still speaks at the middle wind, "
                     "within 1 %; 1 without bend",
                     Scale::Logarithmic, 1e-3, 1.0, [](ZungenSpiel& s) -> Curve& { return s.bendGrenzeOeffnung; }});
        v.push_back({std::string(kBendGrenzeCent), "Bend limit", "cent",
                     "tuned through the model (ZV8 a): the pitch there against the open pallet — the deepest bend of the key (SK3 a: "
                     "the instrument carries the limit); 0 without bend",
                     Scale::Linear, -1200.0, 0.0, [](ZungenSpiel& s) -> Curve& { return s.bendGrenzeCent; }});
        for (int k = 0; k < kStaerkeStufen; ++k)
        {
            char titel[64];
            std::snprintf(titel, sizeof titel, "Strength at %d dB", staerkeStufeDb(k));
            v.push_back({staerkeStufenName(k), titel, "",
                         "tuned through the model (ZV10 a): the strength (expression 0 … 1) at which the whole tone of the key sounds "
                         "this many dB quieter than at full strength (momentary loudness of the last 0.4 s of 1 s held, within 0.05 LU); "
                         "0 below the dynamics of the key, the rest goes to the level (BD3 a); strength = this value times the "
                         "expression (SK4 a)",
                         Scale::Linear, 0.0, 1.0,
                         [k](ZungenSpiel& s) -> Curve& { return s.staerkeJeStufe[static_cast<std::size_t>(k)]; }});
        }
        v.push_back({std::string(dynamik::kDynamik), "Dynamic range", "dB",
                     "tuned through the model (BD3 a): how much quieter the whole tone of the key sounds at strength 0 than at 1 "
                     "(momentary loudness of the last 0.4 s of 1 s held); below it a level plays strength 0 and lowers the output "
                     "by the rest",
                     Scale::Linear, 0.0, 120.0, [](ZungenSpiel& s) -> Curve& { return s.dynamikDb; }});
        v.push_back({std::string(kNachklang), "Release time", "s",
                     "tuned through the model (ZV11 a, ZV13 a): the whole tone of the key, the longest release over the hold times "
                     "0.1, 0.25, 0.5, 1, 2, 4 s and the strengths 0, 0.5, 1 — from the end of the wind until every 5 ms block stays 60 dB "
                     "below the loudest block of the same note",
                     Scale::Logarithmic, 1e-3, 60.0, [](ZungenSpiel& s) -> Curve& { return s.nachklangS; }});
        return v;
    }();
    return f;
}

Curve& kurveIn(ZungenSpiel& s, const GestimmtFeld& g)
{
    return g.zu(s);
}

const Curve& kurveIn(const ZungenSpiel& s, const GestimmtFeld& g)
{
    return g.zu(const_cast<ZungenSpiel&>(s));  // nur lesend
}

/// Belegkraft und Herkunft der Werte ohne Kurve (tafelweit, der Text nennt alle vier Instrumente); die Kurven tragen
/// ihre eigene (`Vorgaben.cpp`).
void belege(ParameterSpec& a)
{
    const auto setze = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        setze(EvidenceLevel::Open, "the range of each instrument as in IC Vorgaben.cpp: accordion F1–A6 (bass side below F3), harmonium "
                                 "C3–F6, melodica F3–C6, harmonica C4–C7 (open)");
    else if (n == kNameBassUnter)
        setze(EvidenceLevel::Open, "accordion: the Stradella bass side below F3 (IC F-5 a; open); 0 = none");
    else if (n == kWindMin || n == kWindMax)
        setze(EvidenceLevel::Open, "one wind for all keys (ZV2 a), geometric over the expression: accordion and melodica 200–1600 Pa "
                                 "(assumption; the lab axis of Adachi et al. 2026 is 0–2.5 kPa), harmonium 200–1500 Pa (\"0.2-1.5 kPa in a "
                                 "real harmonium\", Puranik & Scavone 2023 p. 1810), harmonica 150–1000 Pa (assumption; Millot & Baumann "
                                 "compute 570 and 783 Pa); every key speaks over its range (S190 34j-5)");
    else if (n == kBendVentil)
        setze(EvidenceLevel::Source, "accordion and melodica (ZV7 a): a half pressed key closes the pallet and lowers the pitch (Adachi et al. "
                                  "2026); the bend over the pallet per key is tuned through the model (ZV8 a); harmonium and harmonica "
                                  "without bend");
    else if (n == kChoere)
        setze(EvidenceLevel::Source, "accordion musette M + M+ beating 2.00 Hz at A4 = 7.9 ct (Hergert p. 4460, read in IC), rising ∝ "
                                  "√(f/440) over the range (open); levels open; the others one 8′ rank");
    else if (n == kBassChoere)
        setze(EvidenceLevel::Calculation, "accordion bass side 8′ + 4′ (ZV6 a): the 16′ of F1 would lie at 21.8 Hz, the lowest real reed about "
                                    "E1; the reeds F0–E1 do not speak at 200 Pa (S190 34j-5)");
    else if (n == "caseLowpass")
        setze(EvidenceLevel::Open, "harmonium 3 kHz, first order (DAFx23: ten biquads, values not available — open); 0 = none");
    else
        setze(EvidenceLevel::Open, "IC Vorgaben.cpp (open)");
}

/// QM1 a: die Quellen eines Werts ohne Kurve in einer Vorlage, sonst die eigene Vorgabe.
std::vector<std::string> quellenIn(const Vorlage& v, std::string_view name)
{
    for (const auto& [n, q] : v.quellen)
        if (n == name) return q;
    return {"lumiviz"};
}

ParameterSpec chorListe(std::string_view name, std::string_view titel, std::string_view gruppe, std::size_t min, const Value& vorgabe)
{
    ParameterSpec l = angabe(name, titel, gruppe, ValueKind::List);
    for (const Feld<Chor>& f : chorFelder())
    {
        ParameterSpec e = f.angabe;
        e.defaultValue = f.lies(Chor{});
        l.fields.push_back(std::move(e));
    }
    l.entriesMin = min;
    l.entriesMax = 8;
    l.defaultValue = vorgabe;
    return l;
}

ParameterTable baueTafel(const Vorlage& vorlage)
{
    const ZungenSpiel& vorgabe = vorlage.spiel;
    ParameterTable t;
    t.core = std::string(kKernName);
    t.title = "Free reed";
    t.algorithmVersion = 2;  // S191 (34j-6): Groessen je Taste als Kurven, ein Wind, f₀ am mittleren Druck
    t.noteMin = kUmfangMin;
    t.noteMax = kUmfangMax;
    for (const std::string_view g : kGruppen) t.groups.emplace_back(g);
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const Values v = werteAus(vorgabe);
    for (const std::string& gruppe : t.groups)
    {
        for (const Feld<ZungenSpiel>& f : felder())
            if (f.angabe.group == gruppe)
            {
                ParameterSpec a = f.angabe;
                a.defaultValue = f.lies(vorgabe);
                belege(a);
                a.sources = quellenIn(vorlage, a.name);
                a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
                t.values.push_back(std::move(a));
            }
        for (const KurvenFeld& k : kurvenFelder())
            if (k.gruppe == gruppe)
            {
                ParameterSpec a = angabe(k.name, k.titel, k.gruppe, ValueKind::Curve, k.einheit, k.von, k.bis);
                a.scale = Scale::Logarithmic;
                a.defaultValue = vorgabe.*k.feld;
                a.evidenceLevel = (vorgabe.*k.feld).evidenceLevel;
                a.origin = (vorgabe.*k.feld).origin;
                a.sources = (vorgabe.*k.feld).sources;
                t.values.push_back(std::move(a));
            }
        if (gruppe == "Ranks" || gruppe == "Bass ranks")
        {
            const bool bass = gruppe == "Bass ranks";
            const std::string_view name = bass ? kBassChoere : kChoere;
            ParameterSpec l = chorListe(name, bass ? "Bass ranks" : "Ranks", gruppe, bass ? 0 : 1, *v.find(name));
            belege(l);
            l.sources = quellenIn(vorlage, l.name);
            t.values.push_back(std::move(l));
        }
        if (gruppe == "Tunable")
            for (const GestimmtFeld& g : gestimmtFelder())
            {
                ParameterSpec a = angabe(g.name, g.titel, "Tunable", ValueKind::Curve, g.einheit, g.von, g.bis);
                a.scale = g.skala;
                a.defaultValue = Curve{};
                a.tuned = true;
                a.evidenceLevel = EvidenceLevel::Calculation;
                a.origin = std::string(g.herkunft);
                t.values.push_back(std::move(a));
            }
    }
    ParameterSpec bezug = angabe(kBezug, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    bezug.defaultValue = 1.0;
    bezug.evidenceLevel = EvidenceLevel::Calculation;
    bezug.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0 (expression 1), held 1 s (IK2-10 a; IC: 0.6 s at "
                     "the middle above the bass side)";
    bezug.definesSound = false;
    t.values.push_back(std::move(bezug));
    t.referenceValue = std::string(kBezug);
    return t;
}

List chorListeAus(const std::vector<Chor>& choere)
{
    List l;
    for (const Chor& c : choere)
    {
        Values e;
        for (const Feld<Chor>& f : chorFelder()) e.fields.emplace_back(f.angabe.name, f.lies(c));
        l.entries.push_back(std::move(e));
    }
    return l;
}

std::vector<Chor> choereAus(const Value& w)
{
    std::vector<Chor> v;
    if (const List* l = std::get_if<List>(&w))
        for (const Values& e : l->entries)
        {
            Chor c;
            for (const Feld<Chor>& f : chorFelder())
                if (const Value* x = e.find(f.angabe.name)) f.setze(c, *x);
            v.push_back(c);
        }
    return v;
}

/// QM1 a: die Quellen der Werte ohne Kurve je Vorlage (die Kurven tragen ihre eigenen).
SourcesPerValue quellenDerZunge(const ZungenSpiel& s)
{
    SourcesPerValue q;
    if (s.name == "Akkordeon")
    {
        q.emplace_back(std::string(kChoere), std::vector<std::string>{"hergert2023"});
        q.emplace_back(std::string(kBassChoere), std::vector<std::string>{"accordionists-info"});
    }
    if (s.name == "Harmonium")
    {
        q.emplace_back(std::string(kWindMin), std::vector<std::string>{"puranik2023"});
        q.emplace_back(std::string(kWindMax), std::vector<std::string>{"puranik2023"});
    }
    return q;
}

Vorlage vorlageAus(std::string name, std::string titel, ZungenSpiel s)
{
    SourcesPerValue q = quellenDerZunge(s);
    return Vorlage{std::move(name), std::move(titel), std::move(s), std::move(q)};
}

}  // namespace

std::string bendStufenName(int k)
{
    return "bendStep" + std::to_string(k + 1);
}

std::string staerkeStufenName(int k)
{
    return dynamik::stufenName(k);
}

std::vector<std::string> gestimmteNamen()
{
    std::vector<std::string> v;
    for (const GestimmtFeld& g : gestimmtFelder()) v.push_back(g.name);
    return v;
}

const std::vector<Vorlage>& vorlagen()
{
    static const std::vector<Vorlage> v = {
        vorlageAus("accordion", "Accordion", baueVorgabeAkkordeon()),
        vorlageAus("harmonium", "Harmonium", baueVorgabeHarmonium()),
        vorlageAus("melodica", "Melodica", baueVorgabeMelodica()),
        vorlageAus("harmonica", "Harmonica", baueVorgabeMundharmonika()),
    };
    return v;
}

Values werteVon(const Vorlage& vorlage)
{
    Values w = werteAus(vorlage.spiel);
    for (const ParameterSpec& a : kernTyp().table.values)
        if (a.art != ValueKind::Curve) w.setSources(a.name, quellenIn(vorlage, a.name));
    return w;
}

const CoreType& kernTyp()
{
    static const CoreType typ = [] {
        CoreType t;
        t.table = baueTafel(vorlagen().front());
        t.info.computePath = ComputePath::Note;
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kExpression), std::string(lane::kPitch), std::string(lane::kVibrato), std::string(kSpurBalg)};
        t.info.continuousExcitation = true;  // 34j-7 (ZV3 a, SK4 a): die Expression ist der Wind, kein Pegel
        t.info.innerQuantities = {std::string(kInnereSpitze)};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const ZungeKern>(spielAus(w)); };
        return t;
    }();
    return typ;
}

Values werteAus(const ZungenSpiel& spiel)
{
    Values w;
    for (const std::string_view gruppe : kGruppen)
    {
        for (const Feld<ZungenSpiel>& f : felder())
            if (f.angabe.group == gruppe) w.fields.emplace_back(f.angabe.name, f.lies(spiel));
        for (const KurvenFeld& k : kurvenFelder())
            if (k.gruppe == gruppe) w.fields.emplace_back(std::string(k.name), spiel.*k.feld);
        if (gruppe == "Ranks") w.fields.emplace_back(std::string(kChoere), chorListeAus(spiel.choere));
        if (gruppe == "Bass ranks") w.fields.emplace_back(std::string(kBassChoere), chorListeAus(spiel.bassChoere));
        if (gruppe == "Tunable")
            for (const GestimmtFeld& g : gestimmtFelder()) w.fields.emplace_back(g.name, kurveIn(spiel, g));
    }
    w.fields.emplace_back(std::string(kBezug), spiel.ausgangBezug);
    return w;
}

ZungenSpiel spielAus(const Values& werte)
{
    ZungenSpiel s;
    for (const Feld<ZungenSpiel>& f : felder())
        if (const Value* w = werte.find(f.angabe.name)) f.setze(s, *w);
    for (const KurvenFeld& k : kurvenFelder())
        if (const Value* w = werte.find(k.name))
            if (const Curve* kurve = std::get_if<Curve>(w)) s.*k.feld = *kurve;
    if (const Value* w = werte.find(kChoere)) s.choere = choereAus(*w);
    if (const Value* w = werte.find(kBassChoere)) s.bassChoere = choereAus(*w);
    for (const GestimmtFeld& g : gestimmtFelder())
        if (const Value* w = werte.find(g.name))
            if (const Curve* k = std::get_if<Curve>(w)) kurveIn(s, g) = *k;
    if (const Value* w = werte.find(kBezug))
        if (const auto* d = std::get_if<double>(w)) s.ausgangBezug = *d;
    return s;
}

ZungenAnschlag anschlagAus(const ZungenSpiel& spiel, const ToneJob& auftrag)
{
    ZungenAnschlag a;
    a.rate = static_cast<int>(auftrag.rate);
    a.expression = 1.0;  // SK4 a: ohne Spur „wie die Note gespielt ist“
    if (auftrag.notes.empty()) return a;
    const ChainNote& n = auftrag.notes.front();
    a.note = n.note;
    a.haltenS = static_cast<double>(n.end - n.start) / auftrag.rate;
    // ZV10 a: die Staerke der Stufe an der gespielten Taste, mal der Expression (SK4 a); bei Stufe 0 genau 1; unter der
    // Dynamik der Taste Staerke 0 und der Rest als Pegel (BD3 a)
    const dynamik::AnStufe stufe = stufeBei(spiel, n.note, auftrag.velocityLevel);
    a.expression = stufe.staerke;
    a.pegel = stufe.pegel;
    // der Wert am Beginn der Note; laeuft die Spur (mehr als ein Punkt), liest der Kern sie ueber die Zeit (34j-7, ZV3 a)
    const auto lauf = [](const Lane* s) { return s != nullptr && s->points.size() > 1; };
    if (const Lane* e = findLane(auftrag, lane::kExpression))
    {
        // XB1 a (S296): auf der Stufe in dB, unter der Dynamik der Taste der Rest als Pegel; ueberall 1 aendert kein Bit
        if (std::any_of(e->points.begin(), e->points.end(), [](const LanePoint& p) { return p.value != 1.0; }))
        {
            Lane ea = *e;
            for (LanePoint& p : ea.points) p.value = std::clamp(p.value, 0.0, 1.0);
            const int note = std::clamp(n.note, spiel.noteMin, spiel.noteMax);
            dynamik::StufenVerlauf v = dynamik::stufenVerlauf(ea, Lane{}, auftrag.rate, [&](double f) {
                return dynamik::anStufeMitFaktor(spiel.staerkeJeStufe, spiel.dynamikDb, note, auftrag.velocityLevel, f);
            });
            a.expression = v.anfang.staerke;
            a.pegel = v.anfang.pegel;
            a.expressionVerlauf = std::move(v.staerke);
            a.pegelVerlauf = std::move(v.rest);
        }
    }
    if (const Lane* p = findLane(auftrag, lane::kPitch))
    {
        a.pitchCent = laneValue(*p, n.start, 0.0);
        if (lauf(p)) a.pitchVerlauf = *p;
    }
    if (const Lane* v = findLane(auftrag, lane::kVibrato))
    {
        a.vibratoCent = laneValue(*v, n.start, 0.0);
        if (lauf(v)) a.vibratoVerlauf = *v;
    }
    if (const Lane* b = findLane(auftrag, kSpurBalg); b != nullptr && !b->points.empty())
    {
        a.balgVerlauf = *b;
        // BW5 a (S271): eine Schalter-Spur gilt ab ihrem ersten Punkt; davor die Richtung ohne Spur (0), dort der Sprung
        if (const Frames erst = b->points.front().frame; erst > n.start)
            a.balgVerlauf.points.insert(a.balgVerlauf.points.begin(), {LanePoint{n.start, 0.0}, LanePoint{erst, 0.0}});
    }
    return a;
}

ZungeKern::ZungeKern(ZungenSpiel spiel) : m_spiel(std::move(spiel)) {}

Frames ZungeKern::tail(const ToneJob& auftrag, Frames hoechstens) const
{
    if (auftrag.notes.empty()) return std::min<Frames>(hoechstens, 1);
    // ZV11 a: der gestimmte Ausklang der gespielten Taste (bei `windMin` gemessen, dort klingt sie am laengsten)
    const auto f = static_cast<Frames>(std::ceil(nachklangBei(m_spiel, auftrag.notes.front().note) * auftrag.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, hoechstens));
}

void ZungeKern::compute(const ToneJob& auftrag, std::vector<float>& ton, InnerQuantities* innere) const
{
    if (auftrag.notes.empty())
    {
        ton.assign(static_cast<std::size_t>(std::max<Frames>(0, auftrag.frames)), 0.0f);
        return;
    }
    const bool messen = innere != nullptr && std::find(innere->requested.begin(), innere->requested.end(), kInnereSpitze) != innere->requested.end();
    ZungenMessung m;
    rechneZungenTon(m_spiel, anschlagAus(m_spiel, auftrag), ton, auftrag.frames, messen ? &m : nullptr);
    if (messen) innere->result.push_back(InnerQuantity{std::string(kInnereSpitze), "1/L", {m.amplitudeRel}});
}

}  // namespace lumi::kern::zunge
