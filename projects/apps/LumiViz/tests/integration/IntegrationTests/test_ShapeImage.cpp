/**
 * @file test_ShapeImage.cpp
 * @brief Sound from a shape, stage 20c: contours from an image
 *        (shape/ImageContours.hpp) and Open image... with From image in the window
 *        Edit shape (docs/audio/Shape_Konzept.md §8, §8a; decisions by Patrik
 *        K1 a, K2 a, S120, and R1 a, R2 a, S122)
 *
 * The test paints the images itself. Without sound and without a shown window.
 * `LUMIVIZ_SHAPE_IMAGE_WINDOW=<file.png>` stores an image of the window with
 * an image in it; `LUMIVIZ_SHAPE_IMAGE_PROBE=<image file>` additionally detects
 * an image of your own and stores it next to it as `_probe.png` (the controls at
 * their defaults).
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

/// White with a black circle (center 50,50, radius 30) and a black square
/// (110…170, 20…80) with a white hole (130…150, 40…60).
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
    // the border of the image (around the white background), the square, the circle, the hole — a shared border comes once
    REQUIRE(k.contours.size() == 4);
    CHECK(k.contours[0].rim);
    CHECK(k.contours[0].area == doctest::Approx(20000.0));
    CHECK(k.contours[0].path.boundingRect() == QRectF(0.0, 0.0, 200.0, 100.0));
    CHECK_FALSE(k.contours[0].selected);  // at the border: shown, but initially not checked (K2 a)
    CHECK_FALSE(k.contours[1].rim);
    CHECK(k.contours[1].area == doctest::Approx(3600.0));
    CHECK(k.contours[1].path.boundingRect() == QRectF(110.0, 20.0, 60.0, 60.0));
    CHECK(k.contours[1].selected);  // the largest one that does not touch the border
    CHECK(k.contours[2].area == doctest::Approx(kPi * 900.0).epsilon(0.03));
    CHECK(k.contours[2].path.boundingRect().center().x() == doctest::Approx(50.0).epsilon(0.02));
    CHECK_FALSE(k.contours[2].selected);
    CHECK(k.contours[3].area == doctest::Approx(400.0));
    CHECK(k.contours[3].path.boundingRect() == QRectF(130.0, 40.0, 20.0, 20.0));
    // segments only (D4 b), closed
    for (const shape::ImageContour& contour : k.contours)
        for (int i = 0; i < contour.path.elementCount(); ++i) CHECK(contour.path.elementAt(i).type != QPainterPath::CurveToElement);
    CHECK(shape::pathAsText(k.contours[1].path).endsWith(QStringLiteral("Z")));
}

TEST_CASE("Shape image: color; opacity; Min size; Detail; Smooth; more than 64; the settings as JSON")
{
    // --- Color: three strips and a white field in the green one — every color one area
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
    // --- Opacity: an opaque circle on a transparent background
    {
        QImage image(100, 100, QImage::Format_ARGB32);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 255));  // white on transparent: not to be found by brightness
        p.drawEllipse(QPointF(50.0, 50.0), 25.0, 25.0);
        p.end();
        shape::ImageSettings e = exact();
        e.division = shape::Division::Opacity;
        const shape::ImageContours k = shape::imageContours(shape::imageForDetection(image), e);
        REQUIRE(k.contours.size() == 2);
        CHECK(k.contours[1].selected);
        CHECK(k.contours[1].area == doctest::Approx(kPi * 625.0).epsilon(0.04));
        e.division = shape::Division::Brightness;
        CHECK(shape::imageContours(shape::imageForDetection(image), e).contours.size() == 1);  // only the image border
    }
    // --- Min size: a dot of 3 × 3 is absorbed by the white background
    {
        QImage image = circleAndSquare();
        QPainter p(&image);
        p.fillRect(100, 90, 3, 3, Qt::black);
        p.end();
        shape::ImageSettings e = exact();
        CHECK(shape::imageContours(shape::imageForDetection(image), e).contours.size() == 5);
        e.minPercent = 0.5;  // 100 points
        CHECK(shape::imageContours(shape::imageForDetection(image), e).contours.size() == 4);
    }
    // --- Detail: fewer corners on the circle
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
    // --- Smooth: a fine checkerboard becomes one area
    {
        QImage image(120, 120, QImage::Format_ARGB32);
        image.fill(Qt::white);
        for (int y = 30; y < 90; ++y)
            for (int x = 30; x < 90; ++x)
                if (((x / 2) + (y / 2)) % 2 == 0) image.setPixel(x, y, qRgb(0, 0, 0));
        shape::ImageSettings e = exact();
        e.levels = 3;  // blurred, the board lies at 0.5 — with two levels exactly on the threshold
        const std::size_t without = shape::imageContours(shape::imageForDetection(image), e).contours.size();
        e.smooth = 3;
        const std::size_t with = shape::imageContours(shape::imageForDetection(image), e).contours.size();
        INFO("Contours without Smooth " << without << ", with " << with);
        CHECK(without >= 64);
        CHECK(with <= 4);
    }
    // --- more than 64: a hundred squares — the largest stay, the others are counted
    {
        QImage image(100, 100, QImage::Format_ARGB32);
        image.fill(Qt::white);
        QPainter p(&image);
        for (int i = 0; i < 100; ++i) p.fillRect((i % 10) * 10 + 2, (i / 10) * 10 + 2, 6, 6, Qt::black);
        p.end();
        const shape::ImageContours k = shape::imageContours(shape::imageForDetection(image), exact());
        CHECK(k.contours.size() == static_cast<std::size_t>(shape::kContoursMax));
        CHECK(k.dropped == 101 - shape::kContoursMax);
        CHECK(k.contours.front().rim);  // the background is the largest
    }
    // --- scaled down to an edge of at most 1024
    CHECK(shape::imageForDetection(QImage(2000, 1000, QImage::Format_RGB32)).size() == QSize(1024, 512));
    CHECK(shape::imageForDetection(QImage(300, 200, QImage::Format_RGB32)).size() == QSize(300, 200));
    CHECK(shape::imageForDetection(QImage()).isNull());
    // --- the settings as JSON, within their limits
    shape::ImageSettings e;
    e.division = shape::Division::Opacity;
    e.levels = 5;
    e.smooth = 4;
    e.minPercent = 1.5;
    e.detail = 20;
    shape::ImageSettings back;
    back.fromJson(e.asJson());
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
    CHECK_FALSE(fromImage->isEnabled());  // without an image
    CHECK_FALSE(window.hasImage());
    CHECK(window.findChild<QPushButton*>(QStringLiteral("shapeOpenImage"))->isEnabled());

    window.setImageSettings(exact());
    REQUIRE(window.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Add) == 4);
    const shape::Drawing& z = window.drawing();
    CHECK(window.hasImage());
    CHECK(fromImage->isEnabled());
    CHECK(showImage->isEnabled());
    CHECK(z.origin.kind == shape::OriginKind::Image);
    CHECK(z.origin.source == QStringLiteral("probe.png"));
    CHECK(z.origin.settings.value(QStringLiteral("levels")).toInt() == 2);
    REQUIRE(z.contours.size() == 4);
    CHECK(z.contours[1].path.boundingRect() == QRectF(110.0, 20.0, 60.0, 60.0));  // in the points of the image
    CHECK(window.atBorder(z.contours[0].id));
    CHECK(window.list()->topLevelItem(0)->text(1) == QStringLiteral("edge"));
    CHECK(window.list()->topLevelItem(1)->checkState(0) == Qt::Checked);
    CHECK(window.area()->view().contains(QRectF(0.0, 0.0, 200.0, 100.0)));  // the image fits in
    for (const shape::Contour& k : z.contours) CHECK(window.fromImage(k.id));

    // --- a drawn contour in addition; a control replaces only those from the image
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
    coarse.minPercent = 2.5;  // 500 points: the hole (400) is absorbed by the square, the circle (about 2830) stays
    window.setImageSettings(coarse);
    REQUIRE(z.contours.size() == 4);  // the drawn one and three from the image
    CHECK(z.contours[0].id == drawn);
    CHECK(z.find(oldCircle) == nullptr);  // new ids
    CHECK(window.fromImage(z.contours[1].id));
    CHECK(z.origin.settings.value(QStringLiteral("minSize")).toDouble() == doctest::Approx(2.5));
    // Undo brings the old ones back — and they count as those from the image again
    REQUIRE(window.undo());
    CHECK(z.contours.size() == 5);
    CHECK(z.find(oldCircle) != nullptr);
    CHECK(window.fromImage(oldCircle));
    window.setImageSettings(exact());
    CHECK(z.contours.size() == 5);
    CHECK(z.find(drawn) != nullptr);

    // --- Add into a drawing that already carries something: fitted into the visible section
    ShapeWindow second;
    second.area()->resize(400, 400);
    second.setLive(true);
    second.setImageSettings(exact());
    REQUIRE(second.addContour(triangle) == 1);
    const QRectF view = second.area()->view();
    REQUIRE(second.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Add) == 4);
    CHECK(second.drawing().origin.kind == shape::OriginKind::Drawn);  // Add: the origin stays
    const QRectF reason = second.drawing().contours[1].path.boundingRect();  // the image border, fitted in
    CHECK(reason.width() == doctest::Approx(view.width() / 1.5));
    CHECK(reason.center().x() == doctest::Approx(view.center().x()));

    // --- no image
    CHECK(second.takeImage(QImage(), QStringLiteral("leer"), ShapeWindow::InsertMode::Replace) == -1);
    CHECK(second.takeImage(QStringLiteral("gibt/es/nicht.png"), ShapeWindow::InsertMode::Replace) == -1);

    // --- New shape: the image is gone, the controls are gray
    window.beginNew();
    CHECK_FALSE(window.hasImage());
    CHECK_FALSE(fromImage->isEnabled());
    CHECK_FALSE(window.atBorder(1));

    if (const QString target = qEnvironmentVariable("LUMIVIZ_SHAPE_IMAGE_WINDOW"); !target.isEmpty())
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
        if (const QString probe = qEnvironmentVariable("LUMIVIZ_SHAPE_IMAGE_PROBE"); !probe.isEmpty())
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

    // --- only suggested: the drawing stays empty
    REQUIRE(window.takeImage(circleAndSquare(), QStringLiteral("probe.png"), ShapeWindow::InsertMode::Replace) == 4);
    CHECK(window.drawing().contours.empty());
    CHECK(window.preview().contours.size() == 4);
    CHECK(useButton->isEnabled());
    CHECK_FALSE(window.undo());  // nothing happened, no step

    // --- a control changes only the preview
    shape::ImageSettings coarse = exact();
    coarse.minPercent = 2.5;
    window.setImageSettings(coarse);
    CHECK(window.preview().contours.size() == 3);
    CHECK(window.drawing().contours.empty());

    // --- Take contours: into the drawing, one step for Undo
    REQUIRE(window.applyPreview(ShapeWindow::InsertMode::Replace) == 3);
    REQUIRE(window.drawing().contours.size() == 3);
    CHECK(window.drawing().origin.kind == shape::OriginKind::Image);
    const int square = window.drawing().contours[1].id;
    // after that the controls change only the preview
    window.setImageSettings(exact());
    CHECK(window.preview().contours.size() == 4);
    CHECK(window.drawing().contours.size() == 3);
    CHECK(window.drawing().find(square) != nullptr);

    // --- Apply live on again: the preview disappears; the next control replaces the applied ones
    window.setLive(true);
    CHECK(window.preview().contours.empty());
    window.setImageSettings(coarse);
    CHECK(window.drawing().contours.size() == 3);
    CHECK(window.drawing().find(square) == nullptr);
    CHECK(window.applyPreview(ShapeWindow::InsertMode::Replace) == 0);  // with Apply live there is nothing to apply
}
