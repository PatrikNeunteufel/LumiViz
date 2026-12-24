/**
 * @file test_ShapeBild.cpp
 * @brief Klang aus einer Form, Stufe 20c: Konturen aus einem Bild
 *        (shape/BildKonturen.hpp) und Open image... mit From image im Fenster
 *        Edit shape (docs/audio/Shape_Konzept.md §8, §8a; Entscheide Patrik
 *        K1 a, K2 a, S120, und R1 a, R2 a, S122)
 *
 * Die Bilder malt der Test selbst. Ohne Ton und ohne gezeigtes Fenster.
 * `LUMIVIZ_SHAPE_BILD_FENSTER=<datei.png>` legt ein Bild des Fensters mit
 * einem Bild ab; `LUMIVIZ_SHAPE_BILD_PROBE=<bilddatei>` erkennt zusaetzlich
 * ein eigenes Bild und legt es daneben als `_probe.png` ab (die Regler wie
 * vorgegeben).
 */

#include <doctest.h>

#include "loop/ShapeWindow.hpp"
#include "shape/ImageContours.hpp"
#include "shape/Contour.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QGroupBox>
#include <QImage>
#include <QPainter>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <cmath>
#include <vector>

using namespace lumi::loop;
namespace shape = lumi::shape;

namespace
{

constexpr double kPi = 3.14159265358979323846;

/// Weiss mit einem schwarzen Kreis (Mitte 50,50, Radius 30) und einem schwarzen Quadrat
/// (110…170, 20…80) mit einem weissen Loch (130…150, 40…60).
QImage circleAndSquare()
{
    QImage image(200, 100, QImage::Format_ARGB32);
    image.fill(Qt::white);
    QPainter p(&image);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);
    p.drawEllipse(QPointF(50.0, 50.0), 30.0, 30.0);
    p.fillRect(110, 20, 60, 60, Qt::black);
    p.fillRect(130, 40, 20, 20, Qt::white);
    return image;
}

shape::ImageSettings exact()
{
    shape::ImageSettings e;
    e.division = shape::Division::Brightness;
    e.levels = 2;
    e.smooth = 0;
    e.minPercent = 0.0;
    e.detail = 100;
    return e;
}

int corners(const QPainterPath& filePath)
{
    return filePath.elementCount();
}

}  // namespace

TEST_CASE("Shape image: brightness — areas; their edges; holes; the image border; the largest one with the check mark")
{
    const shape::ImageContours k = shape::imageContours(shape::imageForDetection(circleAndSquare()), exact());
    CHECK(k.size == QSize(200, 100));
    CHECK(k.dropped == 0);
    // der Rand des Bilds (um den weissen Grund), das Quadrat, der Kreis, das Loch — ein geteilter Rand kommt einmal
    REQUIRE(k.contours.size() == 4);
    CHECK(k.contours[0].rim);
    CHECK(k.contours[0].area == doctest::Approx(20000.0));
    CHECK(k.contours[0].path.boundingRect() == QRectF(0.0, 0.0, 200.0, 100.0));
    CHECK_FALSE(k.contours[0].selected);  // am Rand: gezeigt, aber anfangs ohne Haken (K2 a)
    CHECK_FALSE(k.contours[1].rim);
    CHECK(k.contours[1].area == doctest::Approx(3600.0));
    CHECK(k.contours[1].path.boundingRect() == QRectF(110.0, 20.0, 60.0, 60.0));
    CHECK(k.contours[1].selected);  // die groesste, die nicht an den Rand stoesst
    CHECK(k.contours[2].area == doctest::Approx(kPi * 900.0).epsilon(0.03));
    CHECK(k.contours[2].path.boundingRect().center().x() == doctest::Approx(50.0).epsilon(0.02));
    CHECK_FALSE(k.contours[2].selected);
    CHECK(k.contours[3].area == doctest::Approx(400.0));
    CHECK(k.contours[3].path.boundingRect() == QRectF(130.0, 40.0, 20.0, 20.0));
    // nur Strecken (D4 b), geschlossen
    for (const shape::ImageContour& contour : k.contours)
        for (int i = 0; i < contour.path.elementCount(); ++i) CHECK(contour.path.elementAt(i).type != QPainterPath::CurveToElement);
    CHECK(shape::pathAsText(k.contours[1].path).endsWith(QStringLiteral("Z")));
}

TEST_CASE("Shape image: color; opacity; Min size; Detail; Smooth; more than 64; the settings as JSON")
{
    // --- Farbe: drei Streifen und ein weisses Feld im gruenen — jede Farbe eine Flaeche
    {
        QImage image(150, 60, QImage::Format_ARGB32);
        QPainter p(&image);
        p.fillRect(0, 0, 50, 60, QColor(220, 30, 30));
        p.fillRect(50, 0, 50, 60, QColor(30, 200, 30));
        p.fillRect(100, 0, 50, 60, QColor(30, 30, 220));
        p.fillRect(60, 20, 30, 20, Qt::white);
        p.end();
        shape::ImageSettings e = exact();
        e.division = shape::Division::Color;
        e.levels = 4;
        const shape::ImageContours k = shape::imageContours(shape::imageForDetection(image), e);
        REQUIRE(k.contours.size() == 4);
        int atRim = 0;
        for (const shape::ImageContour& contour : k.contours) atRim += contour.rim ? 1 : 0;
        CHECK(atRim == 3);
        CHECK(k.contours[3].path.boundingRect() == QRectF(60.0, 20.0, 30.0, 20.0));
        CHECK(k.contours[3].selected);
    }
    // --- Deckkraft: ein deckender Kreis auf durchsichtigem Grund
    {
        QImage image(100, 100, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255));  // weiss auf durchsichtig: nach Helligkeit nicht zu finden
        p.drawEllipse(QPointF(50.0, 50.0), 25.0, 25.0);
        p.end();
        shape::ImageSettings e = exact();
        e.division = shape::Division::Opacity;
        const shape::ImageContours k = shape::imageContours(shape::imageForDetection(image), e);
        REQUIRE(k.contours.size() == 2);
        CHECK(k.contours[1].selected);
        CHECK(k.contours[1].area == doctest::Approx(kPi * 625.0).epsilon(0.04));
        e.division = shape::Division::Brightness;
        CHECK(shape::imageContours(shape::imageForDetection(image), e).contours.size() == 1);  // nur der Bildrand
    }
    // --- Min size: ein Punkt von 3 × 3 geht im weissen Grund auf
    {
        QImage image = circleAndSquare();
        QPainter p(&image);
        p.fillRect(100, 90, 3, 3, Qt::black);
        p.end();
        shape::ImageSettings e = exact();
        CHECK(shape::imageContours(shape::imageForDetection(image), e).contours.size() == 5);
        e.minPercent = 0.5;  // 100 Punkte
        CHECK(shape::imageContours(shape::imageForDetection(image), e).contours.size() == 4);
    }
    // --- Detail: weniger Ecken am Kreis
    {
        shape::ImageSettings e = exact();
        const shape::ImageContours fine = shape::imageContours(shape::imageForDetection(circleAndSquare()), e);
        e.detail = 0;
        const shape::ImageContours coarse = shape::imageContours(shape::imageForDetection(circleAndSquare()), e);
        INFO("Corners of the circle: " << corners(fine.contours[2].path) << " against " << corners(coarse.contours[2].path));
        CHECK(corners(coarse.contours[2].path) < corners(fine.contours[2].path));
        CHECK(corners(coarse.contours[2].path) >= 4);
        CHECK(e.tolerance() == doctest::Approx(5.0));
        e.detail = 100;
        CHECK(e.tolerance() == doctest::Approx(0.75));
    }
    // --- Smooth: ein feines Schachbrett wird zu einer Flaeche
    {
        QImage image(120, 120, QImage::Format_ARGB32);
        image.fill(Qt::white);
        for (int y = 30; y < 90; ++y)
            for (int x = 30; x < 90; ++x)
                if (((x / 2) + (y / 2)) % 2 == 0) image.setPixel(x, y, qRgb(0, 0, 0));
        shape::ImageSettings e = exact();
        e.levels = 3;  // weichgezeichnet liegt das Brett bei 0,5 — bei zwei Stufen genau auf der Schwelle
        const std::size_t without = shape::imageContours(shape::imageForDetection(image), e).contours.size();
        e.smooth = 3;
        const std::size_t with = shape::imageContours(shape::imageForDetection(image), e).contours.size();
        INFO("Contours without Smooth " << without << ", with " << with);
        CHECK(without >= 64);
        CHECK(with <= 4);
    }
    // --- mehr als 64: hundert Quadrate — die groessten bleiben, die anderen zaehlen
    {
        QImage image(100, 100, QImage::Format_ARGB32);
        image.fill(Qt::white);
        QPainter p(&image);
        for (int i = 0; i < 100; ++i) p.fillRect((i % 10) * 10 + 2, (i / 10) * 10 + 2, 6, 6, Qt::black);
        p.end();
        const shape::ImageContours k = shape::imageContours(shape::imageForDetection(image), exact());
        CHECK(k.contours.size() == static_cast<std::size_t>(shape::kContoursMax));
        CHECK(k.dropped == 101 - shape::kContoursMax);
        CHECK(k.contours.front().rim);  // der Grund ist am groessten
    }
    // --- verkleinert auf hoechstens 1024 Kante
    CHECK(shape::imageForDetection(QImage(2000, 1000, QImage::Format_RGB32)).size() == QSize(1024, 512));
    CHECK(shape::imageForDetection(QImage(300, 200, QImage::Format_RGB32)).size() == QSize(300, 200));
    CHECK(shape::imageForDetection(QImage()).isNull());
    // --- die Einstellung als JSON, in ihren Grenzen
    shape::ImageSettings e;
    e.division = shape::Division::Opacity;
    e.levels = 5;
    e.smooth = 4;
    e.minPercent = 1.5;
    e.detail = 20;
    shape::ImageSettings back;
    back.fromJson(e.alsJson());
    CHECK(back == e);
    back.fromJson(QJsonObject{{QStringLiteral("levels"), 99}, {QStringLiteral("detail"), -5}, {QStringLiteral("splitBy"), QStringLiteral("colour")}});
    CHECK(back.levels == 8);
    CHECK(back.detail == 0);
    CHECK(back.division == shape::Division::Color);
}

TEST_CASE("Shape image in the window: Apply live — the controls replace only the contours from the image; Undo; edge; Add")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ShapeWindow window;
    window.area()->resize(400, 400);
    window.setLive(true);
    auto* fromImage = window.findChild<QGroupBox*>(QStringLiteral("shapeFromImage"));
    auto* showImage = window.findChild<QCheckBox*>(QStringLiteral("shapeShowImage"));
    REQUIRE(fromImage != nullptr);
    CHECK_FALSE(fromImage->isEnabled());  // ohne Bild
    CHECK_FALSE(window.hasImage());
    CHECK(window.findChild<QPushButton*>(QStringLiteral("shapeOpenImage"))->isEnabled());

    window.setImageSettings(exact());
    REQUIRE(window.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Add) == 4);
    const shape::Drawing& z = window.drawing();
    CHECK(window.hasImage());
    CHECK(fromImage->isEnabled());
    CHECK(showImage->isEnabled());
    CHECK(z.origin.art == shape::OriginKind::Image);
    CHECK(z.origin.source == QStringLiteral("probe.png"));
    CHECK(z.origin.settings.value(QStringLiteral("levels")).toInt() == 2);
    REQUIRE(z.contours.size() == 4);
    CHECK(z.contours[1].path.boundingRect() == QRectF(110.0, 20.0, 60.0, 60.0));  // in den Punkten des Bilds
    CHECK(window.atBorder(z.contours[0].id));
    CHECK(window.list()->topLevelItem(0)->text(1) == QStringLiteral("edge"));
    CHECK(window.list()->topLevelItem(1)->checkState(0) == Qt::Checked);
    CHECK(window.area()->view().contains(QRectF(0.0, 0.0, 200.0, 100.0)));  // das Bild passt hinein
    for (const shape::Contour& k : z.contours) CHECK(window.fromImage(k.id));

    // --- eine gezeichnete Kontur dazu; ein Regler ersetzt nur die aus dem Bild
    QPainterPath triangle;
    triangle.moveTo(10.0, 10.0);
    triangle.lineTo(30.0, 10.0);
    triangle.lineTo(20.0, 30.0);
    triangle.closeSubpath();
    const int drawn = window.addContour(triangle);
    REQUIRE(drawn == 5);
    CHECK_FALSE(window.fromImage(drawn));
    const int oldCircle = z.contours[2].id;
    shape::ImageSettings coarse = exact();
    coarse.minPercent = 2.5;  // 500 Punkte: das Loch (400) geht im Quadrat auf, der Kreis (rund 2830) bleibt
    window.setImageSettings(coarse);
    REQUIRE(z.contours.size() == 4);  // die gezeichnete und drei aus dem Bild
    CHECK(z.contours[0].id == drawn);
    CHECK(z.find(oldCircle) == nullptr);  // neue Kennungen
    CHECK(window.fromImage(z.contours[1].id));
    CHECK(z.origin.settings.value(QStringLiteral("minSize")).toDouble() == doctest::Approx(2.5));
    // Undo bringt die alten zurueck — und sie gelten wieder als die aus dem Bild
    REQUIRE(window.undo());
    CHECK(z.contours.size() == 5);
    CHECK(z.find(oldCircle) != nullptr);
    CHECK(window.fromImage(oldCircle));
    window.setImageSettings(exact());
    CHECK(z.contours.size() == 5);
    CHECK(z.find(drawn) != nullptr);

    // --- Add in eine Zeichnung, die schon etwas traegt: eingepasst in den Ausschnitt
    ShapeWindow second;
    second.area()->resize(400, 400);
    second.setLive(true);
    second.setImageSettings(exact());
    REQUIRE(second.addContour(triangle) == 1);
    const QRectF view = second.area()->view();
    REQUIRE(second.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Add) == 4);
    CHECK(second.drawing().origin.art == shape::OriginKind::Drawn);  // Add: die Herkunft bleibt
    const QRectF reason = second.drawing().contours[1].path.boundingRect();  // der Bildrand, eingepasst
    CHECK(reason.width() == doctest::Approx(view.width() / 1.5));
    CHECK(reason.center().x() == doctest::Approx(view.center().x()));

    // --- kein Bild
    CHECK(second.takeImage(QImage(), QStringLiteral("leer"), ShapeWindow::InsertMode::Replace) == -1);
    CHECK(second.takeImage(QStringLiteral("gibt/es/nicht.png"), ShapeWindow::InsertMode::Replace) == -1);

    // --- New shape: das Bild ist weg, die Regler grau
    window.beginNew();
    CHECK_FALSE(window.hasImage());
    CHECK_FALSE(fromImage->isEnabled());
    CHECK_FALSE(window.atBorder(1));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_BILD_FENSTER"); !target.isEmpty())
    {
        ShapeWindow shown;
        shown.setLive(true);
        shown.setAttribute(Qt::WA_DontShowOnScreen);
        shown.show();
        QCoreApplication::processEvents();
        shown.setImageSettings(exact());
        REQUIRE(shown.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Replace) == 4);
        QCoreApplication::processEvents();
        CHECK(shown.grab().save(target));
        if (const QString probe = qEnvironmentVariable("LUMIVIZ_SHAPE_BILD_PROBE"); !probe.isEmpty())
        {
            shown.setImageSettings(shape::ImageSettings{});
            CHECK(shown.takeImage(probe, ShapeWindow::InsertMode::Replace) > 0);
            QCoreApplication::processEvents();
            CHECK(shown.grab().save(QString(target).replace(QStringLiteral(".png"), QStringLiteral("_probe.png"))));
        }
        shown.hide();
    }
}

TEST_CASE("Shape image in the window: without Apply live — preview in gray; Take contours; after that the controls change only the preview")
{
    int argc = 1;
    char arg0[10] = "UnitTests";
    char* argv[2] = {arg0, nullptr};
    QApplication app{argc, argv};

    ShapeWindow window;
    window.area()->resize(400, 400);
    window.setLive(false);
    auto* useButton = window.findChild<QPushButton*>(QStringLiteral("shapeTakeContours"));
    REQUIRE(useButton != nullptr);
    CHECK_FALSE(window.findChild<QCheckBox*>(QStringLiteral("shapeApplyLive"))->isChecked());
    window.setImageSettings(exact());

    // --- nur vorgeschlagen: die Zeichnung bleibt leer
    REQUIRE(window.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Replace) == 4);
    CHECK(window.drawing().contours.empty());
    CHECK(window.preview().contours.size() == 4);
    CHECK(useButton->isEnabled());
    CHECK_FALSE(window.undo());  // nichts geschehen, kein Schritt

    // --- ein Regler aendert nur die Vorschau
    shape::ImageSettings coarse = exact();
    coarse.minPercent = 2.5;
    window.setImageSettings(coarse);
    CHECK(window.preview().contours.size() == 3);
    CHECK(window.drawing().contours.empty());

    // --- Take contours: in die Zeichnung, ein Schritt fuer Undo
    REQUIRE(window.applyPreview(ShapeWindow::InsertMode::Replace) == 3);
    REQUIRE(window.drawing().contours.size() == 3);
    CHECK(window.drawing().origin.art == shape::OriginKind::Image);
    const int square = window.drawing().contours[1].id;
    // danach aendern die Regler nur die Vorschau
    window.setImageSettings(exact());
    CHECK(window.preview().contours.size() == 4);
    CHECK(window.drawing().contours.size() == 3);
    CHECK(window.drawing().find(square) != nullptr);

    // --- Apply live wieder an: die Vorschau verschwindet; der naechste Regler ersetzt die uebernommenen
    window.setLive(true);
    CHECK(window.preview().contours.empty());
    window.setImageSettings(coarse);
    CHECK(window.drawing().contours.size() == 3);
    CHECK(window.drawing().find(square) == nullptr);
    CHECK(window.applyPreview(ShapeWindow::InsertMode::Replace) == 0);  // mit Apply live gibt es nichts zu uebernehmen
}
