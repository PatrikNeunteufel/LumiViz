/**
 * @file AufnahmeUhr.hpp
 * @brief Loop: eine Aufnahme an der Wiedergabe — wo ein aufgenommener Abtastwert in der Uhr
 *        der Wiedergabe liegt, die Latenz, der Take und der Loop, der dazu spielt
 *        (docs/audio/Loop_Konzept.md §4p, Stufe 15k-1; Entscheide Patrik WV10 a, WV10-1 a,
 *        WR1 a, Skizze SK15k-1 a)
 *
 * **Die Uhr.** Waehrend aufgenommen wird, liest die Engine bei jedem Block eine Uhr der
 * Wiedergabe (`IAudioEngine::setRecordClock`) — beim Loop die Stelle des Klangerzeugers.
 * Aus den Marken folgt ein **Versatz**: Abtastwert k der Aufnahme kam an, als die Uhr bei
 * k + Versatz stand (der Median ueber alle Bloecke: das Ruckeln der Bloecke faellt heraus).
 *
 * **Die Latenz.** Was die Uhr gerade spielt, hoert man spaeter, und was man singt, kommt
 * spaeter an — beides zusammen ist die Latenz L in Abtastwerten. Gespielt wurde zu
 * Abtastwert k also die Stelle k + Versatz − L. Gemessen wird sie mit derselben Uhr:
 * `KlickGeber` spielt Klicks an bekannten Stellen, `messeLatenz` findet sie in der Aufnahme.
 * Was die Uhr an festem Abstand zum Hoeren hat, steckt so mit in L — der Wert gilt fuer
 * jeden Generator im Mixer der Engine, also auch fuer den Loop.
 *
 * Die Uhr haengt nicht an Wave-Clips: Noten nutzen sie spaeter (Live-Loop-Modus, WV10 a).
 * Kein Qt-Widget.
 */
#pragma once

#include "audio/IAudioEngine.hpp"
#include "loop/Loop.hpp"

#include <QString>

#include <atomic>
#include <cstdint>
#include <optional>
#include <vector>

namespace lumi::loop
{

/// Der Versatz der Aufnahme gegen die Uhr: der Median von Uhr − aufgenommen ueber die
/// Marken, an denen die Uhr seit der vorigen weiterlief (vorher steht sie still). Leer =
/// keine solche Marke.
[[nodiscard]] std::optional<std::int64_t> clockOffset(const std::vector<IAudioEngine::RecordClockMark>& markers);

// --- die Latenz messen (*Measure latency*, SK15k-1 a B) ------------------------------

/// So viele Klicks, in diesem Abstand, der erste nach diesem Vorlauf (von Claude gesetzt).
inline constexpr int kLatencyClicks = 5;
inline constexpr double kClickDistanceS = 0.5;
inline constexpr double kClickPreRollS = 0.3;
/// Bis so weit hinter einem Klick wird er in der Aufnahme gesucht.
inline constexpr double kMaxLatencyS = 0.4;
/// So lang ist ein Klick: ein abklingender Ton von 1 kHz.
inline constexpr double kClickS = 0.01;

/// Wo die Klicks in der Uhr des `KlickGeber` liegen, in Abtastwerten.
[[nodiscard]] std::vector<std::int64_t> clickPositions(int rate);
/// So lang laeuft eine Messung: bis nach dem letzten Klick Zeit fuer die Latenz bleibt.
[[nodiscard]] std::int64_t measurementFrames(int rate);
/// Der Wert eines Klicks `i` Abtastwerte nach seinem Anfang; 0 danach.
[[nodiscard]] float clickValue(std::int64_t i, int rate);

/// Spielt die Klicks einer Messung — ein Generator im Mixer der Engine. Seine Stelle ist
/// die Uhr der Messung.
class ClickProvider final : public IAudioGenerator
{
public:
    explicit ClickProvider(int rate);
    void render(float* out, int frames) override;
    /// Die Uhr: so viele Abtastwerte sind gerechnet.
    [[nodiscard]] std::int64_t clock() const { return m_position.load(); }
    /// Alle Klicks gespielt und Zeit fuer ihre Latenz vergangen?
    [[nodiscard]] bool done() const { return clock() >= measurementFrames(m_rate); }
    [[nodiscard]] int rate() const { return m_rate; }

private:
    int m_rate;
    std::vector<std::int64_t> m_clicks;
    std::atomic<std::int64_t> m_position{0};
};

/// Was eine Messung fand.
struct LatencyMeasurement
{
    std::optional<double> ms;  ///< der Median der gefundenen Klicks; leer = zu wenige gefunden
    double spreadMs = 0.0;   ///< groesste minus kleinste
    int found = 0;
    int expected = 0;
};

/// Die Klicks `klicks` (Stellen in der Uhr) in der Aufnahme `stereo` suchen, die mit
/// `versatz` an der Uhr liegt: je Klick der erste Abtastwert, der die Haelfte der Spitze in
/// seinem Fenster (bis `kLatenzHoechstensS`) erreicht — nur, wenn die Spitze deutlich ueber
/// dem Rauschen vor dem ersten Klick liegt. Gefunden sein muessen mindestens drei.
[[nodiscard]] LatencyMeasurement measureLatency(const std::vector<float>& stereo, std::int64_t offset,
                                        const std::vector<std::int64_t>& clicks, int rate);

/// Die gemerkte Latenz fuer dieses Paar aus Eingang und Ausgang (Namen der Geraete), in ms;
/// leer = noch keine.
[[nodiscard]] std::optional<double> rememberedLatencyMs(const QString& input, const QString& output);
void rememberLatencyMs(const QString& input, const QString& output, double ms);

// --- der Take ------------------------------------------------------------------------

/// Aus der Aufnahme `stereo` (mit `versatz` an der Uhr, Latenz `latenz`) das Stueck, das zur
/// Wiedergabe von `vonUhr` bis `bisUhr` gehoert. Was vor dem Beginn der Aufnahme laege, ist
/// still — so bleibt der Take an seinem Platz.
[[nodiscard]] std::vector<float> cutTake(const std::vector<float>& stereo, std::int64_t offset,
                                              std::int64_t latency, std::int64_t fromClock, std::int64_t toClock);

// --- der Loop, der zur Aufnahme spielt -------------------------------------------------

/// So lang wird ein Take hoechstens (von Claude gesetzt).
inline constexpr double kTakeMaxSeconds = 600.0;

/// *Play while recording* (Entscheide Patrik MH1 a, MH2 a, S169): was waehrend des Takes zu
/// hoeren ist. Ohne Kopfhoerer hoert das Mikrofon die Lautsprecher — dann nichts. Die Werte
/// stehen so in den Einstellungen (`loop/recordPlayWhile`).
enum class Monitor
{
    LoopAndClick = 0,  ///< *Loop and click*: einzaehlen, der Take sitzt im Takt (Kopfhoerer)
    ClickOnly = 1,      ///< *Click only*: einzaehlen, nur der Klick spielt weiter (Kopfhoerer)
    Free = 2,          ///< *Nothing — record right away*: wie ein Sample, nichts spielt (MH2 a)
};

/// Was aufgenommen wird (SK15k-1 a A).
struct WaveRecordingPlan
{
    int startBar = 0;   ///< *Starts at bar*: hier beginnt der Take (0 = der erste Takt)
    int countIn = 1;  ///< *Count-in* in Takten, 0 … 2
    int bars = 0;       ///< *Length* in Takten; 0 = bis *Stop*
    Monitor monitor = Monitor::Free;  ///< *Play while recording* (Vorgabe MH2 a)

    [[nodiscard]] bool operator==(const WaveRecordingPlan&) const = default;
};

/// Der Loop, den der Spieler zur Aufnahme spielt, und wo darin gespielt und aufgenommen wird.
struct RecordingVersion
{
    Loop loop;
    int playbackBar = 0;   ///< hier beginnt die Wiedergabe (mit dem Einzaehlen)
    int recordingBar = 0;  ///< hier beginnt der Take
};

/// Die Fassung zum Aufnehmen: reicht das Einzaehlen vor Takt 0, ruecken alle Clips um so viele
/// Takte nach hinten; dazu ein Kanal mit dem Klick (`kit:hat_closed` auf jedem Schlag, die
/// Eins lauter) — beim Einzaehlen und waehrend der Aufnahme. Bei *Loop and click* bis zum
/// Ende des Takes, bei *Length* „bis Stop“ bis zum Ende des Loops. Bei *Click only* endet der
/// Loop am Aufnahmetakt (`schneideAb`), und der Klick reicht bis zum Ende des Takes — bei „bis
/// Stop“ bis `kTakeHoechstensSekunden`, damit der Spieler nicht an den Anfang zurueckspringt.
/// `Mithoeren::Frei` spielt keine Fassung (das Fenster nimmt dann wie ein Sample auf).
[[nodiscard]] RecordingVersion recordingVersion(const Loop& loop, const WaveRecordingPlan& plan);

/// Der Loop endet am Takt `takt`: Clips ab dort fallen weg, eine Wiederholung, die ueber ihn
/// reicht, spielt eine auf die Takte davor gekuerzte Kopie ihres Musters (`<Name> (count-in)`,
/// mit Effekten und Kurve des Clips, nicht eingefroren). Danach `richte`.
void cutFrom(Loop& loop, int bar);

/// Ein Takt in Abtastwerten bei `rate` (wie der Rechenkern ihn rechnet).
[[nodiscard]] double barFrames(const Loop& loop, int rate);

// --- die Leuchte (Entscheid Patrik LD1 a, S169) ----------------------------------------

/// Was die Leuchte im Fenster zeigt: auf jedem Schlag kurz an, auf der Eins hell.
enum class IndicatorLight
{
    Off,
    Beat,
    One,
};
/// So lang leuchtet sie je Schlag, in Sekunden (von Claude gesetzt).
inline constexpr double kIndicatorLightS = 0.12;
/// Die Leuchte an der Stelle `stelle` (Abtastwerte ab dem Anfang von Takt 0, bei `rate`):
/// Schlaege und Takte nach Tempo und Taktart von `loop`. Vor 0: aus.
[[nodiscard]] IndicatorLight indicatorLightAt(std::int64_t position, const Loop& loop, int rate);

/// Eine Uhr, die nur blockweise weiterzaehlt (die Aufnahme alle 25 ms, der Spieler je Puffer),
/// zwischen den Bloecken nach der vergangenen Zeit fortgeschrieben — sonst ruckelte die Leuchte
/// um einen Block. Hoechstens `kVorausS` ueber den letzten Stand hinaus.
class SmoothClock
{
public:
    static constexpr double kAheadS = 0.05;
    /// Den rohen Stand `roh` zur Zeit `ms` lesen; die Zeit merkt sie nur, wenn er sich aendert.
    void read(std::int64_t raw, std::int64_t ms);
    /// Die Stelle zur Zeit `ms` bei `rate`; vor dem ersten Lesen 0.
    [[nodiscard]] std::int64_t now(std::int64_t ms, int rate) const;
    void forget() { m_raw = -1; }

private:
    std::int64_t m_raw = -1;
    std::int64_t m_ms = 0;
};

}  // namespace lumi::loop
