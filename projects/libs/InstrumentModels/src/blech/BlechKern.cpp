/**
 * @file BlechKern.cpp
 * @brief InstrumentModels, Kern `lipReed`: Tafel, Werte ↔ Spiel, Adapter, Vorlagen (34m-2; Herleitung im Kopf von
 *        `BlechKern.hpp`)
 */
#include "InstrumentModels/blech/BlechKern.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <utility>

namespace lumi::kern::blech
{

namespace
{

constexpr int kUmfangMin = 21;   // A0
constexpr int kUmfangMax = 108;  // C8

constexpr std::string_view kNameNoteMin = "noteMin";
constexpr std::string_view kNameNoteMax = "noteMax";
constexpr std::string_view kVentile = "valves";
constexpr std::string_view kAbschnitte = "boreSections";
constexpr std::string_view kDaempfer = "mutes";
constexpr std::string_view kVerluste = "boreLosses";

/// Die Gruppen der Tafel in ihrer Reihenfolge (`werteAus` schreibt in derselben).
constexpr std::string_view kGruppen[] = {"Keys", "Bore", "Mouthpiece", "Lip", "Blowing", "Mutes", "Tunable", "Output"};

ParameterAngabe angabe(std::string_view name, std::string_view titel, std::string_view gruppe, WertArt art, std::string_view einheit = {},
                       double von = 0.0, double bis = 1.0)
{
    ParameterAngabe a;
    a.name = std::string(name);
    a.titel = std::string(titel);
    a.gruppe = std::string(gruppe);
    a.art = art;
    a.darstellung = darstellungZu(art);
    a.einheit = std::string(einheit);
    a.von = von;
    a.bis = bis;
    a.belegkraft = Belegkraft::Offen;
    a.quellen = {"lumiviz"};
    return a;
}

/// Ein Wert des Spiels (oder eines Eintrags einer Liste) in der Tafel: Angabe, Lesen, Setzen.
template <typename S>
struct Feld
{
    ParameterAngabe angabe;
    std::function<Wert(const S&)> lies;
    std::function<void(S&, const Wert&)> setze;
};

template <typename S>
Feld<S> zahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
             double S::* feld)
{
    return Feld<S>{angabe(name, titel, gruppe, WertArt::Zahl, einheit, von, bis), [feld](const S& s) { return Wert{s.*feld}; },
                   [feld](S& s, const Wert& w) {
                       if (const auto* d = std::get_if<double>(&w)) s.*feld = *d;
                   }};
}

template <typename S>
Feld<S> ganzzahl(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
                 int S::* feld)
{
    return Feld<S>{angabe(name, titel, gruppe, WertArt::Ganzzahl, einheit, von, bis),
                   [feld](const S& s) { return Wert{static_cast<std::int64_t>(s.*feld)}; },
                   [feld](S& s, const Wert& w) {
                       if (const auto* g = std::get_if<std::int64_t>(&w)) s.*feld = static_cast<int>(*g);
                   }};
}

/// Ein Eintrag der Liste `valves`: die Zusatzlaenge eines Ventils.
struct Ventil
{
    double laengeM = 0.0;
};

const std::vector<Feld<Ventil>>& ventilFelder()
{
    static const std::vector<Feld<Ventil>> f = {zahl<Ventil>("length", "Extra length", "", "m", 0.0, 10.0, &Ventil::laengeM)};
    return f;
}

const std::vector<Feld<Abschnitt>>& abschnittFelder()
{
    static const std::vector<Feld<Abschnitt>> f = {
        zahl<Abschnitt>("length", "Length", "", "m", 1e-6, 20.0, &Abschnitt::laengeM),
        zahl<Abschnitt>("radiusIn", "Radius at the start", "", "m", 1e-5, 1.0, &Abschnitt::radiusEinM),
        zahl<Abschnitt>("radiusOut", "Radius at the end", "", "m", 1e-5, 1.0, &Abschnitt::radiusAusM),
    };
    return f;
}

const std::vector<Feld<Daempfer>>& daempferFelder()
{
    static const std::vector<Feld<Daempfer>> f = {
        zahl<Daempfer>("frequency", "Resonance", "", "Hz", 0.0, 20000.0, &Daempfer::hz),
        zahl<Daempfer>("q", "Quality factor", "", "", 0.1, 100.0, &Daempfer::q),
        zahl<Daempfer>("openArea", "Radiating share of the bell", "", "", 0.0, 1.0, &Daempfer::restFlaeche),
        zahl<Daempfer>("closedArea", "Share with the hand closed (wah-wah)", "", "", 0.0, 1.0, &Daempfer::restZu),
    };
    return f;
}

/// Die Felder des Spiels ausser den Listen und den gestimmten Werten, in der Reihenfolge der Tafel.
const std::vector<Feld<BlechSpiel>>& felder()
{
    static const std::vector<Feld<BlechSpiel>> f = [] {
        std::vector<Feld<BlechSpiel>> v = {
            ganzzahl<BlechSpiel>(kNameNoteMin, "Lowest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &BlechSpiel::noteMin),
            ganzzahl<BlechSpiel>(kNameNoteMax, "Highest key", "Keys", "MIDI", kUmfangMin, kUmfangMax, &BlechSpiel::noteMax),
            zahl<BlechSpiel>("cylinderRadius", "Cylinder radius", "Bore", "m", 1e-4, 0.1, &BlechSpiel::zylinderRadiusM),
            zahl<BlechSpiel>("cylinderLength", "Cylinder length", "Bore", "m", 1e-3, 20.0, &BlechSpiel::zylinderGrundM),
            zahl<BlechSpiel>("slideMax", "Slide extension at most", "Bore", "m", 0.0, 2.0, &BlechSpiel::zugMaxM),
        };
        v.push_back(Feld<BlechSpiel>{angabe(kVerluste, "Wall losses behind the cylinder", "Bore", WertArt::Schalter),
                                     [](const BlechSpiel& s) { return Wert{s.rest.verluste}; },
                                     [](BlechSpiel& s, const Wert& w) {
                                         if (const auto* b = std::get_if<bool>(&w)) s.rest.verluste = *b;
                                     }});
        v.push_back(zahl<BlechSpiel>("brassiness", "Brassiness (gamma + 1) / 2", "Bore", "", 0.0, 2.0, &BlechSpiel::beta));
        v.push_back(zahl<BlechSpiel>("cupVolume", "Cup volume", "Mouthpiece", "m³", 1e-9, 1e-3, &BlechSpiel::kesselM3));
        v.push_back(zahl<BlechSpiel>("lipMass", "Lip mass per area", "Lip", "kg/m²", 0.05, 20.0, &BlechSpiel::lippeMasseJeFlaeche));
        v.push_back(zahl<BlechSpiel>("lipQ", "Lip quality factor", "Lip", "", 0.3, 50.0, &BlechSpiel::lippeGuete));
        v.push_back(zahl<BlechSpiel>("lipWidth", "Lip width", "Lip", "m", 1e-3, 0.05, &BlechSpiel::lippeBreiteM));
        v.push_back(zahl<BlechSpiel>("lipGap", "Lip rest opening", "Lip", "m", 0.0, 3e-3, &BlechSpiel::lippeSpaltM));
        v.push_back(zahl<BlechSpiel>("pressureMin", "Lowest blowing pressure", "Blowing", "Pa", 10.0, 2e4, &BlechSpiel::druckMinPa));
        v.push_back(zahl<BlechSpiel>("pressureMax", "Highest blowing pressure", "Blowing", "Pa", 10.0, 3e4, &BlechSpiel::druckMaxPa));
        v.push_back(zahl<BlechSpiel>("attackTime", "Rise of the pressure", "Blowing", "s", 1e-4, 1.0, &BlechSpiel::anblasS));
        v.push_back(zahl<BlechSpiel>("releaseTime", "Release of the pressure", "Blowing", "s", 1e-4, 2.0, &BlechSpiel::absetzenS));
        v.push_back(zahl<BlechSpiel>("slideTime", "Slide movement", "Blowing", "s", 1e-3, 2.0, &BlechSpiel::zugBewegungS));
        v.push_back(zahl<BlechSpiel>("vocalWeight", "Vocal tract", "Blowing", "", 0.0, 1.0, &BlechSpiel::vokalGewicht));
        v.push_back(zahl<BlechSpiel>("vocalFormant1", "Vocal tract resonance 1", "Blowing", "Hz", 50.0, 10000.0, &BlechSpiel::vokalHz1));
        v.push_back(zahl<BlechSpiel>("vocalFormant2", "Vocal tract resonance 2", "Blowing", "Hz", 50.0, 10000.0, &BlechSpiel::vokalHz2));
        v.push_back(zahl<BlechSpiel>("vocalQ", "Vocal tract quality factor", "Blowing", "", 0.5, 100.0, &BlechSpiel::vokalQ));
        v.push_back(zahl<BlechSpiel>("vocalPeak", "Vocal tract impedance peak", "Blowing", "Pa·s/m³", 0.0, 1e9, &BlechSpiel::vokalSpitzePa));
        v.push_back(zahl<BlechSpiel>("growlArea", "Growl: opening of the vocal folds", "Blowing", "m²", 0.0, 1e-3, &BlechSpiel::growlFlaecheM2));
        v.push_back(zahl<BlechSpiel>("mouthVolume", "Growl: mouth volume", "Blowing", "m³", 1e-7, 1e-2, &BlechSpiel::mundM3));
        return v;
    }();
    return f;
}

/// Eine gestimmte Kurve des Spiels in der Tafel (IK2-11 a), in der Reihenfolge des Stimmers.
struct GestimmtFeld
{
    std::string_view name, titel, einheit, herkunft;
    double von, bis;
    Skala skala;
    Kurve BlechSpiel::* feld;
};

const std::vector<GestimmtFeld>& gestimmtFelder()
{
    static const std::vector<GestimmtFeld> f = {
        {kLippe, "Lip resonance / key, mf", "",
         "tuned through the model: the lip resonance over the frequency of the key so that it plays the key at mf (3 cent)", 0.01,
         10.0, Skala::Linear, &BlechSpiel::lippeJeNote},
        {kLippeLeise, "Lip resonance / key, pp", "", "tuned through the model like lipRatio, at pp", 0.01, 10.0, Skala::Linear,
         &BlechSpiel::lippeJeNoteLeise},
        {kLippeLaut, "Lip resonance / key, ff", "", "tuned through the model like lipRatio, at ff", 0.01, 10.0, Skala::Linear,
         &BlechSpiel::lippeJeNoteLaut},
        {kZug, "Extra cylinder length per key", "m",
         "tuned through the model: the register from the peaks of the input impedance with the cup, then the slide position (with "
         "a slide) or the fingering on the model (with valves)",
         0.0, 10.0, Skala::Linear, &BlechSpiel::zugJeNote},
        {kSchwelle, "Blowing threshold per key", "Pa",
         "tuned through the model: the lowest pressure at which the cup pressure swings by at least 30 % of the blowing pressure "
         "after 0.4 s (mf lip of the template); pp blows 1.3 times, ff at most 6 times this, never above the highest pressure",
         1.0, 1e6, Skala::Logarithmisch, &BlechSpiel::schwelleJeNote},
    };
    return f;
}

/// Belegkraft und Herkunft der Vorgaben (tafelweit, der Text nennt alle drei Instrumente; IC `Vorgaben.cpp`, `Blech.hpp`,
/// `modell.md`). Die Quellen der Klasse stehen noch nicht im Register (34m-5, 34m-7) — die Schluessel bleiben `lumiviz`.
void belege(ParameterAngabe& a)
{
    const auto setze = [&](Belegkraft b, std::string h) {
        a.belegkraft = b;
        a.herkunft = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax)
        setze(Belegkraft::Offen, "the range of each instrument as in IC Vorgaben.cpp: trombone E2–F5, alphorn F#2–C#5, trumpet F#3–A#5 "
                                 "(open)");
    else if (n == "cylinderRadius" || n == "cylinderLength" || n == "slideMax" || n == kAbschnitte)
        setze(Belegkraft::Quelle, "trombone after Willemsen et al. 2021 Tab. 1 (read in IC; bell as a Bessel horn eps = 0.7, open), "
                                  "alphorn after Marcinnò et al. 2026 Tab. 3, horn 3 (read in IC; R1 and bell open), trumpet after "
                                  "Soares et al. 2025 Fig. 4 (read in IC)");
    else if (n == kVentile)
        setze(Belegkraft::Rechnung, "trumpet: 2 / 1 / 3 semitones as L·(2^(k/12) − 1) with L = 1.355 m (computed; real valve slides open)");
    else if (n == kVerluste)
        setze(Belegkraft::Offen, "wall losses after Keefe 1984 / Chaigne & Kergomard 2016 in first order (from memory in IC, open)");
    else if (n == "brassiness")
        setze(Belegkraft::Offen, "(gamma + 1) / 2 = 1.2 (Burgers, as Cooper & Abel 2010; textbook, open)");
    else if (n == "cupVolume")
        setze(Belegkraft::Offen, "trombone 11.6 cm³ (Boutin 2013, report only), alphorn a half sphere of 19 mm (computed from a maker's "
                                 "figure, report only), trumpet cup, throat and backbore of Soares et al. 2025 as one volume (computed)");
    else if (n == "lipMass" || n == "lipQ" || n == "lipWidth" || n == "lipGap")
        setze(Belegkraft::Offen, "width 0.01 m, rest opening 2.9e-4 m (Willemsen et al. 2021 Tab. 2, report only); mass 1.3 kg/m², Q 5 "
                                 "(Petiot et al. 2023 Tab. 2 at the trumpet, report only) — the same lip on all three (open)");
    else if (n == "pressureMin" || n == "pressureMax")
        setze(Belegkraft::Quelle, "500 to 14000 Pa (Petiot et al. 2023 Tab. 1, read in IC); with a tuned threshold per key the pressure "
                                  "runs from 1.3 times the threshold to at most 6 times it (open)");
    else if (n == kDaempfer)
        setze(Belegkraft::Offen, "trombone straight ~77 Hz, cup −20 dB around 1 kHz (report only), harmon with wah-wah (the hand closes "
                                 "to a fifth, open) — Helmholtz resonators at the bell; values open");
    else if (n.rfind("vocal", 0) == 0)
        setze(Belegkraft::Offen, "two resonances after Fletcher et al. 2006 II Tab. I (report only); off (weight 0) on all three");
    else if (n == "growlArea" || n == "mouthVolume")
        setze(Belegkraft::Offen, "growl as a second valve before the lip (IC T3c a); values open");
    else
        setze(Belegkraft::Offen, "IC Vorgaben.cpp (open)");
}

/// QM1 a: die Quellen eines Werts ohne Kurve in einer Vorlage, sonst die eigene Vorgabe.
std::vector<std::string> quellenIn(const Vorlage& v, std::string_view name)
{
    for (const auto& [n, q] : v.quellen)
        if (n == name) return q;
    return {"lumiviz"};
}

template <typename E>
ParameterAngabe liste(std::string_view name, std::string_view titel, std::string_view gruppe, const std::vector<Feld<E>>& felderE,
                      std::size_t min, std::size_t max, const Wert& vorgabe)
{
    ParameterAngabe l = angabe(name, titel, gruppe, WertArt::Liste);
    for (const Feld<E>& f : felderE)
    {
        ParameterAngabe e = f.angabe;
        e.vorgabe = f.lies(E{});
        l.felder.push_back(std::move(e));
    }
    l.eintraegeMin = min;
    l.eintraegeMax = max;
    l.vorgabe = vorgabe;
    return l;
}

template <typename E>
Liste listeAus(const std::vector<E>& eintraege, const std::vector<Feld<E>>& felderE)
{
    Liste l;
    for (const E& x : eintraege)
    {
        Werte e;
        for (const Feld<E>& f : felderE) e.felder.emplace_back(f.angabe.name, f.lies(x));
        l.eintraege.push_back(std::move(e));
    }
    return l;
}

template <typename E>
std::vector<E> eintraegeAus(const Wert& w, const std::vector<Feld<E>>& felderE)
{
    std::vector<E> v;
    if (const Liste* l = std::get_if<Liste>(&w))
        for (const Werte& e : l->eintraege)
        {
            E x{};
            for (const Feld<E>& f : felderE)
                if (const Wert* y = e.finde(f.angabe.name)) f.setze(x, *y);
            v.push_back(x);
        }
    return v;
}

std::vector<Ventil> ventileVon(const BlechSpiel& s)
{
    std::vector<Ventil> v;
    for (const double l : s.ventilM) v.push_back(Ventil{l});
    return v;
}

/// Die Listen einer Gruppe in ihrer Reihenfolge, mit Wert und Angabe.
void listenDerGruppe(std::string_view gruppe, const BlechSpiel& s, const std::function<void(std::string_view, Wert, ParameterAngabe)>& tue)
{
    if (gruppe == "Bore")
    {
        tue(kVentile, listeAus(ventileVon(s), ventilFelder()),
            liste<Ventil>(kVentile, "Valves", "Bore", ventilFelder(), 0, 8, listeAus(ventileVon(s), ventilFelder())));
        tue(kAbschnitte, listeAus(s.rest.abschnitte, abschnittFelder()),
            liste<Abschnitt>(kAbschnitte, "Bore behind the cylinder", "Bore", abschnittFelder(), 1, 256,
                             listeAus(s.rest.abschnitte, abschnittFelder())));
    }
    if (gruppe == "Mutes")
        tue(kDaempfer, listeAus(s.daempfer, daempferFelder()),
            liste<Daempfer>(kDaempfer, "Mutes", "Mutes", daempferFelder(), 0, 8, listeAus(s.daempfer, daempferFelder())));
}

Parametertafel baueTafel(const Vorlage& vorlage)
{
    const BlechSpiel& vorgabe = vorlage.spiel;
    Parametertafel t;
    t.kern = std::string(kKernName);
    t.titel = "Lip reed";
    t.rechenFassung = 1;
    t.noteMin = kUmfangMin;
    t.noteMax = kUmfangMax;
    for (const std::string_view g : kGruppen) t.gruppen.emplace_back(g);
    t.umfangVon = std::string(kNameNoteMin);
    t.umfangBis = std::string(kNameNoteMax);
    for (const std::string& gruppe : t.gruppen)
    {
        for (const Feld<BlechSpiel>& f : felder())
            if (f.angabe.gruppe == gruppe)
            {
                ParameterAngabe a = f.angabe;
                a.vorgabe = f.lies(vorgabe);
                belege(a);
                a.quellen = quellenIn(vorlage, a.name);
                a.klangbestimmend = a.name != kNameNoteMin && a.name != kNameNoteMax;
                t.werte.push_back(std::move(a));
            }
        listenDerGruppe(gruppe, vorgabe, [&](std::string_view, Wert, ParameterAngabe l) {
            belege(l);
            l.quellen = quellenIn(vorlage, l.name);
            t.werte.push_back(std::move(l));
        });
        if (gruppe == "Tunable")
            for (const GestimmtFeld& g : gestimmtFelder())
            {
                ParameterAngabe a = angabe(g.name, g.titel, "Tunable", WertArt::Kurve, g.einheit, g.von, g.bis);
                a.skala = g.skala;
                a.vorgabe = Kurve{};
                a.gestimmt = true;
                a.belegkraft = Belegkraft::Rechnung;
                a.herkunft = std::string(g.herkunft);
                t.werte.push_back(std::move(a));
            }
    }
    ParameterAngabe bezug = angabe(kBezug, "Output reference", "Output", WertArt::Zahl, "", 1e-12, 1e12);
    bezug.vorgabe = 1.0;
    bezug.belegkraft = Belegkraft::Rechnung;
    bezug.herkunft = "normiere: peak 0.5 at the middle key of the instrument, level 0 (expression 1), held 1 s (IK2-10 a; IC: 0.5 s at "
                     "the same key)";
    bezug.klangbestimmend = false;
    t.werte.push_back(std::move(bezug));
    t.bezugWert = std::string(kBezug);
    return t;
}

double hzVon(int note) { return 440.0 * std::exp2((note - 69) / 12.0); }

}  // namespace

const std::vector<Vorlage>& vorlagen()
{
    static const std::vector<Vorlage> v = {
        {"trombone", "Trombone", baueVorgabePosaune(), {}},
        {"alphorn", "Alphorn", baueVorgabeAlphorn(), {}},
        {"trumpet", "Trumpet", baueVorgabeTrompete(), {}},
    };
    return v;
}

Werte werteVon(const Vorlage& vorlage)
{
    Werte w = werteAus(vorlage.spiel);
    for (const ParameterAngabe& a : kernTyp().tafel.werte)
        if (a.art != WertArt::Kurve) w.setzeQuellen(a.name, quellenIn(vorlage, a.name));
    return w;
}

const KernTyp& kernTyp()
{
    static const KernTyp typ = [] {
        KernTyp t;
        t.tafel = baueTafel(vorlagen().front());
        t.auskunft.rechenweg = Rechenweg::Kette;  // T2 a: eine Kette verbundener Noten ist ein Ton
        t.auskunft.stufeImNamen = true;
        t.auskunft.spuren = {std::string(spur::kExpression), std::string(spur::kPitch), std::string(spur::kVibrato)};
        t.auskunft.innere = {std::string(kInnererKessel)};
        t.auskunft.vorbereitungTeuer = false;
        t.auskunft.koerperAnDerSchicht = false;
        t.erzeuge = [](const Werte& w) -> std::shared_ptr<const Tonkern> { return std::make_shared<const BlechKern>(spielAus(w)); };
        return t;
    }();
    return typ;
}

Werte werteAus(const BlechSpiel& spiel)
{
    Werte w;
    for (const std::string_view gruppe : kGruppen)
    {
        for (const Feld<BlechSpiel>& f : felder())
            if (f.angabe.gruppe == gruppe) w.felder.emplace_back(f.angabe.name, f.lies(spiel));
        listenDerGruppe(gruppe, spiel, [&](std::string_view name, Wert wert, ParameterAngabe) { w.felder.emplace_back(std::string(name), std::move(wert)); });
        if (gruppe == "Tunable")
            for (const GestimmtFeld& g : gestimmtFelder()) w.felder.emplace_back(std::string(g.name), spiel.*g.feld);
    }
    w.felder.emplace_back(std::string(kBezug), spiel.ausgangBezug);
    return w;
}

BlechSpiel spielAus(const Werte& werte)
{
    BlechSpiel s;
    for (const Feld<BlechSpiel>& f : felder())
        if (const Wert* w = werte.finde(f.angabe.name)) f.setze(s, *w);
    if (const Wert* w = werte.finde(kVentile))
    {
        s.ventilM.clear();
        for (const Ventil& v : eintraegeAus(*w, ventilFelder())) s.ventilM.push_back(v.laengeM);
    }
    if (const Wert* w = werte.finde(kAbschnitte)) s.rest.abschnitte = eintraegeAus(*w, abschnittFelder());
    if (const Wert* w = werte.finde(kDaempfer)) s.daempfer = eintraegeAus(*w, daempferFelder());
    for (const GestimmtFeld& g : gestimmtFelder())
        if (const Wert* w = werte.finde(g.name))
            if (const Kurve* k = std::get_if<Kurve>(w)) s.*g.feld = *k;
    if (const Wert* w = werte.finde(kBezug))
        if (const auto* d = std::get_if<double>(w)) s.ausgangBezug = *d;
    bereite(s);
    return s;
}

BlechAnschlag anschlagAus(const Tonauftrag& auftrag)
{
    BlechAnschlag a;
    a.rate = static_cast<int>(auftrag.rate);
    a.expression = 1.0;  // SK4 a: ohne Spur „wie die Note gespielt ist“
    if (auftrag.noten.empty()) return a;
    const KettenNote& erste = auftrag.noten.front();
    a.kette.clear();
    for (const KettenNote& n : auftrag.noten)
        a.kette.push_back(Glied{static_cast<double>(n.beginn - erste.beginn) / auftrag.rate, n.note, hzVon(n.note)});
    a.haltenS = static_cast<double>(auftrag.noten.back().ende - erste.beginn) / auftrag.rate;
    if (const Spur* e = findeSpur(auftrag, spur::kExpression)) a.expression = std::clamp(spurWert(*e, erste.beginn, 1.0), 0.0, 1.0);
    if (const Spur* p = findeSpur(auftrag, spur::kPitch)) a.pitchCent = spurWert(*p, erste.beginn, 0.0);
    if (const Spur* v = findeSpur(auftrag, spur::kVibrato)) a.vibratoCent = spurWert(*v, erste.beginn, 0.0);
    return a;
}

BlechKern::BlechKern(BlechSpiel spiel) : m_spiel(std::move(spiel)) {}

Frames BlechKern::nachklang(const Tonauftrag& auftrag, Frames hoechstens) const
{
    if (auftrag.noten.empty()) return std::min<Frames>(hoechstens, 1);
    return std::clamp<Frames>(static_cast<Frames>(auftrag.rate), 1, std::max<Frames>(1, hoechstens));
}

void BlechKern::rechne(const Tonauftrag& auftrag, std::vector<float>& ton, Innere* innere) const
{
    if (auftrag.noten.empty())
    {
        ton.assign(static_cast<std::size_t>(std::max<Frames>(0, auftrag.frames)), 0.0f);
        return;
    }
    const bool kessel = innere != nullptr && std::find(innere->gewuenscht.begin(), innere->gewuenscht.end(), kInnererKessel) != innere->gewuenscht.end();
    BlechInnen i;
    i.kesselMerken = kessel;
    rechneBlechTon(m_spiel, anschlagAus(auftrag), ton, auftrag.frames, kessel ? &i : nullptr);
    if (kessel) innere->ergebnis.push_back(InnereGroesse{std::string(kInnererKessel), "Pa", std::move(i.kessel)});
}

}  // namespace lumi::kern::blech
