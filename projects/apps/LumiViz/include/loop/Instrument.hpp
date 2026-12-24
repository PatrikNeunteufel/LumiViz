/**
 * @file Instrument.hpp
 * @brief Loop: gerechnete Instrumente — aus einem Satz Einstellungen und einer
 *        Tonhoehe wird ein Ton (docs/audio/Loop_Konzept.md §4f, Stufe 9,
 *        Entscheid I1 c)
 *
 * Ein Instrument besteht aus einer bis vier Schichten (Stufe 10c); jede ist
 * ein Satz Einstellungen fuer einen Klangerzeuger:
 * Schwingung (der Funktionsgenerator), Huellkurve, Filter, Vibrato,
 * Verstimmung — dazu die gezupfte Saite als eigene Art. `rendereTon` rechnet
 * daraus einen Ton von gegebener Dauer **vorab** in einen `Klang`; der
 * Rechenkern spielt ihn wie den Schlag eines Drumkits. So bleibt der Kern
 * ohne Gedaechtnis, obwohl Filter und Saite eines haben.
 *
 * Derselbe Aufruf ergibt dieselben Werte: kein Zufall von aussen (das
 * Rauschen der Saite kommt aus einer festen Folge je Tonhoehe).
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include "loop/Bausteine.hpp"
#include "loop/Rechenkern.hpp"
#include "loop/Tastatur.hpp"

#include "InstrumentCore/HandPath.hpp"  // die Grenzen der Slide time (ZG3 b: der Weg der Hand liegt im Core)
#include "InstrumentCore/ToneCore.hpp"  // Kern-Schicht (34d): Werte, Tonkern
#include "loop/Auskunft.hpp"  // InstrumentVon (HT5 a); bringt Saiten.hpp mit

#include <QColor>
#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace lumi::loop
{

/// Die Schwingung eines Instruments. Die vier ersten sind ein Wellenzug ohne
/// Teiltoene ueber der halben Abtastrate; die Saite ist eine gezupfte Saite
/// (Karplus-Strong), die von selbst ausklingt. Das Sample ist eine Aufnahme,
/// je Note schneller oder langsamer abgespielt (Stufe 11a). Das Rauschen hat
/// keine Tonhoehe: eine feste Folge, bei jeder Note dieselbe (Stufe 11d).
/// Die Form ist die Bewegung eines Stifts um eine gezeichnete Kontur
/// (`shape/Tonform.hpp`; Stufe 19c, docs/audio/Shape_Konzept.md §5).
enum class Schwingung : int
{
    Sinus = 0,
    Dreieck,
    Saege,
    Rechteck,
    Saite,
    Sample,
    Rauschen,
    Form,
};

/// Das Verfahren einer Saite (Stufe 23c; Entscheide Patrik S132: S-K1 a + b,
/// S-K2 b). *Classic* ist die Saite bis Stufe 22, unberuehrt (Damping);
/// *Extended KS* das erweiterte Karplus-Strong nach Jaffe und Smith mit den
/// Reglern nach der Physik (S-K3 a). Der Waveguide kommt mit Stufe 23d.
enum class SaitenModell : int
{
    Klassisch = 0,
    ErweiterterKs = 1,
    /// Waveguide (Stufe 23d, S-K1 a): die Saite als zwei gegenlaeufige Wellen
    /// zwischen Sattel und Steg — man kann sie an jeder Stelle abnehmen.
    Wellenleiter = 2,
    // Modal (Hammer + Modal, Stufe 31a bis S174) ist seit Stufe 34d der Kern `hammerString` einer Kern-Schicht
    // (`Schicht::kernName`, InstrumentModels/hammer/HammerKern.hpp).
};

/// Die Bauart eines Tonabnehmers (Stufe 23d, S-K5 a).
enum class AbnehmerArt : int
{
    Keiner = 0,     ///< None (acoustic): kein Tonabnehmer an diesem Platz
    SingleCoil = 1, ///< eine Spule: tastet an einer Stelle ab
    Humbucker = 2,  ///< zwei Spulen, `kHumbuckerAbstandMm` auseinander
    Piezo = 3,      ///< unter dem Steg: nimmt die Kraft am Steg ab
};

/// Pickup select: welcher Tonabnehmer klingt.
enum class AbnehmerWahl : int
{
    Hals = 0,   ///< Neck
    Beide = 1,  ///< Both
    Steg = 2,   ///< Bridge
};

/// Der Abstand der beiden Spulen eines Humbuckers (S-U3 a; Zollner, *Physics
/// of the Electric Guitar* 5.4.4: Gibson-Humbucker 18 bis 19 mm).
inline constexpr double kHumbuckerAbstandMm = 18.0;

/// Wie die Bauart in einer Datei steht: `none`, `singleCoil`, `humbucker`, `piezo`.
[[nodiscard]] inline QLatin1String abnehmerArtName(AbnehmerArt art)
{
    switch (art)
    {
    case AbnehmerArt::SingleCoil: return QLatin1String("singleCoil");
    case AbnehmerArt::Humbucker: return QLatin1String("humbucker");
    case AbnehmerArt::Piezo: return QLatin1String("piezo");
    case AbnehmerArt::Keiner: break;
    }
    return QLatin1String("none");
}
/// Fehlt die Bauart oder ist sie unbekannt: keiner.
[[nodiscard]] inline AbnehmerArt abnehmerArtAusName(const QString& name)
{
    if (name == QLatin1String("singleCoil")) return AbnehmerArt::SingleCoil;
    if (name == QLatin1String("humbucker")) return AbnehmerArt::Humbucker;
    if (name == QLatin1String("piezo")) return AbnehmerArt::Piezo;
    return AbnehmerArt::Keiner;
}

/// Body: der Korpus hinter dem Steg (Stufe 23c/23d; Entscheide S-K4 a,
/// S-K7 a, S-K8 a). Nur Korpusse, deren Werte belegt sind
/// (docs/audio/Saiten_Konzept.md §6, §6b).
enum class KorpusArt : int
{
    Keiner = 0,  ///< None: die Saite allein
    /// Acoustic guitar (Parlor): das gekoppelte Modell aus Decke und Luft nach
    /// Christensen und Vistisen mit den Werten aus D. P. Hess, „Frequency
    /// Response Evaluation of Acoustic Guitar Modifications“, *Savart
    /// Journal* 1(3), 2013, Tab. 1 (eine Loar LH-200).
    Parlor = 1,
    /// Classical guitar: dasselbe Modell mit elf Moden aus Decke und Boden nach
    /// H. Wright, *The Acoustics and Psychoacoustics of the Guitar*, Diss.
    /// Cardiff 1996, Satz TOP26 (S. 138–140, Tab. 7.1; Entscheid S-K10 a).
    Klassik = 2,
};

/// Die Impulsantwort eines Korpus (fuer Tests und Bilder): was er abstrahlt,
/// wenn am Steg ein einzelner Kraftstoss angreift — `frames` Abtastwerte,
/// auf den groessten Betrag 1 bemessen. Leer = kein Korpus.
[[nodiscard]] std::vector<double> korpusImpulsantwort(KorpusArt art, int rate, int frames);

/// Cable: die Kapazitaet von Kabel und Last, in pF (Stufe 23d; Zollner,
/// *Physics of the Electric Guitar* 9.4: ueblich 300 bis 600 pF).
inline constexpr double kKabelMinPf = 100.0;
inline constexpr double kKabelMaxPf = 2000.0;
inline constexpr double kKabelVorgabePf = 500.0;

/// Die Resonanz eines magnetischen Tonabnehmers mit Kabel und Last
/// (S-K5 a, S-K7 a): gemessen je Bauart bei einer Bezugskapazitaet und mit
/// der Kapazitaet umgerechnet, f ∝ 1/√C (ein Schwingkreis aus Spule und
/// Kapazitaet); die Guete bleibt. Belege in docs/audio/Saiten_Konzept.md §6b:
/// - Single coil: 3,5 kHz bei 600 pF und 111 kOhm, Ueberhoehung +4 dB, also
///   Q ≈ 1,58 nach 20·lg Q (Zollner 5.5.4, Abb. 5.5.9 — abgelesen);
/// - Humbucker: ≈ 3 kHz bei 450 pF und 333 kOhm (Abb. abgelesen), Q = 1,83
///   (Zollner/Zwicker, „Factoring in the Q“, GITEC 2019, S. 6 — wörtlich).
struct Resonanz
{
    double hz = 0.0;     ///< 0 = keine (kein magnetischer Tonabnehmer)
    double guete = 0.0;
};
[[nodiscard]] Resonanz abnehmerResonanz(AbnehmerArt art, double kabelPf);

/// Ein Tonabnehmer an seinem Platz (Neck oder Bridge).
struct Abnehmer
{
    AbnehmerArt art = AbnehmerArt::Keiner;
    /// Position: so weit vom Steg, in mm (bei Piezo zaehlt sie nicht).
    double mmVomSteg = 0.0;

    [[nodiscard]] bool operator==(const Abnehmer&) const = default;
};

/// Die Grenzen der Regler der neuen Saite (Stufe 23c).
inline constexpr double kAnschlagOrtMin = 0.02;  ///< Pluck position: nah am Steg
inline constexpr double kAnschlagOrtMax = 0.5;   ///< die Mitte der Saite
inline constexpr double kKlingSekundenMin = 0.1;
inline constexpr double kKlingSekundenMax = 30.0;

/// Die Grenzen der Shape-Schicht (Stufe 19c): Harmonics und der Betrag, um den
/// die Huellkurve sie hebt oder senkt.
inline constexpr double kFormHarmonischeMax = 512.0;
inline constexpr double kFormHuelleMax = 128.0;

/// Pitch sweep (Stufe 11d, Entscheid N1): so weit neben ihrer Tonhoehe darf
/// eine Note beginnen, in Halbtoenen — darueber (sie faellt) oder darunter
/// (sie steigt) — und so lang darf der Weg dauern.
inline constexpr double kTonhoeheStartMin = -24.0;
inline constexpr double kTonhoeheStartMax = 48.0;
inline constexpr double kTonhoeheZeitMaxMs = 2000.0;

// --- der Weg des Tons einer Schicht (Stufe 16a; Entscheide Patrik S117:
// K1 a eine Reihe, K2 a die Bausteine, K4 a hoechstens acht) ---------------
// Zwischen dem, was den Ton erzeugt (Source: Schwingung, Stimmen, Sample,
// Pitch sweep, Vibrato), und der Lautstaerke der Schicht (Level) steht eine
// Reihe von Bausteinen: Filter und Drive beliebig oft, Envelope genau einmal.

/// Filter: folgt der Tonhoehe. Art und Resonanz seit Stufe 11e (Entscheid
/// H1 b, Patrik S116).
struct SchichtFilter
{
    FilterArt art = FilterArt::Tiefpass;
    double teilton = 0.0;  ///< Cutoff: die Grenze als Vielfaches des Grundtons, 0…64; 0 = offen
    double huelle = 0.0;   ///< Filter envelope: so viele Vielfache oeffnet die Huellkurve der Schicht dazu
    /// Resonance, 0…1: die Betonung an der Grenze; beim Bandpass die Breite
    /// (mehr = schmaler). Ein Tiefpass mit 0 ist der Filter bis Stufe 11d,
    /// unveraendert — darueber rechnet er wie Hochpass und Bandpass.
    double resonanz = 0.0;

    [[nodiscard]] bool operator==(const SchichtFilter&) const = default;
};

/// Drive: der Verzerrer je Ton (Entscheid E1 a).
struct SchichtDrive
{
    double wert = 0.0;  ///< 0…1, 0 = aus

    [[nodiscard]] bool operator==(const SchichtDrive&) const = default;
};

/// Envelope: die Stelle, an der die Huellkurve den Ton formt. Ihre Werte
/// (Attack, Decay, Sustain, Release) stehen an der Schicht — es gibt sie genau
/// einmal, und die Filter envelope jedes Filters folgt ihr.
struct SchichtHuelle
{
    [[nodiscard]] bool operator==(const SchichtHuelle&) const = default;
};

using SchichtBaustein = std::variant<SchichtFilter, SchichtDrive, SchichtHuelle>;

/// Eine Reihe richten: genau eine Envelope (fehlt sie, kommt sie ans Ende;
/// von mehreren bleibt die erste), hoechstens `kBausteineMax` — was dahinter
/// steht, faellt weg, die Envelope nie —, jeder Wert in seinen Grenzen.
void richteReihe(std::vector<SchichtBaustein>& reihe);

/// Slide time (Stufe 25c, S-L10 a): Vorgabe und Grenzen, ms je Halbton.
/// *Pitch range* einer Schicht (Stufe 28c-1b, SK3 a): die Vorgabe wie das Pitch-Rad
/// eines Keyboards, die Grenze die groesste Spanne der Spur Pitch.
inline constexpr double kPitchRangeVorgabe = 2.0;
inline constexpr double kPitchRangeMax = 24.0;
/// Die Rate der Spur Vibrato an einer Schicht ohne eigene Rate (SK10 a: der haeufigste
/// Wert der mitgelieferten Instrumente, gezaehlt S140).
inline constexpr double kVibratoHzVorgabe = 5.5;
inline constexpr double kGleitMsVorgabe = 20.0;
inline constexpr double kGleitMsMin = core_models::kGlideMsMin;  // ZG3 b: aus dem Core
inline constexpr double kGleitMsMax = core_models::kGlideMsMax;
/// Legato level (Stufe 25c, S-L11 a): bemessen am Messfall (Achtel bei 100 BPM,
/// Hammer-on und Pull-off ueber 1 bis 3 Halbtoene auf A3): Sprung im Median +3 dB —
/// 0,375 bei Extended KS, 0,374 bei Waveguide (test_LoopSpielweiseKlang „25c Legato“).
inline constexpr double kLegatoLautVorgabe = 0.38;

/// Eine Schicht eines Instruments: ein voller Satz Einstellungen fuer den
/// Klangerzeuger, dazu was nur die Schicht betrifft (Stufe 10c; Skizze
/// gebilligt, Patrik S111). Die Schichten eines Instruments werden beim
/// Rechnen eines Tons addiert.
struct Schicht
{
    QString name;                ///< wie sie in der Liste steht; leer = „Layer n"
    bool an = true;              ///< aus = stumm, bleibt aber im Instrument
    int versatzHalbtoene = 0;    ///< -24…24: so weit liegt die Schicht neben der Note
    double einsatzMs = 0.0;      ///< 0…1000: so lange nach dem Anschlag setzt sie ein (kein Echo)
    /// In a legato (Stufe 25c-4, S-L12 a, S-L13 a): false = *Own note* — jede Note einer
    /// Kette (Hammer-on, Pull-off, Slide) spielt die Schicht als eigenen Ton, ein Bend biegt
    /// sie nicht; true = *Follow string* — sie folgt dem Verlauf der Saite als ein Ton, mit
    /// Spruengen, Gleiten und Biegung. Eine Saite *Extended KS* oder *Waveguide* folgt
    /// immer (`folgtDerSaite`).
    bool folgtSaite = false;

    /// Der Weg des Tons zwischen Source und Level, von vorn nach hinten. Eine
    /// neue Schicht hat nur die Envelope; eine Datei bis Fassung 6 liest sich
    /// als Filter, Drive, Envelope — so wurde bis dahin fest gerechnet.
    std::vector<SchichtBaustein> reihe = {SchichtHuelle{}};

    Schwingung schwingung = Schwingung::Sinus;
    /// Nur Sinus: die Anteile des 2., 3., … Teiltons (der Grundton zaehlt 1).
    std::vector<double> obertoene;
    int stimmen = 1;               ///< 1…3 gleiche Schwingungen uebereinander
    double verstimmungCent = 0.0;  ///< so weit liegen die aeusseren Stimmen neben dem Ton

    // --- Huellkurve ---
    double anstiegMs = 5.0;    ///< bis zur vollen Lautstaerke
    double abfallMs = 200.0;   ///< danach bis auf `halten`
    double halten = 0.7;       ///< 0…1, solange die Note dauert
    double ausklangMs = 150.0; ///< nach dem Ende der Note

    // --- Vibrato ---
    double vibratoHz = 0.0;
    double vibratoCent = 0.0;
    double vibratoEinsatzMs = 0.0;  ///< so lange waechst es an
    /// *Pitch range* (Stufe 28c-1b, SK3 a): so weit folgt die Schicht der Spur Pitch, in
    /// Halbtoenen nach oben und unten (0 … `kPitchRangeMax`); was darueber hinaus geht,
    /// wird beim Rechnen gekappt. In der Datei `pitchRange` (seit Fassung 14, immer).
    double pitchRangeHt = kPitchRangeVorgabe;

    double saiteDaempfung = 0.996;  ///< nur Saite *Classic*: 0.9…0.9999, groesser klingt laenger

    // --- nur Saite, Verfahren und Regler nach der Physik (Stufe 23c, S-K3 a) ---
    /// Model: eine Datei bis Fassung 9 (und ohne das Feld) ist *Classic*.
    SaitenModell saitenModell = SaitenModell::Klassisch;
    /// Pluck position: wo angeschlagen wird, als Anteil der Saite vom Steg aus
    /// (`kAnschlagOrtMin` … `kAnschlagOrtMax`). Bei 1/n fehlt der n-te Teilton.
    double anschlagOrt = 0.13;
    /// Pluck: die Form des Anschlags, 0 (weich, Finger) … 1 (hart, Plektrum).
    double anschlagHaerte = 0.65;
    /// Ring time: so lange, bis der Grundton um 60 dB gefallen ist, in Sekunden
    /// — fuer jede Tonhoehe gleich (`kKlingSekundenMin` … `kKlingSekundenMax`).
    double klingSekunden = 3.2;
    /// High damping, 0 … 1: um wie viel schneller die Hoehen vergehen.
    double hoehenDaempfung = 0.3;
    /// Stiffness, 0 … 1: wie steif die Saite ist — die Obertoene liegen hoeher
    /// als ein Vielfaches des Grundtons.
    double steifheit = 0.1;
    /// String variation, 0 … 1: wie stark sich die Saiten des Instruments
    /// unterscheiden — eine tiefere Saite ist dicker: dunkler und steifer.
    /// 0 = alle gleich; ohne Saiten am Instrument wirkt es nicht.
    double saitenUnterschied = 0.5;
    // --- nur Waveguide: die Tonabnehmer (Stufe 23d, S-K5 a, S-U3 a) ---
    /// Neck und Bridge; beide *None* = der Ton wird am Steg abgenommen, wie
    /// eine akustische Saite. Vorgaben: die Lagen aus Zollner 2.8.2 (16 cm und
    /// 4 cm vom Steg).
    Abnehmer abnehmerHals{AbnehmerArt::Keiner, 160.0};
    Abnehmer abnehmerSteg{AbnehmerArt::Keiner, 40.0};
    AbnehmerWahl abnehmerWahl = AbnehmerWahl::Beide;
    /// Cable, in pF (`kKabelMinPf` … `kKabelMaxPf`): fuer beide Tonabnehmer;
    /// er legt die Resonanz der magnetischen fest (`abnehmerResonanz`).
    double kabelPf = kKabelVorgabePf;
    // --- Extended KS und Waveguide: der Korpus (S-K3 a, S-K8 a) ---
    /// Body: wirkt auf den Ton, der am Steg abgenommen wird — ohne
    /// Tonabnehmer, und bei Extended KS immer; ein Tonabnehmer nimmt die Saite
    /// selbst ab, vor dem Korpus.
    KorpusArt korpus = KorpusArt::Keiner;
    /// Body amount, 0 … 1: so viel des Tons kommt durch den Korpus, der Rest
    /// ist die Saite allein.
    double korpusAnteil = 0.6;
    double laut = 1.0;              ///< die Lautstaerke der Schicht
    /// Pan, -1 (links) … 1 (rechts); 0 = Mitte (Stufe 18, Entscheid Z3 a).
    /// Dasselbe Gesetz wie an Spur und Muster (Rechenkern): links
    /// `min(1, 1 - pan)`, rechts `min(1, 1 + pan)` — in der Mitte beide
    /// Seiten voll, zur Seite hin wird die andere leiser. Gemischt wird
    /// nichts: jede Seite wird mit ihrem Faktor genommen.
    double pan = 0.0;

    // --- nur Sample (Stufe 11a; Skizze gebilligt, Patrik S115) ---
    /// Die Aufnahme: ein eigenes Sample (`user:<name>`, Sample.hpp) oder der
    /// Pfad einer Tondatei; leer = keine, die Schicht schweigt.
    QString sample;
    int grundton = 60;              ///< Root note: dieser Ton ist die Aufnahme (0…127)
    double feinCent = 0.0;          ///< Fine tune, -100…100: so weit liegt die Aufnahme ueber dem Grundton
    double sampleStartMs = 0.0;     ///< Sample start: ab hier in der Aufnahme
    bool schleife = false;          ///< Sustain loop: ein Stueck wiederholt sich, solange die Note dauert
    double schleifeVonMs = 0.0;     ///< Loop from, in der Aufnahme
    double schleifeBisMs = 0.0;     ///< Loop to; nicht groesser als von = keine Schleife

    // --- Pitch sweep (Stufe 11d; Entscheide N1 und N2, Patrik S116) ---
    // Fuer Sinus, Dreieck, Saege, Rechteck und Sample; Saite und Rauschen kennen ihn nicht.
    /// So viele Halbtoene neben ihrer Tonhoehe beginnt jede Note: groesser als
    /// null darueber (sie faellt auf den Ton), kleiner darunter (sie steigt);
    /// 0 = aus. `kTonhoeheStartMin` … `kTonhoeheStartMax`.
    double tonhoeheStartHt = 0.0;
    /// Nach dieser Zeit ist die Tonhoehe angekommen (bis auf ein Zwanzigstel
    /// des Wegs, wie Decay); 0 = kein Weg, die Note beginnt auf ihrem Ton.
    double tonhoeheZeitMs = 100.0;

    // --- nur Form (Stufe 19c; Entscheide Z2 a, Z4 a, G1 a, T1 a, T2 a) ---
    // Stimmen, Verstimmung, Vibrato und Pitch sweep gelten wie bei Sinus und Saege.
    /// Die Form: eine mitgelieferte beim Namen (`heart`), eine eigene
    /// (`user:<name>`) oder der Pfad einer `.lvcontour`; leer oder nicht zu
    /// finden = die Schicht schweigt.
    QString form;
    /// Contour: die Kennung einer Kontur der Datei — oder 0 = alle mit Haken,
    /// nacheinander in einem Umlauf (All, one path).
    int formKontur = 0;
    /// Harmonics, 1 … `kFormHarmonischeMax`, stufenlos: so viele Teiltoene
    /// zeichnen die Form. Eine hohe Note bekommt von selbst weniger.
    double harmonische = 24.0;
    /// Harmonics envelope, −`kFormHuelleMax` … `kFormHuelleMax`: um so viele
    /// Teiltoene hebt (oder senkt) die Huellkurve der Schicht Harmonics.
    double harmonischeHuelle = 0.0;
    /// Angle, 0 … 360 Grad: dreht die Form, bevor der Ton abgenommen wird
    /// (0 = die x-Bewegung des Stifts, 90 = die y-Bewegung).
    double winkelGrad = 0.0;
    double formStartProzent = 0.0;  ///< Start, 0 … 100: hier im Umlauf beginnt jede Note
    /// Stereo XY: links die x-Bewegung der (gedrehten) Form, rechts ihre
    /// y-Bewegung; sonst auf beiden Seiten die x-Bewegung.
    bool stereoXY = false;
    bool rueckwaerts = false;  ///< Reverse: der Stift laeuft andersherum

    /// Die eigene Farbe der Schicht (`#rrggbb`, F1 a, Stufe 20d); leer = die
    /// abgeleitete (`schichtFarbe`).
    QString farbe;

    // --- nur Saite Extended KS und Waveguide: Playing (Stufe 24a, S-W6 a) ---
    // Je Spielweise eine Abweichung der vorhandenen Groessen, jeder Regler
    // genau eine. Vorgaben seit Stufe 24c hergeleitet (Belege in
    // docs/audio/Saiten_Konzept.md §5o).
    /// Up level, 0 … 1: so laut schlaegt die Hand nach oben an wie nach unten
    /// (das Vorzeichen des Anschlags dreht sich dabei immer um). Vorgabe 1: ein
    /// Pegelunterschied je Saite ist nicht belegt; dass Up weniger Saiten trifft,
    /// macht der Akkord, nicht der Pegel.
    double aufschlagLaut = 1.0;
    /// Mute, 0 … 1: wie stark der Handballen bei *Palm mute* am Steg daempft — ein
    /// Punktdaempfer 40 mm vor dem Steg mit rho = Mute² (Vorgabe 0,6: mit Ring time
    /// 3,2 s klingt A3 rund 0,86 s).
    double handDaempfung = 0.6;
    /// Tap level, 0 … 1: so laut ist ein Ton beim *Tapping* (am Bund angeschlagen,
    /// weich). Vorgabe 0,75: abgeleitet, nicht gemessen.
    double tappingLaut = 0.75;
    /// Touch, 0 … 1: wie fest der Finger beim *Harmonic* auf dem Knoten liegt — der
    /// Widerstand rho = R/Z0 (Pakarinen 2005); 0,3: die Teiltoene ohne Knoten dort
    /// fallen um rund 5 dB je Umlauf.
    double knotenDruck = 0.3;
    /// Slide time, ms je Halbton (Stufe 25c, S-L10 a): so lange gleitet ein *Slide*
    /// je Halbton Weg — 20 ms gemessen im Zusammenhang (IDMT-SMT-Guitar, Licks).
    double gleitMsJeHalbton = kGleitMsVorgabe;
    /// Legato level, 0 … 1 (Stufe 25c, S-L11 a): wie fest der Finger beim Hammer-on
    /// aufschlaegt oder beim Pull-off zupft. Vorgabe: im Messfall (Achtel, 1 bis 3
    /// Halbtoene) ein Sprung von +3 dB ueber den abgeklungenen Pegel — eine
    /// Untergrenze aus einer verdichteten Aufnahme (Saiten_Konzept S-L11 a).
    double legatoLaut = kLegatoLautVorgabe;

    // --- nur eine Kern-Schicht (Stufe 34d, IK2-3 a, IK2-4 a, FU1 a) ---
    /// Der Kern der Bibliothek InstrumentCore (`core`, ein Name aus `kern::kerne()`); leer = keine Kern-Schicht.
    /// Eine Kern-Schicht rechnet ihren Ton ganz im Kern — Schwingung, Envelope und die Saitenfelder gelten fuer sie
    /// nicht.
    QString kernName;
    /// Die Werte des Kerns nach seiner Tafel (`coreParams`), gerichtet (`richteSchicht`).
    core_models::Values kernWerte;
    /// Der Koerper, durch den die App den Ton faltet (FU1 a, `body`): `lib:<name>` =
    /// `asset/loop/instrument_bodies/<name>.lvinstbody`; leer = ohne. Fehlt die Datei, klingt der Ton ohne Koerper
    /// und der Tonauftrag meldet „Body not found“.
    QString koerper;

    [[nodiscard]] bool operator==(const Schicht&) const = default;

    // --- der erste Filter und der erste Drive ---------------------------
    // Kurzwege fuer den, der eine Reihe von Hand baut oder nachsieht (Tests):
    // der erste Filter und der erste Drive, in der alten Folge Filter, Drive,
    // Envelope. Creator und Klangerzeuger arbeiten seit Stufe 16 mit der
    // ganzen Reihe.

    /// Der erste Filter der Reihe — oder die Vorgabe (offen), wenn es keinen gibt.
    [[nodiscard]] SchichtFilter filter() const;
    /// Der erste Drive der Reihe — oder die Vorgabe (aus).
    [[nodiscard]] SchichtDrive drive() const;
    /// Der erste Filter zum Aendern; fehlt er, kommt er vorn dazu.
    SchichtFilter& holeFilter();
    /// Der erste Drive zum Aendern; fehlt er, kommt er vor die Envelope.
    SchichtDrive& holeDrive();
};

/// Ist die Schicht eine Kern-Schicht (Stufe 34d) — rechnet ein Kern der Bibliothek ihren Ton?
[[nodiscard]] inline bool istKernSchicht(const Schicht& schicht)
{
    return !schicht.kernName.isEmpty();
}
/// Ist die Schicht eine Saite, die die Spielweisen kennt (*Extended KS*, *Waveguide*)?
/// Eine Kern-Schicht nicht (der Fluegel ist eine Taste, keine gegriffene Saite, HA2 a).
[[nodiscard]] inline bool istSaitenSchicht(const Schicht& schicht)
{
    return !istKernSchicht(schicht) && schicht.schwingung == Schwingung::Saite &&
           (schicht.saitenModell == SaitenModell::ErweiterterKs || schicht.saitenModell == SaitenModell::Wellenleiter);
}
/// Eine Schicht in ihre Grenzen, soweit es Saite und Kern betrifft: das Verfahren der Saite unter den bekannten; an
/// einer Kern-Schicht die Werte nach der Tafel (`kern::richteWerte`) und der Koerper ohne Leerraum. Was `richteWerte`
/// meldet, steht danach in `fehler` (wenn gegeben); ein unbekannter Kern meldet „unknown core“.
void richteSchicht(Schicht& schicht, std::vector<std::string>* fehler = nullptr);
/// Seit 34k-8e (ZG2 a): spielt die Kern-Schicht einen Saitensatz — ihr Kern rechnet Ketten (`kern::Rechenweg::Kette`) und
/// nennt aus ihren Werten einen Satz (`saitensatzAus`; Gitarre, Laute, Oud, nicht Harfe und Cembalo)? Dann ist sie die
/// Saite des Instruments: sie folgt ihr in Kette und Bend und bekommt die ganze Kette als einen Auftrag.
[[nodiscard]] bool kernSpieltSaiten(const Schicht& schicht);
/// Liest der Kern der Schicht diese Spur (`kern::KernAuskunft::spuren`, etwa `kern::spur::kVibrato`)? Eine andere Schicht: nein.
[[nodiscard]] bool kernLiestSpur(const Schicht& schicht, std::string_view spur);
/// Folgt die Schicht in einer Kette und beim Bend der Saite (S-L12 a)? Die Saite selbst
/// immer, seit 34k-8e auch ein Kern, der die Saiten spielt (`kernSpieltSaiten`); jede andere nach *In a legato*.
[[nodiscard]] inline bool folgtDerSaite(const Schicht& schicht)
{
    return istSaitenSchicht(schicht) || schicht.folgtSaite || kernSpieltSaiten(schicht);
}
/// Nimmt ein Tonabnehmer die Saite ab (nur *Waveguide*)? Dann wirkt Expression an ihr
/// (Stufe 28c-2b, SF6 a, SK12 a).
[[nodiscard]] inline bool hatAbnehmer(const Schicht& schicht)
{
    return schicht.schwingung == Schwingung::Saite && schicht.saitenModell == SaitenModell::Wellenleiter &&
           (schicht.abnehmerHals.art != AbnehmerArt::Keiner || schicht.abnehmerSteg.art != AbnehmerArt::Keiner);
}

/// *Tap level* gilt bei dieser Frequenz der schwingenden Saite, wie *Ring time*
/// (S-W18 a, Patrik S136).
inline constexpr double kTappingBezugHz = 220.0;
/// Hoechstens so viel lauter als *Tap level* wird ein tiefer getippter Ton
/// (von Claude gesetzt, S-W18 a: +3,5 dB; ohne Grenze laege E1 bei 1,7).
inline constexpr double kTappingFaktorMax = 1.5;
/// Der Faktor auf einen getippten Ton (S-W18 a): Tap level · √(220 Hz / f1), f1
/// die Frequenz der schwingenden Saite — die Energie des Tippens faellt mit 1/f1
/// (Herleitung docs/audio/Saiten_Konzept.md §5o), hoechstens `kTappingFaktorMax`.
[[nodiscard]] double tappingFaktor(double tapLevel, double saiteHz);

/// So viele Schichten traegt ein Instrument hoechstens: jede wird je Ton
/// einzeln gerechnet. Bis Stufe 17 vier; seit Stufe 18 acht (Entscheid
/// Patrik S120, davor gemessen: die Rechenzeit waechst gerade mit der Zahl,
/// test_LoopBausteine.cpp „Loop Instrument Messung") — mit Fassung 8 der
/// Datei, weil ein aelteres Programm eine laengere Liste still kuerzte.
inline constexpr int kSchichtenMax = 8;

/// Eine Art von Instrument: so ist das Fenster „Instruments" gegliedert
/// (Stufe 14, Entscheid P1 a; Skizze gebilligt, Patrik S114).
struct InstrumentArt
{
    const char* schluessel;  ///< steht in der Datei (`category`)
    const char* titel;       ///< wie es im Programm steht
};

/// Die neun Arten in der Reihenfolge des Fensters (seit S115 mit „Drums",
/// Entscheid K3 a); die letzte ist „Unusual".
[[nodiscard]] const std::vector<InstrumentArt>& instrumentArten();
/// Der Schluessel einer Art — oder `unusual`, wenn es `art` nicht gibt (auch leer).
[[nodiscard]] QString gueltigeArt(const QString& art);
/// Der Titel einer Art („Pads and strings").
[[nodiscard]] QString artTitel(const QString& art);

struct Instrument
{
    /// Wie ein Muster es nennt: der Name eines mitgelieferten Instruments
    /// (`piano` — die Datei `asset/loop/instruments/piano.lvinst`), ein
    /// eigenes aus dem Benutzerordner (`user:mein_bass`, Entscheid P2 a) oder
    /// der Pfad einer Datei `.lvinst` an freiem Ort. Steht nicht in der Datei.
    QString name;
    QString titel;      ///< wie es im Programm steht
    /// Die Lautstaerke des ganzen Instruments, 0 … `kInstrumentLautMax` (seit
    /// Fassung 13, Stufe 27c, Entscheid LL6 a: auch ueber 1, bis +24 dB). Die
    /// mitgelieferten stehen damit auf dem Bezug (`kInstrumentBezugLufs`, Pegel.hpp).
    double laut = 1.0;
    /// Mindestens eine, hoechstens `kSchichtenMax`.
    std::vector<Schicht> schichten = {Schicht{}};
    // --- seit Fassung 3 (Entscheid F3 b): fuer das Fenster „Instruments"
    /// Die Art (`keys`, `bass`, …). Leer oder unbekannt gilt als `unusual` —
    /// in der Datei bleibt stehen, was dort stand.
    QString art;
    /// Wo es hingehoert („Funk", „Disco"); leer = nur unter „All".
    QStringList genres;
    QString beschreibung;  ///< ein Satz
    /// Die Saiten (seit Fassung 10, Stufe 23a, Entscheid S-M1 a): Stimmung,
    /// Capo und die Vorgabe der Regel fuer neue Muster. Ohne Saiten
    /// (`istSaiteninstrument()` = false) ist das Instrument wie bis Stufe 22.
    /// Die Schichten bleiben der Klang.
    Saitensatz saiten;
    /// Keyboard (seit Fassung 16, Stufe 31a, HA2 a, HA4 a): Umfang und Pedale einer Tastatur — neben den Saiten, die
    /// den gegriffenen bleiben; die Daempfer stehen seit Fassung 21 in der Tafel des Kerns (FU2 a).
    /// Leer = keine Tastatur (wie bis Stufe 30).
    std::optional<Tastatur> tastatur;

    [[nodiscard]] bool operator==(const Instrument&) const = default;
};

/// Traegt das Instrument eine eingeschaltete Kern-Schicht, deren Kern die Anschlagstufe im Namen fuehrt
/// (`kern::KernAuskunft::stufeImNamen`; bis 34d „hat eine Hammer-Saite“)? Dann tragen seine Toene die Stufe der
/// Anschlagstaerke im Namen (`:a<stufe>`, HK2 a).
[[nodiscard]] bool stufeImNamen(const Instrument& instrument);

/// Seit 34k-8e (ZG2 a): der Saitensatz, den der Kern einer Kern-Schicht spielt — der ersten Schicht (ein- oder
/// ausgeschaltet, damit die Planung beim Stummschalten bleibt), deren Kern einen Saitensatz kann
/// (`kern::KernAuskunft::saitensatz`) und ihn aus seinen Werten nennt (`saitensatzAus`). Leer = keiner: die Saiten stehen
/// dann in der Datei (Saiten-Schicht), oder das Instrument hat keine.
[[nodiscard]] core_models::CoreStringSet kernSaitensatz(const Instrument& instrument);
/// Seit 34m-9 (NT1 a, Konzept §6a „Nicht spielbare Tasten“): die Tasten, auf denen das Instrument klingt, wenn jede
/// eingeschaltete Schicht eine Kern-Schicht ist und wenigstens ein Kern seine Tasten nennt (`kern::spielbareTasten`) — die
/// Vereinigung ueber die Schichten, um den Versatz der Schicht verschoben (die Note, die die Schicht auf der Taste des Kerns
/// spielt); der Naturton der ersten Schicht, die ihn nennt. Leer = keine Einschraenkung (eine andere Schicht klingt ueberall,
/// oder kein Kern nennt Tasten).
[[nodiscard]] std::vector<core_models::PlayableKey> kernSpielbareTasten(const Instrument& instrument);
/// Klingt die Note auf dem Instrument (`kernSpielbareTasten` leer oder die Note darin)?
[[nodiscard]] bool tasteKlingt(const std::vector<core_models::PlayableKey>& tasten, int note);
/// Traegt das Instrument einen Saitensatz aus seinem Kern (`kernSaitensatz`)?
[[nodiscard]] bool saitenVomKern(const Instrument& instrument);
/// Seit 34k-8e (ZG2 a): uebernimmt leere Saiten, Mensur, bundlos und die Grenze der Buende aus dem Kern, der Hebel ist 0;
/// Capo, Saitenwahl und Strum bleiben. Ohne Saitensatz des Kerns bleiben die Saiten, nur die Grenze der Buende faellt weg
/// (seit 34k-8f; `buende` 0). Das Laden ruft es (`ladeInstrument`), der Creator bei jeder Aenderung, wer ein Instrument im
/// Programm baut, ruft es selbst.
void uebernimmKernSaiten(Instrument& instrument);
/// Der Auftrag einer Kern-Schicht, deren Kern den Koerper am Steg rechnet (`kern::KernAuskunft::stegImAuftrag`), aus der
/// Angabe des Tons (34k-7e; seit 34k-8e mit Spielweise und Kette, ZG1 a, ZG3 b). `ton` ist die Note der Schicht (mit ihrem
/// Versatz; Saite und Bund nur fuer die Note selbst), `ende` das Ende der Note und `einsatz` der Einsatz der Schicht in Frames
/// bei `rate`; der Auftrag zaehlt in Frames bei `kernRate`. Spielt der Kern die Saiten (`kernSpieltSaiten`), traegt die Note
/// Richtung, Palm mute, Tapping und Teilton (der Bund eines Flageoletts zaehlt die gegriffene Stelle), jeder Wechsel des
/// Verlaufs eine gebundene Note (Legato oder Slide) auf derselben Saite, und Bend (Viertelton = 50 Cent) und Vibrato gehen als
/// Spuren mit, wenn der Kern sie liest. Ohne Angabe eine Note wie `kern::einzelnote`.
[[nodiscard]] core_models::ToneJob auftragAmSteg(const Instrument& instrument, const Schicht& schicht, int ton, double hz, const TonAngabe* angabe,
                                             std::int64_t ende, std::int64_t einsatz, int rate, int kernRate);

/// Der Kern einer Kern-Schicht, vorbereitet fuer ihre Werte — einmal je Kern und Werte gerechnet und gemerkt (IK2-3 a:
/// unter dem Abdruck der Werte). `nullptr` fuer eine andere Schicht oder einen unbekannten Kern.
[[nodiscard]] std::shared_ptr<const core_models::ToneCore> tonkernFuer(const Schicht& schicht);

/// Ist die Schicht eine Kern-Schicht, deren Kern dauernd anregt (`kern::KernAuskunft::anregungDauernd`, 34j-7, ZV3 a)?
/// Dann ist die Expression die Staerke der Anregung: sie geht mit Pitch und Vibrato als Spur in den Auftrag und wirkt
/// nicht als Pegel hinter dem Ton.
[[nodiscard]] bool anregungDauernd(const Schicht& schicht);
/// 34m-10h-3 (BH1 a): spielt der Kern der Schicht gebundene geblasene Noten als einen Ton — Rechenweg Kette, dauernde Anregung
/// und geblasene Spielweise (heute `lipReed`)? Ihre Glieder stehen in `TonAngabe::verlauf`.
[[nodiscard]] bool bindetGeblasen(const Schicht& schicht);
/// Expression (Muster mal Clip), Pitch und Vibrato eines Tons als Spuren des Kerns, in Frames ab dem Einsatz der Schicht
/// (34j-7): eine Expression allein mit ihren Punkten, beide zusammen als Produkt an den Punkten beider und dazwischen je
/// Millisekunde; an einem Sprung der Wert davor einen Frame vorher. Vibrato vor dem ersten Punkt der Spur
/// (`kVibratoDerSchicht`) wird `vibratoDerSchicht` Cent (SV1 a).
void haengeVerlaeufeAn(const TonAngabe& ton, int rate, std::int64_t einsatz, core_models::ToneJob& auftrag,
                       double vibratoDerSchicht = 0.0);
/// S306 (HP7-3 a): der Verlauf des Daempfers eines Tons (`TonAngabe::schalterVerlauf` mit dem Namen `daempferSpur`) als Spur
/// des Kerns, in Frames ab dem Einsatz der Schicht; ohne ihn (oder mit leerem Namen) bleibt der Auftrag, wie er ist.
void haengeDaempferAn(const TonAngabe& ton, const std::string& daempferSpur, int rate, std::int64_t einsatz, core_models::ToneJob& auftrag);
/// Der Verlauf Vibrato eines Tons mit der Tiefe der Schicht dort, wo die Spur noch keinen Punkt hatte
/// (`TonPunkt::cent` < 0, `kVibratoDerSchicht`; SV1 a).
[[nodiscard]] std::vector<TonPunkt> vibratoMitSchicht(const std::vector<TonPunkt>& vibrato, double schichtCent);

// --- die Datei `.lvinst` (Entscheide Patrik S110, I2 b und I3 a; S111, F1 a) --
// Ein Instrument ist eine Datei, abgelegt wie die Klaenge des Kits: die
// mitgelieferten unter `asset/loop/instruments`, eigene irgendwo. Im Programm
// steht kein Instrument mehr.
//
// Fassung 2 traegt die Schichten als Liste `layers`; Fassung 1 ist flach und
// wird als Instrument mit einer Schicht gelesen. Fassung 3 (S114, Entscheid
// F3 b) traegt dazu `category`, `genres` und `description`; alle drei
// duerfen fehlen. Fassung 4 (S115, Stufe 11a) kennt die Schwingung `sample`
// mit `sample`, `rootNote`, `fineTune`, `sampleStart`, `sustainLoop`,
// `loopFrom`, `loopTo` — eine eigene Fassung, weil ein aelteres Programm eine
// solche Schicht sonst still als Sinus spielte. Fassung 5 (S116, Stufe 11d)
// kennt die Schwingung `noise` und an jeder Schicht `pitchStart` (Halbtoene)
// und `pitchTime` (ms) — aus demselben Grund eine eigene Fassung: ein aelteres
// Programm spielte Rauschen als Sinus und einen fallenden Ton gerade.
// Fassung 6 (S116, Stufe 11e) kennt an jeder Schicht `filterType` (`lowpass`,
// `highpass`, `bandpass`) und `filterResonance` — ein aelteres Programm
// spielte einen Hochpass als Tiefpass. Fassung 7 (S118, Stufe 16a) traegt an
// jeder Schicht die Reihe `path` — Eintraege mit `type`: `filter` (mit
// `filterType`, `cutoff`, `envelope`, `resonance`), `drive` (mit `amount`),
// `envelope` — statt der flachen Felder `drive`, `filterCutoff`,
// `filterEnvelope`, `filterType`, `filterResonance`; Attack, Decay, Sustain
// und Release bleiben an der Schicht. Eine Datei bis Fassung 6 liest sich als
// Filter, Drive, Envelope; ein Filter mit Cutoff 0 und ein Drive mit 0 werden
// dabei kein Baustein (K2 a). Fassung 8 (S120, Stufe 18) kennt an jeder
// Schicht `pan` (-1 … 1) und bis zu acht Schichten statt vier — eine eigene
// Fassung, weil ein aelteres Programm eine Schicht sonst still in der Mitte
// spielte und die fuenfte bis achte wegliesse. In einer aelteren Datei
// fehlt `pan`: die Schicht steht in der Mitte. Fassung 9 (S121, Stufe 19c)
// kennt die Schwingung `shape` mit `shape` (die Form), `shapeContour`,
// `shapeHarmonics`, `shapeHarmonicsEnvelope`, `shapeAngle`, `shapeStart`,
// `shapeStereoXY`, `shapeReverse` — eine eigene Fassung, weil ein aelteres
// Programm eine solche Schicht sonst still als Sinus spielte. (`harmonics`
// allein ist seit Fassung 1 die Liste der Obertoene des Sinus.) Seit Stufe 20d
// (S122, Entscheid V1 a) kann eine Schicht `color` tragen, ihre eigene Farbe —
// ohne neue Fassung: ein aelteres Programm ueberliest das Feld und zeigt die
// abgeleitete Farbe; der Klang aendert sich nicht. Fassung 10 (S132, Stufe 23a,
// Entscheid S-M1 a) kennt am Instrument den Block `strings` mit `open` (die
// Toene der leeren Saiten als MIDI-Nummern), `capo` und `stringChoice`
// (`perChord`, `followHand`); ein Instrument ohne Saiten traegt ihn nicht.
// Eine eigene Fassung, weil ein aelteres Programm die Saiten still ueberginge.
// In derselben Fassung (Stufe 23c, noch nicht ausgeliefert) traegt eine Saite
// mit `stringModel` `extendedKS` dazu `pluckPosition`, `pluck`, `ringTime`,
// `highDamping`, `stiffness`, `stringVariation`; ohne `stringModel` ist sie
// *Classic* und traegt nur `damping` wie bisher. Fassung 11 (S134, Stufe 24a,
// Entscheide S-W2 a, S-W6 a) kennt unter `strings` den Block `strum` (`spread`,
// `hand`, `pattern` — die Vorgabe fuer neue Muster, immer, S-W11 a) und an einer Saite *Extended KS* oder *Waveguide* den
// Block `playing` mit `upLevel`, `mute`, `tapLevel`, `touch`. Eine eigene
// Fassung, weil ein aelteres Programm die Spielweisen still ueberginge.
// Fassung 12 (S136, Stufe 25c, Entscheide S-L9 a bis S-L11 a) kennt unter
// `strings` das Feld `fretless` (immer) und in `playing` dazu `slideTime` (ms je
// Halbton) und `legatoLevel` — ein aelteres Programm liesse einen bundlosen Slide
// stufig gleiten. In derselben Fassung (Stufe 25c-4, S-L12 a, noch nicht
// ausgeliefert) traegt jede Schicht ausser einer Saite *Extended KS* oder
// *Waveguide* `inALegato` (`ownNote`, `followString`; immer).
// Fassung 13 (S139, Stufe 27c, Entscheid LL6 a): `level` des ganzen Instruments
// darf ueber 1 gehen, bis `kInstrumentLautMax` (+24 dB) — ein aelteres Programm
// schnitte es auf 1 ab und spielte das Instrument zu leise.
// Fassung 14 (S140, Stufe 28c-1b, Entscheid SK3 a): jede Schicht traegt `pitchRange`
// (Halbtoene, immer) — ein aelteres Programm folgte der Spur Pitch nicht und kennt
// das Feld nicht.
// Fassung 15 (S140, Stufe 28c-2a, Entscheid SK11 a): `strings` traegt den Vibratohebel
// `tremoloDown` und `tremoloUp` (Halbtoene, immer) — ein aelteres Programm kennte den
// Hebel nicht.
// Fassung 16 (S146, Stufe 31a, Entscheide HA1 a bis HA4 a, HK1 a): eine Saite traegt
// `excitation` (`pluck`, `hammer`; an jeder Saite ausser Classic, immer); die
// Hammer-Saite hat `stringModel` `modal` und den Block `hammerString` mit je Groesse
// einer Kurve ueber die Tastatur (`points`, `overrides`) und `soundboard`; am
// Instrument der Block `keyboard` (`range`, `undampedFrom`, `pedals`), wenn es eine
// Tastatur hat. Ein aelteres Programm spielte eine Hammer-Saite still als Classic.
// Fassung 17 (S150, Stufe 31c-7, Entscheid SB1 a): `soundboard` traegt nur `body` — den
// Verweis auf einen Koerper (`lib:<name>`, immer, leer = ohne Boden); `amount` faellt weg
// (in Fassung 16 ueberlesen — es wirkte nie). Ein aelteres Programm spielte den Ton ohne Boden.
// Fassung 18 (S153, Stufe 31d-7, Entscheide P2 a, P3 a, P3-1 a, P7 a): `hammerString` traegt die zweite
// Schwingungsebene — `polarizationAngle` (γ, Grad), `polarizationDetune` (δ, Cent), `horizontalRatio`
// (h, σ_H/σ_V), je eine Kurve, immer geschrieben; eine aeltere Datei bekommt fuer sie die Vorgabe wie jede
// fehlende Kurve. Ein aelteres Programm rechnete jede Saite in einer Ebene.
// Fassung 19 (S154, Stufe 31d-7 B, Entscheide US2 a, US4 a): `hammerString` traegt den Stoss je Saite —
// `strikeUnevennessSoft` und `strikeUnevennessLoud` (u, 0 … 1, an Anschlagstufe −16 und −4), je eine Kurve,
// immer geschrieben; eine aeltere Datei bekommt fuer sie die Vorgabe. Ein aelteres Programm stiess alle
// Saiten eines Chors gleich.
// Fassung 20 (S159, HU3-1 c): `hammerString` traegt die Hysterese des Filzes nach Stulov — `hammerHysteresis`
// (ε, 0 … 0,999) und `hammerRelaxation` (τ in µs), je eine Kurve, immer geschrieben; eine aeltere Datei bekommt
// fuer sie die Vorgabe (Stulov Gl. 9). Ein aelteres Programm rechnete den Hammer als Feder F = Q0·u^p.
// Fassung 21 (S175, Stufe 34d, IK2-4 a, FU1 a, FU2 a): eine Kern-Schicht traegt `core` (Name des Kerns, etwa
// `hammerString`), `coreParams` (die Werte nach seiner Tafel, `loop/KernDatei.hpp`; Kurven mit `evidence` und
// `source`, alle Werte immer) und `body` (der Koerper, `lib:<name>`, leer = ohne; immer). `excitation` gibt es nur noch
// als `pluck`, `stringModel` `modal` und der Block `hammerString` fallen weg und werden **nicht mehr gelesen** — eine
// Schicht der Fassung 16–20 mit `hammerString` liest sich als Saite *Classic* (keine Legacy-Ruecksicht, `grand_piano`
// ist neu geschrieben). `keyboard` traegt `range`, `pedals` und `bassSustainBelow`; `undampedFrom` steht in der Tafel
// (wird im Block ueberlesen). Ein aelteres Programm kennte keinen Kern.
// Fassung 22 (S177, Stufe 34f-1, WZ1 a): jede Kurve in `coreParams` traegt `sources` — die Schluessel ihrer Quellen im
// Register `asset/loop/instrument_quellen.json`, immer geschrieben (auch leer); der Waechter der Quellen prueft sie.
// Ein aelteres Programm ueberliest sie.
// Fassung 23 (S180, QM1 a): eine Kern-Schicht traegt neben `coreParams` den Block `coreSources` — je Wert ohne Kurve
// (Zahl, Ganzzahl, Schalter, Wahl, Liste als Ganzes) die Schluessel seiner Quellen, immer geschrieben (auch leer);
// eine aeltere Datei bekommt die Quellen der Tafel. Ein aelteres Programm ueberliest sie.
// Fassung 24 (S181, KL4 a): der Block `keyboard` traegt keinen Umfang `range` mehr — den traegt die Tafel des Kerns
// (`noteMin`/`noteMax`, auch am Fluegel); ein `range` einer aelteren Datei wird ueberlesen, einer Kern-Datei des
// Fluegels bis Fassung 23 fehlen die zwei Werte (unlesbar, IK2-11 a: kein stiller Ersatz).
// Fassung 25 (S303, GR2 a): der Block `keyboard` traegt `noises` (`none`, `grand`) — die Geraeusche der Mechanik
// (`loop/Geraeusche.hpp`), immer geschrieben; einer aelteren Datei fehlen sie (keine). Ein aelteres Programm spielte ohne.
// Geschrieben wird Fassung 25.

/// Die Fassung, die dieses Programm schreibt; eine hoehere liest es nicht.
inline constexpr int kInstrumentFassung = 25;

/// So laut darf ein ganzes Instrument hoechstens sein: +24 dB (LL6 a, wie der
/// Fader je Kanal und das Gain im Composer).
inline constexpr double kInstrumentLautMax = 15.848931924611133;

/// Das Instrument als JSON (ohne `name` — der ist, wie das Muster es nennt).
[[nodiscard]] QJsonObject alsJson(const Instrument& instrument);
/// Liest ein Instrument, Werte in ihren Grenzen. false = kein Instrument
/// (falsches Format) oder eine Fassung, die dieses Programm nicht kennt — dann
/// ist `zuNeu` gesetzt; `instrument` bleibt, wie es war. `name` bleibt.
bool ausJson(const QJsonObject& wurzel, Instrument& instrument, bool* zuNeu = nullptr);
bool speichereInstrument(const Instrument& instrument, const QString& pfad);
/// Liest die Datei; `name` wird der Pfad. Ohne Titel in der Datei gilt ihr Name.
bool ladeInstrument(const QString& pfad, Instrument& instrument, bool* zuNeu = nullptr);

/// Der Ordner der mitgelieferten Instrumente: `asset/loop/instruments`, neben
/// dem Kit (`kitOrdner`). Leer = nicht gefunden.
[[nodiscard]] QString instrumentOrdner();
/// Die mitgelieferten Instrumente — was im Ordner als `.lvinst` liegt, nach
/// Titel sortiert; `name` ist der Dateiname ohne Endung. Einmal gelesen und
/// gemerkt. Leer = der Ordner ist nicht da.
[[nodiscard]] const std::vector<Instrument>& instrumente();
/// Traegt das Instrument diese Steuer-Spur (Stufe 28d; SF6 a, SF7 a, Skizze §1a)? Der
/// Instrument-Editor zeigt nur sie. Ohne Saiten traegt jede Schicht alle fuenf. Mit
/// Saiten (wie die Planung rechnet, Stufen 28b, 28c-2): die Pedale halten nur Schichten
/// mit *Own note*; Expression wirkt an jeder Schicht ausser einer Saite ohne Tonabnehmer;
/// Vibrato an jeder Schicht (an der Saite der Finger); Pitch an jeder Schicht ausser der
/// Saite, an ihr nur mit Vibratohebel. Ohne Schicht, die an ist, keine.
[[nodiscard]] bool traegtSpur(const Instrument& instrument, Steuerspur spur);
/// Wie weit die Spur Pitch an diesem Instrument wirkt, in Halbtoenen nach beiden Seiten:
/// die groesste *Pitch range* der Schichten ohne Saite, mit Vibratohebel dessen groessere
/// Grenze (SK3 a, SK11 a). Die Spur zeigt diesen Bereich; 0 = sie wirkt nicht.
[[nodiscard]] double pitchBereichHt(const Instrument& instrument);

/// Das mitgelieferte Instrument mit diesem Namen; nullptr = keins.
[[nodiscard]] const Instrument* findeInstrument(const QString& name);
/// Das Instrument, das ein Muster nennt: ein mitgeliefertes beim Namen, ein
/// eigenes als `user:<name>` oder eine Datei beim Pfad (`istInstrumentDatei`).
/// false = nicht gefunden oder nicht lesbar; `zuNeu` = die Datei traegt eine
/// Fassung, die dieses Programm nicht kennt.
bool holeInstrument(const QString& nennung, Instrument& instrument, bool* zuNeu = nullptr);

// --- eigene Instrumente im Benutzerordner (Entscheid P2 a, Patrik S114) -----
// Ein eigenes Instrument liegt als `<name>.lvinst` im Benutzerordner der App
// unter `instruments`, und ein Muster nennt es als `user:<name>`. Das ist ein
// eigener Raum: ein eigenes `piano` verdraengt das mitgelieferte nicht, ein
// Loop klingt weiter, wie er gespeichert wurde. Eine Datei an freiem Ort
// steht wie bisher beim Pfad im Muster.

inline constexpr const char* kEigenVorsatz = "user:";

/// Nennt `nennung` ein eigenes Instrument (`user:<name>`)?
[[nodiscard]] bool istEigenesInstrument(const QString& nennung);
/// Der Ordner der eigenen Instrumente (wird nicht angelegt); leer = Qt nennt
/// keinen Benutzerordner.
[[nodiscard]] QString eigenerInstrumentOrdner();
/// Nur fuer Tests: ein anderer Ordner; leer = wieder der echte.
void setzeEigenenInstrumentOrdnerFuerTests(const QString& ordner);
/// Aus einem Titel der Name einer eigenen Datei: klein, `a`–`z`, Ziffern und
/// `_` („Mein Bass 2" -> `mein_bass_2`). Leer = daraus wird kein Name.
[[nodiscard]] QString eigenerName(const QString& titel);
/// Ist `name` ein Name, wie `eigenerName` ihn bildet? Nur solche werden im
/// Benutzerordner gesucht — ein Muster kann so nichts ausserhalb nennen.
[[nodiscard]] bool istEigenerName(const QString& name);
/// Die Datei eines eigenen Instruments; leer = kein gueltiger Name oder kein Ordner.
[[nodiscard]] QString eigeneDatei(const QString& name);
/// Die eigenen Instrumente, nach Titel sortiert; `name` ist `user:<name>`.
/// Jedes Mal neu gelesen — der Ordner aendert sich, waehrend das Programm laeuft.
[[nodiscard]] std::vector<Instrument> eigeneInstrumente();
/// Die Titel der eigenen Instrumente, in denen eine Sample-Schicht dieses
/// Sample nennt (`user:<name>`, `kit:<name>` oder ein Pfad) — nach Titel
/// sortiert, jedes einmal. Fuer die Rueckfrage, bevor ein Sample ersetzt wird
/// (Stufe 17, Entscheid M3 a). Loops an freiem Ort kennt sie nicht.
[[nodiscard]] QStringList eigeneInstrumenteMitSample(const QString& nennung);
/// Dasselbe fuer eine Form: die Titel der eigenen Instrumente, in denen eine
/// Shape-Schicht diese Form nennt (Stufe 20a, „Used by" im Fenster Edit shape).
[[nodiscard]] QStringList eigeneInstrumenteMitForm(const QString& nennung);

/// Die Farbe der Schicht auf `platz` (F1 a, Patrik S122): ihre eigene, sonst
/// abgeleitet — eine Familie je Waveform in vier Abstufungen (die n-te
/// Schicht derselben Art bekommt die n-te), eine Shape-Schicht die Farbe ihrer
/// Kontur aus der Form (bei All, one path die der ersten angehakten; die Form
/// wird je Fassung der Zeichnungen einmal gelesen). Ungueltig = es gibt den Platz nicht.
[[nodiscard]] QColor schichtFarbe(const Instrument& instrument, int platz);
/// Die abgeleitete Farbe allein, ohne die eigene (fuer „Automatic").
[[nodiscard]] QColor abgeleiteteSchichtFarbe(const Instrument& instrument, int platz);
/// Ein eigenes Instrument in den Benutzerordner schreiben (legt ihn an).
/// `instrument.name` wird `user:<name>`. false = kein gueltiger Name oder
/// nicht zu schreiben.
bool speichereEigenes(Instrument& instrument, const QString& name);
/// Ein eigenes Instrument loeschen. false = es gab keins.
bool loescheEigenes(const QString& name);
/// Eine `.lvinst` von irgendwo zu den eigenen kopieren (Entscheid E3 a, S117;
/// Vorbild `nimmZuEigenen` der Samples): sie heisst nach ihrer Datei, bei
/// einem vergebenen Namen mit einer Zahl dahinter; liegt dieselbe Datei schon
/// da — auch: sie wurde aus dem Ordner selbst gewaehlt —, wird nichts kopiert.
/// Zurueck kommt `user:<name>`; leer = nicht zu lesen oder nicht zu schreiben.
[[nodiscard]] QString nimmZuEigenenInstrumenten(const QString& quelle);

/// Jedes Genre, das ein mitgeliefertes oder eigenes Instrument traegt — einmal,
/// nach dem Alphabet. Fuer den Filter im Fenster und die Vorschlaege im Creator.
[[nodiscard]] QStringList bekannteGenres();
/// Zaehlt jede gespeicherte Instrument-Datei (`speichereInstrument`): wer
/// Toene gerechnet hat und sich die Zahl merkt, sieht, ob er neu rechnen muss.
[[nodiscard]] std::uint64_t instrumentFassung();
/// Weiterzaehlen, ohne ein Instrument zu schreiben: ein Sample ist dazugekommen,
/// ersetzt oder geloescht (Sample.hpp) — Toene, die es spielen, sind neu zu rechnen.
void zaehleInstrumentFassung();

/// So viele Obertoene traegt ein Instrument hoechstens (der 2. bis 17. Teilton).
inline constexpr int kObertoeneMax = 16;

/// Die Frequenz einer Tonhoehe (MIDI-Nummer): 69 = 440 Hz.
[[nodiscard]] double tonHz(int hoehe);
/// Der Name einer Tonhoehe: 60 = „C4", 61 = „C#4".
[[nodiscard]] QString tonName(int hoehe);

/// Ein Ton laenger als das wird abgeschnitten (wie ein Sample, `kKlangMaxSekunden`).
inline constexpr double kTonMaxSekunden = 30.0;
/// RA1 a (S241): so weit ueber das Ende eines Tons (`TonAngabe::endeMs`) rechnet ein Kern mit dem Koerper am Steg
/// (`stegImAuftrag`) — die Blende am Ende von `rechneStegTon` (0,05 s) und die Breite des Umsetzers (unter 0,01 s) mit Reserve.
inline constexpr double kGrenzeNachEndeS = 0.1;

/// Einen Ton rechnen: `dauerMs` lang gehalten, danach der Ausklang des
/// Instruments; der Klang endet bei null. Stereo; die Seiten sind gleich,
/// solange keine Schicht ein Pan neben der Mitte traegt (Stufe 18).
/// Die eingeschalteten Schichten werden addiert — jede an ihrer Tonhoehe und
/// ab ihrem Einsatz; der Klang ist so lang wie die laengste. Ist keine an,
/// ist er still. Leer = `rate` oder `dauerMs` nicht groesser als 0.
/// Eine Sample-Schicht spielt, was zu ihrer Aufnahme gemerkt ist
/// (`sampleDaten`, Sample.hpp) — ist nichts gemerkt, schweigt sie. Sind
/// Sample-Schichten dabei, koennen die beiden Seiten verschieden sein.
/// Eine Shape-Schicht spielt die Form, die sie nennt (`shape::tonformFuer`) —
/// gibt es sie nicht, schweigt sie; mit Stereo XY sind die Seiten verschieden.
[[nodiscard]] Klang rendereTon(const Instrument& instrument, int hoehe, double dauerMs, int rate);
/// Einen Ton nach seiner Angabe rechnen (Stufe 23b): wie oben; traegt sie ein
/// Ende (`TonAngabe::endeMs`), ist der Ton dort still — er blendet ueber die
/// letzten `kAbdaempfenMs` aus (Saitenplan.hpp, Entscheid S-M3 a). Ein Ton,
/// der vorher von selbst endet, bleibt Bit fuer Bit derselbe. Ein Kern mit dem
/// Koerper am Steg rechnet nur bis `kGrenzeNachEndeS` hinter das Ende (RA1 a) —
/// was behalten wird, ist dasselbe wie ohne diese Grenze. Die Saite gibt
/// einer Schicht *Extended KS* ihre Dicke (String variation, Stufe 23c); ohne
/// Saite rechnet sie ohne Dicke.
[[nodiscard]] Klang rendereTon(const Instrument& instrument, const TonAngabe& ton, int rate);

/// Die Auskunft fuer die Planung (Entscheide S-A1 a, HT5 a): die Saiten eines
/// Instruments beim Namen und ob seine Toene die Anschlagstufe im Namen tragen (`stufeImNamen`), ueber
/// `holeInstrument` — je Name einmal gelesen und gemerkt, solange die Auskunft
/// lebt. Ein Instrument, das sich nicht findet, hat weder Saiten noch Hammer.
[[nodiscard]] InstrumentVon instrumentAuskunft();
/// Dieselbe Auskunft fuer ein Instrument, das schon da ist (auch ungespeichert).
[[nodiscard]] InstrumentAuskunft auskunftVon(const Instrument& instrument);
/// Die Schalter der eingeschalteten Kern-Schichten (GS-5-1, GS12 a; `InstrumentAuskunft::schalter`).
[[nodiscard]] std::vector<KernSchalter> kernSchalter(const Instrument& instrument);
/// Seit 34m-10e (AT3-1 a): die Linien der eingeschalteten Kern-Schichten (`InstrumentAuskunft::linien`).
[[nodiscard]] std::vector<KernLinieAngabe> kernLinien(const Instrument& instrument);
/// GS-5-3 (GS15 a): das Pedaldiagramm der Tafel (C D E F G A H, −1 … 1), wenn eine eingeschaltete Kern-Schicht eine
/// Pedalmechanik traegt (`pedalMechanism` = `harp`) und ihr Kern die Pedale als Schalter liest; sonst leer.
[[nodiscard]] std::optional<std::array<int, 7>> harfenPedale(const Instrument& instrument);
/// GS-5-5 (GS14 a): dasselbe mit dem Umfang der Saiten (`noteMin`, `noteMax` der Kern-Schicht); sonst leer.
[[nodiscard]] std::optional<HarfenAuskunft> harfeVon(const Instrument& instrument);

}  // namespace lumi::loop
