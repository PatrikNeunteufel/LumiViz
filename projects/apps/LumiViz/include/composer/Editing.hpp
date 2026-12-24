/**
 * @file Bearbeiten.hpp
 * @brief Composer: Clips einer Komposition verschieben, an den Kanten ziehen,
 *        loeschen (docs/ui/Composer_Konzept.md §6, Stufe C3a)
 *
 * Reine Operationen auf dem Modell — kein Widget, kein GL. Jede haelt die
 * Regel „Clips eines Kanals ueberlappen nicht" ein; was geschieht, wenn der
 * gezogene Clip auf einen Nachbarn trifft, bestimmt `Stoss` (Entscheid Patrik
 * S95): anhalten, den Nachbarn kuerzen oder die Nachbarn schieben.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Composition.hpp"

#include <cstdint>

namespace lumi::composer
{

/// Was geschieht, wenn der gezogene Clip auf einen Nachbarn im selben Kanal trifft.
enum class Collision : int
{
    Hold = 0,    ///< der gezogene Clip haelt am Nachbarn an (ohne Taste)
    Shorten = 1,   ///< der gezogene Clip gewinnt, der Nachbar wird gekuerzt (Ctrl)
    Move = 2,  ///< die Nachbarn ruecken mit, ihre Laenge bleibt (Ctrl+Shift)
};

/// Kuerzer wird kein Clip gezogen; ein Nachbar, der beim Kuerzen darunter
/// fiele, verschwindet.
inline constexpr std::int64_t kMinClipMs = 100;

/// Den Clip auf `neuerStartMs` verschieben; seine Laenge und Kurve bleiben.
/// Liefert den Platz des Clips im Kanal danach (er kann sich aendern), -1 =
/// es gibt den Clip nicht.
int moveClip(Composition& composition, int channel, int clip, std::int64_t newStartMs,
                   Collision impulse = Collision::Hold);

/// Wie `verschiebeClip`, und der Clip wechselt dabei in den Kanal `nachKanal`
/// — nur in einen seiner Art (Bild zu Bild, Ton zu Ton). Liefert seinen Platz
/// im Zielkanal, -1 = Clip oder Zielkanal gibt es nicht oder er ist von der
/// anderen Art — dann bleibt alles, wie es war.
int shiftClip(Composition& composition, int fromChannel, int clip, int toChannel,
                 std::int64_t newStartMs, Collision impulse = Collision::Hold);

/// Die linke (`links` = true) oder rechte Kante des Clips auf `zeitMs` ziehen.
/// Die Blenden bleiben an ihren Kanten, die Stuecke an ihrem Anteil; alle
/// behalten ihre eingestellte Weite. Ton-Clip: die linke Kante aendert den
/// Einsatz im Song (was bleibt, ist an derselben Stelle zu hoeren), und der
/// Clip reicht nie ueber Anfang oder Schluss des Songs hinaus. Liefert den
/// Platz des Clips danach, -1 = gibt es nicht.
int dragEdge(Composition& composition, int channel, int clip, bool left, std::int64_t timeMs,
               Collision impulse = Collision::Hold);

/// Den Clip entfernen. false = es gibt ihn nicht.
bool deleteClip(Composition& composition, int channel, int clip);

// --- Neues hinein (C3b) -------------------------------------------------------

/// Laenge eines hineingezogenen Clips, wenn nichts im Weg ist.
inline constexpr std::int64_t kNewClipMs = 20000;

/// Einen neuen Clip mit vollem Pegel in den Kanal legen. Mit `Stoss::Halten`
/// passt er sich der Luecke an, in die er faellt: er reicht hoechstens bis zum
/// naechsten Clip; faellt er auf einen Clip, landet er in der naechsten Luecke.
/// Kuerzen und Schieben wie beim Verschieben. Liefert seinen Platz, -1 = den
/// Kanal gibt es nicht (oder er ist kein Visual-Kanal).
int insertClip(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t durationMs = kNewClipMs, Collision impulse = Collision::Hold);

/// Einen Song als Ton-Clip in einen Audio-Kanal legen (C5): so lang wie der
/// Song (`songMs`; 0 = unbekannt, dann `kNeuerClipMs`), Einsatz am Anfang des
/// Songs, voller Pegel. Am Nachbarn wie `fuegeClipEin`. Liefert seinen Platz,
/// -1 = den Kanal gibt es nicht (oder er ist kein Audio-Kanal).
int insertSong(Composition& composition, int channel, const QString& file, std::int64_t startMs,
                 std::int64_t songMs, Collision impulse = Collision::Hold);

/// Die Kopie eines Clips in den Kanal legen (Kopieren / Einfuegen, S98): mit
/// allem, was er traegt — Laenge, Pegelkurve, Mischart, Einsatz im Song —, sein
/// **Anfang** bei `startMs`. Anders als ein neuer Clip passt er sich keiner
/// Luecke an: mit `Stoss::Halten` landet er in der naechsten Luecke, in die er
/// ganz passt. `art` ist die Art des Clips (Bild oder Ton); er geht nur in
/// einen Kanal dieser Art. Liefert seinen Platz, -1 = den Kanal gibt es nicht
/// oder er ist von der anderen Art.
int insertCopy(Composition& composition, int channel, ChannelKind art, const Clip& templateValue,
                  std::int64_t startMs, Collision impulse = Collision::Hold);

/// Einen leeren Kanal anhaengen; ohne Namen heisst ein Visual-Kanal „CH<n>",
/// ein Audio-Kanal „A<n>", je mit der kleinsten freien Nummer. Liefert seinen
/// Platz.
int insertChannel(Composition& composition, const QString& name = {}, ChannelKind art = ChannelKind::Visual);

/// Den Kanal samt seinen Clips entfernen. false = es gibt ihn nicht.
bool deleteChannel(Composition& composition, int channel);

/// Den Kanal `von` an den Platz `nach` legen; die Kanaele dazwischen ruecken
/// um einen Platz (S100, Entscheid Patrik V1 a). Die Reihenfolge ist die
/// Mischreihenfolge der Bild-Kanaele (unten zuerst) — das Verschieben eines
/// Bild-Kanals aendert also das Bild. false = einen der Plaetze gibt es nicht,
/// oder es ist derselbe.
bool moveChannel(Composition& composition, int from, int to);
/// Wo der Kanal `kanal` nach `verschiebeKanal(von, nach)` liegt.
[[nodiscard]] int slotAfterMove(int channel, int from, int to);

/// Die Kanaele nach ihrer Art ordnen (S100, Entscheid Patrik S1 a): erst alle
/// Bild-Kanaele, dann alle Audio-Kanaele (`bildZuerst`) oder umgekehrt.
/// Innerhalb jeder Art bleibt die Reihenfolge — der Stapel der Bild-Kanaele
/// und damit das Bild aendern sich nicht. Liefert je altem Platz den neuen;
/// leer = die Kanaele lagen schon so.
std::vector<int> sortByKind(Composition& composition, bool visualFirst);
/// Liegen die Kanaele schon so?
[[nodiscard]] bool isSortedByKind(const Composition& composition, bool visualFirst);

/// Eine neue, leere Komposition: ein Kanal „CH1", das Ende folgt den Clips.
[[nodiscard]] Composition newComposition();

/// Start und Ende eines Clips aendern. Blenden und Stuecke behalten ihre
/// eingestellten Werte.
void setLimits(VisualClip& clip, std::int64_t startMs, std::int64_t endMs);

// --- Ein- und Ausblenden (C4) -------------------------------------------------

/// Ein- und Ausblendung eines Clips: Laenge, Form und — bei Bézier — Anfasser.
struct Fades
{
    std::int64_t fadeInMs = 0;  ///< 0 = keine Einblendung
    std::int64_t fadeOutMs = 0;
    CurveShape fadeInShape = CurveShape::Linear;
    CurveShape fadeOutShape = CurveShape::Linear;
    BezierHandles fadeInBezier = kDefaultBezier;
    BezierHandles fadeOutBezier = kDefaultBezier;
};

/// Die Blenden des Clips lesen — die eingestellten Dauern, nicht die
/// gestauchten. false = eine Blende traegt eine Form mit eigenen Punkten (aus
/// dem Curve Editor oder einem Preset) — dann bietet die Zeitachse keine
/// Griffe fuer Form und Anfasser an.
[[nodiscard]] bool readFades(const VisualClip& clip, Fades& fades);

/// Beide Blenden des Clips setzen, je mit einer einfachen Form. Die Dauern
/// gelten wie eingestellt, auch wenn sie zusammen laenger sind als der Clip
/// (gestaucht wird beim Rechnen). Stuecke und Grundpegel bleiben.
void setFades(VisualClip& clip, const Fades& fades);

/// Den sichtbaren Stand festschreiben (Entscheid Patrik S96): jedes
/// gestauchte Teil bekommt als eingestellten Wert, was es gerade einnimmt —
/// Dauer bzw. Weite, ein Stueck auch seine Lage. Teile, die nicht gestaucht
/// sind, bleiben. Gedacht fuer den Augenblick, bevor ein gestauchtes Teil von
/// Hand geaendert wird: danach bewegt sich nur, was angefasst wird.
void bakeLength(VisualClip& clip);

// --- Teile der Pegelkurve (C4 Teil 2) -----------------------------------------

enum class PartKind : int
{
    None = 0,
    In = 1,     ///< die Einblendung
    Off = 2,     ///< die Ausblendung
    Segment = 3,  ///< ein Stueck mitten im Clip
};

/// Ein Teil der Pegelkurve eines Clips — das, woran der Curve Editor haengt.
struct Part
{
    PartKind art = PartKind::None;
    int piece = -1;  ///< nur bei `Stueck`: sein Platz in `VisualClip::stuecke`

    [[nodiscard]] bool operator==(const Part& o) const { return art == o.art && piece == o.piece; }
};

/// Gibt es das Teil am Clip — eine Blende mit Dauer bzw. das Stueck?
[[nodiscard]] bool hasPart(const VisualClip& clip, Part part);
/// Das Teil, das an der Stelle `zeitImClipMs` liegt (nach der jetzigen
/// Verteilung); `Keins` = dort gilt nur der Grundpegel.
[[nodiscard]] Part partAt(const VisualClip& clip, std::int64_t timeInClipMs);
/// Wo das Teil gerade liegt; ein leerer Bereich, wenn es das Teil nicht gibt.
[[nodiscard]] Area rangeOf(const VisualClip& clip, Part part);

/// Weite eines neuen Stuecks, wenn der Clip lang genug ist.
inline constexpr std::int64_t kNewSegmentMs = 2000;

/// Ein Stueck (eine weiche Delle) mit der Mitte bei `mitteMs` in den Clip
/// legen; seine Weite ist `kNeuesStueckMs`, hoechstens ein Viertel des Clips.
/// Liefert seinen Platz in `stuecke`.
int insertSegment(VisualClip& clip, std::int64_t centerMs);
/// Das Stueck entfernen. false = es gibt es nicht.
bool deleteSegment(VisualClip& clip, int piece);

/// Schmaler wird kein Stueck gezogen.
inline constexpr std::int64_t kMinSegmentMs = 100;

/// Der Platz, den ein Stueck einnehmen darf, ohne ein anderes Teil zu
/// beruehren: vom Ende des Teils davor bis zum Anfang des Teils dahinter (nach
/// der jetzigen Verteilung; ohne Nachbarn die Kanten des Clips).
[[nodiscard]] Area clearanceOf(const VisualClip& clip, int piece);

/// Das Stueck mit seiner Mitte auf `mitteMs` schieben (Griff auf der
/// Zeitachse). Zuerst wird der sichtbare Stand festgeschrieben; dann haelt das
/// Stueck an seinen Nachbarn an — wie ein Clip am Nachbarn —, es wird also nie
/// durch das Schieben gestaucht. false = es gibt es nicht.
bool moveSegment(VisualClip& clip, int piece, std::int64_t centerMs);

/// Die Weite des Stuecks setzen, seine Mitte bleibt. Zuerst wird der sichtbare
/// Stand festgeschrieben; breiter als bis an die Nachbarn wird es nicht.
bool setSegmentExtent(VisualClip& clip, int piece, std::int64_t extentMs);

/// Name der Kurvenform fuer die Oberflaeche (englisch, wie die App).
[[nodiscard]] const char* curveShapeName(CurveShape form);

/// Sind zwei Kompositionen gleich (Kanaele, Clips, Kurven, Laenge, Raster)?
[[nodiscard]] bool same(const Composition& a, const Composition& b);

}  // namespace lumi::composer
