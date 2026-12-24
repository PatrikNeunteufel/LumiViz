/**
 * @file test_ShapeKontur.cpp
 * @brief Klang aus einer Form, Stufe 19a: die Zeichnung aus Konturen, die Datei
 *        `.lvcontour`, wo sie liegt, und die Reihe (shape/Kontur.hpp;
 *        docs/audio/Shape_Konzept.md §5 und §7)
 *
 * Ohne Fenster und ohne Ton. Die eigenen Zeichnungen liegen in einem
 * Wegwerf-Ordner (`setzeEigenenKonturOrdnerFuerTests`). Nur der Fall zu den
 * mitgelieferten Formen braucht eine `QCoreApplication` — er liest
 * `asset/contours` aus dem Repo.
 */

#include <doctest.h>

#include "core/DataBackup.hpp"
#include "shape/Contour.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QColor>
#include <QImage>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPolygonF>
#include <QStringList>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

using namespace lumi::shape;

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// Der Ordner der eigenen Zeichnungen fuer einen Fall; danach wieder der echte.
struct OwnFolder
{
    QTemporaryDir tmp;
    QString folder;
    OwnFolder()
    {
        REQUIRE(tmp.isValid());
        folder = QDir(tmp.path()).filePath(QStringLiteral("contours"));
        setOwnContourFolderForTests(folder);
    }
    ~OwnFolder() { setOwnContourFolderForTests(QString()); }
};

QPainterPath square(double left, double top, double edge)
{
    QPainterPath filePath;
    filePath.moveTo(left, top);
    filePath.lineTo(left + edge, top);
    filePath.lineTo(left + edge, top + edge);
    filePath.lineTo(left, top + edge);
    filePath.closeSubpath();
    return filePath;
}

/// Ein Tropfen: eine Strecke, zwei Kurven.
QPainterPath drop()
{
    QPainterPath filePath;
    filePath.moveTo(10.5, 20.25);
    filePath.lineTo(60.0, 20.25);
    filePath.cubicTo(90.0, 20.25, 90.0, 80.125, 60.0, 80.125);
    filePath.cubicTo(30.0, 80.125, 0.1, 50.0, 10.5, 20.25);
    filePath.closeSubpath();
    return filePath;
}

/// Ein Kreis aus vielen Strecken, gegen den Uhrzeigersinn gesehen mit y nach oben.
QPainterPath circleCounterclockwise(double cx, double cy, double radius, int corners)
{
    QPainterPath filePath;
    for (int i = 0; i < corners; ++i)
    {
        const double angle = 2.0 * kPi * i / corners;
        const QPointF point(cx + radius * std::cos(angle), cy - radius * std::sin(angle));
        if (i == 0)
            filePath.moveTo(point);
        else
            filePath.lineTo(point);
    }
    filePath.closeSubpath();
    return filePath;
}

/// Die groesste Abweichung der Form mit `harmonische` Teiltoenen von ihren Punkten.
double deviation(const Series& r, const std::vector<Point>& points, double harmonics)
{
    double largest = 0.0;
    for (std::size_t n = 0; n < points.size(); ++n)
        largest = std::max(largest, std::abs(value(r, static_cast<double>(n) / static_cast<double>(points.size()), harmonics) - points[n]));
    return largest;
}

}  // namespace

TEST_CASE("Shape contour: the path as text — straight lines and curves come back exactly")
{
    const QPainterPath filePath = drop();
    const QString text = pathAsText(filePath);
    CHECK(text == QStringLiteral("M 10.5 20.25 L 60 20.25 C 90 20.25 90 80.125 60 80.125 C 30 80.125 0.1 50 10.5 20.25 Z"));
    QPainterPath loaded;
    REQUIRE(pathFromText(text, loaded));
    CHECK(loaded == filePath);
    CHECK(pathAsText(loaded) == text);

    // ein Vieleck: die schliessende Strecke steht da, dann Z
    const QString angular = pathAsText(square(0.0, 0.0, 10.0));
    CHECK(angular == QStringLiteral("M 0 0 L 10 0 L 10 10 L 0 10 L 0 0 Z"));
    REQUIRE(pathFromText(angular, loaded));
    CHECK(loaded == square(0.0, 0.0, 10.0));

    // ein offener Zug bleibt beim Lesen des Texts offen (geschlossen wird er erst als Kontur)
    REQUIRE(pathFromText(QStringLiteral("M 0 0 L 10 0 L 10 10"), loaded));
    CHECK(pathAsText(loaded) == QStringLiteral("M 0 0 L 10 0 L 10 10"));
    // Zeilenumbrueche und mehrere Luecken stoeren nicht
    REQUIRE(pathFromText(QStringLiteral("  M 0 0\n L 10   0 \t L 10 10 Z "), loaded));
    CHECK(loaded.elementCount() == 4);

    // kein Pfad: `gelesen` bleibt, wie es war
    const QPainterPath previous = loaded;
    for (const char* broken : {"", "M 0", "L 1 1", "M 0 0 L 1", "M 0 0 X 1 1", "M 0 0 C 1 1 2 2 3", "M a b L 1 1", "M 0 0", "Z",
                               "M 0 0 L nan 1"})
    {
        CAPTURE(broken);
        CHECK_FALSE(pathFromText(QString::fromLatin1(broken), loaded));
        CHECK(loaded == previous);
    }
}

TEST_CASE("Shape contour: the file .lvcontour — there and back; fixed ids; limits; a version from tomorrow")
{
    QTemporaryDir folder;
    REQUIRE(folder.isValid());

    // --- eine Zeichnung bauen: drei Konturen, eine davon nicht gewaehlt
    Drawing drawing;
    drawing.title = QStringLiteral("Probe");
    CHECK(drawing.newContour(QPainterPath()) == 0);  // ohne Pfad keine Kontur
    CHECK(drawing.newContour(drop(), QStringLiteral("Drop")) == 1);
    CHECK(drawing.newContour(square(100.0, 10.0, 40.0), QStringLiteral("Box"), QStringLiteral("#123456")) == 2);
    QPainterPath open;
    open.moveTo(200.0, 0.0);
    open.lineTo(240.0, 0.0);
    open.lineTo(220.0, 30.0);
    CHECK(drawing.newContour(open) == 3);
    REQUIRE(drawing.contours.size() == 3);
    CHECK(drawing.contours[0].color == contourColor(1));
    CHECK(drawing.contours[1].color == QStringLiteral("#123456"));
    CHECK(pathAsText(drawing.contours[2].path).endsWith(QStringLiteral(" Z")));  // eine Kontur ist geschlossen
    drawing.contours[2].selected = false;
    drawing.usage = Usage::OnePath;
    drawing.jumps = Jumps::ByHand;
    drawing.bridgings.push_back(Bridging{1, QPointF(60.0, 20.25), 2, QPointF(100.0, 10.0)});
    drawing.origin.art = OriginKind::Image;
    drawing.origin.source = QStringLiteral("foto.png");
    drawing.origin.settings = QJsonObject{{QStringLiteral("splitBy"), QStringLiteral("colour")}, {QStringLiteral("levels"), 6}};
    CHECK(drawing.nextId == 4);

    // --- als JSON und zurueck
    const QJsonObject json = alsJson(drawing);
    CHECK(json.value(QStringLiteral("format")).toString() == QStringLiteral("lumiviz-contour"));
    CHECK(json.value(QStringLiteral("version")).toInt() == kContourVersion);
    CHECK(kContourVersion == 1);
    CHECK(json.value(QStringLiteral("useAs")).toString() == QStringLiteral("onePath"));
    CHECK(json.value(QStringLiteral("jumps")).toString() == QStringLiteral("byHand"));
    CHECK(json.value(QStringLiteral("nextId")).toInt() == 4);
    REQUIRE(json.value(QStringLiteral("contours")).toArray().size() == 3);
    const QJsonObject first = json.value(QStringLiteral("contours")).toArray().at(0).toObject();
    CHECK(first.value(QStringLiteral("id")).toInt() == 1);
    CHECK(first.value(QStringLiteral("name")).toString() == QStringLiteral("Drop"));
    CHECK(first.value(QStringLiteral("path")).toString().startsWith(QStringLiteral("M 10.5 20.25 L 60 20.25 C ")));
    CHECK_FALSE(json.contains(QStringLiteral("coefficients")));  // die Reihe steht nicht in der Datei (D4 b)
    CHECK(json.value(QStringLiteral("source")).toObject().value(QStringLiteral("kind")).toString() == QStringLiteral("image"));
    Drawing loaded;
    loaded.name = QStringLiteral("bleibt");
    REQUIRE(fromJson(json, loaded));
    CHECK(loaded.name == QStringLiteral("bleibt"));
    loaded.name = drawing.name;
    CHECK(loaded == drawing);

    // --- als Datei und zurueck; ohne Titel gilt der Name der Datei
    const QString filePath = QDir(folder.path()).filePath(QStringLiteral("probe.lvcontour"));
    REQUIRE(saveDrawing(drawing, filePath));
    Drawing fromFile;
    REQUIRE(loadDrawing(filePath, fromFile));
    CHECK(fromFile.name == filePath);
    fromFile.name = drawing.name;
    CHECK(fromFile == drawing);
    Drawing withoutTitle = drawing;
    withoutTitle.title.clear();
    const QString second = QDir(folder.path()).filePath(QStringLiteral("ohne_titel.lvcontour"));
    REQUIRE(saveDrawing(withoutTitle, second));
    REQUIRE(loadDrawing(second, fromFile));
    CHECK(fromFile.title == QStringLiteral("ohne_titel"));
    CHECK_FALSE(loadDrawing(QDir(folder.path()).filePath(QStringLiteral("fehlt.lvcontour")), fromFile));

    // --- die Kennung ist fest: eine Kontur geht, die anderen behalten ihre, und keine wird neu vergeben
    Drawing fewer = drawing;
    REQUIRE(fewer.remove(2));
    CHECK_FALSE(fewer.remove(2));
    CHECK(fewer.find(2) == nullptr);
    REQUIRE(fewer.find(3) != nullptr);
    CHECK(fewer.find(3)->path == drawing.contours[2].path);
    CHECK(fewer.bridgings.empty());  // die Bruecke hing an ihr
    CHECK(fewer.newContour(square(0.0, 0.0, 5.0)) == 4);
    Drawing afterFile;
    REQUIRE(fromJson(alsJson(fewer), afterFile));
    CHECK(afterFile.nextId == 5);
    CHECK(afterFile.newContour(square(0.0, 0.0, 5.0)) == 5);

    // --- Grenzen beim Lesen
    QJsonObject wild = json;
    QJsonArray contours = json.value(QStringLiteral("contours")).toArray();
    QJsonObject doubled = contours.at(1).toObject();
    doubled[QStringLiteral("id")] = 1;  // die Kennung gibt es schon
    contours.append(doubled);
    QJsonObject withoutPath = contours.at(1).toObject();
    withoutPath[QStringLiteral("id")] = 9;
    withoutPath[QStringLiteral("path")] = QStringLiteral("M 0 0");
    contours.append(withoutPath);
    QJsonObject withoutId = contours.at(1).toObject();
    withoutId.remove(QStringLiteral("id"));
    contours.append(withoutId);
    QJsonObject colorful = contours.at(1).toObject();
    colorful[QStringLiteral("id")] = 12;
    colorful[QStringLiteral("color")] = QStringLiteral("rot");
    colorful[QStringLiteral("path")] = QStringLiteral("M 0 0 L 10 0 L 10 10");  // offen: wird geschlossen
    contours.append(colorful);
    wild[QStringLiteral("contours")] = contours;
    wild[QStringLiteral("nextId")] = 2;  // zu klein
    QJsonArray bridgings = json.value(QStringLiteral("bridges")).toArray();
    bridgings.append(QJsonObject{{QStringLiteral("from"), 1}, {QStringLiteral("fromPoint"), QJsonArray{0, 0}},
                                {QStringLiteral("to"), 77}, {QStringLiteral("toPoint"), QJsonArray{1, 1}}});  // 77 gibt es nicht
    bridgings.append(QJsonObject{{QStringLiteral("from"), 1}, {QStringLiteral("fromPoint"), QJsonArray{0, 0}},
                                {QStringLiteral("to"), 1}, {QStringLiteral("toPoint"), QJsonArray{1, 1}}});  // zu sich selbst
    bridgings.append(QJsonObject{{QStringLiteral("from"), 1}, {QStringLiteral("to"), 2}});  // ohne Punkte
    wild[QStringLiteral("bridges")] = bridgings;
    wild[QStringLiteral("useAs")] = QStringLiteral("etwas");
    Drawing cleaned;
    REQUIRE(fromJson(wild, cleaned));
    REQUIRE(cleaned.contours.size() == 4);  // die drei und die bunte
    CHECK(cleaned.contours[3].id == 12);
    CHECK(cleaned.contours[3].color == contourColor(12));
    CHECK(pathAsText(cleaned.contours[3].path) == QStringLiteral("M 0 0 L 10 0 L 10 10 L 0 0 Z"));
    CHECK(cleaned.nextId == 13);
    CHECK(cleaned.bridgings.size() == 1);
    CHECK(cleaned.usage == Usage::Layers);  // unbekannt: die Vorgabe

    // --- hoechstens 64 Konturen
    QJsonArray many;
    for (int i = 1; i <= 80; ++i)
    {
        QJsonObject k = contours.at(1).toObject();
        k[QStringLiteral("id")] = i;
        many.append(k);
    }
    wild[QStringLiteral("contours")] = many;
    REQUIRE(fromJson(wild, cleaned));
    CHECK(cleaned.contours.size() == static_cast<std::size_t>(kContoursMax));
    CHECK(kContoursMax == 64);
    CHECK(cleaned.newContour(square(0.0, 0.0, 5.0)) == 0);  // voll

    // --- eine Fassung von morgen liest das Programm nicht — und sagt es; ein anderes Format auch nicht
    QJsonObject tomorrow = json;
    tomorrow[QStringLiteral("version")] = kContourVersion + 1;
    bool tooNew = false;
    Drawing stays = drawing;
    CHECK_FALSE(fromJson(tomorrow, stays, &tooNew));
    CHECK(tooNew);
    CHECK(stays == drawing);
    QJsonObject foreign = json;
    foreign[QStringLiteral("format")] = QStringLiteral("lumiviz-instrument");
    CHECK_FALSE(fromJson(foreign, stays, &tooNew));
    CHECK_FALSE(tooNew);
}

TEST_CASE("Shape contour: own drawings in the user folder; a file by its path; the area in the export")
{
    const OwnFolder own;
    CHECK(ownContourFolder() == own.folder);
    CHECK(ownDrawings().empty());  // den Ordner gibt es noch nicht

    // --- der Name: klein, a bis z, Ziffern und _
    CHECK(ownContourName(QStringLiteral(" Mein Herz 2! ")) == QStringLiteral("mein_herz_2"));
    CHECK(ownContourName(QStringLiteral("***")).isEmpty());
    CHECK(ownContourFile(QStringLiteral("mein_herz")) == QDir(own.folder).filePath(QStringLiteral("mein_herz.lvcontour")));
    CHECK(ownContourFile(QStringLiteral("Mein Herz")).isEmpty());
    CHECK(ownContourFile(QStringLiteral("../raus")).isEmpty());  // nichts ausserhalb des Ordners

    // --- speichern legt den Ordner an; die Nennung ist user:<name>
    Drawing heart;
    heart.title = QStringLiteral("Mein Herz");
    REQUIRE(heart.newContour(drop(), QStringLiteral("Drop")) == 1);
    CHECK_FALSE(saveOwnDrawing(heart, QStringLiteral("Mein Herz")));
    REQUIRE(saveOwnDrawing(heart, QStringLiteral("mein_herz")));
    CHECK(heart.name == QStringLiteral("user:mein_herz"));
    CHECK(QFileInfo::exists(QDir(own.folder).filePath(QStringLiteral("mein_herz.lvcontour"))));
    CHECK(isOwnDrawing(heart.name));
    CHECK_FALSE(isContourFile(heart.name));

    Drawing fetched;
    REQUIRE(getDrawing(QStringLiteral("user:mein_herz"), fetched));
    CHECK(fetched == heart);
    CHECK_FALSE(getDrawing(QStringLiteral("user:gibt_es_nicht"), fetched));
    CHECK_FALSE(getDrawing(QStringLiteral("user:../raus"), fetched));

    // --- die Liste: nach Titel; was keine Schicht nennen kann, fehlt
    Drawing apple = heart;
    apple.title = QStringLiteral("Apfel");
    REQUIRE(saveOwnDrawing(apple, QStringLiteral("zz_apfel")));
    REQUIRE(saveDrawing(heart, QDir(own.folder).filePath(QStringLiteral("Von Hand.lvcontour"))));
    const std::vector<Drawing> drawnShapes = ownDrawings();
    REQUIRE(drawnShapes.size() == 2);
    CHECK(drawnShapes[0].title == QStringLiteral("Apfel"));
    CHECK(drawnShapes[0].name == QStringLiteral("user:zz_apfel"));
    CHECK(drawnShapes[1].name == QStringLiteral("user:mein_herz"));

    // --- eine Datei an freiem Ort steht beim Pfad
    const QString free = QDir(own.tmp.path()).filePath(QStringLiteral("woanders.lvcontour"));
    REQUIRE(saveDrawing(heart, free));
    CHECK(isContourFile(free));
    REQUIRE(getDrawing(free, fetched));
    CHECK(fetched.name == free);
    CHECK(fetched.contours == heart.contours);

    // --- loeschen
    REQUIRE(deleteOwnDrawing(QStringLiteral("mein_herz")));
    CHECK_FALSE(deleteOwnDrawing(QStringLiteral("mein_herz")));
    CHECK_FALSE(getDrawing(QStringLiteral("user:mein_herz"), fetched));
    CHECK(ownDrawings().size() == 1);

    // --- eigene Formen gehen in Export und Import der eigenen Daten (D2 a)
    const lumi::core::databackup::Area* range = lumi::core::databackup::findArea(QStringLiteral("shapes"));
    REQUIRE(range != nullptr);
    CHECK(range->title == QStringLiteral("Shapes"));
    CHECK(range->folder == QStringList{QStringLiteral("contours")});
    CHECK(QDir(ownContourFolder()).dirName() == QStringLiteral("contours"));
    const auto files = lumi::core::databackup::collect(own.tmp.path(), *range);
    CHECK(files.size() == 2);  // zz_apfel und die von Hand hineingelegte
}

TEST_CASE("Shape contour: every bundled shape loads; is closed and yields a series")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    const QCoreApplication app{argc, argv};

    REQUIRE_FALSE(contourFolder().isEmpty());
    CHECK(QDir(contourFolder()).dirName() == QStringLiteral("contours"));
    const std::vector<Drawing>& all = drawings();
    // wer eine Form dazulegt, traegt sie in asset/contours/make_contours.py ein und stellt die Zahl nach
    REQUIRE(all.size() == 20);
    QStringList names;
    for (const Drawing& drawing : all) names << drawing.name;
    names.sort();
    CHECK(names == QStringList{QStringLiteral("atom"),     QStringLiteral("bolt"),           QStringLiteral("cat"),
                               QStringLiteral("circle"),   QStringLiteral("cross"),          QStringLiteral("drop"),
                               QStringLiteral("flower"),   QStringLiteral("gear"),           QStringLiteral("heart"),
                               QStringLiteral("heart_and_star"), QStringLiteral("house"),    QStringLiteral("infinity"),
                               QStringLiteral("moon"),     QStringLiteral("note"),           QStringLiteral("rings"),
                               QStringLiteral("smiley"),   QStringLiteral("square"),         QStringLiteral("star"),
                               QStringLiteral("triangle"), QStringLiteral("yin_yang")});
    for (const Drawing& drawing : all)
    {
        CAPTURE(drawing.name.toStdString());
        CHECK_FALSE(drawing.title.isEmpty());
        REQUIRE_FALSE(drawing.contours.empty());
        CHECK(drawing.nextId == static_cast<int>(drawing.contours.size()) + 1);
        for (const Contour& contour : drawing.contours)
        {
            CHECK(contour.id > 0);
            CHECK(contour.selected);
            CHECK(pathAsText(contour.path).endsWith(QStringLiteral(" Z")));
            const std::vector<Point> points = sample(contour.path);
            REQUIRE(points.size() == static_cast<std::size_t>(kSamplePoints));
            const std::vector<Point> centered = normalized(points);
            const Series r = series(centered, 64);
            REQUIRE(r.harmonics() == 64);
            CHECK(std::abs(r.center) < 1.0e-9);  // kein Gleichanteil
            CHECK(std::max(std::abs(r.plus[0]), std::abs(r.minus[0])) > 0.3);  // der Grundton traegt die Form
            CHECK(deviation(r, centered, 64.0) < 0.03);  // mit 64 Teiltoenen ist die Form da
        }
        // schreiben und lesen aendert nichts
        Drawing again;
        again.name = drawing.name;
        REQUIRE(fromJson(alsJson(drawing), again));
        CHECK(again == drawing);
    }

    // `LUMIVIZ_SHAPE_BILD=<datei.png>` legt ein Bild ab: je Kontur eine Zeile, die Form mit
    // 1, 4, 16 und 64 Teiltoenen in ihrer Farbe ueber der Zeichnung in Grau
    if (const QString image = qEnvironmentVariable("LUMIVIZ_SHAPE_BILD"); !image.isEmpty())
    {
        const int field = 180;
        const double steps[4] = {1.0, 4.0, 16.0, 64.0};
        int rows = 0;
        for (const Drawing& drawing : all) rows += static_cast<int>(drawing.contours.size());
        QImage leaf(4 * field, rows * field, QImage::Format_ARGB32);
        leaf.fill(QColor(24, 27, 33));
        QPainter painter(&leaf);
        painter.setRenderHint(QPainter::Antialiasing);
        int row = 0;
        for (const Drawing& drawing : all)
        {
            for (const Contour& contour : drawing.contours)
            {
                const std::vector<Point> centered = normalized(sample(contour.path, 1024));
                const Series r = series(centered, 64);
                // y zeigt in der Rechnung nach oben, im Bild nach unten
                const auto tension = [&](const std::vector<Point>& points, int column) {
                    QPolygonF polygon;
                    for (const Point& p : points)
                        polygon << QPointF(column * field + field / 2.0 + p.real() * field * 0.42,
                                           row * field + field / 2.0 - p.imag() * field * 0.42);
                    return polygon;
                };
                for (int column = 0; column < 4; ++column)
                {
                    painter.setPen(QPen(QColor(110, 114, 122), 1.0, Qt::DashLine));
                    painter.drawPolygon(tension(centered, column));
                    painter.setPen(QPen(QColor(contour.color), 2.0));
                    painter.drawPolygon(tension(outline(r, steps[column], 720), column));
                }
                ++row;
            }
        }
        painter.end();
        CHECK(leaf.save(image));
    }

    // eine Schicht nennt sie beim Namen
    Drawing fetched;
    REQUIRE(getDrawing(QStringLiteral("heart_and_star"), fetched));
    CHECK(fetched.title == QStringLiteral("Heart and star"));
    REQUIRE(fetched.contours.size() == 2);
    CHECK(fetched.usage == Usage::OnePath);
    CHECK(fetched.find(2)->name == QStringLiteral("Star"));
    CHECK_FALSE(getDrawing(QStringLiteral("gibt_es_nicht"), fetched));

    // der mitgelieferte Kreis (vier Kurven) ist ein reiner Sinus: ein Koeffizient traegt alles
    REQUIRE(getDrawing(QStringLiteral("circle"), fetched));
    const Series circle = series(normalized(sample(fetched.contours[0].path)), 32);
    CHECK(std::max(std::abs(circle.plus[0]), std::abs(circle.minus[0])) == doctest::Approx(1.0).epsilon(0.002));
    CHECK(std::min(std::abs(circle.plus[0]), std::abs(circle.minus[0])) < 0.002);
    for (int k = 2; k <= 32; ++k)
    {
        CAPTURE(k);
        CHECK(std::abs(circle.plus[static_cast<std::size_t>(k - 1)]) < 0.002);
        CHECK(std::abs(circle.minus[static_cast<std::size_t>(k - 1)]) < 0.002);
    }
}

TEST_CASE("Shape series: sample at equal distances; y upward — and a circle is a pure sine")
{
    // --- ein Kreis um (100, 100) mit Radius 50, gegen den Uhrzeigersinn
    const std::vector<Point> circle = sample(circleCounterclockwise(100.0, 100.0, 50.0, 720), 1024);
    REQUIRE(circle.size() == 1024);
    // der Stift faehrt gleich schnell: jeder Schritt ist gleich lang
    double smallest = 1.0e30;
    double largest = 0.0;
    for (std::size_t n = 0; n < circle.size(); ++n)
    {
        const double step = std::abs(circle[(n + 1) % circle.size()] - circle[n]);
        smallest = std::min(smallest, step);
        largest = std::max(largest, step);
    }
    CHECK(largest / smallest < 1.001);
    CHECK(largest == doctest::Approx(2.0 * kPi * 50.0 / 1024.0).epsilon(0.001));
    // der erste Punkt ist der Anfang des Pfads; y ist umgedreht
    CHECK(circle[0].real() == doctest::Approx(150.0));
    CHECK(circle[0].imag() == doctest::Approx(-100.0));
    CHECK(circle[256].real() == doctest::Approx(100.0).epsilon(0.001));
    CHECK(circle[256].imag() == doctest::Approx(-50.0).epsilon(0.001));  // ein Viertel weiter: oben

    // --- die Reihe: die Mitte ist der Schwerpunkt, der erste Koeffizient der Radius, sonst nichts
    const Series raw = series(circle, 16);
    REQUIRE(raw.harmonics() == 16);
    CHECK(raw.center.real() == doctest::Approx(100.0).epsilon(0.0001));
    CHECK(raw.center.imag() == doctest::Approx(-100.0).epsilon(0.0001));
    CHECK(std::abs(raw.plus[0]) == doctest::Approx(50.0).epsilon(0.0001));  // gegen den Uhrzeigersinn: +1
    CHECK(std::abs(raw.minus[0]) < 0.01);
    for (int k = 2; k <= 16; ++k)
    {
        CAPTURE(k);
        CHECK(std::abs(raw.plus[static_cast<std::size_t>(k - 1)]) < 0.01);
        CHECK(std::abs(raw.minus[static_cast<std::size_t>(k - 1)]) < 0.01);
    }
    // an ihrer Stelle in der Zeichnung — oder um den Nullpunkt
    CHECK(std::abs(value(raw, 0.0, 16.0, true) - Point(150.0, -100.0)) < 0.02);
    CHECK(std::abs(value(raw, 0.0, 16.0) - Point(50.0, 0.0)) < 0.02);
    CHECK(std::abs(value(raw, 0.25, 16.0) - Point(0.0, 50.0)) < 0.02);

    // --- normiert: um den Nullpunkt, der groesste Ausschlag ist 1
    const std::vector<Point> centered = normalized(circle);
    double maxDeflection = 0.0;
    Point sum{0.0, 0.0};
    for (const Point& p : centered)
    {
        maxDeflection = std::max({maxDeflection, std::abs(p.real()), std::abs(p.imag())});
        sum += p;
    }
    CHECK(maxDeflection == doctest::Approx(1.0));
    CHECK(std::abs(sum) < 1.0e-9);

    // --- nicht mehr Harmonische, als die Punkte hergeben; zu wenig Punkte: nichts
    CHECK(series(sample(square(0.0, 0.0, 10.0), 9), 512).harmonics() == 4);
    CHECK(series(circle, 100000).harmonics() == 511);
    CHECK(kHarmonicsMax == 512);
    CHECK(sample(square(0.0, 0.0, 10.0), 2).empty());
    CHECK(sample(QPainterPath(), 64).empty());
    CHECK(series({}, 8).harmonics() == 0);

    // --- eine Kurve wird fein zerlegt, auch wenn die Zeichnung klein ist: ein Kreis mit Radius 0,5
    QPainterPath tiny;
    tiny.addEllipse(QPointF(0.0, 0.0), 0.5, 0.5);
    const std::vector<Point> tinyContour = sample(tiny, 512);
    REQUIRE(tinyContour.size() == 512);
    for (const Point& p : tinyContour) CHECK(std::abs(p) == doctest::Approx(0.5).epsilon(0.001));
}

TEST_CASE("Shape series: Harmonics — more partials give a more exact shape; smooth in between")
{
    // ein Quadrat: Ecken brauchen viele Teiltoene
    const std::vector<Point> points = normalized(sample(square(30.0, 30.0, 140.0), 2048));
    REQUIRE(points.size() == 2048);
    const Series r = series(points, 256);
    REQUIRE(r.harmonics() == 256);
    CHECK(std::abs(r.center) < 1.0e-9);

    const double withOne = deviation(r, points, 1.0);
    const double withEight = deviation(r, points, 8.0);
    const double withMany = deviation(r, points, 64.0);
    const double withAll = deviation(r, points, 256.0);
    MESSAGE("square, largest deviation: 1 partial " << withOne << ", 8 " << withEight << ", 64 " << withMany << ", 256 " << withAll);
    CHECK(withOne > withEight);
    CHECK(withEight > withMany);
    CHECK(withMany > withAll);
    CHECK(withOne > 0.2);    // ein Teilton: ein Kreis, weit weg von den Ecken
    CHECK(withMany < 0.03);
    CHECK(withAll < 0.01);

    // das Gewicht: bis zur Stellung voll, die naechste anteilig, darueber nicht
    CHECK(weight(3.4, 1) == 1.0);
    CHECK(weight(3.4, 3) == 1.0);
    CHECK(weight(3.4, 4) == doctest::Approx(0.4));
    CHECK(weight(3.4, 5) == 0.0);
    CHECK(weight(0.0, 1) == 0.0);
    CHECK(weight(1.0, 1) == 1.0);

    // zwischen zwei ganzen Stellungen liegt der Punkt genau dazwischen: keine Stufe
    for (const double roundTrip : {0.0, 0.13, 0.5, 0.77})
    {
        CAPTURE(roundTrip);
        const Point three = value(r, roundTrip, 3.0);
        const Point four = value(r, roundTrip, 4.0);
        CHECK(std::abs(value(r, roundTrip, 3.4) - (0.6 * three + 0.4 * four)) < 1.0e-12);
        CHECK(std::abs(value(r, roundTrip, 3.0001) - three) < 1.0e-3);
    }
    CHECK(value(r, 0.3, 0.0) == Point(0.0, 0.0));  // ohne Teilton: Stille
    // mehr verlangt, als die Reihe traegt: sie gibt, was sie hat
    CHECK(std::abs(value(r, 0.3, 5000.0) - value(r, 0.3, 256.0)) < 1.0e-12);

    // der Umriss ist ein geschlossener Zug: nach einem Umlauf wieder am Anfang
    const std::vector<Point> tension = outline(r, 32.0, 200);
    REQUIRE(tension.size() == 200);
    CHECK(std::abs(value(r, 1.0, 32.0) - tension[0]) < 1.0e-9);
    CHECK(outline(r, 32.0, 0).empty());
}
