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

TEST_SUITE("ComposerLevelShape")
{
    TEST_CASE("A simple fade runs like the curve shape it carries")
    {
        const LevelShape linear = simpleFade();
        CHECK(linear.value(0.0) == doctest::Approx(0.0));
        CHECK(linear.value(0.25) == doctest::Approx(0.25));
        CHECK(linear.value(1.0) == doctest::Approx(1.0));

        const LevelShape soft = simpleFade(CurveShape::SCurve);
        CHECK(soft.value(0.25) == doctest::Approx(curveValue(CurveShape::SCurve, 0.25)));

        const BezierHandles grips = {0.1, 0.7, 0.3, 1.0};
        const LevelShape bezier = simpleFade(CurveShape::Bezier, grips);
        CHECK(bezier.value(0.4) == doctest::Approx(bezierValue(grips, 0.4)));
    }

    TEST_CASE("Intermediate points divide the fade into sections")
    {
        LevelShape f = simpleFade();
        f.points.insert(f.points.begin() + 1, ShapePoint{0.5, 0.8});
        CHECK(f.value(0.25) == doctest::Approx(0.4));
        CHECK(f.value(0.5) == doctest::Approx(0.8));
        CHECK(f.value(0.75) == doctest::Approx(0.9));
    }

    TEST_CASE("As a fade-out the same shape runs backward")
    {
        LevelShape f = simpleFade();
        f.points.insert(f.points.begin() + 1, ShapePoint{0.5, 0.8});
        // Einblendung: nach einem Viertel 0.4 — Ausblendung: ein Viertel vor Schluss 0.4
        CHECK(fadeLevel(f, 0.25, false) == doctest::Approx(0.4));
        CHECK(fadeLevel(f, 0.75, true) == doctest::Approx(0.4));
        CHECK(fadeLevel(f, 0.0, true) == doctest::Approx(1.0));
        CHECK(fadeLevel(f, 1.0, true) == doctest::Approx(0.0));
    }

    TEST_CASE("A flipped segment swaps top and bottom")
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

    TEST_CASE("Sanitize sorts and clamps and sets the ends")
    {
        LevelShape fade;
        fade.points = {ShapePoint{0.7, 1.4}, ShapePoint{0.2, 0.5}, ShapePoint{0.0, 0.3}};
        fade.sanitize();
        REQUIRE(fade.points.size() == 4);
        CHECK(fade.points[0].x == doctest::Approx(0.0));
        CHECK(fade.points[0].y == doctest::Approx(0.0));  // eine Blende beginnt bei null
        CHECK(fade.points[1].x == doctest::Approx(0.2));
        CHECK(fade.points[2].y == doctest::Approx(1.0));  // geklemmt
        CHECK(fade.points[3].x == doctest::Approx(1.0));
        CHECK(fade.points[3].y == doctest::Approx(1.0));

        LevelShape empty;
        empty.sanitize();
        REQUIRE(empty.points.size() == 2);
        CHECK(empty.value(0.5) == doctest::Approx(0.5));

        LevelShape piece;
        piece.art = FormArt::Piece;
        piece.points = {ShapePoint{0.5, 0.2}};
        piece.sanitize();
        REQUIRE(piece.points.size() == 3);
        CHECK(piece.points.front().y == doctest::Approx(1.0));  // die Enden auf vollem Pegel
        CHECK(piece.points.back().y == doctest::Approx(1.0));
        CHECK(piece.value(0.5) == doctest::Approx(0.2));
    }

    TEST_CASE("The shape survives the file")
    {
        LevelShape f = dip();
        f.points[0].form = CurveShape::Bezier;
        f.points[0].bezier = {0.2, 0.1, 0.9, 0.6};
        LevelShape loaded;
        REQUIRE(shapeFromJson(formAlsJson(f), loaded));
        CHECK(loaded.art == FormArt::Piece);
        CHECK(same(f, loaded));
        CHECK(loaded.points[0].bezier[3] == doctest::Approx(0.6));

        LevelShape untouched = simpleFade();
        CHECK_FALSE(shapeFromJson(QJsonObject{}, untouched));
        CHECK(same(untouched, simpleFade()));
    }

    TEST_CASE("Parts that do not overlap keep their extent")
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

    TEST_CASE("Merely touching does not compress")
    {
        const Distribution v = distribute(6000, 3000, 3000);
        CHECK(v.in.toMs == 3000);
        CHECK(v.out.fromMs == 3000);
        CHECK_FALSE(v.in.compressed);
        CHECK_FALSE(v.out.compressed);
    }

    TEST_CASE("If the fades overlap they divide the clip by their extents")
    {
        const Distribution equallyLong = distribute(6000, 5000, 5000);
        CHECK(equallyLong.in.toMs == 3000);
        CHECK(equallyLong.out.fromMs == 3000);
        CHECK(equallyLong.out.toMs == 6000);
        CHECK(equallyLong.in.compressed);
        CHECK(equallyLong.out.compressed);

        // 2 : 1 — die laengere Blende behaelt den groesseren Teil
        const Distribution unequal = distribute(6000, 8000, 4000);
        CHECK(unequal.in.toMs == 4000);
        CHECK(unequal.out.fromMs == 4000);

        // wieder laenger gezogen: die eingestellten Weiten sind zurueck
        const Distribution longLength = distribute(20000, 5000, 5000);
        CHECK(longLength.in.toMs == 5000);
        CHECK(longLength.out.fromMs == 15000);
        CHECK_FALSE(longLength.in.compressed);
    }

    TEST_CASE("A fade alone that is longer than the clip fills it")
    {
        const Distribution v = distribute(4000, 8000, 0);
        CHECK(v.in.fromMs == 0);
        CHECK(v.in.toMs == 4000);
        CHECK(v.in.compressed);
        CHECK(v.out.extentMs() == 0);
    }

    TEST_CASE("A segment that overlaps the fade-in is compressed with it")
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

    TEST_CASE("A segment at the edge moves inside; the fade-out stays last")
    {
        const Distribution alone = distribute(10000, 0, 0, {{1.0, 2000}});
        CHECK(alone.pieces[0].fromMs == 8000);
        CHECK(alone.pieces[0].toMs == 10000);
        CHECK_FALSE(alone.pieces[0].compressed);

        const Distribution withFadeOut = distribute(10000, 0, 1000, {{1.0, 2000}});
        CHECK(withFadeOut.pieces[0].fromMs == 8000);
        CHECK(withFadeOut.pieces[0].toMs == 9333);
        CHECK(withFadeOut.out.fromMs == 9333);
        CHECK(withFadeOut.out.toMs == 10000);
    }

    TEST_CASE("Segments come back in the order of the input but lie by their placement")
    {
        // das zweite liegt vor dem ersten; beide ueberdecken sich
        const Distribution v = distribute(10000, 0, 0, {{0.6, 4000}, {0.4, 4000}});
        REQUIRE(v.pieces.size() == 2);
        CHECK(v.pieces[1].fromMs == 2000);
        CHECK(v.pieces[1].toMs == 5000);
        CHECK(v.pieces[0].fromMs == 5000);
        CHECK(v.pieces[0].toMs == 8000);
    }

    TEST_CASE("The position share keeps a segment at its position when stretching")
    {
        const Distribution brief = distribute(10000, 0, 0, {{0.25, 1000}});
        const Distribution longLength = distribute(20000, 0, 0, {{0.25, 1000}});
        CHECK(brief.pieces[0].fromMs == 2000);
        CHECK(longLength.pieces[0].fromMs == 4500);
        CHECK(longLength.pieces[0].extentMs() == 1000);  // die Weite bleibt
    }
}
