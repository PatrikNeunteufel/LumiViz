/**
 * @file Bauplan.hpp
 * @brief Der Bauplan eines Instrumentkoerpers: Materialien, Platte mit Umriss und
 *        Dicke, Rippen, Stege, die Punkte, an denen die Saiten den Steg treffen
 *        (docs/audio/Spielweisen_Konzept.md §4.1; Entscheide Patrik S147: BM1 a,
 *        BM2 a, BM3 a, GB1 a, BM5 a)
 *
 * Der Bauplan ist die **Quelle** eines Koerpers: von Hand oder von Claude
 * geschrieben, in der Datei `.lvinstbodyplan`. Das Werkzeug `InstrumentBodyTool`
 * rechnet daraus den **Koerper** (`.lvinstbody`, die Moden); die App liest nur
 * Koerper (BM5 a). Lesen und Schreiben der Datei liegt in der App
 * (`loop/KoerperBauplan`), hier steht nur, was ein Bauplan ist.
 *
 * **Einheiten SI:** Meter, Kilogramm je Kubikmeter, Pascal. **Lage:** x nach
 * rechts, y nach oben, der Ursprung wie im Bauplan festgelegt — beim Steinway D
 * nach RT-0425 die untere linke Ecke des Bodens (§2.3).
 *
 * **Jedes Teil traegt sein Material** (GB1 a): Holz mit Faserrichtung
 * (orthotrop) oder ein Werkstoff ohne (isotrop, etwa Glas). Die Faserrichtung
 * gilt fuer die Platte; die Rippen liegen quer dazu, die Stege laufen frei.
 *
 * **Rippen und Stege** sind Leisten auf der Platte: eine Mittellinie, je Punkt
 * Hoehe (ueber der Platte, ohne sie) und Breite. Die Rechnung nimmt sie wie
 * MAESSTRO und Chabassier als dickere Stellen der Platte (BM1 a).
 *
 * Reines C++ ohne Qt und ohne fremde Bibliothek; keine Ein- und Ausgabe.
 */
#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

namespace lumi::body
{

/// Die Fassung des Bauplans, die dieses Programm schreibt; eine hoehere liest es nicht.
/// 2 (S148, BM6 a): Hoerorte. Fassung 1 bleibt lesbar (ohne Hoerorte).
/// 3 (S160, HU4 a): die Rueckseite (Kurzschluss ueber den Rand). Fassung 1 und 2 bleiben lesbar (ohne Rueckseite).
/// 4 (S196, KQ7 a, F-K1 a): Loecher in der Platte, der Hohlraum dahinter. Fassung 1 bis 3 bleiben lesbar
/// (ohne Loecher, ohne Hohlraum).
/// 5 (S197, KQ17 a): Oeffnungen des Hohlraums ausserhalb der Platte (`cavity.openings`). Fassung 1 bis 4
/// bleiben lesbar (ohne solche Oeffnungen).
/// 6 (S198, KQ18 a): der Rand der Platte (`rim`) — eingespannt oder in w gehalten mit einer Drehfeder.
/// Fassung 1 bis 5 bleiben lesbar (der Rand eingespannt).
/// 7 (S198, KQ20 a): Abschnitte des Rands (`rim.sections`) — Stuecke des Umrisses mit eigener Weg- und
/// Drehfeder. Fassung 6 bleibt lesbar (keine Abschnitte).
/// 8 (S206, KQ31-1 a): wie Leisten uebereinander zaehlen (`barOverlap`). Fassung 1 bis 7 bleiben lesbar
/// (nur die erste Leiste zaehlt, wie die Rechnung bis dahin).
/// 9 (S210, KQ46 a, KQ49 a): Federn an Punkten der Platte (`pointSprings`). Fassung 1 bis 8 bleiben lesbar
/// (keine Federn).
/// 10 (S215, KQ59 a, KQ61 a, KQ63 a): die Luft im Hohlraum als Rohr laengs y (`cavity.kind`, `cavity.tube` mit
/// Querschnitten und der Guete der Luft laengs). Fassung 1 bis 9 bleiben lesbar (ein Druck fuer den ganzen Hohlraum).
/// 11 (S218, KQ71 a): die Oeffnungen aus ihrer Geometrie (`cavity.openingModel`, `cavity.surroundings`,
/// `cavity.innerLoss`, je Oeffnung `length`) — Massenmatrix, Strahlungswiderstand als Matrix und ein gemessener
/// innerer Verlust statt Muendungskorrektur und Gueten. Fassung 10 bleibt lesbar (Muendungskorrektur und Gueten).
/// 12 (S304, GZ12 a, RG1 a): je Stegpunkt der Steg (`bridge`, 0 = der Hauptsteg, 1 = der 4'-Steg des Cembalos); eine Taste kann
/// auf jedem Steg einen Punkt haben. Fassung 1 bis 11 bleiben lesbar (alle Punkte auf Steg 0).
inline constexpr int kBuildPlanVersion = 12;

/// Ein Punkt der Ebene in Metern.
struct Point2
{
    double x = 0.0;
    double y = 0.0;

    [[nodiscard]] bool operator==(const Point2&) const = default;
};

enum class MaterialArt : int
{
    Orthotropic = 0,  ///< Holz: Faser (x) und quer dazu (y) verschieden
    Isotropic,        ///< in jeder Richtung gleich: Glas, Acryl, Metall
};

/// Ein Werkstoff. Bei `Isotrop` gelten nur `dichte`, `ex` (E) und `nuxy` (ν);
/// die uebrigen Groessen folgen daraus (`vervollstaendigt`).
struct Material
{
    std::string name;  ///< wie die Teile es nennen; im Bauplan eindeutig
    MaterialArt art = MaterialArt::Orthotropic;
    double density = 0.0;  ///< kg/m³
    double ex = 0.0;      ///< Pa, in Faserrichtung
    double ey = 0.0;      ///< Pa, quer zur Faser in der Ebene
    double gxy = 0.0;     ///< Pa, Schub in der Ebene
    double gxz = 0.0;     ///< Pa, Querschub (Reissner-Mindlin)
    double gyz = 0.0;     ///< Pa, Querschub
    double nuxy = 0.0;    ///< Querzahl
    /// Verlustfaktor η des Werkstoffs; 0 = keine Angabe (dann gilt, was die
    /// Rechnung fuer den Koerper festlegt).
    double lossFactor = 0.0;
    std::string source;  ///< woher die Werte stammen

    [[nodiscard]] bool operator==(const Material&) const = default;
};

/// Ein isotroper Werkstoff mit allen Groessen: G = E / (2 (1 + ν)).
[[nodiscard]] inline Material completed(Material m)
{
    if (m.art != MaterialArt::Isotropic) return m;
    m.ey = m.ex;
    m.gxy = m.ex / (2.0 * (1.0 + m.nuxy));
    m.gxz = m.gxy;
    m.gyz = m.gxy;
    return m;
}

/// Werte auf einem gleichmaessigen Raster, zeilenweise (x innen, y aussen).
/// NaN = an dieser Stelle kein Wert (ausserhalb des Umrisses).
struct Grid
{
    Point2 originPoint;       ///< die Mitte der Zelle (0, 0)
    double step = 0.0;  ///< m
    int nx = 0;
    int ny = 0;
    std::vector<double> values;  ///< nx·ny Werte

    [[nodiscard]] bool isEmpty() const { return nx <= 0 || ny <= 0 || values.empty(); }
    [[nodiscard]] double an(int i, int j) const { return values[static_cast<std::size_t>(j) * nx + i]; }

    /// Der Wert an `p`, bilinear zwischen den vier Nachbarn; fehlt einer (NaN),
    /// zaehlen nur die vorhandenen. NaN = kein Nachbar hat einen Wert oder `p`
    /// liegt mehr als eine Zelle ausserhalb.
    [[nodiscard]] double valueAt(Point2 p) const
    {
        if (isEmpty() || step <= 0.0) return std::numeric_limits<double>::quiet_NaN();
        const double fx = (p.x - originPoint.x) / step;
        const double fy = (p.y - originPoint.y) / step;
        if (fx < -1.0 || fy < -1.0 || fx > nx || fy > ny) return std::numeric_limits<double>::quiet_NaN();
        const int i0 = static_cast<int>(std::floor(fx));
        const int j0 = static_cast<int>(std::floor(fy));
        const double tx = fx - i0;
        const double ty = fy - j0;
        double sum = 0.0;
        double weights = 0.0;
        for (int dj = 0; dj <= 1; ++dj)
        {
            for (int di = 0; di <= 1; ++di)
            {
                const int i = std::clamp(i0 + di, 0, nx - 1);
                const int j = std::clamp(j0 + dj, 0, ny - 1);
                const double w = (di ? tx : 1.0 - tx) * (dj ? ty : 1.0 - ty);
                const double v = an(i, j);
                if (std::isnan(v) || w <= 0.0) continue;
                sum += w * v;
                weights += w;
            }
        }
        return weights > 0.0 ? sum / weights : std::numeric_limits<double>::quiet_NaN();
    }

    [[nodiscard]] bool operator==(const Grid& o) const
    {
        // NaN ist nie gleich NaN — fuer den Vergleich der Datei zaehlt „beide leer"
        if (!(originPoint == o.originPoint) || step != o.step || nx != o.nx || ny != o.ny) return false;
        if (values.size() != o.values.size()) return false;
        for (std::size_t k = 0; k < values.size(); ++k)
        {
            if (std::isnan(values[k]) && std::isnan(o.values[k])) continue;
            if (values[k] != o.values[k]) return false;
        }
        return true;
    }
};

/// Die Platte: Umriss, Material, Faserrichtung, Dicke.
struct Plate
{
    std::string material;
    /// Winkel der Faser gegen die x-Achse, Grad, gegen den Uhrzeiger.
    double grainAngleDegrees = 0.0;
    /// Geschlossener Umriss (der erste Punkt wird nicht wiederholt).
    std::vector<Point2> outline;
    /// Dicke in m, wo das Raster keinen Wert hat (oder ohne Raster ueberall).
    double thickness = 0.0;
    Grid thicknessGrid;  ///< leer = ueberall `dicke`
    /// Loecher (seit Fassung 4, KQ7 a): je Loch ein geschlossener Innenumriss (der erste Punkt wird
    /// nicht wiederholt), ganz im Umriss, keines beruehrt ein anderes. Im Loch gibt es keine Platte:
    /// das Netz spart es aus, sein Rand ist frei, es strahlt nicht und wiegt nichts. Leisten enden
    /// am Lochrand.
    std::vector<std::vector<Point2>> holes;

    /// Die Dicke an `p` in m.
    [[nodiscard]] double thicknessAt(Point2 p) const
    {
        const double v = thicknessGrid.valueAt(p);
        return std::isnan(v) ? thickness : v;
    }

    [[nodiscard]] bool operator==(const Plate&) const = default;
};

/// Eine Leiste auf der Platte: Rippe oder Steg.
struct Rib
{
    std::string name;
    std::string material;
    std::vector<Point2> line;   ///< die Mittellinie, mindestens zwei Punkte
    std::vector<double> height;   ///< m, je Punkt der Linie, ueber der Platte
    std::vector<double> width;  ///< m, je Punkt der Linie

    [[nodiscard]] bool operator==(const Rib&) const = default;
};

/// Wo die Saiten einer Taste den Steg treffen.
struct BridgePoint
{
    int key = 0;  ///< MIDI-Nummer (A0 = 21 … C8 = 108)
    Point2 place;
    std::string source;  ///< etwa „RT-0425 Anhang A" oder „verlaengert"
    int bridge = 0;        ///< auf welchem Steg (Stelle in `Bauplan::stege`): 0 der Hauptsteg, 1 der 4'-Steg (GZ12 a)

    [[nodiscard]] bool operator==(const BridgePoint&) const = default;
};

/// Ein Ort, an dem der Koerper gehoert wird (BM6 a): je Hoerort traegt der Koerper ein
/// Abstrahlgewicht je Mode — die Ausgaenge nach KB1 a.
struct ListeningPoint
{
    std::string name;  ///< im Bauplan eindeutig, etwa „left"
    Point2 place;        ///< m, im Bezugssystem des Bodens
    double height = 0.0;  ///< m, z ueber der Mittelflaeche der Platte (die Ebene, in der die Rechnung sie nimmt)
    std::string source;  ///< wie die Lage zustande kam

    [[nodiscard]] bool operator==(const ListeningPoint&) const = default;
};

/// Die Rueckseite der Platte im Rayleigh-Integral (HU4 a, S160): ohne Schallwand strahlt auch die
/// Unterseite, mit umgekehrtem Vorzeichen, und erreicht den Hoerort ueber den naechsten Randpunkt —
/// in der Platte bis zum Rand, die Randtiefe hinab und wieder hinauf, dann zum Hoerort. Bei tiefen
/// Frequenzen loescht sie die fernen Anteile der Vorderseite aus (akustischer Kurzschluss); oberhalb
/// `schattenHz` wird sie mit 1/(1 + j f/schattenHz) abgeschattet (Beugung ueber den Rand).
/// `randtiefe` 0 = keine Rueckseite, wie die Platte in der Schallwand (BM6 a).
struct BackSide
{
    double rimDepth = 0.0;   ///< m, Tiefe des Rands (der Zarge) unter der Platte; 0 = aus
    double shadowHz = 0.0;  ///< Hz, ab hier faellt die Rueckseite mit erster Ordnung; 0 = kein Schatten
    std::string source;       ///< wie die Werte zustande kamen

    [[nodiscard]] bool an() const { return rimDepth > 0.0; }
    [[nodiscard]] bool operator==(const BackSide&) const = default;
};

/// Eine Oeffnung des Hohlraums, die nicht in der Platte liegt (seit Fassung 5; KQ17 a, S197) — etwa die
/// Oeffnungen in der Schale einer Harfe. Sie ist in der Platte nicht ausgespart; ihre Luft tritt wie die
/// eines Lochs der Platte nach aussen.
struct Opening
{
    Point2 place;             ///< Lage in der Ebene der Platte, m
    double height = 0.0;     ///< m ueber der Platte (wie beim Hoerort); negativ = hinter der Platte
    double area = 0.0;   ///< m²
    double lip = 0.0;     ///< m: Laenge der Oeffnung durch die Wand (ohne Muendungskorrektur)
    std::string source;
    /// m: Ausdehnung laengs y (seit Fassung 11, KQ71 a); die Oeffnung ist dann ein Rechteck `laenge` × `flaeche` /
    /// `laenge` (quer). 0 = nicht angegeben (das Modell `Geometrie` braucht sie; im Rohr gilt der Druck dann an ihrem Ort).
    double length = 0.0;

    [[nodiscard]] bool operator==(const Opening&) const = default;
};

/// Wie die Luft in den Oeffnungen gerechnet wird (seit Fassung 11; KQ71 a, S218).
enum class OpeningModel : int
{
    /// je Loch und Oeffnung eine eigene Masse mit `Hohlraum::muendung`, Verlust nach Anteilen mit `Hohlraum::guete`
    /// und `Rohr::guete` (KQ63 a) — wie bis Fassung 10
    MouthOpening = 0,
    /// die Oeffnungen als Kolben aus ihrer Geometrie: die mitbewegte Luft aussen als Matrix (sie belasten sich
    /// gegenseitig), der Strahlungswiderstand als Matrix, dazu `Hohlraum::innen` (Harfenbericht §24.2, §25.6; Probe
    /// `proben/2026-11-23_S218_harfe_matrix_koerper.py`). Nur im Rohr und nur mit Oeffnungen ausserhalb der Platte.
    Geometry,
};

/// Wohin die Oeffnungen strahlen, im Modell `Geometrie` (seit Fassung 11; KQ71 a).
enum class OpeningEnvironment : int
{
    Wall = 0,  ///< Kolben in einer grossen Wand (der Kasten selbst; Bell 1988: Helmholtz frei 187, im Sand 190 Hz)
    Free,      ///< Kolben im freien Raum (ohne Schallwand)
};

/// Eine gemessene Guete (seit Fassung 11).
struct QFactorPoint
{
    double hz = 0.0;
    double q = 0.0;

    [[nodiscard]] bool operator==(const QFactorPoint&) const = default;
};

/// Der innere Verlust der Luft (Reibung, Waerme, nachgiebige Waende) im Modell `Geometrie` (seit Fassung 11; KQ71 a):
/// gemessene Gueten der Luftmoden mit nur den Oeffnungen `offen` (Indizes in `Hohlraum::oeffnungen`) offen. Die
/// Rechnung zieht davon die Abstrahlung dieser Oeffnungen im Modell ab; der Rest (1/Q, linear ueber f, an den Enden
/// gehalten) traegt jede Mode mit ihrem Anteil der Luft.
struct InnerLoss
{
    std::vector<int> open;
    std::vector<QFactorPoint> points;  ///< nach f aufsteigend
    std::string source;

    [[nodiscard]] bool operator==(const InnerLoss&) const = default;
};

/// Wie die Luft im Hohlraum gerechnet wird (seit Fassung 10; KQ59 a, S215).
enum class CavityKind : int
{
    SinglePressure = 0,  ///< ein Druck fuer den ganzen Hohlraum (Helmholtz) — wie bis Fassung 9
    Tube,          ///< der Druck laengs y wie in einem Rohr mit veraenderlichem Querschnitt, beide Enden zu
};

/// Ein Querschnitt des Rohrs an der Stelle y (seit Fassung 10; KQ61 a).
struct CrossSection
{
    double y = 0.0;        ///< m, im Bezugssystem der Platte
    double area = 0.0;  ///< m²

    [[nodiscard]] bool operator==(const CrossSection&) const = default;
};

/// Die Luft des Hohlraums als Rohr laengs y (seit Fassung 10; KQ59 a, KQ61 a, KQ63 a, S215). Zwischen zwei
/// Querschnitten linear; das Rohr reicht vom ersten bis zum letzten, beide Enden sind zu. Das Integral der Flaeche
/// ueber y ist das Volumen des Hohlraums (auf 1 %). Ein Rohr kennt keine Quermoden: es gilt, solange die Wellenlaenge
/// gross gegen die Breite ist.
struct Tube
{
    std::vector<CrossSection> crossSections;  ///< nach y aufsteigend, mindestens zwei
    /// Guete der Luft laengs im Rohr (Reibung und Waerme an den Waenden): ihr Anteil am Verlustfaktor einer Mode ist
    /// Anteil der Bewegungsenergie der Luft laengs / Guete (KQ63 a); die Luft in den Oeffnungen traegt `Hohlraum::guete`.
    double qFactor = 30.0;
    std::string source;  ///< wie die Werte zustande kamen

    [[nodiscard]] bool operator==(const Tube&) const = default;

    /// Das Volumen aus den Querschnitten (Trapez).
    [[nodiscard]] double volumeM3() const
    {
        double v = 0.0;
        for (std::size_t k = 1; k < crossSections.size(); ++k)
            v += 0.5 * (crossSections[k].area + crossSections[k - 1].area) * (crossSections[k].y - crossSections[k - 1].y);
        return v;
    }

    /// Die Flaeche an der Stelle y (linear; vor dem ersten und nach dem letzten Querschnitt dessen Flaeche).
    [[nodiscard]] double areaAt(double y) const
    {
        if (crossSections.empty()) return 0.0;
        if (y <= crossSections.front().y) return crossSections.front().area;
        for (std::size_t k = 1; k < crossSections.size(); ++k)
        {
            if (y <= crossSections[k].y)
            {
                const CrossSection& a = crossSections[k - 1];
                const CrossSection& b = crossSections[k];
                const double t = (y - a.y) / (b.y - a.y);
                return a.area + t * (b.area - a.area);
            }
        }
        return crossSections.back().area;
    }
};

/// Der Hohlraum hinter der Platte (seit Fassung 4; F-K1 a, KQ8 a, S196): die Luft im Kasten oder in
/// der Schale, die ueber die Loecher der Platte und ueber die `oeffnungen` (seit Fassung 5) nach aussen
/// tritt. `volumen` 0 = keiner — dann rechnet die Platte allein wie bis Fassung 3. Die Rechnung steht in
/// `Luftraum.hpp`.
struct Cavity
{
    double volumeM3 = 0.0;   ///< m³; 0 = aus
    /// Muendungskorrektur je Loch in Radien des flaechengleichen Kreises, innen und aussen zusammen
    /// (ein Loch in einer duennen grossen Wand: 2 · 8/(3π) ≈ 1,7).
    double mouthOpening = 1.7;
    /// Guete der Luft in den Loechern und Oeffnungen (Verlust durch Reibung und Abstrahlung): ihr Anteil am
    /// Verlustfaktor einer Mode ist Anteil der Bewegungsenergie in dieser Luft / Guete.
    double qFactor = 30.0;
    std::string source;     ///< wie die Werte zustande kamen
    /// Oeffnungen ausserhalb der Platte (seit Fassung 5, KQ17 a); dieselbe Muendungskorrektur wie die Loecher.
    std::vector<Opening> openings;
    /// seit Fassung 10 (KQ59 a); Vorgabe ein Druck wie bis Fassung 9
    CavityKind art = CavityKind::SinglePressure;
    Tube tube;  ///< seit Fassung 10; gilt nur mit `art` Rohr
    /// seit Fassung 11 (KQ71 a); Vorgabe die Muendungskorrektur wie bis Fassung 10. Mit `Geometrie` gelten
    /// `muendung`, `guete` und `rohr.guete` nicht.
    OpeningModel model = OpeningModel::MouthOpening;
    OpeningEnvironment environment = OpeningEnvironment::Wall;  ///< seit Fassung 11; gilt nur mit `Geometrie`
    InnerLoss inner;                                  ///< seit Fassung 11; gilt nur mit `Geometrie`

    [[nodiscard]] bool an() const { return volumeM3 > 0.0; }
    [[nodiscard]] bool asTube() const { return an() && art == CavityKind::Tube; }
    [[nodiscard]] bool fromGeometry() const { return asTube() && model == OpeningModel::Geometry; }
    [[nodiscard]] bool operator==(const Cavity&) const = default;
};

/// Die modale Daempfung α(f) = a f² + b f + c in 1/s, f in Hz (RT-0425 Gl. 1, gelesen als Polynom in f —
/// Befund S148). Seit HU4-1 a (S160) eine Eingabe des Bauplans: der Steinway D traegt c = 4,5 1/s, damit die
/// tiefsten Moden die an Resonanzboeden gemessenen 1–3 % erreichen (Ege, Boutillon & Rebillat 2013, Mittel
/// 2,3 %) — RT-0425 mit c = 0 gibt dort 1,1 %. Fuer einen Werkstoff mit eigenem Verlustfaktor (> 0) gilt
/// sein Wert statt des Gesetzes (DM1 a, `verlustfaktorAusAnteilen`).
struct Damping
{
    double a = 2.0e-5;
    double b = 0.07;
    double c = 0.0;
    std::string source;  ///< wie die Werte zustande kamen

    [[nodiscard]] double alpha(double frequencyHz) const { return a * frequencyHz * frequencyHz + b * frequencyHz + c; }
    /// Verlustfaktor η = α / (2π f).
    [[nodiscard]] double lossFactor(double frequencyHz) const
    {
        return frequencyHz > 0.0 ? alpha(frequencyHz) / (2.0 * std::numbers::pi * frequencyHz) : 0.0;
    }

    [[nodiscard]] bool operator==(const Damping&) const = default;
};

/// Der aeussere Rand der Platte (seit Fassung 6; KQ18 a, S198). `Eingespannt`: w und beide Drehungen
/// gehalten — wie bis Fassung 5. `Elastisch`: w gehalten, gegen die Drehung um die Randlinie haelt eine
/// Feder `drehfeder` in N (= N m/rad je m Rand), ein Wert fuer den ganzen Rand; 0 = der Rand nur
/// gestuetzt. So liegt ein Boden, der zwischen Leisten auf einer nachgiebigen Schale sitzt (Harfe:
/// Bell 1988 Abb. 2.6). Der Rand eines Lochs ist immer frei.
///
/// `abschnitte` (seit Fassung 7; KQ20 a): Stuecke des Umrisses mit eigenem Halt. In einem Abschnitt ist die
/// Auslenkung nicht gehalten; gegen sie haelt die `wegfeder`, gegen die Drehung um die Randlinie die
/// `drehfeder` (beide 0 = das Stueck ist frei). Der Rest des Rands traegt `halt`. Ein Knoten, an dem ein
/// Abschnitt an den uebrigen Rand stoesst, ist gehalten wie der uebrige Rand.
struct RimSection
{
    std::string name;
    /// Kanten des Umrisses, beide eingeschlossen: Kante k laeuft vom Punkt k zum Punkt k + 1 (die letzte
    /// zurueck zum Punkt 0)
    int edgeFrom = 0, edgeTo = 0;
    double translationSpring = 0.0;   ///< N/m² (= N/m je m Rand), gegen w
    double torsionSpring = 0.0;  ///< N (= N m/rad je m Rand), gegen die Drehung um die Randlinie
    std::string source;

    [[nodiscard]] bool operator==(const RimSection&) const = default;
};

struct Rim
{
    enum class Support : int
    {
        Clamped = 0,
        Elastic,
    };
    Support support = Support::Clamped;
    double torsionSpring = 0.0;  ///< N; nur mit `Elastisch`
    std::string source;      ///< wie der Wert zustande kam
    std::vector<RimSection> sections;  ///< seit Fassung 7; leer = der ganze Rand traegt `halt`

    [[nodiscard]] bool isElastic() const { return support == Support::Elastic; }
    [[nodiscard]] bool operator==(const Rim&) const = default;
};

/// Wie Leisten zaehlen, die an einem Punkt uebereinander liegen (seit Fassung 8; KQ31-1 a, S206). Die
/// Reihenfolge ist die des Bauplans: erst die Stege, dann die Rippen, je in ihrer Folge.
/// `NurDieErste`: an dem Punkt zaehlt nur die erste Leiste (der Steg geht vor) — die Rechnung bis Fassung 7;
/// eine weitere Leiste dort ist verdeckt, ihre Hoehe fehlt in Steife und Masse der Rechnung.
/// `Addieren`: die Hoehen aller Leisten an dem Punkt zaehlen zusammen; Werkstoff und Faserrichtung sind die
/// der ersten (so liegen bei der Harfe Deck- und Zugleiste beidseits des Bodens auf derselben Linie).
enum class RibStacking : int
{
    OnlyFirst = 0,
    Add,
};

/// Eine Feder an einem Punkt der Platte gegen ihre Auslenkung w (seit Fassung 9; KQ46 a, S210) — etwa die
/// Laengssteife einer Saite an ihrer Oese (Harfe: der Koerper ist die besaitete Harfe). Die Feder haelt den
/// Punkt gegen festen Grund; sie hat keine Masse. `verlustfaktor` (KQ49 a): der Anteil der Verformungsenergie
/// einer Mode, der in der Feder steckt, traegt diesen Verlustfaktor statt den der Platte; 0 = ohne Verlust.
struct PointSpring
{
    Point2 place;                  ///< m, im Umriss und in keinem Loch
    double stiffness = 0.0;         ///< N/m
    double lossFactor = 0.0;  ///< η der Feder; 0 = ohne Verlust
    std::string source;          ///< wie die Werte zustande kamen

    [[nodiscard]] bool operator==(const PointSpring&) const = default;
};

struct BuildPlan
{
    std::string title;
    std::string description;
    std::string source;
    std::vector<Material> materials;
    Plate plate;
    std::vector<Rib> ribs;
    std::vector<Rib> bridges;
    std::vector<BridgePoint> bridgePoints;  ///< Steg fuer Steg, darin nach Taste aufsteigend
    std::vector<ListeningPoint> listeningPoints;      ///< seit Fassung 2; leer = keiner
    BackSide backSide;              ///< seit Fassung 3; Vorgabe aus (Schallwand)
    Damping damping;                ///< seit Fassung 3; Vorgabe RT-0425 Gl. 1 (c = 0)
    Cavity cavity;                  ///< seit Fassung 4; Vorgabe aus (die Platte allein)
    Rim rim;                          ///< seit Fassung 6; Vorgabe eingespannt
    /// seit Fassung 8; Vorgabe nur die erste (wie bis Fassung 7)
    RibStacking ribStacking = RibStacking::OnlyFirst;
    std::vector<PointSpring> pointSprings;  ///< seit Fassung 9; leer = keine

    [[nodiscard]] bool operator==(const BuildPlan&) const = default;
};

/// Der naechste Punkt des geschlossenen Umrisses zu `p` und sein Abstand (auf den Kanten des Polygons).
struct RimPoint
{
    Point2 point;
    double distance = 0.0;
};

/// Die Kante des geschlossenen Umrisses, die `p` am naechsten liegt (Kante k: Punkt k → k + 1); −1 ohne Umriss.
[[nodiscard]] inline int nearestOutlineEdge(const std::vector<Point2>& outline, Point2 p)
{
    int best = -1;
    double distance = std::numeric_limits<double>::infinity();
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        const double t = length2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length2, 0.0, 1.0) : 0.0;
        const double d = std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
        if (d < distance)
        {
            distance = d;
            best = static_cast<int>(k);
        }
    }
    return best;
}

/// Der Abschnitt des Rands, zu dem die Kante `kante` des Umrisses gehoert; nullptr = keiner.
[[nodiscard]] inline const RimSection* sectionOfEdge(const Rim& rim, int edge)
{
    for (const RimSection& a : rim.sections)
        if (edge >= a.edgeFrom && edge <= a.edgeTo) return &a;
    return nullptr;
}

[[nodiscard]] inline RimPoint nearestRimPoint(const std::vector<Point2>& outline, Point2 p)
{
    RimPoint best{p, std::numeric_limits<double>::infinity()};
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        double t = length2 > 0.0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / length2 : 0.0;
        t = std::clamp(t, 0.0, 1.0);
        const Point2 q{a.x + t * dx, a.y + t * dy};
        const double d = std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y));
        if (d < best.distance) best = {q, d};
    }
    return best;
}

// --- Geometrie -------------------------------------------------------------------

/// Der Werkstoff dieses Namens; nullptr = gibt es nicht.
[[nodiscard]] inline const Material* findMaterial(const BuildPlan& plan, const std::string& name)
{
    for (const Material& m : plan.materials)
    {
        if (m.name == name) return &m;
    }
    return nullptr;
}

/// Die Flaeche eines geschlossenen Umrisses (Gausssche Trapezformel), immer positiv.
[[nodiscard]] inline double area(const std::vector<Point2>& outline)
{
    double doubled = 0.0;
    const std::size_t n = outline.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[(k + 1) % n];
        doubled += a.x * b.y - b.x * a.y;
    }
    return std::abs(doubled) / 2.0;
}

/// Liegt `p` im geschlossenen Umriss? (gerade-ungerade-Regel)
[[nodiscard]] inline bool inner(const std::vector<Point2>& outline, Point2 p)
{
    bool inside = false;
    const std::size_t n = outline.size();
    for (std::size_t k = 0, l = n - 1; k < n; l = k++)
    {
        const Point2& a = outline[k];
        const Point2& b = outline[l];
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) inside = !inside;
    }
    return inside;
}

/// Liegt `p` in einem der Loecher?
[[nodiscard]] inline bool inHole(const std::vector<std::vector<Point2>>& holes, Point2 p)
{
    for (const auto& hole : holes)
    {
        if (inner(hole, p)) return true;
    }
    return false;
}

/// Die Flaeche der Platte in m²: der Umriss ohne die Loecher.
[[nodiscard]] inline double area(const Plate& plate)
{
    double f = area(plate.outline);
    for (const auto& hole : plate.holes) f -= area(hole);
    return f;
}

/// Schneiden sich die Strecken a–b und c–d (auch nur in einem Endpunkt)?
[[nodiscard]] inline bool intersect(Point2 a, Point2 b, Point2 c, Point2 d)
{
    const auto side = [](Point2 p, Point2 q, Point2 r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };
    const double s1 = side(a, b, c), s2 = side(a, b, d), s3 = side(c, d, a), s4 = side(c, d, b);
    if (((s1 > 0.0 && s2 < 0.0) || (s1 < 0.0 && s2 > 0.0)) && ((s3 > 0.0 && s4 < 0.0) || (s3 < 0.0 && s4 > 0.0))) return true;
    const auto between = [](Point2 p, Point2 q, Point2 r) {
        return std::min(p.x, q.x) <= r.x && r.x <= std::max(p.x, q.x) && std::min(p.y, q.y) <= r.y && r.y <= std::max(p.y, q.y);
    };
    return (s1 == 0.0 && between(a, b, c)) || (s2 == 0.0 && between(a, b, d)) || (s3 == 0.0 && between(c, d, a)) ||
           (s4 == 0.0 && between(c, d, b));
}

/// Schneiden oder beruehren sich zwei geschlossene Umrisse an ihren Kanten?
[[nodiscard]] inline bool edgesIntersect(const std::vector<Point2>& u, const std::vector<Point2>& v)
{
    for (std::size_t k = 0; k < u.size(); ++k)
    {
        for (std::size_t l = 0; l < v.size(); ++l)
        {
            if (intersect(u[k], u[(k + 1) % u.size()], v[l], v[(l + 1) % v.size()])) return true;
        }
    }
    return false;
}

/// Der kuerzeste Abstand von `p` zu einem Linienzug, in m; unendlich bei leerem Zug.
[[nodiscard]] inline double distanceToLine(Point2 p, const std::vector<Point2>& line)
{
    double best = std::numeric_limits<double>::infinity();
    if (line.size() == 1) return std::hypot(p.x - line[0].x, p.y - line[0].y);
    for (std::size_t k = 0; k + 1 < line.size(); ++k)
    {
        const Point2& a = line[k];
        const Point2& b = line[k + 1];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double length2 = dx * dx + dy * dy;
        const double t = length2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / length2, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy)));
    }
    return best;
}

/// Die Laenge eines Linienzugs in m.
[[nodiscard]] inline double length(const std::vector<Point2>& line)
{
    double sum = 0.0;
    for (std::size_t k = 0; k + 1 < line.size(); ++k) sum += std::hypot(line[k + 1].x - line[k].x, line[k + 1].y - line[k].y);
    return sum;
}

/// Die Masse einer Leiste in kg: je Stueck Laenge mal mittlerer Querschnitt mal Dichte.
[[nodiscard]] inline double mass(const Rib& rib, double density)
{
    double sum = 0.0;
    for (std::size_t k = 0; k + 1 < rib.line.size(); ++k)
    {
        const double l = std::hypot(rib.line[k + 1].x - rib.line[k].x, rib.line[k + 1].y - rib.line[k].y);
        const double q0 = rib.height[k] * rib.width[k];
        const double q1 = rib.height[k + 1] * rib.width[k + 1];
        sum += l * (q0 + q1) / 2.0;
    }
    return sum * density;
}

/// Die Masse der Platte in kg: die Dicke auf einem Raster von `schritt` Metern
/// ueber den Umriss summiert.
[[nodiscard]] inline double plateMass(const BuildPlan& plan, double step = 0.005)
{
    const Material* m = findMaterial(plan, plan.plate.material);
    if (!m || plan.plate.outline.size() < 3 || step <= 0.0) return 0.0;
    double xmin = plan.plate.outline[0].x, xmax = xmin, ymin = plan.plate.outline[0].y, ymax = ymin;
    for (const Point2& p : plan.plate.outline)
    {
        xmin = std::min(xmin, p.x);
        xmax = std::max(xmax, p.x);
        ymin = std::min(ymin, p.y);
        ymax = std::max(ymax, p.y);
    }
    double volumeM3 = 0.0;
    for (double y = ymin + step / 2.0; y < ymax; y += step)
    {
        for (double x = xmin + step / 2.0; x < xmax; x += step)
        {
            if (inner(plan.plate.outline, {x, y}) && !inHole(plan.plate.holes, {x, y}))
                volumeM3 += plan.plate.thicknessAt({x, y}) * step * step;
        }
    }
    return volumeM3 * m->density;
}

/// Die Masse des ganzen Bodens in kg: Platte, Rippen, Stege.
[[nodiscard]] inline double mass(const BuildPlan& plan)
{
    double sum = plateMass(plan);
    for (const auto* ribList : {&plan.ribs, &plan.bridges})
    {
        for (const Rib& l : *ribList)
        {
            if (const Material* m = findMaterial(plan, l.material)) sum += mass(l, m->density);
        }
    }
    return sum;
}

/// Was an einem Bauplan nicht stimmt, je Befund ein Satz; leer = in Ordnung.
/// Geprueft: Materialien eindeutig und mit positiven Werten, jedes genannte
/// Material vorhanden, Umriss mit mindestens drei Punkten und Flaeche, Dicke
/// positiv, je Leiste mindestens zwei Punkte und so viele Hoehen und Breiten
/// wie Punkte (alle positiv), Stegpunkte nach Taste aufsteigend und jede Taste einmal,
/// Hoerorte mit eindeutigem Namen und ueber der Platte; Loecher mit Flaeche, ganz im Umriss, keines
/// beruehrt ein anderes, kein Stegpunkt in einem Loch.
[[nodiscard]] inline std::vector<std::string> check(const BuildPlan& plan)
{
    std::vector<std::string> findings;
    for (std::size_t k = 0; k < plan.materials.size(); ++k)
    {
        const Material m = completed(plan.materials[k]);
        if (m.name.empty()) findings.push_back("material without name");
        for (std::size_t l = k + 1; l < plan.materials.size(); ++l)
        {
            if (plan.materials[l].name == m.name) findings.push_back("material '" + m.name + "' twice");
        }
        if (m.density <= 0.0 || m.ex <= 0.0 || m.ey <= 0.0 || m.gxy <= 0.0 || m.gxz <= 0.0 || m.gyz <= 0.0)
            findings.push_back("material '" + m.name + "': density and moduli must be positive");
        // isotrop: 0 ≤ ν < 0,5; orthotrop in der Ebene: 1 − ν_xy·ν_yx > 0 mit ν_yx = ν_xy·Ey/Ex
        const bool nuGood = m.art == MaterialArt::Isotropic
                               ? m.nuxy >= 0.0 && m.nuxy < 0.5
                               : m.nuxy >= 0.0 && m.ex > 0.0 && m.nuxy * m.nuxy * m.ey / m.ex < 1.0;
        if (!nuGood) findings.push_back("material '" + m.name + "': poisson ratio out of range");
        if (m.lossFactor < 0.0) findings.push_back("material '" + m.name + "': loss factor negative");
    }
    if (!findMaterial(plan, plan.plate.material)) findings.push_back("plate: material '" + plan.plate.material + "' unknown");
    if (plan.plate.outline.size() < 3 || area(plan.plate.outline) <= 0.0) findings.push_back("plate: outline needs three points and an area");
    if (plan.plate.thickness <= 0.0) findings.push_back("plate: thickness must be positive");
    const Grid& r = plan.plate.thicknessGrid;
    if (!r.isEmpty() && (r.step <= 0.0 || r.values.size() != static_cast<std::size_t>(r.nx) * r.ny))
        findings.push_back("plate: thickness grid has the wrong size");
    for (const double v : r.values)
    {
        if (!std::isnan(v) && v <= 0.0)
        {
            findings.push_back("plate: thickness grid has a value that is not positive");
            break;
        }
    }
    for (std::size_t k = 0; k < plan.plate.holes.size(); ++k)
    {
        const auto& hole = plan.plate.holes[k];
        const std::string who = "plate: hole " + std::to_string(k + 1);
        if (hole.size() < 3 || area(hole) <= 0.0)
        {
            findings.push_back(who + " needs three points and an area");
            continue;
        }
        bool inside = !edgesIntersect(hole, plan.plate.outline);
        for (const Point2& p : hole) inside = inside && inner(plan.plate.outline, p);
        if (!inside) findings.push_back(who + " must lie inside the outline");
        for (std::size_t l = k + 1; l < plan.plate.holes.size(); ++l)
        {
            const auto& otherOne = plan.plate.holes[l];
            if (otherOne.size() < 3) continue;
            if (edgesIntersect(hole, otherOne) || inner(otherOne, hole[0]) || inner(hole, otherOne[0]))
                findings.push_back(who + " touches hole " + std::to_string(l + 1));
        }
    }
    for (const BridgePoint& s : plan.bridgePoints)
    {
        if (inHole(plan.plate.holes, s.place))
        {
            findings.push_back("bridge points: key " + std::to_string(s.key) + " lies in a hole");
            break;
        }
    }
    const auto checkRibs = [&](const std::vector<Rib>& ribList, const std::string& art) {
        for (const Rib& l : ribList)
        {
            const std::string who = art + " '" + l.name + "'";
            if (!findMaterial(plan, l.material)) findings.push_back(who + ": material '" + l.material + "' unknown");
            if (l.line.size() < 2) findings.push_back(who + ": line needs two points");
            if (l.height.size() != l.line.size() || l.width.size() != l.line.size())
            {
                findings.push_back(who + ": height and width need one value per point");
                continue;
            }
            for (std::size_t k = 0; k < l.line.size(); ++k)
            {
                if (l.height[k] < 0.0 || l.width[k] <= 0.0)
                {
                    findings.push_back(who + ": height must not be negative, width must be positive");
                    break;
                }
            }
        }
    };
    checkRibs(plan.ribs, "rib");
    checkRibs(plan.bridges, "bridge");
    for (std::size_t k = 1; k < plan.bridgePoints.size(); ++k)
    {
        const BridgePoint &before = plan.bridgePoints[k - 1], &da = plan.bridgePoints[k];
        if (da.bridge < before.bridge || (da.bridge == before.bridge && da.key <= before.key))
        {
            findings.push_back("bridge points: bridge by bridge, keys must ascend, each once");
            break;
        }
    }
    for (const BridgePoint& s : plan.bridgePoints)
        if (s.bridge < 0 || (s.bridge > 0 && static_cast<std::size_t>(s.bridge) >= plan.bridges.size()))
        {
            findings.push_back("bridge points: key " + std::to_string(s.key) + " lies on bridge " + std::to_string(s.bridge) + ", which is missing");
            break;
        }
    for (std::size_t k = 0; k < plan.listeningPoints.size(); ++k)
    {
        const ListeningPoint& h = plan.listeningPoints[k];
        if (h.name.empty()) findings.push_back("listening point without name");
        for (std::size_t l = k + 1; l < plan.listeningPoints.size(); ++l)
        {
            if (plan.listeningPoints[l].name == h.name) findings.push_back("listening point '" + h.name + "' twice");
        }
        // auf der Platte oder darunter gibt es kein Rayleigh-Integral (Halbraum ueber der Platte)
        if (!(h.height > 0.0)) findings.push_back("listening point '" + h.name + "': must lie above the plate");
    }
    if (plan.backSide.rimDepth < 0.0) findings.push_back("backside: rim depth must not be negative");
    if (plan.backSide.shadowHz < 0.0) findings.push_back("backside: shadow frequency must not be negative");
    if (plan.damping.a < 0.0 || plan.damping.b < 0.0 || plan.damping.c < 0.0)
        findings.push_back("damping: a, b and c must not be negative");
    if (plan.cavity.volumeM3 < 0.0) findings.push_back("cavity: volume must not be negative");
    if (plan.cavity.mouthOpening < 0.0) findings.push_back("cavity: end correction must not be negative");
    if (!(plan.cavity.qFactor > 0.0)) findings.push_back("cavity: quality factor must be positive");
    for (const Opening& o : plan.cavity.openings)
    {
        if (!(o.area > 0.0)) findings.push_back("cavity: the area of an opening must be positive");
        if (o.lip < 0.0) findings.push_back("cavity: the lip length of an opening must not be negative");
    }
    if (!plan.cavity.an() && !plan.cavity.openings.empty()) findings.push_back("cavity: openings need a volume");
    if (plan.cavity.art == CavityKind::Tube)
    {
        // KQ59 a, KQ61 a: das Rohr laengs y
        const Tube& r = plan.cavity.tube;
        if (!plan.cavity.an()) findings.push_back("cavity: a tube needs a volume");
        if (!(r.qFactor > 0.0)) findings.push_back("cavity tube: quality factor must be positive");
        if (r.crossSections.size() < 2) findings.push_back("cavity tube: needs two sections");
        bool good = true;
        for (std::size_t k = 0; k < r.crossSections.size(); ++k)
        {
            if (!(r.crossSections[k].area > 0.0)) good = false;
            if (k > 0 && !(r.crossSections[k].y > r.crossSections[k - 1].y)) good = false;
        }
        if (!good) findings.push_back("cavity tube: sections need ascending y and a positive area");
        else if (r.crossSections.size() >= 2 && plan.cavity.an() && std::abs(r.volumeM3() / plan.cavity.volumeM3 - 1.0) > 0.01)
            findings.push_back("cavity tube: the sections must hold the volume of the cavity (within 1 %)");
        if (good && r.crossSections.size() >= 2)
        {
            const double from = r.crossSections.front().y, to = r.crossSections.back().y;
            for (const Opening& o : plan.cavity.openings)
                if (o.place.y < from || o.place.y > to) findings.push_back("cavity tube: an opening lies outside the tube");
        }
    }
    for (const Opening& o : plan.cavity.openings)
        if (o.length < 0.0) findings.push_back("cavity: the length of an opening must not be negative");
    if (plan.cavity.model == OpeningModel::Geometry)
    {
        // KQ71 a: Kolben aus der Geometrie — nur im Rohr, nur Oeffnungen ausserhalb der Platte, jede mit Laenge
        const Cavity& h = plan.cavity;
        if (h.art != CavityKind::Tube) findings.push_back("cavity: the opening model 'geometry' needs a tube");
        if (!plan.plate.holes.empty()) findings.push_back("cavity: the opening model 'geometry' takes no holes in the plate");
        if (h.openings.empty()) findings.push_back("cavity: the opening model 'geometry' needs openings");
        for (const Opening& o : h.openings)
            if (!(o.length > 0.0)) findings.push_back("cavity: the opening model 'geometry' needs the length of each opening");
        const InnerLoss& v = h.inner;
        if (v.open.empty() || v.points.empty()) findings.push_back("cavity inner loss: needs open openings and measured points");
        for (const int i : v.open)
            if (i < 0 || i >= static_cast<int>(h.openings.size())) findings.push_back("cavity inner loss: an open opening does not exist");
        for (std::size_t k = 0; k < v.points.size(); ++k)
            if (!(v.points[k].hz > 0.0 && v.points[k].q > 0.0) || (k > 0 && !(v.points[k].hz > v.points[k - 1].hz)))
                findings.push_back("cavity inner loss: points need ascending frequency and a positive Q");
    }
    if (plan.rim.torsionSpring < 0.0) findings.push_back("rim: rotational stiffness must not be negative");
    if (!plan.rim.isElastic() && plan.rim.torsionSpring != 0.0) findings.push_back("rim: a rotational stiffness needs the support 'elastic'");
    {
        const int edges = static_cast<int>(plan.plate.outline.size());
        std::vector<char> occupied(static_cast<std::size_t>(std::max(edges, 0)), 0);
        for (const RimSection& a : plan.rim.sections)
        {
            const std::string who = "rim section '" + a.name + "': ";
            if (a.translationSpring < 0.0 || a.torsionSpring < 0.0) findings.push_back(who + "stiffness must not be negative");
            if (a.edgeFrom < 0 || a.edgeTo < a.edgeFrom || a.edgeTo >= edges)
            {
                findings.push_back(who + "edges outside the outline");
                continue;
            }
            for (int k = a.edgeFrom; k <= a.edgeTo; ++k)
            {
                if (occupied[static_cast<std::size_t>(k)]) findings.push_back(who + "overlaps another section");
                occupied[static_cast<std::size_t>(k)] = 1;
            }
        }
        if (edges > 0 && std::all_of(occupied.begin(), occupied.end(), [](char b) { return b != 0; }))
            findings.push_back("rim: the sections must leave a part of the rim held");
    }
    for (std::size_t k = 0; k < plan.pointSprings.size(); ++k)
    {
        const PointSpring& f = plan.pointSprings[k];
        const std::string who = "point spring " + std::to_string(k + 1) + ": ";
        if (!(f.stiffness >= 0.0)) findings.push_back(who + "stiffness must not be negative");
        if (!(f.lossFactor >= 0.0)) findings.push_back(who + "loss factor must not be negative");
        if (plan.plate.outline.size() >= 3 && !inner(plan.plate.outline, f.place)) findings.push_back(who + "must lie inside the outline");
        else if (inHole(plan.plate.holes, f.place)) findings.push_back(who + "lies in a hole");
    }
    return findings;
}

}  // namespace lumi::koerper
