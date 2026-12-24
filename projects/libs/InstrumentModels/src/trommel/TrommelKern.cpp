/**
 * @file TrommelKern.cpp
 * @brief InstrumentModels, Kern `membrane`: Tafel, Werte ↔ Spiel, Adapter, Vorlagen (34h-3; Herleitung im Kopf von
 *        `TrommelKern.hpp`)
 */
#include "InstrumentModels/trommel/TrommelKern.hpp"

#include "InstrumentCore/Strike.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::trommel
{

namespace
{

constexpr int kUmfangMin = 21;   // A0
constexpr int kUmfangMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kFelle = "heads";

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

/// Ein Wert des Spiels (oder eines Fells) in der Tafel: Angabe, Lesen, Setzen.
template <typename S>
struct Feld
{
    ParameterSpec angabe;
    std::function<Value(const S&)> lies;
    std::function<void(S&, const Value&)> setze;
};

template <typename S, typename T>
Feld<S> zahlVon(ParameterSpec a, T S::* feld)
{
    return Feld<S>{std::move(a), [feld](const S& s) { return Value{static_cast<double>(s.*feld)}; },
                   [feld](S& s, const Value& w) {
                       if (const auto* d = std::get_if<double>(&w)) s.*feld = *d;
                   }};
}

template <typename S>
Feld<S> zahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
             double S::* feld)
{
    return zahlVon(angabe(name, titel, gruppe, ValueKind::Number, einheit, von, bis), feld);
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

Feld<TrommelSpiel> schlaegelZahl(std::string_view name, std::string_view titel, std::string_view einheit, double von, double bis,
                                 double ImpulseExciter::* feld)
{
    return Feld<TrommelSpiel>{angabe(name, titel, "Stroke", ValueKind::Number, einheit, von, bis),
                              [feld](const TrommelSpiel& s) { return Value{s.schlaegel.*feld}; },
                              [feld](TrommelSpiel& s, const Value& w) {
                                  if (const auto* d = std::get_if<double>(&w)) s.schlaegel.*feld = *d;
                              }};
}

/// Ein Fell mit seinem Belag (ein Eintrag der Liste `heads`).
struct FellMitBelag
{
    Fell fell;
    Belag belag;
};

/// Die Felder eines Eintrags der Liste `heads`.
const std::vector<Feld<FellMitBelag>>& fellFelder()
{
    static const std::vector<Feld<FellMitBelag>> f = [] {
        std::vector<Feld<FellMitBelag>> v;
        const auto fz = [](std::string_view name, std::string_view titel, std::string_view einheit, double von, double bis, double Fell::* feld) {
            return Feld<FellMitBelag>{angabe(name, titel, "", ValueKind::Number, einheit, von, bis),
                                      [feld](const FellMitBelag& s) { return Value{s.fell.*feld}; },
                                      [feld](FellMitBelag& s, const Value& w) {
                                          if (const auto* d = std::get_if<double>(&w)) s.fell.*feld = *d;
                                      }};
        };
        const auto bz = [](std::string_view name, std::string_view titel, double von, double bis, double Belag::* feld) {
            return Feld<FellMitBelag>{angabe(name, titel, "", ValueKind::Number, "", von, bis),
                                      [feld](const FellMitBelag& s) { return Value{s.belag.*feld}; },
                                      [feld](FellMitBelag& s, const Value& w) {
                                          if (const auto* d = std::get_if<double>(&w)) s.belag.*feld = *d;
                                      }};
        };
        v.push_back(fz("radius", "Radius", "m", 0.01, 1.0, &Fell::radiusM));
        v.push_back(fz("tension", "Tension", "N/m", 10.0, 20000.0, &Fell::spannungNm));
        v.push_back(fz("density", "Area density", "kg/m²", 0.01, 5.0, &Fell::dichteKgM2));
        v.push_back(fz("damping1", "Damping d1", "kg/(m²·s)", 0.0, 100.0, &Fell::d1));
        v.push_back(fz("damping3", "Damping d3", "kg/s", 0.0, 0.1, &Fell::d3));
        v.push_back(Feld<FellMitBelag>{angabe("radiating", "Radiates", "", ValueKind::Switch),
                                       [](const FellMitBelag& s) { return Value{s.fell.abstrahlung}; },
                                       [](FellMitBelag& s, const Value& w) {
                                           if (const auto* b = std::get_if<bool>(&w)) s.fell.abstrahlung = *b;
                                       }});
        v.push_back(fz("innerAir", "Air mass inside", "", 0.0, 2.0, &Fell::innenLuft));
        v.push_back(Feld<FellMitBelag>{angabe("inlay", "Inlay", "", ValueKind::Switch), [](const FellMitBelag& s) { return Value{s.belag.an}; },
                                       [](FellMitBelag& s, const Value& w) {
                                           if (const auto* b = std::get_if<bool>(&w)) s.belag.an = *b;
                                       }});
        v.push_back(bz("inlaySigma", "Inlay sigma", 1.0, 10.0, &Belag::sigma));
        v.push_back(bz("inlayEdge", "Inlay edge", 0.0, 1.0, &Belag::kante));
        v.push_back(bz("inlayWidth", "Inlay width", 0.001, 1.0, &Belag::breite));
        return v;
    }();
    return f;
}

/// Die Felder des Spiels ausser der Liste der Felle, in der Reihenfolge der Tafel.
const std::vector<Feld<TrommelSpiel>>& felder()
{
    static const std::vector<Feld<TrommelSpiel>> f = [] {
        std::vector<Feld<TrommelSpiel>> v;
        v.push_back(ganzzahl<TrommelSpiel>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &TrommelSpiel::note));
        v.push_back(ganzzahl<TrommelSpiel>(kNameNoteMax, "Highest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &TrommelSpiel::noteMax));
        v.push_back(schalter<TrommelSpiel>("tunable", "Tuned by the key", "Keys", &TrommelSpiel::stimmbar));
        v.push_back(zahl<TrommelSpiel>("modesUpTo", "Modes up to", "Heads", "Hz", 100.0, 20000.0, &TrommelSpiel::bisHz));
        v.push_back(Feld<TrommelSpiel>{angabe("shellVolume", "Shell volume", "Shell", ValueKind::Number, "m³", 0.0, 1.0),
                                       [](const TrommelSpiel& s) { return Value{s.kessel.volumenM3}; },
                                       [](TrommelSpiel& s, const Value& w) {
                                           if (const auto* d = std::get_if<double>(&w)) s.kessel.volumenM3 = *d;
                                       }});
        v.push_back(zahl<TrommelSpiel>("strikePosition", "Strike position", "Stroke", "r/a", 0.0, 1.0, &TrommelSpiel::schlagstelleRel));
        v.push_back(schlaegelZahl("malletMass", "Mallet mass", "kg", 1e-4, 10.0, &ImpulseExciter::massKg));
        v.push_back(schlaegelZahl("malletStiffness", "Mallet stiffness", "N/mm^p", 1e-6, 1e9, &ImpulseExciter::q0));
        v.push_back(schlaegelZahl("malletExponent", "Mallet exponent", "", 1.0, 6.0, &ImpulseExciter::p));
        v.push_back(schlaegelZahl("malletHysteresis", "Mallet hysteresis", "", 0.0, 0.999, &ImpulseExciter::eps));
        v.push_back(schlaegelZahl("malletRelaxation", "Mallet relaxation", "s", 0.0, 1.0, &ImpulseExciter::tauS));
        v.push_back(Feld<TrommelSpiel>{angabe("malletHuntCrossley", "Hunt–Crossley contact", "Stroke", ValueKind::Switch),
                                       [](const TrommelSpiel& s) { return Value{s.schlaegel.huntCrossley}; },
                                       [](TrommelSpiel& s, const Value& w) {
                                           if (const auto* b = std::get_if<bool>(&w)) s.schlaegel.huntCrossley = *b;
                                       }});
        v.push_back(schlaegelZahl("malletDampingHc", "Hunt–Crossley damping", "s/mm", 0.0, 1.0, &ImpulseExciter::lambdaHc));
        v.push_back(zahl<TrommelSpiel>("velocityMax", "Speed at full strength", "Stroke", "m/s", 0.01, 20.0, &TrommelSpiel::tempoFf));
        v.push_back(zahl<TrommelSpiel>("glideStiffness", "Head stiffness E·h", "Glide", "N/m", 0.0, 1e7, &TrommelSpiel::youngH));
        v.push_back(zahl<TrommelSpiel>("poisson", "Poisson ratio", "Glide", "", 0.0, 0.49, &TrommelSpiel::nu));
        v.push_back(schalter<TrommelSpiel>("snares", "Snares", "Snares", &TrommelSpiel::teppich));
        v.push_back(zahl<TrommelSpiel>("snaresLevel", "Snares level", "Snares", "", 0.0, 10.0, &TrommelSpiel::teppichPegel));
        v.push_back(zahl<TrommelSpiel>("highLevel", "High part level", "Noise", "per 100 N", 0.0, 10.0, &TrommelSpiel::hochPegel));
        v.push_back(zahl<TrommelSpiel>("clickLevel", "Rim click level", "Noise", "", 0.0, 10.0, &TrommelSpiel::klickPegel));
        v.push_back(zahl<TrommelSpiel>("rollRate", "Roll strokes per second", "Roll", "1/s", 1.0, 50.0, &TrommelSpiel::wirbelHz));
        v.push_back(ganzzahl<TrommelSpiel>("bounces", "Bounces per stroke", "Roll", "", 1, 16, &TrommelSpiel::prellen));
        return v;
    }();
    return f;
}

/// Belegkraft und Herkunft der Vorgaben (tafelweit, der Text nennt alle Instrumente); die Quellen stehen je Vorlage
/// (QM1 a, `quellenDer…` unten), die Tafel traegt die der ersten Vorlage.
void belege(ParameterSpec& a)
{
    const auto setze = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        setze(EvidenceLevel::Open, "the key of the role in a General MIDI kit (low tom 45, bass drum 36, snare 38); timpani 25 inch C3–G3 (open)");
    else if (n == "tunable")
        setze(EvidenceLevel::Open, "timpani: the key sets the tension, mode (1,1) on the key (IC F-5 a); air load not solved again (open)");
    else if (n == kFelle)
        setze(EvidenceLevel::Open,
              "tom R 0.165 m, T 2000/1800 N/m, d1 1.25, d3 5e-4 (Avanzini & Marogna 2010 p. 898 — report only); timpani a 0.32 m, "
              "T 5360 N/m, 0.262 kg/m² (Packer 1993 — numbers only, report); snare 3325 N/m, 0.26 kg/m² (Bilbao, Torin & Chatziioannou — "
              "report only); tabla inlay (Sathej & Adhikari 2008 — report only, the reading of sigma squared open); sizes otherwise from "
              "retailers, tensions open");
    else if (n == "modesUpTo")
        setze(EvidenceLevel::Calculation, "the modes up to this frequency per instrument (IC Vorgaben.cpp), above it the statistical part");
    else if (n == "shellVolume")
        setze(EvidenceLevel::Open, "pi·R²·depth (depths open); timpani as half ellipsoid with L/a = 1.2 (Packer 1993 p. 48 — numbers only); "
                                 "conga and bongo open (0)");
    else if (n == "strikePosition")
        setze(EvidenceLevel::Open, "timpani a quarter of the radius from the rim (report only); otherwise open");
    else if (n.rfind("mallet", 0) == 0)
        setze(EvidenceLevel::Open,
              "timpani mallet 0.028 kg, K = 1.6e8, alpha 2.54 (Bilbao, Torin & Chatziioannou — report only); the stick of tom and snare "
              "set at the contact time 5–8 ms mf (Dahl 2011) and 3–6 ms (Wagner 2006); felt, finger, hand open");
    else if (n == "velocityMax")
        setze(EvidenceLevel::Open, "ff speed: stick 8 m/s (Dahl 2011: an accent about twice the speed), timpani 5 m/s (Torin et al. — report only)");
    else if (n == "glideStiffness" || n == "poisson")
        setze(EvidenceLevel::Open, "pitch glide after Marogna, Avanzini & Bank 2010 eq. 20 (source); E 3.5 GPa, h 0.2 mm, nu 0.2 "
                                 "(Avanzini & Marogna 2010 p. 898 — report only)");
    else if (n == "bounces")
        setze(EvidenceLevel::Open, "1 (snare buzz 4–9 after Miura 2023 — report only, not used)");
    else
        setze(EvidenceLevel::Open, "IC Vorgaben.cpp (switch or setting; open)");
}

/// QM1 a: die Quellen eines Werts ohne Kurve in einer Vorlage, sonst die eigene Vorgabe.
std::vector<std::string> quellenIn(const Vorlage& v, std::string_view name)
{
    for (const auto& [n, q] : v.quellen)
        if (n == name) return q;
    return {"lumiviz"};
}

/// QM1 a (S180): die Quellen je Trommel nach `Vorgaben.cpp` und `Trommel.hpp`/`Membran.hpp` — nur, was die Werte dieses
/// Instruments traegt (je Trommel 2–5 der 9 Quellen); alles andere ist die eigene Vorgabe.
/// - Felle: d1, d3 und (ohne eigene Angabe) σ 0,27 nach Avanzini & Marogna bei allen; Pauke Packer, Snare Bilbao et al.,
///   Tabla der Belag nach Sathej & Adhikari.
/// - Gleiten (E·h, ν): Marogna et al. Gl. 20 mit den Zahlen von Avanzini & Marogna, bei allen (die Vorgabe der Struktur).
/// - Stock (Tom, Snare): an die Kontaktzeit nach Dahl und Wagner gesetzt; der Paukenschlaegel nach Bilbao et al.
/// - Geschwindigkeit ff: Stock 8 m/s nach Dahl (Tom, Snare), Pauke 5 m/s nach Torin et al.
/// - Kessel: die Pauke nach Packer (L/a = 1,2).
SourcesPerValue quellenDerTrommel(std::string_view name)
{
    const std::vector<std::string> gleiten = {"marogna2010", "avanzini2010"};
    const std::vector<std::string> stock = {"dahl2011", "wagner2006"};
    SourcesPerValue q = {{"glideStiffness", gleiten}, {"poisson", gleiten}};
    const auto dazu = [&](std::string_view wert, std::vector<std::string> schluessel) { q.emplace_back(std::string(wert), std::move(schluessel)); };
    const auto schlaegel = [&](const std::vector<std::string>& schluessel) {
        for (const std::string_view w : {"malletMass", "malletStiffness", "malletExponent"}) dazu(w, schluessel);
    };
    if (name == "low_tom")
    {
        dazu(kFelle, {"avanzini2010"});
        schlaegel(stock);
        dazu("velocityMax", {"dahl2011"});
    }
    else if (name == "timpani")
    {
        dazu(kFelle, {"packer1993", "avanzini2010"});
        dazu("shellVolume", {"packer1993"});
        schlaegel({"bilbao2014"});
        dazu("velocityMax", {"torin2014"});
    }
    else if (name == "snare_drum")
    {
        dazu(kFelle, {"bilbao2014", "avanzini2010"});
        schlaegel(stock);
        dazu("velocityMax", {"dahl2011"});
    }
    else if (name == "tabla")
        dazu(kFelle, {"sathej2008", "avanzini2010"});
    else  // bass_drum, conga, bongo: Felle mit d1, d3 (Bassdrum auch σ) nach Avanzini & Marogna
        dazu(kFelle, {"avanzini2010"});
    return q;
}

ParameterTable baueTafel(const Vorlage& vorlage)
{
    const TrommelSpiel& vorgabe = vorlage.spiel;
    ParameterTable t;
    t.core = std::string(kKernName);
    t.title = "Membrane";
    t.algorithmVersion = 1;
    t.noteMin = kUmfangMin;
    t.noteMax = kUmfangMax;
    t.groups = {"Keys", "Heads", "Shell", "Stroke", "Glide", "Snares", "Noise", "Roll", "Output"};
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    const Values v = werteAus(vorgabe);
    for (const std::string& gruppe : t.groups)
    {
        if (gruppe == "Heads")
        {
            ParameterSpec l = angabe(kFelle, "Heads", "Heads", ValueKind::List);
            for (const Feld<FellMitBelag>& f : fellFelder())
            {
                ParameterSpec e = f.angabe;
                e.defaultValue = f.lies(FellMitBelag{});
                l.fields.push_back(std::move(e));
            }
            l.entriesMin = 1;
            l.entriesMax = 2;
            l.defaultValue = *v.find(kFelle);
            belege(l);
            l.sources = quellenIn(vorlage, l.name);
            t.values.push_back(std::move(l));
        }
        for (const Feld<TrommelSpiel>& f : felder())
            if (f.angabe.group == gruppe)
            {
                ParameterSpec a = f.angabe;
                a.defaultValue = f.lies(vorgabe);
                belege(a);
                a.sources = quellenIn(vorlage, a.name);
                a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
                t.values.push_back(std::move(a));
            }
    }
    ParameterSpec bezug = angabe(kBezug, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    bezug.defaultValue = 1.0;
    bezug.evidenceLevel = EvidenceLevel::Calculation;
    bezug.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0, two rounds (the noise parts follow it; IK2-10 a)";
    bezug.definesSound = false;
    t.values.push_back(std::move(bezug));
    t.referenceValue = std::string(kBezug);
    t.referenceRounds = 2;
    return t;
}

bool getreten(const ToneJob& auftrag, std::string_view spurName, Frames beginn)
{
    const Lane* s = findLane(auftrag, spurName);
    return s != nullptr && laneValue(*s, beginn, 0.0) >= 0.5;
}

}  // namespace

const std::vector<Vorlage>& vorlagen()
{
    static const std::vector<Vorlage> v = [] {
        std::vector<Vorlage> l = {
            {"low_tom", "Low tom", baueVorgabeTom(), {}},       {"timpani", "Timpani", baueVorgabePauke(), {}},
            {"bass_drum", "Bass drum", baueVorgabeBassdrum(), {}}, {"snare_drum", "Snare drum", baueVorgabeSnare(), {}},
            {"tabla", "Tabla", baueVorgabeTabla(), {}},          {"conga", "Conga", baueVorgabeConga(), {}},
            {"bongo", "Bongo", baueVorgabeBongo(), {}},
        };
        for (Vorlage& x : l) x.quellen = quellenDerTrommel(x.name);
        return l;
    }();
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
        t.info.lanes = {std::string(kSpurSchlag), std::string(kSpurWirbel), std::string(kSpurOhneTeppich), std::string(lane::kPitch)};
        t.info.innerQuantities = {"contact", "glide"};
        t.info.preparationExpensive = true;  // die Moden je Instrument 0,05–0,3 s (S179)
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const TrommelKern>(spielAus(w)); };
        return t;
    }();
    return typ;
}

Values werteAus(const TrommelSpiel& spiel)
{
    Values w;
    const auto fuege = [&](const std::string& gruppe) {
        for (const Feld<TrommelSpiel>& f : felder())
            if (f.angabe.group == gruppe) w.fields.emplace_back(f.angabe.name, f.lies(spiel));
    };
    fuege("Keys");
    List l;
    for (std::size_t i = 0; i < spiel.felle.size(); ++i)
    {
        const FellMitBelag fb{spiel.felle[i], i < spiel.belaege.size() ? spiel.belaege[i] : Belag{}};
        Values e;
        for (const Feld<FellMitBelag>& f : fellFelder()) e.fields.emplace_back(f.angabe.name, f.lies(fb));
        l.entries.push_back(std::move(e));
    }
    w.fields.emplace_back(std::string(kFelle), std::move(l));
    for (const std::string gruppe : {"Heads", "Shell", "Stroke", "Glide", "Snares", "Noise", "Roll"}) fuege(gruppe);
    w.fields.emplace_back(std::string(kBezug), spiel.ausgangBezug);
    return w;
}

TrommelSpiel spielAus(const Values& werte)
{
    TrommelSpiel s;
    for (const Feld<TrommelSpiel>& f : felder())
        if (const Value* w = werte.find(f.angabe.name)) f.setze(s, *w);
    if (const Value* w = werte.find(kFelle))
        if (const List* l = std::get_if<List>(w))
        {
            s.felle.clear();
            s.belaege.clear();
            for (const Values& e : l->entries)
            {
                FellMitBelag fb;
                for (const Feld<FellMitBelag>& f : fellFelder())
                    if (const Value* x = e.find(f.angabe.name)) f.setze(fb, *x);
                fb.fell.belag = belagFunktion(fb.belag);
                s.felle.push_back(std::move(fb.fell));
                s.belaege.push_back(fb.belag);
            }
        }
    if (const Value* w = werte.find(kBezug))
        if (const auto* d = std::get_if<double>(w)) s.ausgangBezug = *d;
    return s;
}

Schlag schlagAus(double wert)
{
    const int i = std::clamp(static_cast<int>(std::lround(wert)), 0, 5);
    constexpr Schlag kSchlaege[6] = {Schlag::Normal, Schlag::Mitte, Schlag::Rand, Schlag::Randschlag, Schlag::Reifen, Schlag::Gedaempft};
    return kSchlaege[i];
}

TrommelAnschlag anschlagAus(const TrommelSpiel& spiel, const ToneJob& auftrag)
{
    TrommelAnschlag a;
    a.rate = static_cast<int>(auftrag.rate);
    // TM1 a: die Geschwindigkeit folgt der Stufe in dB (bei Stufe 0 genau tempoFf, wie IC mit staerke 1)
    a.tempo = spiel.tempoFf * velocityFactor(auftrag.velocityLevel);
    a.staerke = 1.0;
    if (auftrag.notes.empty()) return a;
    const ChainNote& n = auftrag.notes.front();
    a.note = n.note;
    if (const Lane* s = findLane(auftrag, kSpurSchlag)) a.schlag = schlagAus(laneValue(*s, n.start, 0.0));
    if (getreten(auftrag, kSpurWirbel, n.start)) a.wirbelS = static_cast<double>(n.end - n.start) / auftrag.rate;
    a.ohneTeppich = getreten(auftrag, kSpurOhneTeppich, n.start);
    if (const Lane* p = findLane(auftrag, lane::kPitch); p != nullptr && !p->points.empty())
    {
        a.pitch.name = p->name;
        for (const LanePoint& x : p->points) a.pitch.points.push_back(LanePoint{x.frame - n.start, x.value});
    }
    return a;
}

TrommelKern::TrommelKern(TrommelSpiel spiel) : m_spiel(std::move(spiel)) { bereite(m_spiel); }

Frames TrommelKern::tail(const ToneJob& auftrag, Frames hoechstens) const
{
    if (auftrag.notes.empty()) return std::min<Frames>(hoechstens, 1);
    const TrommelAnschlag a = anschlagAus(m_spiel, auftrag);
    const ChainNote& n = auftrag.notes.front();
    const Frames halten = n.end - n.start;
    const Frames rest = trommelNachklang(m_spiel, a, hoechstens + halten) - halten;
    return std::clamp<Frames>(rest, 1, std::max<Frames>(1, hoechstens));
}

void TrommelKern::compute(const ToneJob& auftrag, std::vector<float>& ton, InnerQuantities* innere) const
{
    if (auftrag.notes.empty())
    {
        ton.assign(static_cast<std::size_t>(std::max<Frames>(0, auftrag.frames)), 0.0f);
        return;
    }
    const auto will = [&](std::string_view name) {
        return innere != nullptr && std::find(innere->requested.begin(), innere->requested.end(), name) != innere->requested.end();
    };
    const bool messen = will("contact") || will("glide");
    TrommelMessung messung;
    rechneTrommelTon(m_spiel, anschlagAus(m_spiel, auftrag), ton, auftrag.frames, messen ? &messung : nullptr);
    if (will("contact")) innere->result.push_back(InnerQuantity{"contact", "s, N", {messung.kontaktS, messung.kraftSpitzeN}});
    if (will("glide")) innere->result.push_back(InnerQuantity{"glide", "cent", {messung.gleitenCent}});
}

}  // namespace lumi::kern::trommel
