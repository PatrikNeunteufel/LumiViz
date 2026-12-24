/**
 * @file test_ShapeZeichnen.cpp
 * @brief Klang aus einer Form, Stufe 20a: was Pen und Move point mit einem Pfad
 *        tun (shape/Zeichnen.hpp; docs/audio/Shape_Konzept.md §8, Entscheid
 *        Z1 a, Patrik S122)
 *
 * Ohne Fenster, ohne Qt-Anwendung: frei Hand geglaettet und in Kurven
 * umgerechnet, Eckpunkte, beides gemischt, Ankerpunkte finden und schieben.
 */

#include <doctest.h>

#include "shape/Contour.hpp"
#include "shape/Drawing.hpp"

#include <QLineF>
#include <QPainterPath>
#include <QPointF>

#include <cmath>
#include <vector>

using namespace lumi::shape;

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// Ein Kreis um (100, 100) mit Radius 50 aus `punkte` Punkten, der letzte auf dem ersten.
std::vector<QPointF> circleStroke(int points, double jitter = 0.0)
{
    std::vector<QPointF> tension;
    for (int n = 0; n <= points; ++n)
    {
        const double w = 2.0 * kPi * n / points;
        // ein leichtes Zittern der Hand, das die Glaettung wegnehmen soll
        const double r = 50.0 + ((n % 2 == 0) ? jitter : -jitter);
        tension.emplace_back(100.0 + r * std::cos(w), 100.0 + r * std::sin(w));
    }
    return tension;
}

int curves(const QPainterPath& filePath)
{
    int number = 0;
    for (int i = 0; i < filePath.elementCount(); ++i)
        if (filePath.elementAt(i).type == QPainterPath::CurveToElement) ++number;
    return number;
}

}  // namespace

TEST_CASE("Shape drawing: freehand — smoothed; few anchor points; curves; close to the stroke")
{
    QPainterPath filePath;
    const int added = appendFreehand(filePath, circleStroke(200, 0.6), 0.5);
    const std::vector<QPointF> anchors = anchorPoints(filePath);
    INFO("anchor points: " << anchors.size());
    // der Zug endet auf seinem Anfang: der letzte Punkt ist der Schluss und zaehlt nicht als eigener
    CHECK(added == static_cast<int>(anchors.size()) + 1);
    // aus 201 Punkten werden wenige — und es bleiben genug fuer einen Kreis
    CHECK(anchors.size() >= 6);
    CHECK(anchors.size() <= 40);
    CHECK(curves(filePath) == static_cast<int>(anchors.size()));
    // jeder Ankerpunkt liegt auf dem Kreis, und die Kurven dazwischen weichen kaum ab
    for (const QPointF& a : anchors) CHECK(std::abs(QLineF(a, QPointF(100.0, 100.0)).length() - 50.0) < 1.0);
    filePath.closeSubpath();
    double farthest = 0.0;
    for (const Point& p : sample(filePath, 512))
        farthest = std::max(farthest, std::abs(std::abs(p - Point(100.0, -100.0)) - 50.0));  // abtasten dreht y um
    INFO("farthest from the circle: " << farthest);
    CHECK(farthest < 1.5);

    // ein feinerer Zug (kleinere Toleranz) behaelt mehr Punkte
    QPainterPath fine;
    (void)appendFreehand(fine, circleStroke(200), 0.05);
    CHECK(anchorPoints(fine).size() > anchors.size());

    // ein Zug aus einem Punkt beginnt nur; doppelte Punkte (die Maus stand) zaehlen nicht
    QPainterPath single;
    CHECK(appendFreehand(single, {QPointF(3.0, 4.0), QPointF(3.0, 4.0)}, 1.0) == 1);
    CHECK(anchorPoints(single).size() == 1);
    CHECK(appendFreehand(single, {}, 1.0) == 0);
}

TEST_CASE("Shape drawing: corner points — straight lines; closing only from three points on; both mixed")
{
    QPainterPath filePath;
    CHECK(appendCorner(filePath, QPointF(0.0, 0.0)));
    CHECK_FALSE(appendCorner(filePath, QPointF(0.0, 0.0)));  // derselbe Punkt: nichts
    CHECK_FALSE(canBeClosed(filePath));
    CHECK(appendCorner(filePath, QPointF(100.0, 0.0)));
    CHECK_FALSE(canBeClosed(filePath));  // zwei Punkte mit einer Strecke umschliessen nichts
    CHECK(appendCorner(filePath, QPointF(50.0, 80.0)));
    CHECK(canBeClosed(filePath));
    CHECK(curves(filePath) == 0);
    CHECK(anchorPoints(filePath).size() == 3);

    // geschlossen: der letzte Punkt liegt auf dem ersten und zaehlt nicht doppelt
    QPainterPath zu = filePath;
    zu.closeSubpath();
    CHECK(anchorPoints(zu).size() == 3);
    CHECK(pathAsText(zu) == QStringLiteral("M 0 0 L 100 0 L 50 80 L 0 0 Z"));

    // gemischt: nach einem Eckpunkt fuehrt eine Strecke zum Anfang des Zugs, dann Kurven
    QPainterPath mixed;
    (void)appendCorner(mixed, QPointF(0.0, 0.0));
    std::vector<QPointF> arc;
    for (int n = 0; n <= 40; ++n) arc.emplace_back(50.0 + 30.0 * std::cos(kPi * n / 40.0), 30.0 * std::sin(kPi * n / 40.0));
    const int added = appendFreehand(mixed, arc, 0.3);
    CHECK(added >= 3);
    CHECK(mixed.elementAt(1).type == QPainterPath::LineToElement);
    CHECK(QLineF(QPointF(mixed.elementAt(1).x, mixed.elementAt(1).y), arc.front()).length() < 1e-9);
    CHECK(curves(mixed) == added - 1);
    CHECK(canBeClosed(mixed));

    // zwei Punkte mit einer Kurve dazwischen umschliessen eine Flaeche
    QPainterPath lens;
    lens.moveTo(0.0, 0.0);
    lens.cubicTo(10.0, 20.0, 30.0, 20.0, 40.0, 0.0);
    CHECK(canBeClosed(lens));
}

TEST_CASE("Shape drawing: find and move anchor points — the handles move along and the start with the end")
{
    // das mitgelieferte Herz: vier Kurven, geschlossen
    QPainterPath heart;
    REQUIRE(pathFromText(QStringLiteral("M 100 73.333 C 100 25.926 34.815 20 34.815 70.37 C 34.815 117.778 100 138.519 100 180 "
                                       "C 100 138.519 165.185 117.778 165.185 70.37 C 165.185 20 100 25.926 100 73.333 Z"),
                        heart));
    const std::vector<QPointF> anchors = anchorPoints(heart);
    REQUIRE(anchors.size() == 4);
    CHECK(anchors[2] == QPointF(100.0, 180.0));

    CHECK(nearestAnchor(heart, QPointF(102.0, 178.0), 5.0) == 2);
    CHECK(nearestAnchor(heart, QPointF(102.0, 170.0), 5.0) == -1);
    CHECK(nearestAnchor(heart, QPointF(100.0, 74.0), 5.0) == 0);

    // die Spitze nach unten ziehen: die beiden Griffe daneben gehen um dasselbe Stueck mit
    QPainterPath dragged = heart;
    REQUIRE(moveAnchor(dragged, 2, QPointF(100.0, 190.0)));
    CHECK(anchorPoints(dragged)[2] == QPointF(100.0, 190.0));
    // Kurve 2 endet an der Spitze: ihr zweiter Griff (Element 5) war (100, 138.519)
    CHECK(dragged.elementAt(5).y == doctest::Approx(148.519));
    // Kurve 3 beginnt an der Spitze: ihr erster Griff (Element 7) war (100, 138.519)
    CHECK(dragged.elementAt(7).y == doctest::Approx(148.519));
    // die anderen bleiben
    CHECK(dragged.elementAt(1).y == doctest::Approx(25.926));
    CHECK(anchorPoints(dragged)[1] == anchors[1]);

    // den Anfang schieben: das Ende geht mit, der Zug bleibt geschlossen
    QPainterPath start = heart;
    REQUIRE(moveAnchor(start, 0, QPointF(100.0, 60.0)));
    CHECK(anchorPoints(start).size() == 4);
    CHECK(anchorPoints(start)[0] == QPointF(100.0, 60.0));
    const QPainterPath::Element end = start.elementAt(start.elementCount() - 1);
    CHECK(QPointF(end.x, end.y) == QPointF(100.0, 60.0));
    CHECK(pathAsText(start).endsWith(QStringLiteral("Z")));
    // und durch den Text hin und zurueck
    QPainterPath back;
    REQUIRE(pathFromText(pathAsText(start), back));
    CHECK(anchorPoints(back) == anchorPoints(start));

    // einen Punkt, den es nicht gibt, schiebt nichts
    QPainterPath unchanged = heart;
    CHECK_FALSE(moveAnchor(unchanged, 4, QPointF()));
    CHECK_FALSE(moveAnchor(unchanged, -1, QPointF()));
    CHECK(unchanged == heart);

    // ein Dreieck aus Strecken: der dritte Punkt
    QPainterPath triangle;
    triangle.moveTo(0.0, 0.0);
    triangle.lineTo(10.0, 0.0);
    triangle.lineTo(5.0, 8.0);
    triangle.closeSubpath();
    REQUIRE(moveAnchor(triangle, 2, QPointF(5.0, 12.0)));
    CHECK(anchorPoints(triangle) == std::vector<QPointF>{QPointF(0.0, 0.0), QPointF(10.0, 0.0), QPointF(5.0, 12.0)});
}
