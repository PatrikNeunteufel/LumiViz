/**
 * @file ZupfKern.cpp
 * @brief InstrumentModels, Kern `pluckedString` Rechenfassung 2: Tafel, Werte ↔ Spiel, Adapter, Vorlagen (34k-7d-4 (c);
 *        Herleitung im Kopf von `ZupfKern.hpp`). Die Fassung aus IC (Rechenfassung 1) stand hier bis S224 (ZB1 a).
 */
#include "InstrumentModels/pluck/PluckCore.hpp"

#include "InstrumentModels/pluck/Flageolet.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <utility>

namespace lumi::core_models::zupf
{

namespace
{

constexpr int kUmfangMin = 21;   // A0
constexpr int kUmfangMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kSatz = "stringSet";
constexpr std::string_view kBundlos = "fretless";
/// GS-4-2 a (S261): je Chor der Stegpunkt des Koerpers; nicht in den Abhaengigkeiten der Umlauf-Tafel (der Ort am Steg aendert
/// die Saite nicht — die Tafel rechnet am starren Steg)
constexpr std::string_view kStegpunkte = "bridgeKeys";
constexpr std::string_view kKraftWahl = "pluckBy";
constexpr std::string_view kWahlAuslenkung = "displacement";
constexpr std::string_view kWahlKraft = "force";
constexpr std::string_view kLautenzug = "buffStop";
constexpr std::string_view kWahlAus = "off";
constexpr std::string_view kWahlAn = "on";
constexpr std::string_view kMechanik = "pedalMechanism";
constexpr std::string_view kWahlKeine = "none";
constexpr std::string_view kWahlHarfe = "harp";
/// Die sieben Pedale in der Reihenfolge von `Pedale`.
constexpr std::string_view kPedalNamen[] = {"pedalC", "pedalD", "pedalE", "pedalF", "pedalG", "pedalA", "pedalB"};
/// S304 (RG1 a): traegt das Instrument Register?
constexpr std::string_view kRegisterWahl = "registers";
constexpr std::string_view kWahlCembalo = "harpsichord";
constexpr std::string_view kMitschwingen = "sympatheticStrings";
/// Die Wahlen in der Reihenfolge von `Mitschwingen`.
constexpr std::string_view kMitschwingenWahlen[] = {"none", "openStrings", "octavesFifthsFourths", "registers"};

/// Die Gruppen der Tafel in ihrer Reihenfolge (`werteAus` schreibt in derselben).
constexpr std::string_view kGruppen[] = {"Keys", "Strings", "Pluck", "Left hand", "Articulation", "Sympathetic strings", "Pedals", "Key knock", "Registers", "Buff stop", "Tunable", "Output"};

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

/// Ein Wert eines Spiels (oder eines Eintrags einer Liste) in der Tafel: Angabe, Lesen, Setzen.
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

Feld<ZupfSpiel> kurve(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von,
                      double bis, Scale skala, Curve ZupfSpiel::* feld)
{
    Feld<ZupfSpiel> f{angabe(name, titel, gruppe, ValueKind::Curve, einheit, von, bis), [feld](const ZupfSpiel& s) { return Value{s.*feld}; },
                      [feld](ZupfSpiel& s, const Value& w) {
                          if (const auto* k = std::get_if<Curve>(&w)) s.*feld = *k;
                      }};
    f.angabe.scale = skala;
    return f;
}

/// Eine Saite des Satzes als Eintrag der Liste `stringSet`.
struct Satzsaite
{
    int chor = 0;
    int leer = 40;
    int oktave = 0;
    double laengenFaktor = 1.0;
    double zug = 70.0, masse = 5e-4, biegesteife = 0.0, verlustBiegung = 0.0, verlustInnen = 0.0, verlustLuft = 0.0, durchmesser = 0.0,
           dichte = 0.0;
};

const std::vector<Feld<Satzsaite>>& satzFelder()
{
    static const std::vector<Feld<Satzsaite>> f = {
        ganzzahl<Satzsaite>("course", "Course (from the lowest, as the app counts strings)", "", "", 0, 31, &Satzsaite::chor),
        ganzzahl<Satzsaite>("open", "Open string", "", "MIDI", kUmfangMin, kUmfangMax, &Satzsaite::leer),
        ganzzahl<Satzsaite>("octave", "Above the course", "", "semitones", 0, 24, &Satzsaite::oktave),
        zahl<Satzsaite>("lengthFactor", "Length factor (unison detuning)", "", "", 0.9, 1.1, &Satzsaite::laengenFaktor),
        zahl<Satzsaite>("tension", "Tension", "", "N", 0.1, 5000.0, &Satzsaite::zug),
        zahl<Satzsaite>("mass", "Mass per length", "", "kg/m", 1e-7, 1.0, &Satzsaite::masse),
        zahl<Satzsaite>("bendingStiffness", "Bending stiffness EI", "", "N m²", 0.0, 1.0, &Satzsaite::biegesteife),
        zahl<Satzsaite>("lossBending", "Loss factor of bending η_B", "", "", 0.0, 1.0, &Satzsaite::verlustBiegung),
        zahl<Satzsaite>("lossInternal", "Internal loss η_F (Valette)", "", "", 0.0, 1.0, &Satzsaite::verlustInnen),
        zahl<Satzsaite>("lossAir", "Air loss η_A (Valette)", "", "1/s", 0.0, 100.0, &Satzsaite::verlustLuft),
        zahl<Satzsaite>("diameter", "Diameter (monofilament; 0 = Valette)", "", "m", 0.0, 0.01, &Satzsaite::durchmesser),
        zahl<Satzsaite>("density", "Density (monofilament)", "", "kg/m³", 0.0, 30000.0, &Satzsaite::dichte),
    };
    return f;
}

List satzAlsListe(const Saitensatz& satz)
{
    List l;
    for (std::size_t c = 0; c < satz.choere.size(); ++c)
        for (const Chorsaite& cs : satz.choere[c].saiten)
        {
            const Satzsaite x{static_cast<int>(c), satz.choere[c].leer, cs.oktave, cs.laengenFaktor, cs.werte.zug, cs.werte.masse,
                              cs.werte.biegesteife, cs.werte.verlustBiegung, cs.werte.verlustInnen, cs.werte.verlustLuft,
                              cs.werte.durchmesser, cs.werte.dichte};
            Values e;
            for (const Feld<Satzsaite>& f : satzFelder()) e.fields.emplace_back(f.angabe.name, f.lies(x));
            l.entries.push_back(std::move(e));
        }
    return l;
}

/// Die Choere aus der Liste (nach `course`, je Chor die Saiten in der Reihenfolge der Liste); Mensur und Buende setzt der
/// Rufer.
std::vector<Saitenchor> choereAus(const List& l)
{
    std::map<int, Saitenchor> choere;
    for (const Values& e : l.entries)
    {
        Satzsaite x;
        for (const Feld<Satzsaite>& f : satzFelder())
            if (const Value* w = e.find(f.angabe.name)) f.setze(x, *w);
        Saitenchor& c = choere[x.chor];
        c.leer = x.leer;
        c.stegTaste = x.leer;  // GS-4-2 a: bis `bridgeKeys` (steht in der Tafel danach) anderes sagt
        Chorsaite cs;
        cs.werte = {x.zug, x.masse, x.biegesteife, x.verlustBiegung, x.verlustInnen, x.verlustLuft, x.durchmesser, x.dichte};
        cs.oktave = x.oktave;
        cs.laengenFaktor = x.laengenFaktor;
        c.saiten.push_back(cs);
    }
    std::vector<Saitenchor> v;
    for (auto& [_, c] : choere) v.push_back(std::move(c));
    return v;
}

/// GS-4-2 a: ein Eintrag der Liste `bridgeKeys` — der Chor und die Taste seines Stegpunkts am Koerper.
struct Stegpunkt
{
    int chor = 0;
    int taste = 40;
};

const std::vector<Feld<Stegpunkt>>& stegpunktFelder()
{
    static const std::vector<Feld<Stegpunkt>> f = {
        ganzzahl<Stegpunkt>("course", "Course (from the lowest, as the app counts strings)", "", "", 0, 31, &Stegpunkt::chor),
        ganzzahl<Stegpunkt>("bridgeKey", "Bridge point of the body (its key)", "", "MIDI", kUmfangMin, kUmfangMax, &Stegpunkt::taste),
    };
    return f;
}

List stegpunkteAlsListe(const Saitensatz& satz)
{
    List l;
    for (std::size_t c = 0; c < satz.choere.size(); ++c)
    {
        const Stegpunkt x{static_cast<int>(c), satz.choere[c].stegTaste};
        Values e;
        for (const Feld<Stegpunkt>& f : stegpunktFelder()) e.fields.emplace_back(f.angabe.name, f.lies(x));
        l.entries.push_back(std::move(e));
    }
    return l;
}

/// Setzt die Stegpunkte der genannten Choere; ein Chor ohne Eintrag haengt an seiner leeren Saite (aus `stringSet`).
void stegpunkteAus(const List& l, Saitensatz& satz)
{
    for (const Values& e : l.entries)
    {
        Stegpunkt x;
        for (const Feld<Stegpunkt>& f : stegpunktFelder())
            if (const Value* w = e.find(f.angabe.name)) f.setze(x, *w);
        if (x.chor >= 0 && static_cast<std::size_t>(x.chor) < satz.choere.size()) satz.choere[static_cast<std::size_t>(x.chor)].stegTaste = x.taste;
    }
}

/// Alle Werte des Spiels in der Reihenfolge der Tafel (Gruppe fuer Gruppe), ausser dem Bezug.
const std::vector<Feld<ZupfSpiel>>& felder()
{
    static const std::vector<Feld<ZupfSpiel>> f = [] {
        std::vector<Feld<ZupfSpiel>> v = {
            ganzzahl<ZupfSpiel>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &ZupfSpiel::noteMin),
            ganzzahl<ZupfSpiel>(kNameNoteMax, "Highest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &ZupfSpiel::noteMax),
            kurve("stringLength", "String length per key", "Strings", "m", 0.01, 10.0, Scale::Linear, &ZupfSpiel::laenge),
            kurve("stringTension", "String tension per key", "Strings", "N", 0.1, 5000.0, Scale::Linear, &ZupfSpiel::zug),
            kurve("stringMass", "Mass per length per key", "Strings", "kg/m", 1e-7, 1.0, Scale::Linear, &ZupfSpiel::masse),
            kurve("bendingStiffness", "Bending stiffness EI per key", "Strings", "N m²", 0.0, 1.0, Scale::Linear, &ZupfSpiel::biegesteife),
            kurve("lossBending", "Loss factor of bending η_B per key", "Strings", "", 0.0, 1.0, Scale::Linear, &ZupfSpiel::verlustBiegung),
            kurve("lossInternal", "Internal loss η_F per key (Valette)", "Strings", "", 0.0, 1.0, Scale::Linear, &ZupfSpiel::verlustInnen),
            kurve("lossAir", "Air loss η_A per key (Valette)", "Strings", "1/s", 0.0, 100.0, Scale::Linear, &ZupfSpiel::verlustLuft),
            kurve("stringDiameter", "Diameter per key (monofilament; 0 = Valette)", "Strings", "m", 0.0, 0.01, Scale::Linear,
                  &ZupfSpiel::durchmesser),
            kurve("stringDensity", "Density per key (monofilament)", "Strings", "kg/m³", 0.0, 30000.0, Scale::Linear, &ZupfSpiel::dichte),
        };
        Feld<ZupfSpiel> satz{angabe(kSatz, "String set", "Strings", ValueKind::List),
                             [](const ZupfSpiel& s) { return Value{satzAlsListe(s.satz)}; },
                             [](ZupfSpiel& s, const Value& w) {
                                 if (const List* l = std::get_if<List>(&w)) s.satz.choere = choereAus(*l);
                             }};
        for (const Feld<Satzsaite>& e : satzFelder())
        {
            ParameterSpec a = e.angabe;
            a.defaultValue = e.lies(Satzsaite{});
            satz.angabe.fields.push_back(std::move(a));
        }
        satz.angabe.entriesMin = 0;
        satz.angabe.entriesMax = 64;
        v.push_back(std::move(satz));
        // GS-4-2 a (S261): nach `stringSet` (das die Stegpunkte auf die leeren Saiten setzt), nicht in den Abhaengigkeiten der
        // Umlauf-Tafel
        Feld<ZupfSpiel> steg{angabe(kStegpunkte, "Bridge point per course", "Strings", ValueKind::List),
                             [](const ZupfSpiel& s) { return Value{stegpunkteAlsListe(s.satz)}; },
                             [](ZupfSpiel& s, const Value& w) {
                                 if (const List* l = std::get_if<List>(&w)) stegpunkteAus(*l, s.satz);
                             }};
        for (const Feld<Stegpunkt>& e : stegpunktFelder())
        {
            ParameterSpec a = e.angabe;
            a.defaultValue = e.lies(Stegpunkt{});
            steg.angabe.fields.push_back(std::move(a));
        }
        steg.angabe.entriesMin = 0;
        steg.angabe.entriesMax = 64;
        v.push_back(std::move(steg));
        v.push_back(Feld<ZupfSpiel>{angabe("scaleLength", "Scale length", "Strings", ValueKind::Number, "m", 0.0, 2.0),
                                    [](const ZupfSpiel& s) { return Value{s.satz.mensur}; },
                                    [](ZupfSpiel& s, const Value& w) {
                                        if (const auto* d = std::get_if<double>(&w)) s.satz.mensur = *d;
                                    }});
        v.push_back(Feld<ZupfSpiel>{angabe("frets", "Frets", "Strings", ValueKind::Integer, "", 0, 36),
                                    [](const ZupfSpiel& s) { return Value{static_cast<std::int64_t>(s.satz.buende)}; },
                                    [](ZupfSpiel& s, const Value& w) {
                                        if (const auto* g = std::get_if<std::int64_t>(&w)) s.satz.buende = static_cast<int>(*g);
                                    }});
        // 34k-8b (ZG2 a): ohne Buende — fuer die Planung der App (Saitensatz), nicht fuer die Umlauf-Tafel (`kBundlos` steht nicht
        // in deren Abhaengigkeiten)
        v.push_back(Feld<ZupfSpiel>{angabe(kBundlos, "Fretless", "Strings", ValueKind::Switch),
                                    [](const ZupfSpiel& s) { return Value{s.satz.bundlos}; },
                                    [](ZupfSpiel& s, const Value& w) {
                                        if (const auto* b = std::get_if<bool>(&w)) s.satz.bundlos = *b;
                                    }});
        Feld<ZupfSpiel> mechanik{angabe(kMechanik, "Pedals that shorten the strings", "Strings", ValueKind::Choice),
                                 [](const ZupfSpiel& s) { return Value{std::string(s.hatPedale ? kWahlHarfe : kWahlKeine)}; },
                                 [](ZupfSpiel& s, const Value& w) {
                                     if (const auto* t = std::get_if<std::string>(&w)) s.hatPedale = *t == kWahlHarfe;
                                 }};
        mechanik.angabe.choices = {std::string(kWahlKeine), std::string(kWahlHarfe)};
        v.push_back(std::move(mechanik));
        v.push_back(kurve("pluckPoint", "Plucking point per key (from the bridge)", "Pluck", "m", 0.001, 5.0, Scale::Linear, &ZupfSpiel::zupfort));
        Feld<ZupfSpiel> wahl{angabe(kKraftWahl, "Pluck by", "Pluck", ValueKind::Choice),
                             [](const ZupfSpiel& s) { return Value{std::string(s.kraftGegeben ? kWahlKraft : kWahlAuslenkung)}; },
                             [](ZupfSpiel& s, const Value& w) {
                                 if (const auto* t = std::get_if<std::string>(&w)) s.kraftGegeben = *t == kWahlKraft;
                             }};
        wahl.angabe.choices = {std::string(kWahlAuslenkung), std::string(kWahlKraft)};
        v.push_back(std::move(wahl));
        v.push_back(zahl<ZupfSpiel>("pluckDisplacement", "Displacement at release (level 0)", "Pluck", "m", 1e-6, 0.05, &ZupfSpiel::auslenkung));
        v.push_back(kurve("pluckForce", "Force at release per key (level 0)", "Pluck", "N", 1e-4, 1000.0, Scale::Logarithmic, &ZupfSpiel::kraft));
        v.push_back(zahl<ZupfSpiel>("levelPerStep", "Displacement or force per level", "Pluck", "dB/dB", 0.0, 2.0, &ZupfSpiel::pegelJeStufe));
        v.push_back(zahl<ZupfSpiel>("tiltPerStep", "Tilt per level around 1 kHz", "Pluck", "dB/oct/dB", -1.0, 1.0, &ZupfSpiel::neigungJeStufe));
        v.push_back(zahl<ZupfSpiel>("pluckAngle", "Angle at release", "Pluck", "°", 0.0, 90.0, &ZupfSpiel::winkelGrad));
        v.push_back(zahl<ZupfSpiel>("fingerWidth", "Width of finger or plectrum", "Pluck", "m", 0.0, 0.05, &ZupfSpiel::breite));
        v.push_back(zahl<ZupfSpiel>("releaseSpeed", "Speed at release (level 0)", "Pluck", "m/s", 0.0, 20.0, &ZupfSpiel::tempo));
        v.push_back(zahl<ZupfSpiel>("dampingTime", "Damping at the end of the note (−60 dB)", "Pluck", "s", 1e-3, 10.0, &ZupfSpiel::daempfenS));
        // 34k-8c (ZG3 b): die linke Hand — Slide und Vibrato am Saitensatz (Harfe und Cembalo lesen sie nicht)
        v.push_back(zahl<ZupfSpiel>("slideTime", "Slide time per semitone", "Left hand", "ms", kGlideMsMin, kGlideMsMax, &ZupfSpiel::gleitMsJeHalbton));
        v.push_back(zahl<ZupfSpiel>("slideLoss", "Slide: loss at the end of the string per slide", "Left hand", "dB", 0.0, 20.0, &ZupfSpiel::slideVerlustDb));
        v.push_back(zahl<ZupfSpiel>("vibratoRate", "Vibrato rate", "Left hand", "Hz", 0.1, 20.0, &ZupfSpiel::vibratoHz));
        v.push_back(zahl<ZupfSpiel>("vibratoOnset", "Vibrato onset", "Left hand", "ms", 0.0, 1000.0, &ZupfSpiel::vibratoEinsatzMs));
        // 34k-8d: die Artikulationen am Saitensatz (Harfe und Cembalo lesen sie nicht); nicht in den Abhaengigkeiten der Umlauf-Tafel
        v.push_back(zahl<ZupfSpiel>("upLevel", "Up level: offset of the pluck level against down", "Articulation", "dB", -40.0, 0.0, &ZupfSpiel::aufPegelDb));
        v.push_back(zahl<ZupfSpiel>("palmMute", "Palm mute (rho = Mute²)", "Articulation", "", 0.0, 3.0, &ZupfSpiel::palmMute));
        v.push_back(zahl<ZupfSpiel>("palmMuteFrom", "Palm mute: hand from (from the bridge)", "Articulation", "m", 0.0, 0.2, &ZupfSpiel::palmMuteVon));
        v.push_back(zahl<ZupfSpiel>("palmMuteTo", "Palm mute: hand to (from the bridge)", "Articulation", "m", 0.0, 0.2, &ZupfSpiel::palmMuteBis));
        v.push_back(zahl<ZupfSpiel>("harmonicTouch", "Harmonic: finger on the node (rho = R / z0)", "Articulation", "", 0.0, 10.0, &ZupfSpiel::flageolettDruck));
        v.push_back(zahl<ZupfSpiel>("harmonicPadWidth", "Harmonic: width of the fingertip", "Articulation", "m", 0.0, 0.05, &ZupfSpiel::flageolettKuppe));
        v.push_back(kurve("action", "Action per open string (above the fret plane at the reference fret)", "Articulation", "m", 0.0, 0.02, Scale::Linear,
                          &ZupfSpiel::saitenlage));
        v.push_back(zahl<ZupfSpiel>("actionNut", "Action at the nut (above the fret plane)", "Articulation", "m", 0.0, 0.005, &ZupfSpiel::saitenlageSattel));
        v.push_back(zahl<ZupfSpiel>("actionAt", "Action measured at", "Articulation", "semitones", 1.0, 24.0, &ZupfSpiel::saitenlageBei));
        v.push_back(zahl<ZupfSpiel>("legatoSpeed", "Hammer-on: speed of the finger", "Articulation", "m/s", 0.01, 20.0, &ZupfSpiel::legatoTempo));
        v.push_back(zahl<ZupfSpiel>("tapSpeed", "Tapping: speed of the finger", "Articulation", "m/s", 0.01, 20.0, &ZupfSpiel::tappingTempo));
        v.push_back(zahl<ZupfSpiel>("pullOffDepth", "Pull-off: displacement at the old fret", "Articulation", "m", 0.0, 0.01, &ZupfSpiel::pullOffTiefe));
        v.push_back(zahl<ZupfSpiel>("pullOffAngle", "Pull-off: angle against the soundboard normal", "Articulation", "°", 0.0, 90.0, &ZupfSpiel::pullOffWinkel));
        Feld<ZupfSpiel> mit{angabe(kMitschwingen, "Sympathetic strings", "Sympathetic strings", ValueKind::Choice),
                            [](const ZupfSpiel& s) { return Value{std::string(kMitschwingenWahlen[static_cast<std::size_t>(s.mitschwingen)])}; },
                            [](ZupfSpiel& s, const Value& w) {
                                if (const auto* t = std::get_if<std::string>(&w))
                                    for (std::size_t i = 0; i < std::size(kMitschwingenWahlen); ++i)
                                        if (*t == kMitschwingenWahlen[i]) s.mitschwingen = static_cast<Mitschwingen>(i);
                            }};
        for (const std::string_view w : kMitschwingenWahlen) mit.angabe.choices.emplace_back(w);
        v.push_back(std::move(mit));
        // LS3-2-2 a (S254): die Grenze der Kopplung der mitschwingenden Saiten an den Koerper
        v.push_back(zahl<ZupfSpiel>("sympatheticModesUpTo", "Sympathetic strings: body modes up to (20000 = all)", "Sympathetic strings", "Hz", 500.0,
                                    kMitschwingenAlleHz, &ZupfSpiel::mitschwingenBisHz));
        static constexpr std::string_view kPedalTitel[] = {"C", "D", "E", "F", "G", "A", "B"};
        for (std::size_t i = 0; i < std::size(kPedalNamen); ++i)
            v.push_back(Feld<ZupfSpiel>{angabe(kPedalNamen[i], std::string(kPedalTitel[i]) + " (−1 flat, 0 natural, +1 sharp)", "Pedals", ValueKind::Integer, "", -1, 1),
                                        [i](const ZupfSpiel& s) { return Value{static_cast<std::int64_t>(s.pedale[i])}; },
                                        [i](ZupfSpiel& s, const Value& w) {
                                            if (const auto* g = std::get_if<std::int64_t>(&w)) s.pedale[i] = std::clamp(static_cast<int>(*g), -1, 1);
                                        }});
        v.push_back(zahl<ZupfSpiel>("knockImpulse", "Impulse on the soundboard (level 0; 0 = none)", "Key knock", "N s", 0.0, 1.0, &ZupfSpiel::stossImpuls));
        v.push_back(zahl<ZupfSpiel>("knockWidth", "Width (standard deviation)", "Key knock", "s", 1e-4, 0.01, &ZupfSpiel::stossBreite));
        v.push_back(zahl<ZupfSpiel>("knockPerStep", "Impulse per level", "Key knock", "dB/dB", 0.0, 4.0, &ZupfSpiel::stossJeStufe));
        // S304 (GZ12 a, RG1 a bis RG3 a): die Register des Cembalos; die Schalter tragen die Namen ihrer Spuren
        Feld<ZupfSpiel> reg{angabe(kRegisterWahl, "Registers and manuals", "Registers", ValueKind::Choice),
                            [](const ZupfSpiel& s) { return Value{std::string(s.hatRegister ? kWahlCembalo : kWahlKeine)}; },
                            [](ZupfSpiel& s, const Value& w) {
                                if (const auto* t = std::get_if<std::string>(&w)) s.hatRegister = *t == kWahlCembalo;
                            }};
        reg.angabe.choices = {std::string(kWahlKeine), std::string(kWahlCembalo)};
        v.push_back(std::move(reg));
        v.push_back(ganzzahl<ZupfSpiel>(kRegisterNamen[0], "8' back drawn (lower manual)", "Registers", "", 0, 1, &ZupfSpiel::achtHinten));
        v.push_back(ganzzahl<ZupfSpiel>(kRegisterNamen[1], "8' front drawn (upper manual)", "Registers", "", 0, 1, &ZupfSpiel::achtVorn));
        v.push_back(ganzzahl<ZupfSpiel>(kRegisterNamen[2], "4' drawn (lower manual)", "Registers", "", 0, 1, &ZupfSpiel::vierfuss));
        v.push_back(ganzzahl<ZupfSpiel>(kRegisterNamen[3], "Coupler: the lower manual plays the upper too", "Registers", "", 0, 1, &ZupfSpiel::koppel));
        v.push_back(zahl<ZupfSpiel>("frontOffset", "8' front: plucks farther from the nut by", "Registers", "m", 0.0, 0.1, &ZupfSpiel::vornVersatz));
        v.push_back(zahl<ZupfSpiel>("frontDetune", "8' front: detuning against the back", "Registers", "cents", -20.0, 20.0, &ZupfSpiel::vornCent));
        v.push_back(zahl<ZupfSpiel>("fourForce", "4': force against the 8' of the key", "Registers", "dB", -40.0, 12.0, &ZupfSpiel::vierKraftDb));
        v.push_back(kurve("fourPluckPoint", "4': plucking point per key (from the bridge)", "Registers", "m", 0.001, 5.0, Scale::Linear, &ZupfSpiel::vierZupfort));
        v.push_back(kurve("fourLength", "4': string length per key", "Registers", "m", 0.01, 10.0, Scale::Linear, &ZupfSpiel::vierLaenge));
        v.push_back(kurve("fourTension", "4': string tension per key", "Registers", "N", 0.1, 5000.0, Scale::Linear, &ZupfSpiel::vierZug));
        v.push_back(kurve("fourMass", "4': mass per length per key", "Registers", "kg/m", 1e-7, 1.0, Scale::Linear, &ZupfSpiel::vierMasse));
        v.push_back(kurve("fourStiffness", "4': bending stiffness EI per key", "Registers", "N m²", 0.0, 1.0, Scale::Linear, &ZupfSpiel::vierBiegesteife));
        v.push_back(kurve("fourLossBending", "4': loss factor of bending η_B per key", "Registers", "", 0.0, 1.0, Scale::Linear, &ZupfSpiel::vierVerlustBiegung));
        v.push_back(kurve("fourDiameter", "4': diameter per key", "Registers", "m", 0.0, 0.01, Scale::Linear, &ZupfSpiel::vierDurchmesser));
        v.push_back(kurve("fourDensity", "4': density per key", "Registers", "kg/m³", 0.0, 30000.0, Scale::Linear, &ZupfSpiel::vierDichte));
        Feld<ZupfSpiel> zug{angabe(kLautenzug, "Buff stop (lute stop)", "Buff stop", ValueKind::Choice),
                            [](const ZupfSpiel& s) { return Value{std::string(s.lautenzug ? kWahlAn : kWahlAus)}; },
                            [](ZupfSpiel& s, const Value& w) {
                                if (const auto* t = std::get_if<std::string>(&w)) s.lautenzug = *t == kWahlAn;
                            }};
        zug.angabe.choices = {std::string(kWahlAus), std::string(kWahlAn)};
        v.push_back(std::move(zug));
        v.push_back(zahl<ZupfSpiel>("buffResistance", "Resistance of the pad", "Buff stop", "N s/m", 0.01, 10000.0, &ZupfSpiel::filzWiderstand));
        v.push_back(zahl<ZupfSpiel>("buffDistance", "Distance from the nut", "Buff stop", "m", 1e-5, 0.005, &ZupfSpiel::filzAbstand));
        Feld<ZupfSpiel> umlauf{umlaufTafelAngabe(),
                               [](const ZupfSpiel& s) { return Value{umlaufTafelListe(s.umlauf)}; },
                               [](ZupfSpiel& s, const Value& w) {
                                   if (const List* l = std::get_if<List>(&w)) s.umlauf = umlaufTafelEintraege(*l);
                               }};
        umlauf.angabe.group = "Tunable";
        v.push_back(std::move(umlauf));
        Feld<ZupfSpiel> vier{umlaufTafelAngabe(),
                             [](const ZupfSpiel& s) { return Value{umlaufTafelListe(s.vierUmlauf)}; },
                             [](ZupfSpiel& s, const Value& w) {
                                 if (const List* l = std::get_if<List>(&w)) s.vierUmlauf = umlaufTafelEintraege(*l);
                             }};
        vier.angabe.name = std::string(kVierfussTafel);
        vier.angabe.title = "Loop filter table of the 4' strings";
        vier.angabe.origin = "tuned from the 4' strings like the loop filter table, per key; empty without registers (RG1 a)";
        vier.angabe.group = "Tunable";
        vier.angabe.entriesMin = 0;
        v.push_back(std::move(vier));
        return v;
    }();
    return f;
}

/// Belegkraft und Herkunft der Vorgaben, die keine Kurve sind (tafelweit, der Text nennt die fuenf Instrumente).
void belege(ParameterSpec& a)
{
    const auto setze = [&](EvidenceLevel b, std::string h) {
        a.evidenceLevel = b;
        a.origin = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        setze(EvidenceLevel::Source, "harpsichord FF–f3 (Taskin 1769), concert harp the keys with a bridge point 25–104 (KQ22 a), guitar, lute, "
                                  "oud from the lowest open string to the highest fret of the highest");
    else if (n == kSatz || n == "scaleLength" || n == "frets")
        setze(EvidenceLevel::Source, "guitar: Woodhouse et al. 2012 Tab. I set (a) nylon, scale 650 mm, 19 frets; lute: 8 courses in G after "
                                  "Woodhouse & Lynch-Aird 2019 Tab. II, 625 mm, 12 frets, unison ±2 cent; oud: D'Addario EJ95A, 600 mm "
                                  "(assumption), 12 frets, unison ±1.5 cent (GZ1-1 a, KQ4 a, KQ5 a); empty for harp and harpsichord");
    else if (n == kStegpunkte)
        setze(EvidenceLevel::Calculation, "the bridge point of the body each course hangs on: its open string in standard tuning; a retuned "
                                    "string stays at the place of its string (guitar in D: the sixth at the bridge point of E2, "
                                    "GS-4-2 a); empty for harp and harpsichord");
    else if (n == kKraftWahl)
        setze(EvidenceLevel::Source, "the harpsichord's plectrum releases at a force, not a displacement (GZ13 a, Perng 2011); the others by "
                                  "displacement");
    else if (n == kMitschwingen)
        setze(EvidenceLevel::Calculation, "strings that are not played but hang on the body: guitar, lute, oud the other strings of the set, "
                                    "open; harp the strings that sound 0, 5 or 7 semitones (modulo 12) from the note under the pedals (GZ8 a, PD2 a: "
                                    "within 0.40 LU and 1.1 dB of all 46); "
                                    "harpsichord the strings of the key whose stop is off, damped with the note (GZ8 a, RG1 a)");
    else if (n == "pluckDisplacement")
        setze(EvidenceLevel::Source, "guitar 4 mm at 16 cm (Pavlidou 1997 after Scherrer 2013 Tab. 2.1, GZ6 a); lute, oud 4 mm (transferred from "
                                  "the guitar, LI3 a); "
                                  "harp 4 mm (Chadefaux et al. 2012)");
    else if (n == "levelPerStep")
        setze(EvidenceLevel::Measured, "guitar 1 (GZ6 a, Iowa MIS); harp 1 (ZD1 a, ZD1-1 a: VCSL f against mf); lute, oud 1 (transferred, "
                                    "ZD2 a); harpsichord 1/18 — 1 dB less down to pp (GZ10 a)");
    else if (n == "tiltPerStep")
        setze(EvidenceLevel::Measured, "guitar 0.16 dB per octave per dB level around 1 kHz (GZ6 a, fitted to Iowa MIS); lute, oud 0.16 "
                                    "(transferred, ZD2 a); harp 0 (ZD1-1 a: VCSL, not separable from 0, k −0.15 … +0.06); harpsichord 0");
    else if (n == "pluckAngle")
        setze(EvidenceLevel::Source, "harpsichord 20° (Chadefaux et al. 2013 Tab. 1: 20 ± 1° fast); harp 25° (Chadefaux et al. 2012); guitar, "
                                  "lute, oud 30° (rest/free stroke after Scherrer & Depalle)");
    else if (n == "fingerWidth")
        setze(EvidenceLevel::Source, "7.5 mm (Woodhouse 2012) for guitar, lute, oud, harp; harpsichord 3 mm (plectrum, assumption)");
    else if (n == "releaseSpeed")
        setze(EvidenceLevel::Source, "harp 2 m/s at release (Chadefaux et al. 2012), as a distributed impulse over the triangle; the others 0");
    else if (n == kMechanik)
        setze(EvidenceLevel::Source, "concert harp: seven pedals, each string in flat, natural or sharp (PD1 a); none for the others");
    else if (a.group == "Pedals")
        setze(EvidenceLevel::Open, "the pedal diagram, fixed for the note: which string plays the key and how the others are tuned (PD2 a, PD3 a); "
                                 "C major unless set");
    else if (n == "knockImpulse")
        setze(EvidenceLevel::Measured, "harpsichord 3.8 mN s at ff at the bridge point of the key, vertical (GZ10 a, KQ30 a, KQ75 a: fitted to "
                                    "VCSL recordings, 30–300 Hz in the first 0.2 s, range 1.3–5.4 mN s); place and shape assumed; others 0");
    else if (n == "knockWidth")
        setze(EvidenceLevel::Open, "0.4 ms, a Gaussian around the release (assumption, GZ10 a)");
    else if (n == "knockPerStep")
        setze(EvidenceLevel::Source, "10 dB less per step ff, mf, pp = level 0, −9, −18 (Penttinen 2006, body modes below 300 Hz; GZ10 a)");
    else if (n == kRegisterWahl)
        setze(EvidenceLevel::Source, "harpsichord two 8' and one 4' on two manuals, the disposition of the Taskin 1769 (GZ12 a, RG1 a, RG2 a); the others none");
    else if (n == kRegisterNamen[0] || n == kRegisterNamen[1] || n == kRegisterNamen[2] || n == kRegisterNamen[3])
        setze(EvidenceLevel::Open, "what is drawn unless a track says otherwise: 8' back alone, coupled (RG1 a, RG2 a); the strings of a stop that is "
                                 "off vibrate along when the key lifts their dampers (GZ8 a)");
    else if (n == "frontOffset")
        setze(EvidenceLevel::Open, "29 mm: two rows of jacks 14.5 mm apart, the 4' between (assumption; no plucking point of the second 8' is documented "
                                 "for a French instrument, RG3 a)");
    else if (n == "frontDetune")
        setze(EvidenceLevel::Open, "−2 cents, two 8' never beat at exactly zero (assumption, S200: ±1 cent)");
    else if (n == "fourForce")
        setze(EvidenceLevel::Source, "−6.4 dB: fitted to the sound level of a copy after Ruckers, 4' 2 dB(A) below the 8', both 2 dB(A) above (Fletcher & "
                                  "Beebe 2010 p. 132–133; computed −1.9 / +2.2 dB(A), RG3 a); weighed at the key −4.9 dB (Di Veroli 2012)");
    else if (n == kLautenzug || n == "buffResistance" || n == "buffDistance")
        setze(EvidenceLevel::Measured, "harpsichord: a pad at the nut, 40 N s/m at 0.5 mm for every key (GZ11 a: fitted to the English harpsichord "
                                    "of VCSL, lute against normal, 27 keys — level, early decay, pitch); off unless drawn");
    else if (n == "dampingTime")
        setze(EvidenceLevel::Open, "a damper at the nut brings the string down by 60 dB in this time (ZN1 a): harpsichord 60 ms, harp "
                                 "150 ms, the others 80 ms (the values of the former IC model, open)");
    else if (n == "slideTime")
        setze(EvidenceLevel::Open, "20 ms per semitone, the default slide time of the string layer (S-L10 a); with frets the hand rests 43 % "
                                 "of each fret step (S-L9 a, measured); ZG3 b");
    else if (n == "slideLoss")
        setze(EvidenceLevel::Measured, "2 dB per slide as a resistance at the end of the string over the glide, a sin² bell (ZG8 a, GW1 a): fitted "
                                    "to electric guitars (S136: −1.7 / −2.1 / −2.6 dB already at 5–10 ms, per slide, not per time); the loss of "
                                    "a string at the fingertip is not documented (report 39); for the guitar, lute, oud only");
    else if (n == "vibratoRate" || n == "vibratoOnset")
        setze(EvidenceLevel::Open, "5.5 Hz without onset, the default of the vibrato track (SK10 a: the most frequent value of the bundled "
                                 "instruments); the depth comes from the track; ZG3 b");
    else if (n == "sympatheticModesUpTo")
        setze(EvidenceLevel::Calculation, "the sympathetic strings couple to the body modes up to this frequency, the plucked string to all (LS3-2 a, "
                                    "LS3-2-1 a): per instrument the lowest of 2, 3, 4 kHz that keeps every measured key within −40 dB of "
                                    "difference energy, 0.02 LU and 0.1 dB in the decay against all modes (test case `InstrumentModels LS3 "
                                    "Messfall`, S254) and that saves at least 20 % of the loop (measured alternately, `LS3-2 Zeit`): harp 2 kHz "
                                    "(saves 26 %); lute (3 kHz saves 7 %), oud (2 kHz saves 15 %) and guitar (4 kHz misses the decay) all "
                                    "(LS3-2-3 a); 20000 = all");
    else if (n == "upLevel")
        setze(EvidenceLevel::Open, "0 dB: up plucks as strongly as down, like a lower level when set (ZG6 a, UD1 a: −40 … 0 dB); the angle of an up "
                                 "stroke is mirrored (the component parallel to the soundboard turns its sign). No difference of strength is "
                                 "documented as a number (report 39: oud down louder and sharper, lute thumb on the strong beats — teaching "
                                 "texts); for the guitar, lute, oud only");
    else if (n == "palmMute")
        setze(EvidenceLevel::Measured, "0.6, rho = 0.36 over the whole hand (ZG7 a): the default of the string layer, fitted to electric guitars "
                                    "(IDMT-SMT-Guitar, S134); for the guitar, lute, oud only");
    else if (n == "palmMuteFrom" || n == "palmMuteTo")
        setze(EvidenceLevel::Open, "the hand lies 20–60 mm from the bridge (ZG7 a: transferred from electric guitars, S134; report 39 gives the "
                                 "place in words only), three points at the middles of three equal parts");
    else if (n == "harmonicTouch")
        setze(EvidenceLevel::Measured, "rho 0.3 at the node (ZG5 a, Pakarinen 2005: the finger as a resistance; S134: partials without a node "
                                    "fall 4-6 dB per period on electric guitars); the remainder of the pluck runs on the string with the finger; "
                                    "harp transferred (GS13 a: the heel of the left hand or the knuckle of the right, no measured value found, S259)");
    else if (n == "actionNut" || n == "actionAt")
        setze(EvidenceLevel::Source, "guitar 0.41 mm at the nut (Lee 2024 S. 7: 0.2 mm over fret 1 when stopped at fret 2; own calculation), action "
                                  "measured at fret 12 (Lee 2024); lute at fret 9 (Vorreiter), nut transferred from the guitar (assumption); oud "
                                  "1.0 mm at the nut and the action at the body joint (Aydin-Tutak workshop), the joint at the fifth (assumption: "
                                  "neck one third of the scale) — ZG8 a, ZG9 a, report 39");
    else if (n == "legatoSpeed" || n == "tapSpeed")
        setze(EvidenceLevel::Measured, "2.6 m/s: the end of the string moves by the action h in h / v towards the soundboard; fitted at the core to "
                                    "the jump of the level of the bridge force after a hammer-on in the measurement of S136 (Mitsou 2023, distorted, "
                                    "lower bound: median +3.3 dB) — ZG8 a, ZG11 a, LI2 a, LI4 a");
    else if (n == "pullOffDepth" || n == "pullOffAngle")
        setze(EvidenceLevel::Measured, "a pluck at the old fret, 1.7 mm at 60° (fitted to the jump after a pull-off in S136, +2.7 dB as a lower bound; "
                                    "at the core +4.3 dB, every depth lies above because the resting new piece carries the jump; the angle is an "
                                    "assumption) — ZG8 a, ZG11 a");
    else if (n == "harmonicPadWidth")
        setze(EvidenceLevel::Open, "10 mm, a Gaussian low-pass of the projected pluck like the finger width (ZG5 a (3); assumption, report 39 "
                                 "gives no width); harp the same (GS13 a: heel of the hand or knuckle, no measured width found, S259)");
    else
        setze(EvidenceLevel::Open, "open");
}

/// QM1 a: die Quellen eines Werts ohne Kurve in einer Vorlage, sonst die eigene Vorgabe.
std::vector<std::string> quellenIn(const Vorlage& v, std::string_view name)
{
    for (const auto& [n, q] : v.quellen)
        if (n == name) return q;
    return {"lumiviz"};
}

ParameterTable baueTafel(const Vorlage& vorlage)
{
    const ZupfSpiel& vorgabe = vorlage.spiel;
    ParameterTable t;
    t.core = std::string(kKernName);
    t.title = "Plucked string";
    t.algorithmVersion = kRechenFassung;
    t.noteMin = kUmfangMin;
    t.noteMax = kUmfangMax;
    for (const std::string_view g : kGruppen) t.groups.emplace_back(g);
    t.keyRangeFrom = std::string(kNameNoteMin);
    t.keyRangeTo = std::string(kNameNoteMax);
    std::vector<std::string> saitenNamen;  // woraus die Tafel des Umlauf-Filters gestimmt wird: die Saiten
    std::vector<std::string> vierNamen;    // und die des 4' (S304)
    for (const std::string& gruppe : t.groups)
        for (const Feld<ZupfSpiel>& f : felder())
            if (f.angabe.group == gruppe)
            {
                ParameterSpec a = f.angabe;
                if (a.name == kUmlaufTafel)
                {
                    a.tuned = true;
                    a.dependsOn = saitenNamen;
                }
                else if (a.name == kVierfussTafel)
                {
                    a.tuned = true;
                    a.dependsOn = vierNamen;
                }
                else
                {
                    const Value wert = f.lies(vorgabe);
                    a.defaultValue = wert;
                    if (a.art != ValueKind::Curve) belege(a);
                    else if (const Curve* k = std::get_if<Curve>(&wert))
                    {
                        a.evidenceLevel = k->evidenceLevel;
                        a.origin = k->origin;
                    }
                    a.sources = quellenIn(vorlage, a.name);
                    a.definesSound = a.name != kNameNoteMin && a.name != kNameNoteMax;
                    // 34k-8b: bundlos stimmt nichts; GS-4-2 a: der Stegpunkt auch nicht (die Tafel rechnet am starren Steg)
                    if (a.group == "Strings" && a.name != kBundlos && a.name != kStegpunkte) saitenNamen.push_back(a.name);
                    if (a.name == kNameNoteMin || a.name == kNameNoteMax || a.name == kRegisterWahl ||
                        (a.group == "Registers" && a.art == ValueKind::Curve && a.name != "fourPluckPoint"))
                        vierNamen.push_back(a.name);
                }
                t.values.push_back(std::move(a));
            }
    ParameterSpec bezug = angabe(kBezug, "Output reference", "Output", ValueKind::Number, "", 1e-12, 1e12);
    bezug.defaultValue = 1.0;
    bezug.evidenceLevel = EvidenceLevel::Calculation;
    bezug.origin = "normiere: peak 0.5 of the force at a rigid bridge at the middle key of the instrument, level 0, held 1 s "
                     "(IK2-10 a)";
    bezug.definesSound = false;
    t.values.push_back(std::move(bezug));
    t.referenceValue = std::string(kBezug);
    return t;
}

/// Ein starrer Steg mit einem Stegpunkt (ohne Koerper im Auftrag).
const Bridge& starrerSteg(int taste, Bridge& ablage)
{
    ablage = Bridge{};
    ablage.points.push_back({taste, {}, 0.0});
    return ablage;
}

}  // namespace

namespace
{

/// QM1 a (S243, 34k-9): die Quellen der Werte ohne Kurve je Instrument — die Schluessel zu den Texten in `belege`; was hier
/// fehlt, nennt die eigene Vorgabe (`lumiviz`). Werte aus Aufnahmen sind Kennzahlen, die LumiViz gemessen hat (QL1 a).
using Q = std::vector<std::string>;

SourcesPerValue quellenCembalo()
{
    return {{std::string(kNameNoteMin), Q{"diveroli2011"}}, {std::string(kNameNoteMax), Q{"diveroli2011"}},
            {std::string(kKraftWahl), Q{"perng2011"}},    {"levelPerStep", Q{"vcsl-zupf"}},
            {"pluckAngle", Q{"chadefaux2013"}},             {"knockImpulse", Q{"vcsl-zupf"}},
            {"knockPerStep", Q{"penttinen2006"}},           {std::string(kLautenzug), Q{"vcsl-zupf"}},
            {"buffResistance", Q{"vcsl-zupf"}},             {"buffDistance", Q{"vcsl-zupf"}},
            {std::string(kRegisterWahl), Q{"diveroli2011"}}, {"fourForce", Q{"fletcher-beebe2010", "lumiviz"}}};
}

SourcesPerValue quellenHarfe()
{
    return {{std::string(kNameNoteMin), Q{"bell1988"}}, {std::string(kNameNoteMax), Q{"bell1988"}},
            {"pluckDisplacement", Q{"chadefaux2012"}},    {"levelPerStep", Q{"vcsl-zupf"}},
            {"tiltPerStep", Q{"vcsl-zupf"}},              {"pluckAngle", Q{"chadefaux2012"}},
            {"fingerWidth", Q{"woodhouse2012"}},          {"releaseSpeed", Q{"chadefaux2012"}}};
}

/// Gitarre, Laute, Oud teilen Zupf und linke Hand (uebertragen, ZD2 a, LI3 a); der Satz und die Saitenlage je Instrument.
SourcesPerValue quellenMitSatz(const Q& satz, const Q& lage)
{
    return {{std::string(kNameNoteMin), satz},
            {std::string(kNameNoteMax), satz},
            {std::string(kSatz), satz},
            {"scaleLength", satz},
            {"frets", satz},
            {"pluckDisplacement", Q{"pavlidou1997", "scherrer2013"}},
            {"levelPerStep", Q{"iowa-mis-gitarre"}},
            {"tiltPerStep", Q{"iowa-mis-gitarre"}},
            {"pluckAngle", Q{"scherrer2013"}},
            {"fingerWidth", Q{"woodhouse2012"}},
            {"slideTime", Q{"idmt-smt-guitar"}},
            {"slideLoss", Q{"idmt-smt-guitar"}},
            {"palmMute", Q{"idmt-smt-guitar"}},
            {"harmonicTouch", Q{"pakarinen2005", "idmt-smt-guitar"}},
            {"actionNut", lage},
            {"actionAt", lage},
            {"legatoSpeed", Q{"mitsou2023"}},
            {"tapSpeed", Q{"mitsou2023"}},
            {"pullOffDepth", Q{"mitsou2023"}},
            {"pullOffAngle", Q{"mitsou2023", "lumiviz"}}};
}

/// Die Oud: der Satz nach D'Addario EJ95A, der Umfang nach oben bis an die Rosette (GS7-3-1 a, Bericht 49).
SourcesPerValue quellenOud()
{
    SourcesPerValue q = quellenMitSatz(Q{"daddario-ej95a", "lumiviz"}, Q{"aydin-tutak-oud", "lumiviz"});
    for (auto& [name, quellen] : q)
    {
        if (name == kNameNoteMax) quellen = Q{"daddario-ej95a", "shaheen-afropop2023", "downing-fomrhi1936", "lumiviz"};
        if (name == "frets") quellen = Q{"shaheen-afropop2023", "downing-fomrhi1936", "lumiviz"};
    }
    return q;
}

}  // namespace

const std::vector<Vorlage>& vorlagen()
{
    static const std::vector<Vorlage> v = {
        {"harpsichord", "Harpsichord", baueVorgabeCembalo(), quellenCembalo(), true},
        {"concert_harp", "Concert harp", baueVorgabeHarfe(), quellenHarfe(), true},
        {"classical_guitar", "Classical guitar", baueVorgabeGitarre(), quellenMitSatz(Q{"woodhouse2012"}, Q{"lee2024"}), true},
        // GS-4-1 a (S261): die sechste Saite in D (Tárrega, *Capricho árabe*), gestimmt am Zug (EK1 a)
        {"classical_guitar_6d", "Classical guitar (6th in D)", baueVorgabeGitarre6D(), quellenMitSatz(Q{"woodhouse2012", "lumiviz"}, Q{"lee2024"}),
         true, "classical_guitar"},
        {"lute", "Lute", baueVorgabeLaute(), quellenMitSatz(Q{"woodhouse-lynchaird2019", "lumiviz"}, Q{"vorreiter-lute", "lumiviz"}), true},
        {"oud", "Oud", baueVorgabeOud(), quellenOud(), true},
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
        t.info.computePath = ComputePath::Chain;  // 34k-8c (ZG3 b): ein Ton ueber die gebundenen Noten
        t.info.velocityLevelInName = true;
        t.info.lanes = {std::string(lane::kBend), std::string(lane::kVibrato)};
        // GS-5-2 (GS12 a): das Diagramm der Harfe ueber der Zeit — je Pedal eine Spur, gelesen am Beginn des Tons (`diagrammAus`)
        for (const std::string_view name : kPedalNamen) t.info.lanes.emplace_back(name);
        // S304 (RG1 a, RG2 a): die Register des Cembalos, gelesen am Beginn des Tons (`registerAus`); nur, wo es welche gibt
        for (const std::string_view name : kRegisterNamen) t.info.lanes.emplace_back(name);
        // S304 (Skizze gebilligt, Patrik): ein Register, die Koppel, der Lautenzug heissen in ihrer Spur off und on
        t.stepNames = [](const Values&, std::string_view spur) {
            if (std::find(std::begin(kRegisterNamen), std::end(kRegisterNamen), spur) == std::end(kRegisterNamen)) return std::vector<std::string>{};
            return std::vector<std::string>{"off", "on"};
        };
        t.readsLane = [](const Values& w, std::string_view spur) {
            // S304: die Pedale nur mit Pedalmechanik — sonst bot die App sie an Cembalo, Gitarre, Laute und Oud ohne Wirkung an
            if (std::find(std::begin(kPedalNamen), std::end(kPedalNamen), spur) != std::end(kPedalNamen))
            {
                const Value* mechanik = w.find(kMechanik);
                const auto* art = mechanik != nullptr ? std::get_if<std::string>(mechanik) : nullptr;
                return art != nullptr && *art == kWahlHarfe;
            }
            if (std::find(std::begin(kRegisterNamen), std::end(kRegisterNamen), spur) == std::end(kRegisterNamen)) return true;
            const Value* wahl = w.find(kRegisterWahl);
            const auto* text = wahl != nullptr ? std::get_if<std::string>(wahl) : nullptr;
            return text != nullptr && *text == kWahlCembalo;
        };
        t.info.innerQuantities = {};
        t.info.preparationExpensive = false;
        t.info.bodyOnLayer = false;
        t.info.bridgeInJob = true;  // GZ5 a, GZ7 a
        t.info.fixedRate = kKernRate;  // RU1 a
        t.create = [](const Values& w) -> std::shared_ptr<const ToneCore> { return std::make_shared<const ZupfKern>(spielAus(w)); };
        t.info.stringSet = true;  // 34k-8b (GZ1-1 a, ZG2 a): Gitarre, Laute, Oud; Harfe und Cembalo ohne
        t.stringSetFrom = [](const Values& w) { return saitensatzVon(spielAus(w)); };
        return t;
    }();
    return typ;
}

Values werteAus(const ZupfSpiel& spiel)
{
    Values w;
    for (const std::string_view gruppe : kGruppen)
        for (const Feld<ZupfSpiel>& f : felder())
            if (f.angabe.group == gruppe) w.fields.emplace_back(f.angabe.name, f.lies(spiel));
    w.fields.emplace_back(std::string(kBezug), spiel.ausgangBezug);
    return w;
}

ZupfSpiel spielAus(const Values& werte)
{
    ZupfSpiel s;
    for (const Feld<ZupfSpiel>& f : felder())
        if (const Value* w = werte.find(f.angabe.name)) f.setze(s, *w);
    if (const Value* w = werte.find(kBezug))
        if (const auto* d = std::get_if<double>(w)) s.ausgangBezug = *d;
    return s;
}

CoreStringSet saitensatzVon(const ZupfSpiel& spiel)
{
    CoreStringSet k;
    if (!spiel.jeSaite()) return k;
    for (const Saitenchor& c : spiel.satz.choere) k.openStrings.push_back(c.leer);
    k.scaleLength = spiel.satz.mensur;
    k.frets = spiel.satz.buende;
    k.fretless = spiel.satz.bundlos;
    return k;
}

namespace
{
/// Der Teilton einer Note: ein Flageolett (ZG5 a) am Saitensatz und, seit GS-5-4 (GS13 a), an der Harfe; sonst 1.
int teiltonDer(const ZupfSpiel& spiel, const ChainNote& n)
{
    return spiel.jeSaite() || spiel.hatPedale ? std::clamp(n.partial, 1, kFlageoletPartialMax) : 1;
}

/// Die Note der gezupften Saite: beim Flageolett um den Teilton unter der klingenden Hoehe (ZG5 a, GS13 a).
int gezupfteNote(const ZupfSpiel& spiel, const ChainNote& n)
{
    return n.note - static_cast<int>(std::lround(12.0 * std::log2(static_cast<double>(teiltonDer(spiel, n)))));
}
}  // namespace

ZupfKern::ZupfKern(ZupfSpiel spiel) : m_spiel(std::move(spiel)) {}

Frames ZupfKern::tail(const ToneJob& auftrag, Frames hoechstens) const
{
    if (auftrag.notes.empty()) return std::min<Frames>(hoechstens, 1);
    double moden = 0.0;  // die langsamste Mode des Stegs bis −60 dB
    if (auftrag.bridge)
        for (const Bridge::Mode& m : auftrag.bridge->modes)
            if (m.hz > 0.0 && m.loss > 0.0) moden = std::max(moden, std::log(1000.0) / (std::numbers::pi * m.hz * m.loss));
    double s = kVorlauf + m_spiel.daempfenS + moden + 0.02;
    if (auftrag.bridge)  // NF1 a: die mitschwingenden Saiten klingen frei aus (GS-5-2: unter dem Diagramm des Auftrags)
        for (const FreieSaite& f : freieSaiten(m_spiel, gezupfteNote(m_spiel, auftrag.notes.front()), auftrag.notes.front().stringIndex, false,
                                               capoAus(m_spiel, auftrag.notes.front()), diagrammAus(m_spiel, auftrag)))
            if (const Bridge::Point* p = auftrag.bridge->pointFor(f.stegTaste)) s = std::max(s, kVorlauf + freiBisStille(f, *auftrag.bridge, *p));
    return std::clamp<Frames>(static_cast<Frames>(std::ceil(s * auftrag.rate)), 1, std::max<Frames>(1, hoechstens));
}

namespace
{
/// Der Auftrag an die Schleife zu einer Note: die gezupften Saiten, die mitschwingenden, die Stegpunkte und ihre Tasten.
struct NoteAmSteg
{
    Schleifenauftrag auftrag;
    std::vector<int> tasten;
    std::vector<int> stege;  ///< je Stegpunkt der Steg (S304: 1 = der 4'-Steg); kuerzer = 0
    Frames beginn = 0;
    bool still = true;  ///< keine Note oder eine, die nicht geht
    std::vector<double> rest;  ///< 34k-8d-2: der Rest des Flageoletts am Stegpunkt der Note (Index 0), je Frame ab dem Beginn
    Bridge starr;         ///< ohne Koerper im Auftrag; `auftrag.steg` zeigt dann hierher
    std::shared_ptr<const Bridge> koerper;

    NoteAmSteg() = default;
    NoteAmSteg(const NoteAmSteg&) = delete;  // `auftrag` zeigt in `starr`
    NoteAmSteg& operator=(const NoteAmSteg&) = delete;
};

/// 34k-8d-3 (ZG8 a): die Quellen der linken Hand an den gezupften Saiten der Note (die ersten in `note.saiten`) — getippt am
/// Anschlag die Schnelle des Saitenendes statt des Zupfs (h ueber dem Bund der leeren Saite, *Tap level*), in der Kette je
/// gebundener Legato-Note zu ihrer Zeit auf der neuen Laenge: kuerzer ein Hammer-on (h zwischen altem und neuem Bund,
/// *Legato level*, getippt *Tap level*), laenger ein Pull-off (ein Zupf am alten Bund). Leer, wenn nichts davon vorkommt (dann
/// gilt `zupf` wie bisher).
std::vector<Zupfung> linkeHand(const ZupfSpiel& spiel, const ToneJob& auftrag, const ZupfNote& note)
{
    const ChainNote& kopf = auftrag.notes.front();
    const int leer = note.stegTaste;
    const int lageKopf = kopf.note - leer;
    const std::size_t S = note.saiten.size();
    Zupfangabe erster = note.zupf;
    bool besonders = false;
    if (kopf.tapped)
    {
        erster = Zupfangabe{};
        erster.winkelGrad = 0.0;
        erster.endeHoehe = hoeheUeberBund(spiel, leer, lageKopf, 0.0);
        erster.endeTempo = spiel.tappingTempo;
        besonders = erster.endeHoehe > 0.0;
    }
    std::vector<Zupfung> spaeter;
    const std::size_t glieder = kettenGlieder(auftrag);
    for (std::size_t j = 1; j < glieder; ++j)
    {
        const ChainNote& k = auftrag.notes[j];
        if (k.slur != Slur::Legato && k.slur != Slur::Soft) continue;
        const int lageVor = auftrag.notes[j - 1].note - leer, lage = k.note - leer;
        if (lage == lageVor) continue;
        Zupfangabe z;
        if (lage > lageVor)
        {
            z.winkelGrad = 0.0;
            z.endeHoehe = hoeheUeberBund(spiel, leer, lage, lageVor);
            z.endeTempo = k.tapped ? spiel.tappingTempo : spiel.legatoTempo;
            if (!(z.endeHoehe > 0.0)) continue;
        }
        else
        {
            z.auslenkung = spiel.pullOffTiefe;
            z.winkelGrad = spiel.pullOffWinkel;
            z.breite = spiel.breite;
            if (!(z.auslenkung > 0.0)) continue;
        }
        for (std::size_t i = 0; i < S; ++i)
        {
            const double l0 = note.saiten[i].laenge;
            Zupfung zu{i, z, k.start - kopf.start, l0 * std::exp2(-(lage - lageKopf) / 12.0)};
            if (lage < lageVor) zu.zupf.ort = l0 * std::exp2(-(lageVor - lageKopf) / 12.0);  // Pull-off: am alten Bund
            spaeter.push_back(zu);
        }
        besonders = true;
    }
    if (!besonders) return {};
    std::vector<Zupfung> zupfe;
    for (std::size_t i = 0; i < S; ++i) zupfe.push_back({i, erster, 0, 0.0});
    zupfe.insert(zupfe.end(), spaeter.begin(), spaeter.end());
    return zupfe;
}

void baueNote(const ZupfSpiel& spiel, const ToneJob& auftrag, NoteAmSteg& aus)
{
    aus.tasten = {-1};
    if (auftrag.notes.empty()) return;
    // 34k-8d-2 (ZG5 a): beim Flageolett ist `note` die klingende Hoehe, gegriffen ist die Saite um den Teilton tiefer
    ChainNote n = auftrag.notes.front();
    const int teilton = teiltonDer(spiel, n);
    n.note = gezupfteNote(spiel, n);
    // 34k-8c (ZG3 b): eine Kette haelt bis zum Ende ihrer letzten gebundenen Note; die Hand bewegt die gezupften Saiten
    const Frames ende = spiel.jeSaite() ? auftrag.notes[kettenGlieder(auftrag) - 1].end : n.end;  // ohne Satz keine Kette
    // 34k-8d-5 (ZG6 a, UD1 a): Up — die Stufe um *Up level* versetzt, der Winkel gespiegelt (nur am Saitensatz)
    const bool auf = n.direction == StrokeDirection::Up && spiel.jeSaite();
    const double stufe = static_cast<double>(auftrag.velocityLevel) + (auf ? spiel.aufPegelDb : 0.0);
    // GS-5-2 (GS12 a): an der Harfe das Diagramm des Auftrags (die Pedal-Spuren am Beginn), sonst das der Tafel
    const Pedale diagramm = diagrammAus(spiel, auftrag);
    ZupfNote note = zupfNote(spiel, n.note, n.stringIndex, stufe, ende - n.start, auftrag.rate, diagramm);
    aus.tasten = {note.stegTaste};
    aus.beginn = n.start;
    if (!note.fehler.empty()) return;
    if (auf) note.zupf.winkelGrad = -note.zupf.winkelGrad;
    std::string fehler;
    if (const std::optional<KettenWeg> weg = kettenWeg(spiel, auftrag, fehler))
    {
        if (!setzeLagelauf(spiel, note, n.note, n.stringIndex, weg->weg, ende - n.start, auftrag.rate)) return;
    }
    else if (!fehler.empty())
        return;
    // 34k-8d (ZG7 a, ZG10 a): Palm mute — die Hand liegt nahe am Steg auf allen Saiten des Satzes (nur am Saitensatz)
    const bool hand = n.damped && spiel.jeSaite();
    if (hand)
        for (SchleifenSaite& s : note.saiten) s.punkte = palmMutePunkte(spiel, s.werte);
    aus.still = false;
    aus.koerper = auftrag.bridge;
    const Bridge* steg = aus.koerper.get();
    const Bridge::Point* punkt = steg != nullptr ? steg->pointFor(note.stegTaste) : nullptr;
    Schleifenauftrag& a = aus.auftrag;
    a.saiten = note.saiten;
    a.mitschwingenBisHz = spiel.mitschwingenBisHz;  // LS3-2-1 a
    if (punkt == nullptr)
    {
        steg = &starrerSteg(note.stegTaste, aus.starr);
        a.punkte.push_back(&steg->points.front());
    }
    else
    {
        a.punkte.push_back(punkt);
        a.stossImpuls = note.stossImpuls;
        a.stossBreite = spiel.stossBreite;
        for (FreieSaite& f : freieSaiten(spiel, n.note, n.stringIndex, true, capoAus(spiel, n), diagramm))
        {
            const Bridge::Point* q = steg->pointFor(f.stegTaste);
            if (q == nullptr) continue;
            const auto da = std::find(a.punkte.begin(), a.punkte.end(), q);
            f.saite.punkt = static_cast<std::size_t>(da - a.punkte.begin());
            if (da == a.punkte.end())
            {
                a.punkte.push_back(q);
                aus.tasten.push_back(f.stegTaste);
            }
            if (hand) f.saite.punkte = palmMutePunkte(spiel, f.saite.werte);  // ZG10 a
            a.saiten.push_back(std::move(f.saite));
        }
    }
    // S304 (RG1 a, RG2 a): die Register der Taste — jede gezupfte Saite mit ihrem Zupf, die gehobenen stummen schwingen mit
    if (spiel.hatRegister)
    {
        std::string grund;
        const std::vector<RegisterSaite> saiten = registerSaiten(spiel, note, n.note, registerAus(spiel, auftrag), n.manual, grund);
        a.saiten.clear();
        const Bridge::Point* vierter = punkt != nullptr ? steg->pointFor(note.stegTaste, 1) : nullptr;
        for (const RegisterSaite& r : saiten)
        {
            if (!r.gezupft && (punkt == nullptr || (r.steg == 1 && vierter == nullptr))) continue;  // am starren Steg schwingt nichts mit
            SchleifenSaite sa = r.saite;
            sa.punkt = 0;
            if (r.steg == 1 && vierter != nullptr)  // ein Koerper ohne 4'-Steg: der 4' haengt am Punkt des 8'
            {
                sa.punkt = a.punkte.size();
                a.punkte.push_back(vierter);
                aus.tasten.push_back(note.stegTaste);
                aus.stege = {0, 1};
            }
            if (r.gezupft) a.zupfe.push_back({a.saiten.size(), r.zupf, 0, 0.0});
            a.saiten.push_back(std::move(sa));
        }
        if (a.zupfe.empty())  // kein Register an (RG1 a) oder eine Saite, die nicht geht: stumm
        {
            aus.still = true;
            return;
        }
        note.zupf = a.zupfe.front().zupf;
    }
    // 34k-8d-2 (ZG5 a): die Quelle sind die n Bilder des Zupfs; der Rest laeuft an der Saite mit Finger und kommt in den Ausgang
    if (teilton >= 2)
    {
        note.zupf.teilton = teilton;
        note.zupf.kuppe = spiel.flageolettKuppe;
        for (const SchleifenSaite& s : note.saiten)
        {
            const std::vector<double> r =
                flageolettRest(s.werte, s.laenge, note.zupf, spiel.flageolettDruck, punkt != nullptr ? steg : nullptr, punkt, kVorlauf);
            if (aus.rest.size() < r.size()) aus.rest.resize(r.size(), 0.0);
            for (std::size_t i = 0; i < r.size(); ++i) aus.rest[i] += r[i];
        }
    }
    a.zupf = note.zupf;
    if (spiel.jeSaite() && teilton == 1) a.zupfe = linkeHand(spiel, auftrag, note);
    a.steg = steg;
    a.vorlauf = kVorlauf;
}

/// NK1 a: die Note in Stuecken.
class ZupfRechnung final : public BridgeCalculation
{
public:
    ZupfRechnung(const ZupfSpiel& spiel, const ToneJob& auftrag) : m_faktor(spiel.ausgangBezug > 0.0 ? 1.0 / spiel.ausgangBezug : 1.0)
    {
        baueNote(spiel, auftrag, m_note);
        if (!m_note.still) m_schleife.emplace(m_note.auftrag);
    }

    void advance(Frames frames, std::vector<BridgeForce>& forces) override
    {
        const std::size_t laenge = static_cast<std::size_t>(std::max<Frames>(0, frames));
        forces.assign(m_note.tasten.size(), BridgeForce{});
        for (std::size_t p = 0; p < forces.size(); ++p)
        {
            forces[p].key = m_note.tasten[p];
            forces[p].bridge = p < m_note.stege.size() ? m_note.stege[p] : 0;
            forces[p].force.assign(laenge, 0.0f);
        }
        // vor dem Beginn der Note ist es still, die Schleife laeuft ab dort
        const Frames ab = std::clamp<Frames>(m_note.beginn - m_stelle, 0, static_cast<Frames>(laenge));
        m_stelle += static_cast<Frames>(laenge);
        if (!m_schleife || ab == static_cast<Frames>(laenge)) return;
        const Schleifenkraft kraft = m_schleife->weiter(laenge - static_cast<std::size_t>(ab));
        for (std::size_t p = 0; p < kraft.punkte.size(); ++p)
        {
            const std::vector<double>& senkrecht = kraft.punkte[p].senkrecht;
            for (std::size_t i = 0; i < senkrecht.size(); ++i)
            {
                double x = senkrecht[i];
                if (p == 0 && m_gelaufen + i < m_note.rest.size()) x += m_note.rest[m_gelaufen + i];  // 34k-8d-2
                forces[p].force[static_cast<std::size_t>(ab) + i] = static_cast<float>(x * m_faktor);
            }
        }
        m_gelaufen += laenge - static_cast<std::size_t>(ab);
    }

private:
    NoteAmSteg m_note;
    std::optional<Schleife> m_schleife;
    double m_faktor;
    Frames m_stelle = 0;
    std::size_t m_gelaufen = 0;  ///< so viele Frames hat die Schleife gerechnet
};
}  // namespace

void ZupfKern::computeAtBridge(const ToneJob& auftrag, std::vector<BridgeForce>& kraefte, InnerQuantities* innere) const
{
    (void)innere;  // der Kern gibt keine inneren Groessen ab
    ZupfRechnung(m_spiel, auftrag).advance(auftrag.frames, kraefte);
}

std::unique_ptr<BridgeCalculation> ZupfKern::beginAtBridge(const ToneJob& auftrag) const
{
    return std::make_unique<ZupfRechnung>(m_spiel, auftrag);
}

void ZupfKern::compute(const ToneJob& auftrag, std::vector<float>& ton, InnerQuantities* innere) const
{
    std::vector<BridgeForce> k;
    computeAtBridge(auftrag, k, innere);
    ton = std::move(k.front().force);
    for (std::size_t p = 1; p < k.size(); ++p)
        for (std::size_t i = 0; i < ton.size(); ++i) ton[i] += k[p].force[i];
}

}  // namespace lumi::kern::zupf
