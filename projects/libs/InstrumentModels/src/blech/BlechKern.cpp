/**
 * @file BlechKern.cpp
 * @brief InstrumentModels, Kern `lipReed`: Tafel, Werte ↔ Spiel, Adapter, Vorlagen (Rechenfassung 4, 34m-10g-3; Herleitung im
 *        Kopf von `BlechKern.hpp` und `Blech.hpp`)
 */
#include "InstrumentModels/blech/BlechKern.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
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
constexpr std::string_view kTasten = "keys";
constexpr std::string_view kResonator = "resonator";
constexpr std::string_view kMundstueck = "mouthpieceSections";
constexpr std::string_view kVentile = "valves";
constexpr std::string_view kAbschnitte = "boreSections";
constexpr std::string_view kDaempfer = "mutes";
constexpr std::string_view kVerluste = "boreLosses";
/// 34m-10f-1: das Flussgesetz (Liste von `FlussPunkt`)
constexpr std::string_view kFluss = "airFlow";
/// 34m-10f-3 (FS1 a): die gespielte Dynamik je Taste (Liste von `DynamikPunkt`)
constexpr std::string_view kDynamikTafel = "dynamicLevels";
/// 34m-10f-5 (ST1-1 a): der Grundton des offenen Rohrs und die Streuung der Intonation je Teilton (Liste von `StreuPunkt`)
constexpr std::string_view kRohrGrund = "openPipeFundamental";
constexpr std::string_view kStreuung = "intonationSpread";
/// 34m-10g-3 (S293): Werte, mit denen nur der Stimmer rechnet (BF2 a, NG2 a) — sie klingen nicht selbst, lassen aber Gestimmtes
/// veralten
constexpr std::string_view kNurKette[] = {"valveTime",       "slideAcceleration", "softTongueDepth",
                                         "softTongueWidth", "slideLegatoTongue", "glissandoTime"};  ///< 34m-10h: wirken nur am Wechsel einer Kette
constexpr std::string_view kNurStimmer[] = {"pressureMost", "slideAllowance", "slideAboveResonance"};

/// Die Gruppen der Tafel in ihrer Reihenfolge (`werteAus` schreibt in derselben).
constexpr std::string_view kGruppen[] = {"Keys", "Bore", "Mouthpiece", "Lip", "Blowing", "Breath", "Mutes", "Tunable", "Output"};

/// 34m-10d-1 (AT1-1 a, AT2-1 a, SA1 a): die Werte des Zufalls — sie wirken nur mit einer Saat und gehen nicht in den Abdruck
/// gestimmter Werte ein (der Stimmer stimmt ohne Zufall)
constexpr std::string_view kZufallsWerte[] = {"lipSpreadPp",      "lipSpreadMf",      "lipSpreadFf",      "pressureSpreadPp",
                                              "pressureSpreadMf", "pressureSpreadFf", "spreadCornerPp",   "spreadCornerMf",
                                              "spreadCornerFf",   "jetNoisePp",       "jetNoiseMf",       "jetNoiseFf",
                                              "jetNoiseQ",        "jetNoisePerVelocity"};
/// … davon die, die Zufall einschalten (ueber 0)
constexpr std::string_view kZufallAn[] = {"lipSpreadPp",      "lipSpreadMf",      "lipSpreadFf", "pressureSpreadPp",
                                          "pressureSpreadMf", "pressureSpreadFf", "jetNoisePp",  "jetNoiseMf",
                                          "jetNoiseFf"};

/// Das Spiel aus gerichteten Werten ohne `bereite` (billig: keine Filter, keine Pole) — `spielAus` und die Auskunft.
BlechSpiel spielUnvorbereitet(const Werte& werte);

bool istZufallsWert(std::string_view name)
{
    return std::find(std::begin(kZufallsWerte), std::end(kZufallsWerte), name) != std::end(kZufallsWerte);
}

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

/// Eine Zahl, die nicht unmittelbar ein Feld von S ist (etwa in der Bohrung): Lesen und Setzen als Funktionen.
template <typename S>
Feld<S> zahlUeber(std::string_view name, std::string_view titel, std::string_view gruppe, std::string_view einheit, double von, double bis,
                  std::function<double(const S&)> lies, std::function<void(S&, double)> setze)
{
    return Feld<S>{angabe(name, titel, gruppe, WertArt::Zahl, einheit, von, bis), [lies](const S& s) { return Wert{lies(s)}; },
                   [setze](S& s, const Wert& w) {
                       if (const auto* d = std::get_if<double>(&w)) setze(s, *d);
                   }};
}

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

const std::vector<Feld<Taste>>& tastenFelder()
{
    static const std::vector<Feld<Taste>> f = {
        ganzzahl<Taste>("key", "Key", "", "MIDI", kUmfangMin, kUmfangMax, &Taste::note),
        ganzzahl<Taste>("harmonic", "Natural tone (0 = equal temperament)", "", "", 0, 64, &Taste::naturton),
        ganzzahl<Taste>("fingering", "Valves pressed (bit k = valve k; -1 = none given)", "", "", -1, 255, &Taste::griff),
    };
    return f;
}

const std::vector<Feld<DynamikPunkt>>& dynamikFelder()
{
    static const std::vector<Feld<DynamikPunkt>> f = {
        ganzzahl<DynamikPunkt>("key", "Key", "", "MIDI", kUmfangMin, kUmfangMax, &DynamikPunkt::note),
        zahl<DynamikPunkt>("pp", "Level of pp under ff", "", "dB", -60.0, 0.0, &DynamikPunkt::pp),
        zahl<DynamikPunkt>("mf", "Level of mf under ff", "", "dB", -60.0, 0.0, &DynamikPunkt::mf),
        zahl<DynamikPunkt>("ff", "Level of ff", "", "dB", -60.0, 0.0, &DynamikPunkt::ff),
    };
    return f;
}

const std::vector<Feld<StreuPunkt>>& streuFelder()
{
    static const std::vector<Feld<StreuPunkt>> f = {
        ganzzahl<StreuPunkt>("harmonic", "Harmonic of the bore the key sounds on", "", "", 1, 64, &StreuPunkt::teilton),
        zahl<StreuPunkt>("sd", "Standard deviation of the intonation", "", "cent", 0.0, 100.0, &StreuPunkt::cent),
    };
    return f;
}

const std::vector<Feld<FlussPunkt>>& flussFelder()
{
    static const std::vector<Feld<FlussPunkt>> f = {
        zahl<FlussPunkt>("frequency", "Frequency of the note", "", "Hz", 0.0, 20000.0, &FlussPunkt::hz),
        zahl<FlussPunkt>("flowPp", "Air flow at pp (0 = not measured here)", "", "l/s", 0.0, 10.0, &FlussPunkt::pp),
        zahl<FlussPunkt>("flowMf", "Air flow at mf (0 = not measured here)", "", "l/s", 0.0, 10.0, &FlussPunkt::mf),
        zahl<FlussPunkt>("flowFf", "Air flow at ff (0 = not measured here)", "", "l/s", 0.0, 10.0, &FlussPunkt::ff),
    };
    return f;
}

const std::vector<Feld<Abschnitt>>& abschnittFelder()
{
    static const std::vector<Feld<Abschnitt>> f = {
        zahl<Abschnitt>("length", "Length", "", "m", 0.0, 20.0, &Abschnitt::laengeM),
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
        [] {
            // 34m-8 (Skizze S271): die Art des Daempfers, ihr Name steht in der Spur `mute`
            ParameterAngabe a = angabe("kind", "Kind", "", WertArt::Wahl);
            a.wahlen = {kDaempferArten.begin(), kDaempferArten.end()};
            return Feld<Daempfer>{std::move(a), [](const Daempfer& d) { return Wert{d.art}; },
                                  [](Daempfer& d, const Wert& w) {
                                      if (const auto* t = std::get_if<std::string>(&w)) d.art = *t;
                                  }};
        }(),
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
            zahl<BlechSpiel>("naturalBase", "Fundamental of the natural tones", "Keys", "Hz", 1.0, 1000.0, &BlechSpiel::naturGrundHz),
        };
        ParameterAngabe r = angabe(kResonator, "Air column", "Bore", WertArt::Wahl);
        r.wahlen = {"loop", "modal"};
        v.push_back(Feld<BlechSpiel>{std::move(r),
                                     [](const BlechSpiel& s) { return Wert{std::string(s.resonator == Resonator::Modal ? "modal" : "loop")}; },
                                     [](BlechSpiel& s, const Wert& w) {
                                         if (const auto* t = std::get_if<std::string>(&w)) s.resonator = *t == "modal" ? Resonator::Modal : Resonator::Schleife;
                                     }});
        v.push_back(zahlUeber<BlechSpiel>(
            "cylinderRadius", "Cylinder radius", "Bore", "m", 1e-4, 0.2, [](const BlechSpiel& s) { return s.bohrung.zylinderRadiusM; },
            [](BlechSpiel& s, double x) { s.bohrung.zylinderRadiusM = x; }));
        v.push_back(zahlUeber<BlechSpiel>(
            "cylinderLength", "Cylinder length", "Bore", "m", 0.0, 20.0, [](const BlechSpiel& s) { return s.bohrung.zylinderLaengeM; },
            [](BlechSpiel& s, double x) { s.bohrung.zylinderLaengeM = x; }));
        v.push_back(zahl<BlechSpiel>("slideMax", "Slide extension at most", "Bore", "m", 0.0, 2.0, &BlechSpiel::zugMaxM));
        v.push_back(zahl<BlechSpiel>("slideAllowance", "Tuning: longer slide while the threshold rises at most by this share", "Bore", "", 0.0,
                                     1.0, &BlechSpiel::zugZugabe));
        v.push_back(zahl<BlechSpiel>("slideAboveResonance", "Tuning: longer slide, the note at most this far above the resonance", "Bore",
                                     "cent", 0.0, 200.0, &BlechSpiel::zugLageCent));
        v.push_back(zahl<BlechSpiel>("airTemperature", "Temperature of the (dry) air in the played bore", "Bore", "°C", 0.0, 45.0,
                                     &BlechSpiel::luftC));
        // 34m-10f-5 (ST1-1 a): der Grundton des offenen Rohrs — mit der gestimmten Zusatzlaenge der Teilton je Taste
        v.push_back(zahl<BlechSpiel>(kRohrGrund, "Fundamental of the open pipe (0 = natural tones only)", "Bore", "Hz", 0.0, 1000.0,
                                     &BlechSpiel::rohrGrundHz));
        v.push_back(Feld<BlechSpiel>{angabe(kVerluste, "Wall losses", "Bore", WertArt::Schalter),
                                     [](const BlechSpiel& s) { return Wert{s.bohrung.rest.verluste}; },
                                     [](BlechSpiel& s, const Wert& w) {
                                         if (const auto* b = std::get_if<bool>(&w)) s.bohrung.rest.verluste = s.bohrung.eingang.verluste = *b;
                                     }});
        v.push_back(ganzzahl<BlechSpiel>("modalPoles", "Poles of the modal air column", "Bore", "", 1, 256, &BlechSpiel::modalPole));
        v.push_back(zahl<BlechSpiel>("brassiness", "Brassiness (gamma + 1) / 2", "Bore", "", 0.0, 2.0, &BlechSpiel::beta));
        v.push_back(zahl<BlechSpiel>("brassinessCutoff", "Brassiness: cutoff of the mean pressure", "Bore", "Hz", 0.0, 100.0,
                                     &BlechSpiel::schmetternEckHz));
        v.push_back(zahl<BlechSpiel>("mouthpieceLength", "Length of the mouthpiece", "Mouthpiece", "m", 0.0, 1.0, &BlechSpiel::mundstueckM));
        v.push_back(zahl<BlechSpiel>("lipMass", "Lip mass per area at the reference frequency", "Lip", "kg/m²", 0.05, 50.0,
                                     &BlechSpiel::lippeMasseJeFlaeche));
        v.push_back(zahl<BlechSpiel>("lipMassFrequency", "Reference frequency of the lip mass (0 = constant)", "Lip", "Hz", 0.0, 5000.0,
                                     &BlechSpiel::lippeMasseBeiHz));
        v.push_back(zahl<BlechSpiel>("lipMassExponent", "Exponent of the lip mass over the lip frequency", "Lip", "", -3.0, 3.0,
                                     &BlechSpiel::lippeMasseExponent));
        v.push_back(zahl<BlechSpiel>("lipQ", "Lip quality factor", "Lip", "", 0.3, 100.0, &BlechSpiel::lippeGuete));
        v.push_back(zahl<BlechSpiel>("lipWidth", "Lip width", "Lip", "m", 1e-3, 0.05, &BlechSpiel::lippeBreiteM));
        v.push_back(zahl<BlechSpiel>("lipGap", "Lip rest opening at the reference frequency", "Lip", "m", 0.0, 1e-2, &BlechSpiel::lippeSpaltM));
        v.push_back(zahl<BlechSpiel>("lipGapFrequency", "Reference frequency of the rest opening", "Lip", "Hz", 0.0, 5000.0,
                                     &BlechSpiel::lippeSpaltBeiHz));
        v.push_back(zahl<BlechSpiel>("lipGapExponent", "Exponent of the rest opening over the lip frequency", "Lip", "", -3.0, 3.0,
                                     &BlechSpiel::lippeSpaltExponent));
        // LB1-1 a, LW1 a, NG1 a: die zweite Schwingung, nach innen schlagend
        v.push_back(zahl<BlechSpiel>("lipSecondStrength", "Second lip mode (inward): strength against the first (0 = none)", "Lip", "", 0.0,
                                     5.0, &BlechSpiel::lippeQuerStaerke));
        v.push_back(zahl<BlechSpiel>("lipSecondRatio", "Second lip mode: frequency over the first", "Lip", "", 1.01, 3.0,
                                     &BlechSpiel::lippeQuerVerhaeltnis));
        v.push_back(zahl<BlechSpiel>("lipSecondQ", "Second lip mode: quality factor", "Lip", "", 0.3, 100.0, &BlechSpiel::lippeQuerGuete));
        v.push_back(zahl<BlechSpiel>("lipSecondFrequency", "Second lip mode: reference frequency of the strength (0 = constant)", "Lip", "Hz",
                                     0.0, 5000.0, &BlechSpiel::lippeQuerBeiHz));
        v.push_back(zahl<BlechSpiel>("lipSecondExponent", "Second lip mode: exponent of the strength over the lip frequency", "Lip", "", -5.0,
                                     5.0, &BlechSpiel::lippeQuerExponent));
        v.push_back(zahl<BlechSpiel>("lipSecondMost", "Second lip mode: strength at most", "Lip", "", 0.0, 5.0,
                                     &BlechSpiel::lippeQuerHoechstens));
        v.push_back(zahl<BlechSpiel>("lipSecondRounding", "Second lip mode: rounding into the most (0 = hard corner)", "Lip", "", 0.0, 20.0,
                                     &BlechSpiel::lippeQuerRundung));
        v.push_back(zahl<BlechSpiel>("pressurePp", "Blowing pressure at pp (times the threshold)", "Blowing", "", 1.0, 20.0, &BlechSpiel::ppFaktor));
        v.push_back(zahl<BlechSpiel>("pressureFf", "Blowing pressure at ff (times the threshold)", "Blowing", "", 1.0, 50.0, &BlechSpiel::ffFaktor));
        v.push_back(zahl<BlechSpiel>("pressureMost", "Tuning: blowing pressure at most (0 = no limit)", "Blowing", "Pa", 0.0, 1e5,
                                     &BlechSpiel::druckHoechstPa));
        v.push_back(zahl<BlechSpiel>("untunedThreshold", "Threshold without tuning", "Blowing", "Pa", 1.0, 1e5, &BlechSpiel::schwelleOhneStimmungPa));
        v.push_back(zahl<BlechSpiel>("attackTime", "Rise of the pressure", "Blowing", "s", 1e-4, 1.0, &BlechSpiel::anblasS));
        v.push_back(zahl<BlechSpiel>("pressureRelease", "Release of the pressure", "Blowing", "s", 1e-4, 2.0, &BlechSpiel::absetzenS));
        v.push_back(zahl<BlechSpiel>("slideTime", "Slide movement", "Blowing", "s", 1e-3, 2.0, &BlechSpiel::zugBewegungS));
        // 34m-10h-1: am Wechsel zweier gebundener Noten
        v.push_back(zahl<BlechSpiel>("valveTime", "Bound notes: movement of the valves", "Blowing", "s", 0.0, 0.5, &BlechSpiel::ventilZeitS));
        v.push_back(zahl<BlechSpiel>("slideAcceleration", "Bound notes: acceleration of the hand at the slide", "Blowing", "m/s²", 0.5, 1000.0,
                                     &BlechSpiel::handBeschleunigung));
        // 34m-10h-2 (BH1 a, BH3 a): weicher Stoss und Glissando
        v.push_back(zahl<BlechSpiel>("softTongueDepth", "Soft tongue: drop of the blowing pressure", "Blowing", "", 0.0, 1.0, &BlechSpiel::stossTiefe));
        v.push_back(zahl<BlechSpiel>("softTongueWidth", "Soft tongue: width of the drop", "Blowing", "s", 0.005, 0.3, &BlechSpiel::stossBreiteS));
        v.push_back(zahl<BlechSpiel>("slideLegatoTongue", "Legato with a moving slide: drop of the blowing pressure (0 = none)", "Blowing", "", 0.0,
                                     1.0, &BlechSpiel::legatoStossTiefe));
        v.push_back(zahl<BlechSpiel>("glissandoTime", "Slide (glissando): time per semitone", "Blowing", "s", 0.025, 1.0, &BlechSpiel::glissandoS));
        v.push_back(zahl<BlechSpiel>("vocalWeight", "Vocal tract", "Blowing", "", 0.0, 1.0, &BlechSpiel::vokalGewicht));
        v.push_back(zahl<BlechSpiel>("vocalFormant1", "Vocal tract resonance 1", "Blowing", "Hz", 50.0, 10000.0, &BlechSpiel::vokalHz1));
        v.push_back(zahl<BlechSpiel>("vocalFormant2", "Vocal tract resonance 2", "Blowing", "Hz", 50.0, 10000.0, &BlechSpiel::vokalHz2));
        v.push_back(zahl<BlechSpiel>("vocalQ", "Vocal tract quality factor", "Blowing", "", 0.5, 100.0, &BlechSpiel::vokalQ));
        v.push_back(zahl<BlechSpiel>("vocalPeak", "Vocal tract impedance peak", "Blowing", "Pa·s/m³", 0.0, 1e9, &BlechSpiel::vokalSpitzePa));
        v.push_back(zahl<BlechSpiel>("growlArea", "Growl: opening of the vocal folds", "Blowing", "m²", 0.0, 1e-3, &BlechSpiel::growlFlaecheM2));
        v.push_back(zahl<BlechSpiel>("mouthVolume", "Growl: mouth volume", "Blowing", "m³", 1e-7, 1e-2, &BlechSpiel::mundM3));
        v.push_back(zahl<BlechSpiel>("growlInterval", "Growl: sung interval to the note", "Blowing", "semitones", -36.0, 36.0,
                                     &BlechSpiel::growlIntervall));
        v.push_back(zahl<BlechSpiel>("endDepth", "Fall / doit: depth", "Blowing", "semitones", 0.0, 24.0, &BlechSpiel::endeTiefe));
        v.push_back(zahl<BlechSpiel>("endLength", "Fall / doit: length", "Blowing", "s", 0.01, 2.0, &BlechSpiel::endeLaengeS));
        // 34m-10d-1 (AT1-1 a, AT1-2 a, AT2-3 a): Schwankung im Dauerton und Turbulenz im Kessel, nur mit einer Saat
        v.push_back(zahl<BlechSpiel>("lipSpreadPp", "Lip resonance: natural spread, pp", "Breath", "", 0.0, 0.05, &BlechSpiel::lippeStreuPp));
        v.push_back(zahl<BlechSpiel>("lipSpreadMf", "Lip resonance: natural spread, mf", "Breath", "", 0.0, 0.05, &BlechSpiel::lippeStreuMf));
        v.push_back(zahl<BlechSpiel>("lipSpreadFf", "Lip resonance: natural spread, ff", "Breath", "", 0.0, 0.05, &BlechSpiel::lippeStreuFf));
        v.push_back(zahl<BlechSpiel>("pressureSpreadPp", "Blowing pressure: natural spread, pp", "Breath", "", 0.0, 0.5,
                                     &BlechSpiel::druckStreuPp));
        v.push_back(zahl<BlechSpiel>("pressureSpreadMf", "Blowing pressure: natural spread, mf", "Breath", "", 0.0, 0.5,
                                     &BlechSpiel::druckStreuMf));
        v.push_back(zahl<BlechSpiel>("pressureSpreadFf", "Blowing pressure: natural spread, ff", "Breath", "", 0.0, 0.5,
                                     &BlechSpiel::druckStreuFf));
        v.push_back(zahl<BlechSpiel>("spreadCornerPp", "Natural spread: corner frequency, pp", "Breath", "Hz", 0.05, 20.0, &BlechSpiel::streuEckPp));
        v.push_back(zahl<BlechSpiel>("spreadCornerMf", "Natural spread: corner frequency, mf", "Breath", "Hz", 0.05, 20.0, &BlechSpiel::streuEckMf));
        v.push_back(zahl<BlechSpiel>("spreadCornerFf", "Natural spread: corner frequency, ff", "Breath", "Hz", 0.05, 20.0, &BlechSpiel::streuEckFf));
        // AT2-3 a: Turbulenz im Kessel als Drucksprung ε · ½ρU² · ξ, ε je Staerke
        v.push_back(zahl<BlechSpiel>("jetNoisePp", "Breath noise: turbulence in the cup, pp", "Breath", "", 0.0, 1.0, &BlechSpiel::strahlRauschenPp));
        v.push_back(zahl<BlechSpiel>("jetNoiseMf", "Breath noise: turbulence in the cup, mf", "Breath", "", 0.0, 1.0, &BlechSpiel::strahlRauschenMf));
        v.push_back(zahl<BlechSpiel>("jetNoiseFf", "Breath noise: turbulence in the cup, ff", "Breath", "", 0.0, 1.0, &BlechSpiel::strahlRauschenFf));
        v.push_back(zahl<BlechSpiel>("jetNoiseQ", "Breath noise: quality factor of the band", "Breath", "", 0.1, 20.0, &BlechSpiel::strahlRauschenQ));
        v.push_back(zahl<BlechSpiel>("jetNoisePerVelocity", "Breath noise: band centre per jet velocity", "Breath", "Hz/(m/s)", 0.0, 1000.0,
                                     &BlechSpiel::strahlRauschenJeU));
        v.push_back(ganzzahl<BlechSpiel>(kSpurDaempfer, "Mute (0 = open, k = the k-th of the list)", "Mutes", "", 0, 8, &BlechSpiel::daempferVorgabe));
        v.push_back(zahl<BlechSpiel>(kSpurWah, "Wah-wah: the hand at the mute (1 = open … 0 = closed)", "Mutes", "", 0.0, 1.0,
                                     &BlechSpiel::wahVorgabe));
        return v;
    }();
    return f;
}

/// Eine gestimmte Kurve des Spiels in der Tafel (IK2-11 a), in der Reihenfolge des Stimmers.
struct GestimmtFeld
{
    std::string name, titel, einheit, herkunft;
    double von, bis;
    Skala skala;
    std::function<Kurve&(BlechSpiel&)> zu;  ///< seit S272 (BD1 a) ein Zugriff: die Stufen liegen in einer Liste
};

const std::vector<GestimmtFeld>& gestimmtFelder()
{
    static const std::vector<GestimmtFeld> f = [] {
        std::vector<GestimmtFeld> v = {
        {std::string(kLippe), "Lip resonance / key, mf", "", "tuned through the model: the lip resonance over the target of the key so that it plays the key at mf",
         0.01, 10.0, Skala::Linear, &BlechSpiel::lippeJeNote},
        {std::string(kLippeLeise), "Lip resonance / key, pp", "", "tuned through the model like lipRatio, at pp", 0.01, 10.0, Skala::Linear,
         &BlechSpiel::lippeJeNoteLeise},
        {std::string(kLippeLaut), "Lip resonance / key, ff", "", "tuned through the model like lipRatio, at ff", 0.01, 10.0, Skala::Linear,
         &BlechSpiel::lippeJeNoteLaut},
        {std::string(kZug), "Extra cylinder length per key", "m",
         "tuned through the model: the slide position (with a slide) or the fingering (with valves) for the key", 0.0, 10.0, Skala::Linear,
         &BlechSpiel::zugJeNote},
        {std::string(kSchwelle), "Blowing threshold per key", "Pa",
         "tuned through the model: the threshold at the tuned note (LR14 a: pp blows 1.25 times, ff 3.4 times this)", 1.0, 1e6,
         Skala::Logarithmisch, &BlechSpiel::schwelleJeNote},
        {std::string(kEnde), "End of the characteristic per key", "Pa",
         "tuned through the model: the first drop of the characteristic over the blowing pressure (LR14 a: ff at most this)", 1.0, 1e6,
         Skala::Logarithmisch, &BlechSpiel::endeJeNote},
        {std::string(kOeffnung), "Lip opening at the start / rest opening, mf", "",
         "tuned through the model: the largest opening of the lip in the steady state of the key at mf over the rest opening; there the "
         "lip starts when the tongue releases it (LR16 a)",
         0.0, 100.0, Skala::Linear, &BlechSpiel::oeffnungJeNote},
        {std::string(kOeffnungLeise), "Lip opening at the start / rest opening, pp", "", "tuned through the model like lipOpening, at pp", 0.0, 100.0,
         Skala::Linear, &BlechSpiel::oeffnungJeNoteLeise},
        {std::string(kOeffnungLaut), "Lip opening at the start / rest opening, ff", "", "tuned through the model like lipOpening, at ff", 0.0, 100.0,
         Skala::Linear, &BlechSpiel::oeffnungJeNoteLaut},
        {std::string(kNachklang), "Release time per key", "s",
         "tuned through the model: after the end of the note until the sound stays 60 dB below the held note, at pp (BW4 a, like ZV11 a)",
         0.001, 20.0, Skala::Logarithmisch, &BlechSpiel::nachklangJeNote},
        };
        // BD1 a, BD2 a (S272): Stufe → Staerke je Taste am Dauerton, wie ZV10 a an der Zunge
        for (int k = 0; k < dynamik::kStufen; ++k)
        {
            const std::string titel = "Strength at " + std::to_string(dynamik::stufeDb(k)) + " dB";
            v.push_back({dynamik::stufenName(k), titel, "",
                         "tuned through the model (BD1 a, BD2 a): the expression at which the key sounds this many dB quieter than "
                         "at expression 1, at the steady tone (K-weighted level in 1 m of the last 0.6 s, within 0.05 dB); 0 below "
                         "the dynamics of the key, the rest goes to the level (BD3 a); strength = this value times the expression "
                         "(SK4 a)",
                         0.0, 1.0, Skala::Linear,
                         [k](BlechSpiel& s) -> Kurve& { return s.staerkeJeStufe[static_cast<std::size_t>(k)]; }});
        }
        v.push_back({std::string(dynamik::kDynamik), "Dynamic range", "dB",
                     "tuned through the model (BD3 a): how much quieter the steady tone of the key sounds at expression 0 than at "
                     "1; below it a level plays expression 0 and lowers the output by the rest",
                     0.0, 120.0, Skala::Linear, [](BlechSpiel& s) -> Kurve& { return s.dynamikDb; }});
        // ST1-2 a (S282): der Anteil eines Versatzes der Lippe am gespielten Ton — fuer die Streuung je Vorkommen; geht nicht in
        // den Ton ein
        v.push_back({std::string(kLippenAnteil), "Played pitch per cent of lip offset, mf", "",
                     "tuned through the model (ST1-2 a, S282): the steady tone of the key at mf with the lane lip at +10 and -10 "
                     "cent, the change of the played pitch over 20 cent (tonhoeheNahe); the spread of the intonation divides "
                     "its standard deviation by this share so that the played pitch spreads as measured (Bertsch 1998), at most "
                     "50 cent on the lip; not used for the sound",
                     -10.0, 10.0, Skala::Linear, [](BlechSpiel& s) -> Kurve& { return s.lippenAnteilJeNote; }});
        return v;
    }();
    return f;
}

/// Belegkraft und Herkunft der Vorgaben (tafelweit, der Text nennt alle drei Instrumente; Herleitung lippe-rohr S250).
void belege(ParameterAngabe& a)
{
    const auto setze = [&](Belegkraft b, std::string h) {
        a.belegkraft = b;
        a.herkunft = std::move(h);
    };
    const std::string& n = a.name;
    if (n == kNameNoteMin || n == kNameNoteMax || n == kTasten)
        setze(Belegkraft::Rechnung, "the playable keys computed in S252: trombone B-flat1 and E2 … D5 without E2 (LR17 a), trumpet F#3 … A#5 with "
                                    "standard fingerings (LR22 a), alphorn natural tones 2 … 18 on their keys: those whose pp blows below "
                                    "25 kPa (BF2 a, S290; LR10 a)");
    else if (n == "naturalBase")
        setze(Belegkraft::Rechnung, "alphorn in F#: the natural tones sound on n · F#1 = n · 46.249 Hz (LR10 a)");
    else if (n == kResonator)
        setze(Belegkraft::Rechnung, "trombone and trumpet as a loop with the mouthpiece as an input element, alphorn as a modal air column "
                                    "with poles of the transfer and complex residues (LR2 a, LR23 a, LR24 a, LR27 a)");
    else if (n == "cylinderRadius" || n == "cylinderLength" || n == "slideMax" || n == kAbschnitte || n == kMundstueck || n == "mouthpieceLength")
        setze(Belegkraft::Quelle, "trombone Conn 88H after Braden 2006 Tab. 5.1 and Fig. 5.3 (LR7 a), trumpet Smith-Watkins after "
                                  "Harrison-Harsley 2018 Fig. 4.15 with a tuning slide of 21 mm set on the measured impedance, Fig. 4.16 "
                                  "(LR22 a, LF2 a), alphorn after Marcinno et al. "
                                  "2026 Tab. 3 horn 3 and Fig. 3b with the mouthpiece after Schneider 1995, the cup as a bowl (depth 23 mm, "
                                  "rim 18 mm, paraboloid, 3.5 cm3; shape assumed, Schneider names it) and the extension to F# in cone 1 "
                                  "(LR11-2 a; 3.400 m without mouthpiece so that mf lies in the middle of the sounding range, LF2 a); "
                                  "the end without flange after Silva et al. 2009 (LR20 a)");
    else if (n == kVentile)
        setze(Belegkraft::Rechnung, "trumpet: 2 / 1 / 3 semitones as L·(2^(k/12) − 1) with L = c/(2 · 116.54 Hz) = 1.4898 m at 26.85 °C (computed; "
                                    "measured valve slides open)");
    else if (n == kVerluste)
        setze(Belegkraft::Offen, "wall losses after Keefe 1984 / Chaigne & Kergomard 2016 in first order (from memory in IC, open)");
    else if (n == "modalPoles")
        setze(Belegkraft::Rechnung, "alphorn: all 115 poles below 6 kHz (3.400 m, 26.85 °C), above them a high-pass with its corner at half the last pole, "
                                    "carrying the mean real part of the exact input impedance up to 20 kHz at every rate; passive, peaks "
                                    "1–22 within 1.1 cent (RT3 e, S274; before 32 poles up to 1.5 kHz, LR23 a)");
    else if (n == "brassiness" || n == "brassinessCutoff")
        setze(Belegkraft::Quelle, "(gamma + 1) / 2 = 1.2 (Burgers), times the ratio of the brassiness potential of the bore behind the "
                                  "mouthpiece to that of the cylinder (Logie 2012 eq. 2.19; LR13 a); the wave without its mean "
                                  "(low pass 2 Hz, LR12 a); alphorn without (B = 0.25)");
    else if (n == "airTemperature")
        setze(Belegkraft::Quelle, "dry air at 26.85 °C (300 K) after Benade / Keefe, Harrison-Harsley 2018 Tab. 2.4 (LF1 a, S287): the played "
                                  "trombone measured equivalent to 25.0–28.8 °C dry, carbon dioxide against warmth and humidity (Boutin et al. "
                                  "2013); transferred to trumpet and alphorn");
    else if (n == "lipMassExponent" || n == "lipGapExponent")
        setze(Belegkraft::Rechnung, "one law for trombone, trumpet and alphorn (LW1 a, S289): the exponent with the smallest common spread of the "
                                    "computed over the measured threshold on trombone (Gilbert et al. 2018 Fig. 4) and trumpet (Doc et al. "
                                    "2023 Tab. I) out of 16 pairs: mean 0.73, factor 1.09");
    else if (n == "lipMass" || n == "lipMassFrequency" || n == "lipGap" || n == "lipGapFrequency" || n == "lipQ" || n == "lipWidth")
        setze(Belegkraft::Quelle, "one lip for trombone, trumpet and alphorn (LW1 a, S289; changes LR8 a, HP5 a, LR15 a): Cullen, Gilbert & "
                                  "Campbell 2000 Tab. B, embouchures 8–10 of artificial lips at 210 Hz: 16.7 kg/m², rest opening 0.49 mm, Q 9.5; "
                                  "width 12 mm; measured on artificial lips, transferred (human lips at rest: Q 1.5–2.4, Newton 2009 Tab. 4.2)");
    else if (n == "lipSecondStrength" || n == "lipSecondRatio" || n == "lipSecondQ")
        setze(Belegkraft::Quelle, "the second lip mode, striking inwards (LB1-1 a, S286): medians of Cullen, Gilbert & Campbell 2000 Tab. B — "
                                  "strength 1.1 (0.81–2.0), ratio 1.18 (1.17–1.24), Q2 = 1.2 · Q1 (0.76–1.68); with it the note passes the "
                                  "resonance downwards as measured (Boutin, Smith & Wolfe 2020)");
    else if (n == "lipSecondFrequency" || n == "lipSecondExponent" || n == "lipSecondMost" || n == "lipSecondRounding")
        setze(Belegkraft::Rechnung, "fitted (NG1 a, S292; changes LQ1 a): strength = 1.1 · (1 + (155 Hz / f_L)^6)^(-1/3), set on the loudness "
                                    "over the range (trombone 19.6 LU), the threshold of B-flat2 (0.99 of Gilbert et al. 2018) and the "
                                    "tuning; the direction, a weaker second mode at low lips, after Newton 2009 (two players, pp. 111–115); "
                                    "known deviation: trumpet B-flat3 at 1.32 times the threshold of Doc et al. 2023");
    else if (n == "slideAllowance" || n == "slideAboveResonance")
        setze(Belegkraft::Rechnung, "fitted, for the tuning only (NG2 a, S292): from the lowest threshold the slide of the trombone goes longer "
                                    "while the threshold rises at most 2 %, at most 30 cent above the resonance (players measured 14–27 cent "
                                    "above it on B-flat2, Boutin et al. 2013, 2020); 0 = off (no slide)");
    else if (n == "pressureMost")
        setze(Belegkraft::Quelle, "for the tuning only (BF2 a, S290): the largest blowing pressure measured on a player, 25 kPa (Fletcher & "
                                  "Tarnopolsky 1999 p. 875, trumpet); the end of the characteristic and ff lie there at most; transferred to "
                                  "trombone and alphorn");
    else if (n == "pressurePp" || n == "pressureFf")
        setze(Belegkraft::Quelle, "1.25 and 3.4 times the threshold of the model at the tuned note (LR14 a, BF1 a; 3.4 the median of the largest "
                                  "over the smallest pressure in Velut 2016 and Fletcher & Tarnopolsky 1999; 1.25: the piano of Gilbert et al. "
                                  "2018 at 1.24–1.49 times)");
    else if (n == "untunedThreshold")
        setze(Belegkraft::Offen, "used only without a tuned threshold (open)");
    else if (n == "valveTime")
        setze(Belegkraft::Quelle, "34m-10h-1 (S294): the extra length of the valves glides for 20 ms from the change of two bound notes; "
                                  "the lower end of 20-30 ms for a valve slur on the page The Viennese Horn of the IWK Vienna (a weak "
                                  "source: the study behind it not read); from 10 ms the click of the jump is gone; assumption");
    else if (n == "slideAcceleration")
        setze(Belegkraft::Quelle, "34m-10h-1 (S294): T = 2 * sqrt(travel of the hand / a), half a cosine centred on the change of two bound "
                                  "notes; 13 m/s² read from Ekdahl 2001 Fig. 5.4 (0.43 m at a peak of 2.3-2.5 m/s) and Kemp et al. 2015 "
                                  "Fig. 2 (0.3 m in 0.3 s): the fast limit, neighbouring positions are slower in quiet playing");
    else if (n == "softTongueDepth" || n == "softTongueWidth" || n == "slideLegatoTongue")
        setze(Belegkraft::Offen, "34m-10h-2 (BH1 a): the tongue narrows the way to the lip at the change of two bound notes, the blowing pressure drops "
                                 "by this share in a cosine dip; 50 % for soft tongue, 30 % for a legato in which the slide of the trombone moves "
                                 "(it hides the smear), 60 ms wide; assumption, no measurement on a brass instrument found (S294)");
    else if (n == "glissandoTime")
        setze(Belegkraft::Offen, "34m-10h-2 (BH3 a): the glide of lip, pressure and slide into the next note, at least the time of the hand at the "
                                 "slide; 50 ms per semitone, from 25 ms the trumpet dips 18 dB downwards; assumption (S294)");
    else if (n == kDaempfer)
        setze(Belegkraft::Offen, "trombone straight ~77 Hz, cup −20 dB around 1 kHz (report only), harmon with wah-wah (the hand closes "
                                 "to a fifth, open) — Helmholtz resonators at the bell; values open");
    else if (n.rfind("vocal", 0) == 0)
        setze(Belegkraft::Offen, "two resonances after Fletcher et al. 2006 II Tab. I (report only); off (weight 0) on all three");
    else if (n == "growlArea" || n == "mouthVolume" || n == "growlInterval")
        setze(Belegkraft::Offen, "growl as a second valve before the lip (IC T3c a), an articulation of the note (BW2 a); values open");
    else if (n == "endDepth" || n == "endLength")
        setze(Belegkraft::Offen, "fall and doit: the lip glides down or up at the end of the chain, a quadratic glide (IC T3a a), an "
                                 "articulation of the note (BW1 a); values open");
    else if (istZufallsWert(n))
        setze(Belegkraft::Offen, "34m-10d-1: natural spread of pitch and level in the held tone and the breath noise, measured S279 on "
                                 "TU Berlin and Iowa MIS recordings with the same measurement chain as the core "
                                 "(lippe-rohr/proben/2026-12-16_S279_at1_at2_messung.md: lip 0.20-0.35 %, pressure 2-5 %, corner 1-2 Hz; "
                                 "band centre K * U, K about 8 Hz/(m/s), Q 1.4, epsilon 0.01-0.02); values set in 34m-10d-2, the spread again "
                                 "in S293 for the lip with two modes against the same recordings; act only "
                                 "with a seed per occurrence (SA1 a)");
    else if (n == kFluss)
        setze(Belegkraft::Quelle, "34m-10f-1: the air flow per note and strength for the lungs (not used for the sound): trumpet after "
                                  "Freour, Causse & Cossette 2010 (Q1 in the tuning slide, mean over three players, B-flat3 / D5 / "
                                  "B-flat5 at pp / mf / ff), trombone after Freour 2013 Fig. 6.12 (comfortable strength taken as mf) "
                                  "and Fig. 6.13 (smallest and largest flow of pp -> ff -> pp taken as pp and ff), alphorn the law of the "
                                  "trombone as an assumption (FG1 a; no flow measured); report lippe-rohr/recherche/"
                                  "2026-12-17_S281_blech_fluss_volumen_atemstellen.md. Between points log Q is linear over log f, outside "
                                  "along the least-squares slope of that strength, between strengths log Q is linear");
    else if (n == kDynamikTafel)
        setze(Belegkraft::Quelle, "34m-10f-3 (FS1 a): the played dynamics per key for the lungs (not used for the sound) — the air "
                                  "flow reads the level of a note against it: trombone pp and mf from the Iowa MIS recordings 1997 "
                                  "against ff on the same key, averaged over five neighbouring keys (DT2 a), trumpet the distance "
                                  "pp - ff from the TU Berlin trumpet (Weinzierl et al.), mf at 0.61 of the way as on the Iowa trombone "
                                  "(AR3-1 a), measured by LumiViz (lippe-rohr/proben/2026-12-15_S276_dynamiktafel_*); alphorn "
                                  "-21.5 / -9 / 0 dB on every natural tone, the mean of the trombone (assumption, no recording)");
    else if (n == kRohrGrund)
        setze(Belegkraft::Rechnung, "34m-10f-5 (ST1-1 a): the nominal fundamental of the open instrument without slide or valves (trumpet "
                                    "in B-flat B-flat2 = 116.54 Hz as for the valves, tenor trombone B-flat1 = 58.27 Hz); with the tuned "
                                    "extra length it names the harmonic of a key, f = 1 / (1 / f0 + 2 * extra / c); not used for the "
                                    "sound; alphorn 0 (the natural tone of the key)");
    else if (n == kStreuung)
        setze(Belegkraft::Quelle, "34m-10f-5 (ST1 a, ST1-1 a): the spread of the intonation per harmonic — Bertsch 1998 Tab. 1 (35 "
                                  "trumpeters on their own instruments, sounding F3 - F5, standard deviation per note against equal "
                                  "temperament), averaged per harmonic: 2 -> 14.0, 3 -> 9.9, 4 -> 7.4, 5 -> 6.7, 6 -> 8.3 cent (above 6 as "
                                  "6, harmonic 1 as 2); trombone and alphorn with the values of the trumpet as an assumption. Not used "
                                  "for the sound: with Spread on, the planning puts a fixed offset per occurrence of a note on the lane "
                                  "lip, drawn from its seed");
    else if (n == kSpurDaempfer || n == kSpurWah)
        setze(Belegkraft::Rechnung, "played without a lane; the switch lanes mute (at the start of each chain) and wah (over the time) "
                                    "set them (BW3 a)");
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
    if (gruppe == "Keys")
        tue(kTasten, listeAus(s.tasten, tastenFelder()),
            liste<Taste>(kTasten, "Playable keys (empty = every key of the range)", "Keys", tastenFelder(), 0, 88, listeAus(s.tasten, tastenFelder())));
    if (gruppe == "Bore")
    {
        tue(kVentile, listeAus(ventileVon(s), ventilFelder()),
            liste<Ventil>(kVentile, "Valves", "Bore", ventilFelder(), 0, 8, listeAus(ventileVon(s), ventilFelder())));
        tue(kAbschnitte, listeAus(s.bohrung.rest.abschnitte, abschnittFelder()),
            liste<Abschnitt>(kAbschnitte, "Bore behind the cylinder", "Bore", abschnittFelder(), 0, 512,
                             listeAus(s.bohrung.rest.abschnitte, abschnittFelder())));
    }
    if (gruppe == "Mouthpiece")
        tue(kMundstueck, listeAus(s.bohrung.eingang.abschnitte, abschnittFelder()),
            liste<Abschnitt>(kMundstueck, "Mouthpiece and mouthpipe (modal: the whole bore)", "Mouthpiece", abschnittFelder(), 1, 512,
                             listeAus(s.bohrung.eingang.abschnitte, abschnittFelder())));
    if (gruppe == "Breath")
        tue(kFluss, listeAus(s.fluss, flussFelder()),
            liste<FlussPunkt>(kFluss, "Air flow per note and strength (empty = no lungs)", "Breath", flussFelder(), 0, 64,
                              listeAus(s.fluss, flussFelder())));
    if (gruppe == "Breath")
        tue(kDynamikTafel, listeAus(s.dynamikTafel, dynamikFelder()),
            liste<DynamikPunkt>(kDynamikTafel, "Played dynamics per key for the air flow (empty = the strength of the core)", "Breath",
                                dynamikFelder(), 0, 88, listeAus(s.dynamikTafel, dynamikFelder())));
    if (gruppe == "Breath")
        tue(kStreuung, listeAus(s.streuung, streuFelder()),
            liste<StreuPunkt>(kStreuung, "Spread of the intonation per harmonic (empty = no spread)", "Breath", streuFelder(), 0, 64,
                              listeAus(s.streuung, streuFelder())));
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
    // 3 (S277, 34m-10c, SS1 a): die Laufstrecke im Zylinder als konkave Huelle, bandbegrenzt
    // 4 (S293, 34m-10g-3): die Lippe mit zwei Schwingungen, die Luft der gespielten Bohrung
    t.rechenFassung = 4;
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
                // 34m-10f-5: der Grundton des offenen Rohrs nennt nur den Teilton fuer die Streuung — er geht nicht in den Ton ein
                a.klangbestimmend = a.name != kNameNoteMin && a.name != kNameNoteMax && a.name != kRohrGrund &&
                                    std::find(std::begin(kNurStimmer), std::end(kNurStimmer), a.name) == std::end(kNurStimmer);
                a.imAbdruck = !istZufallsWert(a.name) && a.name != kRohrGrund &&  // 34m-10d-1: der Stimmer stimmt ohne Zufall
                              std::find(std::begin(kNurKette), std::end(kNurKette), a.name) == std::end(kNurKette);  // … und ohne Kette
                t.werte.push_back(std::move(a));
            }
        listenDerGruppe(gruppe, vorgabe, [&](std::string_view, Wert, ParameterAngabe l) {
            belege(l);
            l.quellen = quellenIn(vorlage, l.name);
            if (l.name == kFluss || l.name == kDynamikTafel || l.name == kStreuung)
            {
                // 34m-10f-1: der Fluss geht nicht in den Ton ein — er laesst nichts Gestimmtes veralten
                l.klangbestimmend = false;
                l.imAbdruck = false;
            }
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
    bezug.herkunft = "normiere: peak 0.5 at the middle key of the instrument, level 0 (expression 1), held 1 s (IK2-10 a)";
    bezug.klangbestimmend = false;
    t.werte.push_back(std::move(bezug));
    t.bezugWert = std::string(kBezug);
    return t;
}

/// QM1 a: die Quellen der Werte ohne Kurve je Vorlage (34m-7b).
/// Die Lippe, die Luft und die Werte des Stimmers sind seit 34m-10g-3 fuer alle drei gleich (LW1 a, NG1 a, LF1 a).
QuellenJeWert quellenDerBohrung(std::vector<std::string> bohrung)
{
    QuellenJeWert q;
    for (const std::string_view n : {kMundstueck, kAbschnitte, std::string_view("cylinderRadius"), std::string_view("cylinderLength"),
                                     std::string_view("slideMax"), std::string_view("mouthpieceLength")})
        q.emplace_back(std::string(n), bohrung);
    for (const std::string_view n : {"lipMass", "lipMassFrequency", "lipQ", "lipWidth", "lipGap", "lipGapFrequency", "lipSecondStrength",
                                     "lipSecondRatio", "lipSecondQ"})
        q.emplace_back(std::string(n), std::vector<std::string>{"cullen2000"});
    for (const std::string_view n : {"lipMassExponent", "lipGapExponent"})
        q.emplace_back(std::string(n), std::vector<std::string>{"lumiviz", "gilbert2018", "doc2023"});
    for (const std::string_view n : {"lipSecondFrequency", "lipSecondExponent", "lipSecondMost", "lipSecondRounding"})
        q.emplace_back(std::string(n), std::vector<std::string>{"lumiviz", "gilbert2018", "newton2009"});
    q.emplace_back("airTemperature", std::vector<std::string>{"harrisonharsley2018", "boutin2013"});
    q.emplace_back("pressureMost", std::vector<std::string>{"fletcher1999"});
    for (const std::string_view n : {"slideAllowance", "slideAboveResonance"})
        q.emplace_back(std::string(n), std::vector<std::string>{"lumiviz", "boutin2013", "boutin2020"});
    q.emplace_back("brassiness", std::vector<std::string>{"logie2012"});
    // 34m-10h-1: die Bewegung am Wechsel zweier gebundener Noten
    q.emplace_back("valveTime", std::vector<std::string>{"iwkvienna"});
    q.emplace_back("slideAcceleration", std::vector<std::string>{"ekdahl2001", "kemp2015"});
    return q;
}

}  // namespace

const std::vector<Vorlage>& vorlagen()
{
    // 34m-10f-1: die Quellen des Flussgesetzes (das Alphorn mit dem der Posaune, FG1 a)
    // 34m-10f-5 (ST1-1 a): dazu die Streuung der Intonation nach Bertsch 1998 (an allen dreien, an Posaune und Alphorn als Annahme)
    const auto samtFluss = [](QuellenJeWert q, std::string quelle) {
        q.emplace_back(std::string(kFluss), std::vector<std::string>{std::move(quelle)});
        q.emplace_back(std::string(kStreuung), std::vector<std::string>{"bertsch1998"});
        return q;
    };
    static const std::vector<Vorlage> v = {
        {"trombone", "Trombone", baueVorgabePosaune(), samtFluss(quellenDerBohrung({"braden2006", "silva2009"}), "freour2013")},
        {"alphorn", "Alphorn", baueVorgabeAlphorn(),
         samtFluss(quellenDerBohrung({"marcinno2026", "schneider1995", "silva2009"}), "freour2013")},
        {"trumpet", "Trumpet", baueVorgabeTrompete(), samtFluss(quellenDerBohrung({"harrisonharsley2018", "silva2009"}), "freour2010")},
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
        t.auskunft.spuren = {std::string(spur::kExpression), std::string(spur::kPitch), std::string(spur::kVibrato),
                             std::string(kSpurDaempfer), std::string(kSpurWah), std::string(kSpurAtem), std::string(kSpurLippe)};
        // 34m-10e (AT3-1 a): *Atem* und *Lippe* sind Linien, keine Schalter
        t.auskunft.linien = {KernLinie{std::string(kSpurAtem), 0.0, kAtemMax, 1.0, ""},  // SB1 a: bis 2
                             KernLinie{std::string(kSpurLippe), -kLippeCentMax, kLippeCentMax, 0.0, "cent"}};
        t.auskunft.atemLinie = std::string(kSpurAtem);  // 34m-10f-3: der Faktor des Flussgesetzes ist Expression × Atem
        t.auskunft.streuLinie = std::string(kSpurLippe);  // 34m-10f-5 (ST1 a): der Versatz je Vorkommen liegt auf der Lippe
        t.auskunft.anregungDauernd = true;  // 34m-8 (SK4 a, wie ZV3 a): die Expression ist der Blasdruck, kein Pegel
        t.auskunft.geblaseneSpielweise = true;  // 34m-8 (BW1 a, BW2 a): Fall, Doit, Growl an der Note
        t.auskunft.innere = {std::string(kInnererKessel)};
        t.auskunft.vorbereitungTeuer = true;  // Filter bzw. Pole aus der Bohrung (bis rund 1,2 s am Alphorn auf Threads)
        t.auskunft.koerperAnDerSchicht = false;
        t.erzeuge = [](const Werte& w) -> std::shared_ptr<const Tonkern> { return std::make_shared<const BlechKern>(spielAus(w)); };
        // 34m-8 (Skizze S271): die Stufen der Spur mute — offen, dann die Art je Daempfer der Liste
        t.stufenNamen = [](const Werte& w, std::string_view spur) {
            std::vector<std::string> namen;
            if (spur != kSpurDaempfer) return namen;
            namen.emplace_back("open");
            if (const Wert* liste = w.finde(kDaempfer))
                for (const Daempfer& d : eintraegeAus(*liste, daempferFelder())) namen.push_back(d.art);
            return namen;
        };
        // 34m-9 (NT1 a): die spielbaren Tasten mit dem Naturton (LR4 a, LR17 a, LR19 a, LR22 a); leer = der ganze Umfang
        t.spielbareTastenAus = [](const Werte& w) {
            std::vector<SpielbareTaste> tasten;
            if (const Wert* liste = w.finde(kTasten))
                for (const Taste& taste : eintraegeAus(*liste, tastenFelder())) tasten.push_back({taste.note, taste.naturton});
            return tasten;
        };
        // 34m-10d-1 (SA1 a): Zufall, sobald eine Streuung oder das Strahlrauschen ueber 0 liegt (ohne `spielAus`: das
        // bereitet die Bohrung vor)
        t.zufallJeVorkommenAus = [](const Werte& w) {
            return std::any_of(std::begin(kZufallAn), std::end(kZufallAn), [&](std::string_view name) {
                const Wert* x = w.finde(name);
                const auto* d = x != nullptr ? std::get_if<double>(x) : nullptr;
                return d != nullptr && *d > 0.0;
            });
        };
        // 34m-10f-1, 34m-10f-3 (FS1 a, FS1-1 a): das Flussgesetz — der Pegel des Tons (Stufe und Faktor der Spuren ueber die
        // gestimmten Kurven) durch den Massstab des Musters gegen die gespielte Dynamik der Taste; ohne Tafel die Staerke des
        // Kerns (Stufe × Faktor, AT3-2 a). Ohne `bereite`
        t.flussAus = [](const Werte& w) -> Flussgesetz {
            auto s = std::make_shared<const BlechSpiel>(spielUnvorbereitet(w));
            if (!mitFluss(*s)) return {};
            return [s](int note, double stufeDb, double faktor, double massstab) {
                if (!spielbar(*s, note)) return 0.0;
                const double f = std::clamp(faktor, 0.0, kAtemMax);  // SB1-1 a: ueber 1 ein Schub auf der Stufe
                if (s->dynamikTafel.empty())
                    return flussLs(*s, note, f > 1.0 ? stufeMitFaktor(*s, note, stufeDb, f).staerke : stufeBei(*s, note, stufeDb).staerke * f);
                const double pegel = pegelDbBei(*s, note, stufeDb, f) / (massstab > 0.0 ? massstab : 1.0);
                return flussLs(*s, note, flussStaerkeBeiPegel(*s, note, pegel));
            };
        };
        // 34m-10f-5 (ST1 a, ST1-1 a): die Streuung der Intonation nach dem Teilton der Taste; ohne Tafel keine. Ohne `bereite`
        t.streuungAus = [](const Werte& w) -> Streuungsgesetz {
            auto s = std::make_shared<const BlechSpiel>(spielUnvorbereitet(w));
            if (s->streuung.empty()) return {};
            return [s](int note) { return streuungAufLippe(*s, note); };  // ST1-2 a: die SD auf der Linie lip
        };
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
            for (const GestimmtFeld& g : gestimmtFelder()) w.felder.emplace_back(g.name, g.zu(const_cast<BlechSpiel&>(spiel)));  // nur lesend
    }
    w.felder.emplace_back(std::string(kBezug), spiel.ausgangBezug);
    return w;
}

BlechSpiel spielAus(const Werte& werte)
{
    BlechSpiel s = spielUnvorbereitet(werte);
    bereite(s);
    return s;
}

namespace
{

BlechSpiel spielUnvorbereitet(const Werte& werte)
{
    BlechSpiel s;
    s.bohrung.rest.ende = Abschluss::Unbeflanscht;  // LR20 a
    for (const Feld<BlechSpiel>& f : felder())
        if (const Wert* w = werte.finde(f.angabe.name)) f.setze(s, *w);
    if (const Wert* w = werte.finde(kTasten)) s.tasten = eintraegeAus(*w, tastenFelder());
    if (const Wert* w = werte.finde(kVentile))
    {
        s.ventilM.clear();
        for (const Ventil& v : eintraegeAus(*w, ventilFelder())) s.ventilM.push_back(v.laengeM);
    }
    if (const Wert* w = werte.finde(kMundstueck)) s.bohrung.eingang.abschnitte = eintraegeAus(*w, abschnittFelder());
    if (const Wert* w = werte.finde(kAbschnitte)) s.bohrung.rest.abschnitte = eintraegeAus(*w, abschnittFelder());
    if (const Wert* w = werte.finde(kDaempfer)) s.daempfer = eintraegeAus(*w, daempferFelder());
    if (const Wert* w = werte.finde(kFluss)) s.fluss = eintraegeAus(*w, flussFelder());
    if (const Wert* w = werte.finde(kDynamikTafel)) s.dynamikTafel = eintraegeAus(*w, dynamikFelder());
    if (const Wert* w = werte.finde(kStreuung)) s.streuung = eintraegeAus(*w, streuFelder());
    for (const GestimmtFeld& g : gestimmtFelder())
        if (const Wert* w = werte.finde(g.name))
            if (const Kurve* k = std::get_if<Kurve>(w)) g.zu(s) = *k;
    if (const Wert* w = werte.finde(kBezug))
        if (const auto* d = std::get_if<double>(w)) s.ausgangBezug = *d;
    return s;
}

}  // namespace

BlechAnschlag anschlagAus(const Tonauftrag& auftrag, const BlechSpiel& spiel)
{
    BlechAnschlag a;
    a.rate = static_cast<int>(auftrag.rate);
    a.saat = auftrag.saat;  // 34m-10d-1 (SA1 a): je Vorkommen von der App
    a.expression = 1.0;  // SK4 a: ohne Spur „wie die Note gespielt ist“
    if (auftrag.noten.empty()) return a;
    const KettenNote& erste = auftrag.noten.front();
    a.kette.clear();
    for (const KettenNote& n : auftrag.noten)
        a.kette.push_back(Glied{static_cast<double>(n.beginn - erste.beginn) / auftrag.rate, n.note, zieltonHz(spiel, n.note), n.growl, n.bindung});
    a.haltenS = static_cast<double>(auftrag.noten.back().ende - erste.beginn) / auftrag.rate;
    // BW1 a: Fall und Doit an der Note, die die Kette beendet
    switch (auftrag.noten.back().endgeste)
    {
    case Endgeste::Fall: a.ende = Endart::Fall; break;
    case Endgeste::Doit: a.ende = Endart::Doit; break;
    case Endgeste::Keine: break;
    }
    // der Wert am Beginn der Kette; laeuft die Spur (mehr als ein Punkt), liest der Kern sie ueber die Zeit (34m-8 wie ZV3 a),
    // in Frames ab dem Beginn der ersten Note
    const auto lauf = [](const Spur* s) { return s != nullptr && s->punkte.size() > 1; };
    const auto abBeginn = [&](const Spur& s, double von, double bis) {
        Spur v = s;
        for (SpurPunkt& p : v.punkte)
        {
            p.frame -= erste.beginn;
            p.wert = std::clamp(p.wert, von, bis);
        }
        return v;
    };
    constexpr double kOhneGrenze = 1e300;
    // BD1 a, BD3 a (S272): die Stufe setzt die Staerke an der Kurve der Taste, mal der Expression (SK4 a); unter der
    // Dynamik der Taste Expression 0 und der Rest als Pegel; bei Stufe 0 genau 1
    // 34m-10h-1: je Glied der Kette mit seiner Taste und Stufe; die Verlaeufe eines Glieds nur im Fenster [von, bis], in dem es
    // klingt oder in das Nachbarglied uebergeht
    const Spur* e = findeSpur(auftrag, spur::kExpression);
    const Spur* atemSpur = findeSpur(auftrag, kSpurAtem);
    const auto staerkeVon = [&](const KettenNote& note, Frames von, Frames bis) {
        Gliedstaerke g;
        const int stufeDb = note.stufe.value_or(auftrag.stufe);
        const auto imFenster = [&](Spur v) {
            if (v.punkte.empty() || (v.punkte.front().frame >= von && v.punkte.back().frame <= bis)) return v;
            Spur t{v.name, {}};
            if (v.punkte.front().frame < von) t.punkte.push_back({von, spurWert(v, von, 1.0)});
            for (const SpurPunkt& p : v.punkte)
                if (p.frame >= von && p.frame <= bis) t.punkte.push_back(p);
            if (v.punkte.back().frame > bis) t.punkte.push_back({bis, spurWert(v, bis, 1.0)});
            return t;
        };
        const dynamik::AnStufe stufe = stufeBei(spiel, note.note, stufeDb);
        g.expression = stufe.staerke;
        g.pegel = stufe.pegel;
        if (e != nullptr)
        {
            g.expression = stufe.staerke * std::clamp(spurWert(*e, erste.beginn, 1.0), 0.0, 1.0);
            if (lauf(e))
            {
                g.expressionVerlauf = imFenster(abBeginn(*e, 0.0, 1.0));
                for (SpurPunkt& p : g.expressionVerlauf.punkte) p.wert *= stufe.staerke;
            }
        }
        // 34m-10e (AT3-2 a): die Linie *Atem* — die Staerke ist Stufe × Expression × Atem; ohne Punkte gilt nichts davon (Bit fuer
        // Bit wie vorher). Laeuft eine der beiden, nimmt der Verlauf ihr Produkt, je Millisekunde abgetastet wie Muster × Clip in
        // der App (`Instrument.cpp`)
        // SB1 a, SB1-1 a (S284): ueber 1 ein Schub auf der Stufe — erreicht Expression × Atem irgendwo mehr als 1, rechnet der
        // Anschlag Staerke und Rest ueber `stufeMitFaktor`, laufend je Millisekunde mit dem Rest als Verlauf; sonst Bit fuer Bit
        // wie 34m-10e
        const bool mitSchub = atemSpur != nullptr && std::any_of(atemSpur->punkte.begin(), atemSpur->punkte.end(),
                                                                 [](const SpurPunkt& p) { return p.wert > 1.0; });
        if (mitSchub)
        {
            const Spur ea = e != nullptr ? imFenster(abBeginn(*e, 0.0, 1.0)) : Spur{};
            const Spur aa = imFenster(abBeginn(*atemSpur, 0.0, kAtemMax));
            const auto anBei = [&](Frames f) {
                return stufeMitFaktor(spiel, note.note, stufeDb, spurWert(ea, f, 1.0) * spurWert(aa, f, 1.0));
            };
            const dynamik::AnStufe anfang = anBei(0);
            g.expression = anfang.staerke;
            g.pegel = anfang.pegel;
            g.expressionVerlauf = Spur{};
            if (lauf(e) || lauf(atemSpur))
            {
                std::vector<Frames> stellen;
                for (const SpurPunkt& p : ea.punkte) stellen.push_back(p.frame);
                for (const SpurPunkt& p : aa.punkte) stellen.push_back(p.frame);
                std::sort(stellen.begin(), stellen.end());
                stellen.erase(std::unique(stellen.begin(), stellen.end()), stellen.end());
                const Frames ms = std::max<Frames>(1, static_cast<Frames>(auftrag.rate / 1000.0));
                Spur staerke{std::string(spur::kExpression), {}}, rest{"level", {}};  // der Rest: nur im Kern, ohne Spur der App
                const auto dazu = [&](Frames f) {
                    const dynamik::AnStufe an = anBei(f);
                    staerke.punkte.push_back({f, an.staerke});
                    rest.punkte.push_back({f, an.pegel});
                };
                for (std::size_t i = 0; i < stellen.size(); ++i)
                {
                    const Frames f = stellen[i];
                    if (i > 0 && f > 0)
                        for (Frames m = std::max<Frames>(stellen[i - 1], 0) + ms; m < f; m += ms) dazu(m);
                    if (i > 0 && (anBei(f - 1).staerke != anBei(f).staerke || anBei(f - 1).pegel != anBei(f).pegel) &&
                        (staerke.punkte.empty() || f - 1 > staerke.punkte.back().frame))
                        dazu(f - 1);
                    dazu(f);
                }
                g.expressionVerlauf = std::move(staerke);
                if (std::any_of(rest.punkte.begin(), rest.punkte.end(), [&](const SpurPunkt& p) { return p.wert != g.pegel; }))
                    g.pegelVerlauf = std::move(rest);
            }
        }
        else if (const Spur* atem = atemSpur; atem != nullptr && !atem->punkte.empty())
        {
            const double atemAnfang = std::clamp(spurWert(*atem, erste.beginn, 1.0), 0.0, 1.0);
            g.expression *= atemAnfang;
            // ein fester Atem nimmt die laufende Expression mal (ein Atem von 1 aendert kein Bit)
            if (!lauf(atem))
                for (SpurPunkt& p : g.expressionVerlauf.punkte) p.wert *= atemAnfang;
            else
            {
                const Spur ea = e != nullptr ? imFenster(abBeginn(*e, 0.0, 1.0)) : Spur{};
                const Spur aa = imFenster(abBeginn(*atem, 0.0, 1.0));
                std::vector<Frames> stellen;
                for (const SpurPunkt& p : ea.punkte) stellen.push_back(p.frame);
                for (const SpurPunkt& p : aa.punkte) stellen.push_back(p.frame);
                std::sort(stellen.begin(), stellen.end());
                stellen.erase(std::unique(stellen.begin(), stellen.end()), stellen.end());
                const auto bei = [&](Frames f) { return stufe.staerke * spurWert(ea, f, 1.0) * spurWert(aa, f, 1.0); };
                const Frames ms = std::max<Frames>(1, static_cast<Frames>(auftrag.rate / 1000.0));
                Spur produkt{std::string(spur::kExpression), {}};
                for (std::size_t i = 0; i < stellen.size(); ++i)
                {
                    const Frames f = stellen[i];
                    // dazwischen je Millisekunde — vor dem Beginn der Kette genuegt der Wert an den Punkten
                    if (i > 0 && f > 0)
                        for (Frames m = std::max<Frames>(stellen[i - 1], 0) + ms; m < f; m += ms) produkt.punkte.push_back({m, bei(m)});
                    // an einem Sprung (zwei Punkte an derselben Stelle) der Wert davor und danach
                    if (i > 0 && bei(f - 1) != bei(f) && (produkt.punkte.empty() || f - 1 > produkt.punkte.back().frame))
                        produkt.punkte.push_back({f - 1, bei(f - 1)});
                    produkt.punkte.push_back({f, bei(f)});
                }
                g.expressionVerlauf = std::move(produkt);
            }
        }
        return g;
    };
    constexpr Frames kVonAnfang = std::numeric_limits<Frames>::min(), kBisEnde = std::numeric_limits<Frames>::max();
    if (auftrag.noten.size() == 1)
    {
        Gliedstaerke g = staerkeVon(erste, kVonAnfang, kBisEnde);
        a.expression = g.expression;
        a.pegel = g.pegel;
        a.expressionVerlauf = std::move(g.expressionVerlauf);
        a.pegelVerlauf = std::move(g.pegelVerlauf);
    }
    else
    {
        const auto rand = static_cast<Frames>(std::ceil(0.5 * kDruckUebergangS * auftrag.rate));
        for (std::size_t i = 0; i < auftrag.noten.size(); ++i)
        {
            const Frames ab = auftrag.noten[i].beginn - erste.beginn;
            const Frames von = i == 0 ? kVonAnfang : std::min(auftrag.noten[i - 1].beginn - erste.beginn, ab - rand);
            const Frames bis = i + 1 == auftrag.noten.size() ? kBisEnde : auftrag.noten[i + 1].beginn - erste.beginn + rand;
            a.jeGlied.push_back(staerkeVon(auftrag.noten[i], von, bis));
        }
        a.expression = a.jeGlied.front().expression;
        a.pegel = a.jeGlied.front().pegel;
    }
    // 34m-10e (AT3 a): die Linie *Lippe* in Cent
    if (const Spur* l = findeSpur(auftrag, kSpurLippe); l != nullptr && !l->punkte.empty())
    {
        a.lippeCent = std::clamp(spurWert(*l, erste.beginn, 0.0), -kLippeCentMax, kLippeCentMax);
        if (lauf(l)) a.lippeVerlauf = abBeginn(*l, -kLippeCentMax, kLippeCentMax);
    }
    if (const Spur* p = findeSpur(auftrag, spur::kPitch))
    {
        a.pitchCent = spurWert(*p, erste.beginn, 0.0);
        if (lauf(p)) a.pitchVerlauf = abBeginn(*p, -kOhneGrenze, kOhneGrenze);
    }
    if (const Spur* v = findeSpur(auftrag, spur::kVibrato))
    {
        a.vibratoCent = spurWert(*v, erste.beginn, 0.0);
        if (lauf(v)) a.vibratoVerlauf = abBeginn(*v, -kOhneGrenze, kOhneGrenze);
    }
    // BW3 a: der Daempfer am Beginn der Kette (0 = offen, k = der k-te der Liste), die Hand am Daempfer ueber die Zeit
    // BW5 a: eine Schalter-Spur gilt ab ihrem ersten Punkt; davor die Vorgabe des Instruments (wie `schalterAmAnschlag`)
    double daempfer = spiel.daempferVorgabe;
    if (const Spur* d = findeSpur(auftrag, kSpurDaempfer); d != nullptr && !d->punkte.empty() && d->punkte.front().frame <= erste.beginn)
        daempfer = spurWert(*d, erste.beginn, daempfer);
    const auto k = static_cast<int>(std::lround(std::clamp(daempfer, 0.0, 8.0)));
    a.daempfer = k >= 1 && k <= static_cast<int>(spiel.daempfer.size()) ? k - 1 : -1;
    if (const Spur* w = findeSpur(auftrag, kSpurWah); w != nullptr && !w->punkte.empty())
    {
        const Spur ab = abBeginn(*w, 0.0, 1.0);
        if (ab.punkte.front().frame > 0)
        {
            const double vorgabe = std::clamp(spiel.wahVorgabe, 0.0, 1.0);
            a.wah = {{0.0, vorgabe}, {static_cast<double>(ab.punkte.front().frame) / auftrag.rate, vorgabe}};
        }
        for (const SpurPunkt& p : ab.punkte)
            a.wah.emplace_back(std::max(0.0, static_cast<double>(p.frame) / auftrag.rate), p.wert);
    }
    else if (spiel.wahVorgabe < 1.0)
        a.wah = {{0.0, std::clamp(spiel.wahVorgabe, 0.0, 1.0)}};
    return a;
}

BlechKern::BlechKern(BlechSpiel spiel) : m_spiel(std::move(spiel)) {}

Frames BlechKern::nachklang(const Tonauftrag& auftrag, Frames hoechstens) const
{
    if (auftrag.noten.empty()) return std::min<Frames>(hoechstens, 1);
    // BW4 a: der gestimmte Ausklang an der Taste der letzten Note (im pp gemessen, dort klingt sie am laengsten)
    const int note = std::clamp(auftrag.noten.back().note, m_spiel.noteMin, m_spiel.noteMax);
    const double s = m_spiel.nachklangJeNote.punkte.empty() ? 1.0 : std::max(0.0, wertAn(m_spiel.nachklangJeNote, note, Skala::Logarithmisch));
    const auto f = static_cast<Frames>(std::ceil(s * auftrag.rate));
    return std::clamp<Frames>(f, 1, std::max<Frames>(1, hoechstens));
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
    rechneBlechTon(m_spiel, anschlagAus(auftrag, m_spiel), ton, auftrag.frames, kessel ? &i : nullptr);
    if (kessel) innere->ergebnis.push_back(InnereGroesse{std::string(kInnererKessel), "Pa", std::move(i.kessel)});
}

}  // namespace lumi::kern::blech
