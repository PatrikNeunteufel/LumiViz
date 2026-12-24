/**
 * @file Kontur.hpp
 * @brief Klang aus einer Form: die Zeichnung aus Konturen, ihre Datei
 *        `.lvcontour` und die Reihe, die aus einer Kontur einen Wellenzug macht
 *        (docs/audio/Shape_Konzept.md §5, §7; Stufe 19a; Entscheide Patrik
 *        S120: F1 a, D1 a, D2 a, D3 a, D4 b)
 *
 * Eine **Zeichnung** haelt fest, was im Fenster Edit shape entsteht: alle
 * Konturen, je mit Farbe und dem Haken „gewaehlt", ihre Reihenfolge, die Wahl
 * As layers oder As one path, die Art der Spruenge und die Herkunft (D1 a).
 * Eine **Kontur** ist ein geschlossener Pfad aus Strecken und Kurven in den
 * Koordinaten der Zeichnung (D4 b) und traegt eine **feste Kennung**: ein
 * Instrument nennt die Datei und die Kontur ueber diese Zahl (D3 a) — wird
 * eine Kontur geloescht, verrutschen die anderen nicht.
 *
 * Die Datei liegt wie Instrumente und Samples (D2 a): mitgelieferte unter
 * `asset/contours` und heissen beim Namen (`heart`), eigene im Benutzerordner
 * unter `contours` als `user:<name>`, eine Datei an freiem Ort beim Pfad. Der
 * Ordner liegt nicht unter `loop`: auch die Visuals lesen ihn.
 *
 * Die **Rechnung** (§5): die Kontur wird in gleichen Abstaenden abgetastet
 * (der Stift faehrt gleich schnell), aus den Punkten `z = x + i*y` entstehen
 * die Koeffizienten einer Fourier-Reihe. Mit `harmonische` Teiltoenen
 * zurueckgerechnet, ergibt sie die Form mehr oder weniger genau — das ist der
 * Klangregler Harmonics. In der Datei stehen keine Koeffizienten: sie werden
 * beim Laden gerechnet.
 *
 * **y zeigt nach oben.** Die Zeichnung rechnet wie der Bildschirm (y nach
 * unten); beim Abtasten wird y umgedreht, damit ein Scope, das rechts gegen
 * links zeichnet, die Form aufrecht zeigt.
 *
 * Kein Widget, keine Audio-Engine. `QPainterPath` traegt die Stuecke und
 * laeuft ohne Qt-Anwendung (belegt in test_ShapeBelege.cpp).
 */
#pragma once

#include <QJsonObject>
#include <QPainterPath>
#include <QPointF>
#include <QString>

#include <complex>
#include <cstdint>
#include <vector>

namespace lumi::shape
{

/// Die Fassung, die dieses Programm schreibt; eine hoehere liest es nicht.
inline constexpr int kContourVersion = 1;
/// Die Endung der Datei, mit Punkt. `.lvshape` gehoert den Stueck-Presets des
/// Composers (F1 a).
inline constexpr const char* kContourExtension = ".lvcontour";
/// Der Vorsatz einer eigenen Zeichnung: `user:mein_herz`.
inline constexpr const char* kOwnPrefix = "user:";
/// So viele Konturen traegt eine Zeichnung hoechstens (K2 a: die groessten 64).
inline constexpr int kContoursMax = 64;
/// So viele Harmonische traegt eine Reihe hoechstens.
inline constexpr int kHarmonicsMax = 512;
/// So fein wird eine Kontur fuer die Reihe abgetastet.
inline constexpr int kSamplePoints = 4096;

/// Eine geschlossene Kontur der Zeichnung.
struct Contour
{
    int id = 0;       ///< fest, beim Anlegen vergeben; groesser als 0
    QString name;          ///< wie sie in der Liste steht; leer = „Contour"
    QString color;         ///< `#rrggbb`
    bool selected = true;  ///< der Haken in der Liste
    /// Ein geschlossener Zug aus Strecken und Kurven (kubische Bezier-Stuecke),
    /// in den Koordinaten der Zeichnung — y nach unten, wie der Bildschirm.
    QPainterPath path;

    [[nodiscard]] bool operator==(const Contour&) const = default;
};

/// Was aus mehreren gewaehlten Konturen wird (Z5 a; „Use as" im Fenster).
enum class Usage : int
{
    Layers = 0,  ///< As layers: je Kontur eine Schicht
    OnePath,        ///< As one path: nacheinander in einem Umlauf
};

/// Wo der Stift bei As one path von einer Kontur zur naechsten springt (B1).
enum class Jumps : int
{
    List = 0,  ///< in Reihenfolge der Liste, an den naechsten Punkten (Vorgabe)
    Shortest,  ///< das Programm verbindet auf den kuerzesten Wegen
    ByHand,    ///< eingezeichnet, `Zeichnung::bruecken`
};

/// Ein von Hand gesetzter Sprung: von einem Punkt einer Kontur zu einem Punkt
/// einer anderen (G2 a).
struct Bridging
{
    int from = 0;         ///< Kennung der Kontur
    QPointF fromPoint;    ///< in den Koordinaten der Zeichnung
    int to = 0;
    QPointF toPoint;

    [[nodiscard]] bool operator==(const Bridging&) const = default;
};

enum class OriginKind : int
{
    Drawn = 0,
    Svg,
    Image,
};

/// Woher die Konturen kamen. Das Bild selbst steht nicht in der Datei (D4 b):
/// liegt es nicht mehr am Ort, bleiben die Konturen, neu erkennen geht erst
/// wieder, wenn es neu gewaehlt ist.
struct Origin
{
    OriginKind art = OriginKind::Drawn;
    QString source;             ///< der Name der Quelldatei; leer bei Gezeichnet
    QJsonObject settings;  ///< die Regler der Erkennung (Split by, Levels, …)

    [[nodiscard]] bool operator==(const Origin&) const = default;
};

struct Drawing
{
    /// Wie eine Schicht sie nennt: der Name einer mitgelieferten (`heart`),
    /// eine eigene (`user:mein_herz`) oder der Pfad einer Datei. Steht nicht
    /// in der Datei.
    QString name;
    QString title;  ///< wie sie im Programm steht
    /// In der Reihenfolge der Liste; hoechstens `kKonturenMax`.
    std::vector<Contour> contours;
    Usage usage = Usage::Layers;
    Jumps jumps = Jumps::List;
    std::vector<Bridging> bridgings;  ///< nur bei `Spruenge::VonHand` von Belang
    Origin origin;
    /// Die Kennung, die die naechste neue Kontur bekommt — groesser als jede,
    /// die es in dieser Zeichnung je gab.
    int nextId = 1;

    /// Eine Kontur anhaengen; sie bekommt die naechste Kennung und, ohne
    /// Angabe, eine Farbe aus der Reihe. Zurueck: ihre Kennung; 0 = die
    /// Zeichnung ist voll oder der Pfad leer.
    int newContour(const QPainterPath& path, const QString& name = {}, const QString& color = {});
    /// Die Kontur mit dieser Kennung; nullptr = es gibt sie nicht (mehr).
    [[nodiscard]] const Contour* find(int id) const;
    /// Die Kontur entfernen, mit den Bruecken, die an ihr haengen. false = es gab sie nicht.
    bool remove(int id);

    [[nodiscard]] bool operator==(const Drawing&) const = default;
};

/// Die Farbe, die die Kontur mit dieser Kennung ohne Angabe bekommt.
[[nodiscard]] QString contourColor(int id);

// --- der Pfad als Text ---------------------------------------------------------
// Wie die Pfadsprache von SVG, nur mit vier Befehlen und festen Koordinaten:
// `M x y` (Anfang), `L x y` (Strecke), `C x1 y1 x2 y2 x y` (Kurve), `Z`
// (geschlossen). Zahlen so kurz, dass sie genau zurueckkommen.

[[nodiscard]] QString pathAsText(const QPainterPath& path);
/// false = der Text ist kein Pfad; `pfad` bleibt, wie er war.
bool pathFromText(const QString& text, QPainterPath& path);

// --- die Datei `.lvcontour` ------------------------------------------------------

/// Die Zeichnung als JSON (ohne `name` — der ist, wie eine Schicht sie nennt).
[[nodiscard]] QJsonObject alsJson(const Drawing& drawing);
/// Liest eine Zeichnung, alles in seinen Grenzen: hoechstens `kKonturenMax`
/// Konturen, jede Kennung einmal, Bruecken nur zwischen Konturen, die es gibt.
/// false = keine Zeichnung (falsches Format) oder eine Fassung, die dieses
/// Programm nicht kennt — dann ist `zuNeu` gesetzt; `zeichnung` bleibt, wie sie
/// war. `name` bleibt.
bool fromJson(const QJsonObject& root, Drawing& drawing, bool* tooNew = nullptr);
bool saveDrawing(const Drawing& drawing, const QString& path);
/// Liest die Datei; `name` wird der Pfad. Ohne Titel in der Datei gilt ihr Name.
bool loadDrawing(const QString& path, Drawing& drawing, bool* tooNew = nullptr);

// --- wo sie liegt (D2 a) ---------------------------------------------------------

/// Der Ordner der mitgelieferten Formen: `asset/contours`. Leer = nicht gefunden.
[[nodiscard]] QString contourFolder();
/// Die mitgelieferten Zeichnungen — was im Ordner als `.lvcontour` liegt, nach
/// Titel sortiert; `name` ist der Dateiname ohne Endung. Einmal gelesen und gemerkt.
[[nodiscard]] const std::vector<Drawing>& drawings();
/// Nennt `nennung` eine eigene Zeichnung (`user:<name>`)?
[[nodiscard]] bool isOwnDrawing(const QString& ref);
/// Nennt `nennung` eine Datei an freiem Ort (ein Pfad mit der Endung)?
[[nodiscard]] bool isContourFile(const QString& ref);
/// Der Ordner der eigenen Formen (wird nicht angelegt); leer = Qt nennt keinen
/// Benutzerordner.
[[nodiscard]] QString ownContourFolder();
/// Nur fuer Tests: ein anderer Ordner; leer = wieder der echte.
void setOwnContourFolderForTests(const QString& folder);
/// Aus einem Titel der Name einer eigenen Datei: klein, `a`–`z`, Ziffern und
/// `_` — dieselbe Regel wie bei eigenen Instrumenten und Samples
/// (`loop::eigenerName`). Leer = daraus wird kein Name.
[[nodiscard]] QString ownContourName(const QString& title);
/// Die Datei einer eigenen Zeichnung; leer = kein gueltiger Name oder kein Ordner.
[[nodiscard]] QString ownContourFile(const QString& name);
/// Die eigenen Zeichnungen, nach Titel sortiert; `name` ist `user:<name>`.
/// Jedes Mal neu gelesen.
[[nodiscard]] std::vector<Drawing> ownDrawings();
/// Eine eigene Zeichnung in den Benutzerordner schreiben (legt ihn an).
/// `zeichnung.name` wird `user:<name>`. false = kein gueltiger Name oder nicht
/// zu schreiben.
bool saveOwnDrawing(Drawing& drawing, const QString& name);
/// Eine eigene Zeichnung loeschen. false = es gab keine.
bool deleteOwnDrawing(const QString& name);
/// Die Zeichnung, die eine Schicht nennt: eine mitgelieferte beim Namen, eine
/// eigene als `user:<name>` oder eine Datei beim Pfad. false = nicht gefunden
/// oder nicht lesbar.
bool getDrawing(const QString& ref, Drawing& drawing, bool* tooNew = nullptr);
/// Zaehlt jedes Schreiben und Loeschen einer Zeichnung und jeden Wechsel des
/// Ordners der eigenen (Stufe 20a): wer eine Zeichnung gelesen hat und sich die
/// Zahl merkt, sieht, ob er neu lesen muss — auch bei gleicher Nennung.
[[nodiscard]] std::uint64_t drawingVersion();
/// Eigene Dateien koennen sich geaendert haben (ein Import, S125): die Fassung
/// weiterzaehlen und gerechnete Tonformen vergessen.
void incrementDrawingVersion();

// --- die Rechnung (§5) -----------------------------------------------------------

/// Ein Punkt der Form: `x + i*y`, y nach oben.
using Point = std::complex<double>;

/// Die Kontur in `punkte` gleich weit entfernten Punkten entlang ihres Zugs —
/// der Stift faehrt gleich schnell. Kurven werden dafuer fein in Strecken
/// zerlegt. y wird umgedreht (nach oben). Leer = kein Pfad, oder weniger als
/// drei Punkte verlangt.
[[nodiscard]] std::vector<Point> sample(const QPainterPath& path, int points = kSamplePoints);

/// Die Punkte um ihren Schwerpunkt gelegt und so gross gemacht, dass der
/// groesste Ausschlag in x oder y genau 1 ist — fuer eine Kontur allein: kein
/// Gleichanteil im Ton, voller Pegel.
[[nodiscard]] std::vector<Point> normalized(const std::vector<Point>& points);

/// Die Fourier-Reihe eines geschlossenen Zugs.
struct Series
{
    Point center;               ///< der Schwerpunkt (der Koeffizient 0): die Lage der Kontur
    std::vector<Point> plus;   ///< die Koeffizienten 1, 2, …
    std::vector<Point> minus;  ///< die Koeffizienten −1, −2, …

    [[nodiscard]] int harmonics() const { return static_cast<int>(plus.size()); }
};

/// Die Reihe zu gleich weit entfernten Punkten eines geschlossenen Zugs, bis
/// zur Harmonischen `hoechste` (nicht mehr, als die Punkte hergeben).
[[nodiscard]] Series series(const std::vector<Point>& points, int highest = kHarmonicsMax);

/// Wie stark die Harmonische `k` bei der Stellung `harmonische` mitspielt
/// (Z4 a, weich): bis `harmonische` voll, die naechste anteilig, darueber nicht.
[[nodiscard]] double weight(double harmonics, int k);

/// Der Punkt der Form an der Stelle `umlauf` (0 … 1, ein Umlauf des Stifts)
/// mit `harmonische` Teiltoenen. `mitMitte` = an ihrer Stelle in der
/// Zeichnung; ohne liegt die Form um den Nullpunkt.
[[nodiscard]] Point value(const Series& series, double roundTrip, double harmonics, bool withCenter = false);

/// Die Form als geschlossener Zug aus `punkte` Punkten, mit `harmonische`
/// Teiltoenen — fuer das Bild.
[[nodiscard]] std::vector<Point> outline(const Series& series, double harmonics, int points, bool withCenter = false);

}  // namespace lumi::shape
