/**
 * @file Zupf.hpp
 * @brief InstrumentModels, Kern `pluckedString` (Klasse 2, gezupfte Saite) Rechenfassung 2: das Spiel eines Instruments
 *        und die Note in der Saitenschleife (Instrumente_IC_Konzept.md GZ1-1 a, GZ5 a, GZ6 a, GZ10 a, GZ13 a, KQ30 a, ZK1 a,
 *        ZK2 a, ZB1 a, ZU1 a, ZW1 a, ZD1 a, ZD1-1 a, ZD2 a, ZN1 a; Herleitung `docs/modellierung/gezupfte-saite/
 *        2026-11-18_S205_herleitung.md`; Schnittfolge 34k-7d-4 (c))
 *
 * Seit 34k-7d-4 ersetzt Rechenfassung 2 die Fassung aus IC (ZB1 a). Ein `ZupfSpiel` traegt, was die Tafel des Kerns traegt:
 *
 * - **Saiten** (GZ1-1 a): Harfe und Cembalo je Taste als Kurven (Laenge, Zug, Masse je Laenge, Biegesteife, Verluste;
 *   monofil mit Durchmesser und Dichte, sonst nach Valette) — an jeder Taste ein Stuetzpunkt, die Kurven treffen die
 *   Saiten der Vorgaben (`zupf/Saiten`) genau; Gitarre, Laute und Oud einen Saitensatz (`Saitensatz`: Mensur, Buende,
 *   Choere mit leerer Saite, Oktave und Laengenfaktor). Ein Satz mit Choeren geht vor den Kurven.
 * - **Zupf**: der Ort je Taste (m vom Steg; ZW1 a an Gitarre, Laute, Oud 16 cm fest), die Auslenkung (Gitarre 4 mm, Laute
 *   und Oud 4 mm uebertragen — LI3 a, in S242 nach Bericht 40 bestaetigt —, Harfe 4 mm) oder beim Cembalo die Kraft je Taste beim Abloesen (KQ30 a, GZ13 a), der Pegel je dB Stufe
 *   (Auslenkung bzw. Kraft · 10^(Pegel · Stufe / 20): Gitarre, Laute, Oud, Harfe 1 nach GZ6 a, ZD1 a, ZD2 a; Cembalo
 *   1/18 — pp 1 dB unter ff, GZ10 a), die Neigung je Stufe k (GZ6 a: Gitarre 0,16, Laute und Oud uebertragen, ZD2 a;
 *   Harfe 0, ZD1-1 a; Cembalo 0), Winkel, Fingerbreite und die Geschwindigkeit beim Abloesen (Harfe 2 m/s, mit der
 *   Auslenkung im selben Verhaeltnis, ZD1 a).
 * - **Notenende** (ZN1 a): ein Daempfer am Sattel, in `daempfenS` um 60 dB.
 * - **Mitschwingen** (34k-7d-5, GZ3 a, GZ8 a): welche ungespielten Saiten je Note am Koerper mitschwingen — keine
 *   (Cembalo), die uebrigen Saiten des Satzes leer (Gitarre, Laute, Oud) oder die Saiten, deren klingender Ton unter dem
 *   Diagramm der Pedale 0, 5 oder 7 Halbtoene modulo 12 von der Note liegt (Harfe; PD2 a, ersetzt die Stufe aus GZ8 a —
 *   in C-Dur an den weissen Tasten ausser F und H dieselben). Sie klingen nach dem Ende der Note frei weiter (NF1 a).
 * - **Pedale** (34k-7d-6; PD1 a, PD3 a, PD4 a; nur die Harfe): ein festes Diagramm. Es bestimmt, welche Saite die Note spielt
 *   (geben zwei den Ton: ♮ vor ♯ vor ♭; ist sie nicht spielbar, die Saite der Taste mit eigenem Pedal, KQ22 a), und stimmt
 *   die mitschwingenden. Je Saite und Stellung ein Eintrag der Tafel des Umlauf-Filters; der Stegpunkt einer Saite in einer
 *   Stellung, die nicht die Saite der Taste ist, ist der ihrer weissen Taste (dieselbe Oese).
 * - **Tastenstoss** (34k-7d-6; GZ10 a, KQ30 a, KQ75 a; nur das Cembalo): ein Kraftstoss senkrecht auf den Boden am Stegpunkt
 *   der Taste, Gauss 0,4 ms um das Loslassen, 3,8 mN s bei ff an jeder Taste, 10 dB weniger je Stufe ff, mf, pp (10/9 dB je
 *   dB). Ohne Koerper im Auftrag faellt er weg: es gibt keinen Boden, den er trifft.
 * - **Lautenzug** (34k-7d-6; GZ11 a; nur das Cembalo, aus): ein Daempfer am Sattel, 40 N s/m im Abstand 0,5 mm an jeder Taste.
 * - **Umlauf-Filter** (ZK1 a): die Tafel `loopFilterTable`, gestimmt (`zupf/UmlaufTafel`).
 * - **Bezug** des Ausgangs.
 *
 * Die Note in der Schleife (`schleifeFuer`): die Saite(n) der Taste bzw. des Chors (Saite und Bund aus `KettenNote`, ZK2 a;
 * ohne Angabe die hoechste Saite, deren leere Taste nicht ueber der Note liegt — wie der Pruefstand), das Umlauf-Filter
 * aus der Tafel (je Taste das Glied am Grundton gestimmt; je Saite `filterAn` an der Lage, ein im Einklang verstimmter Chor
 * um −12 lb(Faktor) Buende verschoben), der Zupf und der Tastenstoss nach der Stufe, der Daempfer ab dem Ende der Note.
 *
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/Curve.hpp"
#include "InstrumentCore/Bridge.hpp"
#include "InstrumentCore/ToneJob.hpp"
#include "InstrumentModels/pluck/Pedals.hpp"
#include "InstrumentModels/pluck/Strings.hpp"
#include "InstrumentModels/pluck/Loop.hpp"
#include "InstrumentModels/pluck/RoundTripTable.hpp"

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace lumi::core_models::zupf
{

/// Der Vorlauf der Note in der Schleife: was vor dem Loslassen liegt (Vorschwinger des Tiefpasses der Fingerbreite und der
/// Bandgrenze), faellt hierhin; so viel spaeter setzt der Ton ein (2 ms).
inline constexpr double kVorlauf = 0.002;

/// LS3-2-2 a: die Obergrenze des Werts *body modes up to* — so gesetzt koppeln die mitschwingenden Saiten an alle Moden.
inline constexpr double kMitschwingenAlleHz = 20000.0;

/// Welche ungespielten Saiten je Note mitschwingen (GZ3 a, GZ8 a).
enum class Mitschwingen
{
    Keine,                  ///< Cembalo (Daempfer)
    LeereSaiten,            ///< die uebrigen Saiten des Satzes, leer (Gitarre, Laute, Oud)
    OktavenQuintenQuarten,  ///< Harfe: der klingende Ton 0, 5 oder 7 Halbtoene modulo 12 von der Note (PD2 a)
    Register,               ///< Cembalo mit Registern: die Saiten der Taste, deren Springer sie hebt, ohne zu zupfen (GZ8 a, RG2 a)
};

/// Das Spiel eines Instruments (siehe Kopf).
struct ZupfSpiel
{
    std::string name;
    int noteMin = 40;
    int noteMax = 84;
    // --- Saiten je Taste (Harfe, Cembalo); an jeder Taste ein Stuetzpunkt ---
    Curve laenge, zug, masse, biegesteife, verlustBiegung, verlustInnen, verlustLuft, durchmesser, dichte;
    // --- oder ein Saitensatz (Gitarre, Laute, Oud) ---
    Saitensatz satz;
    // --- Zupf ---
    Curve zupfort;                 ///< m vom Steg, je Taste
    bool kraftGegeben = false;     ///< Cembalo: die Kraft beim Abloesen statt der Auslenkung
    double auslenkung = 0.004;     ///< m bei Stufe 0
    Curve kraft;                   ///< N bei Stufe 0, je Taste (nur mit `kraftGegeben`)
    double pegelJeStufe = 1.0;     ///< dB der Auslenkung bzw. Kraft je dB Stufe
    double neigungJeStufe = 0.0;   ///< k, dB je Oktave um 1 kHz je dB Stufe
    double winkelGrad = 30.0;
    double breite = 0.0075;        ///< m
    double tempo = 0.0;            ///< m/s beim Abloesen bei Stufe 0
    double daempfenS = 0.08;       ///< Notenende: in so vielen s um 60 dB (ZN1 a)
    // --- linke Hand (34k-8c, ZG3 b; nur am Saitensatz) ---
    double gleitMsJeHalbton = 20.0;  ///< *Slide time* (S-L10 a)
    double slideVerlustDb = 2.0;     ///< 34k-8d-4: der Verlust je Slide, dB (ZG8 a: angepasst an E-Gitarren, S136; GW1 a)
    double vibratoHz = 5.5;          ///< die Rate der Spur Vibrato (SK10 a)
    double vibratoEinsatzMs = 0.0;   ///< bis hier waechst ihre Tiefe linear
    // --- Artikulationen (34k-8d; nur am Saitensatz) ---
    double palmMute = 0.6;           ///< *Mute*: ρ im Ganzen = Mute² (ZG7 a; die Vorgabe der Saiten-Schicht)
    double palmMuteVon = 0.020;      ///< die Auflage der Hand, m vom Steg (ZG7 a, uebertragen von E-Gitarren)
    double palmMuteBis = 0.060;
    /// Flageolett: am Saitensatz und seit GS-5-4 (GS13 a) an der Harfe (`hatPedale`; Handballen oder Knoechel, Werte uebertragen)
    double flageolettDruck = 0.3;    ///< *Touch*: der Finger am Knoten, ρ = R / z₀ (ZG5 a; S134 an E-Gitarren)
    double flageolettKuppe = 0.010;  ///< Breite der Fingerkuppe, m: Tiefpass der Bilder (ZG5 a (3), Annahme)
    /// Saitenlage (ZG9 a): je leerer Saite (Taste) die Hoehe ueber der Bundebene an der Lage `saitenlageBei` (Halbtoene vom
    /// Sattel), am Sattel `saitenlageSattel`; dazwischen und bis zum Steg eine Gerade in der Laenge
    Curve saitenlage;
    double saitenlageSattel = 0.00041;
    double saitenlageBei = 12.0;
    /// *Legato level*: der Finger beim Hammer-on, m/s (ZG11 a, LI4 a: am Kern an der Stegkraft angepasst am Messfall S136 —
    /// Median +3,36 dB gegen gemessen +3,3; bis S238 5,3 m/s, am geglaetteten Hoerort angepasst, wo das Tempo kaum wirkte)
    double legatoTempo = 2.6;
    double tappingTempo = 2.6;       ///< *Tap level*: der Finger beim Tapping, m/s (ZG8 a, ZG11 a, LI4 a)
    double pullOffTiefe = 0.0017;    ///< Pull-off: die Auslenkung am alten Bund, m (ZG8 a, angepasst am Messfall S136)
    double pullOffWinkel = 60.0;     ///< Pull-off: gegen die Senkrechte der Decke, Grad (ZG8 a, Annahme)
    /// 34k-8d-5 (ZG6 a, UD1 a): *Up level* — Up schlaegt um so viele dB leiser an als Down, wie eine leisere Stufe (Auslenkung,
    /// Abloesetempo, Neigung); −40 … 0, Vorgabe 0. Den Winkel spiegelt Up immer.
    double aufPegelDb = 0.0;
    // --- Mitschwingen ---
    Mitschwingen mitschwingen = Mitschwingen::Keine;
    /// LS3-2 a, LS3-2-1 a, LS3-2-2 a (S254): die mitschwingenden Saiten koppeln nur an die Moden des Koerpers bis hierher, Hz
    /// (Kern-Wert *Sympathetic strings: body modes up to*); je Instrument die kleinste aus 2, 3, 4 kHz, die an allen gemessenen
    /// Tasten Abstand ≤ −40 dB, Lautheit ≤ 0,02 LU, Nachklang ≤ 0,1 dB gegen alle Moden haelt (Messfall
    /// `InstrumentModels LS3 Messfall`) und gemessen wenigstens 20 % der Schleife spart (LS3-2-3 a: nur die Harfe, 2 kHz);
    /// 20 000 = alle (die Koerper tragen Moden bis 5 kHz)
    double mitschwingenBisHz = kMitschwingenAlleHz;
    // --- Pedale (PD1 a) ---
    bool hatPedale = false;              ///< die Harfe
    Pedale pedale{0, 0, 0, 0, 0, 0, 0};  ///< das Diagramm C D E F G A H
    // --- Tastenstoss (GZ10 a) ---
    double stossImpuls = 0.0;            ///< N s bei Stufe 0 (0 = keiner)
    double stossBreite = 0.0004;         ///< s, Standardabweichung des Gauss
    double stossJeStufe = 10.0 / 9.0;    ///< dB je dB Stufe
    // --- Lautenzug (GZ11 a) ---
    bool lautenzug = false;
    double filzWiderstand = 40.0;        ///< N s/m
    double filzAbstand = 0.0005;         ///< m vom Sattel
    // --- Register des Cembalos (S304; GZ12 a, RG1 a, RG2 a, RG3 a) ---
    bool hatRegister = false;            ///< zweites 8' und 4' an derselben Taste, zwei Manuale
    Curve vierLaenge, vierZug, vierMasse, vierBiegesteife, vierVerlustBiegung, vierDurchmesser, vierDichte;  ///< die Saiten des 4'
    Curve vierZupfort;                   ///< m vom 4'-Steg
    double vierKraftDb = -6.4;           ///< die Kraft des 4' gegen die des 8' derselben Taste (RG3 a)
    double vornVersatz = 0.029;          ///< m: so viel weiter vom Sattel zupft das vordere 8' (zwei Springerreihen, Annahme)
    double vornCent = -2.0;              ///< das vordere 8' gegen das hintere, Cent (Annahme)
    int achtHinten = 1, achtVorn = 0, vierfuss = 0;  ///< welche Register ohne Spur an sind
    int koppel = 1;                      ///< das obere Manual zum unteren (RG2 a: von sich aus an)
    std::vector<UmlaufEintrag> vierUmlauf;  ///< die Tafel des 4' (gestimmt)
    // --- Umlauf-Filter (gestimmt) ---
    std::vector<UmlaufEintrag> umlauf;
    double ausgangBezug = 1.0;

    /// je Saite des Satzes (Gitarre, Laute, Oud) statt je Taste
    [[nodiscard]] bool jeSaite() const { return !satz.choere.empty(); }
};

/// Die Saite einer Taste aus den Kurven (Harfe, Cembalo); `std::nullopt` ausserhalb des Umfangs oder ohne Laenge.
[[nodiscard]] std::optional<Tastensaite> tastensaiteAus(const ZupfSpiel& spiel, int taste);

/// Eine Saite der Harfe in einer Stellung: ihre weisse Taste und das Pedal (−1 ♭, 0 ♮, +1 ♯).
struct Harfensaite
{
    int stamm = 60;
    int pedal = 0;

    [[nodiscard]] int taste() const { return stamm + pedal; }
    [[nodiscard]] bool operator==(const Harfensaite&) const = default;
};

/// Ist die Saite in dieser Stellung die Saite ihrer Taste (KQ22 a: ♮; ♯ an einer schwarzen Taste; die tiefste Saite in ♭)?
/// Dann traegt die Tafel sie als Taste.
[[nodiscard]] bool istSaiteDerTaste(const ZupfSpiel& spiel, const Harfensaite& saite);
/// Die Saite der Taste (KQ22 a).
[[nodiscard]] Harfensaite harfensaiteDerTaste(const ZupfSpiel& spiel, int taste);
/// Die Saite, die die Note unter dem Diagramm spielt (PD3 a).
[[nodiscard]] Harfensaite gespielteHarfensaite(const ZupfSpiel& spiel, int note);
/// Dasselbe unter einem anderen Diagramm als dem der Tafel (GS-5-2, GS12 a: das Diagramm des Auftrags).
[[nodiscard]] Harfensaite gespielteHarfensaite(const ZupfSpiel& spiel, int note, const Pedale& diagramm);
/// GS-5-2 (GS12 a): das Diagramm eines Auftrags — die Spuren `pedalC` … `pedalB` am Frame 0 (gerundet, −1 … 1), wo sie fehlen
/// die Stellung der Tafel. Ohne Pedale (`hatPedale` falsch) immer das der Tafel.
[[nodiscard]] Pedale diagrammAus(const ZupfSpiel& spiel, const ToneJob& auftrag);
/// Die Werte der Saite in ihrer Stellung: die Saite der Taste aus den Kurven, sonst aus den Kurven ihrer weissen Taste, die
/// Laenge und der Zupfort um 2^(−Pedal / 12) (PD4 a), der Stegpunkt der weissen Taste.
[[nodiscard]] std::optional<Tastensaite> tastensaiteAus(const ZupfSpiel& spiel, const Harfensaite& saite);
/// Die Saiten und Stellungen, die nicht die Saite ihrer Taste sind (PD4 a: an der Harfe 58), von der tiefsten Saite an.
[[nodiscard]] std::vector<Harfensaite> pedalstellungen(const ZupfSpiel& spiel);

/// Die Kurven der Saiten je Taste aus einer Funktion der Saite (die Vorgaben bauen so ihre Kurven, Belegkraft und
/// Herkunft wie angegeben); Tasten ohne Saite bekommen keinen Stuetzpunkt.
void setzeSaitenJeTaste(ZupfSpiel& spiel, const std::function<std::optional<Tastensaite>(int)>& saite, EvidenceLevel belegkraft,
                        const std::string& herkunft);

/// Was eine Note braucht, ausser dem Steg.
struct ZupfNote
{
    std::vector<SchleifenSaite> saiten;
    Zupfangabe zupf;
    double stossImpuls = 0.0;  ///< der Tastenstoss bei dieser Stufe, N s
    int stegTaste = -1;   ///< der Stegpunkt der Saite(n) im Koerper
    std::string fehler;   ///< leer = gut; sonst warum die Note still bleibt
};

/// Die Note `note` bei Stufe `stufe` (dB): Saite und Bund aus der Note (−1 = ohne Angabe), gehalten `halten` Frames, dann
/// gedaempft (siehe Kopf). Die Stufe darf zwischen ganzen dB liegen (34k-8d-5: Up mit *Up level*); ganzzahlig wie bisher.
[[nodiscard]] ZupfNote zupfNote(const ZupfSpiel& spiel, int note, int saite, double stufe, long long halten, double rate);
/// Dasselbe an der Harfe unter dem Diagramm `diagramm` statt dem der Tafel (GS-5-2).
[[nodiscard]] ZupfNote zupfNote(const ZupfSpiel& spiel, int note, int saite, double stufe, long long halten, double rate,
                                const Pedale& diagramm);

/// 34k-8c (ZG3 b): der Weg der Hand einer Kette — die erste Note des Auftrags und die gebundenen danach (bis zur ersten neu
/// angeschlagenen; jede auf der Saite der ersten oder ohne Angabe), die Spuren `bend` (Cent) und `vibrato` (Tiefe in Cent) mit
/// *Slide time* und Vibrato des Spiels; Zeit ab dem Beginn der ersten Note, im Takt des Auftrags. `glieder` sagt, wie viele Noten
/// die Kette hat. `std::nullopt`, wenn sich nichts bewegt (eine Note, keine Spuren mit Punkten) oder das Spiel keinen Saitensatz
/// hat; `fehler`, wenn eine gebundene Note auf einer anderen Saite liegt.
struct KettenWeg
{
    HandPath weg;
    std::size_t glieder = 1;
};
[[nodiscard]] std::optional<KettenWeg> kettenWeg(const ZupfSpiel& spiel, const ToneJob& auftrag, std::string& fehler);
/// Wie viele Noten die Kette am Anfang des Auftrags hat (die erste und die gebundenen danach).
[[nodiscard]] std::size_t kettenGlieder(const ToneJob& auftrag);

/// 34k-8c: gibt den gezupften Saiten der Note (`note.saiten`, der Chor der Note an Gitarre, Laute, Oud) ihren `Lagelauf` auf
/// dem Weg, das Filter am Anfang des Wegs und den Daempfer des Notenendes an der Lage, die der Weg am Ende `halten` erreicht.
/// Falsch mit `note.fehler`, wenn eine Saite keinen gueltigen Lauf hat.
bool setzeLagelauf(const ZupfSpiel& spiel, ZupfNote& note, int taste, int saite, const HandPath& weg, long long halten, double rate);

/// 34k-8d (ZG7 a): die Punkte der Hand bei *Palm mute* an einer Saite — die Auflage `palmMuteVon` … `palmMuteBis` in drei
/// gleiche Teile, je ein Punkt in der Mitte, auf ganze Takte der Schleife gerundet mit c₀ = √(T / m) (wenigstens 1), je ein
/// Drittel von ρ = Mute²; fallen zwei auf denselben Takt, tragen sie zusammen.
[[nodiscard]] std::vector<Ringpunkt> palmMutePunkte(const ZupfSpiel& spiel, const umlauf::Saitenwerte& saite);

/// 34k-8d-3 (ZG8 a, ZG9 a): die Hoehe der Saite ueber dem Bund `bund` (Halbtoene vom Sattel) einer leeren Saite `leer`,
/// gegriffen bei `von` (0 = leer): leer eine Gerade vom Sattel (`saitenlageSattel`) durch die Hoehe an `saitenlageBei` bis zum
/// Steg; gegriffen die Gerade von der Bundebene am Bund `von` zur selben Hoehe am Steg (Pruefstand S234 `hoehe`). m; 0 ohne
/// Saitensatz oder Saitenlage.
[[nodiscard]] double hoeheUeberBund(const ZupfSpiel& spiel, int leer, double bund, double von);

/// Eine mitschwingende Saite: ohne Zupf und ohne Daempfer (NF1 a), an ihrem Stegpunkt.
struct FreieSaite
{
    SchleifenSaite saite;  ///< `gezupft` falsch, `punkt` setzt der Kern
    int stegTaste = -1;
};

/// Die mitschwingenden Saiten zur Note (siehe Kopf), von der tiefsten an; eine Saite ohne passenden Eintrag der Tafel
/// faellt weg. Ohne `mitFilter` bleiben die Umlauf-Filter leer (fuer den Nachklang).
/// `capo`: an Gitarre, Laute, Oud klingen die leeren Saiten so viele Buende hoeher (34k-7e; `capoAus`).
[[nodiscard]] std::vector<FreieSaite> freieSaiten(const ZupfSpiel& spiel, int note, int saite, bool mitFilter = true, int capo = 0);
/// Dasselbe an der Harfe unter dem Diagramm `diagramm` statt dem der Tafel (GS-5-2).
[[nodiscard]] std::vector<FreieSaite> freieSaiten(const ZupfSpiel& spiel, int note, int saite, bool mitFilter, int capo,
                                                  const Pedale& diagramm);

/// Das Capo aus der Note: der Bund zaehlt ab dem Capo (`KettenNote::bund`, ZK2 a), die Lage ab dem Sattel — der Unterschied
/// ist das Capo. 0 ohne Bund, ohne Saitensatz oder wenn es nicht passt.
[[nodiscard]] int capoAus(const ZupfSpiel& spiel, const ChainNote& note);

/// Wie lange eine frei schwingende Saite bis −60 dB klingt, s: ihr Verlust je Umlauf am Grundton mal dem Betrag der
/// Reflexion am Steg (z₀ Y − 1) / (z₀ Y + 1) mit der Admittanz senkrecht an ihrem Punkt; 0 ohne Grundton.
[[nodiscard]] double freiBisStille(const FreieSaite& saite, const Bridge& steg, const Bridge::Point& punkt);

// --- mehrere Noten in einer Schleife (BZ1 a; Bezug der Tests fuer die Linearitaet, GZ3 a) ---
/// Eine Note eines Clips.
struct ClipNote
{
    int note = 60;
    int saite = -1;
    int stufe = 0;
    long long beginn = 0;  ///< Frames
    long long ende = 0;    ///< Frames
};

/// Der Auftrag an die Schleife zu einem Clip: jede Saite einmal — die gezupften (mit der Laenge ihrer Note; zwei Noten auf
/// einer Saite muessen dieselbe Laenge haben) und die freien Saiten aller Noten, soweit sie nicht gezupft werden — und je Note
/// ein Eintrag in `zupfe` je Saite ihres Chors, in der Reihenfolge der Noten (`noteVonZupf`). Saiten gelten als dieselbe, wenn
/// sie am selben Stegpunkt haengen (Harfe: die weisse und ihre schwarze Taste sind dann zwei). Mit `daempfen` daempft ZN1 a jede
/// gezupfte Saite nach ihrer letzten Note, sonst keine. Ohne Tastenstoss. `steg` muss den Auftrag ueberleben.
struct ZupfClip
{
    Schleifenauftrag auftrag;
    std::vector<int> tasten;                ///< je Stegpunkt
    std::vector<std::size_t> noteVonZupf;   ///< je Eintrag in `auftrag.zupfe`
    std::string fehler;
};
[[nodiscard]] ZupfClip baueZupfClip(const ZupfSpiel& spiel, const Bridge& steg, const std::vector<ClipNote>& noten, bool daempfen);
/// Der Clip gerechnet: die Kraft je Stegpunkt, `frames` Werte, ohne den Bezug des Ausgangs.
[[nodiscard]] Schleifenkraft rechneZupfClip(const ZupfClip& clip, std::size_t frames);

// --- Register des Cembalos (S304) ---
/// Die Namen der Schalter-Spuren (RG1 a, RG2 a): die Register, die Koppel und der Lautenzug.
inline constexpr std::string_view kRegisterNamen[] = {"eightBack", "eightFront", "fourFoot", "coupler", "buffStop"};

/// Welche Register, ob gekoppelt ist und ob der Lautenzug liegt.
struct Registerstand
{
    bool achtHinten = true, achtVorn = false, vier = false, koppel = true, lautenzug = false;

    [[nodiscard]] bool operator==(const Registerstand&) const = default;
};
/// Der Stand eines Auftrags: die Schalter-Spuren am Frame 0 (an ab 0,5), wo sie fehlen die Werte des Spiels.
[[nodiscard]] Registerstand registerAus(const ZupfSpiel& spiel, const ToneJob& auftrag);

/// Die Saite des 4' einer Taste aus den Kurven; `std::nullopt` ohne Register oder ausserhalb des Umfangs.
[[nodiscard]] std::optional<Tastensaite> vierfussAus(const ZupfSpiel& spiel, int taste);

/// Eine Saite der Taste, deren Springer die Note hebt.
struct RegisterSaite
{
    SchleifenSaite saite;  ///< mit Daempfer; `punkt` setzt der Kern
    Zupfangabe zupf;       ///< nur mit `gezupft`
    int steg = 0;          ///< 0 der 8'-Steg, 1 der 4'-Steg
    bool gezupft = false;  ///< falsch: das Register ist aus, die Saite schwingt mit (GZ8 a)
};
/// Die Saiten zur Note (RG2 a): das untere Manual hebt *8' back* und *4'*, mit Koppel auch *8' front*; das obere nur *8' front*.
/// `hinten` ist die Note von `zupfNote` (das hintere 8'). Leer mit `fehler`, wenn eine gezupfte Saite
/// nicht geht.
[[nodiscard]] std::vector<RegisterSaite> registerSaiten(const ZupfSpiel& spiel, const ZupfNote& hinten, int taste,
                                                        const Registerstand& stand, Manual manual, std::string& fehler);

/// Die Vorgaben der fuenf Instrumente ohne gestimmte Tafel und Bezug (die setzt `InstrumentTuneTool`).
[[nodiscard]] ZupfSpiel baueVorgabeCembalo();
[[nodiscard]] ZupfSpiel baueVorgabeHarfe();
[[nodiscard]] ZupfSpiel baueVorgabeGitarre();
/// GS-4-1 a (S261): die Gitarre mit der sechsten Saite in D (`saitensatzGitarre6D`), sonst wie `baueVorgabeGitarre`
[[nodiscard]] ZupfSpiel baueVorgabeGitarre6D();
[[nodiscard]] ZupfSpiel baueVorgabeLaute();
[[nodiscard]] ZupfSpiel baueVorgabeOud();

}  // namespace lumi::kern::zupf
