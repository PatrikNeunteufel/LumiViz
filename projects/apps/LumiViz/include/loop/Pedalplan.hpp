/**
 * @file Pedalplan.hpp
 * @brief Loop: wie lange Sustain und Sostenuto eine Note halten
 *        (docs/audio/Spielweisen_Konzept.md, Stufe 28b; Entscheide Patrik S140:
 *        SK5 a, SK6 a, SF7 a)
 *
 * Die Pedale verlaengern eine Note ueber ihr Ende hinaus — so wird ihr Ton
 * laenger gehalten und klingt erst danach aus. Gerechnet wird je **Vorkommen**
 * einer Note in einem Clip, denn wie lange sie haelt, haengt an der Stelle im
 * Clip (SK5 a):
 *
 * - Die Spur wird wie das Muster gelesen, Durchlauf fuer Durchlauf. Vor dem
 *   ersten Punkt eines Durchlaufs ist das Pedal oben — an der Naht haelt es nur,
 *   wenn die Spur dort einen Punkt traegt, der gedrueckt ist.
 * - Am letzten Ende des Clips gilt das Pedal als losgelassen.
 * - Eine Synth-Schicht liest beide Pedale als Schalter (SK6 a): ab
 *   `kPedalSchwelle` gedrueckt. An einem Instrument, dessen Kern den Daempfer
 *   rechnet (`InstrumentAuskunft::daempfer`, die Hammer-Saite), ist Sustain seit
 *   S306 stufenlos (HP7-3 a): steht es unter einer klingenden Note dazwischen,
 *   traegt der Ton den Verlauf des Daempfers (`daempferVerlauf`). Sostenuto
 *   schaltet ueberall.
 * - **Sustain** haelt eine Note, deren Ende bei gedruecktem Pedal liegt, bis es
 *   losgelassen wird. **Sostenuto** haelt nur die Noten, die beim Treten schon
 *   angeschlagen und noch nicht zu Ende sind (eine im selben Moment
 *   angeschlagene zaehlt mit), bis es losgelassen wird.
 * - Schlaegt dieselbe Tonhoehe im Clip neu an, endet der gehaltene Ton dort
 *   (von Claude gesetzt: eine Taste hat eine Saite — der neue Anschlag nimmt den
 *   gehaltenen Ton ab, wie im Rechenkern derselbe Ton sich selbst abschneidet).
 *
 * Seit GS-5-5 (GS14 a): an der Harfe haelt *Let ring* eine Note bis zum naechsten
 * Zupf derselben Saite (unter dem Diagramm der Pedal-Spuren, dieselbe Regel wie
 * der Kern) oder bis zum Wechsel ihres Pedals (`harfeKlingtBis`).
 *
 * Ein Muster ohne Punkte auf den Pedalen bleibt, wie es war: seine Toene
 * heissen wie bis Stufe 27 (`tonKlang` mit `notenMs`). Kein Qt-Widget, keine
 * Audio-Engine.
 */
#pragma once

#include "loop/Auskunft.hpp"
#include "loop/Loop.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace lumi::loop
{

/// Ab hier gilt ein Pedal an einer Synth-Schicht als gedrueckt (SK6 a).
inline constexpr double kPedalSchwelle = 0.5;

/// Traegt das Muster einen Punkt auf Sustain oder Sostenuto?
[[nodiscard]] bool hatPedal(const Muster& muster);

/// Bis wohin die Note `note` in der Wiederholung `runde` eines Clips mit
/// `wiederholungen` Wiederholungen klingt, in Schritten ab dem Anfang des Clips:
/// ihr Ende — oder spaeter, wenn ein Pedal sie haelt. Nie hinter dem Ende des
/// Clips, nie hinter dem naechsten Anschlag derselben Tonhoehe darin.
[[nodiscard]] double gehaltenBis(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note);

/// 31e-2 (UF8 a): die Strecken eines Clips mit `wiederholungen` Wiederholungen, in denen das Sustain-Pedal getreten ist —
/// [von, bis) in Schritten ab dem Anfang des Clips, wie `gehaltenBis` es liest (vor dem ersten Punkt oben, am Ende des
/// Clips losgelassen). Ohne Spur leer.
[[nodiscard]] std::vector<std::pair<double, double>> sustainGetreten(const Loop& loop, const Muster& muster, int wiederholungen);

/// S306 (HP7-4 a): eine Strecke [von, bis) des Clips in Schritten, in der das Sustain-Pedal auf einer Stufe des Daempfers
/// steht (1 … `kern::kDaempferStufen`, diese = ganz getreten).
struct SustainStrecke
{
    double von = 0.0;
    double bis = 0.0;
    int stufe = 0;

    [[nodiscard]] bool operator==(const SustainStrecke&) const = default;
};
/// Die Strecken mit einer Stufe ueber 0, an jedem Wechsel der Stufe geteilt; eine Rampe wechselt, wo sie eine halbe Stufe
/// kreuzt. Eine Spur, die nur zwischen 0 und 1 springt, gibt die Strecken aus `sustainGetreten`.
[[nodiscard]] std::vector<SustainStrecke> sustainStufen(const Loop& loop, const Muster& muster, int wiederholungen);
/// S306 (HP7-3 a): der Verlauf des Daempfers ueber den Ton dieses Vorkommens — der erste Punkt am Loslassen der Taste (das
/// Ende der Note oder was Sostenuto haelt), dann jeder Wechsel der Stufe, in ms ab dem Anschlag, Werte Stufe /
/// `kern::kDaempferStufen`; Stufe 0 am naechsten Anschlag derselben Tonhoehe und am Ende des Clips. Nur so weit, wie die Taste
/// noch klingt (`DaempferAuskunft::gesetz`, −60 dB). Leer, wenn der Daempfer dort nur ganz an oder ganz frei steht — dann haelt
/// das Pedal wie bisher (`gehaltenMs`) —, die Taste keinen hat oder das Muster kein Sustain.
[[nodiscard]] std::vector<SchalterPunkt> daempferVerlauf(const Loop& loop, const Muster& muster, int wiederholungen, int runde,
                                                         std::size_t note, const DaempferAuskunft& daempfer, int startTakt = 0);

/// Die Dauer der Note in Millisekunden, gerundet, an ihrer Stelle `anschlag` im Clip (SPT-3):
/// ohne Tempo-Spur genau `Loop::notenMs`.
[[nodiscard]] int notenMsAn(const ZeitImClip& zeit, const Note& note, double anschlag);

/// 34m-10f-2 (AZ1 a): die Dauer `dauerMs` des Vorkommens `runde` der Note nach den Atemzeichen des Musters
/// (`Zeitspuren::atem`, `schritte` = Laenge des Musters in Schritten): klingt die Note bis in den Atem vor einem Zeichen, das
/// nach ihrem Anschlag liegt (in dieser oder der naechsten Wiederholung), endet sie um seine Dauer vor ihm, hoechstens auf
/// `kAtemNoteMinMs` gekuerzt; nie laenger als `dauerMs`. Ohne Atemzeichen genau `dauerMs`.
[[nodiscard]] int atemMs(const ZeitImClip& zeit, const Muster& muster, double schritte, int runde, const Note& note, int dauerMs);
/// … mit der Dauer der Note (`notenMsAn`): die Dauer ohne Pedal, wie sie jede Planung nimmt.
[[nodiscard]] int notenMsMitAtem(const ZeitImClip& zeit, const Muster& muster, double schritte, int runde, const Note& note);

/// Wie lange der Ton dieses Vorkommens gehalten wird, in Millisekunden: ohne
/// Pedal die Dauer der Note (`notenMsAn`), sonst die Zeit vom Anschlag bis `gehaltenBis`.
/// `startTakt` ist der Anfang des Clips im Arrangement — mit der Tempo-Spur haengt die Zeit
/// an der Stelle (SPT-3, TP1-5 a); ohne Spur wirkt er nicht. Gilt fuer alle Funktionen hier
/// mit `startTakt`.
[[nodiscard]] int gehaltenMs(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                             int startTakt = 0);

/// Rechnet das Muster seine Toene je Vorkommen (Pedal, Pitch, Vibrato oder seit GS-5-1 ein
/// Schalter tragen Punkte)? Sonst heissen sie wie bis Stufe 27, je Tonhoehe und Dauer einer.
[[nodiscard]] bool spieltJeVorkommen(const Muster& muster);

/// Die Werte der Schalter am Anfang der Note `note` (GS-5-1, GS12 a): je Schalter-Spur des Musters,
/// deren Name `schalter` nennt und die Punkte traegt, der Wert der Stufe dort (`stufeBei`), in den
/// Bereich des Schalters gelegt, ganzzahlig gerundet, wo er es ist. Vor dem ersten Punkt kein Wert —
/// dort gilt die Vorgabe des Instruments. Gelesen im Muster, also in jedem Durchlauf gleich.
/// Geordnet wie `richteKernSpuren`; ohne Spuren leer.
[[nodiscard]] std::vector<KernSpurWert> schalterAmAnschlag(const Muster& muster, std::size_t note,
                                                           const std::vector<KernSchalter>& schalter);

/// Hat ein Instrument mit diesen Schaltern zwei Manuale (S304, 31g, RG2 a: das Cembalo mit seiner Koppel)? Dann traegt die
/// Note mit `kOberesManual` das obere.
[[nodiscard]] bool hatManuale(const std::vector<KernSchalter>& schalter);
/// Zupft an der Note `note` wenigstens ein Register ihres Manuals (RG1 a: kein Register an = stumm)? Unten *8' back* und *4'*,
/// mit Koppel auch *8' front*; oben nur *8' front*. Ohne zwei Manuale immer.
[[nodiscard]] bool registerKlingt(const Muster& muster, std::size_t note, const std::vector<KernSchalter>& schalter);

/// Der Ton dieses Vorkommens eines Instruments ohne Saiten (Stufe 28c-1b): Dauer nach
/// den Pedalen (`gehaltenMs`), dazu die Spuren Pitch und Vibrato ueber ihm — in ms ab
/// dem Anschlag, ueber die Naht in die naechste Wiederholung, hinter dem Ende des Clips
/// der Wert dort. Gelesen bis zum Ende der gehaltenen Note; im Ausklang gilt der letzte
/// Wert (von Claude gesetzt). Eine Spur Pitch, die ueberall 0 ist, faellt weg — der Ton
/// heisst dann wie ohne sie. Mit `hammer` (das Instrument traegt eine Hammer-Saite,
/// `InstrumentAuskunft::hammer`) traegt er die Anschlagstufe der Note (HK2 a,
/// `anschlagStufe`); ohne bleibt sie 0.
[[nodiscard]] TonAngabe tonImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                  bool hammer = false, int startTakt = 0);
/// Wie oben mit der ganzen Auskunft (GS-5-1): Stufe nach `auskunft.stufeImNamen`, dazu die
/// Schalter am Anschlag als feste Werte der Spuren des Kerns (`schalterAmAnschlag`); seit GS-5-4 der Teilton
/// (`teiltonDerNote`).
[[nodiscard]] TonAngabe tonImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                  const InstrumentAuskunft& auskunft, int startTakt = 0);
/// Seit GS-5-4 (GS13 a): der Teilton des Tons einer Note ohne Saitenplan — 2 bei *Harmonic* an einem Kern, der das
/// Flageolett ohne Saitensatz spielt (`InstrumentAuskunft::harfe`), sonst 1.
[[nodiscard]] int teiltonDerNote(const Note& note, const InstrumentAuskunft& auskunft);
/// Wie oben, mit der Auskunft: seit GS-5-5 (GS14 a) auch an der Harfe mit einer Note *Let ring* (ihr Ende haengt an den
/// Noten danach).
[[nodiscard]] bool spieltJeVorkommen(const Muster& muster, const InstrumentAuskunft& auskunft);
/// GS-5-5 (GS14 a): das Diagramm der Harfe an `stelle` (Schritte im Muster) — je Pedal die Stufe seiner Schalter-Spur
/// (`pedalC` … `pedalB`, gerundet auf −1 … 1), vor ihrem ersten Punkt die Tafel; wie `schalterAmAnschlag`.
[[nodiscard]] std::array<int, 7> harfenDiagrammBei(const Muster& muster, double stelle, const HarfenAuskunft& harfe);
/// GS-5-5: die Saite (ihr Stammton), die die Note `note` unter dem Diagramm an ihrem Anfang zupft — mit *Harmonic* die
/// Saite eine Oktave tiefer (GS13 a); dieselbe Regel wie der Kern (`kern::zupf::gespielterStamm`). −1 ohne Note.
[[nodiscard]] int harfenSaiteDerNote(const Muster& muster, std::size_t note, const HarfenAuskunft& harfe);
/// GS-5-5 (GS14 a): bis wohin eine Note mit *Let ring* an der Harfe klingt (Schritte ab dem Anfang des Clips): bis zum
/// naechsten Anschlag derselben Saite oder zum naechsten Wechsel ihres Pedals; nach dem letzten im Clip zaehlt der
/// naechste Durchlauf (wie der Saitenplan, S-W6 a). −1 ohne *Let ring*.
[[nodiscard]] double harfeKlingtBis(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                    const HarfenAuskunft& harfe);
/// S259: dasselbe fuer alle Noten eines Clips in einem Durchgang (Index `runde · Noten + note`; −1 ohne *Let ring*) — die
/// Saite jeder Note einmal, je Saite und Pedal sortierte Listen; O(n log n) statt quadratisch.
[[nodiscard]] std::vector<double> harfeKlingtBisAlle(const Loop& loop, const Muster& muster, int wiederholungen,
                                                     const HarfenAuskunft& harfe);
/// S259: die Enden fuer `tonImClip` einmal je Clip — leer ohne Harfe; wer ueber alle Noten eines Clips laeuft (`plane`,
/// `Loop::klangNamen`), rechnet sie vorher und gibt sie mit.
[[nodiscard]] std::vector<double> harfenEndenImClip(const Loop& loop, const Muster& muster, int wiederholungen,
                                                    const InstrumentAuskunft& auskunft);
/// Wie `tonImClip` mit Auskunft, mit den Enden aus `harfenEndenImClip` desselben Clips. Seit 34m-10d-1 (SA1 a) traegt der
/// Ton eines Instruments mit Zufall je Vorkommen (`InstrumentAuskunft::zufallJeVorkommen`) die Saat aus dem Grund `grund` des
/// Clips (`saatGrundVon`), der Wiederholung und der Note (`saatImClip`).
/// Seit 34m-10f-3 (LV1 a) mit `lunge` aus `lungeImClip` desselben Clips: ein Vorkommen mit 0 bleibt stumm (`dauerMs` 0 — wer
/// plant, laesst den Ton weg), eines mit > 0 endet nach so vielen ms; `nullptr` oder leer = ohne Lunge.
/// Seit 34m-10f-5 (ST1 a) mit *Spread* am Muster und Streuung am Instrument (`InstrumentAuskunft::streuung`) der Versatz
/// `intonationImClip` dieses Vorkommens auf der Linie des Kerns: zu ihren Punkten bzw. ihrem Wert am Anschlag dazu, ohne
/// Punkte als Wert am Anschlag (Vorgabe plus Versatz), in den Grenzen der Linie.
[[nodiscard]] TonAngabe tonImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                  const InstrumentAuskunft& auskunft, const std::vector<double>& harfenEnden,
                                  int startTakt = 0, std::uint32_t grund = 0, const std::vector<int>* lunge = nullptr);
/// 34m-10h-3 (BH1 a): die Bindungen eines Musters an einem Instrument, das geblasene Noten bindet (`InstrumentAuskunft::bindet`)
/// — je Note die Nummer der vorigen, an die sie gebunden ist, sonst −1; leer, wenn das Instrument nicht bindet oder keine Note
/// *Legato*, *Slide* oder *Soft tongue* traegt. Die vorige ist die juengste Note derselben Stimme, die vor ihr anschlaegt
/// (mehrere zugleich: die naechste in der Tonhoehe) und noch keine Nachfolgerin hat. Nicht gebunden wird nach einer Pause von
/// wenigstens einem Schritt (eine kleinere Luecke ist ein gekuerztes Ende, N1 a), ueber ein Atemzeichen hinweg, nach *Fall* oder
/// *Doit* und an einer Taste, die nicht klingt; ueber die Naht einer Wiederholung nie.
[[nodiscard]] std::vector<int> bindungenImMuster(const Loop& loop, const Muster& muster, const InstrumentAuskunft& auskunft);
/// 34m-10h-4 (XB2 a): warum eine Note mit *Legato*, *Slide* oder *Soft tongue* nicht bindet — der Editor zeigt es als rotes „!".
enum class Bindungshindernis : int
{
    Keines = 0,   ///< sie bindet, oder sie will nicht binden
    KeineVorige,  ///< vor ihr schlaegt keine Note ihrer Stimme an (oder die vorige hat schon eine Nachfolgerin)
    Stumm,        ///< ihre eigene Taste klingt an diesem Instrument nicht
    VorigeStumm,  ///< die Taste der vorigen klingt nicht
    Endgeste,     ///< die vorige endet mit *Fall* oder *Doit*
    Pause,        ///< davor liegt eine Pause von wenigstens einem Schritt
    Atem,         ///< dazwischen steht ein Atemzeichen
};
struct Bindungen
{
    std::vector<int> vorige;                     ///< je Note wie `bindungenImMuster`
    std::vector<Bindungshindernis> hindernis;    ///< je Note, warum sie trotz Artikulation nicht bindet
};
/// `bindungenImMuster` mit dem Grund je Note; beide leer, wenn das Instrument nicht bindet oder keine Note binden will.
[[nodiscard]] Bindungen bindungenMitGrund(const Loop& loop, const Muster& muster, const InstrumentAuskunft& auskunft);
/// 34m-10h-3: hoechstens so lang wird ein Ton aus gebundenen Noten (s) — laengere Ketten setzen an der naechsten Note neu an
/// (ein Ton rechnet hoechstens `kTonMaxSekunden`, der Ausklang eingerechnet; von Claude gesetzt).
inline constexpr double kKetteMaxS = 26.0;
/// 34m-10h-3: die Toene eines Vorkommens an einem Instrument ohne Saiten. Ohne Bindung der Ton aus `tonImClip` (keiner ohne
/// Vorrat). Mit Bindung traegt der Kopf die Kette (`TonAngabe::verlauf`: je Glied Zeit, Taste, Art, Stufe und Growl): Dauer bis
/// zum Ende der letzten Note, Spuren ueber die ganze Kette, *Fall* und *Doit* der letzten, der Versatz der Intonation je Note
/// als Stufen auf der Linie des Kerns, die Saat des Kopfes; endet der Vorrat der Lunge in einer Note, endet die Kette dort. Ein
/// Glied hat keinen eigenen Ton — ausser an einem Instrument mit Schichten, die der Kette nicht folgen: die spielen je Note
/// (`TonTeil::Eigen`).
[[nodiscard]] std::vector<TonAngabe> toeneImClip(const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                                                 const InstrumentAuskunft& auskunft, const std::vector<double>& harfenEnden, int startTakt,
                                                 std::uint32_t grund, const std::vector<int>& lunge, const std::vector<int>& bindungen,
                                                 const LoopClip* clip = nullptr);
/// XB1 a (S296): nimmt ein Instrument die Expression im Ton (eine Schicht mit dauernder Anregung, `InstrumentAuskunft::
/// schalterUeberDieZeit`, und keine Saiten)? Dann traegt sie der Ton (`toeneImClip` mit `clip`: die Spur des Musters und die Kurve
/// am Clip, gelesen bis zum Ende der gehaltenen Note), und `plane` legt keinen Pegel mehr dahinter.
[[nodiscard]] bool expressionImTon(const InstrumentAuskunft& auskunft);
/// … und traegt dieses Muster in irgendeinem Clip eine (Spur oder Kurve)? Dann heissen seine Toene je Vorkommen.
[[nodiscard]] bool spieltExpressionImTon(const Loop& loop, const Muster& muster, const InstrumentAuskunft& auskunft);
/// 34m-10f-3 (LV1 a): die Lunge eines Clips — je Vorkommen (Index `runde · Noten + note`) −1 (klingt, wie geplant), 0
/// (stumm: kein Vorrat) oder die Zeit in ms, nach der der Vorrat leer ist und der Ton endet. Leer, wenn das Muster keine
/// Lunge an hat oder das Instrument nicht atmet (`InstrumentAuskunft::fluss`). Der Vorrat beginnt voll mit dem Clip, sinkt
/// je Note mit dem Fluss (Taste, Stufe der Note, Faktor Expression von Muster und Clip × Atem-Linie, alle 10 ms) und fuellt
/// sich vor einer Note, vor der der Spieler einatmet: an den Atemzeichen seit dem Anschlag der vorigen um ihre Menge
/// (34m-10f-8, EA1 a: Summe der Mengen × Vorrat, hoechstens voll), ohne Zeichen nach einer Luecke von wenigstens
/// `kLueckeAtemS` ganz; zwischen gebundenen Noten atmet er nicht (34m-10h-3). Noten, die sich ueberlappen, zehren je fuer sich (das Blech spielt einstimmig).
[[nodiscard]] std::vector<int> lungeImClip(const Loop& loop, const Muster& muster, const LoopClip& clip,
                                           const InstrumentAuskunft& auskunft);
/// … der Vorrat in Litern ueber die Zeit fuer die Anzeige (34m-10f-6): je Vorkommen der Vorrat am Anschlag und am Ende des
/// Tons; leer wie `lungeImClip`.
struct LungenStand
{
    double anschlagMs = 0.0;  ///< ab dem Anfang des Clips
    double endeMs = 0.0;      ///< so lange klingt der Ton (0 = stumm)
    double vorher = 0.0;      ///< Liter am Anschlag (nach dem Einatmen)
    double nachher = 0.0;     ///< Liter am Ende des Tons
    double dauerMs = 0.0;     ///< 34m-10f-4: so lange waere der Ton ohne Lunge (gehalten, mit Atemzeichen)
    bool eingeatmet = false;  ///< 34m-10f-4: vor dieser Note fuellte sich der Vorrat (die erste Note: ja)
    /// 34m-10f-8 (EA1 a): das Einatmen vor dieser Note als Rampe von `einVonMs` bis `einBisMs` (ab dem Anfang des Clips) — an
    /// Atemzeichen ueber ihre Dauer (nicht vor dem Ende der Note davor) bis zum letzten Zeichen; an einer Luecke ohne Zeichen
    /// und ohne Einatmen beide am Anschlag (ein Sprung)
    double einVonMs = 0.0;
    double einBisMs = 0.0;
};
[[nodiscard]] std::vector<LungenStand> lungenStaendeImClip(const Loop& loop, const Muster& muster, const LoopClip& clip,
                                                          const InstrumentAuskunft& auskunft);

/// 34m-10f-4 (AZ2 a, AZ3 a): was „Breathe from notes“ an einem Muster ergibt.
struct AtemVorbelegung
{
    std::vector<Atemzeichen> atem;  ///< alle Atemzeichen danach (die vorhandenen bleiben, mit ihrer Menge), gerichtet
    int anLuecken = 0;            ///< dazu an Luecken von wenigstens der Atemdauer (sie aendern keinen Ton)
    int inPhrasen = 0;            ///< dazu in Phrasen, wo der Vorrat nicht reicht
    int ohneAbhilfe = 0;          ///< Noten, die allein mehr Luft brauchen, als der volle Vorrat hat
};
/// 34m-10f-4: setzt Atemzeichen aus den Noten des Musters `muster` (beim Namen) im Loop, ohne Wirkung, wenn das Instrument nicht
/// atmet. (1) An jeder Luecke vor einer Note, die in **jedem** Vorkommen (alle Clips, alle Wiederholungen; vor der ersten Note
/// auch bis zum Ende des Clips) wenigstens `kAtemDauerVorgabeS` lang ist — so aendert das Zeichen keinen Ton. (2) Dann so lange
/// das erste Vorkommen, in dem der Vorrat leer wird, ein Zeichen braucht (AZ3 a): nach der laengsten Note, nachdem die Haelfte
/// des Vorrats verbraucht ist, bei Gleichstand der spaeteren; gibt es keine, vor der Note, die nicht mehr reicht (AZ2 a). Das
/// Zeichen steht am Anfang der folgenden Note und dauert `kAtemDauerVorgabeS`. Gerechnet mit *Lungs* an und dem Vorrat und
/// Massstab des Musters.
[[nodiscard]] AtemVorbelegung atemAusNoten(const Loop& loop, const QString& muster, const InstrumentAuskunft& auskunft);
/// 34m-10d-1 (SA1 a): der Grund der Saat eines Clips aus der Kennung seines Kanals und seinem Anfang — zwei Kanaele mit
/// demselben Muster bekommen verschiedene, derselbe Clip bei jedem Abspielen dieselbe.
[[nodiscard]] std::uint32_t saatGrund(int kennung, int startTakt);
/// … der Grund eines Clips in seinem Kanal: in der Fassung eines Clips der aus dem ganzen Loop (`LoopClip::saatImLoop`).
[[nodiscard]] std::uint32_t saatGrundVon(const Kanal& kanal, const LoopClip& clip);
/// … die Saat einer Note: aus dem Grund, der Wiederholung und der Nummer der Note; nie 0 (0 = ohne Zufall).
[[nodiscard]] std::uint32_t saatImClip(std::uint32_t grund, int runde, std::size_t note);
/// 34m-10f-5 (ST1 a, ST1-1 a): der feste Versatz der Intonation eines Vorkommens in Cent — normalverteilt mit
/// Standardabweichung `sdCent` aus einer eigenen Folge an derselben Stelle wie `saatImClip` (Box–Muller), auf 0,1 Cent
/// gerundet; 0 ohne Streuung. Zwei Kanaele mit demselben Muster ziehen so verschieden, derselbe Clip bei jedem Abspielen gleich.
[[nodiscard]] double intonationImClip(double sdCent, std::uint32_t grund, int runde, std::size_t note);
/// Die Anschlagstufe einer Note an einem Instrument mit oder ohne Hammer (HK2 a) — so
/// heisst ihr Ton, und den Rest gleicht `anschlagRest` als Pegel aus.
[[nodiscard]] int stufeDerNote(const Note& note, bool hammer);
/// Die Spuren Pitch und Vibrato ueber einen Ton legen, der mit der Note `note` dieses
/// Vorkommens anschlaegt und `ton.dauerMs` gehalten wird — wie in `tonImClip`; auch fuer
/// die Toene eines Instruments mit Saiten (Stufe 28c-2a, `toeneImKanal`).
void setzeSpuren(TonAngabe& ton, const Loop& loop, const Muster& muster, int wiederholungen, int runde, std::size_t note,
                 int startTakt = 0);
/// Die Expression ueber einen Ton eines Instruments mit Saiten legen (Stufe 28c-2b; SF6 a,
/// SF7 a, SK12 a): die Spur des Musters und die Kurve am Clip, je fuer sich, in ms ab dem
/// Anschlag — der liegt `versatzMs` hinter dem Schritt der Note (Swing, Strum). Gelesen bis
/// zum Ende des Clips, auch im Ausklang; traegt der Ton ein Ende (`endeMs`, vorher setzen),
/// bis dorthin. Hinter dem Ende des Clips gilt der Wert dort. Ein Verlauf, der ueberall 1
/// ist, faellt weg — der Ton heisst dann wie ohne ihn. Ein Instrument ohne Saiten nimmt
/// Expression im Rechenkern (Stufe 28c-1a).
void setzeAusdruck(TonAngabe& ton, const Loop& loop, const Muster& muster, const LoopClip& clip, int runde, std::size_t note,
                   double versatzMs);

}  // namespace lumi::loop
