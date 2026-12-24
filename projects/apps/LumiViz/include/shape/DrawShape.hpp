/**
 * @file Zeichenform.hpp
 * @brief Klang aus einer Form: eine Zeichnung so aufbereitet, dass ein Bild sie
 *        zeichnen kann — alle Konturen gemeinsam eingepasst, je Kontur die
 *        Reihe, der Umriss und die Kreise, die ihn zeichnen
 *        (docs/audio/Shape_Konzept.md §10; Stufe 19b, der Knoten Shape)
 *
 * Die Reihe einer Kontur fuer den Klang liegt um den Nullpunkt und ist auf
 * vollen Pegel gebracht (`normiert`). Ein Bild braucht etwas anderes: jede
 * Kontur **an ihrer Stelle in der Zeichnung**, alle im selben Massstab. Hier
 * wird die ganze Zeichnung — auch die Konturen ohne Haken — in das Quadrat
 * −1 … 1 gelegt; welche Kontur gezeichnet wird, aendert deshalb nicht, wo die
 * anderen stehen.
 *
 * Teuer ist zweierlei, und beides wird gemerkt: die Reihe einer Kontur (einmal,
 * beim ersten Zeichnen) und ihr Umriss (neu nur, wenn sich Harmonics oder die
 * Punktzahl aendern).
 *
 * Kein Widget, kein OpenGL, keine Qt-Anwendung.
 */
#pragma once

#include "shape/Contour.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace lumi::shape
{

/// Eine Kontur der Zeichnung, zum Zeichnen aufbereitet.
struct DrawContour
{
    int id = 0;
    bool selected = true;
    float red = 1.0f;  ///< die Farbe der Kontur, 0 … 1
    float green = 1.0f;
    float blue = 1.0f;
    /// Abgetastet (`kAbtastPunkte`), y nach oben, mit allen Konturen der
    /// Zeichnung gemeinsam in −1 … 1 gelegt.
    std::vector<Point> points;

    // --- gemerkt, entsteht beim ersten Zeichnen -----------------------------
    bool hasSeries = false;
    Series series;
    double outlineHarmonics = -1.0;
    std::vector<Point> outline;
};

/// Eine Zeichnung, zum Zeichnen aufbereitet.
struct DrawShape
{
    std::vector<DrawContour> contours;  ///< in der Reihenfolge der Liste

    [[nodiscard]] bool empty() const { return contours.empty(); }
};

/// Die Zeichnung aufbereiten: jede Kontur abtasten, alle gemeinsam einpassen.
/// Konturen ohne Pfad fallen weg.
[[nodiscard]] DrawShape drawShape(const Drawing& drawing);

/// Die Plaetze der Konturen, die `contour` meint: 0 = jede mit Haken, sonst die
/// eine mit dieser Kennung (auch ohne Haken). Leer = keine.
[[nodiscard]] std::vector<std::size_t> addressedContours(const DrawShape& form, int contour);

/// Der Umriss der Kontur mit `harmonische` Teiltoenen als geschlossener Zug aus
/// `punkte` Punkten, an ihrer Stelle in der Zeichnung. Gemerkt, bis sich einer
/// der beiden Werte aendert.
const std::vector<Point>& outlineOf(DrawContour& contour, double harmonics, int points);

/// Ein Kreis der Epizykel-Zeichnung.
struct Circle
{
    Point center;
    double radius = 0.0;
};

/// Die Kreise und Arme, die die Kontur zeichnen, mit dem Stift an der Stelle
/// `umlauf` (0 … 1). Der erste Kreis sitzt in der Mitte der Kontur, jeder
/// weitere auf dem Rand des vorigen; die Reihenfolge ist +1, −1, +2, −2, ….
/// `arme` ist der Zug von der Mitte ueber alle Kreise zur Spitze — sein letzter
/// Punkt ist der Punkt des Umrisses an dieser Stelle.
struct PhasorImage
{
    std::vector<Circle> circles;
    std::vector<Point> arms;
};
[[nodiscard]] PhasorImage phasorImage(DrawContour& contour, double roundTrip, double harmonics);

}  // namespace lumi::shape
