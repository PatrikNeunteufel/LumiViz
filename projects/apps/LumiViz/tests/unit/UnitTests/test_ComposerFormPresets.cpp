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
struct Wurzel
{
    explicit Wurzel(const QString& pfad) { formpresets::setRootForTests(pfad); }
    ~Wurzel() { formpresets::setRootForTests({}); }
    Wurzel(const Wurzel&) = delete;
    Wurzel& operator=(const Wurzel&) = delete;
};

QStringList namen(FormArt art)
{
    QStringList aus;
    for (const formpresets::Entry& e : formpresets::list(art))
        aus << (e.bundled ? QStringLiteral("[%1]").arg(e.name) : e.name);
    return aus;
}

}  // namespace

TEST_SUITE("ComposerFormPresets")
{
    TEST_CASE("Speichern, listen, laden, loeschen — je Art im eigenen Ordner")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Wurzel wurzel(dir.path());
        CHECK(formpresets::list(FormArt::Fade).empty());

        LevelShape blende = simpleFade(CurveShape::Bezier, {0.2, 0.9, 0.5, 1.0});
        blende.points.insert(blende.points.begin() + 1, ShapePoint{0.6, 0.4});
        QString pfad;
        REQUIRE(formpresets::save(QStringLiteral("Mein Anlauf"), blende, &pfad));
        CHECK(pfad.endsWith(QStringLiteral("user/composer/fades/Mein Anlauf.lvfade")));
        REQUIRE(formpresets::save(QStringLiteral("Tal"), dip()));

        // getrennte Listen
        CHECK(namen(FormArt::Fade) == QStringList{QStringLiteral("Mein Anlauf")});
        CHECK(namen(FormArt::Piece) == QStringList{QStringLiteral("Tal")});

        LevelShape gelesen;
        REQUIRE(formpresets::load(pfad, FormArt::Fade, gelesen));
        CHECK(same(gelesen, blende));
        // die andere Art wird abgelehnt, die Form bleibt, wie sie war
        LevelShape unberuehrt = dip();
        CHECK_FALSE(formpresets::load(pfad, FormArt::Piece, unberuehrt));
        CHECK(same(unberuehrt, dip()));

        // der Name wird bereinigt; ein leerer ist keiner
        REQUIRE(formpresets::save(QStringLiteral("  a/b:c  "), simpleFade(), &pfad));
        CHECK(QFileInfo(pfad).completeBaseName() == QStringLiteral("a_b_c"));
        CHECK_FALSE(formpresets::save(QStringLiteral("   "), simpleFade()));

        // finden ohne Gross / Klein, loeschen
        const formpresets::Entry tal = formpresets::find(FormArt::Piece, QStringLiteral("TAL"));
        REQUIRE_FALSE(tal.filePath.isEmpty());
        CHECK(formpresets::find(FormArt::Fade, QStringLiteral("Tal")).filePath.isEmpty());
        CHECK(formpresets::deleteEntry(FormArt::Piece, tal));
        CHECK(formpresets::list(FormArt::Piece).empty());
    }

    TEST_CASE("Ein eigenes Preset verdraengt das mitgelieferte; mitgelieferte sind geschuetzt")
    {
        QTemporaryDir dir;
        REQUIRE(dir.isValid());
        const Wurzel wurzel(dir.path());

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
        CHECK(namen(FormArt::Fade) == QStringList{QStringLiteral("[Linear]"), QStringLiteral("[Weich]")});

        REQUIRE(formpresets::save(QStringLiteral("weich"), simpleFade(CurveShape::SCurve)));
        CHECK(namen(FormArt::Fade) == QStringList{QStringLiteral("[Linear]"), QStringLiteral("weich")});
        LevelShape gelesen;
        REQUIRE(formpresets::load(formpresets::find(FormArt::Fade, QStringLiteral("Weich")).filePath,
                                  FormArt::Fade, gelesen));
        CHECK(gelesen.points.front().form == CurveShape::SCurve);  // das eigene

        // ein mitgeliefertes loescht die App nicht
        const formpresets::Entry linear = formpresets::find(FormArt::Fade, QStringLiteral("Linear"));
        REQUIRE(linear.bundled);
        CHECK_FALSE(formpresets::deleteEntry(FormArt::Fade, linear));
        CHECK(QFile::exists(linear.filePath));
        // und auch nichts ausserhalb des Benutzerordners, selbst wenn der Eintrag es behauptet
        formpresets::Entry falsch = linear;
        falsch.bundled = false;
        CHECK_FALSE(formpresets::deleteEntry(FormArt::Fade, falsch));

        // unlesbar oder fremd: abgelehnt
        QFile kaputt(QDir(asset).filePath(QStringLiteral("Kaputt.lvfade")));
        REQUIRE(kaputt.open(QIODevice::WriteOnly));
        kaputt.write("{ kein json");
        kaputt.close();
        CHECK_FALSE(formpresets::load(kaputt.fileName(), FormArt::Fade, gelesen));
        QFile fremd(QDir(asset).filePath(QStringLiteral("Fremd.lvfade")));
        REQUIRE(fremd.open(QIODevice::WriteOnly));
        fremd.write(R"({"format":"etwas-anderes","points":[]})");
        fremd.close();
        CHECK_FALSE(formpresets::load(fremd.fileName(), FormArt::Fade, gelesen));
    }

    TEST_CASE("Jedes mitgelieferte Kurven-Preset laedt und ist von seiner Art")
    {
        for (const FormArt art : {FormArt::Fade, FormArt::Piece})
        {
            const QString ordner = formpresets::assetFolder(art);
            REQUIRE_MESSAGE(!ordner.isEmpty(), "asset/composer nicht gefunden");
            int mitgeliefert = 0;
            for (const formpresets::Entry& e : formpresets::list(art))
            {
                if (!e.bundled) continue;
                ++mitgeliefert;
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
            CHECK(mitgeliefert == (art == FormArt::Fade ? 7 : 4));
        }
        // die sieben Formen aus C4 Teil 1 sind als Blenden da
        LevelShape bezier;
        REQUIRE(formpresets::load(formpresets::find(FormArt::Fade, QStringLiteral("Bezier")).filePath,
                                  FormArt::Fade, bezier));
        CHECK(same(bezier, simpleFade(CurveShape::Bezier)));
        LevelShape weich;
        REQUIRE(formpresets::load(formpresets::find(FormArt::Piece, QStringLiteral("Dip Soft")).filePath,
                                  FormArt::Piece, weich));
        CHECK(same(weich, dip()));
    }
}
