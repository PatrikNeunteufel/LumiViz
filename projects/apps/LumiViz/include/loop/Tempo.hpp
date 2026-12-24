/**
 * @file Tempo.hpp
 * @brief Loop: die Tempo-Spur und die Tempoachse Schritt <-> Zeit
 *        (docs/audio/Spielweisen_Konzept.md, Teilplan „Spuren und Tempo“, SPT-3;
 *        Entscheide Patrik TP1 a, SV2 a, TP1-1 a, TP1-2 a)
 *
 * Die Tempo-Spur liegt am Loop, ueber der Taktachse des ganzen Arrangements (TP1 a):
 * Punkte mit Stelle in Schritten, Tempo in BPM und der Kruemmung q der Rampe, die an
 * diesem Punkt beginnt. Zwei Punkte an derselben Stelle sind ein Sprung (SV2 a). Bis
 * zum ersten Punkt gilt das Tempo des Loops (`Loop::bpm`, die Vorgabe der Spur, SV1 a),
 * nach dem letzten dessen Tempo.
 *
 * Eine Rampe folgt Friberg & Sundberg 1999, Gl. (2) (TP1-1 a):
 *     v(x) = [1 + (w^q - 1) x]^(1/q),
 * x die Stelle in der Rampe 0 … 1 in Schritten, v relativ zum Anfangstempo, w das
 * Endtempo relativ dazu. q = 1 ist gleichmaessig ueber die Schritte, q = 2 gleichmaessig
 * in der Zeit, q = 3 (Vorgabe) die mittlere gemessene Kruemmung.
 *
 * Die **Tempoachse** rechnet daraus die Zeit einer Stelle (geschlossen integriert) und
 * umgekehrt die Stelle einer Zeit. Ohne Punkte rechnet sie an jeder Stelle genau den
 * Ausdruck, den der Loop bis Fassung 19 rechnete — Bit fuer Bit: eine Rundung im
 * letzten Bit koennte die Millisekunden im Namen eines Tons kippen.
 *
 * Kein Qt-Widget, keine Audio-Engine.
 */
#pragma once

#include <QJsonArray>

#include <utility>
#include <vector>

namespace lumi::loop
{

/// Die Kruemmung einer Rampe (TP1-1 a): waehlbar 1, 2, 3; Vorgabe 3.
inline constexpr int kTempoQMin = 1;
inline constexpr int kTempoQMax = 3;
inline constexpr int kDefaultTempoQ = 3;

/// Ein Punkt der Tempo-Spur: an der Stelle (in Schritten des Arrangements, mit
/// Bruchteil) das Tempo in BPM; `q` gilt fuer die Rampe von hier zum naechsten Punkt.
struct TempoPoint
{
    double position = 0.0;
    double bpm = 120.0;
    int q = kDefaultTempoQ;

    [[nodiscard]] bool operator==(const TempoPoint&) const = default;
};

/// Die Tempo-Spur richten: Stellen ab 0, BPM in `[bpmMin, bpmMax]`, q in 1 … 3, nach
/// der Stelle sortiert (stabil), je Stelle hoechstens zwei Punkte (der erste und der
/// letzte; gleiche Werte werden einer), hoechstens `kZeitspurPunkteMax`. Gibt zurueck,
/// ob sich etwas geaendert hat.
bool sanitizeTempo(std::vector<TempoPoint>& points, double bpmMin, double bpmMax);

/// Die Tempo-Spur als JSON (`[{ "position", "bpm", "q" }]`, immer jedes Feld) und zurueck.
[[nodiscard]] QJsonArray tempoAlsJson(const std::vector<TempoPoint>& points);
[[nodiscard]] std::vector<TempoPoint> tempoFromJson(const QJsonArray& list);

/// Die Tempoachse eines Loops: Stelle in Schritten <-> Zeit. Die Stelle zaehlt ab dem
/// Anfang des Arrangements; die Zeit in Millisekunden ab dort (Frames: mal Rate / 1000).
class TempoMap
{
public:
    /// `bpm` das Tempo vor dem ersten Punkt (die Vorgabe), `schritteJeSchlag` das Raster;
    /// `punkte` gerichtet (`richteTempo`). Ungueltige Werte (bpm <= 0, Raster <= 0) geben
    /// eine Achse, an der jede Zeit 0 ist (`gueltig()` falsch).
    TempoMap(double bpm, int stepsPerBeat, std::vector<TempoPoint> points = {});

    [[nodiscard]] bool valid() const { return m_valid; }
    /// Ohne Punkte: das feste Tempo des Loops, wie bis Fassung 19.
    [[nodiscard]] bool fixed() const { return m_pieces.empty(); }
    [[nodiscard]] double defaultBpm() const { return m_bpm; }

    /// Das Tempo an der Stelle; an einem Sprung das neue (rechts).
    [[nodiscard]] double bpmAt(double step) const;
    /// Die Zeit von Schritt 0 bis `schritt`. Fest: `schritt * (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double msAt(double step) const;
    /// Die Dauer von `schritt` bis `schritt + dauer`. Fest: `dauer * 60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double durationMs(double step, double duration) const;
    /// Die Laenge eines Schritts an der Stelle (die Ableitung der Zeit; an einem Sprung rechts).
    /// Fest: `60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double stepMsAt(double step) const;
    /// Die Stelle zur Zeit `ms` (Umkehrung von `msBei`). Fest: `ms / (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double stepAtMs(double ms) const;

    /// Frames ab dem Anfang bei der Rate `rate`. Fest: `schritt * (rate * 60 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double frameAt(double step, int rate) const;
    /// Frames eines Schritts an der Stelle. Fest: `rate * 60 / bpm / schritteJeSchlag`.
    [[nodiscard]] double stepFramesAt(double step, int rate) const;

private:
    /// Ein Stueck der Achse ab `von` (Schritte), `ms` die Zeit dort; bis `bis` eine Rampe von
    /// `anfangBpm` nach `endeBpm` mit `q`; das letzte Stueck reicht ohne Ende (konstant).
    struct Piece
    {
        double from = 0.0;
        double to = 0.0;  ///< nur fuer eine Rampe; konstant: gleich `von`
        double ms = 0.0;
        double startBpm = 0.0;
        double endBpm = 0.0;
        int q = kDefaultTempoQ;
    };

    [[nodiscard]] const Piece* segmentAt(double step) const;
    [[nodiscard]] double msInPiece(const Piece& s, double step) const;

    double m_bpm = 0.0;
    int m_stepsPerBeat = 0;
    double m_stepMs = 0.0;
    bool m_valid = false;
    /// leer = fest; sonst das erste Stueck ab Schritt 0 mit der Vorgabe
    std::vector<Piece> m_pieces;
};

/// Ein Stueck der Tempo-Spur, auf seinen Anfang verschoben (TP1-4 a, *Play pattern*): `bpm`
/// das Tempo am Anfang (die neue Vorgabe), `punkte` die Spur ab dort.
struct TempoExcerpt
{
    double bpm = 0.0;
    std::vector<TempoPoint> points;

    [[nodiscard]] bool operator==(const TempoExcerpt&) const = default;
};

/// Die Spur `punkte` (gerichtet) mit der Vorgabe `bpm` von `von` bis `bis` (Schritte): Punkte
/// dazwischen verschoben; laeuft am Anfang eine Rampe, ein Punkt bei 0 mit dem Tempo dort,
/// laeuft am Ende eine, ein Punkt am Ende mit dem Tempo dort — eine Rampe nach Gl. (2) bleibt
/// beim Abschneiden dieselbe Kurve mit demselben q. Ohne Punkte: `{bpm, {}}`. Ab `bis` gilt
/// das Tempo dort.
[[nodiscard]] TempoExcerpt tempoExcerpt(const std::vector<TempoPoint>& points, double bpm, int stepsPerBeat,
                                              double from, double to);

/// Die Spur fuer `mal` Durchlaeufe hintereinander (Export, TP1-6 a): jeder Durchlauf spielt die
/// Spur von vorn — der Ausschnitt `[0, durchlauf]`, an jeder Naht ein Sprung vom Tempo am Ende
/// zurueck auf das am Anfang. Ohne Punkte leer.
[[nodiscard]] std::vector<TempoPoint> tempoForPasses(const std::vector<TempoPoint>& points, double bpm,
                                                           int stepsPerBeat, double pass, int times);

/// Die Zeit in einem Clip: Stellen zaehlen ab dem Anfang des Clips (Schritte, Wiederholungen
/// eingerechnet), die Achse ab dem Anfang des Arrangements. So rechnen Pedal-, Saiten- und
/// Spurplan die Millisekunden eines Tons an seiner Stelle (TP1-5 a). Ohne Tempo-Spur jede
/// Groesse genau der Ausdruck bis Fassung 19, unabhaengig vom Anfang des Clips.
class TimeInClip
{
public:
    TimeInClip(TempoMap tempoMap, double clipStep) : m_tempoMap(std::move(tempoMap)), m_clip(clipStep) {}

    [[nodiscard]] const TempoMap& tempoMap() const { return m_tempoMap; }
    [[nodiscard]] bool valid() const { return m_tempoMap.valid(); }
    /// Millisekunden von `von` bis `bis`. Fest: `(bis - von) * (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double ms(double from, double to) const;
    /// Millisekunden einer Dauer ab `ab`. Fest: `dauer * 60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double durationMs(double ab, double duration) const;
    /// Die Stelle `ms` Millisekunden nach `von`. Fest: `von + ms / (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double stepAfter(double from, double ms) const;
    /// Die Laenge eines Schritts an der Stelle. Fest: `60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double stepMsAt(double position) const { return m_tempoMap.stepMsAt(m_clip + position); }

private:
    TempoMap m_tempoMap;
    double m_clip = 0.0;
};

}  // namespace lumi::loop
