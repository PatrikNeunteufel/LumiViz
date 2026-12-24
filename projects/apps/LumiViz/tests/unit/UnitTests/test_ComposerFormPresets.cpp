/**
 ****************************************************************************************
 * @file   test_ComposerFormPresets.cpp
 * @brief  Composer, Stufe C4 Teil 2: Kurvenformen als Presets — Blenden und Stuecke
 *         (docs/ui/Composer_Konzept.md §9)
 *
 * @author Patrik Neunteufel
 * @date   October 2026
 *
 * @details
 * Kein Fenster. Speichern, Listen, Laden und Loeschen in einer Test-Wurzel; die
 * zwei Arten liegen getrennt und lassen sich nicht vertauschen; ein eigenes
 * Preset verdraengt ein mitgeliefertes gleichen Namens, mitgelieferte bleiben
 * geschuetzt. Dazu: jedes mitgelieferte Preset des Repos laedt.
 *
 * Rueckbau (Konzept §12): diese Datei loeschen, Zeile in Source.cmake nehmen.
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

/// Setzt die Test-Wurzel und nimmt sie am Ende wieder weg.
struct Root
{
    explicit Root(const QString& filePath) { formpresets::setRootForTests(filePath); }
    ~Root() { formpresets::setRootForTests({}); }
    Root(const Root&) = delete;
    Root& operator=(const Root&) = delete;
};

QStringList names(FormArt art)
{
    QStringList out;
    for (const formpresets::Entry& e : formpresets::list(art))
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
        CHECK(formpresets::list(FormArt::Fade).empty());

        LevelShape fade = simpleFade(CurveShape::Bezier, {0.2, 0.9, 0.5, 1.0});
        fade.points.insert(fade.points.begin() + 1, ShapePoint{0.6, 0.4});
        QString filePath;
        REQUIRE(formpresets::save(QStringLiteral("Mein Anlauf"), fade, &filePath));
        CHECK(filePath.endsWith(QStringLiteral("user/composer/fades/Mein Anlauf.lvfade")));
        REQUIRE(formpresets::save(QStringLiteral("Tal"), dip()));

        // getrennte Listen
        CHECK(names(FormArt::Fade) == QStringList{QStringLiteral("Mein Anlauf")});
        CHECK(names(FormArt::Piece) == QStringList{QStringLiteral("Tal")});

        LevelShape loaded;
        REQUIRE(formpresets::load(filePath, FormArt::Fade, loaded));
        CHECK(same(loaded, fade));
        // die andere Art wird abgelehnt, die Form bleibt, wie sie war
        LevelShape untouched = dip();
        CHECK_FALSE(formpresets::load(filePath, FormArt::Piece, untouched));
        CHECK(same(untouched, dip()));

        // der Name wird bereinigt; ein leerer ist keiner
        REQUIRE(formpresets::save(QStringLiteral("  a/b:c  "), simpleFade(), &filePath));
        CHECK(QFileInfo(filePath).completeBaseName() == QStringLiteral("a_b_c"));
        CHECK_FALSE(formpresets::save(QStringLiteral("   "), simpleFade()));

        // finden ohne Gross / Klein, loeschen
        const formpresets::Entry valley = formpresets::find(FormArt::Piece, QStringLiteral("TAL"));
        REQUIRE_FALSE(valley.filePath.isEmpty());
        CHECK(formpresets::find(FormArt::Fade, QStringLiteral("Tal")).filePath.isEmpty());
        CHECK(formpresets::deleteEntry(FormArt::Piece, valley));
        CHECK(formpresets::list(FormArt::Piece).empty());
    }

    TEST_CASE("An own preset displaces the bundled one; bundled ones are protected")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Root root(dir.path());

        // zwei mitgelieferte: von Hand in den Asset-Ordner der Test-Wurzel
        const QString asset = formpresets::assetFolder(FormArt::Fade);
        REQUIRE(QDir().mkpath(asset));
        for (const char* name : {"Linear", "Weich"})
        {
            QFile f(QDir(asset).filePath(QString::fromLatin1(name) + QStringLiteral(".lvfade")));
            REQUIRE(f.open(QIODevice::WriteOnly));
            f.write(R"({"format":"lumiviz-curve","version":1,"kind":"fade",)"
                    R"("points":[{"x":0,"y":0,"curve":0},{"x":1,"y":1,"curve":0}]})");
        }
        CHECK(names(FormArt::Fade) == QStringList{QStringLiteral("[Linear]"), QStringLiteral("[Weich]")});

        REQUIRE(formpresets::save(QStringLiteral("weich"), simpleFade(CurveShape::SCurve)));
        CHECK(names(FormArt::Fade) == QStringList{QStringLiteral("[Linear]"), QStringLiteral("weich")});
        LevelShape loaded;
        REQUIRE(formpresets::load(formpresets::find(FormArt::Fade, QStringLiteral("Weich")).filePath,
                                  FormArt::Fade, loaded));
        CHECK(loaded.points.front().form == CurveShape::SCurve);  // das eigene

        // ein mitgeliefertes loescht die App nicht
        const formpresets::Entry linear = formpresets::find(FormArt::Fade, QStringLiteral("Linear"));
        REQUIRE(linear.bundled);
        CHECK_FALSE(formpresets::deleteEntry(FormArt::Fade, linear));
        CHECK(QFile::exists(linear.filePath));
        // und auch nichts ausserhalb des Benutzerordners, selbst wenn der Eintrag es behauptet
        formpresets::Entry wrong = linear;
        wrong.bundled = false;
        CHECK_FALSE(formpresets::deleteEntry(FormArt::Fade, wrong));

        // unlesbar oder fremd: abgelehnt
        QFile broken(QDir(asset).filePath(QStringLiteral("Kaputt.lvfade")));
        REQUIRE(broken.open(QIODevice::WriteOnly));
        broken.write("{ kein json");
        broken.close();
        CHECK_FALSE(formpresets::load(broken.fileName(), FormArt::Fade, loaded));
        QFile foreign(QDir(asset).filePath(QStringLiteral("Fremd.lvfade")));
        REQUIRE(foreign.open(QIODevice::WriteOnly));
        foreign.write(R"({"format":"etwas-anderes","points":[]})");
        foreign.close();
        CHECK_FALSE(formpresets::load(foreign.fileName(), FormArt::Fade, loaded));
    }

    TEST_CASE("Every bundled curve preset loads and is of its kind")
    {
        for (const FormArt art : {FormArt::Fade, FormArt::Piece})
        {
            const QString folder = formpresets::assetFolder(art);
            REQUIRE_MESSAGE(!folder.isEmpty(), "asset/composer not found");
            int bundled = 0;
            for (const formpresets::Entry& e : formpresets::list(art))
            {
                if (!e.bundled) continue;
                ++bundled;
                CAPTURE(e.name.toStdString());
                LevelShape form;
                REQUIRE(formpresets::load(e.filePath, art, form));
                CHECK(form.art == art);
                CHECK(form.points.size() >= 2);
                if (art == FormArt::Fade)
                {
                    CHECK(form.value(0.0) == doctest::Approx(0.0));
                    CHECK(form.value(1.0) == doctest::Approx(1.0));
                }
                else if (e.name == QLatin1String("Late fade in"))
                {
                    // Entscheid Patrik S100 (a): gedacht fuer den Clip-ANFANG — es beginnt
                    // unten (der Clip laeuft unsichtbar) und endet auf dem Grundpegel.
                    // Mitten im Clip gaebe es an seinem Anfang einen Sprung auf null.
                    CHECK(form.value(0.0) == doctest::Approx(0.0));
                    CHECK(form.value(0.5) == doctest::Approx(0.0));
                    CHECK(form.value(0.8) == doctest::Approx(0.5));
                    CHECK(form.value(1.0) == doctest::Approx(1.0));
                }
                else
                {
                    // ein Stueck beginnt und endet auf dem Grundpegel — kein Sprung an den Raendern
                    CHECK(form.value(0.0) == doctest::Approx(1.0));
                    CHECK(form.value(1.0) == doctest::Approx(1.0));
                }
            }
            CHECK(bundled == (art == FormArt::Fade ? 7 : 4));
        }
        // die sieben Formen aus C4 Teil 1 sind als Blenden da
        LevelShape bezier;
        REQUIRE(formpresets::load(formpresets::find(FormArt::Fade, QStringLiteral("Bezier")).filePath,
                                  FormArt::Fade, bezier));
        CHECK(same(bezier, simpleFade(CurveShape::Bezier)));
        LevelShape soft;
        REQUIRE(formpresets::load(formpresets::find(FormArt::Piece, QStringLiteral("Dip Soft")).filePath,
                                  FormArt::Piece, soft));
        CHECK(same(soft, dip()));
    }
}
