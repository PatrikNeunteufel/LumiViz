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
inline constexpr int kTempoQVorgabe = 3;

/// Ein Punkt der Tempo-Spur: an der Stelle (in Schritten des Arrangements, mit
/// Bruchteil) das Tempo in BPM; `q` gilt fuer die Rampe von hier zum naechsten Punkt.
struct TempoPunkt
{
    double stelle = 0.0;
    double bpm = 120.0;
    int q = kTempoQVorgabe;

    [[nodiscard]] bool operator==(const TempoPunkt&) const = default;
};

/// Die Tempo-Spur richten: Stellen ab 0, BPM in `[bpmMin, bpmMax]`, q in 1 … 3, nach
/// der Stelle sortiert (stabil), je Stelle hoechstens zwei Punkte (der erste und der
/// letzte; gleiche Werte werden einer), hoechstens `kZeitspurPunkteMax`. Gibt zurueck,
/// ob sich etwas geaendert hat.
bool richteTempo(std::vector<TempoPunkt>& punkte, double bpmMin, double bpmMax);

/// Die Tempo-Spur als JSON (`[{ "position", "bpm", "q" }]`, immer jedes Feld) und zurueck.
[[nodiscard]] QJsonArray tempoAlsJson(const std::vector<TempoPunkt>& punkte);
[[nodiscard]] std::vector<TempoPunkt> tempoAusJson(const QJsonArray& liste);

/// Die Tempoachse eines Loops: Stelle in Schritten <-> Zeit. Die Stelle zaehlt ab dem
/// Anfang des Arrangements; die Zeit in Millisekunden ab dort (Frames: mal Rate / 1000).
class Tempoachse
{
public:
    /// `bpm` das Tempo vor dem ersten Punkt (die Vorgabe), `schritteJeSchlag` das Raster;
    /// `punkte` gerichtet (`richteTempo`). Ungueltige Werte (bpm <= 0, Raster <= 0) geben
    /// eine Achse, an der jede Zeit 0 ist (`gueltig()` falsch).
    Tempoachse(double bpm, int schritteJeSchlag, std::vector<TempoPunkt> punkte = {});

    [[nodiscard]] bool gueltig() const { return m_gueltig; }
    /// Ohne Punkte: das feste Tempo des Loops, wie bis Fassung 19.
    [[nodiscard]] bool fest() const { return m_stuecke.empty(); }
    [[nodiscard]] double vorgabeBpm() const { return m_bpm; }

    /// Das Tempo an der Stelle; an einem Sprung das neue (rechts).
    [[nodiscard]] double bpmBei(double schritt) const;
    /// Die Zeit von Schritt 0 bis `schritt`. Fest: `schritt * (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double msBei(double schritt) const;
    /// Die Dauer von `schritt` bis `schritt + dauer`. Fest: `dauer * 60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double dauerMs(double schritt, double dauer) const;
    /// Die Laenge eines Schritts an der Stelle (die Ableitung der Zeit; an einem Sprung rechts).
    /// Fest: `60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double schrittMsBei(double schritt) const;
    /// Die Stelle zur Zeit `ms` (Umkehrung von `msBei`). Fest: `ms / (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double schrittBeiMs(double ms) const;

    /// Frames ab dem Anfang bei der Rate `rate`. Fest: `schritt * (rate * 60 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double frameBei(double schritt, int rate) const;
    /// Frames eines Schritts an der Stelle. Fest: `rate * 60 / bpm / schritteJeSchlag`.
    [[nodiscard]] double schrittFramesBei(double schritt, int rate) const;

private:
    /// Ein Stueck der Achse ab `von` (Schritte), `ms` die Zeit dort; bis `bis` eine Rampe von
    /// `anfangBpm` nach `endeBpm` mit `q`; das letzte Stueck reicht ohne Ende (konstant).
    struct Stueck
    {
        double von = 0.0;
        double bis = 0.0;  ///< nur fuer eine Rampe; konstant: gleich `von`
        double ms = 0.0;
        double anfangBpm = 0.0;
        double endeBpm = 0.0;
        int q = kTempoQVorgabe;
    };

    [[nodiscard]] const Stueck* stueckBei(double schritt) const;
    [[nodiscard]] double msImStueck(const Stueck& s, double schritt) const;

    double m_bpm = 0.0;
    int m_schritteJeSchlag = 0;
    double m_schrittMs = 0.0;
    bool m_gueltig = false;
    /// leer = fest; sonst das erste Stueck ab Schritt 0 mit der Vorgabe
    std::vector<Stueck> m_stuecke;
};

/// Ein Stueck der Tempo-Spur, auf seinen Anfang verschoben (TP1-4 a, *Play pattern*): `bpm`
/// das Tempo am Anfang (die neue Vorgabe), `punkte` die Spur ab dort.
struct TempoAusschnitt
{
    double bpm = 0.0;
    std::vector<TempoPunkt> punkte;

    [[nodiscard]] bool operator==(const TempoAusschnitt&) const = default;
};

/// Die Spur `punkte` (gerichtet) mit der Vorgabe `bpm` von `von` bis `bis` (Schritte): Punkte
/// dazwischen verschoben; laeuft am Anfang eine Rampe, ein Punkt bei 0 mit dem Tempo dort,
/// laeuft am Ende eine, ein Punkt am Ende mit dem Tempo dort — eine Rampe nach Gl. (2) bleibt
/// beim Abschneiden dieselbe Kurve mit demselben q. Ohne Punkte: `{bpm, {}}`. Ab `bis` gilt
/// das Tempo dort.
[[nodiscard]] TempoAusschnitt tempoAusschnitt(const std::vector<TempoPunkt>& punkte, double bpm, int schritteJeSchlag,
                                              double von, double bis);

/// Die Spur fuer `mal` Durchlaeufe hintereinander (Export, TP1-6 a): jeder Durchlauf spielt die
/// Spur von vorn — der Ausschnitt `[0, durchlauf]`, an jeder Naht ein Sprung vom Tempo am Ende
/// zurueck auf das am Anfang. Ohne Punkte leer.
[[nodiscard]] std::vector<TempoPunkt> tempoFuerDurchlaeufe(const std::vector<TempoPunkt>& punkte, double bpm,
                                                           int schritteJeSchlag, double durchlauf, int mal);

/// Die Zeit in einem Clip: Stellen zaehlen ab dem Anfang des Clips (Schritte, Wiederholungen
/// eingerechnet), die Achse ab dem Anfang des Arrangements. So rechnen Pedal-, Saiten- und
/// Spurplan die Millisekunden eines Tons an seiner Stelle (TP1-5 a). Ohne Tempo-Spur jede
/// Groesse genau der Ausdruck bis Fassung 19, unabhaengig vom Anfang des Clips.
class ZeitImClip
{
public:
    ZeitImClip(Tempoachse achse, double clipSchritt) : m_achse(std::move(achse)), m_clip(clipSchritt) {}

    [[nodiscard]] const Tempoachse& achse() const { return m_achse; }
    [[nodiscard]] bool gueltig() const { return m_achse.gueltig(); }
    /// Millisekunden von `von` bis `bis`. Fest: `(bis - von) * (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double ms(double von, double bis) const;
    /// Millisekunden einer Dauer ab `ab`. Fest: `dauer * 60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double dauerMs(double ab, double dauer) const;
    /// Die Stelle `ms` Millisekunden nach `von`. Fest: `von + ms / (60000 / bpm / schritteJeSchlag)`.
    [[nodiscard]] double schrittNach(double von, double ms) const;
    /// Die Laenge eines Schritts an der Stelle. Fest: `60000 / bpm / schritteJeSchlag`.
    [[nodiscard]] double schrittMsBei(double stelle) const { return m_achse.schrittMsBei(m_clip + stelle); }

private:
    Tempoachse m_achse;
    double m_clip = 0.0;
};

}  // namespace lumi::loop
