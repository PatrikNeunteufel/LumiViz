/**
 ****************************************************************************************
 * @file   test_ComposerFormPresets.cpp
 * @brief  Composer, stage C4 part 2: curve shapes as presets — fades and segments
 *         (docs/ui/Composer_Konzept.md §9)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * No window. Saving, listing, loading and deleting in a test root; the
 * two kinds are stored separately and cannot be mixed up; a user's own
 * preset displaces a bundled one of the same name, bundled ones stay
 * protected. In addition: every bundled preset of the repo loads.
 *
 * Removal (concept §12): delete this file, take the line out of Source.cmake.
 ****************************************************************************************
 */

#include <doctest.h>

#include "composer/FormPresets.hpp"

#include <QDir>
#include <QFile>
#include <QStringList>
#include <QTemporaryDir>

using namespace lumi::composer;

namespace
{

/// Sets the test root and removes it again at the end.
struct Root
{
    explicit Root(const QString& filePath) { formpresets::setRootForTests(filePath); }
    ~Root() { formpresets::setRootForTests({}); }
    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
};

QStringList names(FormKind kind)
{
    QStringList out;
    for (const formpresets::Entry& e : formpresets::list(kind))
        out << (e.bundled ? QStringLiteral("[%1]").arg(e.name) : e.name);
    return out;
}

}  // namespace

TEST_SUITE("ComposerShapePresets")
{
    TEST_CASE("Save; list; load; delete — per kind in its own folder")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Root root(dir.path());
        CHECK(formpresets::list(FormKind::Fade).empty());

        LevelShape fade = simpleFade(CurveShape::Bezier, {0.2, 0.9, 0.5, 1.0});
        fade.points.insert(fade.points.begin() + 1, ShapePoint{0.6, 0.4});
        QString filePath;
        REQUIRE(formpresets::save(QStringLiteral("Mein Anlauf"), fade, &filePath));
        CHECK(filePath.endsWith(QStringLiteral("user/composer/fades/Mein Anlauf.lvfade")));
        REQUIRE(formpresets::save(QStringLiteral("Tal"), dip()));

        // separate lists
        CHECK(names(FormKind::Fade) == QStringList{QStringLiteral("Mein Anlauf")});
        CHECK(names(FormKind::Piece) == QStringList{QStringLiteral("Tal")});

        LevelShape loaded;
        REQUIRE(formpresets::load(filePath, FormKind::Fade, loaded));
        CHECK(same(loaded, fade));
        // the other kind is rejected, the shape stays as it was
        LevelShape untouched = dip();
        CHECK_FALSE(formpresets::load(filePath, FormKind::Piece, untouched));
        CHECK(same(untouched, dip()));

        // the name is cleaned up; an empty one is none
        REQUIRE(formpresets::save(QStringLiteral("  a/b:c  "), simpleFade(), &filePath));
        CHECK(QFileInfo(filePath).completeBaseName() == QStringLiteral("a_b_c"));
        CHECK_FALSE(formpresets::save(QStringLiteral("   "), simpleFade()));

        // find regardless of case, delete
        const formpresets::Entry valley = formpresets::find(FormKind::Piece, QStringLiteral("TAL"));
        REQUIRE_FALSE(valley.filePath.isEmpty());
        CHECK(formpresets::find(FormKind::Fade, QStringLiteral("Tal")).filePath.isEmpty());
        CHECK(formpresets::deleteEntry(FormKind::Piece, valley));
        CHECK(formpresets::list(FormKind::Piece).empty());
    }

    TEST_CASE("An own preset displaces the bundled one; bundled ones are protected")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Root root(dir.path());

        // two bundled ones: by hand into the asset folder of the test root
        const QString asset = formpresets::assetFolder(FormKind::Fade);
        REQUIRE(QDir().mkpath(asset));
        for (const char* name : {"Linear", "Weich"})
        {
            QFile f(QDir(asset).filePath(QString::fromLatin1(name) + QStringLiteral(".lvfade")));
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(R"({"format":"lumiviz-curve","version":1,"kind":"fade",)"
                    R"("points":[{"x":0,"y":0,"curve":0},{"x":1,"y":1,"curve":0}]})");
        }
        CHECK(names(FormKind::Fade) == QStringList{QStringLiteral("[Linear]"), QStringLiteral("[Weich]")});

        REQUIRE(formpresets::save(QStringLiteral("weich"), simpleFade(CurveShape::SCurve)));
        CHECK(names(FormKind::Fade) == QStringList{QStringLiteral("[Linear]"), QStringLiteral("weich")});
        LevelShape loaded;
        REQUIRE(formpresets::load(formpresets::find(FormKind::Fade, QStringLiteral("Weich")).filePath,
                                  FormKind::Fade, loaded));
        CHECK(loaded.points.front().form == CurveShape::SCurve);  // the user's own

        // the app does not delete a bundled one
        const formpresets::Entry linear = formpresets::find(FormKind::Fade, QStringLiteral("Linear"));
        REQUIRE(linear.bundled);
        CHECK_FALSE(formpresets::deleteEntry(FormKind::Fade, linear));
        CHECK(QFile::exists(linear.filePath));
        // and nothing outside the user folder either, even if the entry claims so
        formpresets::Entry wrong = linear;
        wrong.bundled = false;
        CHECK_FALSE(formpresets::deleteEntry(FormKind::Fade, wrong));

        // unreadable or foreign: rejected
        QFile broken(QDir(asset).filePath(QStringLiteral("Kaputt.lvfade")));
        REQUIRE(broken.open(QIODevice::WriteOnly));
        broken.write("{ kein json");
        broken.close();
        CHECK_FALSE(formpresets::load(broken.fileName(), FormKind::Fade, loaded));
        QFile foreign(QDir(asset).filePath(QStringLiteral("Fremd.lvfade")));
        REQUIRE(foreign.open(QIODevice::WriteOnly));
        foreign.write(R"({"format":"etwas-anderes","points":[]})");
        foreign.close();
        CHECK_FALSE(formpresets::load(foreign.fileName(), FormKind::Fade, loaded));
    }

    TEST_CASE("Every bundled curve preset loads and is of its kind")
    {
        for (const FormKind kind : {FormKind::Fade, FormKind::Piece})
        {
            const QString folder = formpresets::assetFolder(kind);
            REQUIRE_MESSAGE(!folder.isEmpty(), "asset/composer not found");
            int bundled = 0;
            for (const formpresets::Entry& e : formpresets::list(kind))
            {
                if (!e.bundled) continue;
                ++bundled;
                CAPTURE(e.name.toStdString());
                LevelShape form;
                REQUIRE(formpresets::load(e.filePath, kind, form));
                CHECK(form.kind == kind);
                CHECK(form.points.size() >= 2);
                if (kind == FormKind::Fade)
                {
                    CHECK(form.value(0.0) == doctest::Approx(0.0));
                    CHECK(form.value(1.0) == doctest::Approx(1.0));
                }
                else if (e.name == QLatin1String("Late fade in"))
                {
                    // Decision Patrik S100 (a): meant for the START of the clip — it begins
                    // at the bottom (the clip runs invisibly) and ends at the base level.
                    // In the middle of the clip there would be a jump to zero at its beginning.
                    CHECK(form.value(0.0) == doctest::Approx(0.0));
                    CHECK(form.value(0.5) == doctest::Approx(0.0));
                    CHECK(form.value(0.8) == doctest::Approx(0.5));
                    CHECK(form.value(1.0) == doctest::Approx(1.0));
                }
                else
                {
                    // a segment begins and ends at the base level — no jump at the edges
                    CHECK(form.value(0.0) == doctest::Approx(1.0));
                    CHECK(form.value(1.0) == doctest::Approx(1.0));
                }
            }
            CHECK(bundled == (kind == FormKind::Fade ? 7 : 4));
        }
        // the seven shapes from C4 part 1 are present as fades
        LevelShape bezier;
        REQUIRE(formpresets::load(formpresets::find(FormKind::Fade, QStringLiteral("Bezier")).filePath,
                                  FormKind::Fade, bezier));
        CHECK(same(bezier, simpleFade(CurveShape::Bezier)));
        LevelShape soft;
        REQUIRE(formpresets::load(formpresets::find(FormKind::Piece, QStringLiteral("Dip Soft")).filePath,
                                  FormKind::Piece, soft));
        CHECK(same(soft, dip()));
    }
}
