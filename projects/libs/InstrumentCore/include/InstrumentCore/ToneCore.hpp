/**
 * @file Tonkern.hpp
 * @brief InstrumentCore: die eine Ton-Schnittstelle der Rechenkerne — `Tonkern`, die Auskunft je Kern und die Fabrik
 *        je Name (Instrumente_IC_Konzept.md IK2-0 a, IK2-3 a, IK2-4 a, IK2-10 a)
 *
 * Ein **Kern** ist ein Rechenverfahren (Flügel, Stab, Membran, Zunge …). Seine Art beschreibt ein `KernTyp`: die
 * Parametertafel, die Auskunft und `erzeuge`, das aus gerichteten Werten einen `Tonkern` baut — dabei rechnet der
 * Kern seine Vorbereitung einmal (`vorbereite(Spiel)` in IK2-3 a: `bereite`, und was beim Laden zu rechnen ist). Ein
 * `Tonkern` gehoert zu einem Instrument, ist danach unveraenderlich und darf von mehreren Threads zugleich rechnen; die
 * App haelt ihn als `std::shared_ptr<const Tonkern>` und merkt ihn unter dem Abdruck des Instruments.
 *
 * Die Kerne selbst stehen nicht hier, sondern in der Bibliothek `InstrumentModels` (BK1 a): je Klasse ein Adapter, der
 * ihr `Spiel` haelt und ihr `rechne<X>Ton` ruft (der Fluegel: `InstrumentModels/hammer/HammerKern.hpp`), dazu die Fabrik
 * der eingebauten Kerne (`InstrumentModels/Kerne.hpp`). Diese Bibliothek kennt keinen Kern; die Tests bauen auch eigene
 * Fabriken.
 *
 * Reines C++ ohne Qt.
 */
#pragma once

#include "InstrumentCore/ParameterTable.hpp"
#include "InstrumentCore/ToneJob.hpp"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace lumi::core_models
{

/// Ueber welche Spanne ein Kern rechnet (IC T2 a).
enum class ComputePath : int
{
    Note = 0,   ///< ein Ton je Note
    Chain = 1,  ///< ein Ton ueber mehrere gebundene Noten
    Clip = 2,   ///< die Noten eines Clips in einem Stueck (Zustand ueber die Noten)
};

/// Was die Planung ueber einen Kern wissen muss, ohne ihn zu erzeugen (ersetzt in 34d `InstrumentAuskunft::hammer`).
/// Seit 0.18.0 (34m-10e, AT3-1 a): eine Linie, die ein Kern liest — eine Spur beim Namen mit Werten zwischen `von` und `bis`,
/// linear zwischen den Punkten; ohne Punkte gilt `vorgabe` (der Kern rechnet dann Bit fuer Bit wie ohne die Spur).
struct CoreLine
{
    std::string name;     ///< wie die Spur im Auftrag heisst, etwa `breath`
    double from = 0.0;
    double to = 1.0;
    double defaultValue = 0.0;
    std::string unit;  ///< fuer die Anzeige, etwa `cent`; leer = ohne

    [[nodiscard]] bool operator==(const CoreLine&) const = default;
};

struct CoreInfo
{
    ComputePath computePath = ComputePath::Note;
    /// die Anschlagstufe gehoert zum Namen des Tons (`:a<stufe>`) — der Kern rechnet je Stufe anders
    bool velocityLevelInName = true;
    /// die Spuren, die der Kern liest (`spur::kExpression` …); der Editor zeigt genau diese (§6a)
    std::vector<std::string> lanes;
    /// die inneren Groessen, die der Kern auf Wunsch abgibt (Kontaktkraft, Moden …)
    std::vector<std::string> innerQuantities;
    /// die Vorbereitung (`erzeuge`) dauert spuerbar (Moden rechnen, stimmen) — die App rechnet sie im Hintergrund
    bool preparationExpensive = false;
    /// der Koerper liegt ausserhalb des Kerns, an der Schicht (FU1 a: die App faltet ihn — der Fluegel; Klasse 2 mit
    /// `korpusImpulsantwort`); sonst rechnet der Kern ihn selbst (Klassen 4 und 5, IK2-10 a) und der Creator zeigt
    /// keinen Kasten *Body* (CK1 a, §6a 1; 34g)
    bool bodyOnLayer = false;
    /// der Kern regt dauernd an (Wind, Bogen, Atem — SK4 a, ZV3 a): die Expression ist die Staerke der Anregung, nicht ein
    /// Pegel. Die App gibt ihm die Spuren von Muster und Clip ueber die Zeit in den Auftrag und legt die Expression nicht
    /// als Pegel hinter den Ton (34j-7; `bar` mit Bogen nennt `expression` und bleibt beim Pegel)
    bool continuousExcitation = false;
    /// Seit 0.7.0 (34k-7b, GZ5 a, GZ7 a): der Kern rechnet den Koerper am Steg in seiner Saitenschleife — er will den
    /// `Steg` im Auftrag und gibt mit `rechneAmSteg` die Kraft je Stegpunkt aus; die App faltet jede mit der Antwort des
    /// Koerpers an ihrem Stegpunkt und legt sie zusammen (die gezupfte Saite ab Rechenfassung 2)
    bool bridgeInJob = false;
    /// Seit 0.11.0 (34k-7e, RU1 a): der Kern rechnet nur bei dieser Rate (Hz); die App rechnet die Schicht samt Faltung bei ihr und
    /// setzt den Ton um (`Umsetzer.hpp`). 0 = jede Rate
    double fixedRate = 0.0;
    /// Seit 0.12.0 (34k-8b, GZ1-1 a, ZG2 a): der Kern kann einen Saitensatz spielen — eine Note ist dann eine gegriffene Saite mit
    /// Bund, Richtung und Artikulation (`KettenNote`). Welchen Satz ein Instrument traegt, sagt `KernTyp::saitensatzAus` aus seinen
    /// Werten (leer = keinen: die Harfe und das Cembalo des Kerns `pluckedString`)
    bool stringSet = false;
    /// Seit 0.15.0 (34m-8, BW1 a, BW2 a): der Kern liest die Spielweise einer geblasenen Note (`KettenNote::endgeste`,
    /// `KettenNote::growl`) — die App bietet sie dann an der Note an und gibt sie in den Auftrag
    bool blownArticulation = false;
    /// Seit 0.18.0 (34m-10e, AT3-1 a): die Linien unter `spuren` — Spuren, die der Kern linear zwischen ihren Punkten liest
    /// (etwa *Atem* und *Lippe* am Blech); alle uebrigen Spuren ausser Expression, Pitch, Vibrato und Bend sind Schalter
    std::vector<CoreLine> lines;
    /// Seit 0.20.0 (34m-10f-3): die Linie unter `linien`, die mit Stufe und Expression die Staerke bildet (am Blech `breath`,
    /// AT3-2 a) — die Planung nimmt sie fuer den Faktor des Flussgesetzes (`KernTyp::flussAus`); leer = keine
    std::string breathLine;
    /// Seit 0.21.0 (34m-10f-5, ST1 a, ST1-1 a): die Linie unter `linien`, auf die die Planung den festen Versatz der Intonation
    /// je Vorkommen legt (`KernTyp::streuungAus`; am Blech `lip`); leer = keine
    std::string spreadLine;
    /// Seit 0.26.0 (S306, HP7-3 a): die Spur, ueber die der Kern die Stellung seines Daempfers liest (0 … 1; der Fluegel
    /// `damper`) — die Planung bildet sie aus der Spur *Sustain* (`KernTyp::daempferAus`); sie steht weder unter `spuren` noch
    /// unter `linien`, damit der Editor sie nicht als eigene Spur zeigt. Leer = keine
    std::string damperLane;

    [[nodiscard]] bool operator==(const CoreInfo&) const = default;
};

/// Seit 0.12.0 (34k-8b, ZG2 a): der Saitensatz eines Instruments, wie sein Kern ihn spielt. Die App nimmt ihn fuer die Planung (Tabs,
/// Griffbilder, Saitenwahl, Strum) und fuehrt ihn nicht ein zweites Mal: die Stimmung haengt im Kern an Zug, gestimmten Tafeln und
/// Stegpunkten.
struct CoreStringSet
{
    /// je Saite der Ton der leeren Saite (MIDI) in der Reihenfolge des Kerns — die Stelle ist `KettenNote::saite`; ein Chor ist eine
    /// Saite. Leer = kein Saitensatz
    std::vector<int> openStrings;
    double scaleLength = 0.0;  ///< die schwingende Laenge vom Sattel zum Steg in m
    int frets = 0;       ///< so weit greift die Hand (Halbtoene ueber der leeren Saite; bei `bundlos` dieselbe Spanne ohne Buende)
    bool fretless = false; ///< ohne Buende: ein Slide gleitet stetig

    [[nodiscard]] bool isStringSet() const { return !openStrings.empty(); }
    [[nodiscard]] bool operator==(const CoreStringSet&) const = default;
};

/// Seit 0.16.0 (34m-9, NT1 a): eine Taste, die ein Instrument spielt, wie sein Kern sie nennt. Die App weist die uebrigen
/// Tasten in Creator und Editor als stumm aus (Skizze S273, Konzept §6a).
struct PlayableKey
{
    int note = 0;
    int naturalTone = 0;  ///< 0 = keiner genannt; n > 0: die Taste spielt den n-ten Naturton (das Alphorn, LR4 a)

    [[nodiscard]] bool operator==(const PlayableKey&) const = default;
};

/// Eine innere Groesse beim Rechnen (IK2-3 a: „auf Wunsch als Daten, alles Messen am Ausgang in Messung“).
struct InnerQuantity
{
    std::string name;
    std::string unit;
    std::vector<double> values;
};

/// Die inneren Groessen, die ein Aufrufer haben will, und was der Kern dazu liefert.
struct InnerQuantities
{
    std::vector<std::string> requested;
    std::vector<InnerQuantity> result;
};

/// Was ein Kern an einem Stegpunkt ausgibt (34k-7b, GZ5 a).
struct BridgeForce
{
    /// die Taste des Stegpunkts (`Steg::Punkt::taste`); −1 = kein Stegpunkt: `kraft` ist der fertige Ton (die Vorgabe von
    /// `rechneAmSteg` fuer Kerne ohne `stegImAuftrag`)
    int key = -1;
    /// je Frame die Kraft senkrecht zur Decke (`Tonauftrag::frames` Werte), im Massstab des Kerns — die App bringt den Ton
    /// nach der Faltung mit dem Bezug des Kerns auf seinen Pegel
    std::vector<float> force;
    /// auf welchem Steg (`Steg::Punkt::steg`, S304): 0 der Hauptsteg, 1 der 4'-Steg des Cembalos
    int bridge = 0;
};

/// Eine laufende Rechnung am Steg (NK1 a, seit 0.11.0): jeder Aufruf gibt die naechsten Frames.
class BridgeCalculation
{
public:
    virtual ~BridgeCalculation() = default;
    /// Die naechsten `frames` Werte je Stegpunkt, in derselben Reihenfolge wie `Tonkern::rechneAmSteg`.
    virtual void advance(Frames frames, std::vector<BridgeForce>& forces) = 0;
};

/// Ein Kern, vorbereitet fuer ein Instrument.
class ToneCore
{
public:
    virtual ~ToneCore() = default;

    /// So lange klingt der Ton nach dem Ende der letzten Note, in Frames, hoechstens `hoechstens`.
    [[nodiscard]] virtual Frames tail(const ToneJob& job, Frames maximum) const = 0;

    /// Den Ton rechnen: `ton` hat danach `auftrag.frames` Werte Mono (Spitze um 0,5 bei der Bezugsnote und Stufe 0,
    /// `normiere`). Mit `innere` die gewuenschten inneren Groessen dazu, soweit der Kern sie kennt.
    virtual void compute(const ToneJob& job, std::vector<float>& tone, InnerQuantities* innerQuantities = nullptr) const = 0;

    /// Seit 0.7.0 (34k-7b): die Kraft je Stegpunkt, an dem der Ton den Koerper anregt — die gespielte Saite und die
    /// mitschwingenden, je eine `Stegkraft`. Die Vorgabe ruft `rechne` und gibt den fertigen Ton als eine Kraft ohne
    /// Stegpunkt (Taste −1) zurueck; ein Kern mit `stegImAuftrag` ueberschreibt sie.
    virtual void computeAtBridge(const ToneJob& job, std::vector<BridgeForce>& forces, InnerQuantities* innerQuantities = nullptr) const;

    /// Seit 0.11.0 (34k-7e, NK1 a): dieselbe Rechnung in Stuecken, zusammen Bit fuer Bit wie `rechneAmSteg` (`auftrag.frames` zaehlt
    /// nicht). Die Vorgabe ist `nullptr`: der Kern rechnet nur am Stueck.
    [[nodiscard]] virtual std::unique_ptr<BridgeCalculation> beginAtBridge(const ToneJob& job) const;
};

/// Seit 0.19.0 (34m-10f-1): der Luftfluss eines geblasenen Tons in l/s — Taste, Anschlagstufe in dB (≤ 0, wie
/// `Tonauftrag::stufe`) und der Faktor der Spuren zu dieser Zeit (Expression × Atem, 0 … 1). Eine Taste, die das Instrument
/// nicht spielt, gibt 0. Die Planung fuehrt damit die Lunge (AZ1 a, LV1 a). Seit 0.20.0 (34m-10f-3, FS1 a, FS1-1 a) dazu der
/// Massstab der Dynamik des Musters (> 0, 1 = die Stufen sind die gespielte Dynamik; 0,5 = sie sind auf die Haelfte
/// gestaucht): das Gesetz liest den Pegel des Tons durch ihn geteilt gegen die gemessene Dynamik des Instruments.
using FlowLaw = std::function<double(int note, double velocityLevelDb, double factor, double scaleFactor)>;

/// Seit 0.21.0 (34m-10f-5, ST1 a, ST1-1 a): die Streuung der Intonation eines Instruments — je Taste die Standardabweichung
/// in Cent des festen Versatzes, den die Planung je Vorkommen einer Note aus ihrer Saat zieht und auf die Linie
/// `KernAuskunft::streuLinie` legt. Eine Taste, die das Instrument nicht spielt, gibt 0.
using SpreadLaw = std::function<double(int note)>;

/// Seit 0.26.0 (S306, HP7-3 a): so viele Stufen zaehlt die Stellung eines Daempfers — 0 liegt ganz an, diese ist frei.
inline constexpr int kDamperSteps = 16;
/// … und wie lange (s bis −60 dB) eine Taste auf einer Stufe klingt; 0 = die Taste hat keinen Daempfer. Die Planung liest
/// damit, wie weit ein Verlauf des Pedals noch zu hoeren ist.
using DamperLaw = std::function<double(int note, int velocityLevel)>;

/// Seit 0.27.0 (31i-8, LT2 a): was die Saiten einer Taste dem Koerper an Last geben — ihre Wellenimpedanz N·√(T·µ) in kg/s.
struct StringLoad
{
    int key = 0;
    double impedance = 0.0;

    [[nodiscard]] bool operator==(const StringLoad&) const = default;
};

/// Die Art eines Kerns.
struct CoreType
{
    ParameterTable table;
    CoreInfo info;
    /// baut den Kern aus Werten, die schon nach der Tafel gerichtet sind (`richteWerte` ohne Fehler)
    std::function<std::shared_ptr<const ToneCore>(const Values& values)> create;
    /// Seit 0.12.0 (34k-8b, ZG2 a): der Saitensatz aus gerichteten Werten; Pflicht, wenn `auskunft.saitensatz`, sonst leer
    std::function<CoreStringSet(const Values& values)> stringSetFrom;
    /// Seit 0.15.0 (34m-8, Skizze S271): die Namen der Stufen einer ganzzahligen Schalter-Spur aus den Werten eines Instruments
    /// (Stufe 0, 1, … — etwa `mute`: `open`, dann die Art je Daempfer); leer = ohne Namen (die Zahl wird gezeigt). Freiwillig
    std::function<std::vector<std::string>(const Values& values, std::string_view lane)> stepNames;
    /// Seit 0.16.0 (34m-9, NT1 a): die Tasten, die das Instrument mit diesen Werten spielt, aufsteigend; leer (oder keine
    /// Funktion) = jede Taste des Umfangs (`tastenumfang`). Freiwillig. Gelesen ueber `spielbareTasten`
    std::function<std::vector<PlayableKey>(const Values& values)> playableKeysFrom;
    /// Seit 0.17.0 (34m-10d-1, SA1 a): rechnet das Instrument mit diesen Werten Zufall (Schwankung, Geraeusch), sodass jedes
    /// Vorkommen einer Note anders klingt? Dann plant die App seine Toene je Vorkommen und gibt jedem eine Saat
    /// (`Tonauftrag::saat`). Leer (keine Funktion) oder false = nein. Freiwillig
    std::function<bool(const Values& values)> randomPerOccurrenceFrom;
    /// Seit 0.19.0 (34m-10f-1): das Flussgesetz des Instruments mit diesen (gerichteten) Werten; ein leeres Gesetz (oder keine
    /// Funktion) = das Instrument atmet nicht (keine Lunge). Freiwillig; billig — ohne `erzeuge`
    std::function<FlowLaw(const Values& values)> flowLawFrom;
    /// Seit 0.21.0 (34m-10f-5, ST1 a): die Streuung der Intonation des Instruments mit diesen (gerichteten) Werten; ein leeres
    /// Gesetz (oder keine Funktion) = keine Streuung. Wirkt nur mit `KernAuskunft::streuLinie`. Freiwillig; billig — ohne
    /// `erzeuge`
    std::function<SpreadLaw(const Values& values)> spreadLawFrom;
    /// Seit 0.26.0 (S306, HP7-3 a): der Daempfer des Instruments mit diesen (gerichteten) Werten; ein leeres Gesetz (oder keine
    /// Funktion) = keiner. Wirkt nur mit `KernAuskunft::daempferSpur`. Freiwillig; billig — ohne `erzeuge`
    std::function<DamperLaw(const Values& values)> damperLawFrom;
    /// Seit 0.24.0 (34m-10h-4, XB2 a): warum ein einstellbarer Wert an diesem Instrument nichts bewirkt (Englisch, kurz — etwa
    /// `no valves`); leer (oder keine Funktion) = er wirkt. Freiwillig
    std::function<std::string(const Values& values, std::string_view value)> withoutEffect;
    /// S304 (RG1 a): liest ein Instrument mit diesen Werten die Spur `spur` der Auskunft? (etwa die Register nur das Cembalo); keine
    /// Funktion = jede. Freiwillig
    std::function<bool(const Values& values, std::string_view lane)> readsLane;
    /// Seit 0.27.0 (31i-8, LT2 a): die Last der Saiten je Taste mit diesen (gerichteten) Werten. Nennt ein Kern sie, faltet die App
    /// seinen Ton mit dem bespannten Koerper (`koerper::bespanne`) und gibt ihm diesen als `Tonauftrag::steg`: der Kern rechnet
    /// daraus, wie der Koerper die Saite bremst. Keine Funktion = der Koerper bleibt, wie er in der Datei steht. Freiwillig; billig
    std::function<std::vector<StringLoad>(const Values& values)> stringLoadFrom;
};

/// Seit 0.16.0 (NT1 a): die spielbaren Tasten eines Instruments — die des Kerns (`spielbareTastenAus`), auf den Umfang
/// (`tastenumfang`) begrenzt und aufsteigend, sonst jede Taste des Umfangs mit Naturton 0.
[[nodiscard]] std::vector<PlayableKey> playableKeys(const CoreType& type, const Values& values);

/// Seit 0.16.0 (NT1 a): die spielbare Taste, die der Mitte des Umfangs am naechsten liegt (bei Gleichstand die tiefere);
/// bei lueckenlosem Umfang die Mitte selbst (abgerundet) wie `bezugsProbe`. −1, wenn keine Taste spielbar ist.
[[nodiscard]] int middlePlayableKey(const CoreType& type, const Values& values);

/// Die Kerne je Name.
class Factory
{
public:
    /// Nimmt einen Typ auf; zurueck kommt, was nicht stimmt (Name leer oder doppelt, Tafel fehlerhaft, kein
    /// `erzeuge`; seit 0.12.0 ein Saitensatz in der Auskunft ohne `saitensatzAus` oder umgekehrt) — dann wird er nicht
    /// aufgenommen.
    std::vector<std::string> registerType(CoreType type);

    /// Der Typ mit diesem Namen, oder `nullptr`.
    [[nodiscard]] const CoreType* type(std::string_view name) const;
    /// Die Namen in der Reihenfolge der Aufnahme.
    [[nodiscard]] std::vector<std::string> names() const;

    /// Richtet `werte` nach der Tafel und baut den Kern. `nullptr`, wenn der Name unbekannt ist oder die Werte
    /// Fehler haben; dann steht in `fehler`, was.
    [[nodiscard]] std::shared_ptr<const ToneCore> create(std::string_view name, Values values,
                                                         std::vector<std::string>* errors = nullptr) const;

private:
    std::vector<CoreType> m_types;
};

/// Diese Spitze hat der Ton an der Bezugsnote bei Stufe 0 (IC `normiere`; der Pegel stimmt LumiViz nach LUFS).
inline constexpr double kNormPeak = 0.5;

/// Der Bezug des Ausgangs (IK2-10 a, IC `normiere` je Klasse — hier einmal): setzt den Wert `bezugName` (Zahl) zuerst
/// auf 1, rechnet `probe` und setzt ihn auf rohe Spitze / `kNormSpitze`; die rohe Spitze ist die Spitze des Tons mal dem
/// Bezug, mit dem er gerechnet wurde. `runden` Mal (zwei, wenn Teile des Klangs am Bezug haengen, wie die Rauschanteile
/// der Membran). Ein stummer Ton gibt 1. Bei Fehlern (Kern unbekannt, Werte falsch) 0 und `fehler`.
[[nodiscard]] double normalize(const Factory& factory, std::string_view core, Values values, std::string_view referenceName,
                              const ToneJob& probe, int rounds = 1, std::vector<std::string>* errors = nullptr);

/// Die Probe des Bezugs (IC `normiere`: „Ton an der Mitte bei Stufe 0“, J10): die mittlere Note des Tastenumfangs
/// (abgerundet), gleichstufig zu A4 = 440 Hz, Stufe 0, eine Sekunde gehalten und gerechnet bei 48 kHz.
[[nodiscard]] ToneJob referenceProbe(const ParameterTable& table);
/// Dasselbe an der Mitte des Umfangs des Instruments (`tastenumfang`, KS1 a; IC normiert an der Mitte des Instruments).
[[nodiscard]] ToneJob referenceProbe(const ParameterTable& table, const Values& values);

/// Seit 0.16.0 (NT1 a): dieselbe Probe an der mittleren spielbaren Taste (`mittlereSpielbareTaste`) — gleich wie
/// `bezugsProbe(tafel, werte)`, solange der Kern keine Luecken nennt.
[[nodiscard]] ToneJob referenceProbe(const CoreType& type, const Values& values);

/// Der Bezug nach der Tafel des Kerns (`bezugWert`, `bezugRunden`, `bezugsProbe` an der mittleren spielbaren Taste). 0 und
/// `fehler`, wenn der Kern unbekannt ist oder keinen Bezug traegt.
[[nodiscard]] double normalizeByTable(const Factory& factory, std::string_view core, const Values& values, std::vector<std::string>* errors = nullptr);

}  // namespace lumi::kern
