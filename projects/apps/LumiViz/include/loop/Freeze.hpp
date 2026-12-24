/**
 * @file Freeze.hpp
 * @brief Loop: Freeze — der Fingerabdruck eines Clips und die Klangfassung
 *        (docs/audio/Spielweisen_Konzept.md §4.3/§4.4, Stufe 30d; Entscheide F1 a,
 *        F3 a, WX5 a, FZ1 a)
 *
 * Eine eingefrorene Wellenform heisst wie der Fingerabdruck ihres Clips: aendert
 * sich etwas, das in den Clip eingeht, entsteht ein neuer Name — ueberschrieben
 * wird nie, und ein Undo findet die alte Datei wieder (F1 a). In den Abdruck geht:
 * der Clip mit seinem Muster, seinen Effekten und seiner Kurve, Tempo, Swing und
 * Raster des Loops — von einer Tempo-Spur nur der Ausschnitt, den der Clip mit allen
 * Wiederholungen hoert, auf seinen Anfang verschoben, mit einem nachklingenden Echo bis ueber
 * den Nachklang (SPT-4, TP1-4 a) —, die Rate, je Klang sein Inhalt (das Instrument mit seinen
 * Sample-Dateien und Zeichnungen, die Klangdatei) und die **Klangfassung** des
 * Programms. Jeder Verweis auf eine Datei geht ueber ihren **Inhalt** ein, nicht
 * ueber Ort oder Zeit (FZ2 a) — so passt ein Abdruck auch auf einem anderen
 * Rechner und nach einem Auschecken; der Inhalts-Hash einer Datei wird zu Ort,
 * Groesse und Aenderungszeit gemerkt und nur bei einer Aenderung neu gelesen. Nicht hinein
 * gehen, was live bleibt — Fader und Schalter des Kanals, die Lautstaerke des
 * Loops, der Limiter (F3 a, WX5 a) —, und was nicht klingt: Tags, Namen von Kanal
 * und Muster, die Stelle des Clips im Loop, seine Marke `frozen` (30f). Gleiche Clips
 * teilen so eine Datei.
 *
 * Die Klangfassung waechst mit jeder Aenderung am Rechenkern, die gerechnete Toene
 * aendert — sonst spielten alte Wellenformen still weiter (H3 b). Ein Test haelt
 * sie an `loop_werte.txt` fest: aendert sich diese Datei, ohne dass die Fassung
 * mitwaechst, wird er rot.
 */
#pragma once

#include "loop/Editing.hpp"
#include "loop/Loop.hpp"
#include "loop/ComputeCore.hpp"
#include "loop/Info.hpp"  // InstrumentVon (HT5 a); bringt Saiten.hpp mit

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <cstdint>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// Die Klangfassung des Programms (F1 a). Hochzaehlen, wenn sich gerechnete Toene
/// aendern (dann auch `loop_werte.txt` neu) — und `werte/klangfassung.txt` neu
/// schreiben (`LUMIVIZ_KLANGFASSUNG_SCHREIBEN=1`).
/// 2 (S153, 31d-7, P7 a): die Hammer-Saite rechnet in zwei Ebenen, die Laengskraft je Saite.
/// 3 (S154, 31d-7 B, US4 a): der Stoss je Saite (`stossLeise`, `stossLaut`).
/// 4 (S159, HU3-1 c): der Hammer nach Stulov (Masse, p, Q0, Hysterese ε, τ) statt RT-0425.
/// 5 (S160, HU4-1 a): die tiefen Bodenmoden nach Ege gedaempft.
/// 6 (S225, VB1 a): die Antwort des Bodens mit ihrem Vorlauf vor t = 0 (`kBodenVorlaufS`).
/// 7 (S295, 34m-10h-3, BH1 a): gebundene geblasene Noten (Legato, Slide, Soft tongue) klingen in einem Ton.
/// 8 (S296, XB1 a): die Expression an Blech und Zunge als Staerke der Anregung im Ton statt als Pegel dahinter; *breath* unter 1
/// auf der Stufe in dB.
/// 9 (S302, 31e-2, MS1 a): der Fluegel mit Koerper schwingt mit — je Pedalfenster ein Klang des Mitschwingens.
/// 10 (S304, MS1-4 a): ein Fenster des Mitschwingens ist hoechstens 4 s lang, die Stuecke ueberblenden 1 s.
/// 11 (S307, 31i-8, LT2 a): der Resonanzboden des Fluegels traegt die Last der Saiten und bremst sie.
inline constexpr int kSoundRevision = 11;

/// Der Fingerabdruck des Clips an `ort` fuer `rate`, als Hex (40 Zeichen); leer = den
/// Clip gibt es nicht. `saiten` wie beim Planen (`instrumentAuskunft`).
[[nodiscard]] QByteArray clipFingerprint(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// Was `clipAbdruck` rechnet, ohne die Schluessel der Klaenge: der Clip allein auf Takt 0,
/// ohne Tags und Namen (fuer Tests und zum Nachsehen). Leer = den Clip gibt es nicht.
/// Bekommt der Clip ein Steuersignal (Stufe 15l, WV5 a), stehen die genannten Kanaele mit
/// allen Clips darin, und der Clip bleibt an seinem Takt — wo er zu ihnen liegt, klingt;
/// Namen und Kennungen werden fest (eigener Kanal 1, die genannten 2 …). Die Toene der Saiten stammen aus dem ganzen
/// Loop (FZ8 a, `clipFassung` mit `saiten`): wo eine Saite im Loop abgedaempft wird, geht ueber die Namen mit ein.
[[nodiscard]] std::optional<Loop> fingerprintVersion(const Loop& loop, ClipPlace place, const InstrumentLookup& strings);

// --- die Dateien (Stufe 30e; Entscheide F5 a, FZ3 a) ---------------------------------
//
// Je Abdruck eine WAV mit 32-bit float im Ordner `frozen` des Benutzerbereichs, mit dem
// Abdruck als Namen. Ein Speicher, kein Werk: jederzeit neu zu rechnen, nicht in der
// Datensicherung. Ist die Grenze erreicht, gehen die am laengsten nicht gespielten — die
// Aenderungszeit einer Datei ist ihr letzter Gebrauch (`holeFrozen` setzt sie). Nur Dateien,
// die wie ein Abdruck heissen (40 Hex-Zeichen, `.wav`), gehoeren dazu.

/// Was in den Settings fuer die Grenze einstellbar ist (FZ3 a): 0,25 bis 256 GB, Vorgabe 2 GB.
inline constexpr int kFrozenDefaultMb = 2048;
inline constexpr int kFrozenMinMb = 256;
inline constexpr int kFrozenMaxMb = 256 * 1024;

/// Der Ordner `frozen` im Benutzerbereich; leer = keiner.
[[nodiscard]] QString frozenFolder();
/// Nur fuer Tests: ein Wegwerf-Ordner statt des Benutzerbereichs; leer = wieder der echte.
void setFrozenFolderForTests(const QString& folder);
/// Die Datei zum Abdruck (ob es sie gibt oder nicht); leer = kein Ordner oder kein Abdruck.
[[nodiscard]] QString frozenFile(const QByteArray& fingerprint);
/// Eine Wellenform ablegen (32-bit float), danach gilt die Grenze. false = nicht geschrieben.
bool storeFrozen(const QByteArray& fingerprint, const std::vector<float>& stereo, int rate);
/// Die Wellenform zum Abdruck lesen — sie zaehlt dann als gerade gespielt. Leer = keine da,
/// oder sie hat eine andere Rate.
[[nodiscard]] std::optional<std::vector<float>> holeFrozen(const QByteArray& fingerprint, int rate);

/// Was `legeFrozenDaten` tat.
enum class FrozenStoreResult : int
{
    Stored,     ///< die Datei liegt jetzt unter dem Abdruck
    AlreadyThere,    ///< eine lesbare lag schon da — sie bleibt (FP3 a)
    Invalid,  ///< kein Abdruck, keine lesbare WAV oder eine andere Rate — nichts geschrieben
};
/// Eine fertige Wellenform als Bytes einer WAV ablegen (Publish, Stufe 30i, FP3 a): nur eine,
/// die sich lesen laesst und `rate` traegt; eine vorhandene Datei bleibt. Danach gilt die Grenze.
[[nodiscard]] FrozenStoreResult storeFrozenData(const QByteArray& fingerprint, const QByteArray& wav, int rate);

struct FrozenStatus
{
    int files = 0;
    qint64 bytes = 0;
};
[[nodiscard]] FrozenStatus frozenStatus();
/// Alle eingefrorenen Wellenformen loeschen; zurueck die Zahl der geloeschten.
int clearFrozen();
/// Die Grenze halten: die am laengsten nicht gespielten gehen, bis alles darunter liegt —
/// auch die zuletzt gelegte, wenn sie allein darueber liegt. Ohne Angabe die aus den Settings.
void enforceFrozenLimit();
void enforceFrozenLimit(qint64 limitBytes);
/// Die Grenze aus den Settings (`loop/frozenMB`), ohne Eintrag die Vorgabe; geklemmt.
[[nodiscard]] int rememberedFrozenLimitMb();
/// Merken (geklemmt; die Vorgabe wird nicht eingetragen) und gleich halten.
void rememberFrozenLimitMb(int mb);

// --- abspielen (Stufe 30f; Entscheide F3 a, FV1 a, FV2 a) ------------------------------

/// Welche Clips jetzt ihre Wellenform spielen: jeder mit Marke `frozen`, dessen **jetziger**
/// Abdruck als Datei vorliegt (FV2 a) — ob er dem gespeicherten gleicht oder nicht; die
/// Datei zaehlt dann als gerade gebraucht. Die anderen spielen live. Ein Abdruck, der sich
/// nicht lesen liess (`vergissFrozen`), zaehlt nicht mehr, bis er neu abgelegt wird.
[[nodiscard]] Frozen frozenOf(const Loop& loop, int rate, const InstrumentLookup& strings);
/// Waechst, sobald eine Wellenform abgelegt, vergessen oder geraeumt wird (Stufe 30g): wer
/// eingefrorene Clips spielt, plant dann neu — `eingefrorenVon` kann anders antworten, auch
/// wenn sich der Loop nicht geaendert hat. Von jedem Thread aus.
[[nodiscard]] std::uint64_t frozenRevision();
/// Eine Wellenform, die sich nicht lesen liess: die Datei geht (ein Speicher, kein Werk —
/// F5 a), und bis `legeFrozen` sie neu ablegt, spielt ihr Clip live. Von jedem Thread aus.
void forgetFrozen(const QByteArray& fingerprint);
/// Fehlt unter `klaenge` (je Name einer) eine eingefrorene Wellenform aus `namen` — liess
/// sie sich nicht laden? Dann ist neu zu planen: `eingefrorenVon` nennt ihren Clip nicht mehr.
[[nodiscard]] bool frozenMissing(const QStringList& names, const Sounds& sounds);

// --- bedienen (Stufe 30g; Entscheide F2 a, F5 a, FV2 a, FZ4 a) -------------------------

/// Wie ein Clip zu Freeze steht. Das Rechnen („computing…“) weiss nur, wer den Auftrag haelt.
enum class FrozenState
{
    Off,        ///< keine Marke: live
    Frozen,     ///< die Wellenform zum jetzigen Abdruck liegt vor
    Changed, ///< seit dem Einfrieren veraendert — der jetzige Abdruck ist nicht der gespeicherte („frozen · changed“), live
    Missing,      ///< unveraendert, aber die Datei fehlt (geraeumt, unlesbar, noch nie gerechnet) — neu zu rechnen (F5 a)
};

[[nodiscard]] FrozenState frozenState(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// Die Marken der Clips an `orte` auf ihren jetzigen Abdruck setzen (*Freeze clip*, FZ4 a).
/// Zurueck die Clips, deren Wellenform dazu fehlt — sie sind zu rechnen.
std::vector<ClipPlace> setFrozenMarkers(Loop& loop, const std::vector<ClipPlace>& places, int rate, const InstrumentLookup& strings);
/// Beim Speichern (F2 a): die Marken aller eingefrorenen Clips auf ihren jetzigen Abdruck.
/// Zurueck die Clips, deren Wellenform dazu fehlt.
std::vector<ClipPlace> refreshFrozenMarkers(Loop& loop, int rate, const InstrumentLookup& strings);
/// Die Marken der Clips an `orte` wegnehmen (*Unfreeze clip*); die Dateien bleiben im Speicher.
void removeFrozenMarkers(Loop& loop, const std::vector<ClipPlace>& places);
/// Die eingefrorenen Clips, deren Datei fehlt, obwohl sie unveraendert sind (`FrozenZustand::Fehlt`).
[[nodiscard]] std::vector<ClipPlace> missingFrozen(const Loop& loop, int rate, const InstrumentLookup& strings);

// --- messen (Stufe 30h; Entscheide F4 a, FZ5 a bis FZ7 a) ------------------------------

/// Die Rechenzeit eines Clips (FZ6 a): die Summe der gemessenen Zeiten seiner Klaenge aus dem
/// Tonspeicher, in ms — die Arbeit auf einem Kern. Leer = den Clip gibt es nicht, oder einer
/// seiner Klaenge liegt nicht (mehr) im Speicher. Laedt und rechnet nichts.
[[nodiscard]] std::optional<double> clipComputeTimeMs(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// FZ9 a (S259): die Rechenzeit eines Clips fuer die Sanduhr — gemessen, sobald jeder seiner Klaenge eine Zeit hat; vorher
/// geschaetzt: die gemessenen und je fehlenden Klang ihr Mittel.
struct ClipComputeTime
{
    double ms = 0.0;
    bool estimated = false;
};
/// Leer = den Clip gibt es nicht, oder noch keiner seiner Klaenge ist gemessen. Laedt und rechnet nichts.
[[nodiscard]] std::optional<ClipComputeTime> clipComputeTime(const Loop& loop, ClipPlace place, int rate, const InstrumentLookup& strings);

/// Welche Zahl die Sanduhr zeigt (FZ6 a mit Zusatz, FZ7 a).
enum class FreezeHintKind
{
    Work,  ///< *computing work*: die Summe (Vorgabe)
    Waiting,  ///< *waiting time*: die Summe geteilt durch die Threads, die rechnen
};

/// Die Schwelle in den Settings (FZ5 a D): 0,1 bis 60 s, Vorgabe 1 s.
inline constexpr double kFreezeHintDefaultS = 1.0;
inline constexpr double kFreezeHintMinS = 0.1;
inline constexpr double kFreezeHintMaxS = 60.0;

[[nodiscard]] double rememberedFreezeHintS();  ///< `loop/freezeHintS`, geklemmt
void rememberFreezeHintS(double seconds);       ///< geklemmt; die Vorgabe wird nicht eingetragen
[[nodiscard]] FreezeHintKind rememberedFreezeHintKind();  ///< `loop/freezeHintWaiting`
void rememberFreezeHintKind(FreezeHintKind art);

}  // namespace lumi::loop
