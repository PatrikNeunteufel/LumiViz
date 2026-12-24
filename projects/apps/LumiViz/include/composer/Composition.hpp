/**
 * @file Komposition.hpp
 * @brief Composer: das Datenmodell einer Komposition und die Datei `.lvcomp`
 *        (docs/ui/Composer_Konzept.md §6, Stufe C1b)
 *
 * Eine Komposition ist eine Zeitachse in Millisekunden mit Kanaelen; in den
 * Kanaelen liegen Clips. Ein Clip im Visual-Kanal verweist auf eine
 * Preset-Datei (`.avs`, `.milk`, `.lvfx`, `.lvfx2`), einer im Audio-Kanal auf
 * einen Song (C5) — eingebettet wird nichts (Entscheid Patrik S60). Kein
 * Qt-Widget, kein GL, keine Audio-Engine: reines Modell.
 *
 * Rueckbau (Konzept §12): Teil von `include/composer` / `src/composer`.
 */
#pragma once

#include "composer/Mixer.hpp"
#include "composer/LevelShape.hpp"
#include "UI/widgets/ColorSeries.hpp"

#include <QJsonObject>
#include <QString>
#include <QStringList>

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace lumi::composer
{

/// Eine Blende am Clip: die eingestellte Dauer und die Form. Die Seite
/// (Anfang oder Ende) bestimmt die Richtung.
struct ClipFade
{
    std::int64_t durationMs = 0;  ///< eingestellt; 0 = keine Blende an dieser Seite
    LevelShape form = simpleFade();
};

/// Ein Stueck mitten im Clip: Lage und Weite wie eingestellt, dazu die Form.
struct ClipSegment
{
    double placement = 0.5;         ///< Mitte des Stuecks als Anteil der Clip-Laenge, ab Clip-Anfang
    std::int64_t extentMs = 0;  ///< eingestellt
    bool flipped = false;      ///< an der x-Achse gespiegelt: oben und unten getauscht
    LevelShape form = dip();
};

/// Ein Punkt der Pegelkurve, wie `.lvcomp` sie bis S95 trug (Feld `levels`):
/// Zeit im Clip, Pegel, Form des Abschnitts bis zum naechsten Punkt.
struct OldPoint
{
    std::int64_t timeMs = 0;
    double level = 1.0;
    CurveShape form = CurveShape::Linear;
    BezierHandles bezier = kDefaultBezier;
};

/// Grenzen des Gains eines Ton-Clips in dB (Composer_Konzept §9g, L1 a).
inline constexpr double kGainMinDb = -24.0;
inline constexpr double kGainMaxDb = 24.0;

/// Ein Clip auf der Zeitachse — EIN Typ fuer Bild und Ton (Entscheid Patrik
/// S96, C5): beide haben Start und Ende, beide dieselbe Pegelkurve mit
/// denselben Presets. Was er ist, sagt der Kanal, in dem er liegt
/// (`Kanal::art`): im Visual-Kanal eine Preset-Datei, deren Bild mit
/// `mischart` gemischt wird; im Audio-Kanal ein Song, der ab `einsatzMs`
/// spielt und dessen Pegel die Lautstaerke ist.
struct Clip
{
    QString file;  ///< Preset bzw. Song, absolut (in der Datei relativ zur `.lvcomp`, wo moeglich)
    std::int64_t startMs = 0;
    std::int64_t endMs = 0;  ///< ausschliesslich: der Clip laeuft in [start, ende)
    MixMode mixMode = MixMode::Normal;  ///< nur Bild
    /// Aus (Entscheid Patrik S126, D1 c): der Clip bleibt in der Zeitachse und
    /// laesst sich bearbeiten, spielt aber nicht — kein Ton, kein Bild, kein
    /// laufender Song, kein Ziel fuer Next / Previous; wie ein ausgeschalteter Kanal.
    bool an = true;

    // --- nur Ton ---------------------------------------------------------------
    /// Ab dieser Stelle im Song beginnt der Clip. Wird die linke Kante
    /// gezogen, wandert der Einsatz mit — der Rest bleibt, wo er zu hoeren war.
    std::int64_t onsetMs = 0;
    /// Laenge des Songs; 0 = unbekannt. Ueber sie hinaus laesst sich der Clip
    /// nicht ziehen.
    std::int64_t quellMs = 0;
    /// Verstaerkung des Tons in dB, `kGainMinDb`…`kGainMaxDb` (Entscheid
    /// Patrik S126, L1 a): getrennt von der Pegelkurve, die 0…1 bleibt. Zu
    /// hoeren ist Datei × Gain × Pegelkurve; 0 = so laut wie die Datei.
    double gainDb = 0.0;
    /// `gainDb` als Faktor auf die Amplitude (0 dB = 1).
    [[nodiscard]] double gainFactor() const;

    // --- Pegelkurve (Entscheide Patrik S96): alle Teile sind freiwillig ------
    /// Der Pegel zwischen den Teilen, 0…1. Die Blenden laufen von null bis
    /// hierher; eine Delle senkt von hier in Richtung null, ein Buckel hebt
    /// von hier in Richtung voll.
    double baseLevel = 1.0;
    ClipFade in;
    ClipFade out;
    std::vector<ClipSegment> pieces;

    [[nodiscard]] std::int64_t durationMs() const { return endMs - startMs; }
    /// Wo die Teile bei der jetzigen Clip-Laenge liegen — gestaucht, wo sie
    /// sich ueberdecken. Die eingestellten Werte bleiben, wie sie sind.
    [[nodiscard]] Distribution distribution() const;
    /// Pegel an der Stelle `zeitImClipMs` (0 = Clip-Start).
    [[nodiscard]] double levelAt(std::int64_t timeInClipMs) const;
    /// Ein- und Ausblenden mit einer einfachen Form setzen: von 0 auf den
    /// Grundpegel in `einMs`, zurueck auf 0 in den letzten `ausMs`. 0 = kein
    /// Blenden an diesem Ende. Die Stuecke bleiben.
    void setFades(std::int64_t fadeInMs, std::int64_t fadeOutMs,
                      CurveShape form = CurveShape::Linear);
    /// Laeuft der Clip durchweg auf vollem Pegel — keine Blende, kein Stueck,
    /// Grundpegel 1?
    [[nodiscard]] bool isFullLevel() const;
    /// Die Stelle im Song, die an `zeitImClipMs` zu hoeren ist (nur Ton).
    [[nodiscard]] std::int64_t songPosition(std::int64_t timeInClipMs) const { return onsetMs + timeInClipMs; }
};

/// Ist die Datei ein Loop (`.lvloop`, docs/audio/Loop_Konzept.md §4e)? Ein
/// Loop liegt als Clip im Audio-Kanal wie ein Song — aber er hat kein Ende:
/// er wiederholt sich, bis sein Clip endet. Seine `quellMs` ist deshalb immer
/// 0, und `einsatzMs` ist die Stelle in seinem ersten Durchlauf.
[[nodiscard]] bool isLoop(const QString& file);

/// Die Namen aus der Zeit, als Bild und Ton zwei Typen waren.
using VisualClip = Clip;
using AudioClip = Clip;

/// Eine alte Punktkurve in die Teile des Clips uebersetzen (ersetzt Blenden,
/// Stuecke und Grundpegel). Das Muster einer einfachen Ein- / Ausblendung wird
/// zu Blenden; jede andere Kurve zu EINEM Stueck ueber die ganze Clip-Laenge —
/// der Pegelverlauf bleibt derselbe.
void fromOldPoints(Clip& clip, std::vector<OldPoint> points);

enum class ChannelKind : int
{
    Visual = 0,
    Audio = 1,
};

/// Die Farbreihen der Kanaele (Entscheid Patrik S100, K1 b): Bild-Kanaele
/// bekommen kuehle Toene, Audio-Kanaele warme — die Art bleibt an der Farbe
/// erkennbar. `nr` zaehlt in der Reihe und laeuft um. Der Wert ist 0xRRGGBB.
/// Die Farben selbst stehen seit S128 in `UI/widgets/Farbreihen` (N1 b).
[[nodiscard]] std::int32_t seriesColor(ChannelKind art, int nr);
/// So viele Farben hat eine Reihe.
inline constexpr int kSeriesColors = ui::kSeriesColors;

struct Channel
{
    ChannelKind art = ChannelKind::Visual;
    QString name;
    bool an = true;
    /// Die Farbe der Clips, 0xRRGGBB — sie gehoert dem Kanal und steht in der
    /// Datei (S100): er behaelt sie, wenn er verschoben oder ein anderer
    /// geloescht wird. -1 = noch keine vergeben (`Komposition::vergibFarben`).
    std::int32_t color = -1;
    /// Bild- oder Ton-Clips, je nach `art`; nach Start sortiert, ueberlappungsfrei.
    std::vector<Clip> clips;
};

/// Ein Stueck der Pegelkurve der GANZEN Komposition (Entscheid Patrik S100,
/// F7 c). Wie `ClipStueck`, aber an einer festen Stelle der Zeitachse (F7-1 a):
/// aendert sich die Laenge der Komposition, bleibt es dort. Liegt seine Mitte
/// hinter dem Ende, wirkt es nicht — und bleibt gespeichert.
struct TotalSegment
{
    std::int64_t centerMs = 0;  ///< Mitte des Stuecks, ab Anfang der Komposition
    std::int64_t extentMs = 0;  ///< eingestellt
    bool flipped = false;
    LevelShape form = dip();
};

/// Die Kurven ueber die ganze Komposition (S101, Entscheid Patrik AM1: a):
/// die der Komposition selbst wirkt auf Bild UND Ton (Zeile MASTER), dazu je
/// eine nur fuer das Bild (VISUAL) und nur fuer den Ton (AUDIO).
/// Dazu eine fuer die Karaoke-Ebene (KARAOKE, Entscheid Patrik KS1: a).
enum class MasterArt
{
    Total,
    Image,
    Audio,
    Karaoke
};

/// Eine Kurve ueber die ganze Komposition: Blenden mit Form, Grundpegel und
/// Stuecke an fester Zeit — dieselben Teile wie die Kurve der Komposition.
struct MasterCurve
{
    std::int64_t fadeInMs = 0;
    std::int64_t fadeOutMs = 0;
    LevelShape fadeInShape = simpleFade();
    LevelShape fadeOutShape = simpleFade();
    double baseLevel = 1.0;
    std::vector<TotalSegment> pieces;

    /// Wirkt sie ueberhaupt — eine Blende, ein Stueck, ein Grundpegel unter voll?
    [[nodiscard]] bool isEffective() const
    {
        return fadeInMs > 0 || fadeOutMs > 0 || baseLevel < 1.0 || !pieces.empty();
    }
};

/// Liefert die Laenge eines Songs in Millisekunden, 0 = unbekannt. Das Modell
/// kennt keine Audio-Engine — wer laedt, reicht die Auskunft herein.
using SongLength = std::function<std::int64_t(const QString& file)>;

struct Composition
{
    /// Reihenfolge = Stapelreihenfolge der Visual-Kanaele, unten zuerst.
    std::vector<Channel> channels;
    /// 0 = das Ende folgt dem letzten Clip (Vorgabe); groesser = festes Ende —
    /// die Komposition laeuft bis dorthin, auch wenn kein Clip mehr liegt.
    std::int64_t lengthMs = 0;
    double gridSeconds = 1.0;  ///< Einrasten beim Ziehen (Bedienung)

    // --- Schleife und Blende der ganzen Komposition (Entscheide Patrik S99,
    //     Konzept §4) — alle Werte gehoeren zur Komposition, Vorgabe „nichts" ---
    /// Eingestellt: in der Schleife beginnt der Anfang um diese Zeit vor dem
    /// Ende; im Fenster laufen die letzten und die ersten Millisekunden
    /// zugleich. Was davon wirkt, sagt `ueberlappung()`.
    std::int64_t overlapMs = 0;
    /// Ein Song, der im vorderen UND im hinteren Fenster liegt, bekommt im
    /// Fenster eine zweite Quelle: sein Ende klingt aus, waehrend sein Anfang spielt.
    bool songsOverlap = true;
    /// Dasselbe fuer einen Bild-Clip: ein zweites, frisch gestartetes Exemplar.
    /// Aus = er laeuft einmal durch, im Fenster gilt der hoehere der zwei Pegel.
    bool visualsOverlap = false;
    /// Der Limiter am Mixer, solange der Composer den Ton fuehrt (Entscheid
    /// Patrik G4b a, S127): faengt Spitzen ueber 0 dB ab, die das Gain der
    /// Ton-Clips erzeugen kann. Vorgabe an.
    bool limiter = true;
    /// Ein- und Ausblenden der GANZEN Komposition, Bild und Ton; 0 = keins.
    /// Gilt immer — auch beim ersten Start und am Ende ohne Schleife.
    std::int64_t fadeInMs = 0;
    std::int64_t fadeOutMs = 0;
    // --- die Pegelkurve der ganzen Komposition, wie am Clip (Entscheide Patrik
    //     S100: F7 c, F7-1 a; Konzept §4) -------------------------------------
    /// Die Formen der zwei Blenden; Vorgabe linear.
    LevelShape fadeInShape = simpleFade();
    LevelShape fadeOutShape = simpleFade();
    /// Der Pegel zwischen den Teilen, 0…1 — Bild und Ton.
    double baseLevel = 1.0;
    /// Stuecke an festen Stellen der Zeitachse.
    std::vector<TotalSegment> totalSegments;

    /// Die Kurve als Clip ueber [0, Laenge): Grundpegel, Blenden und die
    /// Stuecke, deren Mitte vor dem Ende liegt, mit der Lage als Anteil. Damit
    /// rechnen `blendeBei`, die Zeitachse und der Curve Editor wie an einem
    /// Clip. `herkunft` (wenn gegeben): je Stueck des Clips der Index in
    /// `gesamtStuecke`.
    /// `art`: welche der drei Kurven (Vorgabe: die der Komposition, MASTER).
    [[nodiscard]] Clip curveAsClip(std::vector<int>* origin = nullptr,
                                    MasterArt art = MasterArt::Total) const;
    /// Die Kurve aus einem solchen Clip zuruecknehmen (nach dem Bearbeiten):
    /// Grundpegel, Blenden und Stuecke — die Lage wird zur festen Zeit. Stuecke
    /// hinter dem Ende, die der Clip nicht trug, bleiben.
    void setCurveFromClip(const Clip& clip, MasterArt art = MasterArt::Total);
    /// Hat die Komposition ueberhaupt eine Kurve — eine Blende, ein Stueck
    /// oder einen Grundpegel unter voll?
    [[nodiscard]] bool hasCurve(MasterArt art = MasterArt::Total) const;

    // --- Visual-Master und Audio-Master (S101, Entscheid Patrik AM1: a) -------
    /// Je eine weitere Kurve nur fuer das Bild und nur fuer den Ton, mit allem,
    /// was die Kurve der Komposition hat. Vorgabe: wirkt nicht.
    MasterCurve visualCurve;
    MasterCurve audioCurve;
    /// Die Kurve der Karaoke-Ebene (S101, Entscheid Patrik KS1: a): wie stark
    /// der Songtext ueber dem Gemischten liegt. Sie steht fuer sich — MASTER
    /// und VISUAL blenden die Ebene nicht mit (wie seit S99).
    MasterCurve karaokeCurve;
    [[nodiscard]] double karaokeLevelAt(std::int64_t positionMs) const
    {
        return masterAt(MasterArt::Karaoke, positionMs);
    }
    /// Die Kurve einer Art als Wert; fuer `Gesamt` aus den Feldern oben.
    [[nodiscard]] MasterCurve masterCurve(MasterArt art) const;
    void setMasterCurve(MasterArt art, MasterCurve curve);
    /// Pegel einer der drei Kurven allein an der Stelle, 0…1.
    [[nodiscard]] double masterAt(MasterArt art, std::int64_t positionMs) const;
    /// Was auf das Bild bzw. den Ton wirkt: die Kurve der Komposition MAL die
    /// des Bilds bzw. des Tons — so, wie ein Clip seinen Pegel mit der Kurve
    /// der Komposition malnimmt.
    [[nodiscard]] double visualLevelAt(std::int64_t positionMs) const;
    [[nodiscard]] double audioLevelAt(std::int64_t positionMs) const;

    /// Die Ueberlappung, die wirkt: hoechstens die halbe Laenge — die zwei
    /// Fenster beruehren sich dann, sie kreuzen sich nie.
    [[nodiscard]] std::int64_t overlap() const;
    /// Die Dauer eines Umlaufs in der Schleife: Laenge weniger Ueberlappung.
    [[nodiscard]] std::int64_t roundTripMs() const;
    /// Zu einer Stelle im vorderen Fenster die Stelle im hinteren, die in der
    /// Schleife zugleich laeuft; -1 = `stelleMs` liegt nicht im vorderen Fenster.
    [[nodiscard]] std::int64_t endPositionFor(std::int64_t positionMs) const;
    /// Pegel der Kurve der ganzen Komposition an der Stelle, 0…1 — gerechnet
    /// wie die Pegelkurve eines Clips ueber [0, Laenge): ueberdecken sich
    /// Teile, werden sie gestaucht (bis S99: linear, der kleinere Wert galt).
    [[nodiscard]] double fadeAt(std::int64_t positionMs) const;

    // --- Kanalfarben (S100, Entscheid Patrik K1 b) ----------------------------
    /// Die erste Farbe der Reihe dieser Art, die noch kein Kanal der Art
    /// traegt; sind alle vergeben, zaehlt die Reihe von vorn weiter.
    [[nodiscard]] std::int32_t freeColor(ChannelKind art) const;
    /// Jedem Kanal ohne Farbe eine geben, in der Reihenfolge der Kanaele.
    /// Kanaele mit Farbe bleiben, wie sie sind.
    void assignColors();
    /// Die Farbe, in der die Clips des Kanals gezeichnet werden: seine eigene
    /// — oder, solange er keine hat, die der Reihe nach seinem Platz unter
    /// den Kanaelen seiner Art.
    [[nodiscard]] std::int32_t colorOf(int channel) const;

    /// Die gesetzte Laenge, sonst das Ende des letzten Clips — Bild oder Ton.
    [[nodiscard]] std::int64_t length() const;
    /// Das Ende des letzten Clips, gleich ob eine Laenge gesetzt ist.
    [[nodiscard]] std::int64_t clipEnd() const;
    /// Der erste eingeschaltete Audio-Kanal; -1 = keiner — dann fuehrt die
    /// Komposition keinen Ton.
    [[nodiscard]] int audioChannel() const;
    /// Die Ton-Clips, die an der Stelle `stelleMs` spielen — ALLE
    /// eingeschalteten Audio-Kanaele zaehlen, die Songs ueberlagern sich (C5b).
    /// Reihenfolge: der oberste Kanal zuerst. Mit `vorlaufMs` auch die Clips,
    /// die innerhalb dieser Zeit beginnen. Leer = dort ist Stille.
    [[nodiscard]] std::vector<const Clip*> audioClipsAt(std::int64_t positionMs, std::int64_t preRollMs = 0) const;
    /// Fuer Ton-Clips ohne bekannte Song-Laenge die Laenge erfragen; ein Clip,
    /// der laenger ist als sein Song ab dem Einsatz, wird auf ihn gekuerzt.
    void completeAudio(const SongLength& lengthOf);
    /// Clips je Kanal nach Start sortieren, Unsinn richten (Ende vor Start,
    /// Ueberlappung im selben Kanal: der spaetere Clip beginnt, wo der
    /// fruehere endet), Blenden und Stuecke klemmen. Meldet, was gerichtet
    /// wurde.
    void sanitize(QStringList* report = nullptr);
};

/// Ueberlappung in der Schleife (S99): was Bild (`Wiedergabe::rendere`) und Ton
/// (`Tonfuehrung::takt`) ausser der Stelle der Uhr ueber die Schleife wissen
/// muessen. Im Fenster laufen die Clips der vorderen UND der hinteren Stelle;
/// vor dem Umschlag werden die ersten Clips der naechsten Runde vorbereitet.
/// (Eine eigene Struktur im Namensraum: als eingeschachtelte mit
/// Mitglieds-Vorgaben taugt sie nicht zum Vorgabewert eines Parameters ihrer
/// Klasse — clang lehnt das ab.)
struct LoopPlacement
{
    /// Die Stelle im hinteren Fenster, die zugleich laeuft; -1 = keine.
    std::int64_t secondMs = -1;
    /// So lange dauert es, bis die Schleife umschlaegt und der Anfang
    /// wieder beginnt; -1 = sie schlaegt nicht um (keine Schleife).
    std::int64_t wrapInMs = -1;
};

/// Die Komposition als JSON. `basisOrdner` nicht leer: Dateien darunter
/// werden relativ geschrieben.
[[nodiscard]] QJsonObject alsJson(const Composition& composition, const QString& baseFolder = {});
/// JSON lesen; relative Dateien werden gegen `basisOrdner` aufgeloest.
/// false = kein Composer-Dokument. Der Bericht nennt, was gerichtet wurde
/// und welche Dateien fehlen (die Clips bleiben trotzdem erhalten).
/// `laengeVon` (optional): die Laenge der Songs — ein Ton-Clip ohne Ende in
/// der Datei (bis S95) reicht dann bis zum Schluss seines Songs.
bool fromJson(const QJsonObject& root, Composition& composition, const QString& baseFolder = {},
             QStringList* report = nullptr, const SongLength& lengthOf = {});

bool saveComposition(const Composition& composition, const QString& filePath);
bool loadComposition(const QString& filePath, Composition& composition, QStringList* report = nullptr,
                     const SongLength& lengthOf = {});

}  // namespace lumi::composer
