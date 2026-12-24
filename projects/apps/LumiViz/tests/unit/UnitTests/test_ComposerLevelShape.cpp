/**
 ****************************************************************************************
 * @file   test_ComposerPegelform.cpp
 * @brief  Composer, Stufe C4 Teil 2: Form einer Blende oder eines Mittelstuecks,
 *         Platz der Teile im Clip (docs/ui/Composer_Konzept.md §9)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Reines Modell, kein Fenster. Die Form in Anteilen (0…1), ihre zwei
 * Spiegelungen — Ausblendung an der y-Achse, gekipptes Stueck an der x-Achse —,
 * das Richten, die Datei; dann `verteile`: Teile behalten ihre Weite, bis sie
 * sich ueberdecken, und werden dann gleichmaessig gestaucht.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/LevelShape.hpp"

#include <QJsonObject>

using namespace lumi::composer;

TEST_SUITE("ComposerPegelform")
{
    TEST_CASE("Eine einfache Blende laeuft wie die Kurvenform, die sie traegt")
    {
        const LevelShape linear = simpleFade();
        CHECK(linear.value(0.0) == doctest::Approx(0.0));
        CHECK(linear.value(0.25) == doctest::Approx(0.25));
        CHECK(linear.value(1.0) == doctest::Approx(1.0));

        const LevelShape weich = simpleFade(CurveShape::SCurve);
        CHECK(weich.value(0.25) == doctest::Approx(curveValue(CurveShape::SCurve, 0.25)));

        const BezierHandles griffe = {0.1, 0.7, 0.3, 1.0};
        const LevelShape bezier = simpleFade(CurveShape::Bezier, griffe);
        CHECK(bezier.value(0.4) == doctest::Approx(bezierValue(griffe, 0.4)));
    }

    TEST_CASE("Zwischenpunkte teilen die Blende in Abschnitte")
    {
        LevelShape f = simpleFade();
        f.points.insert(f.points.begin() + 1, ShapePoint{0.5, 0.8});
        CHECK(f.value(0.25) == doctest::Approx(0.4));
        CHECK(f.value(0.5) == doctest::Approx(0.8));
        CHECK(f.value(0.75) == doctest::Approx(0.9));
    }

    TEST_CASE("Als Ausblendung laeuft dieselbe Form rueckwaerts")
    {
        LevelShape f = simpleFade();
        f.points.insert(f.points.begin() + 1, ShapePoint{0.5, 0.8});
        // Einblendung: nach einem Viertel 0.4 — Ausblendung: ein Viertel vor Schluss 0.4
        CHECK(fadeLevel(f, 0.25, false) == doctest::Approx(0.4));
        CHECK(fadeLevel(f, 0.75, true) == doctest::Approx(0.4));
        CHECK(fadeLevel(f, 0.0, true) == doctest::Approx(1.0));
        CHECK(fadeLevel(f, 1.0, true) == doctest::Approx(0.0));
    }

    TEST_CASE("Ein gekipptes Stueck tauscht oben und unten")
    {
        const LevelShape d = dip();
        CHECK(segmentLevel(d, 0.0, false) == doctest::Approx(1.0));
        CHECK(segmentLevel(d, 0.5, false) == doctest::Approx(0.0));
        CHECK(segmentLevel(d, 1.0, false) == doctest::Approx(1.0));
        // der Buckel
        CHECK(segmentLevel(d, 0.0, true) == doctest::Approx(0.0));
        CHECK(segmentLevel(d, 0.5, true) == doctest::Approx(1.0));
        CHECK(segmentLevel(d, 0.3, true) == doctest::Approx(1.0 - segmentLevel(d, 0.3, false)));
    }

    TEST_CASE("Richten sortiert, klemmt und setzt die Enden")
    {
        LevelShape blende;
        blende.points = {ShapePoint{0.7, 1.4}, ShapePoint{0.2, 0.5}, ShapePoint{0.0, 0.3}};
        blende.sanitize();
        REQUIRE(blende.points.size() == 4);
        CHECK(blende.points[0].x == doctest::Approx(0.0));
        CHECK(blende.points[0].y == doctest::Approx(0.0));  // eine Blende beginnt bei null
        CHECK(blende.points[1].x == doctest::Approx(0.2));
        CHECK(blende.points[2].y == doctest::Approx(1.0));  // geklemmt
        CHECK(blende.points[3].x == doctest::Approx(1.0));
        CHECK(blende.points[3].y == doctest::Approx(1.0));

        LevelShape leer;
        leer.sanitize();
        REQUIRE(leer.points.size() == 2);
        CHECK(leer.value(0.5) == doctest::Approx(0.5));

        LevelShape stueck;
        stueck.art = FormArt::Piece;
        stueck.points = {ShapePoint{0.5, 0.2}};
        stueck.sanitize();
        REQUIRE(stueck.points.size() == 3);
        CHECK(stueck.points.front().y == doctest::Approx(1.0));  // die Enden auf vollem Pegel
        CHECK(stueck.points.back().y == doctest::Approx(1.0));
        CHECK(stueck.value(0.5) == doctest::Approx(0.2));
    }

    TEST_CASE("Die Form uebersteht die Datei")
    {
        LevelShape f = dip();
        f.points[0].form = CurveShape::Bezier;
        f.points[0].bezier = {0.2, 0.1, 0.9, 0.6};
        LevelShape gelesen;
        REQUIRE(shapeFromJson(formAlsJson(f), gelesen));
        CHECK(gelesen.art == FormArt::Piece);
        CHECK(same(f, gelesen));
        CHECK(gelesen.points[0].bezier[3] == doctest::Approx(0.6));

        LevelShape unberuehrt = simpleFade();
        CHECK_FALSE(shapeFromJson(QJsonObject{}, unberuehrt));
        CHECK(same(unberuehrt, simpleFade()));
    }

    TEST_CASE("Teile, die sich nicht ueberdecken, behalten ihre Weite")
    {
        const Distribution v = distribute(10000, 1000, 2000, {{0.5, 1000}});
        CHECK(v.in.fromMs == 0);
        CHECK(v.in.toMs == 1000);
        CHECK(v.out.fromMs == 8000);
        CHECK(v.out.toMs == 10000);
        REQUIRE(v.pieces.size() == 1);
        CHECK(v.pieces[0].fromMs == 4500);
        CHECK(v.pieces[0].toMs == 5500);
        CHECK_FALSE(v.in.compressed);
        CHECK_FALSE(v.out.compressed);
        CHECK_FALSE(v.pieces[0].compressed);
    }

    TEST_CASE("Blosses Beruehren staucht nicht")
    {
        const Distribution v = distribute(6000, 3000, 3000);
        CHECK(v.in.toMs == 3000);
        CHECK(v.out.fromMs == 3000);
        CHECK_FALSE(v.in.compressed);
        CHECK_FALSE(v.out.compressed);
    }

    TEST_CASE("Ueberdecken sich die Blenden, teilen sie den Clip nach ihren Weiten")
    {
        const Distribution gleichLang = distribute(6000, 5000, 5000);
        CHECK(gleichLang.in.toMs == 3000);
        CHECK(gleichLang.out.fromMs == 3000);
        CHECK(gleichLang.out.toMs == 6000);
        CHECK(gleichLang.in.compressed);
        CHECK(gleichLang.out.compressed);

        // 2 : 1 — die laengere Blende behaelt den groesseren Teil
        const Distribution ungleich = distribute(6000, 8000, 4000);
        CHECK(ungleich.in.toMs == 4000);
        CHECK(ungleich.out.fromMs == 4000);

        // wieder laenger gezogen: die eingestellten Weiten sind zurueck
        const Distribution lang = distribute(20000, 5000, 5000);
        CHECK(lang.in.toMs == 5000);
        CHECK(lang.out.fromMs == 15000);
        CHECK_FALSE(lang.in.compressed);
    }

    TEST_CASE("Eine Blende allein, laenger als der Clip, fuellt ihn")
    {
        const Distribution v = distribute(4000, 8000, 0);
        CHECK(v.in.fromMs == 0);
        CHECK(v.in.toMs == 4000);
        CHECK(v.in.compressed);
        CHECK(v.out.extentMs() == 0);
    }

    TEST_CASE("Ein Stueck, das die Einblendung ueberdeckt, wird mit ihr gestaucht")
    {
        // Einblendung 0–5 s, Stueck 2–6 s: zusammen 0–6 s, im Verhaeltnis 5 : 4
        const Distribution v = distribute(10000, 5000, 1000, {{0.4, 4000}});
        CHECK(v.in.fromMs == 0);
        CHECK(v.in.toMs == 3333);
        CHECK(v.pieces[0].fromMs == 3333);
        CHECK(v.pieces[0].toMs == 6000);
        CHECK(v.in.compressed);
        CHECK(v.pieces[0].compressed);
        // die Ausblendung beruehrt niemanden und bleibt
        CHECK(v.out.fromMs == 9000);
        CHECK_FALSE(v.out.compressed);
    }

    TEST_CASE("Ein Stueck an der Kante rueckt hinein; die Ausblendung bleibt zuhinterst")
    {
        const Distribution allein = distribute(10000, 0, 0, {{1.0, 2000}});
        CHECK(allein.pieces[0].fromMs == 8000);
        CHECK(allein.pieces[0].toMs == 10000);
        CHECK_FALSE(allein.pieces[0].compressed);

        const Distribution mitAus = distribute(10000, 0, 1000, {{1.0, 2000}});
        CHECK(mitAus.pieces[0].fromMs == 8000);
        CHECK(mitAus.pieces[0].toMs == 9333);
        CHECK(mitAus.out.fromMs == 9333);
        CHECK(mitAus.out.toMs == 10000);
    }

    TEST_CASE("Stuecke kommen in der Reihenfolge der Eingabe zurueck, liegen aber nach ihrer Lage")
    {
        // das zweite liegt vor dem ersten; beide ueberdecken sich
        const Distribution v = distribute(10000, 0, 0, {{0.6, 4000}, {0.4, 4000}});
        REQUIRE(v.pieces.size() == 2);
        CHECK(v.pieces[1].fromMs == 2000);
        CHECK(v.pieces[1].toMs == 5000);
        CHECK(v.pieces[0].fromMs == 5000);
        CHECK(v.pieces[0].toMs == 8000);
    }

    TEST_CASE("Der Positionsanteil haelt ein Stueck beim Strecken an seiner Stelle")
    {
        const Distribution kurz = distribute(10000, 0, 0, {{0.25, 1000}});
        const Distribution lang = distribute(20000, 0, 0, {{0.25, 1000}});
        CHECK(kurz.pieces[0].fromMs == 2000);
        CHECK(lang.pieces[0].fromMs == 4500);
        CHECK(lang.pieces[0].extentMs() == 1000);  // die Weite bleibt
    }
}
