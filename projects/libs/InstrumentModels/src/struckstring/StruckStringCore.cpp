/**
 * @file SaiteKern.cpp
 * @brief InstrumentModels, Kern `struckString`: Tafel, Werte ↔ Spiel, Adapter, Vorlagen (34i-3; Herleitung im Kopf von
 *        `SaiteKern.hpp`)
 */
#include "InstrumentModels/struckstring/StruckStringCore.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::core_models::saite
{

namespace
{

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kAbnehmerStellen = "pickupPositions";
constexpr std::string_view kStelle = "position";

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

/// Ein Wert des Spiels in der Tafel (auch eine Kurve oder die Liste der Tonabnehmer): Angabe, Lesen, Setzen.
struct Feld
{
    ParameterSpec angabe;
    std::function<Value(const SaitenSpiel&)> lies;
    std::function<void(SaitenSpiel&, const Value&)> setze;
};

Feld zahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
          double SaitenSpiel::* feld)
{
    return Feld{angabe(name, titel, gruppe, ValueKind::Number, einheit, von, bis), [feld](const SaitenSpiel& s) { return Value{s.*feld}; },
                [feld](SaitenSpiel& s, const Value& w) {
                    if (const auto* d = std::get_if<double>(&w)) s.*feld = *d;
                }};
}

Feld ganzzahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
              int SaitenSpiel::* feld)
{
    return Feld{angabe(name, titel, gruppe, ValueKind::Integer, einheit, von, bis),
                [feld](const SaitenSpiel& s) { return Value{static_cast<std::int64_t>(s.*feld)}; },
                [feld](SaitenSpiel& s, const Value& w) {
                    if (const auto* g = std::get_if<std::int64_t>(&w)) s.*feld = static_cast<int>(*g);
                }};
}

Feld schalter(std::string_view name, std::string_view titel, std::string_view gruppe, bool SaitenSpiel::* feld)
{
    return Feld{angabe(name, titel, gruppe, ValueKind::Switch), [feld](const SaitenSpiel& s) { return Value{s.*feld}; },
                [feld](SaitenSpiel& s, const Value& w) {
                    if (const auto* b = std::get_if<bool>(&w)) s.*feld = *b;
                }};
}

template <typename E>
Feld wahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::vector<std::pair<std::string, E>> wahlen,
          E SaitenSpiel::* feld)
{
    ParameterSpec a = angabe(name, titel, gruppe, ValueKind::Choice);
    for (const auto& [n, e] : wahlen) a.choices.push_back(n);
    return Feld{std::move(a),
                [feld, wahlen](const SaitenSpiel& s) {
                    for (const auto& [n, e] : wahlen)
                        if (e == s.*feld) return Value{n};
                    return Value{wahlen.front().first};
                },
                [feld, wahlen](SaitenSpiel& s, const Value& w) {
                    if (const auto* t = std::get_if<std::string>(&w))
                        for (const auto& [n, e] : wahlen)
                            if (n == *t) s.*feld = e;
                }};
}

/// Eine Kurve, die Grenzen aus `richteSaitenSpiel`.
Feld kurve(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, Scale skala, double von,
           double bis, Curve SaitenSpiel::* feld)
{
    ParameterSpec a = angabe(name, titel, gruppe, ValueKind::Curve, einheit, von, bis);
    a.scale = skala;
    return Feld{std::move(a), [feld](const SaitenSpiel& s) { return Value{s.*feld}; },
                [feld](SaitenSpiel& s, const Value& w) {
                    if (const auto* k = std::get_if<Curve>(&w)) s.*feld = *k;
                }};
}

Feld schlaegelZahl(std::string_view name, std::string_view titel, std::string_view einheit, double von, double bis, double ImpulseExciter::* feld)
{
    return Feld{angabe(name, titel, "Excitation", ValueKind::Number, einheit, von, bis),
                [feld](const SaitenSpiel& s) { return Value{s.schlaegel.*feld}; },
                [feld](SaitenSpiel& s, const Value& w) {
                    if (const auto* d = std::get_if<double>(&w)) s.schlaegel.*feld = *d;
                }};
}

/// Alle Werte der Tafel ausser dem Bezug, in ihrer Reihenfolge (Gruppen wie `SaitenSpiel`).
const std::vector<Feld>& felder()
{
    using L = Scale;
    static const std::vector<Feld> f = [] {
        std::vector<Feld> v;
        v.push_back(ganzzahl(kNameNoteMin, "Lowest key", "Keys", "MIDI", kSaitenUmfangMin, kSaitenUmfangMax, &SaitenSpiel::noteMin));
        v.push_back(ganzzahl(kNameNoteMax, "Highest key", "Keys", "MIDI", kSaitenUmfangMin, kSaitenUmfangMax, &SaitenSpiel::noteMax));
        v.push_back(kurve("stringLength", "String length", "String", "m", L::Logarithmic, 0.02, 8.0, &SaitenSpiel::laengeM));
        v.push_back(kurve("stringDiameter", "String diameter", "String", "mm", L::Logarithmic, 0.05, 5.0, &SaitenSpiel::durchmesserMm));  // CL1 a (S183)
        v.push_back(kurve("inharmonicity", "Inharmonicity", "String", "", L::Logarithmic, 1e-7, 0.1, &SaitenSpiel::inharmonizitaet));
        v.push_back(kurve("decay", "Decay", "Decay", "s", L::Logarithmic, 0.01, 120.0, &SaitenSpiel::t60S));
        v.push_back(kurve("lateDecay", "Late decay", "Decay", "s", L::Logarithmic, 0.01, 120.0, &SaitenSpiel::t60SpaetS));
        v.push_back(kurve("highDecay", "High decay", "Decay", "", L::Logarithmic, 0.001, 1.0, &SaitenSpiel::abklingHoch));
        v.push_back(kurve("strings", "Strings", "Course", "", L::Linear, 1.0, 5.0, &SaitenSpiel::chor));
        v.push_back(kurve("detune", "Detune", "Course", "cent", L::Linear, 0.0, 20.0, &SaitenSpiel::verstimmungCent));
        v.push_back(kurve("polarizationAngle", "Polarization angle", "Course", "deg", L::Linear, 0.0, 90.0, &SaitenSpiel::polarisationWinkelGrad));
        v.push_back(kurve("polarizationDetune", "Polarization detune", "Course", "cent", L::Linear, 0.01, 20.0, &SaitenSpiel::polarisationCent));
        v.push_back(kurve("horizontalRatio", "Horizontal ratio", "Course", "", L::Linear, 0.0, 1.0, &SaitenSpiel::waagrechtVerhaeltnis));
        v.push_back(zahl("middleBridgeSplit", "Middle bridge split", "Course", "", 0.0, 0.95, &SaitenSpiel::stegTeilung));
        v.push_back(zahl("middleBridgeCoupling", "Middle bridge coupling", "Course", "", 0.0, 10.0, &SaitenSpiel::mittelstegKopplung));
        v.push_back(schalter("sympathetic", "Other courses resonate", "Course", &SaitenSpiel::mitschwingen));
        v.push_back(zahl("sympatheticCoupling", "Resonance coupling", "Course", "", 0.0, 10.0, &SaitenSpiel::mitschwingKopplung));
        v.push_back(wahl<Anregung>("excitation", "Excitation", "Excitation", {{"mallet", Anregung::Schlaegel}, {"tangent", Anregung::Tangente}},
                                   &SaitenSpiel::anregung));
        v.push_back(kurve("strikePosition", "Strike position", "Excitation", "", L::Linear, 0.0, 1.0, &SaitenSpiel::anschlagStelle));
        v.push_back(schlaegelZahl("malletMass", "Mallet mass", "kg", 1e-4, 10.0, &ImpulseExciter::massKg));
        v.push_back(schlaegelZahl("malletStiffness", "Mallet stiffness", "N/mm^p", 1e-6, 1e9, &ImpulseExciter::q0));
        v.push_back(schlaegelZahl("malletExponent", "Mallet exponent", "", 1.0, 6.0, &ImpulseExciter::p));
        v.push_back(schlaegelZahl("malletHysteresis", "Mallet hysteresis", "", 0.0, 0.999, &ImpulseExciter::eps));
        v.push_back(schlaegelZahl("malletRelaxation", "Mallet relaxation", "s", 0.0, 1.0, &ImpulseExciter::tauS));
        v.push_back(Feld{angabe("malletHuntCrossley", "Hunt–Crossley contact", "Excitation", ValueKind::Switch),
                         [](const SaitenSpiel& s) { return Value{s.schlaegel.huntCrossley}; },
                         [](SaitenSpiel& s, const Value& w) {
                             if (const auto* b = std::get_if<bool>(&w)) s.schlaegel.huntCrossley = *b;
                         }});
        v.push_back(schlaegelZahl("malletDampingHc", "Hunt–Crossley damping", "s/mm", 0.0, 1.0, &ImpulseExciter::lambdaHc));
        v.push_back(zahl("velocityMax", "Speed at full strength", "Excitation", "m/s", 0.01, 20.0, &SaitenSpiel::tempoMax));
        v.push_back(ganzzahl("oversampling", "Oversampling of the contact", "Excitation", "", 1, 256, &SaitenSpiel::ueberabtastung));
        v.push_back(zahl("tangentTravel", "Tangent travel", "Tangent", "mm", 0.01, 10.0, &SaitenSpiel::tangenteWegMm));
        v.push_back(zahl("wholePerSpeaking", "Whole string per speaking part", "Tangent", "", 1.0, 4.0, &SaitenSpiel::ganzJeKlingend));
        v.push_back(kurve("yarnDecay", "Decay under the yarn", "Tangent", "s", L::Logarithmic, 0.01, 10.0, &SaitenSpiel::garnT60S));
        v.push_back(zahl("keyPressureLimit", "Key pressure limit", "Tangent", "cent", 0.0, 100.0, &SaitenSpiel::tastendruckGrenzeCent));
        v.push_back(schalter("damper", "Damper", "Damper", &SaitenSpiel::daempfer));
        v.push_back(kurve("damperDecay", "Damper", "Damper", "s", L::Logarithmic, 0.01, 10.0, &SaitenSpiel::daempferT60S));
        v.push_back(kurve("sliderDecay", "Damper slider", "Damper", "s", L::Logarithmic, 0.01, 10.0, &SaitenSpiel::schieberT60S));
        v.push_back(wahl<Abnahme>("pickup", "Pickup", "Pickups", {{"bridge", Abnahme::Steg}, {"magnetic", Abnahme::Magnetisch}},
                                  &SaitenSpiel::abnahme));
        {
            ParameterSpec l = angabe(kAbnehmerStellen, "Pickup positions", "Pickups", ValueKind::List);
            ParameterSpec e = angabe(kStelle, "Position", "", ValueKind::Number, "x/L", 0.0, 1.0);
            e.defaultValue = 0.1;
            l.fields.push_back(std::move(e));
            l.entriesMin = 0;
            l.entriesMax = 2;
            v.push_back(Feld{std::move(l),
                             [](const SaitenSpiel& s) {
                                 List li;
                                 for (const double x : s.abnehmerStellen)
                                 {
                                     Values w;
                                     w.set(std::string(kStelle), x);
                                     li.entries.push_back(std::move(w));
                                 }
                                 return Value{std::move(li)};
                             },
                             [](SaitenSpiel& s, const Value& w) {
                                 if (const List* li = std::get_if<List>(&w))
                                 {
                                     s.abnehmerStellen.clear();
                                     for (const Values& e : li->entries)
                                         if (const Value* x = e.find(kStelle))
                                             if (const auto* d = std::get_if<double>(x)) s.abnehmerStellen.push_back(*d);
                                 }
                             }});
        }
        v.push_back(schalter("amplifier", "Amplifier", "Amp", &SaitenSpiel::verstaerker));
        return v;
    }();
    return f;
}

/// Belegkraft und Herkunft der Werte ohne Kurve (tafelweit; die Kurven tragen ihre aus der ersten Vorlage); die Quellen
/// stehen je Vorlage (QM1 a, `quellenDerSaite` unten).
void belege(ParameterSpec& a)
{
    const auto setze = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        setze(EvidenceLevel::Open, "clavinet F1-E6, 60 keys (open); dulcimer G2-D6, cimbalom D2-E6 (IC, open)");
    else if (n == "velocityMax")
        setze(EvidenceLevel::Source, "clavinet: key speed \"1 to 4 m/s\" (Gabrielli et al. 2013 p. 11); dulcimer and cimbalom 4 m/s (open)");
    else if (n == "wholePerSpeaking")
        setze(EvidenceLevel::Source, "clavinet: \"the pitch decrease after release is three semitones\" (Gabrielli et al. 2013 p. 6): 2^(3/12)");
    else if (n == "amplifier")
        setze(EvidenceLevel::Source, "shelves -3 dB at 130 Hz, +3 dB at 4 kHz (Gabrielli et al. 2013 p. 6), read as RBJ shelf S = 1 (open)");
    else if (n == kAbnehmerStellen)
        setze(EvidenceLevel::Open, "clavinet 0.10 and 0.30 of the speaking length (after Remaggi et al. 2012: 4 cm and 6.5-18.5 cm, report only)");
    else if (n == "keyPressureLimit")
        setze(EvidenceLevel::Open, "0 until a measurement (IC K1 F-4-1 a)");
    else if (n.rfind("mallet", 0) == 0)
        setze(EvidenceLevel::Open, "dulcimer: 8-12 g (Peterson 2005, report only), stiffness of the Orff mallet (Rucz & Ulveczki 2021, "
                                 "transferred); cimbalom: felt after Stulov at MIDI 40 (transferred); clavinet without mallet");
    else if (n == "middleBridgeSplit")
        setze(EvidenceLevel::Open, "dulcimer and cimbalom 3 : 2 (Peterson 1994, report only)");
    else
        setze(EvidenceLevel::Open, "IC SaitenVorgaben.cpp for each instrument (switch, choice or setting; open)");
}

/// QM1 a: die Quellen eines Werts ohne Kurve in einer Vorlage, sonst die eigene Vorgabe.
std::vector<std::string> quellenIn(const Vorlage& v, std::string_view name)
{
    for (const auto& [n, q] : v.quellen)
        if (n == name) return q;
    return {"lumiviz"};
}

/// QM1 a: die Quellen der Werte ohne Kurve je Instrument nach `Vorgaben.cpp` (die Kurven setzt `mitQuellen` dort).
/// - Clavinet: Tastengeschwindigkeit, drei Halbtoene nach dem Loslassen und Verstaerker nach Gabrielli et al. 2013; die
///   Lagen der Tonabnehmer nach Remaggi et al. 2012 (nur Bericht).
/// - Hackbrett: Masse des Schlaegels nach Peterson 2005, Steife und Exponent vom Orff-Schlaegel nach Rucz & Ulveczki 2021.
/// - Cimbalom: der Filz nach Stulov & Kartofelev 2009 (an MIDI 40 uebertragen), die Masse nach Peterson 2005.
SourcesPerValue quellenDerSaite(std::string_view name)
{
    SourcesPerValue q;
    const auto dazu = [&](std::string_view wert, std::vector<std::string> schluessel) { q.emplace_back(std::string(wert), std::move(schluessel)); };
    if (name == "clavinet_modal")
    {
        for (const std::string_view w : {"velocityMax", "wholePerSpeaking", "amplifier"}) dazu(w, {"gabrielli2013"});
        dazu(kAbnehmerStellen, {"remaggi2012"});
    }
    else if (name == "hammered_dulcimer")
    {
        dazu("malletMass", {"peterson2005"});
        dazu("malletStiffness", {"rucz2021"});
        dazu("malletExponent", {"rucz2021"});
    }
    else if (name == "cimbalom")
    {
        dazu("malletMass", {"peterson2005"});
        for (const std::string_view w : {"malletExponent", "malletRelaxation"}) dazu(w, {"stulov2009"});
        for (const std::string_view w : {"malletStiffness", "malletHysteresis"}) dazu(w, {"kartofelev2014"});  // HS-3 a
    }
    return q;
}

ParameterTable baueTafel(const Vorlage& vorlage)
{
    const SaitenSpiel& vorgabe = vorlage.spiel;
    ParameterTable t;
    t.core = std::string(kKernName);
    t.title = "Struck string";
    t.algorithmVersion = 2;  // S183 (CL1 a): Durchmesser statt Masse, der magnetische Tonabnehmer mit d² gewichtet
    t.noteMin = kSaitenUmfangMin;
    t.noteMax = kSaitenUmfangMax;
    t.groups = {"Keys", "String", "Decay", "Course", "Excitation", "Tangent", "Damper", "Pickups", "Amp", "Output"};
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    for (const Feld& f : felder())
    {
        ParameterSpec a = f.angabe;
        a.defaultValue = f.lies(vorgabe);
        if (a.art == ValueKind::Curve)
        {
            const Curve& k = std::get<Curve>(a.defaultValue);
            a.evidenceLevel = k.evidenceLevel;
            a.origin = k.origin;
            a.sources = k.sources;
        }
        else
        {
            belege(a);
            a.sources = quellenIn(vorlage, a.name);
        }
        a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
        t.values.push_back(std::move(a));
    }
    ParameterSpec bezug = angabe(kBezug, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    bezug.defaultValue = 1.0;
    bezug.evidenceLevel = EvidenceLevel::Calculation;
    bezug.origin = "normiere: peak 0.5 at the middle key of the instrument, level 0 (IK2-10 a)";
    bezug.definesSound = false;
    t.values.push_back(std::move(bezug));
    t.referenceValue = std::string(kBezug);
    t.referenceRounds = 1;
    return t;
}

double spurAmBeginn(const ToneJob& auftrag, std::string_view name, Frames beginn, double ohne)
{
    const Lane* s = findLane(auftrag, name);
    return s != nullptr ? laneValue(*s, beginn, ohne) : ohne;
}

}  // namespace

const std::vector<Vorlage>& vorlagen()
{
    static const std::vector<Vorlage> v = [] {
        std::vector<Vorlage> l = {
            {"clavinet_modal", "Clavinet modal", baueVorgabeClavinet(), true, {}},  // KL2 a: bis zu den Hoerproben neben `clavinet`
            {"hammered_dulcimer", "Hammered dulcimer", baueVorgabeHackbrett(), false, {}},  // nicht `dulcimer` (das LumiViz-Instrument)
            {"cimbalom", "Cimbalom", baueVorgabeCimbalom(), false, {}},
        };
        for (Vorlage& x : l) x.quellen = quellenDerSaite(x.name);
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
        t.info.lanes = {std::string(kSpurSchieber), std::string(kSpurTastendruck), std::string(kSpurAbnehmer)};
        t.info.innerQuantities = {"contact", "release"};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = false;
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const SaiteKern>(spielAus(w)); };
        return t;
    }();
    return typ;
}

Values werteAus(const SaitenSpiel& spiel)
{
    Values w;
    for (const Feld& f : felder()) w.fields.emplace_back(f.angabe.name, f.lies(spiel));
    w.fields.emplace_back(std::string(kBezug), spiel.ausgangBezug);
    return w;
}

SaitenSpiel spielAus(const Values& werte)
{
    SaitenSpiel s;
    for (const Feld& f : felder())
        if (const Value* w = werte.find(f.angabe.name)) f.setze(s, *w);
    if (const Value* w = werte.find(kBezug))
        if (const auto* d = std::get_if<double>(w)) s.ausgangBezug = *d;
    // die Regel L11 und die Grenzen der Zahlen, die die Tafel nicht kennt (wie IC)
    richteSaitenSpiel(s, s);
    return s;
}

AbnehmerWahl abnehmerWahlAus(double wert)
{
    const int i = std::clamp(static_cast<int>(std::lround(wert)), 0, 3);
    constexpr AbnehmerWahl kWahlen[4] = {AbnehmerWahl::Beide, AbnehmerWahl::Steg, AbnehmerWahl::Mitte, AbnehmerWahl::Gegenphase};
    return kWahlen[i];
}

SaitenAnschlag anschlagAus(const SaitenSpiel& spiel, const ToneJob& auftrag)
{
    (void)spiel;
    SaitenAnschlag a;
    a.rate = static_cast<int>(auftrag.rate);
    a.stufe = auftrag.velocityLevel;
    if (auftrag.notes.empty()) return a;
    const ChainNote& n = auftrag.notes.front();
    a.note = n.note;
    a.hz = n.hz;
    a.halten = n.end - n.start;
    a.gedaempft = true;  // Sustain steht in der Planung (die Note haelt laenger)
    a.schieber = spurAmBeginn(auftrag, kSpurSchieber, n.start, 0.0);
    a.tastendruckCent = spurAmBeginn(auftrag, kSpurTastendruck, n.start, 0.0);
    a.abnehmerWahl = abnehmerWahlAus(spurAmBeginn(auftrag, kSpurAbnehmer, n.start, 0.0));
    a.mitschwingen = false;  // nur je Clip (Rechenweg Clip, 31e/34k)
    return a;
}

SaiteKern::SaiteKern(SaitenSpiel spiel) : m_spiel(std::move(spiel)) {}

Frames SaiteKern::tail(const ToneJob& auftrag, Frames hoechstens) const
{
    if (auftrag.notes.empty()) return std::min<Frames>(hoechstens, 1);
    const SaitenAnschlag a = anschlagAus(m_spiel, auftrag);
    return std::clamp<Frames>(saitenNachklang(m_spiel, a, hoechstens), 1, std::max<Frames>(1, hoechstens));
}

void SaiteKern::compute(const ToneJob& auftrag, std::vector<float>& ton, InnerQuantities* innere) const
{
    if (auftrag.notes.empty())
    {
        ton.assign(static_cast<std::size_t>(std::max<Frames>(0, auftrag.frames)), 0.0f);
        return;
    }
    const auto will = [&](std::string_view name) {
        return innere != nullptr && std::find(innere->requested.begin(), innere->requested.end(), name) != innere->requested.end();
    };
    const bool messen = will("contact") || will("release");
    SaitenMessung messung;
    rechneSaitenTon(m_spiel, anschlagAus(m_spiel, auftrag), ton, auftrag.frames, messen ? &messung : nullptr);
    if (will("contact")) innere->result.push_back(InnerQuantity{"contact", "s, N", {messung.kontaktS, messung.kraftSpitzeN}});
    if (will("release")) innere->result.push_back(InnerQuantity{"release", "Hz", {messung.hzNachLoslassen}});
}

}  // namespace lumi::kern::saite
