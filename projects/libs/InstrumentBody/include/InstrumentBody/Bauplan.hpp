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

namespace lumi::koerper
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
inline constexpr int kBauplanFassung = 12;

/// Ein Punkt der Ebene in Metern.
struct Punkt2
{
    double x = 0.0;
    double y = 0.0;

    [[nodiscard]] bool operator==(const Punkt2&) const = default;
};

enum class MaterialArt : int
{
    Orthotrop = 0,  ///< Holz: Faser (x) und quer dazu (y) verschieden
    Isotrop,        ///< in jeder Richtung gleich: Glas, Acryl, Metall
};

/// Ein Werkstoff. Bei `Isotrop` gelten nur `dichte`, `ex` (E) und `nuxy` (ν);
/// die uebrigen Groessen folgen daraus (`vervollstaendigt`).
struct Material
{
    std::string name;  ///< wie die Teile es nennen; im Bauplan eindeutig
    MaterialArt art = MaterialArt::Orthotrop;
    double dichte = 0.0;  ///< kg/m³
    double ex = 0.0;      ///< Pa, in Faserrichtung
    double ey = 0.0;      ///< Pa, quer zur Faser in der Ebene
    double gxy = 0.0;     ///< Pa, Schub in der Ebene
    double gxz = 0.0;     ///< Pa, Querschub (Reissner-Mindlin)
    double gyz = 0.0;     ///< Pa, Querschub
    double nuxy = 0.0;    ///< Querzahl
    /// Verlustfaktor η des Werkstoffs; 0 = keine Angabe (dann gilt, was die
    /// Rechnung fuer den Koerper festlegt).
    double verlustfaktor = 0.0;
    std::string quelle;  ///< woher die Werte stammen

    [[nodiscard]] bool operator==(const Material&) const = default;
};

/// Ein isotroper Werkstoff mit allen Groessen: G = E / (2 (1 + ν)).
[[nodiscard]] inline Material vervollstaendigt(Material m)
{
    if (m.art != MaterialArt::Isotrop) return m;
    m.ey = m.ex;
    m.gxy = m.ex / (2.0 * (1.0 + m.nuxy));
    m.gxz = m.gxy;
    m.gyz = m.gxy;
    return m;
}

/// Werte auf einem gleichmaessigen Raster, zeilenweise (x innen, y aussen).
/// NaN = an dieser Stelle kein Wert (ausserhalb des Umrisses).
struct Raster
{
    Punkt2 ursprung;       ///< die Mitte der Zelle (0, 0)
    double schritt = 0.0;  ///< m
    int nx = 0;
    int ny = 0;
    std::vector<double> werte;  ///< nx·ny Werte

    [[nodiscard]] bool leer() const { return nx <= 0 || ny <= 0 || werte.empty(); }
    [[nodiscard]] double an(int i, int j) const { return werte[static_cast<std::size_t>(j) * nx + i]; }

    /// Der Wert an `p`, bilinear zwischen den vier Nachbarn; fehlt einer (NaN),
    /// zaehlen nur die vorhandenen. NaN = kein Nachbar hat einen Wert oder `p`
    /// liegt mehr als eine Zelle ausserhalb.
    [[nodiscard]] double wertBei(Punkt2 p) const
    {
        if (leer() || schritt <= 0.0) return std::numeric_limits<double>::quiet_NaN();
        const double fx = (p.x - ursprung.x) / schritt;
        const double fy = (p.y - ursprung.y) / schritt;
        if (fx < -1.0 || fy < -1.0 || fx > nx || fy > ny) return std::numeric_limits<double>::quiet_NaN();
        const int i0 = static_cast<int>(std::floor(fx));
        const int j0 = static_cast<int>(std::floor(fy));
        const double tx = fx - i0;
        const double ty = fy - j0;
        double summe = 0.0;
        double gewichte = 0.0;
        for (int dj = 0; dj <= 1; ++dj)
        {
            for (int di = 0; di <= 1; ++di)
            {
                const int i = std::clamp(i0 + di, 0, nx - 1);
                const int j = std::clamp(j0 + dj, 0, ny - 1);
                const double w = (di ? tx : 1.0 - tx) * (dj ? ty : 1.0 - ty);
                const double v = an(i, j);
                if (std::isnan(v) || w <= 0.0) continue;
                summe += w * v;
                gewichte += w;
            }
        }
        return gewichte > 0.0 ? summe / gewichte : std::numeric_limits<double>::quiet_NaN();
    }

    [[nodiscard]] bool operator==(const Raster& o) const
    {
        // NaN ist nie gleich NaN — fuer den Vergleich der Datei zaehlt „beide leer"
        if (!(ursprung == o.ursprung) || schritt != o.schritt || nx != o.nx || ny != o.ny) return false;
        if (werte.size() != o.werte.size()) return false;
        for (std::size_t k = 0; k < werte.size(); ++k)
        {
            if (std::isnan(werte[k]) && std::isnan(o.werte[k])) continue;
            if (werte[k] != o.werte[k]) return false;
        }
        return true;
    }
};

/// Die Platte: Umriss, Material, Faserrichtung, Dicke.
struct Platte
{
    std::string material;
    /// Winkel der Faser gegen die x-Achse, Grad, gegen den Uhrzeiger.
    double faserWinkelGrad = 0.0;
    /// Geschlossener Umriss (der erste Punkt wird nicht wiederholt).
    std::vector<Punkt2> umriss;
    /// Dicke in m, wo das Raster keinen Wert hat (oder ohne Raster ueberall).
    double dicke = 0.0;
    Raster dickeRaster;  ///< leer = ueberall `dicke`
    /// Loecher (seit Fassung 4, KQ7 a): je Loch ein geschlossener Innenumriss (der erste Punkt wird
    /// nicht wiederholt), ganz im Umriss, keines beruehrt ein anderes. Im Loch gibt es keine Platte:
    /// das Netz spart es aus, sein Rand ist frei, es strahlt nicht und wiegt nichts. Leisten enden
    /// am Lochrand.
    std::vector<std::vector<Punkt2>> loecher;

    /// Die Dicke an `p` in m.
    [[nodiscard]] double dickeBei(Punkt2 p) const
    {
        const double v = dickeRaster.wertBei(p);
        return std::isnan(v) ? dicke : v;
    }

    [[nodiscard]] bool operator==(const Platte&) const = default;
};

/// Eine Leiste auf der Platte: Rippe oder Steg.
struct Leiste
{
    std::string name;
    std::string material;
    std::vector<Punkt2> linie;   ///< die Mittellinie, mindestens zwei Punkte
    std::vector<double> hoehe;   ///< m, je Punkt der Linie, ueber der Platte
    std::vector<double> breite;  ///< m, je Punkt der Linie

    [[nodiscard]] bool operator==(const Leiste&) const = default;
};

/// Wo die Saiten einer Taste den Steg treffen.
struct Stegpunkt
{
    int taste = 0;  ///< MIDI-Nummer (A0 = 21 … C8 = 108)
    Punkt2 ort;
    std::string quelle;  ///< etwa „RT-0425 Anhang A" oder „verlaengert"
    int steg = 0;        ///< auf welchem Steg (Stelle in `Bauplan::stege`): 0 der Hauptsteg, 1 der 4'-Steg (GZ12 a)

    [[nodiscard]] bool operator==(const Stegpunkt&) const = default;
};

/// Ein Ort, an dem der Koerper gehoert wird (BM6 a): je Hoerort traegt der Koerper ein
/// Abstrahlgewicht je Mode — die Ausgaenge nach KB1 a.
struct Hoerort
{
    std::string name;  ///< im Bauplan eindeutig, etwa „left"
    Punkt2 ort;        ///< m, im Bezugssystem des Bodens
    double hoehe = 0.0;  ///< m, z ueber der Mittelflaeche der Platte (die Ebene, in der die Rechnung sie nimmt)
    std::string quelle;  ///< wie die Lage zustande kam

    [[nodiscard]] bool operator==(const Hoerort&) const = default;
};

/// Die Rueckseite der Platte im Rayleigh-Integral (HU4 a, S160): ohne Schallwand strahlt auch die
/// Unterseite, mit umgekehrtem Vorzeichen, und erreicht den Hoerort ueber den naechsten Randpunkt —
/// in der Platte bis zum Rand, die Randtiefe hinab und wieder hinauf, dann zum Hoerort. Bei tiefen
/// Frequenzen loescht sie die fernen Anteile der Vorderseite aus (akustischer Kurzschluss); oberhalb
/// `schattenHz` wird sie mit 1/(1 + j f/schattenHz) abgeschattet (Beugung ueber den Rand).
/// `randtiefe` 0 = keine Rueckseite, wie die Platte in der Schallwand (BM6 a).
struct Rueckseite
{
    double randtiefe = 0.0;   ///< m, Tiefe des Rands (der Zarge) unter der Platte; 0 = aus
    double schattenHz = 0.0;  ///< Hz, ab hier faellt die Rueckseite mit erster Ordnung; 0 = kein Schatten
    std::string quelle;       ///< wie die Werte zustande kamen

    [[nodiscard]] bool an() const { return randtiefe > 0.0; }
    [[nodiscard]] bool operator==(const Rueckseite&) const = default;
};

/// Eine Oeffnung des Hohlraums, die nicht in der Platte liegt (seit Fassung 5; KQ17 a, S197) — etwa die
/// Oeffnungen in der Schale einer Harfe. Sie ist in der Platte nicht ausgespart; ihre Luft tritt wie die
/// eines Lochs der Platte nach aussen.
struct Oeffnung
{
    Punkt2 ort;             ///< Lage in der Ebene der Platte, m
    double hoehe = 0.0;     ///< m ueber der Platte (wie beim Hoerort); negativ = hinter der Platte
    double flaeche = 0.0;   ///< m²
    double lippe = 0.0;     ///< m: Laenge der Oeffnung durch die Wand (ohne Muendungskorrektur)
    std::string quelle;
    /// m: Ausdehnung laengs y (seit Fassung 11, KQ71 a); die Oeffnung ist dann ein Rechteck `laenge` × `flaeche` /
    /// `laenge` (quer). 0 = nicht angegeben (das Modell `Geometrie` braucht sie; im Rohr gilt der Druck dann an ihrem Ort).
    double laenge = 0.0;

    [[nodiscard]] bool operator==(const Oeffnung&) const = default;
};

/// Wie die Luft in den Oeffnungen gerechnet wird (seit Fassung 11; KQ71 a, S218).
enum class OeffnungsModell : int
{
    /// je Loch und Oeffnung eine eigene Masse mit `Hohlraum::muendung`, Verlust nach Anteilen mit `Hohlraum::guete`
    /// und `Rohr::guete` (KQ63 a) — wie bis Fassung 10
    Muendung = 0,
    /// die Oeffnungen als Kolben aus ihrer Geometrie: die mitbewegte Luft aussen als Matrix (sie belasten sich
    /// gegenseitig), der Strahlungswiderstand als Matrix, dazu `Hohlraum::innen` (Harfenbericht §24.2, §25.6; Probe
    /// `proben/2026-11-23_S218_harfe_matrix_koerper.py`). Nur im Rohr und nur mit Oeffnungen ausserhalb der Platte.
    Geometrie,
};

/// Wohin die Oeffnungen strahlen, im Modell `Geometrie` (seit Fassung 11; KQ71 a).
enum class OeffnungsUmgebung : int
{
    Wand = 0,  ///< Kolben in einer grossen Wand (der Kasten selbst; Bell 1988: Helmholtz frei 187, im Sand 190 Hz)
    Frei,      ///< Kolben im freien Raum (ohne Schallwand)
};

/// Eine gemessene Guete (seit Fassung 11).
struct GuetePunkt
{
    double hz = 0.0;
    double q = 0.0;

    [[nodiscard]] bool operator==(const GuetePunkt&) const = default;
};

/// Der innere Verlust der Luft (Reibung, Waerme, nachgiebige Waende) im Modell `Geometrie` (seit Fassung 11; KQ71 a):
/// gemessene Gueten der Luftmoden mit nur den Oeffnungen `offen` (Indizes in `Hohlraum::oeffnungen`) offen. Die
/// Rechnung zieht davon die Abstrahlung dieser Oeffnungen im Modell ab; der Rest (1/Q, linear ueber f, an den Enden
/// gehalten) traegt jede Mode mit ihrem Anteil der Luft.
struct InnererVerlust
{
    std::vector<int> offen;
    std::vector<GuetePunkt> punkte;  ///< nach f aufsteigend
    std::string quelle;

    [[nodiscard]] bool operator==(const InnererVerlust&) const = default;
};

/// Wie die Luft im Hohlraum gerechnet wird (seit Fassung 10; KQ59 a, S215).
enum class HohlraumArt : int
{
    EinDruck = 0,  ///< ein Druck fuer den ganzen Hohlraum (Helmholtz) — wie bis Fassung 9
    Rohr,          ///< der Druck laengs y wie in einem Rohr mit veraenderlichem Querschnitt, beide Enden zu
};

/// Ein Querschnitt des Rohrs an der Stelle y (seit Fassung 10; KQ61 a).
struct Querschnitt
{
    double y = 0.0;        ///< m, im Bezugssystem der Platte
    double flaeche = 0.0;  ///< m²

    [[nodiscard]] bool operator==(const Querschnitt&) const = default;
};

/// Die Luft des Hohlraums als Rohr laengs y (seit Fassung 10; KQ59 a, KQ61 a, KQ63 a, S215). Zwischen zwei
/// Querschnitten linear; das Rohr reicht vom ersten bis zum letzten, beide Enden sind zu. Das Integral der Flaeche
/// ueber y ist das Volumen des Hohlraums (auf 1 %). Ein Rohr kennt keine Quermoden: es gilt, solange die Wellenlaenge
/// gross gegen die Breite ist.
struct Rohr
{
    std::vector<Querschnitt> querschnitte;  ///< nach y aufsteigend, mindestens zwei
    /// Guete der Luft laengs im Rohr (Reibung und Waerme an den Waenden): ihr Anteil am Verlustfaktor einer Mode ist
    /// Anteil der Bewegungsenergie der Luft laengs / Guete (KQ63 a); die Luft in den Oeffnungen traegt `Hohlraum::guete`.
    double guete = 30.0;
    std::string quelle;  ///< wie die Werte zustande kamen

    [[nodiscard]] bool operator==(const Rohr&) const = default;

    /// Das Volumen aus den Querschnitten (Trapez).
    [[nodiscard]] double volumen() const
    {
        double v = 0.0;
        for (std::size_t k = 1; k < querschnitte.size(); ++k)
            v += 0.5 * (querschnitte[k].flaeche + querschnitte[k - 1].flaeche) * (querschnitte[k].y - querschnitte[k - 1].y);
        return v;
    }

    /// Die Flaeche an der Stelle y (linear; vor dem ersten und nach dem letzten Querschnitt dessen Flaeche).
    [[nodiscard]] double flaecheBei(double y) const
    {
        if (querschnitte.empty()) return 0.0;
        if (y <= querschnitte.front().y) return querschnitte.front().flaeche;
        for (std::size_t k = 1; k < querschnitte.size(); ++k)
        {
            if (y <= querschnitte[k].y)
            {
                const Querschnitt& a = querschnitte[k - 1];
                const Querschnitt& b = querschnitte[k];
                const double t = (y - a.y) / (b.y - a.y);
                return a.flaeche + t * (b.flaeche - a.flaeche);
            }
        }
        return querschnitte.back().flaeche;
    }
};

/// Der Hohlraum hinter der Platte (seit Fassung 4; F-K1 a, KQ8 a, S196): die Luft im Kasten oder in
/// der Schale, die ueber die Loecher der Platte und ueber die `oeffnungen` (seit Fassung 5) nach aussen
/// tritt. `volumen` 0 = keiner — dann rechnet die Platte allein wie bis Fassung 3. Die Rechnung steht in
/// `Luftraum.hpp`.
struct Hohlraum
{
    double volumen = 0.0;   ///< m³; 0 = aus
    /// Muendungskorrektur je Loch in Radien des flaechengleichen Kreises, innen und aussen zusammen
    /// (ein Loch in einer duennen grossen Wand: 2 · 8/(3π) ≈ 1,7).
    double muendung = 1.7;
    /// Guete der Luft in den Loechern und Oeffnungen (Verlust durch Reibung und Abstrahlung): ihr Anteil am
    /// Verlustfaktor einer Mode ist Anteil der Bewegungsenergie in dieser Luft / Guete.
    double guete = 30.0;
    std::string quelle;     ///< wie die Werte zustande kamen
    /// Oeffnungen ausserhalb der Platte (seit Fassung 5, KQ17 a); dieselbe Muendungskorrektur wie die Loecher.
    std::vector<Oeffnung> oeffnungen;
    /// seit Fassung 10 (KQ59 a); Vorgabe ein Druck wie bis Fassung 9
    HohlraumArt art = HohlraumArt::EinDruck;
    Rohr rohr;  ///< seit Fassung 10; gilt nur mit `art` Rohr
    /// seit Fassung 11 (KQ71 a); Vorgabe die Muendungskorrektur wie bis Fassung 10. Mit `Geometrie` gelten
    /// `muendung`, `guete` und `rohr.guete` nicht.
    OeffnungsModell modell = OeffnungsModell::Muendung;
    OeffnungsUmgebung umgebung = OeffnungsUmgebung::Wand;  ///< seit Fassung 11; gilt nur mit `Geometrie`
    InnererVerlust innen;                                  ///< seit Fassung 11; gilt nur mit `Geometrie`

    [[nodiscard]] bool an() const { return volumen > 0.0; }
    [[nodiscard]] bool alsRohr() const { return an() && art == HohlraumArt::Rohr; }
    [[nodiscard]] bool ausGeometrie() const { return alsRohr() && modell == OeffnungsModell::Geometrie; }
    [[nodiscard]] bool operator==(const Hohlraum&) const = default;
};

/// Die modale Daempfung α(f) = a f² + b f + c in 1/s, f in Hz (RT-0425 Gl. 1, gelesen als Polynom in f —
/// Befund S148). Seit HU4-1 a (S160) eine Eingabe des Bauplans: der Steinway D traegt c = 4,5 1/s, damit die
/// tiefsten Moden die an Resonanzboeden gemessenen 1–3 % erreichen (Ege, Boutillon & Rebillat 2013, Mittel
/// 2,3 %) — RT-0425 mit c = 0 gibt dort 1,1 %. Fuer einen Werkstoff mit eigenem Verlustfaktor (> 0) gilt
/// sein Wert statt des Gesetzes (DM1 a, `verlustfaktorAusAnteilen`).
struct Daempfung
{
    double a = 2.0e-5;
    double b = 0.07;
    double c = 0.0;
    std::string quelle;  ///< wie die Werte zustande kamen

    [[nodiscard]] double alpha(double frequenzHz) const { return a * frequenzHz * frequenzHz + b * frequenzHz + c; }
    /// Verlustfaktor η = α / (2π f).
    [[nodiscard]] double verlustfaktor(double frequenzHz) const
    {
        return frequenzHz > 0.0 ? alpha(frequenzHz) / (2.0 * std::numbers::pi * frequenzHz) : 0.0;
    }

    [[nodiscard]] bool operator==(const Daempfung&) const = default;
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
struct Randabschnitt
{
    std::string name;
    /// Kanten des Umrisses, beide eingeschlossen: Kante k laeuft vom Punkt k zum Punkt k + 1 (die letzte
    /// zurueck zum Punkt 0)
    int kanteVon = 0, kanteBis = 0;
    double wegfeder = 0.0;   ///< N/m² (= N/m je m Rand), gegen w
    double drehfeder = 0.0;  ///< N (= N m/rad je m Rand), gegen die Drehung um die Randlinie
    std::string quelle;

    [[nodiscard]] bool operator==(const Randabschnitt&) const = default;
};

struct Rand
{
    enum class Halt : int
    {
        Eingespannt = 0,
        Elastisch,
    };
    Halt halt = Halt::Eingespannt;
    double drehfeder = 0.0;  ///< N; nur mit `Elastisch`
    std::string quelle;      ///< wie der Wert zustande kam
    std::vector<Randabschnitt> abschnitte;  ///< seit Fassung 7; leer = der ganze Rand traegt `halt`

    [[nodiscard]] bool elastisch() const { return halt == Halt::Elastisch; }
    [[nodiscard]] bool operator==(const Rand&) const = default;
};

/// Wie Leisten zaehlen, die an einem Punkt uebereinander liegen (seit Fassung 8; KQ31-1 a, S206). Die
/// Reihenfolge ist die des Bauplans: erst die Stege, dann die Rippen, je in ihrer Folge.
/// `NurDieErste`: an dem Punkt zaehlt nur die erste Leiste (der Steg geht vor) — die Rechnung bis Fassung 7;
/// eine weitere Leiste dort ist verdeckt, ihre Hoehe fehlt in Steife und Masse der Rechnung.
/// `Addieren`: die Hoehen aller Leisten an dem Punkt zaehlen zusammen; Werkstoff und Faserrichtung sind die
/// der ersten (so liegen bei der Harfe Deck- und Zugleiste beidseits des Bodens auf derselben Linie).
enum class LeistenUebereinander : int
{
    NurDieErste = 0,
    Addieren,
};

/// Eine Feder an einem Punkt der Platte gegen ihre Auslenkung w (seit Fassung 9; KQ46 a, S210) — etwa die
/// Laengssteife einer Saite an ihrer Oese (Harfe: der Koerper ist die besaitete Harfe). Die Feder haelt den
/// Punkt gegen festen Grund; sie hat keine Masse. `verlustfaktor` (KQ49 a): der Anteil der Verformungsenergie
/// einer Mode, der in der Feder steckt, traegt diesen Verlustfaktor statt den der Platte; 0 = ohne Verlust.
struct Punktfeder
{
    Punkt2 ort;                  ///< m, im Umriss und in keinem Loch
    double steife = 0.0;         ///< N/m
    double verlustfaktor = 0.0;  ///< η der Feder; 0 = ohne Verlust
    std::string quelle;          ///< wie die Werte zustande kamen

    [[nodiscard]] bool operator==(const Punktfeder&) const = default;
};

struct Bauplan
{
    std::string titel;
    std::string beschreibung;
    std::string quelle;
    std::vector<Material> materialien;
    Platte platte;
    std::vector<Leiste> rippen;
    std::vector<Leiste> stege;
    std::vector<Stegpunkt> stegpunkte;  ///< Steg fuer Steg, darin nach Taste aufsteigend
    std::vector<Hoerort> hoerorte;      ///< seit Fassung 2; leer = keiner
    Rueckseite rueckseite;              ///< seit Fassung 3; Vorgabe aus (Schallwand)
    Daempfung daempfung;                ///< seit Fassung 3; Vorgabe RT-0425 Gl. 1 (c = 0)
    Hohlraum hohlraum;                  ///< seit Fassung 4; Vorgabe aus (die Platte allein)
    Rand rand;                          ///< seit Fassung 6; Vorgabe eingespannt
    /// seit Fassung 8; Vorgabe nur die erste (wie bis Fassung 7)
    LeistenUebereinander leistenUebereinander = LeistenUebereinander::NurDieErste;
    std::vector<Punktfeder> punktfedern;  ///< seit Fassung 9; leer = keine

    [[nodiscard]] bool operator==(const Bauplan&) const = default;
};

/// Der naechste Punkt des geschlossenen Umrisses zu `p` und sein Abstand (auf den Kanten des Polygons).
struct Randpunkt
{
    Punkt2 punkt;
    double abstand = 0.0;
};

/// Die Kante des geschlossenen Umrisses, die `p` am naechsten liegt (Kante k: Punkt k → k + 1); −1 ohne Umriss.
[[nodiscard]] inline int naechsteUmrissKante(const std::vector<Punkt2>& umriss, Punkt2 p)
{
    int best = -1;
    double abstand = std::numeric_limits<double>::infinity();
    const std::size_t n = umriss.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Punkt2& a = umriss[k];
        const Punkt2& b = umriss[(k + 1) % n];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double laenge2 = dx * dx + dy * dy;
        const double t = laenge2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / laenge2, 0.0, 1.0) : 0.0;
        const double d = std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
        if (d < abstand)
        {
            abstand = d;
            best = static_cast<int>(k);
        }
    }
    return best;
}

/// Der Abschnitt des Rands, zu dem die Kante `kante` des Umrisses gehoert; nullptr = keiner.
[[nodiscard]] inline const Randabschnitt* abschnittDerKante(const Rand& rand, int kante)
{
    for (const Randabschnitt& a : rand.abschnitte)
        if (kante >= a.kanteVon && kante <= a.kanteBis) return &a;
    return nullptr;
}

[[nodiscard]] inline Randpunkt naechsterRandpunkt(const std::vector<Punkt2>& umriss, Punkt2 p)
{
    Randpunkt best{p, std::numeric_limits<double>::infinity()};
    const std::size_t n = umriss.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Punkt2& a = umriss[k];
        const Punkt2& b = umriss[(k + 1) % n];
        const double dx = b.x - a.x, dy = b.y - a.y;
        const double laenge2 = dx * dx + dy * dy;
        double t = laenge2 > 0.0 ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / laenge2 : 0.0;
        t = std::clamp(t, 0.0, 1.0);
        const Punkt2 q{a.x + t * dx, a.y + t * dy};
        const double d = std::sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y));
        if (d < best.abstand) best = {q, d};
    }
    return best;
}

// --- Geometrie -------------------------------------------------------------------

/// Der Werkstoff dieses Namens; nullptr = gibt es nicht.
[[nodiscard]] inline const Material* findeMaterial(const Bauplan& plan, const std::string& name)
{
    for (const Material& m : plan.materialien)
    {
        if (m.name == name) return &m;
    }
    return nullptr;
}

/// Die Flaeche eines geschlossenen Umrisses (Gausssche Trapezformel), immer positiv.
[[nodiscard]] inline double flaeche(const std::vector<Punkt2>& umriss)
{
    double doppelt = 0.0;
    const std::size_t n = umriss.size();
    for (std::size_t k = 0; k < n; ++k)
    {
        const Punkt2& a = umriss[k];
        const Punkt2& b = umriss[(k + 1) % n];
        doppelt += a.x * b.y - b.x * a.y;
    }
    return std::abs(doppelt) / 2.0;
}

/// Liegt `p` im geschlossenen Umriss? (gerade-ungerade-Regel)
[[nodiscard]] inline bool innen(const std::vector<Punkt2>& umriss, Punkt2 p)
{
    bool drin = false;
    const std::size_t n = umriss.size();
    for (std::size_t k = 0, l = n - 1; k < n; l = k++)
    {
        const Punkt2& a = umriss[k];
        const Punkt2& b = umriss[l];
        if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x) drin = !drin;
    }
    return drin;
}

/// Liegt `p` in einem der Loecher?
[[nodiscard]] inline bool imLoch(const std::vector<std::vector<Punkt2>>& loecher, Punkt2 p)
{
    for (const auto& loch : loecher)
    {
        if (innen(loch, p)) return true;
    }
    return false;
}

/// Die Flaeche der Platte in m²: der Umriss ohne die Loecher.
[[nodiscard]] inline double flaeche(const Platte& platte)
{
    double f = flaeche(platte.umriss);
    for (const auto& loch : platte.loecher) f -= flaeche(loch);
    return f;
}

/// Schneiden sich die Strecken a–b und c–d (auch nur in einem Endpunkt)?
[[nodiscard]] inline bool schneidenSich(Punkt2 a, Punkt2 b, Punkt2 c, Punkt2 d)
{
    const auto seite = [](Punkt2 p, Punkt2 q, Punkt2 r) { return (q.x - p.x) * (r.y - p.y) - (q.y - p.y) * (r.x - p.x); };
    const double s1 = seite(a, b, c), s2 = seite(a, b, d), s3 = seite(c, d, a), s4 = seite(c, d, b);
    if (((s1 > 0.0 && s2 < 0.0) || (s1 < 0.0 && s2 > 0.0)) && ((s3 > 0.0 && s4 < 0.0) || (s3 < 0.0 && s4 > 0.0))) return true;
    const auto dazwischen = [](Punkt2 p, Punkt2 q, Punkt2 r) {
        return std::min(p.x, q.x) <= r.x && r.x <= std::max(p.x, q.x) && std::min(p.y, q.y) <= r.y && r.y <= std::max(p.y, q.y);
    };
    return (s1 == 0.0 && dazwischen(a, b, c)) || (s2 == 0.0 && dazwischen(a, b, d)) || (s3 == 0.0 && dazwischen(c, d, a)) ||
           (s4 == 0.0 && dazwischen(c, d, b));
}

/// Schneiden oder beruehren sich zwei geschlossene Umrisse an ihren Kanten?
[[nodiscard]] inline bool kantenSchneidenSich(const std::vector<Punkt2>& u, const std::vector<Punkt2>& v)
{
    for (std::size_t k = 0; k < u.size(); ++k)
    {
        for (std::size_t l = 0; l < v.size(); ++l)
        {
            if (schneidenSich(u[k], u[(k + 1) % u.size()], v[l], v[(l + 1) % v.size()])) return true;
        }
    }
    return false;
}

/// Der kuerzeste Abstand von `p` zu einem Linienzug, in m; unendlich bei leerem Zug.
[[nodiscard]] inline double abstandZurLinie(Punkt2 p, const std::vector<Punkt2>& linie)
{
    double best = std::numeric_limits<double>::infinity();
    if (linie.size() == 1) return std::hypot(p.x - linie[0].x, p.y - linie[0].y);
    for (std::size_t k = 0; k + 1 < linie.size(); ++k)
    {
        const Punkt2& a = linie[k];
        const Punkt2& b = linie[k + 1];
        const double dx = b.x - a.x;
        const double dy = b.y - a.y;
        const double laenge2 = dx * dx + dy * dy;
        const double t = laenge2 > 0.0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / laenge2, 0.0, 1.0) : 0.0;
        best = std::min(best, std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy)));
    }
    return best;
}

/// Die Laenge eines Linienzugs in m.
[[nodiscard]] inline double laenge(const std::vector<Punkt2>& linie)
{
    double summe = 0.0;
    for (std::size_t k = 0; k + 1 < linie.size(); ++k) summe += std::hypot(linie[k + 1].x - linie[k].x, linie[k + 1].y - linie[k].y);
    return summe;
}

/// Die Masse einer Leiste in kg: je Stueck Laenge mal mittlerer Querschnitt mal Dichte.
[[nodiscard]] inline double masse(const Leiste& leiste, double dichte)
{
    double summe = 0.0;
    for (std::size_t k = 0; k + 1 < leiste.linie.size(); ++k)
    {
        const double l = std::hypot(leiste.linie[k + 1].x - leiste.linie[k].x, leiste.linie[k + 1].y - leiste.linie[k].y);
        const double q0 = leiste.hoehe[k] * leiste.breite[k];
        const double q1 = leiste.hoehe[k + 1] * leiste.breite[k + 1];
        summe += l * (q0 + q1) / 2.0;
    }
    return summe * dichte;
}

/// Die Masse der Platte in kg: die Dicke auf einem Raster von `schritt` Metern
/// ueber den Umriss summiert.
[[nodiscard]] inline double plattenMasse(const Bauplan& plan, double schritt = 0.005)
{
    const Material* m = findeMaterial(plan, plan.platte.material);
    if (!m || plan.platte.umriss.size() < 3 || schritt <= 0.0) return 0.0;
    double xmin = plan.platte.umriss[0].x, xmax = xmin, ymin = plan.platte.umriss[0].y, ymax = ymin;
    for (const Punkt2& p : plan.platte.umriss)
    {
        xmin = std::min(xmin, p.x);
        xmax = std::max(xmax, p.x);
        ymin = std::min(ymin, p.y);
        ymax = std::max(ymax, p.y);
    }
    double volumen = 0.0;
    for (double y = ymin + schritt / 2.0; y < ymax; y += schritt)
    {
        for (double x = xmin + schritt / 2.0; x < xmax; x += schritt)
        {
            if (innen(plan.platte.umriss, {x, y}) && !imLoch(plan.platte.loecher, {x, y}))
                volumen += plan.platte.dickeBei({x, y}) * schritt * schritt;
        }
    }
    return volumen * m->dichte;
}

/// Die Masse des ganzen Bodens in kg: Platte, Rippen, Stege.
[[nodiscard]] inline double masse(const Bauplan& plan)
{
    double summe = plattenMasse(plan);
    for (const auto* leisten : {&plan.rippen, &plan.stege})
    {
        for (const Leiste& l : *leisten)
        {
            if (const Material* m = findeMaterial(plan, l.material)) summe += masse(l, m->dichte);
        }
    }
    return summe;
}

/// Was an einem Bauplan nicht stimmt, je Befund ein Satz; leer = in Ordnung.
/// Geprueft: Materialien eindeutig und mit positiven Werten, jedes genannte
/// Material vorhanden, Umriss mit mindestens drei Punkten und Flaeche, Dicke
/// positiv, je Leiste mindestens zwei Punkte und so viele Hoehen und Breiten
/// wie Punkte (alle positiv), Stegpunkte nach Taste aufsteigend und jede Taste einmal,
/// Hoerorte mit eindeutigem Namen und ueber der Platte; Loecher mit Flaeche, ganz im Umriss, keines
/// beruehrt ein anderes, kein Stegpunkt in einem Loch.
[[nodiscard]] inline std::vector<std::string> pruefe(const Bauplan& plan)
{
    std::vector<std::string> befunde;
    for (std::size_t k = 0; k < plan.materialien.size(); ++k)
    {
        const Material m = vervollstaendigt(plan.materialien[k]);
        if (m.name.empty()) befunde.push_back("material without name");
        for (std::size_t l = k + 1; l < plan.materialien.size(); ++l)
        {
            if (plan.materialien[l].name == m.name) befunde.push_back("material '" + m.name + "' twice");
        }
        if (m.dichte <= 0.0 || m.ex <= 0.0 || m.ey <= 0.0 || m.gxy <= 0.0 || m.gxz <= 0.0 || m.gyz <= 0.0)
            befunde.push_back("material '" + m.name + "': density and moduli must be positive");
        // isotrop: 0 ≤ ν < 0,5; orthotrop in der Ebene: 1 − ν_xy·ν_yx > 0 mit ν_yx = ν_xy·Ey/Ex
        const bool nuGut = m.art == MaterialArt::Isotrop
                               ? m.nuxy >= 0.0 && m.nuxy < 0.5
                               : m.nuxy >= 0.0 && m.ex > 0.0 && m.nuxy * m.nuxy * m.ey / m.ex < 1.0;
        if (!nuGut) befunde.push_back("material '" + m.name + "': poisson ratio out of range");
        if (m.verlustfaktor < 0.0) befunde.push_back("material '" + m.name + "': loss factor negative");
    }
    if (!findeMaterial(plan, plan.platte.material)) befunde.push_back("plate: material '" + plan.platte.material + "' unknown");
    if (plan.platte.umriss.size() < 3 || flaeche(plan.platte.umriss) <= 0.0) befunde.push_back("plate: outline needs three points and an area");
    if (plan.platte.dicke <= 0.0) befunde.push_back("plate: thickness must be positive");
    const Raster& r = plan.platte.dickeRaster;
    if (!r.leer() && (r.schritt <= 0.0 || r.werte.size() != static_cast<std::size_t>(r.nx) * r.ny))
        befunde.push_back("plate: thickness grid has the wrong size");
    for (const double v : r.werte)
    {
        if (!std::isnan(v) && v <= 0.0)
        {
            befunde.push_back("plate: thickness grid has a value that is not positive");
            break;
        }
    }
    for (std::size_t k = 0; k < plan.platte.loecher.size(); ++k)
    {
        const auto& loch = plan.platte.loecher[k];
        const std::string wer = "plate: hole " + std::to_string(k + 1);
        if (loch.size() < 3 || flaeche(loch) <= 0.0)
        {
            befunde.push_back(wer + " needs three points and an area");
            continue;
        }
        bool drin = !kantenSchneidenSich(loch, plan.platte.umriss);
        for (const Punkt2& p : loch) drin = drin && innen(plan.platte.umriss, p);
        if (!drin) befunde.push_back(wer + " must lie inside the outline");
        for (std::size_t l = k + 1; l < plan.platte.loecher.size(); ++l)
        {
            const auto& anderes = plan.platte.loecher[l];
            if (anderes.size() < 3) continue;
            if (kantenSchneidenSich(loch, anderes) || innen(anderes, loch[0]) || innen(loch, anderes[0]))
                befunde.push_back(wer + " touches hole " + std::to_string(l + 1));
        }
    }
    for (const Stegpunkt& s : plan.stegpunkte)
    {
        if (imLoch(plan.platte.loecher, s.ort))
        {
            befunde.push_back("bridge points: key " + std::to_string(s.taste) + " lies in a hole");
            break;
        }
    }
    const auto pruefeLeisten = [&](const std::vector<Leiste>& leisten, const std::string& art) {
        for (const Leiste& l : leisten)
        {
            const std::string wer = art + " '" + l.name + "'";
            if (!findeMaterial(plan, l.material)) befunde.push_back(wer + ": material '" + l.material + "' unknown");
            if (l.linie.size() < 2) befunde.push_back(wer + ": line needs two points");
            if (l.hoehe.size() != l.linie.size() || l.breite.size() != l.linie.size())
            {
                befunde.push_back(wer + ": height and width need one value per point");
                continue;
            }
            for (std::size_t k = 0; k < l.linie.size(); ++k)
            {
                if (l.hoehe[k] < 0.0 || l.breite[k] <= 0.0)
                {
                    befunde.push_back(wer + ": height must not be negative, width must be positive");
                    break;
                }
            }
        }
    };
    pruefeLeisten(plan.rippen, "rib");
    pruefeLeisten(plan.stege, "bridge");
    for (std::size_t k = 1; k < plan.stegpunkte.size(); ++k)
    {
        const Stegpunkt &vor = plan.stegpunkte[k - 1], &da = plan.stegpunkte[k];
        if (da.steg < vor.steg || (da.steg == vor.steg && da.taste <= vor.taste))
        {
            befunde.push_back("bridge points: bridge by bridge, keys must ascend, each once");
            break;
        }
    }
    for (const Stegpunkt& s : plan.stegpunkte)
        if (s.steg < 0 || (s.steg > 0 && static_cast<std::size_t>(s.steg) >= plan.stege.size()))
        {
            befunde.push_back("bridge points: key " + std::to_string(s.taste) + " lies on bridge " + std::to_string(s.steg) + ", which is missing");
            break;
        }
    for (std::size_t k = 0; k < plan.hoerorte.size(); ++k)
    {
        const Hoerort& h = plan.hoerorte[k];
        if (h.name.empty()) befunde.push_back("listening point without name");
        for (std::size_t l = k + 1; l < plan.hoerorte.size(); ++l)
        {
            if (plan.hoerorte[l].name == h.name) befunde.push_back("listening point '" + h.name + "' twice");
        }
        // auf der Platte oder darunter gibt es kein Rayleigh-Integral (Halbraum ueber der Platte)
        if (!(h.hoehe > 0.0)) befunde.push_back("listening point '" + h.name + "': must lie above the plate");
    }
    if (plan.rueckseite.randtiefe < 0.0) befunde.push_back("backside: rim depth must not be negative");
    if (plan.rueckseite.schattenHz < 0.0) befunde.push_back("backside: shadow frequency must not be negative");
    if (plan.daempfung.a < 0.0 || plan.daempfung.b < 0.0 || plan.daempfung.c < 0.0)
        befunde.push_back("damping: a, b and c must not be negative");
    if (plan.hohlraum.volumen < 0.0) befunde.push_back("cavity: volume must not be negative");
    if (plan.hohlraum.muendung < 0.0) befunde.push_back("cavity: end correction must not be negative");
    if (!(plan.hohlraum.guete > 0.0)) befunde.push_back("cavity: quality factor must be positive");
    for (const Oeffnung& o : plan.hohlraum.oeffnungen)
    {
        if (!(o.flaeche > 0.0)) befunde.push_back("cavity: the area of an opening must be positive");
        if (o.lippe < 0.0) befunde.push_back("cavity: the lip length of an opening must not be negative");
    }
    if (!plan.hohlraum.an() && !plan.hohlraum.oeffnungen.empty()) befunde.push_back("cavity: openings need a volume");
    if (plan.hohlraum.art == HohlraumArt::Rohr)
    {
        // KQ59 a, KQ61 a: das Rohr laengs y
        const Rohr& r = plan.hohlraum.rohr;
        if (!plan.hohlraum.an()) befunde.push_back("cavity: a tube needs a volume");
        if (!(r.guete > 0.0)) befunde.push_back("cavity tube: quality factor must be positive");
        if (r.querschnitte.size() < 2) befunde.push_back("cavity tube: needs two sections");
        bool gut = true;
        for (std::size_t k = 0; k < r.querschnitte.size(); ++k)
        {
            if (!(r.querschnitte[k].flaeche > 0.0)) gut = false;
            if (k > 0 && !(r.querschnitte[k].y > r.querschnitte[k - 1].y)) gut = false;
        }
        if (!gut) befunde.push_back("cavity tube: sections need ascending y and a positive area");
        else if (r.querschnitte.size() >= 2 && plan.hohlraum.an() && std::abs(r.volumen() / plan.hohlraum.volumen - 1.0) > 0.01)
            befunde.push_back("cavity tube: the sections must hold the volume of the cavity (within 1 %)");
        if (gut && r.querschnitte.size() >= 2)
        {
            const double von = r.querschnitte.front().y, bis = r.querschnitte.back().y;
            for (const Oeffnung& o : plan.hohlraum.oeffnungen)
                if (o.ort.y < von || o.ort.y > bis) befunde.push_back("cavity tube: an opening lies outside the tube");
        }
    }
    for (const Oeffnung& o : plan.hohlraum.oeffnungen)
        if (o.laenge < 0.0) befunde.push_back("cavity: the length of an opening must not be negative");
    if (plan.hohlraum.modell == OeffnungsModell::Geometrie)
    {
        // KQ71 a: Kolben aus der Geometrie — nur im Rohr, nur Oeffnungen ausserhalb der Platte, jede mit Laenge
        const Hohlraum& h = plan.hohlraum;
        if (h.art != HohlraumArt::Rohr) befunde.push_back("cavity: the opening model 'geometry' needs a tube");
        if (!plan.platte.loecher.empty()) befunde.push_back("cavity: the opening model 'geometry' takes no holes in the plate");
        if (h.oeffnungen.empty()) befunde.push_back("cavity: the opening model 'geometry' needs openings");
        for (const Oeffnung& o : h.oeffnungen)
            if (!(o.laenge > 0.0)) befunde.push_back("cavity: the opening model 'geometry' needs the length of each opening");
        const InnererVerlust& v = h.innen;
        if (v.offen.empty() || v.punkte.empty()) befunde.push_back("cavity inner loss: needs open openings and measured points");
        for (const int i : v.offen)
            if (i < 0 || i >= static_cast<int>(h.oeffnungen.size())) befunde.push_back("cavity inner loss: an open opening does not exist");
        for (std::size_t k = 0; k < v.punkte.size(); ++k)
            if (!(v.punkte[k].hz > 0.0 && v.punkte[k].q > 0.0) || (k > 0 && !(v.punkte[k].hz > v.punkte[k - 1].hz)))
                befunde.push_back("cavity inner loss: points need ascending frequency and a positive Q");
    }
    if (plan.rand.drehfeder < 0.0) befunde.push_back("rim: rotational stiffness must not be negative");
    if (!plan.rand.elastisch() && plan.rand.drehfeder != 0.0) befunde.push_back("rim: a rotational stiffness needs the support 'elastic'");
    {
        const int kanten = static_cast<int>(plan.platte.umriss.size());
        std::vector<char> belegt(static_cast<std::size_t>(std::max(kanten, 0)), 0);
        for (const Randabschnitt& a : plan.rand.abschnitte)
        {
            const std::string wer = "rim section '" + a.name + "': ";
            if (a.wegfeder < 0.0 || a.drehfeder < 0.0) befunde.push_back(wer + "stiffness must not be negative");
            if (a.kanteVon < 0 || a.kanteBis < a.kanteVon || a.kanteBis >= kanten)
            {
                befunde.push_back(wer + "edges outside the outline");
                continue;
            }
            for (int k = a.kanteVon; k <= a.kanteBis; ++k)
            {
                if (belegt[static_cast<std::size_t>(k)]) befunde.push_back(wer + "overlaps another section");
                belegt[static_cast<std::size_t>(k)] = 1;
            }
        }
        if (kanten > 0 && std::all_of(belegt.begin(), belegt.end(), [](char b) { return b != 0; }))
            befunde.push_back("rim: the sections must leave a part of the rim held");
    }
    for (std::size_t k = 0; k < plan.punktfedern.size(); ++k)
    {
        const Punktfeder& f = plan.punktfedern[k];
        const std::string wer = "point spring " + std::to_string(k + 1) + ": ";
        if (!(f.steife >= 0.0)) befunde.push_back(wer + "stiffness must not be negative");
        if (!(f.verlustfaktor >= 0.0)) befunde.push_back(wer + "loss factor must not be negative");
        if (plan.platte.umriss.size() >= 3 && !innen(plan.platte.umriss, f.ort)) befunde.push_back(wer + "must lie inside the outline");
        else if (imLoch(plan.platte.loecher, f.ort)) befunde.push_back(wer + "lies in a hole");
    }
    return befunde;
}

}  // namespace lumi::koerper
