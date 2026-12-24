/**
 * @file test_ShapeSvg.cpp
 * @brief Klang aus einer Form, Stufe 20b: Konturen aus einem SVG
 *        (shape/SvgKonturen.hpp) und Open SVG... im Fenster Edit shape
 *        (docs/audio/Shape_Konzept.md §8, §8a; Entscheide Patrik S1 a, S120,
 *        O1 a und O2 a, S122)
 *
 * Ohne Ton und ohne gezeigtes Fenster. Die kleinen SVG stehen im Test; der
 * letzte Fall liest Patriks Proben unter `asset/shapes` (vom Arbeitsordner
 * aus — die Test-Exe aus dem Projekt-Root starten) und meldet, was ankommt.
 */

#include <doctest.h>

#include "loop/ShapeWindow.hpp"
#include "shape/Contour.hpp"
#include "shape/SvgContours.hpp"

#include <QApplication>
#include <QDir>
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>

#include <cmath>
#include <string>
#include <vector>

using namespace lumi::loop;
namespace shape = lumi::shape;

namespace
{

QByteArray svg(const char* svgBody, const char* viewBox = "0 0 100 100")
{
    return QByteArray("<svg xmlns='http://www.w3.org/2000/svg' viewBox='") + viewBox + "'>" + svgBody + "</svg>";
}

/// Wie potrace schreibt: eine Gruppe mit y nach oben, ein Pfad mit Umriss und Loch.
const char* const kPotrace =
    "<g transform='translate(0,100) scale(0.1,-0.1)' fill='#000000' stroke='none'>"
    "<path d='M100 100 L900 100 L900 900 L100 900 Z M300 300 L700 300 L700 700 L300 700 Z'/></g>";

/// `zahl` Quadrate, jedes groesser als das vorige.
QByteArray squares(int number)
{
    std::string svgBody;
    for (int i = 0; i < number; ++i)
        svgBody += "<rect x='" + std::to_string(i * 14) + "' y='0' width='" + std::to_string(i + 1) + "' height='" +
                 std::to_string(i + 1) + "' fill='#ff0000'/>";
    return svg(svgBody.c_str(), "0 0 1000 100");
}

QString write(const QTemporaryDir& folder, const char* name, const QByteArray& content)
{
    const QString filePath = QDir(folder.path()).filePath(QLatin1String(name));
    QFile file(filePath);
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.write(content);
    return filePath;
}

}  // namespace

TEST_CASE("Shape SVG: subpaths become contours — placement; holes; open lines; color; invisible parts drop out")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    // --- ein Pfad mit Kurven (wie shape-heart.svg in asset/shapes): eine Kontur, Kurven bleiben Kurven
    const shape::SvgContours heart = shape::svgContours(svg(
        "<path d='M438.82 41.18c-54.9-54.9-143.92-54.9-198.82 0-54.9-54.9-143.92-54.9-198.82 0-54.9 54.9-54.9 143.92 0 198.82L240 "
        "438.82 438.82 240c54.9-54.9 54.9-143.92 0-198.82Z' fill='#808'></path>",
        "0 0 480 438.82"));
    REQUIRE(heart.loaded);
    REQUIRE(heart.parts.size() == 1);
    CHECK(heart.frame == QRectF(0.0, 0.0, 480.0, 438.82));
    CHECK(heart.parts[0].color.isEmpty());  // eine Farbe fuer alle: die der Reihe (O3 a)
    CHECK_FALSE(heart.parts[0].open);
    CHECK(heart.parts[0].selected);
    const QRectF placement = heart.parts[0].path.boundingRect();
    CHECK(placement.left() == doctest::Approx(0.0).epsilon(0.01));
    CHECK(placement.right() == doctest::Approx(480.0).epsilon(0.01));
    CHECK(placement.bottom() == doctest::Approx(438.82).epsilon(0.01));
    bool curve = false;
    for (int i = 0; i < heart.parts[0].path.elementCount(); ++i)
        curve = curve || heart.parts[0].path.elementAt(i).type == QPainterPath::CurveToElement;
    CHECK(curve);

    // --- wie potrace: y nach oben in einer Gruppe, Umriss und Loch in einem Pfad — zwei Konturen, an ihrer Stelle
    const shape::SvgContours potrace = shape::svgContours(svg(kPotrace));
    REQUIRE(potrace.parts.size() == 2);
    CHECK(potrace.parts[0].path.boundingRect() == QRectF(10.0, 10.0, 80.0, 80.0));
    CHECK(potrace.parts[1].path.boundingRect() == QRectF(30.0, 30.0, 40.0, 40.0));
    CHECK(potrace.parts[0].length == doctest::Approx(320.0));
    CHECK(potrace.parts[1].length == doctest::Approx(160.0));
    CHECK(potrace.parts[0].selected);
    CHECK(potrace.parts[1].selected);  // hoechstens acht: alle mit Haken (O2 a)
    CHECK(potrace.parts[0].color.isEmpty());  // beide schwarz: die Farben der Reihe (O3 a)
    CHECK(potrace.parts[1].color.isEmpty());

    // --- eine offene Linie (nur Strich) wird mit einer Strecke geschlossen; Rechteck und Kreis kommen an
    const shape::SvgContours mixed = shape::svgContours(svg(
        "<polyline points='10,10 50,10 50,50' fill='none' stroke='#ffff00'/>"
        "<rect x='10' y='60' width='30' height='10' fill='#00ff00'/>"
        "<circle cx='70' cy='70' r='10' fill='#0000ff'/>"
        "<path d='M0 0 L10 0 L10 10 Z' fill='none'/>"));  // unsichtbar: faellt weg
    REQUIRE(mixed.parts.size() == 3);
    CHECK(mixed.parts[0].open);
    CHECK(mixed.parts[0].color == QStringLiteral("#ffff00"));
    CHECK(mixed.parts[0].length == doctest::Approx(80.0 + std::sqrt(3200.0)));
    CHECK(shape::pathAsText(mixed.parts[0].path).endsWith(QStringLiteral("Z")));
    CHECK(mixed.parts[1].path.boundingRect() == QRectF(10.0, 60.0, 30.0, 10.0));
    CHECK(mixed.parts[2].path.boundingRect().center().x() == doctest::Approx(70.0));
    CHECK(mixed.parts[2].color == QStringLiteral("#0000ff"));

    // --- kein SVG, oder nichts zu sehen
    CHECK_FALSE(shape::svgContours(QByteArray("kein svg")).loaded);
    CHECK_FALSE(shape::svgContours(QByteArray()).loaded);
    const shape::SvgContours emptyDrawing = shape::svgContours(svg("<g></g>"));
    CHECK(emptyDrawing.loaded);
    CHECK(emptyDrawing.parts.empty());
    // eine Farbe ueber eine CSS-Variable (wie die Dateien `-raw` unter asset/shapes/2) kennt Qt Svg nicht:
    // der Pfad ist unsichtbar und kommt nicht an
    const shape::SvgContours variable = shape::svgContours(svg("<path d='M0 0 L10 0 L10 10' fill='none' stroke='var(--x, currentColor)'/>"));
    CHECK(variable.loaded);
    CHECK(variable.parts.empty());
    CHECK_FALSE(shape::readSvgContours(QStringLiteral("gibt/es/nicht.svg")).loaded);
}

TEST_CASE("Shape SVG: more than 64 — the longest stay in their order; the check mark for all up to eight or else the longest")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    const shape::SvgContours seventy = shape::svgContours(squares(70));
    REQUIRE(seventy.parts.size() == static_cast<std::size_t>(shape::kContoursMax));
    CHECK(seventy.dropped == 6);
    // die sechs kleinsten (die ersten sechs der Datei) sind weg, die Reihenfolge bleibt
    CHECK(seventy.parts.front().length == doctest::Approx(4.0 * 7.0));
    CHECK(seventy.parts.back().length == doctest::Approx(4.0 * 70.0));
    int checked = 0;
    for (const shape::SvgPart& t : seventy.parts) checked += t.selected ? 1 : 0;
    CHECK(checked == 1);
    CHECK(seventy.parts.back().selected);

    const shape::SvgContours acht = shape::svgContours(squares(8));
    REQUIRE(acht.parts.size() == 8);
    CHECK(acht.dropped == 0);
    for (const shape::SvgPart& t : acht.parts) CHECK(t.selected);

    const shape::SvgContours nine = shape::svgContours(squares(9));
    REQUIRE(nine.parts.size() == 9);
    checked = 0;
    for (const shape::SvgPart& t : nine.parts) checked += t.selected ? 1 : 0;
    CHECK(checked == 1);
    CHECK(nine.parts.back().selected);
}

TEST_CASE("Shape SVG in the window: Open SVG... replaces or adds — fitted; one step for Undo; the row about the dropped ones")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    QTemporaryDir folder;
    REQUIRE(folder.isValid());
    const QString potrace = write(folder, "potrace.svg", svg(kPotrace));
    const QString two = write(folder, "zwei.svg",
                                  svg("<rect x='0' y='0' width='1000' height='500' fill='#00ff00'/>"
                                      "<circle cx='500' cy='250' r='100' fill='#0000ff'/>",
                                      "0 0 1000 500"));
    const QString seventy = write(folder, "siebzig.svg", squares(70));
    const QString emptyDrawing = write(folder, "leer.svg", svg("<g></g>"));
    const QString broken = write(folder, "kaputt.svg", QByteArray("kein svg"));

    ShapeWindow window;
    window.area()->resize(400, 400);
    CHECK(window.findChild<QPushButton*>(QStringLiteral("shapeOpenSvg"))->isEnabled());
    CHECK(window.findChild<QPushButton*>(QStringLiteral("shapeOpenImage"))->isEnabled());  // seit 20c

    // --- in eine leere Zeichnung: in den eigenen Massen, die Herkunft wird SVG — auch wenn Add verlangt ist
    REQUIRE(window.takeSvg(potrace, ShapeWindow::InsertMode::Add) == 2);
    const shape::Drawing& z = window.drawing();
    CHECK(z.origin.art == shape::OriginKind::Svg);
    CHECK(z.origin.source == QStringLiteral("potrace.svg"));
    CHECK(z.contours[0].path.boundingRect() == QRectF(10.0, 10.0, 80.0, 80.0));
    CHECK(z.contours[0].color == shape::contourColor(z.contours[0].id));  // schwarz in der Datei: die Reihe (O3 a)
    CHECK(z.contours[1].color == shape::contourColor(z.contours[1].id));
    CHECK(z.contours[0].color != z.contours[1].color);
    CHECK(window.area()->view().contains(QRectF(10.0, 10.0, 80.0, 80.0)));
    CHECK(window.current() == 1);
    CHECK(window.form() != nullptr);

    // --- Add: ans Ende, eingepasst in den Ausschnitt ohne seinen Rand; die Herkunft bleibt
    const QRectF view = window.area()->view();
    REQUIRE(window.takeSvg(two, ShapeWindow::InsertMode::Add) == 2);
    REQUIRE(z.contours.size() == 4);
    CHECK(z.origin.source == QStringLiteral("potrace.svg"));
    const QRectF rectangle = z.contours[2].path.boundingRect();
    CHECK(rectangle.width() == doctest::Approx(view.width() / 1.5));
    CHECK(rectangle.height() == doctest::Approx(view.width() / 1.5 / 2.0));
    CHECK(rectangle.center().x() == doctest::Approx(view.center().x()));
    CHECK(rectangle.center().y() == doctest::Approx(view.center().y()));
    CHECK(z.contours[3].path.boundingRect().center().x() == doctest::Approx(view.center().x()));
    CHECK(window.current() == z.contours[2].id);

    // --- ein Schritt fuer Undo
    REQUIRE(window.undo());
    CHECK(window.drawing().contours.size() == 2);

    // --- Replace: die bisherigen fallen weg, die Kennungen laufen weiter
    REQUIRE(window.takeSvg(two, ShapeWindow::InsertMode::Replace) == 2);
    REQUIRE(z.contours.size() == 2);
    CHECK(z.contours[0].id > 2);
    CHECK(z.origin.source == QStringLiteral("zwei.svg"));
    CHECK(z.contours[0].path.boundingRect() == QRectF(0.0, 0.0, 1000.0, 500.0));  // in den eigenen Massen

    // --- mehr als 64: die Zeile unter der Liste
    auto* row = window.findChild<QLabel*>(QStringLiteral("shapeLeftOut"));
    REQUIRE(row != nullptr);
    CHECK(row->text().isEmpty());
    REQUIRE(window.takeSvg(seventy, ShapeWindow::InsertMode::Replace) == 64);
    CHECK(window.dropped() == 6);
    CHECK(row->text() == QStringLiteral("6 smaller ones left out"));
    int checked = 0;
    for (const shape::Contour& k : z.contours) checked += k.selected ? 1 : 0;
    CHECK(checked == 1);
    // eine volle Zeichnung nimmt nichts mehr — die neuen zaehlen zu den weggefallenen
    CHECK(window.takeSvg(two, ShapeWindow::InsertMode::Add) == 0);
    CHECK(z.contours.size() == 64);
    CHECK(window.dropped() == 8);

    // --- nichts zu sehen, oder kein SVG: nichts geschieht, auch kein Schritt fuer Undo
    REQUIRE(window.undo());  // zurueck vor das volle Hinzufuegen
    const std::size_t previous = window.drawing().contours.size();
    CHECK(window.takeSvg(emptyDrawing, ShapeWindow::InsertMode::Add) == 0);
    CHECK(window.takeSvg(broken, ShapeWindow::InsertMode::Add) == -1);
    CHECK(window.takeSvg(QDir(folder.path()).filePath(QStringLiteral("fehlt.svg")), ShapeWindow::InsertMode::Replace) == -1);
    CHECK(window.drawing().contours.size() == previous);
    REQUIRE(window.undo());
    CHECK(window.drawing().origin.source == QStringLiteral("zwei.svg"));

    // --- eine neue Zeichnung beginnt ohne weggefallene
    window.beginNew();
    CHECK(window.dropped() == 0);
    CHECK(row->text().isEmpty());
}

TEST_CASE("Shape SVG: Patrik's samples under asset/shapes — each one read; at most 64; the measurement per file")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};
    const QString root = QDir::current().filePath(QStringLiteral("asset/shapes"));
    if (!QFileInfo(root).isDir())
    {
        MESSAGE("asset/shapes not found (start the test exe from the project root) — nothing checked");
        return;
    }
    int files = 0;
    int upToEight = 0;
    int withDropped = 0;
    int openContours = 0;
    int without = 0;  ///< Dateien ohne Kontur (Farben ueber CSS-Variablen)
    qint64 slowestMs = 0;
    QString slowest;
    QDirIterator search(root, {QStringLiteral("*.svg")}, QDir::Files, QDirIterator::Subdirectories);
    while (search.hasNext())
    {
        const QString file = search.next();
        QElapsedTimer clock;
        clock.start();
        const shape::SvgContours svg = shape::readSvgContours(file);
        const qint64 ms = clock.elapsed();
        if (ms > slowestMs)
        {
            slowestMs = ms;
            slowest = QFileInfo(file).fileName();
        }
        INFO(file.toStdString());
        CHECK(svg.loaded);
        CHECK(svg.parts.size() <= static_cast<std::size_t>(shape::kContoursMax));
        ++files;
        // leer darf nur sein, was seine Farben ueber CSS-Variablen nennt (Qt Svg kennt sie nicht)
        QFile raw(file);
        REQUIRE(raw.open(QIODevice::ReadOnly));
        const bool cssVariables = raw.readAll().contains("var(--");
        CHECK((!svg.parts.empty() || cssVariables));
        if (svg.parts.empty()) ++without;
        if (svg.parts.size() <= static_cast<std::size_t>(shape::kSvgAllSelected) && svg.dropped == 0) ++upToEight;
        if (svg.dropped > 0) ++withDropped;
        for (const shape::SvgPart& t : svg.parts) openContours += t.open ? 1 : 0;
    }
    MESSAGE(files << " files: " << upToEight << " with at most eight contours, " << withDropped
                    << " with more than 64, " << without << " without a contour (CSS variables); " << openContours << " open contours closed; at the longest " << slowestMs
                    << " ms (" << slowest.toStdString() << ")");
    CHECK(files > 0);

    // `LUMIVIZ_SHAPE_SVG_BILD=<datei.png>`: drei Proben im Fenster, je ein Bild (`_1` bis `_3`)
    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_SVG_BILD"); !target.isEmpty())
    {
        const QStringList probes = {QStringLiteral("1/1299642.svg"), QStringLiteral("1/rocketship8.svg"),
                                    QStringLiteral("2/flow-lines-2026-10-13.svg")};
        for (int i = 0; i < probes.size(); ++i)
        {
            ShapeWindow window;
            window.setAttribute(Qt::WA_DontShowOnScreen);
            window.show();  // das Layout steht erst nach dem Zeigen; auf den Bildschirm kommt nichts
            QCoreApplication::processEvents();
            CHECK(window.takeSvg(QDir(root).filePath(probes[i]), ShapeWindow::InsertMode::Replace) > 0);
            QCoreApplication::processEvents();
            const QString file = QString(target).replace(QStringLiteral(".png"), QStringLiteral("_%1.png").arg(i + 1));
            CHECK(window.grab().save(file));
            window.hide();
        }
    }
}
